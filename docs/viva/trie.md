# trie.h / trie.cpp

**Owner: Saif**

## What it does

All songs live in one tree. Every edge is a step (DOWN, SAME or UP), so a path from the root spells out part of a melody. Songs that share a phrase share the path, and the search walks that shared path only once.

A person can start humming anywhere in a song, so every **suffix** of every song is inserted (the song from step 1, from step 2, and so on), cut off at depth 24. Each node keeps a list of *postings*: "song 4, starting at step 10, passes through here".

The search is fuzzy. It finds every place in every song whose path is within an edit-distance budget of the hum, and it skips whole branches that can no longer get within budget.

## Walkthrough

- `insertSong` loops over every start position (`offset`) and walks down from the root, creating children as needed, for at most `maxDepth` steps. Each node it passes gets a posting `(song, offset)`.
- `createChild` makes a node, gives it an id (the UI uses it), and links it to the parent.
- `~Trie` / `deleteNodes` free the tree, children before the parent; freeing the parent first would lose the pointers to the children. Copying is deleted because two tries would both free the same nodes.
- `replaceCost(a, b)`: 0 if the same, 1 if one of them is SAME (a small move hummed too flat, or a repeat hummed as a small move), 2 if UP and DOWN are swapped. A skipped note and an extra note both cost 2. We count in half points so there are no decimals.
- `search` builds the first row for the root (empty path, so turning nothing into j hum steps costs `2j`), then calls `searchNode` on each child of the root. At the end it sorts the matches, best first.
- `searchNode` is the heart of the file. It is the normal edit-distance table, but each trie node holds **one row** of it. The parent holds the row before it, so going one level down adds one row:
  ```
  row[j] = min( parentRow[j-1] + replaceCost(edge, hum[j-1]),   // match/replace
                parentRow[j]   + 2,                               // song note the hummer skipped
                row[j-1]       + 2 )                              // note the hummer added
  ```
  `row[m]` (the last cell) is the cost of the whole hum against the path to this node. If it is within budget, the node is a match.
- **Pruning.** If the smallest number in the row is above the budget, the whole branch is skipped. Each cell in a child's row is built from cells in this row plus a cost of 0 or more, so the child's smallest value can never be smaller than this row's smallest value.
- `recordMatches` turns the postings at a matched node into `TrieMatch`es. The same `(song, offset)` can match at several depths; `matchIndex[song][offset]` remembers where it is in the list, so only the cheapest (and on a tie, the shortest) is kept, with no searching.

### The example to draw on the board

Song path U U D S, hum U S D S:

| Node | – | U | S | D | S | smallest |
|---|---|---|---|---|---|---|
| root | 0 | 2 | 4 | 6 | 8 | |
| U | 2 | 0 | 2 | 4 | 6 | 0 |
| U U | 4 | 2 | 1 | 3 | 5 | 1 |
| U U D | 6 | 4 | 3 | 1 | 3 | 1 |
| U U D S | 8 | 6 | 4 | 3 | **1** | 1 |

Distance 1 = half a mistake (one U hummed as S).

## Complexity

| Operation | Time | Why |
|---|---|---|
| `insertSong` | O(n × D) | n suffixes, each at most D = 24 steps deep |
| Memory | O(N × D) nodes and postings in the worst case | N = total steps in the library |
| `search` | O(V × m) | V = nodes visited, m = hum steps (at most 18); one row of m+1 cells per node |
| Brute force for comparison | O(N × D × m) | every start position in every song, no sharing |

Measured: 47 songs make a trie of 8,183 nodes; the 48 MIR-QBSH songs make 34,486. In the benchmark the search visits 28% of the nodes at 48 songs and 7% at 7,680 songs, and is 3.7× faster than brute force at 7,680 songs. At 48 songs it is no faster (see `docs/results.md`).

## Questions to expect

1. **Why a trie and not a hash table?** A hash table only finds exact strings. A hum is never exact.
2. **Why insert every suffix?** People do not always start at the beginning. Without suffixes, mid-song hums found 13 of 47 songs instead of 47 (measured on the test suite).
3. **Why can a branch be pruned?** Moving down only adds costs of 0 or more, so no cell in a child's row can be smaller than the smallest cell in its parent's row.
4. **Why cut at depth 24?** We search with at most 18 steps (`QUERY_WINDOW`); a few extra levels leave room for extra notes. Deeper levels would only add nodes.
5. **Why is a flat note (SAME vs U/D) half price?** It is the most common singing error, and it is a small one. Swapping UP and DOWN is a real mistake.
6. **Why pointers in an array of 3 and not a map?** There are exactly three possible edges, and the enum gives the index.

## Change this live

In `searchNode`, comment out the `return;` inside `if (smallest > budget)` and run `build.bat test`. The same songs are still found, but `trie: pruning skips most of the tree` fails because the search now visits every node (8,182 instead of about 1,081 in that test). The answer does not change, only the work does. That is the whole point of pruning.
