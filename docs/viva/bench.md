# bench/bench.cpp

**Owner: Ammar**

## What it does

It measures the two claims the design rests on:

1. Searching the trie is cheaper than checking every song one by one, because songs that share a phrase share the work.
2. A red-black tree leaderboard makes a score change O(log c), where a sorted array costs O(c).

To get large libraries it makes random melodies (a random walk of notes). That is fine here: this is a timing test, and the timing depends only on the size of the data, not on whether the tunes are real. Accuracy results never use generated data; they come from MIR-QBSH.

```
build.bat bench          (largest library 20,000 songs by default)
```

## Walkthrough

- `randomSong`: 30 notes, each moving -4..+4 semitones from the last, encoded like a library song.
- `makeQuery`: 12 steps cut from a random song, with one step changed, like a real hum with one mistake.
- `bruteForce`: the obvious way. For every song and every start position, run the **same** edit-distance rows the trie runs, with the same costs, depth limit and early stop. The only difference is no sharing between songs. So the comparison is fair: it measures the trie, not a weaker algorithm.
- `benchTrie`: for 48, 480, 1,920 and 7,680 songs, times 20 queries both ways and reports the speed-up and the share of trie nodes visited.
- `benchRanking`: for 100 to 1,000,000 candidates, 20,000 random score changes. The tree does remove + insert. The array finds the old key with `lower_bound`, erases it, and inserts the new key at `upper_bound`, which shifts on average half the array. With 100,000 or more candidates the array does only 2,000 changes, because it is too slow for all of them; results are per update, so they stay comparable.

## Results (this machine)

| Songs | Trie ms | Brute ms | Speed-up | Nodes visited |
|---|---|---|---|---|
| 48 | 0.873 | 0.845 | 1.0× | 28.2% |
| 480 | 4.618 | 6.724 | 1.5× | 17.4% |
| 1,920 | 13.438 | 27.414 | 2.0× | 11.1% |
| 7,680 | 29.580 | 109.614 | 3.7× | 7.0% |

| Candidates | Tree µs/update | Array µs/update | Speed-up | Tree height |
|---|---|---|---|---|
| 100 | 0.246 | 0.181 | 0.7× | 8 |
| 1,000 | 0.327 | 0.358 | 1.1× | 13 |
| 10,000 | 0.491 | 2.128 | 4.3× | 16 |
| 100,000 | 0.911 | 27.982 | 30.7× | 20 |
| 1,000,000 | 2.524 | 895.701 | 354.9× | 25 |

**The honest reading:** at the size of our app (47 songs) neither structure beats the simple approach. The trie is no faster at 48 songs and the sorted array is faster at 100 candidates. Both pay off as the data grows, and the gap grows the way the complexity says it should.

## Complexity of what is measured

- Trie: O(V × m) with V = nodes visited; brute force: O(N × D × m). V/N keeps shrinking as the library grows, because more songs share each prefix.
- Tree: O(log c) per update; array: O(c) per update (the shift). Height 25 at a million keys is within the 2·log₂(n+1) ≈ 40 bound.

## Questions to expect

1. **Isn't random data what the professor criticised?** For accuracy, yes, and we don't use it there. For timing, only the size of the input matters, so random data is the normal way to measure.
2. **Why is the trie not faster at 48 songs?** With few songs there is little sharing, and the trie pays for pointer chasing and recursion. The sharing grows with the library.
3. **Why is the array faster at 100 candidates?** Shifting 100 floats is one fast memory move and stays in cache. The tree allocates nodes and follows pointers.
4. **Is the brute force a straw man?** No. It uses the same DP, the same costs and the same early stop. Only the sharing is missing.
5. **Why does the array do fewer updates at 100k+?** One update shifts ~50,000 to 500,000 keys; 20,000 of them would take minutes. The result is per update, so it is still comparable.

## Change this live

Run `build\bench.exe 480`. Only the 48- and 480-song rows run, in a few seconds. Then change `BUDGET` to 2 at the top of the file, rebuild with `build.bat`, and run it again. With a tighter budget the trie prunes earlier, so the share of visited nodes falls and the speed-up grows. Brute force also stops earlier, but it cannot skip shared work.
