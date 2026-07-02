cmake_minimum_required(VERSION 3.16)

project(radar_dsp C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE release CACHE STRING "Build type" FORCE)
endif()

set(PROJECT_ROOT ${CMAKE_CURRENT_SOURCE_DIR})

set(INCLUDE_DIR       ${PROJECT_ROOT}/include)
set(INCLUDE_CORE_DIR  ${PROJECT_ROOT}/include/core)
set(INCLUDE_ARMPL_DIR ${PROJECT_ROOT}/include/armpl)
set(INCLUDE_FFTW_DIR  ${PROJECT_ROOT}/include/fftw)
set(INCLUDE_NE10_DIR  ${PROJECT_ROOT}/include/ne10)
set(INTERFACE_DIR     ${PROJECT_ROOT}/interface)

set(SOURCE_DIR        ${PROJECT_ROOT}/source)
set(SOURCE_CORE_DIR   ${SOURCE_DIR}/core)
set(SOURCE_ARMPL_DIR  ${SOURCE_DIR}/armpl)
set(SOURCE_FFTW_DIR   ${SOURCE_DIR}/fftw)
set(SOURCE_NE10_DIR   ${SOURCE_DIR}/ne10)

set(MAIN_SRC ${PROJECT_ROOT}/main.c)

option(BUILD_ARMPL "Include ARMPL backend" ON)
option(BUILD_FFTW "Include FFTW backend" OFF)
option(BUILD_NE10 "Include NE10 backend" ON)
option(USE_OPENMP "Enable OpenMP" ON)
option(ARMPL_MULTITHREADED "Use multithreaded ARMPL library" OFF)

if(NOT BUILD_ARMPL AND NOT BUILD_FFTW AND NOT BUILD_NE10)
    message(FATAL_ERROR "At least one backend must be enabled.")
endif()

set(SOURCES
    ${SOURCE_CORE_DIR}/radar.c
    ${SOURCE_CORE_DIR}/signal_io_factory.c
    ${SOURCE_CORE_DIR}/pc_factory.c
    ${SOURCE_CORE_DIR}/mti_factory.c
    ${SOURCE_CORE_DIR}/mtd_factory.c
    ${SOURCE_CORE_DIR}/cfar_factory.c
    ${SOURCE_CORE_DIR}/cluster_factory.c
    ${SOURCE_CORE_DIR}/udp_factory.c
    ${SOURCE_CORE_DIR}/send_graph_data_factory.c
    ${SOURCE_CORE_DIR}/report_factory.c
    ${SOURCE_CORE_DIR}/udp_client.c
    ${SOURCE_CORE_DIR}/tcp_client.c
    ${SOURCE_CORE_DIR}/udp_server.c
)

set(BACKEND_INCLUDE_DIRS)
set(BACKEND_DEFINES)

if(BUILD_ARMPL)
    list(APPEND SOURCES
        ${SOURCE_ARMPL_DIR}/armpl_cfar.c
        ${SOURCE_ARMPL_DIR}/armpl_1d_cfar.c
        ${SOURCE_ARMPL_DIR}/armpl_naive_cfar.c
        ${SOURCE_ARMPL_DIR}/armpl_sat_cfar.c
        ${SOURCE_ARMPL_DIR}/armpl_cluster.c
        ${SOURCE_ARMPL_DIR}/armpl_clear_cluster.c
        ${SOURCE_ARMPL_DIR}/armpl_mtd.c
        ${SOURCE_ARMPL_DIR}/armpl_serial_mtd.c
        ${SOURCE_ARMPL_DIR}/armpl_loop_mtd.c
        ${SOURCE_ARMPL_DIR}/armpl_mti.c
        ${SOURCE_ARMPL_DIR}/armpl_clear_mti.c
        ${SOURCE_ARMPL_DIR}/armpl_pc.c
        ${SOURCE_ARMPL_DIR}/armpl_serial_pc.c
        ${SOURCE_ARMPL_DIR}/armpl_loop_pc.c
        ${SOURCE_ARMPL_DIR}/armpl_omp_loop_pc.c
        ${SOURCE_ARMPL_DIR}/armpl_report.c
        ${SOURCE_ARMPL_DIR}/armpl_tcp_send_graph_data.c
        ${SOURCE_ARMPL_DIR}/armpl_udp_send_graph_data.c
        ${SOURCE_ARMPL_DIR}/armpl_signal_io.c
        ${SOURCE_ARMPL_DIR}/armpl_udp.c
    )
    list(APPEND BACKEND_INCLUDE_DIRS ${INCLUDE_ARMPL_DIR})
    list(APPEND BACKEND_DEFINES USE_ARMPL)
endif()

if(BUILD_FFTW)
    list(APPEND SOURCES
        ${SOURCE_FFTW_DIR}/fftw_cfar.c
        ${SOURCE_FFTW_DIR}/fftw_1d_cfar.c
        ${SOURCE_FFTW_DIR}/fftw_cluster.c
        ${SOURCE_FFTW_DIR}/fftw_mtd.c
        ${SOURCE_FFTW_DIR}/fftw_mti.c
        ${SOURCE_FFTW_DIR}/fftw_pc.c
        ${SOURCE_FFTW_DIR}/fftw_report.c
        ${SOURCE_FFTW_DIR}/fftw_tcp_send_graph_data.c
        ${SOURCE_FFTW_DIR}/fftw_udp_send_graph_data.c
        ${SOURCE_FFTW_DIR}/fftw_signal_io.c
        ${SOURCE_FFTW_DIR}/fftw_udp.c
        ${SOURCE_FFTW_DIR}/fftw_serial_pc.c
        ${SOURCE_FFTW_DIR}/fftw_serial_mtd.c
    )
    list(APPEND BACKEND_INCLUDE_DIRS ${INCLUDE_FFTW_DIR})
    list(APPEND BACKEND_DEFINES USE_FFTW)
