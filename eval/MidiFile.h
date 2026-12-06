// MidiFile.h  (SAIF)
//
// Reads the melody out of a standard MIDI file: the pitch of every note, in
// the order they are played. Only what the evaluation needs, nothing more.
//
// A MIDI file is a header chunk ("MThd") followed by track chunks ("MTrk").
// A track is a list of events, each one preceded by a "delta time": how many
// ticks after the previous event it happens.

#ifndef MIDIFILE_H
#define MIDIFILE_H

#include <algorithm>
#include <fstream>
#include <string>
#include <vector>

struct MidiNoteOn {
    long tick;
    int pitch;
};

class MidiReader {
public:
    // Fills `midi` with the note pitches in time order. If two notes start on
    // the same tick (should not happen in a melody) the higher one is kept.
    bool readMelody(const std::string& path, std::vector<float>& midi) {
        std::ifstream in(path, std::ios::binary);
        if (!in) return false;
        data.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        pos = 0;

        if (!expect("MThd")) return false;
        long headerLength = readFixed(4);
        int format = readFixed(2);
        int trackCount = readFixed(2);
        readFixed(2);                       // ticks per beat, not needed
        pos = 8 + headerLength;
        if (format > 1) return false;       // format 2 is not a single song

        std::vector<MidiNoteOn> notes;
        for (int t = 0; t < trackCount; t++) {
            if (!readTrack(notes)) return false;
        }

        std::stable_sort(notes.begin(), notes.end(), [](const MidiNoteOn& a, const MidiNoteOn& b) {
            if (a.tick != b.tick) return a.tick < b.tick;
            return a.pitch > b.pitch;
        });

        midi.clear();
        long lastTick = -1;
        for (const MidiNoteOn& note : notes) {
            if (note.tick == lastTick) continue;   // a chord: keep the top note only
            midi.push_back((float)note.pitch);
            lastTick = note.tick;
        }
        return !midi.empty();
    }

private:
    std::vector<char> data;
    size_t pos = 0;

    int byteAt(size_t i) const { return (unsigned char)data[i]; }

    bool expect(const char* tag) {
        if (pos + 4 > data.size()) return false;
        for (int i = 0; i < 4; i++) {
            if (data[pos + i] != tag[i]) return false;
        }
        pos += 4;
        return true;
    }

    // Big-endian number made of `count` bytes.
    long readFixed(int count) {
        long value = 0;
        for (int i = 0; i < count && pos < data.size(); i++) value = (value << 8) | byteAt(pos++);
        return value;
    }

    // Variable-length number: 7 bits per byte, the top bit says "more follows".
    long readVariable() {
        long value = 0;
        while (pos < data.size()) {
            int b = byteAt(pos++);
            value = (value << 7) | (b & 0x7F);
            if ((b & 0x80) == 0) break;
        }
        return value;
    }

    bool readTrack(std::vector<MidiNoteOn>& notes) {
        if (!expect("MTrk")) return false;
        long length = readFixed(4);
        size_t end = std::min(data.size(), pos + (size_t)length);

        long tick = 0;
        int status = 0;    // "running status": an event may reuse the last status byte
        while (pos < end) {
            tick += readVariable();
            if (pos >= end) break;

            int b = byteAt(pos);
            if (b & 0x80) {
                status = b;
                pos++;
            }

            if (status == 0xFF) {                    // meta event: type, length, data
                pos++;
                pos += readVariable();
            } else if (status == 0xF0 || status == 0xF7) {   // system exclusive
                pos += readVariable();
            } else {
                int kind = status & 0xF0;
                int first = byteAt(pos++);
                int second = 0;
                if (kind != 0xC0 && kind != 0xD0) second = byteAt(pos++);  // these two have one data byte
                if (kind == 0x90 && second > 0) notes.push_back({tick, first});
            }
        }
        pos = end;
        return true;
    }
};

#endif
