#include "BmpHandler.h"
#include "WavHandler.h"
#include "ImageCodec.h"
#include "QpskModem.h"
#include "Experiment.h"
#include <iostream>
#include <filesystem>

namespace fs = std::filesystem;

int main() {
    const std::string dataDir = "data";
    const std::string resultDir = "results";
    fs::create_directories(dataDir);
    fs::create_directories(resultDir);

    std::cout << "=================================================================\n";
    std::cout << "  C++ SSTV Acoustic Modem (6-bit Quantization + RLE + QPSK WAV)  \n";
    std::cout << "=================================================================\n";

    // 1. 샘플 BMP 5종 자동 생성 및 무음 지연 WAV 동기화·복원 검증
    BmpHandler::generateSampleDataset(dataDir);
    QpskModem modem(44100, 2000.0, 22, 0.5);

    std::cout << "\n[기본 검증] 0.5초 무음 지연 삽입 WAV 파일의 프리앰블 동기화 및 복원 테스트\n";
    std::string names[5] = { "sample1_checker.bmp", "sample2_gradient.bmp",
                            "sample3_crosshair.bmp", "sample4_colorbars.bmp", "sample5_quadrants.bmp" };

    for (int i = 0; i < 5; ++i) {
        RgbImage orig;
        BmpHandler::readBmp(dataDir + "/" + names[i], orig);

        auto rleBits = ImageCodec::encodeQuantizedRle(orig);
        auto txWave = modem.modulate(rleBits);

        // 앞에 0.5초(22,050 샘플) 무음 추가 후 WAV 저장 및 재로드
        std::vector<double> delayedWave(22050, 0.0);
        delayedWave.insert(delayedWave.end(), txWave.begin(), txWave.end());
        std::string wavPath = resultDir + "/delayed_" + names[i] + ".wav";
        WavHandler::writeWav(wavPath, delayedWave);

        std::vector<double> loadedWave;
        uint32_t sr = 0;
        WavHandler::readWav(wavPath, loadedWave, sr);

        size_t detectedStart = modem.detectSyncStart(loadedWave);
        size_t expectedStart = 22050 + (16 * modem.getSamplesPerSymbol());
        auto rxBits = modem.demodulate(loadedWave, detectedStart, rleBits.size());
        RgbImage recon = ImageCodec::decodeQuantizedRle(rxBits);
        BmpHandler::writeBmp(resultDir + "/recon_clean_rle_" + names[i], recon);

        std::cout << " - " << names[i]
            << " | 동기오차: " << static_cast<long long>(detectedStart) - static_cast<long long>(expectedStart) << " samples"
            << " | BER: " << Experiment::calculateBer(rleBits, rxBits)
            << " | 복원PSNR: " << BmpHandler::calculatePsnr(orig, recon) << " dB\n";
    }

    // 2. 실험 1: 압축 효율 및 전송 시간 단축률 벤치마크
    Experiment::runCompressionBenchmark(dataDir, resultDir);

    // 3. 실험 2 (D1): AWGN 잡음 환경에서 이론 BER 대조 및 3가지 프로토콜 PSNR 비교
    RgbImage targetImg;
    BmpHandler::readBmp(dataDir + "/sample1_checker.bmp", targetImg);
    Experiment::runNoiseRobustnessComparison(targetImg, resultDir);

    // 4. 실험 3 (D2): 심볼 길이 파라미터 영향 및 RLE 에러 전파·동기 오차 실패 사례 분석
    Experiment::runFailureAndParameterAnalysis(targetImg, resultDir);

    std::cout << "\n모든 실험 완료! 'results/' 폴더에서 CSV, WAV, 복원 BMP 파일을 확인하세요.\n";
    return 0;
}