cmake_minimum_required(VERSION 3.16)

project(test_radar_dsp C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

set(PROJECT_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)

set(ARMPL_DIR "/opt/arm/arm-performance-libraries" CACHE PATH "ARM Performance Libraries root")
if(NOT EXISTS ${ARMPL_DIR})
    message(FATAL_ERROR "ARMPL_DIR does not exist: ${ARMPL_DIR}")
endif()

set(ARMPL_INCLUDE_DIR ${ARMPL_DIR}/include)
set(ARMPL_LIBRARY_DIR ${ARMPL_DIR}/lib)

option(ARMPL_MULTITHREADED "Use multithreaded ARMPL library" OFF)
option(USE_OPENMP "Enable OpenMP" ON)

add_executable(test_radar_dsp
    ${CMAKE_CURRENT_SOURCE_DIR}/test.c
    ${PROJECT_ROOT}/source/armpl/armpl_pc.c
    ${PROJECT_ROOT}/source/armpl/armpl_mtd.c
)

target_include_directories(test_radar_dsp PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/include/armpl
    ${PROJECT_ROOT}/include
    ${PROJECT_ROOT}/include/core
    ${PROJECT_ROOT}/include/armpl
    ${PROJECT_ROOT}/interface
    ${ARMPL_INCLUDE_DIR}
)

target_compile_definitions(test_radar_dsp PRIVATE
    _GNU_SOURCE
    _DEFAULT_SOURCE
    UNIT_TEST
)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_radar_dsp PRIVATE -Wall -Wextra -O2)
endif()

target_link_directories(test_radar_dsp PRIVATE ${ARMPL_LIBRARY_DIR})

if(ARMPL_MULTITHREADED)
    target_link_libraries(test_radar_dsp PRIVATE armpl_lp64_mp)
else()
    target_link_libraries(test_radar_dsp PRIVATE armpl_lp64)
endif()

set_property(TARGET test_radar_dsp APPEND PROPERTY BUILD_RPATH "${ARMPL_LIBRARY_DIR}")

if(USE_OPENMP)
    find_package(OpenMP REQUIRED)
    target_link_libraries(test_radar_dsp PRIVATE OpenMP::OpenMP_C)
endif()

target_link_libraries(test_radar_dsp PRIVATE m)

