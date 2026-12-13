# eval/qbsh_eval.cpp

**Owner: Ammar**

## What it does

It tests the engine on real people humming. The data is the MIR-QBSH corpus (Jyh-Shing Roger Jang, MIR Lab, National Tsing Hua University): 48 songs as MIDI files and 4,431 recordings by about 195 people, made between 2003 and 2009. Every recording starts at the beginning of its song.

It loads the 48 songs into a `Matcher`, runs every recording through it, and records where the right song came in the ranking. This answers the professor's point that synthetic data is not scientific: every number in `docs/results.md` comes from these real recordings.

```
build.bat eval
qbsh_eval <corpus folder> [audio|pitch|both] [tolerance] [--list out.csv]
```

## Walkthrough

- `loadSongs` reads every `.mid` file in `midiFile/` (sorted, so ids are always the same) with `MidiReader` and adds it. The song name is the file name, e.g. `00013`.
- `findQueries` walks `waveFile/` recursively. A recording `.../year/person/00013.wav` belongs to song `00013`. The year is the grandparent folder. If a `.pv` file sits next to it, it is used for pitch mode.
- Two ways to run each recording:
  - `runAudio` (audio mode): the WAV goes through **our own** pitch detector, in 43 ms frames with a new frame every quarter frame, exactly as the browser does.
  - `runPitch` (pitch mode): uses the corpus's hand-labelled pitch track (`.pv`, one value every 32 ms, in semitones, 0 = silence) instead of our detector, but still our note tracker and matcher.
  Comparing the two shows how much is lost in pitch detection versus in matching.
- `rankOf` asks the tree for its top 10 (`topK(10)`) and returns the right song's position, or 0 if it is not there.
- `Score` keeps running totals: hits at each rank, misses, the sum of 1/rank (for MRR) and the time.
- Output: top-1, top-3, top-5, top-10 accuracy, MRR, % missed, ms per query, and a breakdown by recording year. `--list` writes every recording's rank to a CSV, so any number can be checked by hand.

## The measures

- **Top-k accuracy**: the share of recordings where the right song is in the first k.
- **MRR (mean reciprocal rank)**: the average of 1/rank (0 if not in the top 10). 1.0 means always first; 0.5 means on average second.

## Complexity

O(R × per-recording cost). About 46 ms per recording in audio mode (timing varies between runs; the ranks do not), so the full run (both modes, 4,431 recordings each) takes about 10 minutes.

## Results (tolerance 1.0, 48 songs, trie of 34,486 nodes)

| Mode | Top 1 | Top 3 | Top 5 | Top 10 | MRR | ms/query |
|---|---|---|---|---|---|---|
| audio (our detector) | 61.8% | 73.9% | 78.8% | 85.2% | 0.691 | 45.7 |
| pitch (labelled .pv) | 52.1% | 66.2% | 73.1% | 81.8% | 0.611 | 22.3 |

## Questions to expect

1. **Why is this data "real"?** Each recording is a real person humming or singing into a microphone. We did not generate or edit any of them.
2. **Why is pitch mode worse than audio mode, if the pitch is hand-labelled?** The `.pv` track has one value per 32 ms, but our note tracker was tuned for about 11 ms frames (3 frames to confirm a note, 3 frames of silence). At 32 ms that means 96 ms before a change counts, so short notes are lost. We report it as it is rather than tune the tracker to the test data.
3. **Is 48 songs a fair test?** It is small. The MIREX contest added 2,000 extra songs as distractors. Our numbers are on the 48 only, and that is stated in the results.
4. **How do you know the evaluation code is right?** The CSV lists every recording and its rank; a single recording can be re-run and checked. The MIDI and WAV readers are small enough to read in full.
5. **Why top 10?** MIREX query-by-humming scores the top 10. Our tree returns any k without change.
6. **Where did the data come from?** The official link (mirlab.org) is dead; we used the Internet Archive copy of the same file (snapshot of 29 April 2015, 116,915,248 bytes). It is not committed to git.

## Change this live

Run `build\qbsh_eval.exe data\external\MIR-QBSH-corpus audio 0.5` (half the mistake budget). Fewer matches pass the trie, so expect top-10 to fall and more recordings to be missed, while each query gets a little faster. Then try `1.5`. This shows the trade-off the tolerance controls, on real data.
