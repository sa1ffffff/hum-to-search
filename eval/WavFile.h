// WavFile.h  (SAIF)
//
// Reads an uncompressed (PCM) WAV file into floats between -1 and 1.
// MIR-QBSH uses 8 kHz, 8-bit, mono. 16-bit and stereo are handled too.
//
// A WAV file is a "RIFF" container made of chunks. We need two of them:
// "fmt " (sample rate, channels, bits) and "data" (the samples).

#ifndef WAVFILE_H
#define WAVFILE_H

#include <algorithm>
#include <fstream>
#include <string>
#include <vector>

class WavReader {
public:
    bool read(const std::string& path, std::vector<float>& samples, float& sampleRate) {
        std::ifstream in(path, std::ios::binary);
        if (!in) return false;
        std::vector<char> d((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (d.size() < 12 || std::string(d.data(), 4) != "RIFF" || std::string(d.data() + 8, 4) != "WAVE")
            return false;

        int channels = 0, bits = 0, format = 0;
        size_t pos = 12;
        while (pos + 8 <= d.size()) {
            std::string id(d.data() + pos, 4);
            size_t size = little(d, pos + 4, 4);
            size_t body = pos + 8;
            if (id == "fmt ") {
                format = little(d, body, 2);
                channels = little(d, body + 2, 2);
                sampleRate = (float)little(d, body + 4, 4);
                bits = little(d, body + 14, 2);
            } else if (id == "data") {
                if (format != 1 || channels < 1 || (bits != 8 && bits != 16)) return false;
                size = std::min(size, d.size() - body);   // some files claim more than they have
                decode(d, body, size, channels, bits, samples);
                return true;
            }
            pos = body + size + (size % 2);   // chunks are padded to an even length
        }
        return false;
    }

private:
    static size_t little(const std::vector<char>& d, size_t at, int count) {
        size_t value = 0;
        for (int i = count - 1; i >= 0; i--) value = (value << 8) | (unsigned char)d[at + i];
        return value;
    }

    // 8-bit samples are unsigned (128 = silence), 16-bit are signed.
    // With more than one channel we keep the first.
    static void decode(const std::vector<char>& d, size_t start, size_t size, int channels, int bits,
                       std::vector<float>& samples) {
        int bytes = bits / 8;
        int frame = bytes * channels;
        samples.clear();
        for (size_t i = start; i + frame <= start + size; i += frame) {
            if (bits == 8) {
                samples.push_back(((unsigned char)d[i] - 128) / 128.0f);
            } else {
                short value = (short)((unsigned char)d[i] | ((unsigned char)d[i + 1] << 8));
                samples.push_back(value / 32768.0f);
            }
        }
    }
};

#endif
