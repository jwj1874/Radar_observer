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

The executable requires two arguments:

```bash
./build/<BuildType>/radar_dsp <metadata.csv> <library>
```

Examples:

```bash
./build/Release/radar_dsp ../../data/metadata.csv armpl
./build/Release/radar_dsp ../../data/metadata.csv ne10
./build/Release/radar_dsp ../../data/metadata.csv fftw
```

The runtime `<library>` must have been enabled when the executable was built.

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

Network and Linux environment setup:

```bash
scripts/set_network.sh
scripts/set_linux.sh
```

Benchmark script:

```bash
scripts/bench.sh
```

## CMake Options

- `BUILD_ARMPL`: include ARMPL backend, default `ON`
- `BUILD_FFTW`: include FFTW backend, default `OFF`
- `BUILD_NE10`: include NE10 backend, default `ON`
- `USE_OPENMP`: enable OpenMP, default `ON`
- `ARMPL_MULTITHREADED`: link multithreaded ArmPL, default `OFF`
- `ARMPL_DIR`: ArmPL install root
- `NE10_DIR`: NE10 install root
- `CMAKE_BUILD_TYPE`: `Release` or `Debug`
