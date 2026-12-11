#pragma once
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>

class QpskModem {
public:
    static constexpr double PI = 3.14159265358979323846;

    QpskModem(int sampleRate = 44100, double carrierFreq = 2000.0, int samplesPerSymbol = 22, double amplitude = 0.5)
        : sampleRate_(sampleRate), carrierFreq_(carrierFreq), N_(samplesPerSymbol), A_(amplitude) {
        buildBasisVectors();
        buildPreamble();
    }

    int getSamplesPerSymbol() const { return N_; }
    double getBitEnergy() const { return A_ * A_; } // Es = 2*A^2, Eb = A^2

    // 프리앰블 + QPSK 변조 파형 생성 (s[k] = a0*c0[k] + a1*c1[k])
    std::vector<double> modulate(const std::vector<uint8_t>& inputBits) const {
        std::vector<uint8_t> bits = inputBits;
        if (bits.size() % 2 != 0) bits.push_back(0); // 홀수 비트 패딩

        std::vector<double> txSignal = preambleWave_;
        txSignal.reserve(preambleWave_.size() + (bits.size() / 2) * N_);

        for (size_t i = 0; i < bits.size(); i += 2) {
            double a0 = (bits[i] == 0) ? A_ : -A_;
            double a1 = (bits[i + 1] == 0) ? A_ : -A_;
            for (int k = 0; k < N_; ++k) {
                txSignal.push_back(a0 * c0_[k] + a1 * c1_[k]);
            }
        }
        return txSignal;
    }

    // 슬라이딩 내적(상관값)으로 프리앰블 끝 위치(데이터 시작 인덱스) 검출
    size_t detectSyncStart(const std::vector<double>& rxSignal) const {
        size_t pLen = preambleWave_.size();
        if (rxSignal.size() <= pLen) return 0;

        double maxCorr = -1e18;
        size_t bestOffset = 0;
        size_t searchLimit = std::min(rxSignal.size() - pLen, static_cast<size_t>(sampleRate_ * 2));

        for (size_t offset = 0; offset <= searchLimit; ++offset) {
            double corr = 0.0;
            for (size_t k = 0; k < pLen; ++k) {
                corr += rxSignal[offset + k] * preambleWave_[k];
            }
            if (corr > maxCorr) {
                maxCorr = corr;
                bestOffset = offset;
            }
        }
        return bestOffset + pLen;
    }

    // 직교 기저 내적(수치적분) 복조: ad_i = sum(r[k] * c_i[k])
    std::vector<uint8_t> demodulate(const std::vector<double>& rxSignal, size_t dataStartIdx, size_t expectedBits) const {
        size_t paddedBits = (expectedBits % 2 == 0) ? expectedBits : expectedBits + 1;
        size_t numSymbols = paddedBits / 2;

        std::vector<uint8_t> rxBits;
        rxBits.reserve(paddedBits);

        for (size_t s = 0; s < numSymbols; ++s) {
            size_t base = dataStartIdx + s * N_;
            if (base + N_ > rxSignal.size()) break;

            double ad0 = 0.0, ad1 = 0.0;
            for (int k = 0; k < N_; ++k) {
                ad0 += rxSignal[base + k] * c0_[k];
                ad1 += rxSignal[base + k] * c1_[k];
            }
            rxBits.push_back(ad0 >= 0.0 ? 0 : 1);
            rxBits.push_back(ad1 >= 0.0 ? 0 : 1);
        }
        if (rxBits.size() > expectedBits) rxBits.resize(expectedBits);
        return rxBits;
    }

private:
    int sampleRate_;
    double carrierFreq_;
    int N_;
    double A_;
    std::vector<double> c0_;
    std::vector<double> c1_;
    std::vector<double> preambleWave_;

    void buildBasisVectors() {
        c0_.resize(N_);
        c1_.resize(N_);
        double normFactor = std::sqrt(2.0 / static_cast<double>(N_));
        for (int k = 0; k < N_; ++k) {
            double phase = 2.0 * PI * carrierFreq_ * (static_cast<double>(k) / sampleRate_);
            c0_[k] = normFactor * std::cos(phase);
            c1_[k] = normFactor * std::sin(phase);
        }
    }

    void buildPreamble() {
        const std::vector<uint8_t> pattern = {
            0,0, 1,1, 0,1, 1,0, 0,0, 1,0, 1,1, 0,1,
            1,0, 0,1, 1,1, 0,0, 1,0, 0,1, 0,0, 1,1
        };
        preambleWave_.clear();
        for (size_t i = 0; i < pattern.size(); i += 2) {
            double a0 = (pattern[i] == 0) ? A_ : -A_;
            double a1 = (pattern[i + 1] == 0) ? A_ : -A_;
            for (int k = 0; k < N_; ++k) {
                preambleWave_.push_back(a0 * c0_[k] + a1 * c1_[k]);
            }
        }
    }
};
