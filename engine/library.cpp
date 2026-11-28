// library.cpp  (SAIF)

#include "library.h"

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

// How many semitones above C each letter is. -1 = not a note letter.
static int semitoneOfLetter(char letter) {
    if (letter == 'C') return 0;
    if (letter == 'D') return 2;
    if (letter == 'E') return 4;
    if (letter == 'F') return 5;
    if (letter == 'G') return 7;
    if (letter == 'A') return 9;
    if (letter == 'B') return 11;
    return -1;
}

static bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

// Reads a note piece by piece: letter, optional # or b, octave, '/', beats.
// Only the pitch is kept. Beats are checked but not used, because people hum
// at very different speeds.
int parseNote(const string& token) {
    int length = token.size();
    int i = 0;
    if (length == 0) return -1;

    int semitone = semitoneOfLetter(token[i]);
    if (semitone == -1) return -1;
    i++;

    if (i < length && token[i] == '#') { semitone++; i++; }
    else if (i < length && token[i] == 'b') { semitone--; i++; }

    if (i >= length || !isDigit(token[i])) return -1;
    int octave = token[i] - '0';
    i++;

    if (i >= length || token[i] != '/') return -1;
    i++;

    if (i >= length || !isDigit(token[i])) return -1;
    bool seenDot = false;
    while (i < length) {
        if (token[i] == '.' && !seenDot && i + 1 < length) seenDot = true;
        else if (!isDigit(token[i])) return -1;
        i++;
    }

    // MIDI numbering: C4 is 60, so octave 0 begins at 12.
    return (octave + 1) * 12 + semitone;
}

// Cuts the text at the spaces and reads the notes one by one.
bool parseNotes(const string& text, vector<float>& midi) {
    midi.clear();
    string token;
    for (int i = 0; i <= (int)text.size(); i++) {
        bool atEnd = (i == (int)text.size());
        if (!atEnd && text[i] != ' ') {
            token += text[i];
            continue;
        }
        if (token.empty()) continue;    // two spaces in a row

        int pitch = parseNote(token);
        if (pitch == -1) return false;
        midi.push_back((float)pitch);
        token = "";
    }
    return !midi.empty();
}
