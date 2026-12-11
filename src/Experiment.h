#pragma once
#include "QpskModem.h"
#include "ImageCodec.h"
#include "WavHandler.h"
#include <random>
#include <fstream>
#include <iostream>
#include <iomanip>

class Experiment {
public:
    static std::vector<double> addAwgnNoise(const std::vector<double>& signal, double ebNoDb, double eb, unsigned int seed) {
        double ebNoLinear = std::pow(10.0, ebNoDb / 10.0);
        double no = eb / ebNoLinear;
        double sigma = std::sqrt(no / 2.0);

        std::mt19937 gen(seed);
        std::normal_distribution<double> gauss(0.0, sigma);

        std::vector<double> noisy = signal;
        for (double& s : noisy) s += gauss(gen);
        return noisy;
    }

    static double theoreticalQpskBer(double ebNoDb) {
        double ebNoLinear = std::pow(10.0, ebNoDb / 10.0);
        return 0.5 * std::erfc(std::sqrt(ebNoLinear));
    }

    static double calculateBer(const std::vector<uint8_t>& txBits, const std::vector<uint8_t>& rxBits) {
        size_t len = std::min(txBits.size(), rxBits.size());
        if (len == 0) return 1.0;
        size_t errors = 0;
        for (size_t i = 0; i < len; ++i) {
            if (txBits[i] != rxBits[i]) ++errors;
        }
        return static_cast<double>(errors) / static_cast<double>(len);
    }

    // 실험 1: 테스트 BMP 5종에 대한 비압축 vs 6비트 양자화+RLE 압축 전송 시간 단축률 비교
    static void runCompressionBenchmark(const std::string& dataDir, const std::string& resultDir) {
        std::string names[5] = { "sample1_checker.bmp", "sample2_gradient.bmp",
                                "sample3_crosshair.bmp", "sample4_colorbars.bmp", "sample5_quadrants.bmp" };
        QpskModem modem(44100, 2000.0, 22, 0.5);

        std::ofstream csv(resultDir + "/exp1_compression_efficiency.csv");
        csv << "Image,Raw_Bits,RLE_Bits,Time_Raw_sec,Time_RLE_sec,Time_Reduction_Pct,Clean_RLE_PSNR_dB\n";

        std::cout << "\n[실험 1] 이미지 특성별 비압축 vs 6비트 양자화+RLE 전송 시간 단축률 및 무잡음 화질\n";
        std::cout << "이미지명              | 비압축시간 | RLE시간  | 시간단축률 | 무잡음 RLE PSNR\n";
        std::cout << "--------------------------------------------------------------------------\n";

        for (const auto& name : names) {
            RgbImage orig;
            BmpHandler::readBmp(dataDir + "/" + name, orig);

            auto rawBits = ImageCodec::encodeRaw(orig);
            auto rleBits = ImageCodec::encodeQuantizedRle(orig);

            auto txRaw = modem.modulate(rawBits);
            auto txRle = modem.modulate(rleBits);

            // 무잡음 복원 화질 확인
            size_t startIdx = modem.detectSyncStart(txRle);
            auto rxRleBits = modem.demodulate(txRle, startIdx, rleBits.size());
            RgbImage reconRle = ImageCodec::decodeQuantizedRle(rxRleBits);
            double psnr = BmpHandler::calculatePsnr(orig, reconRle);

            double timeRaw = static_cast<double>(txRaw.size()) / 44100.0;
            double timeRle = static_cast<double>(txRle.size()) / 44100.0;
            double reductionPct = (1.0 - (timeRle / timeRaw)) * 100.0;

            csv << name << "," << rawBits.size() << "," << rleBits.size() << ","
                << timeRaw << "," << timeRle << "," << reductionPct << "," << psnr << "\n";

            std::cout << std::left << std::setw(21) << name << " | "
                << std::right << std::fixed << std::setprecision(2) << std::setw(7) << timeRaw << " s | "
                << std::setw(6) << timeRle << " s | "
                << std::setw(8) << reductionPct << " % | "
                << std::setw(10) << psnr << " dB\n";
        }
    }

