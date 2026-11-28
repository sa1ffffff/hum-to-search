// encoding.h  (SAIF)
//
// Takes the key out of a melody. Two people humming the same tune start on
// different notes, but the tune goes up and down in the same places. So we
// keep the movements and throw the actual notes away.
//
//   notes:      C  C  G  G  A      (60 60 67 67 69)
//   steps:         S  U  S  U
//   semitones:     0 +7  0 +2

#ifndef ENCODING_H
#define ENCODING_H

#include <string>
#include <vector>

#include "types.h"

// A movement smaller than sameLimit semitones counts as SAME.
EncodedMelody encodeMelody(const std::vector<float>& midi, float sameLimit);

// "SUSU" for the example above.
std::string stepsToText(const std::vector<Step>& steps);

#endif
