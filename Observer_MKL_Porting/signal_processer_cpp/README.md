# signal_processer_cpp

[`../../signal_processer`](../../signal_processer)(ARM 타겟, C, ArmPL/FFTW/NE10)를 ARM 보드 없이 x86 PC에서 개발/검증할 수 있도록 C++로 새로 짠 버전입니다. 신호처리 알고리즘(Pulse Compression → MTI → MTD → CFAR → Clustering) 자체는 원본과 동일하고, 라이브러리/설계/출력 방식만 바꿨습니다.

## 원본과 다른 점

- **연산 라이브러리**: FFT(DFTI), BLAS(CBLAS), 행렬 전치(`mkl_comatcopy`)를 전부 Intel MKL로 교체
- **구조**: C의 함수포인터 vtable을 C++ 추상 클래스 + RAII로 재설계. 각 처리 단계(`IPulseCompressor`, `IMtiFilter`, `IDopplerProcessor`, `ICfarDetector`, `IClusterer`)를 인터페이스로 분리하고 MKL 구현체(`radar::mkl::*`, `src/dsp/*`)는 그중 하나를 끼워넣은 것뿐이라, 다른 백엔드가 추가돼도 `RadarPipeline`은 건드릴 필요가 없습니다.
- **출력**: GUI로 결과를 쏘던 UDP(표적)/TCP(그래프) 송신을 제거하고, `DetectionMapWriter`가 `<output_dir>/dwell_<id>/` 밑에 로컬 파일(`meta.txt`, `range_doppler_map.bin`, `detections.csv`)로 저장하도록 변경. 입력(UDP IQ 수신)은 [`../../signal_simulator`](../../signal_simulator)와 프로토콜을 그대로 맞췄습니다.
- **버그 수정 (range 차원)**: 원본 ArmPL 백엔드는 MTI/MTD/CFAR/Cluster가 `cfg.num_fasttime_samples`(fast-time 샘플 수 그대로)를 range bin 개수로 사용했지만, 실제 PC가 채우는 유효 range는 `out_fast_time = fast_time - (num_pulse_samples - 1)`뿐입니다. 즉 원본은 초기화되지 않은 꼬리 부분이 그대로 하류로 흘러가는 버그가 있었고, 여기서는 `out_fast_time`으로 통일해 수정했습니다.

## 빌드

Intel MKL은 이 저장소에 포함되어 있지 않으므로 처음 한 번은 venv에 설치해야 합니다.

```bash
python3 -m venv .venv
.venv/bin/pip install mkl mkl-include mkl-devel
```

그다음 일반적인 CMake 빌드:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
```

`CMakeLists.txt`가 `.venv/lib/cmake/mkl`을 자동으로 찾으므로 별도 환경변수 설정은 필요 없습니다. 다른 위치에 MKL이 있다면 `-DCMAKE_PREFIX_PATH=<mkl_root>`로 덮어쓸 수 있습니다.

## 실행

```bash
./build/radar_dsp_mkl <metadata.csv> <iq_listen_ip> <iq_listen_port> <output_dir>
```

- `metadata.csv`: `../../signal_processer`와 같은 포맷 (`fc_Hz,fs_Hz,PRF_Hz,PulseWidth_s,SweepBandwidth_Hz,NumPulses,NumFastTimeSamples`, 여러 config는 `---` 줄로 구분)
- `iq_listen_ip`: 표시용일 뿐이며 실제 바인드는 `INADDR_ANY`
- `iq_listen_port`: `signal_simulator`가 IQ 데이터를 보낼 UDP 포트
- `output_dir`: dwell별 결과가 쌓일 디렉터리

예시(`run.sh`):

```bash
./build/radar_dsp_mkl metadata.csv 127.0.0.1 9999 output
```

[`../signal_simulator_autostart`](../signal_simulator_autostart)로 실행하면 (`dest_port`를 `iq_listen_port`와 맞춰서) 바로 IQ 데이터를 흘려보낼 수 있습니다.

## 테스트

```bash
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
```

- `test/test_pc_math.cpp`, `test/test_mtd_math.cpp`: 원본 `signal_processer`의 `UNIT_TEST` 블록(Taylor/Hamming window, `next_pow2` 등)과 동일한 기대값으로 검증하는 회귀 테스트
- `test/test_fft_roundtrip.cpp`: MKL DFTI wrapper의 forward/backward 왕복 정확도 검증

## 3D 시각화

GUI 없이도 저장된 결과를 눈으로 확인할 수 있도록 `tools/`에 도구를 뒀습니다.

`tools/visualize_dwell.py`는 `range_doppler_map.bin`을 range/velocity 축을 실제 물리 단위(m, m/s)로 변환해 3D surface로 그리고, `detections.csv`의 탐지점을 빨간 삼각형으로 겹쳐 표시합니다.

```bash
.venv/bin/pip install numpy matplotlib   # 최초 1회
.venv/bin/python3 tools/visualize_dwell.py <output_dir>/dwell_000000
.venv/bin/python3 tools/visualize_dwell.py <output_dir>/dwell_000000 --save dwell0.png  # 창 없이 PNG로 저장
```

dwell이 많이 쌓였을 때 하나씩 PNG로 뽑아보는 대신 `tools/dwell_viewer.html`을 브라우저에서 열면 슬라이더로 dwell을 연속으로 스크럽하면서, 마우스 드래그로 3D 표면을 회전시켜 여러 각도에서 볼 수 있습니다. 로컬 파일이 `file://`로 직접 열리지 않는 브라우저(크롬 계열 보안 정책)라면 정적 서버로 띄우면 됩니다.

```bash
python3 -m http.server 8899 --directory tools
# 브라우저에서 http://localhost:8899/dwell_viewer.html 접속
```

페이지에서 "output 폴더 열기"를 눌러 `<output_dir>`(여러 `dwell_*` 하위 폴더가 있는 폴더)을 선택하면 됩니다. 전부 브라우저 안에서만 처리되고 어디에도 업로드되지 않습니다.

## 설계 문서

`docs/`에 아키텍처 다이어그램이 있습니다.

- [`docs/class_diagram.mmd`](docs/class_diagram.mmd) — `RadarPipeline`과 각 처리 단계 인터페이스/구현체 관계
- [`docs/sequence_diagram.mmd`](docs/sequence_diagram.mmd) — dwell 1회 처리(`run_one_dwell`) 호출 흐름
