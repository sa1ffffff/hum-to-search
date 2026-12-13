// trie.h  (SAIF)
//
// All songs in one tree. Every edge is a step (DOWN, SAME or UP), so walking
// down from the root spells out part of a melody. Songs that share a phrase
// share the path, and that shared path is searched only once.
//
// A person can start humming anywhere in a song, so we insert the song again
// from its 2nd step, 3rd step and so on (every suffix).

#ifndef TRIE_H
#define TRIE_H

#include <vector>

#include "types.h"

// "Song 4 passes through here if you start from its step 10."
struct Posting {
    int song;
    int offset;
};

struct TrieNode {
    int id = 0;                      // order of creation, the UI needs it
    int depth = 0;                   // the root is 0
    Step step = SAME;                // the edge that leads to this node
    TrieNode* parent = nullptr;
    TrieNode* child[STEP_COUNT] = {nullptr, nullptr, nullptr};
    std::vector<Posting> postings;
};

class Trie {
public:
    Trie(int maxDepth = 24);
    ~Trie();

    // The trie owns its nodes through raw pointers, so copying is not allowed
    // (two tries would both delete the same nodes).
    Trie(const Trie&) = delete;
    Trie& operator=(const Trie&) = delete;

    void insertSong(int song, const std::vector<Step>& steps);

    // Every place in every song that is within `budget` of the query. The best
    // matches come first.
    std::vector<TrieMatch> search(const std::vector<Step>& query, int budget);

    // Information about the last search, used by the screen.
    const TrieStats& getStats() const { return stats; }
    const std::vector<TrieVisit>& getVisits() const { return visits; }

    int getNodeCount() const { return nodeCount; }
    int getPostingCount() const { return postingCount; }
    int getMaxDepth() const { return maxDepth; }

private:
    TrieNode* root;
    int maxDepth;
    int nodeCount;
    int postingCount;
    std::vector<int> songLengths;    // songLengths[song] = number of steps

    // Working space for one search.
    std::vector<Step> query;
    int budget;
    std::vector<TrieMatch> matches;
    std::vector<std::vector<int>> matchIndex;    // [song][offset] -> place in matches, -1 = none
    TrieStats stats;
    std::vector<TrieVisit> visits;

    TrieNode* createChild(TrieNode* parent, Step step);
    void deleteNodes(TrieNode* node);
    void searchNode(TrieNode* node, const std::vector<int>& parentRow);
    void recordVisit(TrieNode* node, int smallest, VisitState state);
    void recordMatches(TrieNode* node, int distance);
};

// The price of reading step a as step b.
int replaceCost(Step a, Step b);

#endif
