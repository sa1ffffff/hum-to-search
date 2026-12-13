// pitch.h  (SAIF)
//
// Sound in, notes out. Two classes:
//   PitchDetector: one short piece of sound -> one frequency
//   NoteTracker:   a stream of frequencies  -> separate notes

#ifndef PITCH_H
#define PITCH_H

#include <vector>

#include "types.h"

// The answer for one short piece of sound (a "frame", about 43 ms).
struct PitchResult {
    float hz = 0;           // the frequency, or 0 if nobody is humming
    float clarity = 0;      // 0 = noise, 1 = very clean tone
    float loudness = 0;
    bool voiced = false;    // true if we found a usable pitch
};

class PitchDetector {
public:
    PitchResult detect(const std::vector<float>& samples, float sampleRate);

private:
    // difference[lag] says how much the sound differs from itself shifted by
    // `lag` samples. A small value means the wave repeats after that lag.
    std::vector<float> difference;

    void fillDifference(const std::vector<float>& samples, int window, int maxLag);
    void normaliseDifference(int maxLag);
    int findBestLag(int minLag, int maxLag);
    float refineLag(int lag, int maxLag);
};

// One frame's result with its time, ready for the NoteTracker.
struct Frame {
    bool voiced = false;
    float midi = 0;
    float loudness = 0;
    double timeMs = 0;
};

class NoteTracker {
public:
    // Give it one frame. Returns true when a note just ended (copied to `out`).
    bool addFrame(const Frame& frame, Note& out);

    // The humming stopped: finish the note in progress, if there is one.
    bool finish(Note& out);

    void reset();
    bool hasNote() const;
    float currentPitch() const;

private:
    std::vector<float> notePitches;      // frames of the note being hummed now
    std::vector<float> pendingPitches;   // frames that might be the next note
    double noteStartMs = 0;
    double pendingStartMs = 0;
    double lastVoicedMs = 0;
    double lastFrameMs = -1;             // -1 = no frame seen yet
    double frameGapMs = 10;              // time between two frames
    float loudestSoFar = 0;
    bool gotQuiet = false;
    int silentFrames = 0;

    void startNote(const Frame& frame);
    bool endNote(double endMs, Note& out);
    bool handleNewPitch(const Frame& frame, Note& out);
};

// Frequency to pitch number and back. A4 is 440 Hz and number 69.
float hzToMidi(float hz);
float midiToHz(float midi);

// The middle value of a list.
float median(std::vector<float> values);

// Loudness of the samples from `start` to the end.
float loudnessOf(const std::vector<float>& samples, int start);

#endif
