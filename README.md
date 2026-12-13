# 색상 단순화와 RLE 압축을 적용한 C++ 이미지 소리 전송 프로그램 (SSTV 모뎀)

> **경희대학교 소프트웨어랩 기말 Term Project**  
> **작성자:** 응용수학과 2024104927 남희우  
> **GitHub 저장소:** https://github.com/namheewoo/cpp-sstv-rle-modem

---

## 1. 프로젝트 개요 및 연계 강의

외부 멀티미디어 라이브러리 없이 **C++17 표준 라이브러리만** 사용하여, 24비트 컬러 BMP 이미지를 2kHz 반송파 기반 QPSK 음향 파형(WAV)으로 변조해 전송하고 다시 원본 이미지로 복원하는 간이 SSTV(Slow-Scan Television) 모뎀입니다.

### 연계 강의 및 확장 내용
| 연계 강의 | 수업 실습 범위 | 프로젝트 확장 및 추가 구현 |
| :--- | :--- | :--- |
| **6강 QPSK (핵심)** | 비트를 심볼 좌표로 변환 후 잡음을 더해 BER 계산 | 2kHz 반송파 기반 연속 오디오 파형(44.1kHz, 16-bit PCM WAV) 변·복조기로 확장 |
| **1~2강 WAV · BMP** | 기본 오디오·이미지 바이너리 파일 입출력 | 외부 라이브러리 없이 44B WAV 헤더 및 54B BMP 헤더(4B 행 패딩 포함) 직접 파싱 |
| **3강 적분 · 5강 랜덤** | 구간 수치적분 및 가우시안 난수 생성 | 심볼 주기(N=22 샘플) 직교 내적 적분 복조 및 Eb/N0(0~12dB) AWGN 채널 시뮬레이션 |
| **신규 설계 기능** | - | 6비트 색상 양자화(64색), 행(Row) 단위 12비트 RLE 압축, 16심볼 프리앰블 상관 동기화, 3중 반복 부호(다수결 복호) |

---

## 2. 개발 환경

* **OS:** Windows 10 / 11 (64-bit)
* **언어 및 컴파일러:** C++17 (Visual Studio 2022 MSVC / g++ 9 이상)
* **외부 C++ 라이브러리:** 없음 (C++17 표준 라이브러리 `<cmath>`, `<fstream>`, `<random>`, `<vector>`, `<filesystem>`만 사용)
* **결과 시각화 (선택):** Python 3.13 (`pandas 3.0.3`, `matplotlib 3.10.5`)

---

## 3. 폴더 구조

```text
TP_2024104927_남희우/
├── TP 계획서_2024104927_남희우.pdf   # 프로젝트 계획서
├── README.md                         # 프로젝트 설명 및 실행 안내
├── src/                              # C++17 소스 코드
│   ├── BmpHandler.h                  # 24-bit BMP 헤더·패딩 입출력 및 PSNR 계산
│   ├── WavHandler.h                  # 44-byte PCM WAV 입출력 및 파형 정규화
│   ├── ImageCodec.h                  # 6-bit 양자화, 행 단위 RLE 코덱, 3중 반복 부호
│   ├── QpskModem.h                   # 2kHz QPSK 변·복조 및 프리앰블 상관 동기 검출
│   ├── Experiment.h                  # 기본 검증, 정량 실험 3종 및 실패 사례 자동 실행
│   └── main.cpp                      # 프로그램 진입점
├── data/                             # 32×32 테스트 BMP 5종 (실행 시 자동 생성)
├── results/                          # 실험 CSV 3종, 그래프 PNG 3종, WAV 및 복원 BMP
├── slides/
│   └── 발표자료.pdf                  # 발표 슬라이드
└── video/
    ├── 발표영상.mp4                  # 5분 발표 및 실제 실행 데모 영상 (720p)
    └── script.txt                    # 발표 대본
```

---

## 4. 빌드 및 실행 방법

프로젝트 최상위 폴더(`TP_2024104927_남희우/`)를 작업 디렉터리로 두고 실행하면 `data/`에 32×32 테스트 BMP 5종이 자동 생성되고, 모든 실험 결과(WAV, CSV, 복원 BMP)가 `results/` 폴더에 저장됩니다.

### 방법 1: 명령줄 빌드 및 실행 (MSVC / g++)

**Windows (Visual Studio 2022 Developer Command Prompt / x64 Native Tools Command Prompt):**
```cmd
cl /std:c++17 /EHsc /O2 src\main.cpp /Fe:sstv_modem.exe
sstv_modem.exe
```

**g++ (MinGW / Linux / macOS):**
```bash
g++ -std=c++17 -O2 src/main.cpp -o sstv_modem
./sstv_modem
```

### 방법 2: Visual Studio 2022 IDE
1. Visual Studio 2022에서 빈 C++ 콘솔 프로젝트를 생성하고 `src/` 폴더의 모든 `.h`, `.cpp` 파일을 추가합니다.
2. 프로젝트 속성 → **C/C++ → 언어 → C++ 언어 표준**을 `ISO C++17 표준 (/std:c++17)`으로 설정합니다.
3. 작업 디렉터리를 프로젝트 최상위 폴더(`data/`, `results/`가 위치한 경로)로 맞춘 뒤 **`Ctrl + F5`**(디버그하지 않고 시작)로 빌드 및 실행합니다.

---

## 5. 결과 요약

