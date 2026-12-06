# matcher.h / matcher.cpp

**Owner: Ammar** (both should know it: this is where the two halves meet)

## What it does

It owns every other part and runs the pipeline each time a new note is finished:

```
notes -> encode the last 18 steps -> trie search -> score each match -> update the red-black tree -> top 5 + confidence
```

## Walkthrough

### Input

- `pushFrame(samples, sampleRate, timeMs)`: one frame of microphone sound. Runs the pitch detector, builds a `Frame` and gives it to the note tracker. Loudness is taken from the newest quarter of the frame only, so the short gap in "da-da" is not averaged away. When the tracker reports a finished note, it is added and `search()` runs.
- `pushNote(midi, start, duration)`: an exact note from the on-screen piano or from the MIR-QBSH pitch files. Skips pitch detection.
- `endInput()`: the user stopped. Finishes the note in progress and searches once more.
- `reset()`: clears the notes, the tracker and the tree for a new hum. The result's version number keeps counting so the page knows something changed.

### `search()`, read this one first

1. `buildQuery` takes the last 19 notes (18 steps, `QUERY_WINDOW`) and encodes them with `HUM_SAME_LIMIT = 0.6`. Only the recent part is searched so the cost does not grow with the length of the hum.
2. Fewer than 3 steps (`MIN_QUERY_STEPS`) would match almost everything, so nothing is searched.
3. `budgetFor(steps)` = `round(0.5 × steps × tolerance)`, kept between 2 and 14 half points. That is about one full mistake per four steps.
4. `trie.search` returns every place within budget.
5. `scoreMatches` scores them and keeps the best per song.
6. `updateRanking` brings the tree up to date. The tree's counters are read before and after, so the screen can show how many inserts, removes, rotations and recolours this search caused.
7. `readTop` and `computeConfidence` fill in what the screen shows.

### Scoring

- **Contour score** = `1 − distance / (2m)`, from the trie's edit distance (m = hum steps; 2m is the worst case).
- **Interval score** (`intervalScore`). U/D/S cannot tell a jump of 2 from a jump of 7. So for each match we run a second edit distance, on the real semitone sizes: replacing one jump with another costs `min(|difference|, 4) / 4` (4 or more semitones off counts as fully wrong), a skipped or added note costs 0.75. It keeps only two rows, not a table. The song may continue after the hum stops, so the smallest value in the last row is used (any end point is fine).
- **Final score** = 0.45 × contour + 0.55 × interval. Intervals get a little more weight because they separate songs with the same contour.

### Leaderboard

`updateRanking` makes the tree agree with the new scores without rebuilding it:

1. Songs that no longer match are removed.
2. New songs are inserted; songs whose score changed are removed with their **old** key (that is why `board[song]` keeps the old score) and inserted with the new one. Unchanged songs are left alone.

### Confidence

Three things, each scaled to 0..1: how far first place is ahead of second (`lead`, full at 0.2), how good first place is (`quality`, from 0.55 to 0.9), and how much has been hummed (`length`, full at 11 steps). Confidence = length × (0.55 × lead + 0.45 × quality). So a short hum is never "sure", however good it looks.

## Complexity

| Operation | Time | Why |
|---|---|---|
| `buildQuery` | O(1) | at most 19 notes |
| Trie search | O(V × m) | see trie.md |
| `scoreMatches` | O(M × m²) | M matches, one interval DP each, both dimensions ≤ m + 4 |
| `updateRanking` | O(S + C log C) | S songs scanned, C changed songs, each a remove + insert |
| `readTop` | O(log C + 5) | `topK` |

On MIR-QBSH (48 songs) one whole recording, sound to answer, takes about 46 ms on average.

## Questions to expect

1. **Why search only the last 18 steps?** It keeps each search cheap and the trie shallow, and recent notes are what changes the answer.
2. **Why two scores?** The contour is forgiving, which is right for finding candidates. The interval sizes are precise, which is right for ordering them. Contour only gave 45 of 47 first places instead of 47 in the tests.
3. **Why does the budget grow with the hum?** A longer hum has more chances for mistakes. A fixed budget would either reject long hums or accept everything for short ones.
4. **Why remove with the old score?** The tree is ordered by score. To find the old node you need the key it was stored under.
5. **Why is `TOP_COUNT` 5?** It fits on screen. The evaluation asks the tree for 10 (`topK(10)`) without any change to the tree.
6. **What does tolerance do?** It scales the budget. 1.0 is what all results use.

## Change this live

Set `CONTOUR_WEIGHT = 1.0f` and `INTERVAL_WEIGHT = 0.0f` (contour only) and run `build.bat test`. The matcher tests get worse: in our earlier run, 45 of 47 first places instead of 47, and 41 of 47 in the top three with a skipped and a wrong note. The red-black tree tests still pass, because the tree does not care how scores are made.
