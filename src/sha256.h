// SHA-256 without dependencies (sha256.cpp).
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstddef>
#include <cstdint>

namespace trmod {

class Sha256 {
public:
    Sha256() { reset(); }
    void reset();
    void update(const void* data, size_t n);
    void finish(uint8_t out[32]);   // the object must be reset() before it is used again

private:
    uint32_t h_[8];
    uint8_t buf_[64];
    size_t fill_;
    uint64_t len_;
};

// SHA-256 of a whole file. False when the file cannot be opened or read.
bool sha256_file(const wchar_t* path, uint8_t out[32]);

}  // namespace trmod
