# Engine guide

For Saif and Ammar. Read the files in this order, with this page open next to them. Everything is in `engine/`, and nothing is hidden anywhere else.

## Who owns what

| File | Owner | What it does |
|---|---|---|
| `types.h` | both | Structs that cross between the two halves |
| `pitch.h/.cpp` | Saif | Sound to frequency, frequency to notes |
| `encoding.h/.cpp` | Saif | Notes to DOWN / SAME / UP steps |
| `trie.h/.cpp` | Saif | Stores all songs, fuzzy search |
| `library.h/.cpp` | Saif | Reads note text, loads songs into the trie |
| `rbtree.h/.cpp` | Ammar | The red-black tree |
| `matcher.h/.cpp` | Ammar (pair on it) | Runs everything, scores songs, keeps the top 5 |
| `bindings.cpp` | Ammar | What JavaScript is allowed to call |
| `tests/test_main.cpp` | both | One test per part, grouped by owner |

The meeting point is one line in `Matcher::search`: `trie.search(...)` returns a list of `TrieMatch` (song, offset, length, distance). Saif's half ends there and Ammar's begins.

## What happens when you hum one note

```
JavaScript sends a piece of sound (about 94 times a second)
  Matcher::pushFrame
    PitchDetector::detect        -> a frequency
    NoteTracker::addFrame        -> true when a note has just ended
      Matcher::search            (only when a note ended)
        buildQuery               -> last 18 steps of the hum
        Trie::search             -> list of TrieMatch        <- Saif | Ammar ->
        scoreMatches             -> one Candidate per song
        updateRanking            -> remove / insert in the red-black tree
        readTop                  -> best five
        computeConfidence        -> 0 to 1
JavaScript calls outcome() and draws it
```

## Saif's half

### pitch.cpp

| Function | In one sentence |
|---|---|
| `PitchDetector::detect` | Runs the four steps below and returns the frequency. |
| `fillDifference` | For each lag, adds up (sample − shifted sample)². O(window × maxLag). |
| `normaliseDifference` | Divides by the running average, so loud and quiet hums look alike. |
| `findBestLag` | Takes the first good dip. The deepest one could be an octave too low. |
| `refineLag` | Fits a parabola to find the dip between two samples. |
| `NoteTracker::addFrame` | Decides: silence, same note again, still the same note, or a new pitch. |
| `handleNewPitch` | Believes a new pitch only after 3 frames in a row. |
| `startNote` / `endNote` | Begin a note; finish it and drop it if it is under 70 ms. |
| `currentPitch` | Median of the last 15 frames. |

The proposal says autocorrelation. This is the YIN version: it subtracts the shifted copy where plain autocorrelation multiplies it, so we look for a dip and not a peak. Same idea.

### encoding.cpp

`encodeMelody` subtracts neighbouring notes. Adding a constant to every note (a different key) cancels out in the subtraction, and that is the whole reason key does not matter. Songs use a limit of 0.5 semitone for SAME and hums use 0.6.

### trie.cpp

| Function | In one sentence |
|---|---|
| `insertSong` | Inserts every suffix, cut at depth 24. O(n × 24) for n steps. |
| `createChild` | Makes a node and links it to its parent. |
| `search` | Clears the last search, builds the first row, starts at the root's children. |
| `searchNode` | Computes this node's row, then prunes, matches, or goes on to the children. |
| `recordMatches` | Saves the songs at this node, keeping only the cheapest for each place. |
| `deleteNodes` | Frees the tree, children before parent. |

**The one thing to be able to draw on a board.** The song path is U U D S and the hum is U S D S. Costs: missing 2, extra 2, replace 0 / 1 / 2.

| Node reached | – | U | S | D | S | smallest |
|---|---|---|---|---|---|---|
| root | 0 | 2 | 4 | 6 | 8 | |
| U | 2 | 0 | 2 | 4 | 6 | 0 |
| U U | 4 | 2 | 1 | 3 | 5 | 1 |
| U U D | 6 | 4 | 3 | 1 | 3 | 1 |
| U U D S | 8 | 6 | 4 | 3 | **1** | 1 |

The last cell is the answer: distance 1, which is half a mistake (U hummed as S). If "smallest" is ever above the budget, the branch is cut, because the numbers below can only be equal or larger.

### library.cpp

`parseNote` reads `"D#5/0.5"` one character at a time: letter, sharp or flat, octave, slash, beats. `parseNotes` splits a line at the spaces. `addSong` encodes the song and puts it in the trie.

## Ammar's half

### rbtree.cpp

