# pitch.h / pitch.cpp

**Owner: Saif**

## What it does

It turns sound into notes, in two stages.

1. `PitchDetector` takes one short piece of sound (a frame, about 43 ms) and says which frequency is being hummed, or that nobody is humming. It uses the YIN method (de Cheveigné and Kawahara, 2002).
2. `NoteTracker` takes the stream of per-frame pitches and cuts it into separate notes: where a note starts, where it ends, and what its pitch is.

## Walkthrough: PitchDetector

A hum is a wave that repeats. If you slide a copy of the sound over itself, the two copies line up when the slide is exactly one wave long. That slide is the *lag*, and `frequency = sampleRate / lag`.

- `detect` first checks loudness (root mean square). Below `SILENCE_LOUDNESS` there is nothing to analyse. It then sets the lag range from the voice range: `HIGHEST_HZ = 1100` gives the smallest lag, `LOWEST_HZ = 70` the largest.
- `fillDifference` (step 1). For every lag it adds up `(x[i] - x[i+lag])²` over the window. When the wave repeats after `lag` samples, this is close to 0. We subtract instead of multiply (plain autocorrelation) because subtracting gives a dip that does not depend on how loud the hum is.
- `normaliseDifference` (step 2). Divides each value by the average of all values before it. Loud and quiet hums now look the same, so one fixed limit (`GOOD_DIP = 0.15`) works for both. It also makes lag 0 equal to 1 instead of 0, so lag 0 is never chosen.
- `findBestLag` (step 3). Takes the **first** lag that dips below 0.15, then walks to the bottom of that dip. Not the deepest dip anywhere: a wave that repeats every 100 samples also repeats every 200, and picking 200 would report the note an octave too low. If no lag dips below 0.15 (a breathy hum), it falls back to the lowest point. If even that is above `WORST_DIP = 0.45`, the frame is called unvoiced.
- `refineLag` (step 4). The true bottom usually lies between two samples. A parabola through the three points around the dip gives a fractional lag. At 8 kHz a whole-sample error of one lag near 200 Hz is about 0.2 semitone, so this matters.

## Walkthrough: NoteTracker

`addFrame` is called once per frame and returns `true` when a note has just ended.

- **Silence.** One unvoiced frame can be a glitch. Three in a row (`FRAMES_OF_SILENCE`) end the note.
- **Repeated note ("da-da").** The pitch does not change, so we watch loudness: a drop below 40% of the note's peak followed by a rise above 70% means the same note was sung again. Without this, "da-da" would be one long note and the tune would lose a SAME step.
- **Same note.** A frame within 0.8 semitone of the current note's pitch (`SAME_NOTE_RANGE`) belongs to it.
- **New pitch.** `handleNewPitch` does not believe a new pitch at once. It collects frames in `pendingPitches` and only switches after 3 frames agree (`FRAMES_TO_CONFIRM`). This filters out wobble and scoops at the start of a note.
- `endNote` drops anything shorter than 70 ms (`SHORTEST_NOTE_MS`) and reports the note's pitch as the **median** of its frames. The median ignores the odd wrong frame; an average would be pulled towards it.
- `currentPitch` is the median of the last 15 frames, so a note that drifts slowly is still tracked.

## Complexity

| Operation | Time | Why |
|---|---|---|
| `detect` on one frame | O(W × L) | two nested loops: W = window (half the frame), L = largest lag |
| `addFrame` | O(F log F) at most | the median sorts the note's frames (F is small, a note is tens of frames) |

At 8 kHz with 344-sample frames, W = 172 and L = 114, so about 20,000 multiply-adds per frame.

## Questions to expect

1. **Why YIN and not an FFT peak?** The strongest FFT peak in a hum is often an overtone (2× or 3× the note), which gives the wrong octave. YIN looks for the repeat period directly.
2. **Why the first dip and not the deepest?** Every multiple of the true period is also a dip. The first one is the true period; a later one is an octave or more too low.
3. **Why normalise?** So the threshold 0.15 means the same thing for a loud and a quiet hum.
4. **Why the median for the note pitch?** Single wrong frames (octave errors, noise) are common; the median ignores them.
5. **Why wait 3 frames before starting a new note?** Singers slide into notes. Switching on the first different frame would create short fake notes.
6. **What is the weakest part?** This file. On MIR-QBSH, using the hand-labelled pitch instead of our detector did not improve results (see `docs/results.md`), but the note tracker's settings were tuned for ~11 ms frames, so segmentation is where the most errors come from.

## Change this live

Set `FRAMES_TO_CONFIRM = 1` in `pitch.cpp` and run `build.bat test`. Every wobble now starts a new note. Expect `pitch: splits a hum into notes` to fail, because the tracker produces more than the 4 notes it should. This shows why the tracker waits before believing a new pitch.
