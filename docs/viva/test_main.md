# engine/tests/test_main.cpp

**Owner: Shared** (Saif's tests cover pitch, encoding, library and trie; Ammar's cover the tree and the matcher)

## What it does

The engine's unit tests. Each test is a plain function; `CHECK(condition)` counts the check and prints the line if it fails, then carries on. `main` runs every test and prints `ok` or `FAIL` for each, then the totals. The current run is **9,116 checks, 0 failures**, in the normal build and in the sanitizer build (`build.bat check`: undefined-behaviour sanitizer plus checked standard containers).

```
build.bat test     build.bat check     npm test (also runs the web tests)
```

The 47 library songs come from `data/songs.json` through `library.inc`, which `scripts/gen-test-library.mjs` generates, so the tests and the page use the same songs.

## What each test proves

| Test | Owner | Checks that |
|---|---|---|
| `testPitch` | Saif | YIN finds 5 tones from A2 to A5 within 0.15 semitone; silence and an empty frame are unvoiced |
| `testNoteTracker` | Saif | C, E, (gap) E, B comes out as 4 notes, including the repeated E |
| `testEncoding` | Saif | the same tune off-key and off-pitch gives the same steps (`USDU`) |
| `testLibraryParser` | Saif | valid and invalid note text; every library song parses to the same pitches the page uses |
| `testTrieExactMatch` | Saif | an exact middle-of-song query is found at the right offset with distance 0 |
| `testTrieMistakes` | Saif | a flat note costs 1, a reversed note costs 2 |
| `testTriePruning` | Saif | a 12-step search visits less than half the trie |
| `testTreeRandom` | Ammar | 6,000 random inserts/removes give the same answers as `std::set`; `validate()` every 50 steps; height ≤ 2·log₂(n+1) |
| `testTreeStaysBalanced` | Ammar | 4,096 sorted inserts stay ≤ 26 levels; removing half, then all, keeps the rules |
| `testTreeOrder` | Ammar | highest score first, ties by smaller id |
| `testTreeSnapshot` | Ammar | the drawn copy has no red-red pairs and a black root |
| `testOffKeyHums` | Ammar | 11 notes from every song, shifted to a random key with a little wobble: ≥ 90% first place |
| `testSkippedAndWrongNote` | Ammar | one note skipped and one a semitone off: ≥ 80% in the top three |
| `testLeaderboard` | Ammar | scores stay sorted, confidence rises with more notes, `reset()` forgets the last hum |
| `testRealAudio` | Ammar | sound to song: tones built in code go through YIN, the note tracker and the matcher; ≥ 5 of 6 first place |

**Be clear about this in the viva:** the hums in these tests are generated (shifted song notes, or tones built from sine waves). That is right for unit tests: each one checks one behaviour with a known answer. The accuracy claims in the report come from the MIR-QBSH real recordings instead (`qbsh_eval.md`).

## Complexity

Not relevant; the whole suite runs in a few seconds.

## Questions to expect

1. **How do you know the red-black tree is correct?** It is compared with `std::set` on 6,000 random operations, and `validate()` checks all five rules many times along the way.
2. **Why are the tests generated if synthetic data "is not scientific"?** Unit tests need known answers, so they use controlled input. Accuracy is measured separately on real recordings.
3. **What does the sanitizer build add?** It traps undefined behaviour (overflow, bad shifts, null use) and `_GLIBCXX_DEBUG` checks every vector index. AddressSanitizer does not link with MinGW on Windows, so this is the closest we can get there.
4. **Why do the matcher tests use thresholds (≥ 90%) and not 100%?** Random key shifts and wobble mean some cases are genuinely hard; the threshold catches a real regression without failing on one unlucky case.
5. **How do you add a test?** Write a function with `CHECK`s and add a `run(...)` line in `main`.

## Change this live

In `testTreeRandom`, change `mt19937 random(7)` to another seed, say `random(2024)`. It must still pass: the tree has to be right for any sequence, not one lucky one. If a change to `rbtree.cpp` breaks it, try a few seeds; `validate()` catches the broken rule within 50 operations.
