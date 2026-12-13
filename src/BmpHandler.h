#pragma once
#include <vector>
#include <string>
#include <fstream>
#include <cstdint>
#include <cmath>
#include <iostream>

#pragma pack(push, 1)
struct BmpFileHeader {
    uint16_t fileType{ 0x4D42 }; // "BM"
    uint32_t fileSize{ 0 };
    uint16_t reserved1{ 0 };
    uint16_t reserved2{ 0 };
    uint32_t offsetData{ 54 };
};

struct BmpInfoHeader {
    uint32_t size{ 40 };
    int32_t width{ 0 };
    int32_t height{ 0 };
    uint16_t planes{ 1 };
    uint16_t bitCount{ 24 };
    uint32_t compression{ 0 };
    uint32_t sizeImage{ 0 };
    int32_t xPixelsPerMeter{ 2835 };
    int32_t yPixelsPerMeter{ 2835 };
    uint32_t colorsUsed{ 0 };
    uint32_t colorsImportant{ 0 };
};
#pragma pack(pop)

struct RgbImage {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> bgrData; // 픽셀당 B, G, R 3바이트
};

class BmpHandler {
public:
    static bool writeBmp(const std::string& filename, const RgbImage& img) {
        std::ofstream out(filename, std::ios::binary);
        if (!out) return false;

        int rowStride = img.width * 3;
        int padding = (4 - (rowStride % 4)) % 4;
        uint32_t dataSize = (rowStride + padding) * img.height;

        BmpFileHeader fileHeader;
        fileHeader.fileSize = sizeof(BmpFileHeader) + sizeof(BmpInfoHeader) + dataSize;

        BmpInfoHeader infoHeader;
        infoHeader.width = img.width;
        infoHeader.height = img.height;
        infoHeader.sizeImage = dataSize;

        out.write(reinterpret_cast<const char*>(&fileHeader), sizeof(fileHeader));
        out.write(reinterpret_cast<const char*>(&infoHeader), sizeof(infoHeader));

        uint8_t padBytes[3] = { 0, 0, 0 };
        for (int y = 0; y < img.height; ++y) {
            out.write(reinterpret_cast<const char*>(&img.bgrData[y * rowStride]), rowStride);
            if (padding > 0) {
                out.write(reinterpret_cast<const char*>(padBytes), padding);
            }
        }
        return true;
    }

    static bool readBmp(const std::string& filename, RgbImage& img) {
        std::ifstream in(filename, std::ios::binary);
        if (!in) return false;

        BmpFileHeader fileHeader;
        BmpInfoHeader infoHeader;
        in.read(reinterpret_cast<char*>(&fileHeader), sizeof(fileHeader));
        in.read(reinterpret_cast<char*>(&infoHeader), sizeof(infoHeader));

        if (fileHeader.fileType != 0x4D42 || infoHeader.bitCount != 24) return false;

        img.width = infoHeader.width;
        img.height = std::abs(infoHeader.height);
        int rowStride = img.width * 3;
        int padding = (4 - (rowStride % 4)) % 4;
        img.bgrData.resize(rowStride * img.height);

        in.seekg(fileHeader.offsetData, std::ios::beg);
        for (int y = 0; y < img.height; ++y) {
            in.read(reinterpret_cast<char*>(&img.bgrData[y * rowStride]), rowStride);
            in.ignore(padding);
        }
        return true;
    }

    // 원본과 복원 이미지 간의 PSNR(dB) 계산
    static double calculatePsnr(const RgbImage& orig, const RgbImage& recon) {
        if (orig.bgrData.size() != recon.bgrData.size() || orig.bgrData.empty()) return 0.0;
        double mse = 0.0;
        for (size_t i = 0; i < orig.bgrData.size(); ++i) {
            double diff = static_cast<double>(orig.bgrData[i]) - static_cast<double>(recon.bgrData[i]);
            mse += diff * diff;
        }
        mse /= static_cast<double>(orig.bgrData.size());
        if (mse < 1e-10) return 99.99;
        return 10.0 * std::log10((255.0 * 255.0) / mse);
    }

    // 실험용 32x32 테스트 BMP 5종 자동 생성
    static void generateSampleDataset(const std::string& dir) {
        const int W = 32, H = 32;
        // 1. 컬러 체크무늬 (RLE 압축 효율 높음)
        RgbImage img1{ W, H, std::vector<uint8_t>(W * H * 3) };
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                bool isWhite = ((x / 4) + (y / 4)) % 2 == 0;
                int idx = (y * W + x) * 3;
                img1.bgrData[idx] = isWhite ? 255 : 0;
                img1.bgrData[idx + 1] = isWhite ? 255 : 85;
                img1.bgrData[idx + 2] = isWhite ? 255 : 255;
            }
        }
        writeBmp(dir + "/sample1_checker.bmp", img1);

        // 2. RGB 그라데이션 (연속 픽셀이 적어 RLE 압축률이 낮은 대조군)
        RgbImage img2{ W, H, std::vector<uint8_t>(W * H * 3) };
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                int idx = (y * W + x) * 3;
                img2.bgrData[idx] = static_cast<uint8_t>((y * 255) / (H - 1));
                img2.bgrData[idx + 1] = static_cast<uint8_t>(((W - 1 - x) * 255) / (W - 1));
                img2.bgrData[idx + 2] = static_cast<uint8_t>((x * 255) / (W - 1));
            }
        }
        writeBmp(dir + "/sample2_gradient.bmp", img2);

        // 3. 십자 타겟 마커
        RgbImage img3{ W, H, std::vector<uint8_t>(W * H * 3, 255) };
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                int idx = (y * W + x) * 3;
                if (std::abs(x - 16) <= 1 || std::abs(y - 16) <= 1) {
                    img3.bgrData[idx] = 255; img3.bgrData[idx + 1] = 0; img3.bgrData[idx + 2] = 0;
                }
                else if ((x - 16) * (x - 16) + (y - 16) * (y - 16) <= 100 &&
                    (x - 16) * (x - 16) + (y - 16) * (y - 16) >= 64) {
                    img3.bgrData[idx] = 0; img3.bgrData[idx + 1] = 170; img3.bgrData[idx + 2] = 0;
                }
            }
        }
        writeBmp(dir + "/sample3_crosshair.bmp", img3);

        // 4. 수평 컬러 바 (행 단위 RLE 최적 패턴)
        RgbImage img4{ W, H, std::vector<uint8_t>(W * H * 3) };
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                int idx = (y * W + x) * 3;
                int band = (y / 8) % 4;
                img4.bgrData[idx] = (band == 0 || band == 3) ? 255 : 0;
                img4.bgrData[idx + 1] = (band == 1 || band == 3) ? 255 : 0;
                img4.bgrData[idx + 2] = (band == 2 || band == 3) ? 255 : 0;
            }
        }
        writeBmp(dir + "/sample4_colorbars.bmp", img4);

        // 5. 4분할 컬러 블록
        RgbImage img5{ W, H, std::vector<uint8_t>(W * H * 3) };
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                int idx = (y * W + x) * 3;
                bool right = (x >= W / 2), top = (y >= H / 2);
                img5.bgrData[idx] = (!right && !top) ? 255 : 0;
                img5.bgrData[idx + 1] = (right && !top) ? 255 : (top && right ? 255 : 0);
                img5.bgrData[idx + 2] = (!right && top) ? 255 : (top && right ? 255 : 0);
            }
        }
        writeBmp(dir + "/sample5_quadrants.bmp", img5);
    }
};
