// library.cpp  (SAIF)

#include "library.h"

#include <algorithm>
#include <map>
#include <sstream>

#include "encoding.h"

using namespace std;

// Library notes are whole semitones, so any limit below 1 works here.
const float SONG_SAME_LIMIT = 0.5f;

int SongLibrary::addSong(const string& title, const string& composer,
                         const vector<float>& midi, Trie& trie) {
    Song song;
    song.id = songs.size();
    song.title = title;
    song.composer = composer;
    song.midi = midi;
    song.melody = encodeMelody(midi, SONG_SAME_LIMIT);

    trie.insertSong(song.id, song.melody.steps);
    songs.push_back(song);
    return song.id;
}

int SongLibrary::addSongFromText(const string& title, const string& composer,
                                 const string& notesText, Trie& trie) {
    vector<float> midi;
    if (!parseNotes(notesText, midi)) return -1;
    return addSong(title, composer, midi, trie);
}

// Semitones above C for each note letter.
const map<char, int> LETTER_SEMITONE = {
    {'C', 0}, {'D', 2}, {'E', 4}, {'F', 5}, {'G', 7}, {'A', 9}, {'B', 11}};

static bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

// Beats like "1", "0.5" or "2.25": digits, at most one dot, not at either end.
static bool isValidBeats(const string& beats) {
    if (beats.empty() || !isDigit(beats[0]) || beats.back() == '.') return false;
    if (count(beats.begin(), beats.end(), '.') > 1) return false;
    return all_of(beats.begin(), beats.end(), [](char c) { return isDigit(c) || c == '.'; });
}

// "D#5/0.5" -> 75. Beats are checked but not kept: people hum at any speed.
int parseNote(const string& token) {
    size_t slash = token.find('/');
    if (slash == string::npos || slash < 2) return -1;
    string pitch = token.substr(0, slash);
    if (LETTER_SEMITONE.count(pitch[0]) == 0 || !isValidBeats(token.substr(slash + 1))) return -1;

    int semitone = LETTER_SEMITONE.at(pitch[0]);
    int i = 1;
    if (pitch[i] == '#') { semitone++; i++; }
    else if (pitch[i] == 'b') { semitone--; i++; }

    // exactly one octave digit must be left
    if (i != (int)pitch.size() - 1 || !isDigit(pitch[i])) return -1;
    int octave = pitch[i] - '0';
    return (octave + 1) * 12 + semitone;    // MIDI: C4 = 60
}

// Splits the line at whitespace and reads each note.
bool parseNotes(const string& text, vector<float>& midi) {
    midi.clear();
    istringstream words(text);
    string token;
    while (words >> token) {
        int pitch = parseNote(token);
        if (pitch == -1) return false;
        midi.push_back((float)pitch);
    }
    return !midi.empty();
}