### 1) 기본 검증 (0.5초 무음 지연 동기화)
* 테스트 이미지 5종 모두 앞단 0.5초(22,050 samples) 무음 지연이 삽입된 WAV에서 **동기 오차 `0 samples`**, **`BER = 0`** 달성
* 무잡음 복원 화질: 패턴 이미지 4종 **`99.99 dB`** (완전 복원), 연속 그라데이션(`sample2_gradient.bmp`) **`19.01 dB`** (6비트 양자화 색 계단 현상)

### 2) 실험 1 — 이미지 패턴별 전송 시간 단축 (`results/exp1_compression_efficiency.csv`)
| 테스트 이미지 (32×32) | 비압축 시간 (24-bit Raw) | 압축 후 시간 (6-bit + RLE) | 전송 시간 단축률 | 무잡음 PSNR |
| :--- | :---: | :---: | :---: | :---: |
| `sample1_checker.bmp` | 6.15 s | 0.79 s | **87.14%** | 99.99 dB |
| `sample2_gradient.bmp` | 6.15 s | 0.41 s | **93.38%** | 19.01 dB |
| `sample3_crosshair.bmp` | 6.15 s | 0.46 s | **92.50%** | 99.99 dB |
| `sample4_colorbars.bmp` | 6.15 s | 0.12 s | **98.05%** | 99.99 dB |
| `sample5_quadrants.bmp` | 6.15 s | 0.22 s | **96.49%** | 99.99 dB |

### 3) 실험 2 — 잡음 환경(Eb/N0 = 0~12dB) 검증 및 3중 반복 부호 성능 (`results/exp2_snr_ber_psnr.csv`)
* 측정된 QPSK BER 곡선이 이론 곡선 $P_b = Q(\sqrt{2 E_b / N_0})$ 와 일치함을 확인
* **Eb/N0 = 6~8 dB 구간:** 단순 RLE는 비트 오류 전파(줄 밀림)로 **`11.06 ~ 16.84 dB`**까지 화질이 급락했으나, **3중 반복 부호 결합 시 `99.99 dB` 무오류 복원** 달성 (`8 dB` 비압축 Raw: `37.81 dB`)

### 4) 실험 3 — 심볼당 샘플 수(N) 트레이드오프 및 실패 사례 분석 (`results/exp3_symbol_tradeoff.csv`)
* **심볼 길이(N) 비교 (6 dB 고정):** AWGN 환경에서 3중 반복 부호 적용 시 전 구간(`N=11~88`)이 `99.99 dB`로 복원되지만, `N=11`(1.18s, 8018 bps)은 2kHz 반송파 1주기(22.05샘플) 미만이라 직교성 확보 및 실제 채널의 타이밍 지터에 불리하고, `N=44·88`(4.71~9.42s)은 전송 지연이 과도하여 **`N=22`(2.35s, 4009 bps)**가 속도–안정성 최적 균형점임을 확인
* **실패 사례 1 (RLE 1비트 오류):** 압축 패킷 1비트 반전 시 뒤쪽 픽셀 길이가 어긋나 행 전체가 밀리며 **PSNR `9.48 dB`**로 붕괴 (`results/failure_rle_error_propagation.bmp`)
* **실패 사례 2 (동기 오차 +3 samples):** 프리앰블 시작 위치가 3샘플 어긋나면 반송파 위상 회전으로 **PSNR `7.12 dB`**로 복원 불가 (`results/failure_sync_offset_3samples.bmp`)

---

## 6. AI 도구 활용 내역
* **사용 도구:** Google Gemini

| 활용 영역 | 주요 프롬프트 요약 | 직접 수정 및 검증 방법 |
| :--- | :--- | :--- |
| **C++ 모듈 구조 및 헤더 파싱 초안** | 외부 라이브러리 없이 C++17로 54B BMP·44B WAV 헤더 파싱, 6비트 양자화·RLE·2kHz QPSK 변복조 및 16심볼 프리앰블 동기화를 구현하는 모듈 구조 초안 요청 | 1~2강 강의자료의 44B WAV·54B BMP 바이너리 구조 및 3·6강 적분 복조식과 코드를 직접 대조 검증함 |
| **실험 자동화 및 그래프 시각화** | 전송 시간(exp1), 0~12dB BER·PSNR(exp2), 심볼 길이 트레이드오프(exp3) CSV 출력 및 Python `matplotlib` 그래프 코드 초안 요청 | Visual Studio 2022에서 직접 빌드·실행해 생성된 CSV 수치, WAV 파형, 복원 BMP를 교차 확인하고 이론 BER 곡선($Q(\sqrt{2E_b/N_0})$)과 일치함을 검증함 |
| **실패 사례 테스트 및 문서 서식 정리** | RLE 비트 오류·동기 오차 실패 사례 테스트 구조 제안, 5분 기준 발표 대본 시간 조절 및 README 마크다운 서식 정리 요청 | 실패 사례 2종(PSNR 9.48dB, 7.12dB)을 직접 재현해 원인을 확인하고, 실제 측정 수치(전송 시간 단축률 87~98%, 그라데이션 19.01dB 등)에 맞춰 대본과 문서를 직접 수정함 |

---

## 7. 참고 출처

* 경희대학교 소프트웨어랩 강의자료 1~2강(WAV, BMP), 3강(적분), 5강(랜덤), 6강(QPSK)
* J. G. Proakis, *Digital Communications* — QPSK 오류 확률 이론
* Microsoft Learn, *Bitmap Storage (BMP File Format Specification)*
* Standard PCM WAVE Audio File Format Specification (44-byte RIFF/WAVE Header)