    // 실험 2 (D1 검증): Eb/N0(0~12dB) 변화에 따른 [비압축 vs 단순 RLE vs 반복부호 RLE] BER 및 PSNR 비교
    static void runNoiseRobustnessComparison(const RgbImage& origImg, const std::string& resultDir) {
        QpskModem modem(44100, 2000.0, 22, 0.5);

        auto rawBits = ImageCodec::encodeRaw(origImg);
        auto rleBits = ImageCodec::encodeQuantizedRle(origImg);
        auto repRleBits = ImageCodec::applyRepetitionEncode(rleBits);

        auto txRaw = modem.modulate(rawBits);
        auto txRle = modem.modulate(rleBits);
        auto txRepRle = modem.modulate(repRleBits);

        // 데모 청취용 WAV 저장
        WavHandler::writeWav(resultDir + "/demo_tx_raw.wav", txRaw);
        WavHandler::writeWav(resultDir + "/demo_tx_rle.wav", txRle);

        std::ofstream csv(resultDir + "/exp2_snr_ber_psnr.csv");
        csv << "EbN0_dB,Theory_BER,Raw_BER,Raw_PSNR_dB,RLE_PSNR_dB,RepRLE_PSNR_dB\n";

        std::cout << "\n[실험 2] Eb/N0(0~12dB)별 이론 BER 대조 및 3가지 전송 프로토콜 화질(PSNR) 비교\n";
        std::cout << "Eb/N0 | Theory BER | Raw BER    | Raw PSNR | Simple RLE PSNR | RepCode RLE PSNR\n";
        std::cout << "---------------------------------------------------------------------------------\n";

        for (int db = 0; db <= 12; db += 2) {
            double ebNoDb = static_cast<double>(db);
            double theoryBer = theoreticalQpskBer(ebNoDb);

            // 1) 비압축 QPSK (Baseline)
            auto rxRawWave = addAwgnNoise(txRaw, ebNoDb, modem.getBitEnergy(), 100 + db);
            auto rxRawBits = modem.demodulate(rxRawWave, modem.detectSyncStart(rxRawWave), rawBits.size());
            double rawBer = calculateBer(rawBits, rxRawBits);
            RgbImage imgRaw = ImageCodec::decodeRaw(rxRawBits);
            double psnrRaw = BmpHandler::calculatePsnr(origImg, imgRaw);

            // 2) 단순 RLE 압축 QPSK (에러 전파 취약 대조군)
            auto rxRleWave = addAwgnNoise(txRle, ebNoDb, modem.getBitEnergy(), 200 + db);
            auto rxRleBits = modem.demodulate(rxRleWave, modem.detectSyncStart(rxRleWave), rleBits.size());
            RgbImage imgRle = ImageCodec::decodeQuantizedRle(rxRleBits);
            double psnrRle = BmpHandler::calculatePsnr(origImg, imgRle);

            // 3) 3중 반복 부호 적용 RLE QPSK (제안 프로토콜)
            auto rxRepWave = addAwgnNoise(txRepRle, ebNoDb, modem.getBitEnergy(), 300 + db);
            auto rxRepCodedBits = modem.demodulate(rxRepWave, modem.detectSyncStart(rxRepWave), repRleBits.size());
            auto rxRepDecodedBits = ImageCodec::applyRepetitionDecode(rxRepCodedBits);
            RgbImage imgRepRle = ImageCodec::decodeQuantizedRle(rxRepDecodedBits);
            double psnrRepRle = BmpHandler::calculatePsnr(origImg, imgRepRle);

            if (db == 4 || db == 8 || db == 12) {
                BmpHandler::writeBmp(resultDir + "/recon_raw_" + std::to_string(db) + "dB.bmp", imgRaw);
                BmpHandler::writeBmp(resultDir + "/recon_rle_" + std::to_string(db) + "dB.bmp", imgRle);
                BmpHandler::writeBmp(resultDir + "/recon_reprle_" + std::to_string(db) + "dB.bmp", imgRepRle);
            }

            csv << db << "," << theoryBer << "," << rawBer << ","
                << psnrRaw << "," << psnrRle << "," << psnrRepRle << "\n";

            std::cout << std::setw(4) << db << "dB | "
                << std::scientific << std::setprecision(2) << std::setw(10) << theoryBer << " | "
                << std::setw(10) << rawBer << " | "
                << std::fixed << std::setprecision(2) << std::setw(6) << psnrRaw << "dB | "
                << std::setw(13) << psnrRle << "dB | "
                << std::setw(14) << psnrRepRle << "dB\n";
        }
    }

