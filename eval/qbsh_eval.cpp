// qbsh_eval.cpp  (AMMAR)
//
// Tests the engine on real people humming: the MIR-QBSH corpus (Roger Jang,
// MIR Lab, National Tsing Hua University). 48 songs, 4431 recordings by
// about 195 people. Every recording starts at the beginning of its song.
//
// Two ways to run each recording:
//   audio  the .wav goes through our own pitch detector, like the microphone
//   pitch  the hand-labelled pitch track (.pv) is used instead of our detector
// Comparing the two shows how much is lost in pitch detection and how much in
// matching.
//
// Usage: qbsh_eval <corpus folder> [audio|pitch|both] [tolerance] [--list out.csv]

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "MidiFile.h"
#include "WavFile.h"
#include "matcher.h"
#include "pitch.h"

using namespace std;
namespace fs = std::filesystem;

const float PV_FRAME_MS = 32;       // .pv files: one value per 256 samples at 8 kHz
const int TOP_RANKS = 10;           // MIREX scores the top 10

struct Query {
    string wavPath;
    string pvPath;
    string year;
    int expectedSong = -1;
};

// Running totals for one way of running the queries.
struct Score {
    int queries = 0;
    int hits[TOP_RANKS + 1] = {0};  // hits[k] = right song at rank k (1-based)
    int notFound = 0;               // not in the top 10
    double reciprocalSum = 0;
    double searchMillis = 0;

    void add(int rank, double millis) {
        queries++;
        searchMillis += millis;
        if (rank >= 1 && rank <= TOP_RANKS) {
            hits[rank]++;
            reciprocalSum += 1.0 / rank;
        } else {
            notFound++;
        }
    }

    double topK(int k) const {
        int sum = 0;
        for (int r = 1; r <= k; r++) sum += hits[r];
        return queries ? 100.0 * sum / queries : 0;
    }

    double mrr() const { return queries ? reciprocalSum / queries : 0; }
};

// Position of the right song in the ranking (1 = first), or 0 if not in the top 10.
static int rankOf(const Matcher& matcher, int song) {
    vector<RankKey> top = matcher.getRanking().topK(TOP_RANKS);
    for (int i = 0; i < (int)top.size(); i++) {
        if (top[i].song == song) return i + 1;
    }
    return 0;
}

// Feeds the recording to the engine in overlapping frames, the way the browser
// does: 43 ms windows, a new one every ~11 ms.
static bool runAudio(Matcher& matcher, const string& path) {
    WavReader wav;
    vector<float> samples;
    float rate = 0;
    if (!wav.read(path, samples, rate)) return false;

    int frameSize = (int)(rate * 0.043f);
    int hop = max(1, frameSize / 4);
    vector<float> frame(frameSize);
    for (int start = 0; start + frameSize <= (int)samples.size(); start += hop) {
        copy(samples.begin() + start, samples.begin() + start + frameSize, frame.begin());
        matcher.pushFrame(frame, rate, 1000.0 * start / rate);
    }
    matcher.endInput();
    return true;
}

// Uses the labelled pitch instead of our detector, but still our note tracker.
static bool runPitch(Matcher& matcher, const string& path) {
    ifstream in(path);
    if (!in) return false;

    NoteTracker tracker;
    Note note;
    float value;
    int index = 0;
    while (in >> value) {
        Frame frame;
        frame.voiced = value > 0;
        frame.midi = value;
        frame.loudness = frame.voiced ? 1.0f : 0.0f;
        frame.timeMs = index * PV_FRAME_MS;
        if (tracker.addFrame(frame, note)) matcher.pushNote(note.midi, note.startMs, note.durationMs);
        index++;
    }
    if (tracker.finish(note)) matcher.pushNote(note.midi, note.startMs, note.durationMs);
    return true;
}

static int loadSongs(Matcher& matcher, const fs::path& midiDir, map<string, int>& idOf) {
    vector<fs::path> files;
    for (const auto& entry : fs::directory_iterator(midiDir)) {
        if (entry.path().extension() == ".mid") files.push_back(entry.path());
    }
    sort(files.begin(), files.end());

    MidiReader reader;
    for (const fs::path& file : files) {
        vector<float> midi;
        if (!reader.readMelody(file.string(), midi)) {
            printf("could not read %s\n", file.string().c_str());
            continue;
        }
        string name = file.stem().string();
        idOf[name] = matcher.addSong(name, "MIR-QBSH", midi);
    }
    return idOf.size();
}

