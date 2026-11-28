// matcher.cpp  (AMMAR; pair on this one, it is where the two halves meet)

#include "matcher.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include "encoding.h"

using namespace std;

// ---------------------------------------------------------------- settings

const int TOP_COUNT = 5;

const float HUM_SAME_LIMIT = 0.6f;     // a move under 0.6 semitone counts as SAME
const float CONTOUR_WEIGHT = 0.45f;    // the two parts of the score add up to 1
const float INTERVAL_WEIGHT = 0.55f;
const float GAP_COST = 0.75f;          // a skipped or added note when comparing sizes
const float LARGEST_ERROR = 4;         // 4 or more semitones off = fully wrong

// Forces a value to stay between low and high.
static float limit(float value, float low, float high) {
    return max(low, min(value, high));
}

Matcher::Matcher() : trie(TRIE_DEPTH) {
    tolerance = 1;
}

// -------------------------------------------------------------------- songs

int Matcher::addSong(const string& title, const string& composer, const vector<float>& midi) {
    return library.addSong(title, composer, midi, trie);
}

int Matcher::addSongFromText(const string& title, const string& composer, const string& notesText) {
    return library.addSongFromText(title, composer, notesText, trie);
}

// -------------------------------------------------------------------- input

FrameReport Matcher::pushFrame(const vector<float>& samples, float sampleRate, double timeMs) {
    FrameReport report;
    int total = samples.size();
    if (total == 0) return report;

    report.pitch = pitchDetector.detect(samples, sampleRate);
    if (report.pitch.voiced) report.midi = hzToMidi(report.pitch.hz);

    // Use only the newest quarter for loudness. The tiny gap in "da-da" would
    // be averaged away if we used the whole frame.
    int tail = max(1, total / 4);

    Frame frame;
    frame.voiced = report.pitch.voiced;
    frame.midi = report.midi;
    frame.loudness = loudnessOf(samples, total - tail);
    frame.timeMs = timeMs;

    Note note;
    if (noteTracker.addFrame(frame, note)) {
        notes.push_back(note);
        report.noteCompleted = true;
        search();
        report.searched = true;
    }

    if (noteTracker.hasNote()) report.activeMidi = noteTracker.currentPitch();
    return report;
}

// The piano already knows the note, so we skip pitch detection.
void Matcher::pushNote(float midi, double startMs, double durationMs) {
    Note note;
    note.midi = midi;
    note.startMs = startMs;
    note.durationMs = durationMs;
    notes.push_back(note);
    search();
}

bool Matcher::endInput() {
    Note note;
    if (!noteTracker.finish(note)) return false;
    notes.push_back(note);
    search();
    return true;
}

void Matcher::reset() {
    noteTracker.reset();
    notes.clear();
    ranking.clear();
    onBoard.assign(onBoard.size(), false);

    int nextVersion = result.version + 1;
    result = SearchResult();
    result.version = nextVersion;
}

void Matcher::setTolerance(float value) {
    tolerance = limit(value, 0.25f, 3.0f);
}

// How many half points of mistakes we allow: about one full mistake for every
// four steps. At least 2 (one mistake) and at most 14, or everything matches.
int Matcher::budgetFor(int stepCount) const {
    float raw = 0.5f * stepCount * tolerance;
    int rounded = (int)lround(raw);
    return max(2, min(rounded, 14));
}

// --------------------------------------------------------------- the search

void Matcher::search() {
    auto startTime = chrono::steady_clock::now();

    SearchResult next;
    next.version = result.version + 1;
    next.query = buildQuery();
    int stepCount = next.query.steps.size();

    vector<Candidate> candidates;
    if (stepCount >= MIN_QUERY_STEPS) {
        next.budget = budgetFor(stepCount);
        vector<TrieMatch> matches = trie.search(next.query.steps, next.budget);
        next.trieStats = trie.getStats();
        next.visits = trie.getVisits();
        candidates = scoreMatches(matches, next.query);
    }

    // The counters only ever go up, so "after minus before" is this search.
    RBCounters before = ranking.getCounters();
    updateRanking(candidates);
    RBCounters after = ranking.getCounters();
    next.rankStats.inserts = after.inserts - before.inserts;
    next.rankStats.removes = after.removes - before.removes;
    next.rankStats.rotations = after.rotations - before.rotations;
    next.rankStats.recolors = after.recolors - before.recolors;
    next.rankStats.unchanged = (int)candidates.size() - next.rankStats.inserts;

    next.top = readTop();
    next.candidateCount = ranking.getSize();
    next.confidence = computeConfidence(next.top, stepCount);

    auto endTime = chrono::steady_clock::now();
    next.searchMicros = chrono::duration<double, micro>(endTime - startTime).count();
    result = next;
}

// The last 18 steps of the hum, which means the last 19 notes.
EncodedMelody Matcher::buildQuery() const {
    int total = notes.size();
    int first = max(0, total - (QUERY_WINDOW + 1));
    vector<float> midi;
    for (int i = first; i < total; i++) midi.push_back(notes[i].midi);
    return encodeMelody(midi, HUM_SAME_LIMIT);
}

