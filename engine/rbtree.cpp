// rbtree.cpp  (AMMAR)
//
// Follows the algorithm in CLRS (Introduction to Algorithms), chapter 13.

#include "rbtree.h"

#include <algorithm>

using namespace std;

bool comesBefore(const RankKey& a, const RankKey& b) {
    if (a.score != b.score) return a.score > b.score;
    return a.song < b.song;
}

// ---------------------------------------------------------- create / delete

RBTree::RBTree() {
    NIL = new RBNode();
    NIL->color = BLACK;
    NIL->left = NIL;
    NIL->right = NIL;
    NIL->parent = NIL;
    root = NIL;
    size = 0;
}

RBTree::~RBTree() {
    deleteNodes(root);
    delete NIL;
}

void RBTree::clear() {
    deleteNodes(root);
    root = NIL;
    size = 0;
}

void RBTree::deleteNodes(RBNode* node) {
    if (node == NIL) return;
    deleteNodes(node->left);
    deleteNodes(node->right);
    delete node;
}

// ------------------------------------------------------------ small helpers

// Normal binary search tree lookup. Returns NIL if it is not there.
RBNode* RBTree::find(const RankKey& key) const {
    RBNode* current = root;
    while (current != NIL) {
        if (comesBefore(key, current->key)) current = current->left;
        else if (comesBefore(current->key, key)) current = current->right;
        else return current;
    }
    return NIL;
}

bool RBTree::contains(const RankKey& key) const {
    return find(key) != NIL;
}

RBNode* RBTree::smallestUnder(RBNode* node) const {
    while (node->left != NIL) node = node->left;
    return node;
}

// Changes a colour and counts it, but only if it really changes.
void RBTree::setColor(RBNode* node, Color color) {
    if (node->color == color) return;
    node->color = color;
    counters.recolors++;
}

// ---------------------------------------------------------------- rotations
//
//        x                    y
//       / \    left  ->      / \        A rotation changes the shape but keeps
//      a   y                x   c       the sorted order: a, x, b, y, c.
//         / \  <- right    / \          Only a few pointers move, so O(1).
//        b   c            a   b

void RBTree::rotateLeft(RBNode* x) {
    RBNode* y = x->right;

    x->right = y->left;                      // b moves under x
    if (y->left != NIL) y->left->parent = x;

    y->parent = x->parent;                   // y takes x's place
    if (x->parent == NIL) root = y;
    else if (x == x->parent->left) x->parent->left = y;
    else x->parent->right = y;

    y->left = x;                             // x goes under y
    x->parent = y;
    counters.rotations++;
}

// The mirror image of rotateLeft.
void RBTree::rotateRight(RBNode* x) {
    RBNode* y = x->left;

    x->left = y->right;
    if (y->right != NIL) y->right->parent = x;

    y->parent = x->parent;
    if (x->parent == NIL) root = y;
    else if (x == x->parent->right) x->parent->right = y;
    else x->parent->left = y;

    y->right = x;
    x->parent = y;
    counters.rotations++;
}

// ------------------------------------------------------------------- insert

bool RBTree::insert(const RankKey& key) {
    // 1. Walk down to find the empty spot.
    RBNode* parent = NIL;
    RBNode* current = root;
    while (current != NIL) {
        parent = current;
        if (comesBefore(key, current->key)) current = current->left;
        else if (comesBefore(current->key, key)) current = current->right;
        else return false;    // already in the tree
    }

    // 2. Put the new node there. It starts red: a new black node would break
    //    rule 5 straight away, a red one can only break rules 2 or 4.
    RBNode* node = new RBNode();
    node->key = key;
    node->color = RED;
    node->left = NIL;
    node->right = NIL;
    node->parent = parent;

    if (parent == NIL) root = node;
    else if (comesBefore(key, parent->key)) parent->left = node;
    else parent->right = node;

    // 3. Repair the colours.
    fixAfterInsert(node);
    size++;
    counters.inserts++;
    return true;
}

