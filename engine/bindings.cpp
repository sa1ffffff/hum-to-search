// bindings.cpp  (AMMAR)
//
// The bridge to the website. Emscripten turns our C++ into WebAssembly, and
// this file says which functions JavaScript may call.
//
// The names in EMSCRIPTEN_BINDINGS (bottom of the file) and in every set("...")
// are a promise to the front end. Rename one and the page breaks, unless
// src/engine/types.ts changes with it.
//
// `val` is "some JavaScript value". val::object() is {} and val::array() is [].

#include <emscripten/bind.h>
#include <emscripten/val.h>

#include <string>
#include <vector>

#include "encoding.h"
#include "matcher.h"

using namespace std;
using emscripten::val;

// JavaScript numbers -> C++ vector
static vector<float> toVector(const val& numbers) {
    return emscripten::convertJSArrayToNumberVector<float>(numbers);
}

// C++ vectors -> JavaScript typed arrays. `new_` makes a copy, so JavaScript
// never points into our memory, which can move when it grows.
static val toFloat32Array(const vector<float>& data) {
    val view(emscripten::typed_memory_view(data.size(), data.data()));
    return val::global("Float32Array").new_(view);
}

static val toInt32Array(const vector<int>& data) {
    val view(emscripten::typed_memory_view(data.size(), data.data()));
    return val::global("Int32Array").new_(view);
}

static val toUint8Array(const vector<unsigned char>& data) {
    val view(emscripten::typed_memory_view(data.size(), data.data()));
    return val::global("Uint8Array").new_(view);
}

// ------------------------------------------- C++ structs -> JavaScript objects

static val candidateToJs(const Candidate& c) {
    val out = val::object();
    out.set("song", c.song);
    out.set("score", c.score);
    out.set("contourScore", c.contourScore);
    out.set("intervalScore", c.intervalScore);
    out.set("distance", c.distance);
    out.set("offset", c.offset);
    out.set("length", c.length);
    return out;
}

// Thousands of nodes: six plain arrays are much faster to hand over than
// thousands of little objects.
static val visitsToJs(const vector<TrieVisit>& visits) {
    vector<int> node, parent;
    vector<unsigned char> step, depth, best, state;
    for (int i = 0; i < (int)visits.size(); i++) {
        node.push_back(visits[i].nodeId);
        parent.push_back(visits[i].parentId);
        step.push_back(visits[i].step);
        depth.push_back(visits[i].depth);
        best.push_back(visits[i].best);
        state.push_back(visits[i].state);
    }
    val out = val::object();
    out.set("node", toInt32Array(node));
    out.set("parent", toInt32Array(parent));
    out.set("step", toUint8Array(step));
    out.set("depth", toUint8Array(depth));
    out.set("best", toUint8Array(best));
    out.set("state", toUint8Array(state));
    return out;
}

// --------------------------------------------------- what JavaScript can call

class Engine {
public:
    int addSong(const string& title, const string& composer, const val& midi) {
        return matcher.addSong(title, composer, toVector(midi));
    }

    int addSongFromText(const string& title, const string& composer, const string& notesText) {
        return matcher.addSongFromText(title, composer, notesText);
    }

    val pushFrame(const val& samples, float sampleRate, double timeMs) {
        FrameReport report = matcher.pushFrame(toVector(samples), sampleRate, timeMs);
        val out = val::object();
        out.set("hz", report.pitch.hz);
        out.set("clarity", report.pitch.clarity);
        out.set("rms", report.pitch.loudness);
        out.set("voiced", report.pitch.voiced);
        out.set("midi", report.midi);
        out.set("activeMidi", report.activeMidi);
        out.set("noteCompleted", report.noteCompleted);
        out.set("searched", report.searched);
        return out;
    }

    bool pushNote(float midi, double startMs, double durationMs) {
        matcher.pushNote(midi, startMs, durationMs);
        return true;
    }

