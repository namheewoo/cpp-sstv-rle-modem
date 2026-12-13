#pragma once
#include <vector>
#include <string>
#include <fstream>
#include <cstdint>
#include <algorithm>
#include <cmath>

#pragma pack(push, 1)
struct WaveHeader {
    char chunkID[4] = { 'R', 'I', 'F', 'F' };
    uint32_t chunkSize = 0;
    char format[4] = { 'W', 'A', 'V', 'E' };
    char subChunk1ID[4] = { 'f', 'm', 't', ' ' };
    uint32_t subChunk1Size = 16;
    uint16_t audioFormat = 1; // PCM
    uint16_t numChannels = 1; // Mono
    uint32_t sampleRate = 44100;
    uint32_t byteRate = 44100 * 2;
    uint16_t blockAlign = 2;
    uint16_t bitsPerSample = 16;
    char subChunk2ID[4] = { 'd', 'a', 't', 'a' };
    uint32_t subChunk2Size = 0;
};
#pragma pack(pop)

class WavHandler {
public:
    static constexpr uint32_t DEFAULT_SAMPLE_RATE = 44100;

    static bool writeWav(const std::string& filename, const std::vector<double>& signal,
        uint32_t sampleRate = DEFAULT_SAMPLE_RATE) {
        std::ofstream out(filename, std::ios::binary);
        if (!out) return false;

        WaveHeader header;
        header.sampleRate = sampleRate;
        header.byteRate = sampleRate * 2;
        header.subChunk2Size = static_cast<uint32_t>(signal.size() * sizeof(int16_t));
        header.chunkSize = 36 + header.subChunk2Size;

        out.write(reinterpret_cast<const char*>(&header), sizeof(header));

        std::vector<int16_t> pcm(signal.size());
        for (size_t i = 0; i < signal.size(); ++i) {
            double clamped = std::max(-1.0, std::min(1.0, signal[i]));
            pcm[i] = static_cast<int16_t>(std::round(clamped * 32000.0));
        }
        out.write(reinterpret_cast<const char*>(pcm.data()), header.subChunk2Size);
        return true;
    }

    static bool readWav(const std::string& filename, std::vector<double>& signal, uint32_t& sampleRate) {
        std::ifstream in(filename, std::ios::binary);
        if (!in) return false;

        WaveHeader header;
        in.read(reinterpret_cast<char*>(&header), sizeof(header));
        if (header.audioFormat != 1 || header.bitsPerSample != 16) return false;

        sampleRate = header.sampleRate;
        size_t numSamples = header.subChunk2Size / sizeof(int16_t);
        std::vector<int16_t> pcm(numSamples);
        in.read(reinterpret_cast<char*>(pcm.data()), header.subChunk2Size);

        signal.resize(numSamples);
        for (size_t i = 0; i < numSamples; ++i) {
            signal[i] = static_cast<double>(pcm[i]) / 32000.0;
        }
        return true;
    }
};