// The problem: node is red and its parent is red too (rule 4).
// The second half of this function is the first half mirrored.
void RBTree::fixAfterInsert(RBNode* node) {
    while (node->parent->color == RED) {
        RBNode* grandparent = node->parent->parent;

        if (node->parent == grandparent->left) {
            RBNode* uncle = grandparent->right;

            if (uncle->color == RED) {
                // Case 1: red uncle. Push the red up one level and go on there.
                setColor(node->parent, BLACK);
                setColor(uncle, BLACK);
                setColor(grandparent, RED);
                node = grandparent;
            } else {
                if (node == node->parent->right) {
                    // Case 2: a bent line. Straighten it into case 3.
                    node = node->parent;
                    rotateLeft(node);
                }
                // Case 3: a straight line. One rotation finishes the job.
                setColor(node->parent, BLACK);
                setColor(node->parent->parent, RED);
                rotateRight(node->parent->parent);
            }
        } else {
            RBNode* uncle = grandparent->left;

            if (uncle->color == RED) {
                setColor(node->parent, BLACK);
                setColor(uncle, BLACK);
                setColor(grandparent, RED);
                node = grandparent;
            } else {
                if (node == node->parent->left) {
                    node = node->parent;
                    rotateRight(node);
                }
                setColor(node->parent, BLACK);
                setColor(node->parent->parent, RED);
                rotateLeft(node->parent->parent);
            }
        }
    }
    setColor(root, BLACK);    // rule 2
}

// ------------------------------------------------------------------- remove

// Puts newNode where oldNode was, seen from oldNode's parent.
void RBTree::replaceNode(RBNode* oldNode, RBNode* newNode) {
    if (oldNode->parent == NIL) root = newNode;
    else if (oldNode == oldNode->parent->left) oldNode->parent->left = newNode;
    else oldNode->parent->right = newNode;
    newNode->parent = oldNode->parent;
}

bool RBTree::remove(const RankKey& key) {
    RBNode* target = find(key);
    if (target == NIL) return false;

    Color lostColor = target->color;    // the colour that leaves the tree
    RBNode* filler;                     // the node that moves into the hole

    if (target->left == NIL) {
        filler = target->right;
        replaceNode(target, target->right);
    } else if (target->right == NIL) {
        filler = target->left;
        replaceNode(target, target->left);
    } else {
        // Two children: the next key in order takes target's place.
        RBNode* next = smallestUnder(target->right);
        lostColor = next->color;
        filler = next->right;

        if (next->parent == target) {
            filler->parent = next;    // filler may be NIL, the repair needs this
        } else {
            replaceNode(next, next->right);
            next->right = target->right;
            next->right->parent = next;
        }
        replaceNode(target, next);
        next->left = target->left;
        next->left->parent = next;
        setColor(next, target->color);
    }

    delete target;

    // Losing a red node breaks nothing. Losing a black one makes some paths a
    // black node short (rule 5), so we repair.
    if (lostColor == BLACK) fixAfterRemove(filler);
    NIL->parent = NIL;
    size--;
    counters.removes++;
    return true;
}

