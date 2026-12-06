# encoding.h / encoding.cpp

**Owner: Saif**

## What it does

It takes the key out of a melody. Two people humming the same tune start on different notes, but the tune goes up and down in the same places. So we keep only the movements between notes:

```
notes:      C  C  G  G  A      (60 60 67 67 69)
steps:         S  U  S  U
semitones:     0 +7  0 +2
```

## Walkthrough

- `encodeMelody(midi, sameLimit)` looks at each pair of neighbouring notes. The change is `midi[i] - midi[i-1]`. If it is at least `sameLimit`, the step is UP; at most `-sameLimit`, DOWN; otherwise SAME. The raw change is kept too, in `semitones`.
- The `sameLimit` differs by source. Library songs use 0.5 (`library.cpp`) because their notes are whole semitones. Hums use 0.6 (`HUM_SAME_LIMIT` in `matcher.cpp`) because a singer who means to repeat a note often drifts by a few tenths of a semitone.
- `stepsToText` writes the steps as a string like `"SUSU"`. Used for the screen and the tests.

## Complexity

O(n) for n notes: each neighbour pair is looked at once.

## Questions to expect

1. **Why intervals and not the notes themselves?** People hum in any key. Intervals are the same in every key, so no key detection is needed.
2. **Why three symbols (U/D/S) and not the exact interval?** People get the direction right far more often than the size. Coarse symbols make the trie search forgiving. The exact sizes are still used later, for ranking.
3. **Why is `sameLimit` 0.6 for hums and not 0?** A repeated note is never sung at exactly the same pitch. With 0 almost every SAME would become a small U or D.
4. **What is lost?** Rhythm. Two tunes with the same ups and downs but different rhythm look identical here. We accept that because people hum at very different speeds.
5. **How many steps does a melody of n notes give?** n − 1.

## Change this live

In `testEncoding` the off-key tune `{65.3, 67.1, 67.4, 63.9, 72.2}` encodes to `USDU`. Change the 0.6 passed for it to 0.2 and run the tests. The move 67.1 → 67.4 (0.3 semitone) now counts as UP, the text becomes `UUDU`, and the check fails. This is exactly why hums need a wider SAME band than the library.