    // 실험 3 (D2 고찰): 파라미터(N) 변화 및 RLE 에러 전파·동기 오차 실패 사례 재현
    static void runFailureAndParameterAnalysis(const RgbImage& origImg, const std::string& resultDir) {
        std::ofstream csv(resultDir + "/exp3_symbol_tradeoff.csv");
        csv << "SamplesPerSymbol_N,BaudRate_bps,RLE_AudioDuration_sec,BER_at_6dB,RepRLE_PSNR_at_6dB\n";

        std::cout << "\n[실험 3] 심볼당 샘플 수(N) 파라미터 변화 분석 (Eb/N0=6dB 고정)\n";
        auto rleBits = ImageCodec::encodeQuantizedRle(origImg);
        auto repRleBits = ImageCodec::applyRepetitionEncode(rleBits);

        for (int N : {11, 22, 44, 88}) {
            QpskModem modem(44100, 2000.0, N, 0.5);
            auto tx = modem.modulate(repRleBits);
            auto rx = addAwgnNoise(tx, 6.0, modem.getBitEnergy(), 400 + N);
            auto rxCoded = modem.demodulate(rx, modem.detectSyncStart(rx), repRleBits.size());
            double rawBer = calculateBer(repRleBits, rxCoded);
            auto recon = ImageCodec::decodeQuantizedRle(ImageCodec::applyRepetitionDecode(rxCoded));
            double psnr = BmpHandler::calculatePsnr(origImg, recon);

            double durationSec = static_cast<double>(tx.size()) / 44100.0;
            double bps = (44100.0 / N) * 2.0;
            csv << N << "," << bps << "," << durationSec << "," << rawBer << "," << psnr << "\n";

            std::cout << "N=" << std::setw(2) << N << " | 속도=" << std::fixed << std::setprecision(0) << bps
                << " bps | RLE전송시간=" << std::setprecision(2) << durationSec
                << "s | 채널BER=" << std::scientific << rawBer << " | 복원PSNR=" << std::fixed << psnr << " dB\n";
        }

        // 실패 사례 1: RLE 압축 비트열의 runLength 비트 1개가 깨졌을 때 에러 전파(Error Propagation)
        auto brokenRleBits = rleBits;
        if (brokenRleBits.size() > 80) brokenRleBits[76] ^= 1; // 앞쪽 패킷의 run 길이 비트 반전
        RgbImage errPropImg = ImageCodec::decodeQuantizedRle(brokenRleBits);
        BmpHandler::writeBmp(resultDir + "/failure_rle_error_propagation.bmp", errPropImg);

        // 실패 사례 2: 프리앰블 동기 오차(+3 샘플 밀림) 발생 시 위상 회전 붕괴
        QpskModem modem(44100, 2000.0, 22, 0.5);
        auto tx = modem.modulate(rleBits);
        size_t trueStart = modem.detectSyncStart(tx);
        auto syncErrBits = modem.demodulate(tx, trueStart + 3, rleBits.size());
        RgbImage syncErrImg = ImageCodec::decodeQuantizedRle(syncErrBits);
        BmpHandler::writeBmp(resultDir + "/failure_sync_offset_3samples.bmp", syncErrImg);

        std::cout << "\n[실패 사례 1] RLE 압축 패킷 1비트 오류(에러 전파) 시 PSNR: "
            << BmpHandler::calculatePsnr(origImg, errPropImg) << " dB\n";
        std::cout << "[실패 사례 2] 프리앰블 동기 +3샘플 오차(위상 회전) 시 PSNR: "
            << BmpHandler::calculatePsnr(origImg, syncErrImg) << " dB\n";
    }
};
