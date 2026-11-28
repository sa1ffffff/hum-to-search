// pitch.cpp  (SAIF)

#include "pitch.h"

#include <algorithm>
#include <cmath>

using namespace std;

// ---------------------------------------------------------------- settings

const float LOWEST_HZ = 70;            // a deep male hum
const float HIGHEST_HZ = 1100;         // a high whistle
const float GOOD_DIP = 0.15f;          // a dip below this is surely a repeat
const float WORST_DIP = 0.45f;         // a dip above this is just noise
const float SILENCE_LOUDNESS = 0.008f;

const double SHORTEST_NOTE_MS = 70;    // anything shorter is a glitch
const float SAME_NOTE_RANGE = 0.8f;    // within 0.8 semitone = still the same note
const int FRAMES_TO_CONFIRM = 3;       // frames needed to believe a new pitch
const int FRAMES_OF_SILENCE = 3;       // silent frames that end a note
const float QUIET_RATIO = 0.4f;        // below 40% of the peak = a dip
const float LOUD_AGAIN_RATIO = 0.7f;   // back above 70% = the note was sung again

// ----------------------------------------------------------- small helpers

float hzToMidi(float hz) {
    return 69.0f + 12.0f * log2(hz / 440.0f);
}

float midiToHz(float midi) {
    return 440.0f * pow(2.0f, (midi - 69.0f) / 12.0f);
}

float median(vector<float> values) {
    if (values.empty()) return 0;
    sort(values.begin(), values.end());
    int middle = values.size() / 2;
    if (values.size() % 2 == 1) return values[middle];
    return 0.5f * (values[middle] + values[middle - 1]);
}

// Root mean square: square everything, take the average, take the root.
// A plain average would be useless, sound swings above and below zero.
float loudnessOf(const vector<float>& samples, int start) {
    int total = samples.size();
    double sum = 0;
    for (int i = start; i < total; i++) {
        sum += (double)samples[i] * samples[i];
    }
    return (float)sqrt(sum / (total - start));
}

// ----------------------------------------------------------- PitchDetector
//
// The idea is autocorrelation. A hum is a wave that repeats. Slide a copy of
// the sound over itself, and when the slide is exactly one wave long the two
// line up. That slide is the "lag", and frequency = sampleRate / lag.
//
// Instead of multiplying the two copies we subtract them (the YIN method).
// When they line up the difference is close to 0, so we look for a dip.

PitchResult PitchDetector::detect(const vector<float>& samples, float sampleRate) {
    PitchResult result;
    int total = samples.size();
    if (total < 64 || sampleRate <= 0) return result;

    result.loudness = loudnessOf(samples, 0);
    if (result.loudness < SILENCE_LOUDNESS) return result;

    // High notes repeat quickly (small lag), low notes slowly (big lag).
    int window = total / 2;
    int minLag = max(2, (int)(sampleRate / HIGHEST_HZ));
    int maxLag = min(window - 1, (int)(sampleRate / LOWEST_HZ));
    if (minLag + 2 >= maxLag) return result;

    fillDifference(samples, window, maxLag);
    normaliseDifference(maxLag);
    int lag = findBestLag(minLag, maxLag);

    float dip = difference[lag];
    result.clarity = min(1.0f, max(0.0f, 1.0f - dip));
    if (dip > WORST_DIP) return result;

    float hz = sampleRate / refineLag(lag, maxLag);
    if (hz >= LOWEST_HZ && hz <= HIGHEST_HZ) {
        result.hz = hz;
        result.voiced = true;
    }
    return result;
}

// Step 1: for every lag, how different is the sound from its shifted copy?
// Two loops, so O(window * maxLag).
void PitchDetector::fillDifference(const vector<float>& samples, int window, int maxLag) {
    difference.assign(maxLag + 1, 0.0f);
    for (int lag = 1; lag <= maxLag; lag++) {
        float sum = 0;
        for (int i = 0; i < window; i++) {
            float gap = samples[i] - samples[i + lag];
            sum += gap * gap;
        }
        difference[lag] = sum;
    }
}

// Step 2: divide each value by the average of all the values before it.
// Loud and quiet hums now look the same, so one fixed limit works for both.
void PitchDetector::normaliseDifference(int maxLag) {
    difference[0] = 1;
    float runningSum = 0;
    for (int lag = 1; lag <= maxLag; lag++) {
        runningSum += difference[lag];
        if (runningSum > 0) {
            difference[lag] = difference[lag] * lag / runningSum;
        } else {
            difference[lag] = 1;
        }
    }
}

// Step 3: take the FIRST good dip, not the deepest one. A wave that repeats
// every 100 samples also repeats every 200, and picking 200 would report the
// note one octave too low.
int PitchDetector::findBestLag(int minLag, int maxLag) {
    for (int lag = minLag; lag <= maxLag; lag++) {
        if (difference[lag] < GOOD_DIP) {
            // walk down to the bottom of this dip
            while (lag + 1 <= maxLag && difference[lag + 1] < difference[lag]) lag++;
            return lag;
        }
    }

    // No clear dip (a breathy hum). Use the lowest point there is.
    int best = minLag;
    for (int lag = minLag + 1; lag <= maxLag; lag++) {
        if (difference[lag] < difference[best]) best = lag;
    }
    return best;
}

