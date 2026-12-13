#pragma once
#include "BmpHandler.h"
#include <vector>
#include <cstdint>
#include <algorithm>

class ImageCodec {
public:
    // 모드 1: 비압축 원본 비트열 (width 16bit + height 16bit + 24bit BGR 픽셀)
    static std::vector<uint8_t> encodeRaw(const RgbImage& img) {
        std::vector<uint8_t> bits;
        appendBits(bits, static_cast<uint32_t>(img.width), 16);
        appendBits(bits, static_cast<uint32_t>(img.height), 16);
        for (uint8_t byteVal : img.bgrData) {
            appendBits(bits, byteVal, 8);
        }
        return bits;
    }

    static RgbImage decodeRaw(const std::vector<uint8_t>& bits) {
        RgbImage img;
        if (bits.size() < 32) return img;
        img.width = static_cast<int>(readBits(bits, 0, 16));
        img.height = static_cast<int>(readBits(bits, 16, 16));
        if (img.width <= 0 || img.width > 256 || img.height <= 0 || img.height > 256) {
            img.width = 32; img.height = 32;
        }
        size_t totalBytes = static_cast<size_t>(img.width * img.height * 3);
        img.bgrData.resize(totalBytes, 0);

        size_t cursor = 32;
        for (size_t i = 0; i < totalBytes && cursor + 8 <= bits.size(); ++i) {
            img.bgrData[i] = static_cast<uint8_t>(readBits(bits, cursor, 8));
            cursor += 8;
        }
        return img;
    }

    // 모드 2: 6비트 색상 양자화(RGB 각 2비트) + 행(Row) 단위 RLE 압축
    // 헤더: width(16bit) + height(16bit) + payloadBits(32bit)
    // 페이로드 패킷(12bit): runLength(6bit, 1~63) + quantizedColor6bit(6bit)
    static std::vector<uint8_t> encodeQuantizedRle(const RgbImage& img) {
        std::vector<uint8_t> payload;
        for (int y = 0; y < img.height; ++y) {
            int x = 0;
            while (x < img.width) {
                uint8_t color6 = quantizePixel6Bit(img, x, y);
                uint32_t run = 1;
                while (x + static_cast<int>(run) < img.width && run < 63 &&
                    quantizePixel6Bit(img, x + static_cast<int>(run), y) == color6) {
                    ++run;
                }
                appendBits(payload, run, 6);
                appendBits(payload, color6, 6);
                x += static_cast<int>(run);
            }
        }

        std::vector<uint8_t> stream;
        appendBits(stream, static_cast<uint32_t>(img.width), 16);
        appendBits(stream, static_cast<uint32_t>(img.height), 16);
        appendBits(stream, static_cast<uint32_t>(payload.size()), 32);
        stream.insert(stream.end(), payload.begin(), payload.end());
        return stream;
    }

    static RgbImage decodeQuantizedRle(const std::vector<uint8_t>& bits) {
        RgbImage img;
        if (bits.size() < 64) return img;
        img.width = static_cast<int>(readBits(bits, 0, 16));
        img.height = static_cast<int>(readBits(bits, 16, 16));
        if (img.width <= 0 || img.width > 256 || img.height <= 0 || img.height > 256) {
            img.width = 32; img.height = 32;
        }
        img.bgrData.assign(static_cast<size_t>(img.width * img.height * 3), 0);

        size_t cursor = 64;
        size_t totalPixels = static_cast<size_t>(img.width * img.height);
        size_t pixelIdx = 0;

        while (cursor + 12 <= bits.size() && pixelIdx < totalPixels) {
            uint32_t run = readBits(bits, cursor, 6);
            uint8_t color6 = static_cast<uint8_t>(readBits(bits, cursor + 6, 6));
            cursor += 12;

            if (run == 0) run = 1; // 잡음으로 0이 되었을 때 무한루프 방지
            uint8_t b, g, r;
            dequantizePixel6Bit(color6, b, g, r);

            for (uint32_t k = 0; k < run && pixelIdx < totalPixels; ++k, ++pixelIdx) {
                img.bgrData[pixelIdx * 3] = b;
                img.bgrData[pixelIdx * 3 + 1] = g;
                img.bgrData[pixelIdx * 3 + 2] = r;
            }
        }
        return img;
    }

    // 선택 기능 S1: 3중 반복 부호(Repetition Code) 인코딩/디코딩
    static std::vector<uint8_t> applyRepetitionEncode(const std::vector<uint8_t>& bits) {
        std::vector<uint8_t> out;
        out.reserve(bits.size() * 3);
        for (uint8_t b : bits) {
            out.push_back(b); out.push_back(b); out.push_back(b);
        }
        return out;
    }

    static std::vector<uint8_t> applyRepetitionDecode(const std::vector<uint8_t>& codedBits) {
        std::vector<uint8_t> out;
        out.reserve(codedBits.size() / 3);
        for (size_t i = 0; i + 2 < codedBits.size(); i += 3) {
            int sum = codedBits[i] + codedBits[i + 1] + codedBits[i + 2];
            out.push_back(sum >= 2 ? 1 : 0);
        }
        return out;
    }

private:
    static uint8_t quantizePixel6Bit(const RgbImage& img, int x, int y) {
        size_t idx = static_cast<size_t>((y * img.width + x) * 3);
        uint8_t b2 = (img.bgrData[idx] >> 6) & 0x03;
        uint8_t g2 = (img.bgrData[idx + 1] >> 6) & 0x03;
        uint8_t r2 = (img.bgrData[idx + 2] >> 6) & 0x03;
        return static_cast<uint8_t>((r2 << 4) | (g2 << 2) | b2);
    }

    static void dequantizePixel6Bit(uint8_t color6, uint8_t& b, uint8_t& g, uint8_t& r) {
        // 2비트 값(0,1,2,3)을 0~255 대표값(0, 85, 170, 255)으로 복원
        uint8_t r2 = (color6 >> 4) & 0x03;
        uint8_t g2 = (color6 >> 2) & 0x03;
        uint8_t b2 = color6 & 0x03;
        r = static_cast<uint8_t>(r2 * 85);
        g = static_cast<uint8_t>(g2 * 85);
        b = static_cast<uint8_t>(b2 * 85);
    }

    static void appendBits(std::vector<uint8_t>& bits, uint32_t value, int numBits) {
        for (int i = numBits - 1; i >= 0; --i) {
            bits.push_back((value >> i) & 1);
        }
    }

    static uint32_t readBits(const std::vector<uint8_t>& bits, size_t offset, int numBits) {
        uint32_t val = 0;
        for (int i = 0; i < numBits && offset + i < bits.size(); ++i) {
            val = (val << 1) | (bits[offset + i] & 1);
        }
        return val;
    }
};
