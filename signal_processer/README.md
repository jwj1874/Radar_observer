# SkeletonRadarDSP

Radar DSP pipeline skeleton written in C. The project builds one executable, `radar_dsp`, and the enabled DSP backend is selected at build time. At runtime, the backend to run is passed as an argument.

Supported backends:

- `armpl`
- `fftw`
- `ne10`

## Requirements

- Linux
- CMake 3.16 or newer
- C11 compiler
- OpenMP-capable compiler/runtime
- One or more backend libraries:
  - Arm Performance Libraries
  - FFTW single-precision library (`fftw3f`)
  - NE10

References:

- ArmPL: https://learn.arm.com/install-guides/armpl/
- FFTW: https://www.fftw.org/
- NE10: https://github.com/projectNe10/Ne10

## Project Layout

```text
.
|-- build.sh
|-- CMakeLists.txt
|-- main.c
|-- include/
|   |-- core/
|   |-- armpl/
|   |-- fftw/
|   `-- ne10/
|-- interface/
`-- source/
    |-- core/
    |-- armpl/
    |-- fftw/
    `-- ne10/
```

## Build

`build.sh` creates a single executable at `build/<BuildType>/radar_dsp`.

```bash
./build.sh [build_type] [backend...]
```

Build type:

- `Release` default
- `Debug`

Backend:

- `armpl`
- `fftw`
- `ne10`

Examples:

```bash
./build.sh
./build.sh Debug
./build.sh Release fftw
./build.sh Debug armpl ne10
./build.sh Debug fftw ne10
```

If no backend is specified, the default is:

```bash
armpl ne10
```

`armpl` and `fftw` cannot be linked into the same executable because both can provide `fftwf_*` symbols. Use `armpl ne10` or `fftw ne10` instead.

## Run

The executable requires six arguments:

```bash
./build/<BuildType>/radar_dsp <metadata.csv> <library> <ip> <iq_port> <target_port> <graph_port>
```

- `metadata.csv`: radar configuration metadata
- `library`: DSP backend to run (`armpl`, `fftw`, or `ne10`); must have been enabled when the executable was built
- `ip`: destination IP for outgoing UDP target reports and the TCP graph-data stream
- `iq_port`: local UDP port the process listens on for incoming IQ data
- `target_port`: destination UDP port for detected-target reports
- `graph_port`: destination TCP port for per-dwell graph/visualization data

Example:

```bash
./build/Release/radar_dsp ../../data/metadata.csv armpl 192.168.10.3 9000 7777 9999
```

## Runtime Data Flow

Each call to `radar_loop()` processes one dwell through Pulse Compression -> MTI -> MTD -> CFAR -> Clustering, then sends results out over two sockets:

- **UDP target socket** (`target_port`): detected target list for the dwell.
- **TCP graph socket** (`graph_port`): per-dwell diagnostic maps (`rxsig` power, pulse-compressed power, CFAR power/threshold maps, detection mask), downsampled to a fixed 256x128 grid and sent as one blocking `send()` per dwell, right after the target UDP send. There is no batching or reconnect logic — a stalled receiver on `graph_port` will block the next dwell's processing.

IQ data itself is received over a third UDP socket bound to `iq_port`.

## Visualization Server

`scripts/server.py` is a reference TCP server that accepts the `graph_port` stream, decodes the per-dwell maps, prints summary stats, saves each map to `bin_output/`, and can plot them with matplotlib.

```bash
python3 scripts/server.py
```

It listens on `0.0.0.0:9999` by default; match `graph_port` in the `radar_dsp` invocation to this port.

## Direct CMake Build

Default CMake options build `armpl` and `ne10`:

```bash
cmake -S . -B build/Release \
  -DCMAKE_BUILD_TYPE=Release

cmake --build build/Release --target radar_dsp -j"$(nproc)" -v
```

Build FFTW and NE10:

```bash
cmake -S . -B build/Release \
  -DBUILD_ARMPL=OFF \
  -DBUILD_FFTW=ON \
  -DBUILD_NE10=ON \
  -DCMAKE_BUILD_TYPE=Release

cmake --build build/Release --target radar_dsp -j"$(nproc)" -v
```

Build ARMPL and NE10 with custom library roots:

```bash
cmake -S . -B build/Release \
  -DBUILD_ARMPL=ON \
  -DBUILD_FFTW=OFF \
  -DBUILD_NE10=ON \
  -DARMPL_DIR=/opt/arm/arm-performance-libraries \
  -DNE10_DIR=/usr \
  -DCMAKE_BUILD_TYPE=Release

cmake --build build/Release --target radar_dsp -j"$(nproc)" -v
```

## Backend Paths

### ArmPL

Default root:

```bash
/opt/arm/arm-performance-libraries
```

Override:

```bash
ARMPL_DIR=/your/path/to/arm-performance-libraries ./build.sh Release armpl
```

### FFTW

FFTW is resolved through `pkg-config` using the `fftw3f` package.

Ubuntu/Debian example:

```bash
sudo apt install libfftw3-dev pkg-config
```

### NE10

Default root:

```bash
/usr
```

The current CMake file expects:

```text
${NE10_DIR}/inc
${NE10_DIR}/build/modules
```

Override:

```bash
NE10_DIR=/your/path/to/Ne10 ./build.sh Release ne10
```

## Useful Scripts

Network and Linux environment setup (run as root, tune socket buffers, hugepages, CPU governor):

```bash
sudo scripts/set_network.sh
sudo scripts/set_linux.sh
```

Drop page cache before a benchmark run:

```bash
sudo scripts/bench.sh
```

Reference TCP visualization server for the graph-data stream:

```bash
python3 scripts/server.py
```

`radar_dsp.service` is a sample systemd unit for running `radar_dsp` as a service.

Real-time execution helpers at the repo root (edit `LIBRARY`/`IP`/ports at the top of each script to match your setup):

- `run.sh`: shields CPUs 1-3 (`cset shield`), pins OpenMP threads to those cores, and runs the release binary under `chrt -f 99` (requires `sudo`).
- `record.sh`: runs the debug binary under `perf record` and writes `test/record.out`.
- `stat.sh`: runs the debug binary under `perf stat -d` and writes `test/stat.out`.

## Testing

`test/` contains a lightweight C unit-test suite (`test_framework.h`, `test.c`) built independently of the main executable.

```bash
./test/build_test.sh
```

This configures and builds a `test_radar_dsp` binary in `test/build/` (Debug, ARMPL backend by default; override with the `ARMPL_DIR` env var) and runs it.

## Documentation

Design notes and diagrams live under `docs/`:

- `docs/radar-factory-pattern.md`
- `docs/radar-class-diagram.md`
- `docs/radar_sequence_diagram.md`
- `docs/radar-cfar-bridge-factory.md`

## CMake Options

- `BUILD_ARMPL`: include ARMPL backend, default `ON`
- `BUILD_FFTW`: include FFTW backend, default `OFF`
- `BUILD_NE10`: include NE10 backend, default `ON`
- `USE_OPENMP`: enable OpenMP, default `ON`
- `ARMPL_MULTITHREADED`: link multithreaded ArmPL, default `OFF`
- `ARMPL_DIR`: ArmPL install root
- `NE10_DIR`: NE10 install root
- `CMAKE_BUILD_TYPE`: `Release` or `Debug`