static vector<Query> findQueries(const fs::path& waveDir, const map<string, int>& idOf) {
    vector<Query> queries;
    for (const auto& entry : fs::recursive_directory_iterator(waveDir)) {
        if (entry.path().extension() != ".wav") continue;
        auto song = idOf.find(entry.path().stem().string());
        if (song == idOf.end()) continue;

        Query q;
        q.wavPath = entry.path().string();
        fs::path pv = entry.path();
        pv.replace_extension(".pv");
        if (fs::exists(pv)) q.pvPath = pv.string();
        q.year = entry.path().parent_path().parent_path().filename().string();
        q.expectedSong = song->second;
        queries.push_back(q);
    }
    sort(queries.begin(), queries.end(), [](const Query& a, const Query& b) { return a.wavPath < b.wavPath; });
    return queries;
}

static void printScore(const char* name, const Score& s) {
    printf("%-6s %6d  top1 %5.1f%%  top3 %5.1f%%  top5 %5.1f%%  top10 %5.1f%%  MRR %.3f  missed %5.1f%%  %.2f ms/query\n",
           name, s.queries, s.topK(1), s.topK(3), s.topK(5), s.topK(10), s.mrr(),
           s.queries ? 100.0 * s.notFound / s.queries : 0, s.queries ? s.searchMillis / s.queries : 0);
}

struct Options {
    fs::path corpus;
    bool audio = true;
    bool pitch = true;
    float tolerance = 1.0f;
    string listPath;
};

static Options readOptions(int argc, char** argv) {
    Options o;
    o.corpus = argv[1];
    string mode = argc > 2 ? argv[2] : "both";
    o.audio = mode == "audio" || mode == "both";
    o.pitch = mode == "pitch" || mode == "both";
    if (argc > 3 && string(argv[3]).rfind("--", 0) != 0) o.tolerance = stof(argv[3]);
    for (int i = 1; i + 1 < argc; i++) {
        if (string(argv[i]) == "--list") o.listPath = argv[i + 1];
    }
    return o;
}

// Runs one recording one way. Returns its rank (0 = not in the top 10), or -1
// if the file could not be read. Adds the time to `millis`.
static int runOne(Matcher& matcher, bool useAudio, const Query& q, double& millis) {
    matcher.reset();
    auto t0 = chrono::steady_clock::now();
    bool ok = useAudio ? runAudio(matcher, q.wavPath) : runPitch(matcher, q.pvPath);
    if (!ok) return -1;
    millis = chrono::duration<double, milli>(chrono::steady_clock::now() - t0).count();
    return rankOf(matcher, q.expectedSong);
}

int main(int argc, char** argv) {
    if (argc < 2) {
        printf("usage: qbsh_eval <MIR-QBSH-corpus folder> [audio|pitch|both] [tolerance] [--list out.csv]\n");
        return 1;
    }
    Options o = readOptions(argc, argv);

    Matcher matcher;
    matcher.setTolerance(o.tolerance);
    map<string, int> idOf;
    int songs = loadSongs(matcher, o.corpus / "midiFile", idOf);
    vector<Query> queries = findQueries(o.corpus / "waveFile", idOf);
    printf("%d songs, %d recordings, trie %d nodes, tolerance %.2f\n\n",
           songs, (int)queries.size(), matcher.getTrie().getNodeCount(), o.tolerance);

    Score audio, pitch;
    map<string, Score> audioByYear;
    ofstream list;
    if (!o.listPath.empty()) {
        list.open(o.listPath);
        list << "file,song,audio_rank,pitch_rank\n";
    }

    for (const Query& q : queries) {
        int audioRank = -1, pitchRank = -1;
        double ms = 0;
        if (o.audio) {
            audioRank = runOne(matcher, true, q, ms);
            if (audioRank >= 0) {
                audio.add(audioRank, ms);
                audioByYear[q.year].add(audioRank, ms);
            }
        }
        if (o.pitch && !q.pvPath.empty()) {
            pitchRank = runOne(matcher, false, q, ms);
            if (pitchRank >= 0) pitch.add(pitchRank, ms);
        }
        if (list.is_open()) list << q.wavPath << "," << q.expectedSong << "," << audioRank << "," << pitchRank << "\n";
    }

    if (o.audio) printScore("audio", audio);
    if (o.pitch) printScore("pitch", pitch);
    if (o.audio) {
        printf("\naudio by recording year:\n");
        for (const auto& year : audioByYear) printScore(year.first.c_str(), year.second);
    }
    return 0;
}
