#include "FileReader.hpp"
#include "PacketHandler.hpp"
#include "UdpSender.hpp"
#include "PacketStreamer.hpp"
#include "StartSignalReceiver.hpp"

#include <cstdio>
#include <iostream>
#include <stdexcept>

int main(int argc, char* argv[]) {

    // argv[1]: 파일 베이스명 (예: DTT_PROC_DATA → DTT_PROC_DATA_01.dat)
    const std::string base_name     = argc > 1 ? argv[1] : "DTT_PROC_DATA";
    uint32_t dwell_duration_us      = argc > 2 ? std::stoi(argv[2]) : 200000;
    uint16_t START_SIGNAL_PORT      = argc > 3 ? std::stoi(argv[3]) : 4444;
    const char *dest_ip             = argc > 4 ? argv[4] : "127.0.0.1";
    uint32_t dest_port              = argc > 5 ? std::stoi(argv[5]) : 9000;

    std::cout << "Base name: " << base_name
              << "  Dwell: " << dwell_duration_us << " us"
              << "  Signal port: " << START_SIGNAL_PORT
              << "  Dest: " << dest_ip << ":" << dest_port << "\n";

    StartSignalReceiver startSignalReceiver(START_SIGNAL_PORT);
    UdpSender sender(dest_ip, dest_port);

    while (true) {
        int fileIndex = startSignalReceiver.waitForIndex();

        char filename[256];
        std::snprintf(filename, sizeof(filename),
                      "%s_%02d.dat", base_name.c_str(), fileIndex);

        try {
            FileReader reader(DATA_DIR, filename);
            PacketHandler handler(reader.getBase(), reader.getFileSize());
            PacketStreamer streamer(sender, dwell_duration_us);
            streamer.send(handler);
            std::cout << "[INFO] transmission done (index=" << fileIndex << ")\n";
        } catch (const std::exception& e) {
            std::cerr << "[ERROR] " << e.what()
                      << " — skipping, waiting for next signal\n";
        }
    }

    return 0;
}
