# types.h

**Owner: Shared (Saif + Ammar)**

## What it does

It holds the small structs that pass from one half of the engine to the other. Saif's code (pitch, encoding, trie) produces them and Ammar's code (matcher, tree, bindings) consumes them. Because the structs are agreed in one place, each of us could write our half without waiting for the other.

## Walkthrough

- `enum Step { DOWN = 0, SAME = 1, UP = 2 }`. The three moves a tune can make between two notes. The numbers are not decoration: the trie uses them directly as the child index, so `node->child[UP]` is `child[2]`. That is why `STEP_COUNT` is 3.
- `Note`. One sung note: `midi` (60 = middle C, +1 per semitone), start and duration in ms. `midi` is a `float` because people sing between the notes, for example 60.3.
- `EncodedMelody`. A melody with the key removed. `steps` holds the direction (U/D/S) and `semitones` holds the real size of each jump. Five notes give four steps, because a step sits between two notes.
- `TrieMatch`. What the trie hands to the matcher: song, the step where the match starts (`offset`), how many song steps it used (`length`), and the edit distance in half points.
- `Candidate`. A song after scoring: the final score plus the two parts it is made of (`contourScore`, `intervalScore`). This is one row of the leaderboard.
- `TrieVisit`, `VisitState`, `TrieStats`. Only for the drawing on screen: which trie nodes the search looked at, and whether each one was pruned, matched, or stayed alive.

## Complexity

Nothing runs here. It is declarations only.

## Questions to expect

1. **Why is `Step` an enum with fixed numbers?** So it can index the child array of a trie node directly. No map or switch is needed.
2. **Why is `midi` a float and not an int?** A hum is rarely exactly on a note. Rounding too early would throw away information the interval scoring uses.
3. **Why keep both `steps` and `semitones`?** Steps are coarse and forgiving, so they are good for the fast trie search. Semitones are exact, so they are good for ranking the few songs the trie found.
4. **Why is `distance` an int counted in half points?** So the costs 0, 1 and 2 (no mistake, half a mistake, a full mistake) need no decimals and the comparison with the budget is exact.
5. **What happens if one of you changes a struct here?** Both halves are compiled against it, so the other side must be told. Bindings and `src/engine/types.ts` may need the same change.

## Change this live

Add a field `int votes = 0;` to `Candidate` and run `build.bat test`. Everything still compiles and passes, because nothing reads the new field yet. To show it in the browser you would also need a `set("votes", ...)` in `candidateToJs` (bindings.cpp) and the field in `src/engine/types.ts`. This shows why `types.h` is called the contract.
