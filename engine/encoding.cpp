// encoding.cpp  (SAIF)

#include "encoding.h"

using namespace std;

// O(n): looks at each pair of neighbours once.
EncodedMelody encodeMelody(const vector<float>& midi, float sameLimit) {
    EncodedMelody melody;
    for (int i = 1; i < (int)midi.size(); i++) {
        float change = midi[i] - midi[i - 1];

        Step step = SAME;
        if (change >= sameLimit) step = UP;
        else if (change <= -sameLimit) step = DOWN;

        melody.steps.push_back(step);
        melody.semitones.push_back(change);
    }
    return melody;
}

string stepsToText(const vector<Step>& steps) {
    string text;
    for (int i = 0; i < (int)steps.size(); i++) {
        if (steps[i] == UP) text += 'U';
        else if (steps[i] == DOWN) text += 'D';
        else text += 'S';
    }
    return text;
}