endif()

if(BUILD_NE10)
    list(APPEND SOURCES
        ${SOURCE_NE10_DIR}/ne10_cfar.c
        ${SOURCE_NE10_DIR}/ne10_1d_cfar.c
        ${SOURCE_NE10_DIR}/ne10_cluster.c
        ${SOURCE_NE10_DIR}/ne10_mtd.c
        ${SOURCE_NE10_DIR}/ne10_mti.c
        ${SOURCE_NE10_DIR}/ne10_pc.c
        ${SOURCE_NE10_DIR}/ne10_report.c
        ${SOURCE_NE10_DIR}/ne10_tcp_send_graph_data.c
        ${SOURCE_NE10_DIR}/ne10_udp_send_graph_data.c
        ${SOURCE_NE10_DIR}/ne10_signal_io.c
        ${SOURCE_NE10_DIR}/ne10_udp.c
        ${SOURCE_NE10_DIR}/ne10_serial_pc.c
        ${SOURCE_NE10_DIR}/ne10_serial_mtd.c
    )
    list(APPEND BACKEND_INCLUDE_DIRS ${INCLUDE_NE10_DIR})
    list(APPEND BACKEND_DEFINES USE_NE10)
endif()

if(BUILD_ARMPL AND BUILD_FFTW)
    message(FATAL_ERROR
        "BUILD_ARMPL and BUILD_FFTW cannot be enabled together because both can provide fftwf_* symbols. "
        "Build armpl+ne10 or fftw+ne10 instead."
    )
endif()

add_executable(radar_dsp
    ${MAIN_SRC}
    ${SOURCES}
)

target_include_directories(radar_dsp PRIVATE
    ${INCLUDE_DIR}
    ${INCLUDE_CORE_DIR}
    ${BACKEND_INCLUDE_DIRS}
    ${INTERFACE_DIR}
)

target_compile_definitions(radar_dsp PRIVATE
    _GNU_SOURCE
    _DEFAULT_SOURCE
    ${BACKEND_DEFINES}
)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(radar_dsp PRIVATE
        -Wall
        -Wextra
        -O3
        -ffast-math
        -mcpu=native
    )
endif()

if(CMAKE_BUILD_TYPE MATCHES "debug")
    target_compile_definitions(radar_dsp PRIVATE DEBUG)
endif()

if(CMAKE_BUILD_TYPE MATCHES "looptime")
    target_compile_definitions(radar_dsp PRIVATE LOOPTIME)
endif()

if(USE_OPENMP)
    find_package(OpenMP REQUIRED)
    target_link_libraries(radar_dsp PRIVATE OpenMP::OpenMP_C)
endif()

if(BUILD_ARMPL)
    set(ARMPL_DIR "/opt/arm/arm-performance-libraries" CACHE PATH "ARM Performance Libraries root")
    if(NOT EXISTS ${ARMPL_DIR})
        message(FATAL_ERROR "ARMPL_DIR does not exist: ${ARMPL_DIR}")
    endif()

    set(ARMPL_INCLUDE_DIR ${ARMPL_DIR}/include)
    set(ARMPL_LIBRARY_DIR ${ARMPL_DIR}/lib)

    target_include_directories(radar_dsp PRIVATE ${ARMPL_INCLUDE_DIR})
    target_link_directories(radar_dsp PRIVATE ${ARMPL_LIBRARY_DIR})

    if(ARMPL_MULTITHREADED)
        target_link_libraries(radar_dsp PRIVATE armpl_lp64_mp)
    else()
        target_link_libraries(radar_dsp PRIVATE armpl_lp64)
    endif()

    set_property(TARGET radar_dsp APPEND PROPERTY BUILD_RPATH "${ARMPL_LIBRARY_DIR}")
endif()

if(BUILD_FFTW)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(FFTW3F REQUIRED fftw3f)

    target_include_directories(radar_dsp PRIVATE ${FFTW3F_INCLUDE_DIRS})
    target_link_directories(radar_dsp PRIVATE ${FFTW3F_LIBRARY_DIRS})
    target_link_libraries(radar_dsp PRIVATE ${FFTW3F_LIBRARIES})
endif()

if(BUILD_NE10)
    set(NE10_DIR "/usr" CACHE PATH "NE10 root")
    set(NE10_INCLUDE_DIR ${NE10_DIR}/inc)
    set(NE10_LIBRARY_DIR ${NE10_DIR}/build/modules)

    if(NOT EXISTS ${NE10_INCLUDE_DIR})
        message(FATAL_ERROR "NE10 include dir does not exist: ${NE10_INCLUDE_DIR}")
    endif()

    target_include_directories(radar_dsp PRIVATE ${NE10_INCLUDE_DIR})
    target_link_directories(radar_dsp PRIVATE ${NE10_LIBRARY_DIR})
    target_link_libraries(radar_dsp PRIVATE NE10)

    set_property(TARGET radar_dsp APPEND PROPERTY BUILD_RPATH "${NE10_LIBRARY_DIR}")
endif()

target_link_libraries(radar_dsp PRIVATE m)