// Paths through `node` are one black short. Either borrow a black from the
// sibling's side or push the problem up. The second half is the mirror image.
void RBTree::fixAfterRemove(RBNode* node) {
    while (node != root && node->color == BLACK) {
        if (node == node->parent->left) {
            RBNode* sibling = node->parent->right;

            if (sibling->color == RED) {
                // Case 1: red sibling. Rotate to get a black sibling.
                setColor(sibling, BLACK);
                setColor(node->parent, RED);
                rotateLeft(node->parent);
                sibling = node->parent->right;
            }

            if (sibling->left->color == BLACK && sibling->right->color == BLACK) {
                // Case 2: the sibling has no red child to lend. Make it red so
                // both sides are equally short, then fix one level up.
                setColor(sibling, RED);
                node = node->parent;
            } else {
                if (sibling->right->color == BLACK) {
                    // Case 3: the red child is on the near side. Move it over.
                    setColor(sibling->left, BLACK);
                    setColor(sibling, RED);
                    rotateRight(sibling);
                    sibling = node->parent->right;
                }
                // Case 4: the red child is on the far side. One rotation and done.
                setColor(sibling, node->parent->color);
                setColor(node->parent, BLACK);
                setColor(sibling->right, BLACK);
                rotateLeft(node->parent);
                node = root;
            }
        } else {
            RBNode* sibling = node->parent->left;

            if (sibling->color == RED) {
                setColor(sibling, BLACK);
                setColor(node->parent, RED);
                rotateRight(node->parent);
                sibling = node->parent->left;
            }

            if (sibling->right->color == BLACK && sibling->left->color == BLACK) {
                setColor(sibling, RED);
                node = node->parent;
            } else {
                if (sibling->left->color == BLACK) {
                    setColor(sibling->right, BLACK);
                    setColor(sibling, RED);
                    rotateLeft(sibling);
                    sibling = node->parent->left;
                }
                setColor(sibling, node->parent->color);
                setColor(node->parent, BLACK);
                setColor(sibling->left, BLACK);
                rotateRight(node->parent);
                node = root;
            }
        }
    }
    setColor(node, BLACK);
}

// ------------------------------------------------------------------ reading

// In-order walk that stops after k keys: O(log n + k).
vector<RankKey> RBTree::topK(int k) const {
    vector<RankKey> out;
    collectTopK(root, k, out);
    return out;
}

void RBTree::collectTopK(RBNode* node, int k, vector<RankKey>& out) const {
    if (node == NIL || (int)out.size() >= k) return;
    collectTopK(node->left, k, out);
    if ((int)out.size() >= k) return;
    out.push_back(node->key);
    collectTopK(node->right, k, out);
}

int RBTree::getHeight() const {
    return heightOf(root);
}

int RBTree::heightOf(RBNode* node) const {
    if (node == NIL) return 0;
    return 1 + max(heightOf(node->left), heightOf(node->right));
}

// Pre-order copy of the tree, the root is at position 0.
vector<RBSnapshotNode> RBTree::snapshot() const {
    vector<RBSnapshotNode> out;
    addToSnapshot(root, out);
    return out;
}

// Returns the position where the node was placed, or -1 for an empty leaf.
int RBTree::addToSnapshot(RBNode* node, vector<RBSnapshotNode>& out) const {
    if (node == NIL) return -1;
    int place = out.size();
    RBSnapshotNode copy;
    copy.key = node->key;
    copy.red = (node->color == RED);
    out.push_back(copy);

    // Not out[place].left = addToSnapshot(...): the list may grow and move in
    // memory during the call.
    int left = addToSnapshot(node->left, out);
    int right = addToSnapshot(node->right, out);
    out[place].left = left;
    out[place].right = right;
    return place;
}

// ----------------------------------------------------------------- checking

int RBTree::validate() const {
    if (root->color != BLACK || NIL->color != BLACK) return -1;    // rules 2, 3

    // Binary search tree order, and nothing lost or duplicated.
    vector<RankKey> all = topK(size + 1);
    if ((int)all.size() != size) return -1;
    for (int i = 1; i < size; i++) {
        if (!comesBefore(all[i - 1], all[i])) return -1;
    }
    return checkNode(root);
}

// Rules 4 and 5. Gives the number of black nodes down to a leaf, -1 if broken.
int RBTree::checkNode(RBNode* node) const {
    if (node == NIL) return 1;

    if (node->color == RED) {
        if (node->left->color == RED || node->right->color == RED) return -1;
    }
    if (node->left != NIL && node->left->parent != node) return -1;
    if (node->right != NIL && node->right->parent != node) return -1;

    int left = checkNode(node->left);
    int right = checkNode(node->right);
    if (left == -1 || right == -1 || left != right) return -1;

    if (node->color == BLACK) return left + 1;
    return left;
}
