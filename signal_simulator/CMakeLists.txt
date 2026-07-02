cmake_minimum_required(VERSION 3.16)

project(udp_sender_app LANGUAGES CXX)

add_executable(udp_sender_app
    Src/main.cpp
    Src/FileReader.cpp
    Src/PacketHandler.cpp
    Src/PacketStreamer.cpp
    Src/StartSignalReceiver.cpp
    Src/UdpSender.cpp
)

target_include_directories(udp_sender_app
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Inc
)

target_compile_features(udp_sender_app PRIVATE cxx_std_17)

target_compile_options(udp_sender_app
    PRIVATE
        -O2
        -Wall
        -Wextra
)

target_compile_definitions(udp_sender_app
    PRIVATE
        _GNU_SOURCE
        DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)