// Step 4: the real bottom of the dip usually falls between two samples. Put a
// parabola through three points and use its lowest point.
float PitchDetector::refineLag(int lag, int maxLag) {
    if (lag <= 1 || lag >= maxLag) return (float)lag;
    float left = difference[lag - 1];
    float middle = difference[lag];
    float right = difference[lag + 1];
    float curve = left + right - 2.0f * middle;
    if (fabs(curve) <= 1e-9f) return (float)lag;    // flat, nothing to refine
    return lag + 0.5f * (left - right) / curve;
}

// ------------------------------------------------------------- NoteTracker

bool NoteTracker::addFrame(const Frame& frame, Note& out) {
    if (lastFrameMs >= 0 && frame.timeMs > lastFrameMs) {
        frameGapMs = frame.timeMs - lastFrameMs;
    }
    lastFrameMs = frame.timeMs;

    // Silence. One silent frame can be a mistake, three in a row is real.
    if (!frame.voiced) {
        pendingPitches.clear();
        silentFrames++;
        if (silentFrames >= FRAMES_OF_SILENCE && hasNote()) {
            return endNote(lastVoicedMs + frameGapMs, out);
        }
        return false;
    }

    silentFrames = 0;
    lastVoicedMs = frame.timeMs;

    if (!hasNote()) {
        startNote(frame);
        return false;
    }

    // The same note sung twice ("da-da"): the pitch never changes, but the
    // loudness drops and then comes back.
    if (frame.loudness < QUIET_RATIO * loudestSoFar) {
        gotQuiet = true;
    } else if (gotQuiet && frame.loudness > LOUD_AGAIN_RATIO * loudestSoFar) {
        bool ended = endNote(frame.timeMs, out);
        startNote(frame);
        pendingPitches.clear();
        return ended;
    }

    // Close to the current note: it belongs to it.
    if (fabs(frame.midi - currentPitch()) <= SAME_NOTE_RANGE) {
        notePitches.push_back(frame.midi);
        loudestSoFar = max(loudestSoFar, frame.loudness);
        pendingPitches.clear();
        return false;
    }

    return handleNewPitch(frame, out);
}

// The pitch moved away. It may be the next note or only a wobble, so we wait
// until it has stayed there for a few frames.
bool NoteTracker::handleNewPitch(const Frame& frame, Note& out) {
    bool nothingPending = pendingPitches.empty();
    if (nothingPending || fabs(frame.midi - median(pendingPitches)) > SAME_NOTE_RANGE) {
        pendingPitches.clear();
        pendingPitches.push_back(frame.midi);
        pendingStartMs = frame.timeMs;
    } else {
        pendingPitches.push_back(frame.midi);
    }

    if ((int)pendingPitches.size() < FRAMES_TO_CONFIRM) return false;

    // Confirmed. The old note ends where the new one began.
    bool ended = endNote(pendingStartMs, out);
    notePitches = pendingPitches;
    noteStartMs = pendingStartMs;
    loudestSoFar = frame.loudness;
    gotQuiet = false;
    pendingPitches.clear();
    return ended;
}

void NoteTracker::startNote(const Frame& frame) {
    notePitches.clear();
    notePitches.push_back(frame.midi);
    noteStartMs = frame.timeMs;
    loudestSoFar = frame.loudness;
    gotQuiet = false;
}

// Returns false if the note was too short to count.
bool NoteTracker::endNote(double endMs, Note& out) {
    bool longEnough = hasNote() && endMs - noteStartMs >= SHORTEST_NOTE_MS;
    if (longEnough) {
        out.midi = median(notePitches);
        out.startMs = noteStartMs;
        out.durationMs = endMs - noteStartMs;
    }
    notePitches.clear();
    loudestSoFar = 0;
    gotQuiet = false;
    return longEnough;
}

bool NoteTracker::finish(Note& out) {
    pendingPitches.clear();
    if (!hasNote()) return false;
    return endNote(lastVoicedMs + frameGapMs, out);
}

void NoteTracker::reset() {
    notePitches.clear();
    pendingPitches.clear();
    noteStartMs = 0;
    pendingStartMs = 0;
    lastVoicedMs = 0;
    lastFrameMs = -1;
    loudestSoFar = 0;
    gotQuiet = false;
    silentFrames = 0;
}

bool NoteTracker::hasNote() const {
    return !notePitches.empty();
}

// Median of the last 15 frames. The median ignores the odd wrong frame, an
// average would be pulled towards it.
float NoteTracker::currentPitch() const {
    int total = notePitches.size();
    int start = max(0, total - 15);
    vector<float> recent;
    for (int i = start; i < total; i++) recent.push_back(notePitches[i]);
    return median(recent);
}
