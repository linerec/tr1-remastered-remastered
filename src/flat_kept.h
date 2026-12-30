// Which of the flat things she has found (flat.h). Hers, not a slot's. Control thread.
#pragma once
#include <cstring>
#include "kept_file.h"

namespace trmod {
bool cfg_testing();
namespace flat {
struct Found {
    struct Record { uint32_t magic = 0x36395446, version = 1, bits = 0, check = 0; uint32_t sum() const { return (magic ^ bits) * 16777619u + version; } };
    uint32_t bits = 0;
    bool loaded = false, dirty = false, locked = false;
    ULONGLONG retry = 0;
    std::wstring path;

    void open() {
        if (loaded) return;
        loaded = true;
        wchar_t root[MAX_PATH] = {};
        const DWORD n = cfg_testing() ? 0 : GetEnvironmentVariableW(L"LOCALAPPDATA", root, MAX_PATH);
        if (!n || n >= MAX_PATH - 40) return;
        const std::wstring dir = std::wstring(root) + L"\\TRR";
        if (!CreateDirectoryW(dir.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return;
        path = dir + L"\\Kingsmere-flat.bin";
        std::vector<uint8_t> data;
        Record r;
        int was = 0;
        const auto state = kept::read(path, data, 4096, [&](const std::vector<uint8_t>& v) {
            if (v.size() < 8) return kept::Broken;
            std::memcpy(&r, v.data(), (std::min)(v.size(), sizeof r));
            if (r.magic == Record{}.magic && r.version > 1) return kept::Later;
            return v.size() == sizeof r && r.magic == Record{}.magic && r.version == 1 && r.sum() == r.check ? kept::Whole : kept::Broken;
        }, &was);
        locked = state == kept::NotOurs;
        if (state == kept::Good) { bits = r.bits; dirty = was == 1; }
    }
    void add(int which) {
        if (bits & (1u << which)) return;
        bits |= 1u << which; dirty = true; retry = 0;
    }
    void save() {
        if (!dirty || GetTickCount64() < retry) return;
        if (locked || path.empty() || kept::second()) { dirty = false; return; }
        Record r;
        r.bits = bits; r.check = r.sum();
        dirty = !kept::write(path, &r, sizeof r);
        retry = GetTickCount64() + 2500;
    }
};
}}
