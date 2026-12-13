// library.h  (SAIF)
//
// Keeps the songs and loads them into the trie. Songs are written as text in
// data/songs.json, for example "E4/1 D#5/0.5": note name, octave, then beats.

#ifndef LIBRARY_H
#define LIBRARY_H

#include <string>
#include <vector>

#include "trie.h"
#include "types.h"

struct Song {
    int id = 0;
    std::string title;
    std::string composer;
    std::vector<float> midi;
    EncodedMelody melody;
};

class SongLibrary {
public:
    // Both return the new song's id. The text version returns -1 if the text
    // has a mistake in it.
    int addSong(const std::string& title, const std::string& composer,
                const std::vector<float>& midi, Trie& trie);
    int addSongFromText(const std::string& title, const std::string& composer,
                        const std::string& notesText, Trie& trie);

    int count() const { return songs.size(); }
    const Song& getSong(int id) const { return songs[id]; }

private:
    std::vector<Song> songs;    // a song's id is its position in here
};

// "E4/1" -> 64. Returns -1 if the text is not a valid note.
int parseNote(const std::string& token);

// Reads a whole line of notes. Returns false if any note is invalid.
bool parseNotes(const std::string& text, std::vector<float>& midi);

#endif
