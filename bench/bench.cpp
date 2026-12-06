// bench.cpp  (AMMAR)
//
// Measures the two claims the design rests on:
//   1. Searching the trie is much cheaper than checking every song one by one,
//      because songs that share a phrase share the work.
//   2. Keeping the leaderboard in a red-black tree makes a score change cost
//      O(log c), where a sorted array costs O(c).
//
// The library is made bigger with random melodies (a random walk of notes).
// The data does not matter for timing, only its size does.
//
// Usage: bench [largest library size]   (default 20000 songs)

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "encoding.h"
#include "rbtree.h"
#include "trie.h"

using namespace std;

const int DEPTH = 24;        // same as the matcher
const int QUERY_STEPS = 12;
const int BUDGET = 6;        // what the matcher uses for 12 steps

static double millisSince(chrono::steady_clock::time_point start) {
    return chrono::duration<double, milli>(chrono::steady_clock::now() - start).count();
}

static vector<Step> randomSong(mt19937& rng, int notes) {
    uniform_int_distribution<int> move(-4, 4);
    vector<float> midi;
    float pitch = 60;
    for (int i = 0; i < notes; i++) {
        midi.push_back(pitch);
        pitch = max(45.0f, min(80.0f, pitch + move(rng)));
    }
    return encodeMelody(midi, 0.5f).steps;
}

// Same costs as the trie: 2 = one full mistake.
static int cost(Step a, Step b) {
    if (a == b) return 0;
    if (a == SAME || b == SAME) return 1;
    return 2;
}

// The obvious way: for every song and every starting point, run the same
// edit-distance rows the trie runs, but with no sharing between songs.
static int bruteForce(const vector<vector<Step>>& songs, const vector<Step>& query, int budget) {
    int m = query.size();
    int matches = 0;
    vector<int> prev(m + 1), row(m + 1);
    for (const vector<Step>& song : songs) {
        for (int start = 0; start < (int)song.size(); start++) {
            for (int j = 0; j <= m; j++) prev[j] = 2 * j;
            int end = min((int)song.size(), start + DEPTH);
            bool found = false;
            for (int i = start; i < end && !found; i++) {
                row[0] = prev[0] + 2;
                int best = row[0];
                for (int j = 1; j <= m; j++) {
                    row[j] = min({prev[j - 1] + cost(song[i], query[j - 1]), prev[j] + 2, row[j - 1] + 2});
                    best = min(best, row[j]);
                }
                if (row[m] <= budget) found = true;
                if (best > budget) break;   // the same early stop the trie uses
                swap(prev, row);
            }
            if (found) matches++;
        }
    }
    return matches;
}

// A query taken from a random song, with one note changed, like a real hum.
static vector<Step> makeQuery(mt19937& rng, const vector<vector<Step>>& songs) {
    const vector<Step>& song = songs[rng() % songs.size()];
    int start = rng() % max(1, (int)song.size() - QUERY_STEPS);
    vector<Step> q(song.begin() + start, song.begin() + min((int)song.size(), start + QUERY_STEPS));
    q[rng() % q.size()] = (Step)(rng() % 3);
    return q;
}

static void benchTrie(int largest) {
    printf("Trie search vs checking every song (12-step query, budget %d, 30-note songs)\n", BUDGET);
    printf("%8s %10s %10s %12s %12s %10s %9s\n", "songs", "steps", "nodes", "trie ms", "brute ms", "speed-up", "visited");

    mt19937 rng(7);
    for (int n = 48; n <= largest; n *= (n < 480 ? 10 : 4)) {
        vector<vector<Step>> songs;
        Trie trie(DEPTH);
        int steps = 0;
        for (int s = 0; s < n; s++) {
            songs.push_back(randomSong(rng, 30));
            trie.insertSong(s, songs.back());
            steps += songs.back().size();
        }

        vector<vector<Step>> queries;
        for (int i = 0; i < 20; i++) queries.push_back(makeQuery(rng, songs));

        auto t0 = chrono::steady_clock::now();
        long visited = 0;
        for (const vector<Step>& q : queries) {
            trie.search(q, BUDGET);
            visited += trie.getStats().visited;
        }
        double trieMs = millisSince(t0) / queries.size();

        t0 = chrono::steady_clock::now();
        for (const vector<Step>& q : queries) bruteForce(songs, q, BUDGET);
        double bruteMs = millisSince(t0) / queries.size();

        printf("%8d %10d %10d %12.3f %12.3f %9.1fx %8.1f%%\n", n, steps, trie.getNodeCount(), trieMs, bruteMs,
               bruteMs / max(trieMs, 1e-6), 100.0 * visited / queries.size() / trie.getNodeCount());
        fflush(stdout);
    }
}

typedef vector<pair<int, float>> Changes;    // (candidate, new score)

// Microseconds per update: remove the old key, insert the new one.
static double timeTree(RBTree& tree, vector<RankKey> current, const Changes& changes, int count) {
    auto t0 = chrono::steady_clock::now();
    for (int u = 0; u < count; u++) {
        int who = changes[u].first;
        tree.remove(current[who]);
        current[who].score = changes[u].second;
        tree.insert(current[who]);
    }
    return 1000 * millisSince(t0) / count;
}

// Same for a sorted array: erase the old key, insert the new one in order.
static double timeArray(vector<RankKey>& sorted, vector<RankKey> current, const Changes& changes, int count) {
    auto t0 = chrono::steady_clock::now();
    for (int u = 0; u < count; u++) {
        int who = changes[u].first;
        sorted.erase(lower_bound(sorted.begin(), sorted.end(), current[who], comesBefore));
        current[who].score = changes[u].second;
        sorted.insert(upper_bound(sorted.begin(), sorted.end(), current[who], comesBefore), current[who]);
    }
    return 1000 * millisSince(t0) / count;
}

// Each round: one random candidate gets a new score. The tree removes the old
// key and inserts the new one. The array has to keep itself sorted.
static void benchRanking() {
    printf("\nLeaderboard update: red-black tree vs sorted array (20,000 score changes)\n");
    printf("%10s %14s %14s %10s %8s\n", "candidates", "tree us/upd", "array us/upd", "speed-up", "height");

    const int UPDATES = 20000;
    for (int c = 100; c <= 1000000; c *= 10) {
        mt19937 rng(11);
        uniform_real_distribution<float> score(0, 1);
        vector<RankKey> keys(c);
        for (int i = 0; i < c; i++) keys[i] = {score(rng), i};

        RBTree tree;
        for (const RankKey& k : keys) tree.insert(k);
        vector<RankKey> sortedKeys = keys;
        sort(sortedKeys.begin(), sortedKeys.end(), comesBefore);

        Changes changes;
        for (int u = 0; u < UPDATES; u++) changes.push_back({(int)(rng() % c), score(rng)});

        double treeUs = timeTree(tree, keys, changes, UPDATES);
        int arrayUpdates = c >= 100000 ? 2000 : UPDATES;   // the array is too slow for all of them
        double arrayUs = timeArray(sortedKeys, keys, changes, arrayUpdates);

        printf("%10d %14.3f %14.3f %9.1fx %8d\n", c, treeUs, arrayUs, arrayUs / max(treeUs, 1e-6), tree.getHeight());
        fflush(stdout);
    }
}

int main(int argc, char** argv) {
    int largest = argc > 1 ? atoi(argv[1]) : 20000;
    benchTrie(largest);
    benchRanking();
    return 0;
}
