#include "FileReader.hpp"

#include <stdexcept>

FileReader::FileReader(const std::string& path, const std::string& filename)
    : filePath_(path),
      fileName_(filename)
{
    if (!filePath_.empty() && filePath_.back() == '/') {
        fullPath_ = filePath_ + fileName_;
    } else {
        fullPath_ = filePath_ + "/" + fileName_;
    }

    fd_ = open(fullPath_.c_str(), O_RDONLY);
    if (fd_ == -1) {
        throw std::runtime_error("failed to open file: " + fullPath_);
    }

    struct stat st;
    if (fstat(fd_, &st) == -1) {
        close(fd_);
        fd_ = -1;
        throw std::runtime_error("failed to get file size: " + fullPath_);
    }

    if (st.st_size <= 0) {
        close(fd_);
        fd_ = -1;
        throw std::runtime_error("empty file: " + fullPath_);
    }

    size_ = static_cast<size_t>(st.st_size);

    addr_ = mmap(nullptr, size_, PROT_READ, MAP_PRIVATE, fd_, 0);
    if (addr_ == MAP_FAILED) {
        close(fd_);
        fd_ = -1;
        addr_ = nullptr;
        throw std::runtime_error("failed to map file: " + fullPath_);
    }

    base_ = static_cast<uint8_t*>(addr_);
}

FileReader::~FileReader()
{
    if (addr_ != nullptr && addr_ != MAP_FAILED) {
        munmap(addr_, size_);
        addr_ = nullptr;
    }

    if (fd_ != -1) {
        close(fd_);
        fd_ = -1;
    }
}

void* FileReader::getBase()
{
    return addr_;
}

const void* FileReader::getBase() const
{
    return addr_;
}

uint8_t* FileReader::getByteBase()
{
    return base_;
}

const uint8_t* FileReader::getByteBase() const
{
    return base_;
}

size_t FileReader::getFileSize() const
{
    return size_;
}