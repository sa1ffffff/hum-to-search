// trie.cpp  (SAIF)

#include "trie.h"

#include <algorithm>

using namespace std;

// ------------------------------------------------------------------- costs
//
// We count in half points so that we never need decimals: 2 = one full mistake.

const int MISSING_NOTE_COST = 2;    // the hummer skipped a note
const int EXTRA_NOTE_COST = 2;      // the hummer added a note

// Humming a small move too flat is a common slip, so it costs half as much as
// going the completely wrong way.
int replaceCost(Step a, Step b) {
    if (a == b) return 0;
    if (a == SAME || b == SAME) return 1;
    return 2;
}

// The screen cannot draw more nodes than this, so we stop recording there.
const int MAX_RECORDED_VISITS = 6000;

// ------------------------------------------------------- building the trie

Trie::Trie(int maxDepth) {
    this->maxDepth = maxDepth;
    root = new TrieNode();
    nodeCount = 1;
    postingCount = 0;
    budget = 0;
}

Trie::~Trie() {
    deleteNodes(root);
}

// Children first, then the node itself. The other way round would lose the
// pointers to the children.
void Trie::deleteNodes(TrieNode* node) {
    if (node == nullptr) return;
    for (int i = 0; i < STEP_COUNT; i++) deleteNodes(node->child[i]);
    delete node;
}

TrieNode* Trie::createChild(TrieNode* parent, Step step) {
    TrieNode* node = new TrieNode();
    node->id = nodeCount;
    node->depth = parent->depth + 1;
    node->step = step;
    node->parent = parent;
    parent->child[step] = node;
    nodeCount++;
    return node;
}

// Inserts every suffix of the song, cut off at maxDepth.
// O(n * maxDepth) for a song with n steps.
void Trie::insertSong(int song, const vector<Step>& steps) {
    int length = steps.size();
    if (song >= (int)songLengths.size()) songLengths.resize(song + 1, 0);
    songLengths[song] = length;

    for (int offset = 0; offset < length; offset++) {
        TrieNode* current = root;
        int end = min(length, offset + maxDepth);

        for (int i = offset; i < end; i++) {
            TrieNode* next = current->child[steps[i]];
            if (next == nullptr) next = createChild(current, steps[i]);

            Posting posting;
            posting.song = song;
            posting.offset = offset;
            next->postings.push_back(posting);
            postingCount++;

            current = next;
        }
    }
}

// ------------------------------------------------------------ fuzzy search
//
// Edit distance normally fills a whole table, one row per letter. Here every
// trie node holds one row. Its parent holds the row before it, so going one
// level down in the trie means adding one row to the table.
//
// row[j] = cheapest way to turn "the path to this node" into "the first j
//          steps of the hum". The last cell covers the whole hum.

// Puts better matches first. The song and offset make the order fixed when two
// matches are equally good.
static bool isBetterMatch(const TrieMatch& a, const TrieMatch& b) {
    if (a.distance != b.distance) return a.distance < b.distance;
    if (a.song != b.song) return a.song < b.song;
    return a.offset < b.offset;
}

vector<TrieMatch> Trie::search(const vector<Step>& query, int budget) {
    this->query = query;
    this->budget = budget;
    matches.clear();
    visits.clear();
    stats = TrieStats();

    matchIndex.assign(songLengths.size(), vector<int>());
    for (int s = 0; s < (int)songLengths.size(); s++) {
        matchIndex[s].assign(songLengths[s], -1);
    }

    if (query.empty()) return matches;

    // The root is an empty path. Turning nothing into j steps needs j insertions.
    vector<int> firstRow;
    for (int j = 0; j <= (int)query.size(); j++) firstRow.push_back(j * EXTRA_NOTE_COST);

    for (int i = 0; i < STEP_COUNT; i++) {
        if (root->child[i] != nullptr) searchNode(root->child[i], firstRow);
    }

    sort(matches.begin(), matches.end(), isBetterMatch);
    return matches;
}

// Visits one node and then its children (depth first, recursive).
void Trie::searchNode(TrieNode* node, const vector<int>& parentRow) {
    int m = query.size();
    vector<int> row(m + 1);

    row[0] = parentRow[0] + MISSING_NOTE_COST;
    int smallest = row[0];

    for (int j = 1; j <= m; j++) {
        int replace = parentRow[j - 1] + replaceCost(node->step, query[j - 1]);
        int missing = parentRow[j] + MISSING_NOTE_COST;
        int extra = row[j - 1] + EXTRA_NOTE_COST;
        row[j] = min(replace, min(missing, extra));
        smallest = min(smallest, row[j]);
    }

    stats.visited++;

    // Pruning. Numbers below this node can never get smaller than the smallest
    // number in this row. If even that is too expensive, skip the whole branch.
    if (smallest > budget) {
        stats.pruned++;
        recordVisit(node, smallest, PRUNED);
        return;
    }

    if (row[m] <= budget) {
        stats.matched++;
        recordVisit(node, smallest, MATCHED);
        recordMatches(node, row[m]);
    } else {
        recordVisit(node, smallest, ALIVE);
    }

    for (int i = 0; i < STEP_COUNT; i++) {
        if (node->child[i] != nullptr) searchNode(node->child[i], row);
    }
}

// Saves every song that passes through this node. The same (song, offset) can
// come up at several depths, so we keep only its cheapest version, and on a
// tie the shorter one.
void Trie::recordMatches(TrieNode* node, int distance) {
    for (int i = 0; i < (int)node->postings.size(); i++) {
        Posting posting = node->postings[i];

        TrieMatch match;
        match.song = posting.song;
        match.offset = posting.offset;
        match.length = node->depth;
        match.distance = distance;

        int place = matchIndex[posting.song][posting.offset];
        if (place == -1) {
            matchIndex[posting.song][posting.offset] = matches.size();
            matches.push_back(match);
            continue;
        }

        TrieMatch& old = matches[place];
        bool cheaper = distance < old.distance;
        bool shorter = distance == old.distance && match.length < old.length;
        if (cheaper || shorter) old = match;
    }
}

void Trie::recordVisit(TrieNode* node, int smallest, VisitState state) {
    if ((int)visits.size() >= MAX_RECORDED_VISITS) return;
    TrieVisit visit;
    visit.nodeId = node->id;
    visit.parentId = node->parent->id;
    visit.step = node->step;
    visit.depth = node->depth;
    visit.best = min(smallest, 255);    // the UI stores this in one byte
    visit.state = state;
    visits.push_back(visit);
}
