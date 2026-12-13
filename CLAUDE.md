# Hum-to-Search

DSA semester project (NUST SEECS, Professor Aimal Tariq Rextin). Group: Saifullah Waseem (Saif, CMS 545589) and Ammar Alam.

A query-by-humming search engine: the user hums a tune, the program names the song. The C++17 engine (pitch detection, interval encoding, suffix trie with fuzzy edit-distance search, red-black tree leaderboard) is compiled to WebAssembly; a React + TypeScript page captures the microphone and draws the trie and the tree live.

The assignment brief: DSA must do the real work; use C++ unless there is a solid reason not to (ours: the browser UI needs Web Audio, so only capture and drawing are TypeScript; every data structure and algorithm is C++). The professor's main criticism of our earlier idea was "synthetic data is not scientific", so every claim in this project must be backed by real data or real measurements.

Design and complexity: `docs/REPORT.md`. Function-by-function engine guide: `docs/ENGINE_GUIDE.md`. Results: `docs/results.md`.

## Who reads this code

Saif and Ammar must explain every line in a viva to the professor. So:

- Keep the code simple and readable, like a careful student wrote it by hand.
- Every design choice should be explainable in one or two sentences.
- Prefer the plain way over the clever way.

## Code style (light)

Guidelines, not hard rules:

- C++17. The standard library is fine wherever it makes code shorter and clearer, except for the two structures the project is about: the trie and the red-black tree stay hand-written (the tests compare the tree against `std::set`).
- Short comments where they help, the way a normal developer writes them. Long explanations go in `docs/viva/`.
- Keep functions small (split anything much past ~40 lines).
- Plain names. Classes in PascalCase, functions and variables in camelCase.
- Every source file says its owner in its first comment line: `(SAIF)`, `(AMMAR)` or `(SHARED)`.

## Layout and ownership

```
engine/                     C++ engine (also compiled to WebAssembly)
  types.h                   Shared  structs that cross between the two halves
  pitch.h/.cpp              Saif    YIN pitch detection, note segmentation
  encoding.h/.cpp           Saif    notes -> DOWN/SAME/UP steps + semitones
  trie.h/.cpp               Saif    suffix trie, fuzzy edit-distance search
  library.h/.cpp            Saif    note text parsing, loads songs into the trie
  rbtree.h/.cpp             Ammar   red-black tree (CLRS ch. 13)
  matcher.h/.cpp            Ammar   runs the pipeline, scores, ranks, confidence
  bindings.cpp              Ammar   what JavaScript may call (Emscripten)
  tests/test_main.cpp       Shared  native tests, grouped by owner
eval/                       real-data evaluation
  MidiFile.h, WavFile.h     Saif    read MIR-QBSH MIDI melodies and WAV recordings
  qbsh_eval.cpp             Ammar   runs all 4431 MIR-QBSH hums, reports top-k and MRR
bench/bench.cpp             Ammar   trie vs brute force, red-black tree vs sorted array
src/                        Shared  React + TypeScript UI, audio capture
data/songs.json                     the app's 47-song library (public-domain melodies)
data/external/                      downloaded corpora, never committed
docs/viva/                          one .md per source file
```

## Data

- App library: 47 public-domain melodies transcribed by hand (`data/songs.json`). Only add public-domain melodies.
- Evaluation: MIR-QBSH corpus, 48 songs (MIDI) and 4431 real hummed/sung recordings (8 kHz, 8-bit) from about 195 people, recorded 2003-2009. Cite as: Jyh-Shing Roger Jang, "MIR-QBSH Corpus", MIR Lab, CS Dept, Tsing Hua Univ, Taiwan. The official link (mirlab.org/dataSet/public/MIR-QBSH-corpus.rar) is dead; we used the Internet Archive copy of that same URL (snapshot 2015-04-29, 116,915,248 bytes). It lives in `data/external/` and is git-ignored.
- Never present generated data as real. Generated variants are fine for unit tests, but results in the report come from MIR-QBSH or from timing runs.

## Build

Windows machine: g++ 15.2 (MSYS2 ucrt64), `mingw32-make`, Node 20+, Emscripten at `C:\Users\losta\emsdk`. Do not install anything without asking Saif.

- `build.bat` / `Makefile`: `test` (engine tests), `check` (UBSan in trap mode + `-D_GLIBCXX_DEBUG`; AddressSanitizer does not link on MinGW), `bench`, `eval`. Binaries are linked `-static` (without it MinGW executables exit with code 127).
- `npm test` runs the engine tests plus the web tests; `npm run build:engine` rebuilds the WebAssembly; `npm run dev` starts the app.

## Testing rules

- Run `build.bat test`, `build.bat check` and `npm test` after every change to the engine. Never report work as done with a failing test.
- Any change to matching or pitch detection must be re-run on MIR-QBSH (`build.bat eval`, about 10 minutes) and the numbers in `docs/results.md` updated.

## Viva docs

For every source file, `docs/viva/<FileName>.md`:

- Owner at the top.
- What the file does, in plain words.
- A walkthrough of each important function, explaining why each step exists.
- Complexity of the main operations, with a one-line reason.
- 4-6 questions the professor is likely to ask, with short, correct answers.
- One "change this live" exercise and what would happen.

Plain, human English. No marketing tone, no filler.

## Working rules

- Commit and push when a piece of work is done. Short, clear commit messages.
- Do not add features that are not described here or in `docs/REPORT.md` without asking.
- If something in the design turns out to be wrong, stop and explain the problem and a fix before changing it.
- Report results honestly, including where the data structures do not beat the simple approach (see the benchmark).