// ------------------------------------------------------------------ scoring

// Gives every match a score and keeps the best one for each song.
vector<Candidate> Matcher::scoreMatches(const vector<TrieMatch>& matches,
                                        const EncodedMelody& query) const {
    float m = (float)query.steps.size();
    vector<Candidate> best(library.count());
    vector<bool> found(library.count(), false);

    for (int i = 0; i < (int)matches.size(); i++) {
        TrieMatch match = matches[i];

        Candidate c;
        c.song = match.song;
        c.offset = match.offset;
        c.length = match.length;
        c.distance = match.distance;
        c.contourScore = limit(1.0f - match.distance / (2.0f * m), 0, 1);
        c.intervalScore = intervalScore(library.getSong(match.song), match.offset, query.semitones);
        c.score = CONTOUR_WEIGHT * c.contourScore + INTERVAL_WEIGHT * c.intervalScore;

        if (!found[c.song] || c.score > best[c.song].score) {
            best[c.song] = c;
            found[c.song] = true;
        }
    }

    vector<Candidate> candidates;
    for (int song = 0; song < library.count(); song++) {
        if (found[song]) candidates.push_back(best[song]);
    }
    return candidates;
}

// U, D and S cannot tell a small jump from a big one, so here we compare the
// real sizes. It is edit distance again, but replacing one jump with another
// costs more the further apart they are. O(m * m).
float Matcher::intervalScore(const Song& song, int offset, const vector<float>& query) const {
    const vector<float>& target = song.melody.semitones;
    int m = query.size();
    int n = min((int)target.size() - offset, m + 4);    // a little extra room

    // Only the previous row is ever needed, so we keep two rows and not a table.
    vector<float> previous(n + 1);
    vector<float> current(n + 1);
    for (int j = 0; j <= n; j++) previous[j] = GAP_COST * j;

    for (int i = 1; i <= m; i++) {
        current[0] = GAP_COST * i;
        for (int j = 1; j <= n; j++) {
            float error = fabs(query[i - 1] - target[offset + j - 1]);
            float replace = previous[j - 1] + min(error, LARGEST_ERROR) / LARGEST_ERROR;
            float extra = previous[j] + GAP_COST;
            float missing = current[j - 1] + GAP_COST;
            current[j] = min(replace, min(extra, missing));
        }
        previous = current;
    }

    // The song may carry on after the hum stops, so any ending is fine.
    float cost = *min_element(previous.begin(), previous.end());
    return limit(1.0f - cost / m, 0, 1);
}

// -------------------------------------------------------------- leaderboard

// Makes the tree agree with the new scores without rebuilding it. A song whose
// score changed is removed and put back in, O(log n) each.
void Matcher::updateRanking(const vector<Candidate>& candidates) {
    int songCount = library.count();
    board.resize(songCount);
    onBoard.resize(songCount, false);

    vector<bool> stillIn(songCount, false);
    for (int i = 0; i < (int)candidates.size(); i++) stillIn[candidates[i].song] = true;

    // 1. Songs that no longer match leave the tree.
    for (int song = 0; song < songCount; song++) {
        if (onBoard[song] && !stillIn[song]) {
            RankKey oldKey;
            oldKey.score = board[song].score;
            oldKey.song = song;
            ranking.remove(oldKey);
            onBoard[song] = false;
        }
    }

    // 2. New songs go in, changed songs move.
    for (int i = 0; i < (int)candidates.size(); i++) {
        Candidate c = candidates[i];
        bool sameScore = onBoard[c.song] && board[c.song].score == c.score;

        if (!sameScore) {
            if (onBoard[c.song]) {
                // The old score is needed to find the old node.
                RankKey oldKey;
                oldKey.score = board[c.song].score;
                oldKey.song = c.song;
                ranking.remove(oldKey);
            }
            RankKey newKey;
            newKey.score = c.score;
            newKey.song = c.song;
            ranking.insert(newKey);
        }
        board[c.song] = c;
        onBoard[c.song] = true;
    }
}

vector<Candidate> Matcher::readTop() const {
    vector<RankKey> keys = ranking.topK(TOP_COUNT);
    vector<Candidate> top;
    for (int i = 0; i < (int)keys.size(); i++) top.push_back(board[keys[i].song]);
    return top;
}

// How sure are we? Three things count: how far first place is ahead of second,
// how good first place is, and how much has been hummed.
float Matcher::computeConfidence(const vector<Candidate>& top, int stepCount) const {
    if (top.empty()) return 0;
    float first = top[0].score;
    float second = 0;
    if (top.size() > 1) second = top[1].score;

    float lead = limit((first - second) / 0.2f, 0, 1);
    float quality = limit((first - 0.55f) / 0.35f, 0, 1);
    float length = limit((stepCount - 2.0f) / 9.0f, 0, 1);
    return length * (0.55f * lead + 0.45f * quality);
}
