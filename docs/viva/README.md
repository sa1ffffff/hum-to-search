# Viva notes

One file per source file. Each one has: owner, what the file does, a walkthrough of the important functions, complexity, likely questions with answers, and one "change this live" exercise.

Before trying a "change this live" exercise, make sure the tree is clean (`git status`). After it, put the file back with `git checkout <file>`.

| File | Owner | Notes |
|---|---|---|
| `engine/types.h` | Shared | [types.md](types.md) |
| `engine/pitch.h/.cpp` | Saif | [pitch.md](pitch.md) |
| `engine/encoding.h/.cpp` | Saif | [encoding.md](encoding.md) |
| `engine/trie.h/.cpp` | Saif | [trie.md](trie.md) |
| `engine/library.h/.cpp` | Saif | [library.md](library.md) |
| `eval/MidiFile.h` | Saif | [MidiFile.md](MidiFile.md) |
| `eval/WavFile.h` | Saif | [WavFile.md](WavFile.md) |
| `engine/rbtree.h/.cpp` | Ammar | [rbtree.md](rbtree.md) |
| `engine/matcher.h/.cpp` | Ammar | [matcher.md](matcher.md) |
| `engine/bindings.cpp` | Ammar | [bindings.md](bindings.md) |
| `eval/qbsh_eval.cpp` | Ammar | [qbsh_eval.md](qbsh_eval.md) |
| `bench/bench.cpp` | Ammar | [bench.md](bench.md) |
| `engine/tests/test_main.cpp` | Shared | [test_main.md](test_main.md) |

The whole pipeline in one line:

```
microphone -> PitchDetector (YIN) -> NoteTracker -> encodeMelody (U/D/S + semitones)
  -> Trie::search (edit distance, pruned) -> Matcher::scoreMatches (semitone DP)
  -> RBTree (leaderboard) -> top 5 on screen
```

Saif owns everything up to and including the trie. Ammar owns everything after it. `types.h` is the contract between the two halves, and `matcher.cpp` is where they meet, so both of you should be able to explain it.
