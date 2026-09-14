cmake_minimum_required(VERSION 3.16)

project(radar_dsp_mkl CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(PROJECT_ROOT ${CMAKE_CURRENT_SOURCE_DIR})

# installed MKL via pip into .venv instead of messing with system apt/repos.
# point CMake at it unless MKL_DIR/CMAKE_PREFIX_PATH is already set.
if(NOT MKL_DIR AND NOT CMAKE_PREFIX_PATH)
    set(CMAKE_PREFIX_PATH "${PROJECT_ROOT}/.venv")
endif()

# lp64 so MKL_INT stays a plain 32-bit int (matches how the old code used
# int everywhere). threading=sequential because our own omp parallel for
# loops already call MKL once per thread -- if MKL also spun up its own
# thread pool on top of that we'd be oversubscribing cores for no reason.
set(MKL_INTERFACE "lp64")
set(MKL_THREADING "sequential")

find_package(MKL CONFIG REQUIRED)
find_package(OpenMP REQUIRED)

add_executable(radar_dsp_mkl
    src/main.cpp
    src/pipeline.cpp
    src/udp_socket.cpp
    src/mkl/fft_plan.cpp
    src/io/udp_signal_source.cpp
    src/io/detection_map_writer.cpp
    src/dsp/pc_math.cpp
    src/dsp/mkl_pulse_compressor.cpp
    src/dsp/mkl_mti_filter.cpp
    src/dsp/mtd_math.cpp
    src/dsp/mkl_doppler_processor.cpp
    src/dsp/naive_cfar_detector.cpp
    src/dsp/naive_clusterer.cpp
)

target_include_directories(radar_dsp_mkl PRIVATE
    ${PROJECT_ROOT}/include
)

target_link_libraries(radar_dsp_mkl PRIVATE
    MKL::MKL
    OpenMP::OpenMP_CXX
)

# the old ARM build used -O3 -ffast-math -mcpu=native. -march=native is the
# x86 equivalent -- forgot this at first and the non-MKL code (CFAR/Cluster)
# was noticeably slower without it since GCC defaults to a generic x86-64
# baseline otherwise. -ffast-math is what lets it auto-vectorize things like
# CFAR's running sums, which strict IEEE-754 ordering normally blocks.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(radar_dsp_mkl PRIVATE
        -Wall
        -Wextra
        -O3
        -march=native
        -ffast-math
    )
endif()

# bake the .venv lib path into the binary so it finds MKL's .so files
# without having to export LD_LIBRARY_PATH every time
set_property(TARGET radar_dsp_mkl APPEND PROPERTY BUILD_RPATH "${PROJECT_ROOT}/.venv/lib")
set_property(TARGET radar_dsp_mkl APPEND PROPERTY INSTALL_RPATH "${PROJECT_ROOT}/.venv/lib")

enable_testing()

add_executable(test_fft_roundtrip test/test_fft_roundtrip.cpp src/mkl/fft_plan.cpp)
target_include_directories(test_fft_roundtrip PRIVATE ${PROJECT_ROOT}/include)
target_link_libraries(test_fft_roundtrip PRIVATE MKL::MKL)
set_property(TARGET test_fft_roundtrip APPEND PROPERTY BUILD_RPATH "${PROJECT_ROOT}/.venv/lib")
add_test(NAME fft_roundtrip COMMAND test_fft_roundtrip)

add_executable(test_pc_math test/test_pc_math.cpp src/dsp/pc_math.cpp)
target_include_directories(test_pc_math PRIVATE ${PROJECT_ROOT}/include)
add_test(NAME pc_math COMMAND test_pc_math)

add_executable(test_mtd_math test/test_mtd_math.cpp src/dsp/mtd_math.cpp)
target_include_directories(test_mtd_math PRIVATE ${PROJECT_ROOT}/include)
add_test(NAME mtd_math COMMAND test_mtd_math)
