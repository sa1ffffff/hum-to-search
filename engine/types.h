// types.h  (SHARED: Saif + Ammar)
//
// The agreement between our two halves. Every struct that crosses from one
// half to the other is here, so both of us can work without waiting for the
// other. If you change something in this file, tell your partner.
//
//   Saif's half                          Ammar's half
//   pitch -> encoding -> trie            matcher -> red-black tree -> bindings
//                          |               ^
//                          +-- TrieMatch --+

#ifndef TYPES_H
#define TYPES_H

#include <vector>

// How the tune moves from one note to the next.
// The numbers matter: the trie uses them as the child index (0, 1 or 2).
enum Step { DOWN = 0, SAME = 1, UP = 2 };
const int STEP_COUNT = 3;

// One sung note. midi is the pitch number: 60 is middle C, +1 is one semitone.
// It is a float because people do not sing exactly on the note.
struct Note {
    float midi = 0;
    double startMs = 0;
    double durationMs = 0;
};

// A melody with the key removed: only the movements are left.
// 5 notes give 4 steps, because a step sits between two notes.
struct EncodedMelody {
    std::vector<Step> steps;         // direction: DOWN, SAME or UP
    std::vector<float> semitones;    // how far it moved, e.g. +2 or -5
};

// What the trie hands to the matcher: "this part of this song looks similar".
struct TrieMatch {
    int song = 0;
    int offset = 0;      // the step in the song where the match begins
    int length = 0;      // how many steps of the song were used
    int distance = 0;    // edit distance in half points, 0 = perfect
};

// A song after scoring. This is what the leaderboard shows.
struct Candidate {
    int song = 0;
    float score = 0;            // final score, 0 to 1
    float contourScore = 0;     // from the trie's edit distance
    float intervalScore = 0;    // from comparing the jump sizes
    int distance = 0;
    int offset = 0;
    int length = 0;
};

// One trie node the search looked at. Only the drawing on screen needs this.
enum VisitState { ALIVE = 0, PRUNED = 1, MATCHED = 2 };

struct TrieVisit {
    int nodeId = 0;
    int parentId = 0;
    Step step = SAME;
    int depth = 0;
    int best = 0;               // smallest number in this node's row
    VisitState state = ALIVE;
};

struct TrieStats {
    int visited = 0;
    int pruned = 0;
    int matched = 0;
};

#endif
