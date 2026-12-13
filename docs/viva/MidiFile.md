# eval/MidiFile.h

**Owner: Saif**

## What it does

It reads the melody out of a standard MIDI file: the pitch of every note, in playing order. The evaluation uses it to load the 48 MIR-QBSH ground-truth songs into the trie. It reads only what the evaluation needs.

## Walkthrough

A MIDI file is a header chunk (`MThd`) followed by track chunks (`MTrk`). A track is a list of events, each preceded by a *delta time*: how many ticks after the previous event it happens.

- `readMelody` loads the whole file into memory, checks `MThd`, reads the format and the number of tracks, and rejects format 2 (independent sequences, not one song). It reads every track, collecting note-on events with their absolute tick.
- Notes from all tracks are sorted by tick (`stable_sort`), higher pitch first on a tie. If two notes start on the same tick (a chord), only the top note is kept, since the melody is usually on top.
- `readFixed(n)`: an n-byte big-endian number (MIDI stores numbers most significant byte first).
- `readVariable`: MIDI's variable-length number. 7 bits per byte; a set top bit means "another byte follows".
- `readTrack`: walks the events.
  - **Running status**: if a byte has its top bit clear, the event reuses the previous status byte. That is why `status` is kept between events.
  - Meta events (`0xFF`) and system-exclusive events (`0xF0`, `0xF7`) are skipped using their length.
  - Channel events have two data bytes, except program change (`0xC0`) and channel pressure (`0xD0`), which have one. Getting this wrong would shift every byte after it.
  - A note-on (`0x90`) with velocity 0 is really a note-off, so only velocity > 0 counts.

## Complexity

O(B + E log E): one pass over B bytes, then sorting E note events.

## Questions to expect

1. **Why write a MIDI reader instead of using a library?** The project rule is not to install anything, and the part we need is about 100 lines.
2. **What is running status?** A space saver: consecutive events of the same kind may omit the status byte. The reader must remember the last one.
3. **Why is note-on with velocity 0 ignored?** Many files use it instead of note-off.
4. **Why keep only the top note of a chord?** The melody is normally the highest voice. The MIR-QBSH files are single melodies, so this rarely happens.
5. **Why are durations not read?** The engine matches pitch movement only.

## Change this live

In `readTrack`, delete the condition `kind != 0xC0 && kind != 0xD0` so every channel event reads two data bytes. If a file contains a program change, every event after it is read one byte off, notes come out as garbage, and the MIR-QBSH accuracy for that song collapses. Run `build\qbsh_eval.exe data\external\MIR-QBSH-corpus pitch` to see it (about 5 minutes).
