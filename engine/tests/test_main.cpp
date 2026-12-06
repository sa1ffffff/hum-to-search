// test_main.cpp  (SHARED: Saif writes the pitch/encoding/library/trie tests, Ammar the tree/matcher tests)
// Tests for the engine. Run them with:  build.bat test  (or npm run test:engine)
//
// Each test is a plain function. CHECK(...) prints the line that failed and
// carries on. To add a test: write a function, then call it from main().

#include <cmath>
#include <cstdio>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "encoding.h"
#include "library.h"
#include "matcher.h"
#include "pitch.h"
#include "rbtree.h"
#include "trie.h"

using namespace std;

struct TestSong {
    string title;
    string composer;
    string notesText;
    vector<float> midi;
    vector<float> beats;
};

// Made from data/songs.json by scripts/gen-test-library.mjs
const vector<TestSong> SONGS = {
#include "library.inc"
};

const double PI = 3.14159265358979323846;

int checks = 0;
int failures = 0;

#define CHECK(condition)                                                  \
    do {                                                                  \
        checks++;                                                         \
        if (!(condition)) {                                               \
            failures++;                                                   \
            printf("  FAILED line %d: %s\n", __LINE__, #condition);       \
        }                                                                 \
    } while (0)

// ------------------------------------------------------------------ helpers

void loadAllSongs(Matcher& matcher) {
    for (int i = 0; i < (int)SONGS.size(); i++) {
        matcher.addSong(SONGS[i].title, SONGS[i].composer, SONGS[i].midi);
    }
}

RankKey makeKey(float score, int song) {
    RankKey key;
    key.score = score;
    key.song = song;
    return key;
}

// Adds a hummed note: a tone with overtones, a little vibrato, and a soft
// start and end.
void addTone(vector<float>& audio, float midi, double seconds, float sampleRate, double& phase) {
    int count = (int)(seconds * sampleRate);
    for (int i = 0; i < count; i++) {
        double t = i / (double)sampleRate;
        double vibrato = 1.0 + 0.004 * sin(2 * PI * 5.5 * t);
        phase += 2 * PI * midiToHz(midi) * vibrato / sampleRate;
        double edge = min(1.0, min(t / 0.02, (seconds - t) / 0.03));
        double wave = sin(phase) + 0.5 * sin(2 * phase) + 0.25 * sin(3 * phase);
        audio.push_back((float)(0.3 * max(0.0, edge) * wave / 1.75));
    }
}

void addSilence(vector<float>& audio, double seconds, float sampleRate) {
    int count = (int)(seconds * sampleRate);
    for (int i = 0; i < count; i++) audio.push_back(0);
}

vector<float> cut(const vector<float>& list, int start, int count) {
    return vector<float>(list.begin() + start, list.begin() + start + count);
}

// ------------------------------------------------------ Saif: pitch, encoding

void testPitch() {
    PitchDetector detector;
    float sampleRate = 44100;
    vector<float> notes = {45, 57, 64, 72, 81};
    for (int i = 0; i < (int)notes.size(); i++) {
        vector<float> audio;
        double phase = 0;
        addTone(audio, notes[i], 0.1, sampleRate, phase);
        PitchResult result = detector.detect(cut(audio, 1000, 2048), sampleRate);
        CHECK(result.voiced);
        CHECK(fabs(hzToMidi(result.hz) - notes[i]) < 0.15f);
    }
    vector<float> silence(2048, 0);
    CHECK(!detector.detect(silence, sampleRate).voiced);
    CHECK(!detector.detect(vector<float>(), sampleRate).voiced);
}

void testNoteTracker() {
    float sampleRate = 22050;
    vector<float> audio;
    double phase = 0;
    addTone(audio, 60, 0.35, sampleRate, phase);
    addTone(audio, 64, 0.35, sampleRate, phase);
    addSilence(audio, 0.06, sampleRate);
    addTone(audio, 64, 0.35, sampleRate, phase);    // the same note again
    addTone(audio, 59, 0.35, sampleRate, phase);
    addSilence(audio, 0.2, sampleRate);

    PitchDetector detector;
    NoteTracker tracker;
    vector<Note> notes;
    Note note;
    for (int start = 0; start + 1024 <= (int)audio.size(); start += 256) {
        PitchResult result = detector.detect(cut(audio, start, 1024), sampleRate);
        Frame frame;
        frame.voiced = result.voiced;
        if (result.voiced) frame.midi = hzToMidi(result.hz);
        frame.loudness = result.loudness;
        frame.timeMs = 1000.0 * start / sampleRate;
        if (tracker.addFrame(frame, note)) notes.push_back(note);
    }
    if (tracker.finish(note)) notes.push_back(note);

    CHECK(notes.size() == 4);
    if (notes.size() == 4) {
        vector<float> expected = {60, 64, 64, 59};
        for (int i = 0; i < 4; i++) CHECK(fabs(notes[i].midi - expected[i]) < 0.3f);
    }
}

void testEncoding() {
    vector<float> tune = {60, 62, 62, 59, 67};
    vector<float> sameTuneOffKey = {65.3f, 67.1f, 67.4f, 63.9f, 72.2f};
    EncodedMelody a = encodeMelody(tune, 0.6f);
    EncodedMelody b = encodeMelody(sameTuneOffKey, 0.6f);
    CHECK(stepsToText(a.steps) == "USDU");
    CHECK(stepsToText(b.steps) == "USDU");
    CHECK(fabs(a.semitones[3] - 8) < 0.0001f);
    CHECK(encodeMelody(vector<float>(), 0.6f).steps.empty());
    CHECK(encodeMelody(vector<float>(1, 60.0f), 0.6f).steps.empty());
}

// ----------------------------------------------------- Saif: library and trie

void testLibraryParser() {
    CHECK(parseNote("C4/1") == 60);
    CHECK(parseNote("D#5/0.5") == 75);
    CHECK(parseNote("Bb3/2") == 58);
    CHECK(parseNote("H4/1") == -1);
    CHECK(parseNote("C4") == -1);
    CHECK(parseNote("C4/") == -1);
    CHECK(parseNote("C4/1.") == -1);
    CHECK(parseNote("") == -1);

    // Every song in the project must parse to the same pitches JavaScript got.
    for (int i = 0; i < (int)SONGS.size(); i++) {
        vector<float> midi;
        CHECK(parseNotes(SONGS[i].notesText, midi));
        CHECK(midi == SONGS[i].midi);
    }

    Matcher matcher;
    CHECK(matcher.addSongFromText("Good", "Nobody", "C4/1 D4/1 E4/1") == 0);
    CHECK(matcher.addSongFromText("Bad", "Nobody", "C4/1 oops E4/1") == -1);
    CHECK(matcher.getLibrary().count() == 1);
}

void testTrieExactMatch() {
    Trie trie;
    vector<Step> ode = encodeMelody(SONGS[0].midi, 0.5f).steps;
    trie.insertSong(0, ode);

    vector<Step> query(ode.begin() + 4, ode.begin() + 12);
    vector<TrieMatch> matches = trie.search(query, 0);
    bool found = false;
    for (int i = 0; i < (int)matches.size(); i++) {
        if (matches[i].offset == 4 && matches[i].distance == 0) found = true;
    }
    CHECK(found);
    CHECK(trie.search(vector<Step>(), 4).empty());
}

void testTrieMistakes() {
    Trie trie;
    trie.insertSong(0, {UP, UP, DOWN, SAME});

    // UP hummed as SAME is half a mistake, so a budget of 1 is enough.
    vector<TrieMatch> matches = trie.search({UP, SAME, DOWN, SAME}, 1);
    CHECK(!matches.empty() && matches[0].distance == 1);

    // UP hummed as DOWN is a full mistake and costs 2.
    CHECK(trie.search({UP, DOWN, DOWN, SAME}, 1).empty());
    CHECK(!trie.search({UP, DOWN, DOWN, SAME}, 2).empty());
}

void testTriePruning() {
    Trie trie;
    for (int i = 0; i < (int)SONGS.size(); i++) {
        trie.insertSong(i, encodeMelody(SONGS[i].midi, 0.5f).steps);
    }
    vector<Step> steps = encodeMelody(SONGS[5].midi, 0.5f).steps;
    vector<Step> query(steps.begin(), steps.begin() + 12);
    vector<TrieMatch> matches = trie.search(query, 4);

    TrieStats stats = trie.getStats();
    printf("     trie %d nodes, visited %d, pruned %d, matched %d\n",
           trie.getNodeCount(), stats.visited, stats.pruned, stats.matched);
    CHECK(stats.visited < trie.getNodeCount() / 2);
    CHECK((int)trie.getVisits().size() == stats.visited);
    CHECK(!matches.empty() && matches[0].distance == 0);
}

// ------------------------------------------------------ Ammar: red-black tree

void testTreeRandom() {
    // std::set does the same job, so it tells us the right answers.
    RBTree tree;
    set<int> expected;
    mt19937 random(7);
    for (int i = 0; i < 6000; i++) {
        int n = random() % 1000;
        RankKey key = makeKey(0, n);
        if (random() % 3 == 0) {
            CHECK(tree.remove(key) == (expected.erase(n) == 1));
        } else {
            CHECK(tree.insert(key) == expected.insert(n).second);
        }
        if (i % 50 == 0) CHECK(tree.validate() > 0);
    }
    CHECK(tree.validate() > 0);
    CHECK(tree.getSize() == (int)expected.size());

    vector<RankKey> all = tree.topK(tree.getSize());
    int i = 0;
    for (int n : expected) {
        CHECK(all[i].song == n);
        i++;
    }
    CHECK(tree.getHeight() <= 2 * log2(tree.getSize() + 1.0));
}

void testTreeStaysBalanced() {
    // Sorted input is the worst case: a plain BST would be 4096 levels deep.
    RBTree tree;
    for (int i = 0; i < 4096; i++) tree.insert(makeKey(0, i));
    CHECK(tree.validate() > 0);
    CHECK(tree.getHeight() <= 26);
    CHECK(tree.getCounters().rotations > 0);

    for (int i = 0; i < 4096; i += 2) CHECK(tree.remove(makeKey(0, i)));
    CHECK(tree.validate() > 0);
    CHECK(tree.getSize() == 2048);
    CHECK(!tree.contains(makeKey(0, 0)) && tree.contains(makeKey(0, 1)));

    for (int i = 1; i < 4096; i += 2) tree.remove(makeKey(0, i));
    CHECK(tree.getSize() == 0 && tree.validate() > 0);
    CHECK(tree.insert(makeKey(1, 1)) && !tree.insert(makeKey(1, 1)));
    tree.clear();
    CHECK(tree.getSize() == 0 && tree.topK(5).empty());
}

void testTreeOrder() {
    RBTree tree;
    tree.insert(makeKey(0.5f, 1));
    tree.insert(makeKey(0.9f, 2));
    tree.insert(makeKey(0.5f, 0));
    vector<RankKey> top = tree.topK(2);
    CHECK(top.size() == 2);
    CHECK(top[0].song == 2);    // highest score first
    CHECK(top[1].song == 0);    // equal scores: the smaller id first
}

void testTreeSnapshot() {
    RBTree tree;
    vector<int> keys = {5, 3, 8, 1, 4, 7, 9, 2, 6};
    for (int i = 0; i < (int)keys.size(); i++) tree.insert(makeKey(0, keys[i]));
    vector<RBSnapshotNode> nodes = tree.snapshot();
    CHECK(nodes.size() == 9);
    CHECK(!nodes[0].red);
    for (int i = 0; i < (int)nodes.size(); i++) {
        if (!nodes[i].red) continue;
        if (nodes[i].left != -1) CHECK(!nodes[nodes[i].left].red);
        if (nodes[i].right != -1) CHECK(!nodes[nodes[i].right].red);
    }
}

// ------------------------------------------------------------ Ammar: matcher

void testOffKeyHums() {
    mt19937 random(11);
    normal_distribution<float> wobble(0, 0.18f);
    int correct = 0;
    for (int s = 0; s < (int)SONGS.size(); s++) {
        Matcher matcher;
        loadAllSongs(matcher);
        int total = SONGS[s].midi.size();
        int count = min(11, total);
        int start = (total - count) / 3;
        int shift = (int)(random() % 11) - 5;
        for (int i = 0; i < count; i++) {
            matcher.pushNote(SONGS[s].midi[start + i] + shift + wobble(random), i * 320, 300);
        }
        vector<Candidate> top = matcher.getResult().top;
        if (!top.empty() && top[0].song == s) correct++;
        else printf("     missed: %s\n", SONGS[s].title.c_str());
        CHECK(matcher.getRanking().validate() > 0);
    }
    printf("     first place %d / %d\n", correct, (int)SONGS.size());
    CHECK(correct >= (int)SONGS.size() * 9 / 10);
}

void testSkippedAndWrongNote() {
    int correct = 0;
    for (int s = 0; s < (int)SONGS.size(); s++) {
        Matcher matcher;
        loadAllSongs(matcher);
        vector<float> hum = cut(SONGS[s].midi, 0, min(14, (int)SONGS[s].midi.size()));
        hum.erase(hum.begin() + 5);
        hum[8] += 1;
        for (int i = 0; i < (int)hum.size(); i++) matcher.pushNote(hum[i] - 3, i * 260, 250);

        vector<Candidate> top = matcher.getResult().top;
        for (int i = 0; i < (int)top.size() && i < 3; i++) {
            if (top[i].song == s) correct++;
        }
    }
    printf("     in the top three %d / %d\n", correct, (int)SONGS.size());
    CHECK(correct >= (int)SONGS.size() * 8 / 10);
}

void testLeaderboard() {
    Matcher matcher;
    loadAllSongs(matcher);
    matcher.search();    // nothing hummed yet, must not crash
    CHECK(matcher.getResult().top.empty());

    float early = 0;
    for (int i = 0; i < 14; i++) {
        matcher.pushNote(SONGS[0].midi[i] + 2, 300 * i, 280);
        vector<Candidate> top = matcher.getResult().top;
        for (int k = 1; k < (int)top.size(); k++) CHECK(top[k - 1].score >= top[k].score);
        if (i == 5) early = matcher.getResult().confidence;
    }
    CHECK(matcher.getResult().top[0].song == 0);
    CHECK(matcher.getResult().confidence > early);
    CHECK(matcher.getResult().confidence > 0.5f);

    matcher.reset();
    CHECK(matcher.getResult().top.empty());
    CHECK(matcher.getRanking().getSize() == 0);

    // The second hum must not remember the first one.
    for (int i = 0; i < 10; i++) matcher.pushNote(SONGS[1].midi[i], 300 * i, 280);
    CHECK(matcher.getResult().top[0].song == 1);
    CHECK(matcher.getRanking().validate() > 0);
}

void testRealAudio() {
    float sampleRate = 22050;
    vector<int> picks = {0, 1, 4, 9, 16, 30};
    int correct = 0;
    for (int p = 0; p < (int)picks.size(); p++) {
        const TestSong& song = SONGS[picks[p]];
        Matcher matcher;
        loadAllSongs(matcher);

        vector<float> audio;
        double phase = 0;
        int count = min(12, (int)song.midi.size());
        for (int i = 0; i < count; i++) {
            addTone(audio, song.midi[i] - 2, 0.18 + 0.12 * song.beats[i], sampleRate, phase);
        }
        addSilence(audio, 0.2, sampleRate);

        for (int start = 0; start + 1024 <= (int)audio.size(); start += 256) {
            matcher.pushFrame(cut(audio, start, 1024), sampleRate, 1000.0 * start / sampleRate);
        }
        matcher.endInput();

        vector<Candidate> top = matcher.getResult().top;
        if (!top.empty() && top[0].song == picks[p]) correct++;
        else printf("     missed: %s\n", song.title.c_str());
    }
    printf("     first place %d / %d\n", correct, (int)picks.size());
    CHECK(correct >= 5);
}

// --------------------------------------------------------------------- main

void run(const char* name, void (*test)()) {
    int before = failures;
    test();
    printf("%s  %s\n", failures == before ? "ok  " : "FAIL", name);
}

int main() {
    printf("%d songs\n\n", (int)SONGS.size());

    printf("-- Saif --\n");
    run("pitch: finds the right frequency", testPitch);
    run("pitch: splits a hum into notes", testNoteTracker);
    run("encoding: same tune in another key gives the same steps", testEncoding);
    run("library: reads note text", testLibraryParser);
    run("trie: exact match", testTrieExactMatch);
    run("trie: mistakes cost what they should", testTrieMistakes);
    run("trie: pruning skips most of the tree", testTriePruning);

    printf("\n-- Ammar --\n");
    run("rbtree: 6000 random operations against std::set", testTreeRandom);
    run("rbtree: sorted input stays balanced", testTreeStaysBalanced);
    run("rbtree: best score first", testTreeOrder);
    run("rbtree: snapshot matches the tree", testTreeSnapshot);
    run("matcher: off-key hums find their song", testOffKeyHums);
    run("matcher: a skipped and a wrong note", testSkippedAndWrongNote);
    run("matcher: leaderboard and confidence", testLeaderboard);
    run("everything: from sound to song", testRealAudio);

    printf("\n%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
