// matcher.h  (AMMAR; pair on this one, it is where the two halves meet)
//
// The boss class. It owns all the other parts and runs them in order each time
// a new note is hummed:
//
//   notes -> encode -> trie search -> score the songs -> red-black tree -> top 5

#ifndef MATCHER_H
#define MATCHER_H

#include <string>
#include <vector>

#include "library.h"
#include "pitch.h"
#include "rbtree.h"
#include "trie.h"
#include "types.h"

const int TRIE_DEPTH = 24;         // longest phrase stored in the trie
const int QUERY_WINDOW = 18;       // we search with the last 18 steps only
const int MIN_QUERY_STEPS = 3;     // too few steps would match everything

// What the red-black tree did during one search.
struct RankStats {
    int inserts = 0;
    int removes = 0;
    int rotations = 0;
    int recolors = 0;
    int unchanged = 0;
};

// Everything the screen needs to know after one search.
struct SearchResult {
    int version = 0;                     // goes up by one for every search
    EncodedMelody query;
    int budget = 0;
    std::vector<Candidate> top;          // best five
    int candidateCount = 0;              // songs in the red-black tree
    float confidence = 0;                // 0 to 1
    TrieStats trieStats;
    std::vector<TrieVisit> visits;
    RankStats rankStats;
    double searchMicros = 0;
};

// What happened after one piece of sound came in.
struct FrameReport {
    PitchResult pitch;
    float midi = 0;             // pitch of this frame, 0 if silent
    float activeMidi = 0;       // pitch of the note being hummed, 0 if none
    bool noteCompleted = false;
    bool searched = false;
};

class Matcher {
public:
    Matcher();

    // Songs
    int addSong(const std::string& title, const std::string& composer,
                const std::vector<float>& midi);
    int addSongFromText(const std::string& title, const std::string& composer,
                        const std::string& notesText);

    // Input: either sound, or exact notes from the on-screen piano
    FrameReport pushFrame(const std::vector<float>& samples, float sampleRate, double timeMs);
    void pushNote(float midi, double startMs, double durationMs);
    bool endInput();
    void reset();

    // Runs the whole search on the notes so far.
    void search();

    // How forgiving the search is. 1 = normal.
    void setTolerance(float value);
    float getTolerance() const { return tolerance; }
    int budgetFor(int stepCount) const;

    // Looking inside, for the bindings and the tests
    const std::vector<Note>& getNotes() const { return notes; }
    const SearchResult& getResult() const { return result; }
    const SongLibrary& getLibrary() const { return library; }
    const Trie& getTrie() const { return trie; }
    const RBTree& getRanking() const { return ranking; }

private:
    // Saif's parts
    PitchDetector pitchDetector;
    NoteTracker noteTracker;
    Trie trie;
    SongLibrary library;

    // Ammar's parts
    RBTree ranking;
    std::vector<Candidate> board;     // board[song] = its current score
    std::vector<bool> onBoard;        // onBoard[song] = is it in the tree?

    std::vector<Note> notes;
    float tolerance;
    SearchResult result;

    EncodedMelody buildQuery() const;
    std::vector<Candidate> scoreMatches(const std::vector<TrieMatch>& matches,
                                        const EncodedMelody& query) const;
    float intervalScore(const Song& song, int offset, const std::vector<float>& query) const;
    void updateRanking(const std::vector<Candidate>& candidates);
    std::vector<Candidate> readTop() const;
    float computeConfidence(const std::vector<Candidate>& top, int stepCount) const;
};

#endif
