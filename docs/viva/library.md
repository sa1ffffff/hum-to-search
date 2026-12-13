# library.h / library.cpp

**Owner: Saif**

## What it does

It keeps the list of songs and loads each one into the trie. Songs are written as text in `data/songs.json`, one note per word: `"E4/1 D#5/0.5"` means E in octave 4 for one beat, then D sharp in octave 5 for half a beat. The 47 songs are public-domain melodies transcribed by hand.

## Walkthrough

- `SongLibrary::addSong` gives the song the next id (its position in the vector), encodes it with `encodeMelody(midi, 0.5)` and inserts the steps into the trie. 0.5 works because library notes are whole semitones, so any real change is at least 1.
- `addSongFromText` parses the text first and returns -1 if any note is invalid, so one typo never adds a broken song.
- `parseNote` splits the word at the `/`. The left part is the pitch: a letter looked up in the `LETTER_SEMITONE` map (C D E F G A B), an optional `#` or `b`, then exactly one octave digit. The right part is the beats, checked by `isValidBeats` (digits, at most one dot, not at either end). It returns the MIDI number `(octave + 1) × 12 + semitone`, so C4 = 60. Beats are checked but not stored: people hum at very different speeds, and the encoding ignores rhythm anyway.
- `parseNotes` reads the line word by word with an `istringstream` (`>>` skips any number of spaces) and parses each word.

## Complexity

| Operation | Time |
|---|---|
| `parseNote` | O(length of the word) |
| `parseNotes` | O(length of the line) |
| `addSong` | O(n × 24) for n steps, which is the trie insert |

## Questions to expect

1. **Why is C4 = 60?** That is the MIDI standard: middle C is 60 and octave 0 begins at 12, hence `(octave + 1) × 12`.
2. **Why a map for the letters?** Seven fixed pairs; a `map` lookup is clearer than seven `if`s, and `count` tells us at once if a letter is not a note. The tests check valid notes and broken ones like `C4/`, `C4/1.` and `H4/1`.
3. **Why are beats ignored?** Rhythm is the least reliable part of a hum. Matching on pitch movement only is more robust.
4. **Why is the song id its position in the vector?** Lookup by id is then O(1), and ids never change because songs are never removed.
5. **Where do the songs come from?** Public-domain melodies, transcribed by hand. For the evaluation we use a separate set, the 48 MIR-QBSH MIDI files.

## Change this live

Add a song to `data/songs.json` with a typo such as `"C4/1 X4/1"`, regenerate the test library (`node scripts/gen-test-library.mjs`) and run `build.bat test`. `library: reads note text` fails, because `parseNotes` rejects the line. Fix the typo and it passes again.
