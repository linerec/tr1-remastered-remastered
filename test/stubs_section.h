// The physics tests supply their own sections through city::File.
#pragma once
#include <cstddef>
namespace trmod::city {
const void* section(const char*, size_t& bytes) { bytes = 0; return nullptr; }
}
