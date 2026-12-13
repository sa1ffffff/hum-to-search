// rbtree.h  (AMMAR)
//
// A red-black tree that keeps the songs sorted by score, best song on the far
// left. It is a binary search tree that repairs itself, so it never becomes a
// long chain. Every insert, remove and find is O(log n).
//
// The five rules:
//   1. every node is red or black
//   2. the root is black
//   3. the empty leaves (NIL) are black
//   4. a red node never has a red child
//   5. every path from a node down to a leaf has the same number of black nodes

#ifndef RBTREE_H
#define RBTREE_H

#include <vector>

// What the tree is sorted by.
struct RankKey {
    float score = 0;
    int song = 0;
};

// Does a belong before b? Higher score first. Equal scores: smaller id first,
// so two songs are never "the same".
bool comesBefore(const RankKey& a, const RankKey& b);

enum Color { RED, BLACK };

struct RBNode {
    RankKey key;
    Color color = BLACK;
    RBNode* left = nullptr;
    RBNode* right = nullptr;
    RBNode* parent = nullptr;
};

// How much work the tree has done, shown on screen.
struct RBCounters {
    int rotations = 0;
    int recolors = 0;
    int inserts = 0;
    int removes = 0;
};

// A copy of one node, for drawing. left and right are positions in the
// snapshot list, -1 = no child.
struct RBSnapshotNode {
    RankKey key;
    bool red = false;
    int left = -1;
    int right = -1;
};

class RBTree {
public:
    RBTree();
    ~RBTree();

    // Same reason as in the trie: a copy would delete the same nodes twice.
    RBTree(const RBTree&) = delete;
    RBTree& operator=(const RBTree&) = delete;

    bool insert(const RankKey& key);    // false if it is already there
    bool remove(const RankKey& key);    // false if it was not there
    bool contains(const RankKey& key) const;
    void clear();

    // The k best keys, best first.
    std::vector<RankKey> topK(int k) const;

    int getSize() const { return size; }
    int getHeight() const;
    const RBCounters& getCounters() const { return counters; }

    // Checks all the rules. Gives the black height, or -1 if a rule is broken.
    int validate() const;

    std::vector<RBSnapshotNode> snapshot() const;

private:
    RBNode* NIL;     // one shared black node that stands for every empty leaf
    RBNode* root;
    int size;
    RBCounters counters;

    RBNode* find(const RankKey& key) const;
    RBNode* smallestUnder(RBNode* node) const;
    void setColor(RBNode* node, Color color);

    void rotateLeft(RBNode* x);
    void rotateRight(RBNode* x);

    void fixAfterInsert(RBNode* node);
    void fixAfterRemove(RBNode* node);
    void replaceNode(RBNode* oldNode, RBNode* newNode);

    void deleteNodes(RBNode* node);
    void collectTopK(RBNode* node, int k, std::vector<RankKey>& out) const;
    int heightOf(RBNode* node) const;
    int checkNode(RBNode* node) const;
    int addToSnapshot(RBNode* node, std::vector<RBSnapshotNode>& out) const;
};

#endif
