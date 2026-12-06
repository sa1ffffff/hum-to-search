# rbtree.h / rbtree.cpp

**Owner: Ammar**

## What it does

It is the leaderboard. Every song the trie found sits in a red-black tree, sorted by score, best song on the far left. As the user hums, scores change after every note; a changed score is one remove plus one insert, both O(log n). Reading the top 5 is an in-order walk that stops after 5 keys.

It follows CLRS (*Introduction to Algorithms*), chapter 13.

## The five rules

1. Every node is red or black.
2. The root is black.
3. The empty leaves (NIL) are black.
4. A red node never has a red child.
5. Every path from a node down to a leaf has the same number of black nodes.

Rules 4 and 5 together mean the longest path is at most twice the shortest, so the height is at most 2·log₂(n + 1).

## Walkthrough

- `RankKey { score, song }` and `comesBefore`. Higher score first; equal scores, smaller song id first. The song id is in the key so two songs with the same score are never "equal", and `remove` can find exactly the right one.
- `NIL`. One shared black node stands for every empty leaf. Every repair case reads the colour of a child or uncle; with NIL those reads always work and no `nullptr` checks are needed.
- `rotateLeft` / `rotateRight`. Change the shape but keep the in-order sequence (a, x, b, y, c). Only three links move, so O(1).
- `insert`. Normal BST insert, then colour the new node **red**: a black node would add one black to some paths and break rule 5 at once, while a red one can only break rule 2 (it is the root) or rule 4 (its parent is red). Then `fixAfterInsert`.
- `fixAfterInsert`. While the parent is red:
  - Case 1, red uncle: recolour parent and uncle black, grandparent red, and move the problem two levels up.
  - Case 2, black uncle and a "bent line" (node is an inner child): rotate the parent to make it a straight line, which is case 3.
  - Case 3, straight line: recolour and rotate the grandparent. Done.
  - The second half of the function is the mirror image. Finally the root is set black (rule 2).
- `remove`. Normal BST delete. With two children, the next key in order (`smallestUnder(target->right)`) takes the target's place and colour. `lostColor` remembers which colour actually left the tree. Losing a red node breaks nothing; losing a black one makes some paths one black short, so `fixAfterRemove` runs.
- `fixAfterRemove`. The node `x` carries an "extra black". Four cases, all about the sibling `w`:
  - Case 1, red sibling: rotate so the sibling becomes black (turns into case 2, 3 or 4).
  - Case 2, black sibling with two black children: make the sibling red and move the problem up.
  - Case 3, black sibling, near child red, far child black: rotate the sibling to turn it into case 4.
  - Case 4, black sibling, far child red: one rotation at the parent, recolour, done.
- `topK(k)`. In-order walk (left, node, right) that stops once it has k keys.
- `validate`. Checks rules 2 and 3, the sorted order and the size, then `checkNode` checks rules 4 and 5 and the parent pointers. It returns the black height or -1. The tests call it all the time.
- `snapshot`. Copies the tree into a flat list for the screen. It stores the child positions after the recursive calls return, because `out` can reallocate during the calls and a reference into it would dangle.

## Complexity

| Operation | Time | Why |
|---|---|---|
| `insert`, `remove`, `find` | O(log n) | height ≤ 2·log₂(n+1); at most 2 rotations per insert, 3 per remove |
| `topK(k)` | O(log n + k) | walk down the left side, then k steps in order |
| `validate`, `snapshot` | O(n) | visit every node |

Measured (bench): at 100 candidates a sorted array is faster (0.18 vs 0.25 µs per update). From 1,000 candidates the tree wins, and at 1,000,000 it is 355× faster (2.5 µs vs 896 µs). Our app has at most 47 candidates, so honestly a sorted array would do there. See `docs/results.md`.

## Questions to expect

1. **Why red-black and not a plain BST?** Scores can arrive in sorted order, and then a plain BST becomes a linked list (4096 levels for 4096 keys). The test `rbtree: sorted input stays balanced` checks the height stays ≤ 26.
2. **Why not AVL?** AVL is more strictly balanced, so it rotates more on insert and delete. We remove and insert on every score change, so fewer rotations suit us; reads are only the top 5.
3. **Why does a new node start red?** A black node would break rule 5 immediately; a red one breaks at most rule 2 or 4, which the fix-up repairs locally.
4. **Why is the song id part of the key?** Two songs can have the same score. Without the id they would be duplicates, and `remove` might delete the wrong song.
5. **Why remove and re-insert instead of changing the score in place?** The node's position depends on its score. Changing it in place would leave the tree out of order.
6. **How do you know it is correct?** `testTreeRandom` does 6,000 random inserts and removes and compares every answer with `std::set`, calling `validate()` every 50 steps.

## Change this live

In `fixAfterInsert`, comment out the line `setColor(uncle, BLACK);` in the first case 1 block and run `build.bat test`. Expect `validate()` to fail in the random test and the sorted-input test: two red nodes end up parent and child (rule 4), or the black counts differ (rule 5). This shows that every line in the case table has a job.