| Function | In one sentence |
|---|---|
| `comesBefore` | The sort order: higher score first, then smaller song id. |
| `rotateLeft` / `rotateRight` | Change the shape but keep the order. O(1). |
| `insert` | Normal BST insert as a red node, then repair. |
| `fixAfterInsert` | Three cases: red uncle, bent line, straight line. |
| `remove` | Normal BST delete. Repairs only if a black node was lost. |
| `fixAfterRemove` | Four cases, all about the sibling. |
| `replaceNode` | Puts one node in another's place. |
| `topK` | In-order walk that stops after k keys. O(log n + k). |
| `validate` | Checks all five rules. The tests call it constantly. |
| `snapshot` | Copies the tree into a list so the page can draw it. |

`NIL` is one shared black node used for every empty leaf. Without it, every repair case would need extra `nullptr` checks.

### matcher.cpp

| Function | In one sentence |
|---|---|
| `pushFrame` / `pushNote` / `endInput` | The three ways input arrives. |
| `search` | The whole pipeline, in order. Read this one first. |
| `budgetFor` | Allowed mistakes: about one for every four steps, between 1 and 7. |
| `scoreMatches` | 45% contour + 55% interval sizes, best match kept per song. |
| `intervalScore` | Edit distance again, on the jump sizes. O(m²), keeps two rows only. |
| `updateRanking` | A changed score means remove the old key, insert the new one. |
| `computeConfidence` | Lead over second place, quality of first place, length of the hum. |

Why remove and insert again, and not just change the score inside the node? The node would then be in the wrong place and the tree would no longer be sorted.

### bindings.cpp

Every public function of `Engine` is listed again at the bottom in `EMSCRIPTEN_BINDINGS`. The JavaScript side of the same list is `src/engine/types.ts`. The build is `npm run build:engine`, and its flags are in `scripts/build-engine.mjs`. There is no CMake file, since one `em++` command is enough.

## Complexity

| Operation | Time |
|---|---|
| One sound frame | O(window × maxLag) |
| Insert a song of n steps in the trie | O(n × D), D = 24 |
| Fuzzy search | O(V × m), V = nodes visited, m = steps hummed (18 at most) |
| Score one match | O(m²) |
| Red-black insert, remove, find | O(log c), c = songs on the board |
| Read the top k | O(log c + k) |

Honest answer if you are asked: with 47 songs a sorted array would be just as fast. The tree pays off with many candidates, because it never sorts everything again.

## Changing things safely

```
npm run test:engine     after every C++ change, takes seconds
npm run build:engine    then this, so the website gets the change
npm run dev             look at it
```

If it breaks and you cannot see why, `git diff` shows what you changed and `git checkout engine/trie.cpp` puts that file back.

| You want to | Change |
|---|---|
| Add or delete a song | `data/songs.json` only |
| Show a top 10 | `TOP_COUNT` in `matcher.cpp` |
| Change the score mix | `CONTOUR_WEIGHT`, `INTERVAL_WEIGHT` in `matcher.cpp` (keep the sum at 1) |
| Change mistake costs | `MISSING_NOTE_COST`, `EXTRA_NOTE_COST`, `replaceCost` in `trie.cpp` |
| Allow more or fewer mistakes | `budgetFor` in `matcher.cpp` |
| Detect lower or higher voices | `LOWEST_HZ`, `HIGHEST_HZ` in `pitch.cpp` |
| Add a value for the page to show | the struct in `matcher.h`, a `set(...)` in `bindings.cpp`, the type in `src/engine/types.ts` |
| Add a function JavaScript can call | `Engine` and `EMSCRIPTEN_BINDINGS` in `bindings.cpp`, then `types.ts` |

## "What if we removed this?"

Each of these was tried on the test suite. They make good demo answers.

| Removed | Result |
|---|---|
| Pruning | Same songs found, but 8,182 nodes visited instead of 1,081 |
| Suffixes (only song beginnings stored) | Trie shrinks from 8,183 to 887 nodes, but mid-song hums find 13 of 47 songs instead of 47 |
| Interval scoring (contour only) | 45 of 47 first places instead of 47. With a skipped and a wrong note, 41 of 47 in the top three |
| Splitting repeated notes | Songs found from real audio drop from 6 of 6 to 3 of 6 |
| Cheap SAME mistakes (cost 2, not 1) | Still 47 of 47 here, and fewer nodes visited (360), but a slightly flat note now counts as fully wrong |
| `fixAfterInsert` or `fixAfterRemove` | `validate()` fails at once: the tree is no longer red-black |
| Top 5 changed to top 10 | Nothing breaks |

## Questions to expect

1. Why a trie and not a hash table? A hash table only finds exact strings. A hum is never exact.
2. Why insert every suffix? People do not always start at the first note.
3. Why can a branch be pruned? No number in a child's row is smaller than the smallest in its parent's row.
4. Why red-black and not a plain BST? Scores can arrive in sorted order, and then a plain BST is a linked list.
5. Why not AVL? AVL is stricter and rotates more. We remove and insert all the time.
6. Why does a new node start red? A black one would break rule 5 on the spot.
7. What is the weakest part? Turning a noisy hum into clean notes. If that is wrong, the search is given the wrong question.