    bool endInput() { return matcher.endInput(); }
    void research() { matcher.search(); }
    void reset() { matcher.reset(); }
    void setTolerance(float value) { matcher.setTolerance(value); }
    float tolerance() const { return matcher.getTolerance(); }
    int budgetFor(int steps) const { return matcher.budgetFor(steps); }

    val notes() const {
        val out = val::array();
        for (int i = 0; i < (int)matcher.getNotes().size(); i++) {
            Note note = matcher.getNotes()[i];
            val item = val::object();
            item.set("midi", note.midi);
            item.set("startMs", note.startMs);
            item.set("durationMs", note.durationMs);
            out.call<void>("push", item);
        }
        return out;
    }

    val outcome() const {
        const SearchResult& r = matcher.getResult();
        val out = val::object();
        out.set("version", r.version);
        out.set("query", stepsToText(r.query.steps));
        out.set("querySemitones", toFloat32Array(r.query.semitones));
        out.set("budget", r.budget);
        out.set("candidateCount", r.candidateCount);
        out.set("confidence", r.confidence);
        out.set("searchMicros", r.searchMicros);

        val top = val::array();
        for (int i = 0; i < (int)r.top.size(); i++) {
            top.call<void>("push", candidateToJs(r.top[i]));
        }
        out.set("top", top);

        val trie = val::object();
        trie.set("visited", r.trieStats.visited);
        trie.set("pruned", r.trieStats.pruned);
        trie.set("matched", r.trieStats.matched);
        out.set("trieStats", trie);

        val rank = val::object();
        rank.set("inserts", r.rankStats.inserts);
        rank.set("erases", r.rankStats.removes);
        rank.set("rotations", r.rankStats.rotations);
        rank.set("recolors", r.rankStats.recolors);
        rank.set("unchanged", r.rankStats.unchanged);
        out.set("rankStats", rank);

        out.set("trace", visitsToJs(r.visits));
        return out;
    }

    val rankingSnapshot() const {
        const RBTree& tree = matcher.getRanking();
        vector<RBSnapshotNode> copy = tree.snapshot();

        val nodes = val::array();
        for (int i = 0; i < (int)copy.size(); i++) {
            val node = val::object();
            node.set("song", copy[i].key.song);
            node.set("score", copy[i].key.score);
            node.set("red", copy[i].red);
            node.set("left", copy[i].left);
            node.set("right", copy[i].right);
            nodes.call<void>("push", node);
        }

        val out = val::object();
        out.set("nodes", nodes);
        out.set("height", tree.getHeight());
        out.set("blackHeight", tree.validate());
        out.set("size", tree.getSize());
        return out;
    }

    val stats() const {
        val out = val::object();
        out.set("songs", matcher.getLibrary().count());
        out.set("trieNodes", matcher.getTrie().getNodeCount());
        out.set("triePostings", matcher.getTrie().getPostingCount());
        out.set("trieDepth", matcher.getTrie().getMaxDepth());
        out.set("queryWindow", QUERY_WINDOW);
        out.set("minQuerySteps", MIN_QUERY_STEPS);
        return out;
    }

    string songContour(int id) const {
        if (id < 0 || id >= matcher.getLibrary().count()) return "";
        return stepsToText(matcher.getLibrary().getSong(id).melody.steps);
    }

private:
    Matcher matcher;
};

EMSCRIPTEN_BINDINGS(hum_to_search) {
    emscripten::class_<Engine>("Engine")
        .constructor<>()
        .function("addSong", &Engine::addSong)
        .function("addSongFromText", &Engine::addSongFromText)
        .function("pushFrame", &Engine::pushFrame)
        .function("pushNote", &Engine::pushNote)
        .function("endInput", &Engine::endInput)
        .function("research", &Engine::research)
        .function("reset", &Engine::reset)
        .function("setTolerance", &Engine::setTolerance)
        .function("tolerance", &Engine::tolerance)
        .function("budgetFor", &Engine::budgetFor)
        .function("notes", &Engine::notes)
        .function("outcome", &Engine::outcome)
        .function("rankingSnapshot", &Engine::rankingSnapshot)
        .function("stats", &Engine::stats)
        .function("songContour", &Engine::songContour);
}
