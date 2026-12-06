# eval/WavFile.h

**Owner: Saif**

## What it does

It reads an uncompressed (PCM) WAV file into floats between -1 and 1, plus the sample rate. The evaluation uses it to feed the 4,431 MIR-QBSH recordings (8 kHz, 8-bit, mono) through our own pitch detector, the same way the browser feeds microphone sound. 16-bit and stereo files work too.

## Walkthrough

A WAV file is a RIFF container: `"RIFF"`, a size, `"WAVE"`, then chunks. Each chunk is a 4-letter id, a 4-byte length, and its body. We need two: `"fmt "` (format, channels, sample rate, bits per sample) and `"data"` (the samples).

- `read` loads the file, checks `RIFF`/`WAVE`, then walks the chunks. It reads the fields it needs from `fmt `. At `data` it checks the format is plain PCM (format 1) with 8 or 16 bits, and decodes.
- Some files claim a data size larger than the file; the size is clamped to what is really there.
- Chunks are padded to an even length, so the next chunk starts at `body + size + (size % 2)`.
- `little` reads a little-endian number (WAV stores the least significant byte first, the opposite of MIDI).
- `decode`: 8-bit samples are **unsigned** (128 is silence), so `(b − 128) / 128`. 16-bit samples are signed, so `value / 32768`. With several channels only the first is kept.

## Complexity

O(B) for B bytes.

## Questions to expect

1. **Why is 8-bit audio unsigned and 16-bit signed?** That is how the WAV format defines them. Treating 8-bit as signed would turn silence into a loud square wave.
2. **What does 8 kHz mean for pitch detection?** 8,000 samples per second. A 200 Hz hum repeats every 40 samples, so the parabola refinement in YIN matters more than at 44.1 kHz.
3. **Why skip unknown chunks?** Files may contain extra chunks (`LIST`, `fact`). Skipping by length handles any of them.
4. **Why the even-length padding?** The RIFF format requires it. Ignoring it would read the next chunk id one byte off.

## Change this live

Change the 8-bit decode to `(signed char)d[i] / 128.0f`. Silence (byte 128) now reads as -1, so every recording looks like a loud signal. The pitch detector finds nonsense, and audio-mode accuracy on MIR-QBSH drops sharply. Pitch mode is unaffected because it does not read WAV files.
