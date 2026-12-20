#pragma once
#include <string>

namespace trmod {
namespace homebuild {
enum class Result { absent, current, installed, failed };
using Progress = void (*)(unsigned done, unsigned total);
Result run(const wchar_t* one, Progress progress, std::string& report) noexcept;
}
}
