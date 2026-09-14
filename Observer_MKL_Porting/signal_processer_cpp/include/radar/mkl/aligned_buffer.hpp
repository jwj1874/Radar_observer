#pragma once

#include <cstddef>
#include <new>
#include <span>
#include <utility>

#include <mkl.h>

namespace radar::mkl {

// thin wrapper around mkl_malloc/mkl_free. Old code had fftwf_malloc/free
// pairs everywhere and it was easy to forget one on an error path -- this
// just throws on failure and frees itself in the destructor.
//
// default 64-byte alignment, matches AVX-512 cache lines.
template <typename T>
class AlignedBuffer {
public:
    AlignedBuffer() = default;

    explicit AlignedBuffer(std::size_t count, std::size_t alignment = 64)
        : count_(count)
    {
        if (count_ == 0) {
            return;
        }
        ptr_ = static_cast<T*>(mkl_malloc(count_ * sizeof(T), static_cast<int>(alignment)));
        if (!ptr_) {
            throw std::bad_alloc();
        }
    }

    ~AlignedBuffer() { reset(); }

    AlignedBuffer(const AlignedBuffer&) = delete;
    AlignedBuffer& operator=(const AlignedBuffer&) = delete;

    AlignedBuffer(AlignedBuffer&& other) noexcept
        : ptr_(other.ptr_), count_(other.count_)
    {
        other.ptr_ = nullptr;
        other.count_ = 0;
    }

    AlignedBuffer& operator=(AlignedBuffer&& other) noexcept
    {
        if (this != &other) {
            reset();
            ptr_ = other.ptr_;
            count_ = other.count_;
            other.ptr_ = nullptr;
            other.count_ = 0;
        }
        return *this;
    }

    T* data() { return ptr_; }
    const T* data() const { return ptr_; }
    std::size_t size() const { return count_; }

    std::span<T> span() { return std::span<T>(ptr_, count_); }
    std::span<const T> span() const { return std::span<const T>(ptr_, count_); }

    T& operator[](std::size_t i) { return ptr_[i]; }
    const T& operator[](std::size_t i) const { return ptr_[i]; }

private:
    void reset()
    {
        if (ptr_) {
            mkl_free(ptr_);
            ptr_ = nullptr;
        }
        count_ = 0;
    }

    T* ptr_ = nullptr;
    std::size_t count_ = 0;
};

} // namespace radar::mkl
