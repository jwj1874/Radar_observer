#pragma once

#include <string>
#include <cstddef>
#include <cstdint>

#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

class FileReader {
private:
    std::string filePath_;
    std::string fileName_;
    std::string fullPath_;

    int fd_ = -1;
    size_t size_ = 0;

    void* addr_ = nullptr;
    uint8_t* base_ = nullptr;

public:
    FileReader(const std::string& path, const std::string& filename);
    ~FileReader();

    FileReader(const FileReader&) = delete;
    FileReader& operator=(const FileReader&) = delete;

    void* getBase();
    const void* getBase() const;

    uint8_t* getByteBase();
    const uint8_t* getByteBase() const;

    size_t getFileSize() const;
};