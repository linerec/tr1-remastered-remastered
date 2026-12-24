// Rarity, theft/alarm state machine, Croft Manor 4-bay garage & Coachworks
// economy, built-in driving activities, and VEH1 binary persistence.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "vehicle_garage.h"
#include "pace.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <string>
#include <vector>

namespace trmod { namespace veh {

namespace {

constexpr float   kBlockUnits          = 1024.0f;
constexpr float   kSpawnCooldownMin    = 10.0f;
constexpr int     kTicksPerSec         = 30;
constexpr int     kSmashWindowTicks    = 36;           // 1.2 s at 30 Hz
constexpr int     kAlarmDurationTicks  = 12 * 30;      // 12.0 s at 30 Hz
constexpr int     kAlarmPulseTicks     = 2 * 30;       // every 2.0 s at 30 Hz
constexpr float   kHotwireMinSec       = 2.0f;
constexpr float   kHotwireMaxSec       = 4.0f;
constexpr int32_t kMaxPenceBound       = 1000000000;   // GBP 10,000,000 sanity cap
constexpr float   kMaxCoordBound       = 1048576.0f;   // +/- 1024 blocks in TR units
constexpr float   kMaxYawBound         = 720.0f;       // degrees on disk (-720..+720)
constexpr int     kMaxRoomBound        = 255;          // TR1 format rooms 0..254
constexpr int32_t kMaxTrialTicksBound  = 1080000;      // 10 hours at 30 Hz

// Fixed-width VEH1 v1 wire record sizes (zero struct dumps or padding).
constexpr size_t kWireHeaderBytes  = 16;
constexpr size_t kWireBayBytes     = 2 + 32 + 24 + 3 + 3 + 6
                                   + (32 * 4) + (16 * 4) + (8 * 4) + (6 * 4)
                                   + 4 + (4 * 4) + 4;                             // 342
constexpr size_t kWireOneOffBytes  = 4 + 32 + 1;                                  // 37
constexpr size_t kWireTrialBytes   = 4 + 1;                                       // 5
constexpr size_t kWirePayloadBytes = 4 + 4 + (kGarageBays * kWireBayBytes)
                                   + 4 + (kMaxOneOffs * kWireOneOffBytes)
                                   + 4 + (kMaxTrials * kWireTrialBytes);          // 2016
constexpr size_t kWireTotalBytes   = kWireHeaderBytes + kWirePayloadBytes;        // 2032

SRWLOCK g_latch_lock = SRWLOCK_INIT;
std::vector<std::wstring> g_latched_paths;
std::atomic<uint32_t> g_tmp_seq{1u};

uint32_t fnv1a_bytes(const uint8_t* data, size_t n, uint32_t seed = 2166136261u) {
    uint32_t h = seed;
    for (size_t i = 0; i < n; ++i) {
        h ^= data[i];
        h *= 16777619u;
    }
    return h;
}

uint32_t fnv1a_cstr(const char* s) {
    if (!s) return 0;
    uint32_t h = 2166136261u;
    while (*s) {
        h ^= static_cast<uint8_t>(*s++);
        h *= 16777619u;
    }
    return h;
}

uint64_t fnv1a64_wstr_upper(const std::wstring& s) {
    uint64_t h = 14695981039346656037ull;
    for (wchar_t ch : s) {
        const wchar_t u = static_cast<wchar_t>(std::towupper(static_cast<wint_t>(ch)));
        h ^= static_cast<uint64_t>(u & 0xFFu);
        h *= 1099511628211ull;
        h ^= static_cast<uint64_t>((u >> 8) & 0xFFu);
        h *= 1099511628211ull;
    }
    return h;
}

size_t bounded_strlen(const char* s, size_t cap) {
    if (!s) return 0;
    size_t n = 0;
    while (n < cap && s[n] != '\0') ++n;
    return n;
}

// Alias-safe fixed string copy (handles dst == src or overlapping ranges safely).
void copy_fixed_str(char* dst, size_t cap, const char* src) {
    if (!dst || cap == 0) return;
    char local_buf[64]{};
    std::vector<char> heap_buf;
    char* stage = local_buf;
    if (cap > sizeof(local_buf)) {
        heap_buf.assign(cap, '\0');
        stage = heap_buf.data();
    }
    size_t n = 0;
    if (src) {
        n = bounded_strlen(src, cap - 1);
        if (n > 0) std::memcpy(stage, src, n);
    }
    std::memset(dst, 0, cap);
    if (n > 0) std::memcpy(dst, stage, n);
}

bool valid_fixed_ascii(const char* s, size_t cap, bool allow_empty) {
    const size_t n = bounded_strlen(s, cap);
    if (n >= cap) return false;
    if (!allow_empty && n == 0) return false;
    for (size_t i = 0; i < n; ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x20 || c > 0x7E) return false;
    }
    return true;
}

float clamp01(float v) {
    if (!std::isfinite(v)) return 0.0f;
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

bool wstr_eq_ci(const std::wstring& a, const std::wstring& b) {
    return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL;
}

bool wstr_starts_with_ci(const std::wstring& s, const std::wstring& prefix) {
    if (s.size() < prefix.size()) return false;
    return CompareStringOrdinal(s.c_str(), static_cast<int>(prefix.size()),
                                prefix.c_str(), static_cast<int>(prefix.size()), TRUE) == CSTR_EQUAL;
}

void latch_session_path(const std::wstring& canonical_file) {
    if (canonical_file.empty()) return;
    AcquireSRWLockExclusive(&g_latch_lock);
    bool exists = false;
    for (const auto& p : g_latched_paths) {
        if (wstr_eq_ci(p, canonical_file)) { exists = true; break; }
    }
    if (!exists) g_latched_paths.push_back(canonical_file);
    ReleaseSRWLockExclusive(&g_latch_lock);
}

bool is_session_path_latched(const std::wstring& canonical_file) {
    if (canonical_file.empty()) return false;
    AcquireSRWLockExclusive(&g_latch_lock);
    bool found = false;
    for (const auto& p : g_latched_paths) {
        if (wstr_eq_ci(p, canonical_file)) { found = true; break; }
    }
    ReleaseSRWLockExclusive(&g_latch_lock);
    return found;
}

struct ScopedProfileMutex {
    HANDLE h = nullptr;
    bool locked = false;
    explicit ScopedProfileMutex(const std::wstring& canonical_file) {
        wchar_t name[96]{};
        const uint64_t digest = fnv1a64_wstr_upper(canonical_file);
        std::swprintf(name, sizeof(name) / sizeof(name[0]),
                      L"Local\\TRR_GarageLock_%08X%08X",
                      static_cast<uint32_t>(digest >> 32),
                      static_cast<uint32_t>(digest & 0xFFFFFFFFu));
        h = CreateMutexW(nullptr, FALSE, name);
        if (h) {
            const DWORD rc = WaitForSingleObject(h, 5000);
            locked = (rc == WAIT_OBJECT_0 || rc == WAIT_ABANDONED);
        }
    }
    ~ScopedProfileMutex() {
        if (h) {
            if (locked) ReleaseMutex(h);
            CloseHandle(h);
        }
    }
};

void reset_aux_norms(OwnedSlot& slot, float v) {
    for (int i = 0; i < 16; ++i) slot.aux_part_norm[i] = v;
    for (int i = 0; i < 8; ++i)  slot.aux_door_glass_norm[i] = v;
    for (int i = 0; i < 6; ++i)  slot.aux_light_norm[i] = v;
}

void export_slot_health(OwnedSlot& slot, const HealthState& h, const VehicleDef& def) {
    export_named_health(h, def, slot.upgrades, slot.part_norm);
    reset_aux_norms(slot, 1.0f);
    const float s = armour_hp_scale(slot.upgrades);
    auto ratio = [](float cur, float mx) {
        return mx > 0.0f ? clamp01(cur / mx) : 1.0f;
    };
    for (int i = 0; i < def.part_count && i < 16; ++i) {
        slot.aux_part_norm[i] = ratio(h.part_hp[i], def.parts[i].hp * s);
    }
    for (int i = 0; i < def.door_count && i < 8; ++i) {
        if (def.doors[i].glass_bone >= 0) {
            slot.aux_door_glass_norm[i] = ratio(h.door_glass_hp[i], def.damage.door_glass_hp * s);
        }
    }
    for (int i = 0; i < def.light_count && i < 6; ++i) {
        slot.aux_light_norm[i] = ratio(h.light_hp[i], def.lights[i].hp * s);
    }
    slot.has_aux_health = true;
    slot.dirt = clamp01(h.dirt);
}

void reset_bay_to_spot(OwnedSlot& slot, int bay) {
    slot = OwnedSlot{};
    for (int p = 0; p < 32; ++p) slot.part_norm[p] = 1.0f;
    reset_aux_norms(slot, 1.0f);
    if (bay >= 0 && bay < kGarageBays) {
        slot.parked_x = kManorBays[bay].x_blk * kBlockUnits;
        slot.parked_y = kManorBays[bay].y_u;
        slot.parked_z = kManorBays[bay].z_blk * kBlockUnits;
        slot.parked_yaw = kManorBays[bay].yaw_deg;
        slot.parked_room = kManorBays[bay].room;
    }
}

void bump_bay_gen(GarageData& g, int bay) {
    if (bay >= 0 && bay < kGarageBays) {
        ++g.bay_generation[bay];
        if (g.bay_generation[bay] == 0u) g.bay_generation[bay] = 1u;
    }
}

struct WireWriter {
    uint8_t* buf;
    size_t cap;
    size_t pos = 0;
    bool ok = true;

    void u8(uint8_t v) {
        if (pos + 1 > cap) { ok = false; return; }
        buf[pos++] = v;
    }
    void u16(uint16_t v) {
        if (pos + 2 > cap) { ok = false; return; }
        buf[pos + 0] = static_cast<uint8_t>(v & 0xFFu);
        buf[pos + 1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
        pos += 2;
    }
    void u32(uint32_t v) {
        if (pos + 4 > cap) { ok = false; return; }
        buf[pos + 0] = static_cast<uint8_t>(v & 0xFFu);
        buf[pos + 1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
        buf[pos + 2] = static_cast<uint8_t>((v >> 16) & 0xFFu);
        buf[pos + 3] = static_cast<uint8_t>((v >> 24) & 0xFFu);
        pos += 4;
    }
    void i32(int32_t v) { u32(static_cast<uint32_t>(v)); }
    void f32(float v) {
        uint32_t bits = 0;
        static_assert(sizeof(float) == sizeof(uint32_t), "IEEE-754 32-bit float");
        std::memcpy(&bits, &v, sizeof(bits));
        u32(bits);
    }
    void str(const char* s, size_t n) {
        if (pos + n > cap) { ok = false; return; }
        std::memset(buf + pos, 0, n);
        if (s) {
            const size_t len = bounded_strlen(s, n - 1);
            if (len > 0) std::memcpy(buf + pos, s, len);
        }
        pos += n;
    }
};

struct WireReader {
    const uint8_t* buf;
    size_t len;
    size_t pos = 0;
    bool ok = true;

    uint8_t u8() {
        if (pos + 1 > len) { ok = false; return 0; }
        return buf[pos++];
    }
    uint16_t u16() {
        if (pos + 2 > len) { ok = false; return 0; }
        const uint16_t v = static_cast<uint16_t>(buf[pos + 0])
                         | static_cast<uint16_t>(static_cast<uint16_t>(buf[pos + 1]) << 8);
        pos += 2;
        return v;
    }
    uint32_t u32() {
        if (pos + 4 > len) { ok = false; return 0; }
        const uint32_t v = static_cast<uint32_t>(buf[pos + 0])
                         | (static_cast<uint32_t>(buf[pos + 1]) << 8)
                         | (static_cast<uint32_t>(buf[pos + 2]) << 16)
                         | (static_cast<uint32_t>(buf[pos + 3]) << 24);
        pos += 4;
        return v;
    }
    int32_t i32() { return static_cast<int32_t>(u32()); }
    float f32() {
        const uint32_t bits = u32();
        float v = 0.0f;
        std::memcpy(&v, &bits, sizeof(v));
        return v;
    }
    bool str(char* dst, size_t n) {
        if (pos + n > len) { ok = false; return false; }
        std::memset(dst, 0, n);
        size_t nul = 0;
        while (nul < n && buf[pos + nul] != 0) ++nul;
        if (nul >= n) { ok = false; return false; }
        for (size_t i = 0; i < nul; ++i) {
            if (buf[pos + i] < 0x20 || buf[pos + i] > 0x7E) { ok = false; return false; }
            dst[i] = static_cast<char>(buf[pos + i]);
        }
        for (size_t i = nul; i < n; ++i) {
            if (buf[pos + i] != 0) { ok = false; return false; }
        }
        pos += n;
        return true;
    }
};

// Bidirectional cross-record ownership, bay, and trial invariants (Finding 11).
bool validate_garage_invariants(const GarageData& g) {
    if (g.pence < 0 || g.pence > kMaxPenceBound) return false;
    if (g.one_off_count < 0 || g.one_off_count > kMaxOneOffs) return false;

    for (int b = 0; b < kGarageBays; ++b) {
        const OwnedSlot& s = g.bays[b];
        if (!valid_fixed_ascii(s.def_id, sizeof(s.def_id), !s.occupied)) return false;
        if (!valid_fixed_ascii(s.livery_id, sizeof(s.livery_id), true)) return false;
        if (!s.occupied) {
            if (s.def_id[0] != '\0' || s.wrecked || s.insured ||
                s.outside_garage || s.quarantined || s.flooded) {
                return false;
            }
        } else {
            if (s.wrecked && s.flooded) return false;
        }
        if (s.upgrades.engine > 2 || s.upgrades.brakes > 2 || s.upgrades.tyres > 2 ||
            s.upgrades.suspension > 2 || s.upgrades.armour > 2 || s.upgrades.nitrous > 1) {
            return false;
        }
        for (int p = 0; p < 32; ++p) {
            if (!std::isfinite(s.part_norm[p]) || s.part_norm[p] < 0.0f || s.part_norm[p] > 1.0f)
                return false;
        }
        for (int p = 0; p < 16; ++p) {
            if (!std::isfinite(s.aux_part_norm[p]) || s.aux_part_norm[p] < 0.0f || s.aux_part_norm[p] > 1.0f)
                return false;
        }
        for (int p = 0; p < 8; ++p) {
            if (!std::isfinite(s.aux_door_glass_norm[p]) || s.aux_door_glass_norm[p] < 0.0f || s.aux_door_glass_norm[p] > 1.0f)
                return false;
        }
        for (int p = 0; p < 6; ++p) {
            if (!std::isfinite(s.aux_light_norm[p]) || s.aux_light_norm[p] < 0.0f || s.aux_light_norm[p] > 1.0f)
                return false;
        }
        if (!std::isfinite(s.dirt) || s.dirt < 0.0f || s.dirt > 1.0f) return false;
        if (!std::isfinite(s.parked_x) || std::fabs(s.parked_x) > kMaxCoordBound ||
            !std::isfinite(s.parked_y) || std::fabs(s.parked_y) > kMaxCoordBound ||
            !std::isfinite(s.parked_z) || std::fabs(s.parked_z) > kMaxCoordBound ||
            !std::isfinite(s.parked_yaw) || std::fabs(s.parked_yaw) > kMaxYawBound) {
            return false;
        }
        if (s.parked_room < 0 || s.parked_room >= kMaxRoomBound) return false;
    }

    for (int i = 0; i < g.one_off_count; ++i) {
        if (!valid_fixed_ascii(g.one_offs[i].def_id, sizeof(g.one_offs[i].def_id), false))
            return false;
        if (g.one_offs[i].state > 2) return false;
        for (int j = 0; j < i; ++j) {
            if (std::strcmp(g.one_offs[i].def_id, g.one_offs[j].def_id) == 0)
                return false;
        }
        int matching_bays = 0;
        for (int b = 0; b < kGarageBays; ++b) {
            if (g.bays[b].occupied && std::strcmp(g.bays[b].def_id, g.one_offs[i].def_id) == 0)
                ++matching_bays;
        }
        if (g.one_offs[i].state == 1) {
            if (matching_bays != 1) return false; // owned one-off must reside in exactly 1 bay
        } else {
            if (matching_bays != 0) return false; // unseen or lost one-off cannot reside in any bay
        }
    }

    for (int t = 0; t < kMaxTrials; ++t) {
        if (g.best_trial_ticks[t] < 0 || g.best_trial_ticks[t] > kMaxTrialTicksBound) return false;
        if (g.trial_medals[t] > 3) return false;
        if ((g.trial_medals[t] == 0) != (g.best_trial_ticks[t] == 0)) return false;
    }
    return true;
}

bool is_reserved_dos_leaf(const std::wstring& leaf) {
    const size_t dot = leaf.find(L'.');
    const std::wstring stem = (dot == std::wstring::npos) ? leaf : leaf.substr(0, dot);
    if (wstr_eq_ci(stem, L"CON") || wstr_eq_ci(stem, L"PRN") ||
        wstr_eq_ci(stem, L"AUX") || wstr_eq_ci(stem, L"NUL")) {
        return true;
    }
    if (stem.size() == 4 && (wstr_starts_with_ci(stem, L"COM") || wstr_starts_with_ci(stem, L"LPT"))) {
        if (stem[3] >= L'1' && stem[3] <= L'9') return true;
    }
    return false;
}

// Strips \\?\ or \??\ extended prefixes, rejects device/UNC/relative/ADS paths.
bool strip_and_check_drive_path(const wchar_t* raw, std::wstring& out_clean) {
    if (!raw || raw[0] == L'\0') return false;
    std::wstring s(raw);
    if (wstr_starts_with_ci(s, L"\\\\.\\")) return false;
    if (wstr_starts_with_ci(s, L"\\\\?\\UNC\\") || wstr_starts_with_ci(s, L"\\??\\UNC\\")) return false;
    if (wstr_starts_with_ci(s, L"\\\\?\\") || wstr_starts_with_ci(s, L"\\??\\")) {
        s.erase(0, 4);
    }
    if (s.size() < 4) return false;
    const wchar_t d = s[0];
    const bool alpha = (d >= L'A' && d <= L'Z') || (d >= L'a' && d <= L'z');
    if (!alpha || s[1] != L':' || (s[2] != L'\\' && s[2] != L'/')) return false;

    for (size_t i = 2; i < s.size(); ++i) {
        const wchar_t c = s[i];
        if (c < 0x20 || c == L':' || c == L'*' || c == L'?' ||
            c == L'"' || c == L'<' || c == L'>' || c == L'|') {
            return false;
        }
    }
    out_clean = s;
    return true;
}

struct DirIdentity {
    std::wstring final_path;
    DWORD vol = 0;
    DWORD idx_hi = 0;
    DWORD idx_lo = 0;
    bool has_id = false;
};

bool query_existing_dir_identity(const std::wstring& dir, DirIdentity& out, bool reject_reparse_leaf) {
    const DWORD attr = GetFileAttributesW(dir.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES) return false;
    if ((attr & FILE_ATTRIBUTE_DIRECTORY) == 0) return false;
    if (reject_reparse_leaf && (attr & FILE_ATTRIBUTE_REPARSE_POINT) != 0) return false;

    HANDLE h = CreateFileW(dir.c_str(), 0,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;

    BY_HANDLE_FILE_INFORMATION fi{};
    if (!GetFileInformationByHandle(h, &fi) || (fi.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        CloseHandle(h);
        return false;
    }

    DWORD needed = GetFinalPathNameByHandleW(h, nullptr, 0, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (needed == 0 || needed > 32768) {
        CloseHandle(h);
        return false;
    }
    std::vector<wchar_t> buf(needed + 2, L'\0');
    DWORD got = GetFinalPathNameByHandleW(h, buf.data(), needed + 1, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    CloseHandle(h);
    if (got == 0 || got > needed) return false;

    std::wstring norm(buf.data(), got);
    if (wstr_starts_with_ci(norm, L"\\\\?\\UNC\\")) return false;
    if (wstr_starts_with_ci(norm, L"\\\\?\\")) norm.erase(0, 4);
    while (norm.size() > 3 && (norm.back() == L'\\' || norm.back() == L'/')) norm.pop_back();

    out.final_path = norm;
    out.vol = fi.dwVolumeSerialNumber;
    out.idx_hi = fi.nFileIndexHigh;
    out.idx_lo = fi.nFileIndexLow;
    out.has_id = true;
    return true;
}

// Canonicalizes any directory path (even if its leaf directory does not exist yet) via its deepest existing ancestor,
// failing closed on lookup failures or reparse redirections.
bool canonicalize_dir_via_ancestor(const std::wstring& full_dir, DirIdentity& out) {
    std::wstring cur = full_dir;
    while (cur.size() > 3 && (cur.back() == L'\\' || cur.back() == L'/')) cur.pop_back();
    std::vector<std::wstring> missing_parts;

    while (true) {
        const DWORD attr = GetFileAttributesW(cur.c_str());
        if (attr != INVALID_FILE_ATTRIBUTES) {
            if ((attr & FILE_ATTRIBUTE_DIRECTORY) == 0) return false;
            if ((attr & FILE_ATTRIBUTE_REPARSE_POINT) != 0) return false;
            DirIdentity base{};
            if (!query_existing_dir_identity(cur, base, true)) return false;
            std::wstring built = base.final_path;
            for (auto it = missing_parts.rbegin(); it != missing_parts.rend(); ++it) {
                if (!built.empty() && built.back() != L'\\') built.push_back(L'\\');
                built += *it;
            }
            out.final_path = built;
            if (missing_parts.empty()) {
                out.vol = base.vol;
                out.idx_hi = base.idx_hi;
                out.idx_lo = base.idx_lo;
                out.has_id = true;
            } else {
                out.has_id = false;
            }
            return true;
        }
        if (GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PATH_NOT_FOUND) {
            return false;
        }
        if (cur.size() <= 3) return false;
        const size_t slash = cur.find_last_of(L"\\/");
        if (slash == std::wstring::npos || slash < 2) return false;
        missing_parts.push_back(cur.substr(slash + 1));
        cur = (slash == 2) ? cur.substr(0, 3) : cur.substr(0, slash);
    }
}

struct TargetPathInfo {
    std::wstring canonical_dir;
    std::wstring canonical_file;
    std::wstring leaf;
    DirIdentity parent_id{};
};

bool resolve_target_file(const wchar_t* raw, TargetPathInfo& out, bool create_leaf_dir) {
    std::wstring stripped;
    if (!strip_and_check_drive_path(raw, stripped)) return false;

    DWORD needed = GetFullPathNameW(stripped.c_str(), 0, nullptr, nullptr);
    if (needed == 0 || needed > 32768) return false;
    std::vector<wchar_t> buf(needed + 2, L'\0');
    DWORD got = GetFullPathNameW(stripped.c_str(), needed + 1, buf.data(), nullptr);
    if (got == 0 || got > needed) return false;

    std::wstring full(buf.data(), got);
    if (full.back() == L'\\' || full.back() == L'/') return false;
    const size_t slash = full.find_last_of(L"\\/");
    if (slash == std::wstring::npos || slash < 2) return false;

    const std::wstring parent = (slash == 2) ? full.substr(0, 3) : full.substr(0, slash);
    const std::wstring leaf = full.substr(slash + 1);
    if (leaf.empty() || leaf == L"." || leaf == L".." ||
        leaf.back() == L' ' || leaf.back() == L'.' || is_reserved_dos_leaf(leaf)) {
        return false;
    }

    if (create_leaf_dir && parent.size() > 3) {
        const DWORD pattr = GetFileAttributesW(parent.c_str());
        if (pattr == INVALID_FILE_ATTRIBUTES) {
            if (GetLastError() != ERROR_FILE_NOT_FOUND) return false;
            // Verify parent's parent already exists and is not a reparse point before creating leaf directory.
            const size_t gslash = parent.find_last_of(L"\\/");
            if (gslash == std::wstring::npos || gslash < 2) return false;
            const std::wstring grandparent = (gslash == 2) ? parent.substr(0, 3) : parent.substr(0, gslash);
            DirIdentity gp_id{};
            if (!query_existing_dir_identity(grandparent, gp_id, true)) return false;
            if (!CreateDirectoryW(parent.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
                return false;
            }
        }
    }

    DirIdentity dir_id{};
    if (create_leaf_dir) {
        if (!query_existing_dir_identity(parent, dir_id, true)) return false;
    } else {
        if (!canonicalize_dir_via_ancestor(parent, dir_id)) return false;
    }

    std::wstring canon_file = dir_id.final_path;
    if (!canon_file.empty() && canon_file.back() != L'\\') canon_file.push_back(L'\\');
    canon_file += leaf;

    // Never touch a target file that is itself a directory or reparse point (without opening the file).
    const DWORD fattr = GetFileAttributesW(canon_file.c_str());
    if (fattr != INVALID_FILE_ATTRIBUTES) {
        if ((fattr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0)
            return false;
    }

    out.canonical_dir = dir_id.final_path;
    out.canonical_file = canon_file;
    out.leaf = leaf;
    out.parent_id = dir_id;
    return true;
}

bool resolve_env_trr_dir(const wchar_t* env_name, DirIdentity& out_trr_dir) {
    wchar_t root[MAX_PATH]{};
    const DWORD n = GetEnvironmentVariableW(env_name, root, MAX_PATH);
    if (n == 0 || n >= MAX_PATH - 32) return false;
    std::wstring clean_root;
    if (!strip_and_check_drive_path(root, clean_root)) return false;

    DWORD needed = GetFullPathNameW(clean_root.c_str(), 0, nullptr, nullptr);
    if (needed == 0 || needed > 32768) return false;
    std::vector<wchar_t> buf(needed + 2, L'\0');
    DWORD got = GetFullPathNameW(clean_root.c_str(), needed + 1, buf.data(), nullptr);
    if (got == 0 || got > needed) return false;

    std::wstring trr(buf.data(), got);
    while (trr.size() > 3 && (trr.back() == L'\\' || trr.back() == L'/')) trr.pop_back();
    trr += L"\\TRR";
    return canonicalize_dir_via_ancestor(trr, out_trr_dir);
}

bool resolve_default_prod_raw(std::wstring& out_path) {
    wchar_t root[MAX_PATH]{};
    const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", root, MAX_PATH);
    if (n == 0 || n >= MAX_PATH - 32) return false;
    out_path.assign(root, n);
    while (out_path.size() > 3 && (out_path.back() == L'\\' || out_path.back() == L'/'))
        out_path.pop_back();
    out_path += L"\\TRR\\Garage.bin";
    return true;
}

bool same_dir_id(const DirIdentity& a, const DirIdentity& b) {
    if (a.has_id && b.has_id) {
        return a.vol == b.vol && a.idx_hi == b.idx_hi && a.idx_lo == b.idx_lo;
    }
    return wstr_eq_ci(a.final_path, b.final_path);
}

bool dir_is_inside_or_equal(const DirIdentity& child, const DirIdentity& protected_root) {
    if (same_dir_id(child, protected_root)) return true;
    if (wstr_eq_ci(child.final_path, protected_root.final_path)) return true;
    const std::wstring prefix = protected_root.final_path + L"\\";
    return wstr_starts_with_ci(child.final_path, prefix);
}

// Fail-closed test override validator (Finding 1): never opens Garage.bin itself, catches \\?\, 8.3,
// missing targets, .tmp siblings, and junctions before any file creation.
bool resolve_and_validate_override(const wchar_t* prod_path, const wchar_t* test_override_path,
                                   bool create_override_dir, TargetPathInfo& out_override) {
    // First validate WITHOUT creating any directory so a rejected override inside TRR never creates subdirectories!
    TargetPathInfo pre_check{};
    if (!resolve_target_file(test_override_path, pre_check, false)) return false;

    // LOCALAPPDATA\TRR must be resolvable and strictly disjoint from any test override.
    DirIdentity local_trr{};
    if (!resolve_env_trr_dir(L"LOCALAPPDATA", local_trr)) return false;
    if (dir_is_inside_or_equal(pre_check.parent_id, local_trr)) return false;

    // If APPDATA is present, also forbid APPDATA\TRR.
    wchar_t app_probe[8]{};
    if (GetEnvironmentVariableW(L"APPDATA", app_probe, 8) > 0) {
        DirIdentity roam_trr{};
        if (!resolve_env_trr_dir(L"APPDATA", roam_trr)) return false;
        if (dir_is_inside_or_equal(pre_check.parent_id, roam_trr)) return false;
    }

    if (prod_path && prod_path[0] != L'\0') {
        TargetPathInfo prod_info{};
        if (!resolve_target_file(prod_path, prod_info, false)) return false;
        if (wstr_eq_ci(pre_check.canonical_file, prod_info.canonical_file) ||
            wstr_starts_with_ci(pre_check.canonical_file, prod_info.canonical_file + L".") ||
            wstr_starts_with_ci(prod_info.canonical_file, pre_check.canonical_file + L".")) {
            return false;
        }
        if (same_dir_id(pre_check.parent_id, prod_info.parent_id)) {
            if (wstr_eq_ci(pre_check.leaf, prod_info.leaf) ||
                wstr_starts_with_ci(pre_check.leaf, prod_info.leaf + L".") ||
                wstr_starts_with_ci(prod_info.leaf, pre_check.leaf + L".")) {
                return false;
            }
            const size_t ps = prod_info.canonical_dir.find_last_of(L'\\');
            const std::wstring dir_leaf = (ps == std::wstring::npos)
                ? prod_info.canonical_dir : prod_info.canonical_dir.substr(ps + 1);
            if (wstr_eq_ci(dir_leaf, L"TRR")) return false;
        }
        // Also forbid subdirectories under prod_path's TRR folder.
        const size_t ps = prod_info.canonical_dir.find_last_of(L'\\');
        const std::wstring dir_leaf = (ps == std::wstring::npos)
            ? prod_info.canonical_dir : prod_info.canonical_dir.substr(ps + 1);
        if (wstr_eq_ci(dir_leaf, L"TRR") && dir_is_inside_or_equal(pre_check.parent_id, prod_info.parent_id)) {
            return false;
        }
    }

    if (create_override_dir) {
        if (!resolve_target_file(test_override_path, out_override, true)) return false;
        // Re-verify post-creation identity in case of a TOCTOU directory race.
        if (dir_is_inside_or_equal(out_override.parent_id, local_trr)) return false;
    } else {
        out_override = pre_check;
    }
    return true;
}

bool read_file_bytes_exact(const std::wstring& path, std::vector<uint8_t>& out_buf) {
    out_buf.clear();
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;

    BY_HANDLE_FILE_INFORMATION fi{};
    if (!GetFileInformationByHandle(f, &fi) ||
        (fi.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0) {
        CloseHandle(f);
        return false;
    }

    LARGE_INTEGER sz{};
    if (!GetFileSizeEx(f, &sz) || sz.QuadPart < static_cast<LONGLONG>(kWireHeaderBytes) || sz.QuadPart > 65536) {
        CloseHandle(f);
        return false;
    }

    out_buf.resize(static_cast<size_t>(sz.QuadPart));
    DWORD got = 0;
    const BOOL ok = ReadFile(f, out_buf.data(), static_cast<DWORD>(out_buf.size()), &got, nullptr);
    CloseHandle(f);
    return ok && got == static_cast<DWORD>(out_buf.size());
}

// Scans pending <target>.tmp* siblings ONLY when main <target> is absent (Finding 8).
enum class PendingScanResult { None, Recovered, NewerConflict };

PendingScanResult recover_pending_save(const TargetPathInfo& target, GarageData& out_recovered) {
    const std::wstring pattern = target.canonical_file + L".tmp*";
    WIN32_FIND_DATAW fd{};
    HANDLE hf = FindFirstFileW(pattern.c_str(), &fd);
    if (hf == INVALID_HANDLE_VALUE) return PendingScanResult::None;

    bool has_valid = false;
    bool saw_newer = false;
    FILETIME best_ft{};
    GarageData best_data{};

    do {
        if ((fd.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0)
            continue;
        const std::wstring leaf_cand(fd.cFileName);
        if (!wstr_eq_ci(leaf_cand, target.leaf + L".tmp") &&
            !wstr_starts_with_ci(leaf_cand, target.leaf + L".tmp.")) {
            continue;
        }
        const std::wstring full_cand = target.canonical_dir + L"\\" + leaf_cand;
        std::vector<uint8_t> cand_bytes;
        if (!read_file_bytes_exact(full_cand, cand_bytes)) continue;

        bool newer = false;
        GarageData parsed{};
        garage_init_default(parsed);
        if (garage_deserialize_wire(cand_bytes.data(), cand_bytes.size(), parsed, &newer)) {
            if (!has_valid || CompareFileTime(&fd.ftLastWriteTime, &best_ft) > 0) {
                has_valid = true;
                best_ft = fd.ftLastWriteTime;
                best_data = parsed;
            }
        } else if (newer) {
            saw_newer = true;
        }
    } while (FindNextFileW(hf, &fd));

    FindClose(hf);
    if (saw_newer) return PendingScanResult::NewerConflict;
    if (has_valid) {
        out_recovered = best_data;
        return PendingScanResult::Recovered;
    }
    return PendingScanResult::None;
}

int hotwire_ticks_for(const VehicleDef& def) {
    float sec = std::isfinite(def.hotwire_sec) ? def.hotwire_sec : kHotwireMinSec;
    if (sec < kHotwireMinSec) sec = kHotwireMinSec;
    if (sec > kHotwireMaxSec) sec = kHotwireMaxSec;
    return static_cast<int>(std::lround(sec * static_cast<float>(kTicksPerSec)));
}

bool can_power_upgrade(const VehicleDef& def) {
    return def.caps.can_upgrade_power && def.archetype != Archetype::Pedal;
}

bool has_boarding_door_glass(const VehicleDef& def) {
    if (!def.caps.has_glass || !def.caps.has_doors) return false;
    if (def.door_count <= 0) return true;
    for (int i = 0; i < def.door_count && i < 8; ++i) {
        if (def.doors[i].kind == DoorKind::Door && def.doors[i].glass_bone >= 0)
            return true;
    }
    return false;
}

bool valid_bay_def_match(const GarageData& g, int bay, const VehicleDef& def) {
    if (g.read_only) return false;
    if (bay < 0 || bay >= kGarageBays) return false;
    const OwnedSlot& s = g.bays[bay];
    if (!s.occupied || s.quarantined) return false;
    if (def.id[0] == '\0' || std::strcmp(s.def_id, def.id) != 0) return false;
    return true;
}

bool validate_activity_def(const ActivityDef& def) {
    if (def.kind != ActivityKind::TimeTrial &&
        def.kind != ActivityKind::Courier &&
        def.kind != ActivityKind::TaxiFare) {
        return false;
    }
    if (def.kind == ActivityKind::TimeTrial && (def.id < 0 || def.id >= kMaxTrials))
        return false;
    if (def.checkpoint_count <= 0 || def.checkpoint_count > 12)
        return false;
    if (def.bronze_pence < 0 || def.silver_pence < 0 || def.gold_pence < 0)
        return false;
    if (def.bronze_ticks < 0 || def.silver_ticks < 0 || def.gold_ticks < 0)
        return false;
    if (def.bronze_ticks == 0 && def.silver_ticks == 0 && def.gold_ticks == 0)
        return false;
    if (def.gold_ticks > 0 && def.silver_ticks > 0 && def.gold_ticks > def.silver_ticks)
        return false;
    if (def.silver_ticks > 0 && def.bronze_ticks > 0 && def.silver_ticks > def.bronze_ticks)
        return false;
    if (def.gold_ticks > 0 && def.bronze_ticks > 0 && def.gold_ticks > def.bronze_ticks)
        return false;
    for (int i = 0; i < def.checkpoint_count; ++i) {
        if (!std::isfinite(def.points[i].x_blk) ||
            !std::isfinite(def.points[i].z_blk) ||
            !std::isfinite(def.points[i].radius_blk) ||
            def.points[i].radius_blk <= 0.0f) {
            return false;
        }
    }
    return true;
}

bool activity_defs_match(const ActivityDef& a, const ActivityDef& b) {
    if (a.id != b.id || a.kind != b.kind || a.checkpoint_count != b.checkpoint_count ||
        a.bronze_ticks != b.bronze_ticks || a.silver_ticks != b.silver_ticks || a.gold_ticks != b.gold_ticks ||
        a.bronze_pence != b.bronze_pence || a.silver_pence != b.silver_pence || a.gold_pence != b.gold_pence) {
        return false;
    }
    for (int i = 0; i < a.checkpoint_count && i < 12; ++i) {
        if (a.points[i].x_blk != b.points[i].x_blk ||
            a.points[i].z_blk != b.points[i].z_blk ||
            a.points[i].radius_blk != b.points[i].radius_blk) {
            return false;
        }
    }
    return true;
}

int32_t purse_for_medal(const ActivityDef& def, uint8_t medal) {
    switch (medal) {
    case 3: return def.gold_pence;
    case 2: return def.silver_pence;
    case 1: return def.bronze_pence;
    default: return 0;
    }
}

float estimate_finish_height_u(float car_x_u, float car_z_u) {
    const float xb = car_x_u / kBlockUnits;
    const float zb = car_z_u / kBlockUnits;
    // Mountain Inca forecourt (x 149..167, z 33..38, FLOOR = -76 clicks = -19456 u)
    if (xb >= 148.0f && xb <= 168.0f && zb >= 32.0f && zb <= 38.5f) return -19456.0f;
    // Mountain upper switchbacks (x 149..167, z 38.5..66)
    if (xb >= 149.0f && xb <= 167.0f && zb > 38.5f && zb <= 66.5f) return -12800.0f;
    // Cove beach combe (x 155..170, z 80..92, ~16 clicks = 4096 u)
    if (xb >= 155.0f && xb <= 170.0f && zb >= 80.0f && zb <= 92.0f) return 4096.0f;
    // Coast crest / headland (x 133..155, z 67..92, ~-8 clicks = -2048 u)
    if (xb >= 133.0f && xb < 155.0f && zb >= 67.0f && zb <= 92.0f) return -2048.0f;
    return 2560.0f;
}

const ActivityDef kBuiltInActivities[] = {
    // 0..2: Built-in Checkpointed Time Trials (first-clear full purse, 40% repeat + 60% improvement)
    {
        0, ActivityKind::TimeTrial, "A37, Gate to Kingsmere", 6,
        {
            {92.1f, 105.8f, 4.5f},
            {70.2f, 181.1f, 4.5f},
            {30.3f, 256.4f, 4.5f},
            {98.1f, 311.0f, 4.5f}, // before the lighthouse bend
            {41.8f, 416.3f, 4.5f}, // the lay-by on the ridge
            {24.6f, 450.9f, 4.5f}
        },
        1740, 1320, 1020,
        15000, 30000, 50000
    },
    {
        1, ActivityKind::TimeTrial, "Sands to Lighthouse Sprint", 6,
        {
            {164.0f, 166.5f, 4.5f},
            {120.0f, 171.4f, 4.5f},
            {70.2f,  181.1f, 4.5f},
            {30.3f,  256.4f, 4.5f},
            {98.1f,  311.0f, 4.5f},
            {138.0f, 330.4f, 4.5f}
        },
        1650, 1230, 930,
        15000, 30000, 50000
    },
    {
        2, ActivityKind::TimeTrial, "Estate, Coast & Mountain Raid", 8,
        {
            {75.5f,  41.0f, 4.5f},
            {106.0f, 40.0f, 4.5f},
            {112.5f, 72.0f, 4.0f},
            {141.5f, 83.5f, 4.0f},
            {158.0f, 84.5f, 5.0f},
            {151.0f, 66.0f, 4.0f},
            {163.5f, 52.0f, 4.0f},
            {158.0f, 35.5f, 5.0f}
        },
        2340, 1830, 1410,
        15000, 30000, 50000
    },
    // 3..4: Timed Courier Runs (GBP 80-220 + 40% intact-cargo bonus when damage rise < 5%)
    {
        3, ActivityKind::Courier, "Mill Flour, Handle with Care", 4,
        {
            {-8.0f, 171.0f, 4.5f},
            {43.2f, 208.5f, 4.5f},
            {88.3f, 135.2f, 4.5f},
            {75.5f, 42.0f,  4.5f}
        },
        1740, 1290, 960,
        8000, 14000, 22000
    },
    {
        4, ActivityKind::Courier, "Pippin Fold Cider Run", 4,
        {
            {12.0f, 279.0f, 4.5f},
            {30.3f, 256.4f, 4.5f},
            {88.3f, 135.2f, 4.5f},
            {89.5f, 84.0f,  4.5f}
        },
        1890, 1470, 1050,
        10000, 16000, 22000
    },
    // 5..6: Hackney Taxi Fares (GBP 40-90)
    {
        5, ActivityKind::TaxiFare, "Church to Sands Fare", 3,
        {
            {92.1f,  105.8f, 4.5f},
            {84.8f,  149.2f, 4.5f},
            {164.0f, 166.5f, 4.5f}
        },
        1560, 1110, 780,
        4000, 6500, 9000
    },
    {
        6, ActivityKind::TaxiFare, "Lighthouse to Manor Gate Fare", 3,
        {
            {138.0f, 330.4f, 4.5f},
            {89.5f, 84.0f,  4.5f},
            {74.0f, 40.5f,  4.5f}
        },
        1560, 1110, 780,
        4500, 7000, 9000
    }
};

} // namespace

const BaySpot kManorBays[kGarageBays] = {
    {72.875f, 46.80f, 2560.0f, 180.0f, 77},
    {74.625f, 46.80f, 2560.0f, 180.0f, 77},
    {76.375f, 46.80f, 2560.0f, 180.0f, 81},
    {78.125f, 46.80f, 2560.0f, 180.0f, 81}
};

const BaySpot kCoachworksBay = {74.00f, 43.00f, 2560.0f, 180.0f, 77};

void garage_init_default(GarageData& g) {
    g = GarageData{};
    g.pence = kStartPence;
    for (int b = 0; b < kGarageBays; ++b) {
        reset_bay_to_spot(g.bays[b], b);
        g.bay_generation[b] = 1u;
    }
    g.one_off_count = 0;
    g.live_one_off_count = 0;
    g.read_only = false;
    g.disk_tracked = false;
    g.disk_existed = false;
    g.disk_checksum = 0;
    g.disk_size = 0;
}

bool garage_serialize_wire(const GarageData& g, uint8_t* out, size_t cap, size_t* written) {
    if (written) *written = 0;
    if (!out || cap < kWireTotalBytes) return false;
    if (!validate_garage_invariants(g)) return false;

    WireWriter w{out, cap, 0, true};
    w.u32(kGarageMagic);
    w.u32(kGarageVer);
    w.u32(static_cast<uint32_t>(kWirePayloadBytes));
    w.u32(0u); // checksum placeholder at offset 12..15

    w.i32(g.pence);
    w.u32(static_cast<uint32_t>(kGarageBays));
    for (int b = 0; b < kGarageBays; ++b) {
        const OwnedSlot& s = g.bays[b];
        const uint16_t flags = static_cast<uint16_t>(
            (s.occupied       ? (1u << 0) : 0u) |
            (s.wrecked        ? (1u << 1) : 0u) |
            (s.insured        ? (1u << 2) : 0u) |
            (s.outside_garage ? (1u << 3) : 0u) |
            (s.quarantined    ? (1u << 4) : 0u) |
            (s.has_roof_paint ? (1u << 5) : 0u) |
            (s.show_extra     ? (1u << 6) : 0u) |
            (s.flooded        ? (1u << 7) : 0u) |
            (s.has_aux_health ? (1u << 8) : 0u));
        w.u16(flags);
        w.str(s.def_id, sizeof(s.def_id));
        w.str(s.livery_id, sizeof(s.livery_id));
        w.u8(s.paint[0]); w.u8(s.paint[1]); w.u8(s.paint[2]);
        w.u8(s.roof_paint[0]); w.u8(s.roof_paint[1]); w.u8(s.roof_paint[2]);
        w.u8(s.upgrades.engine);
        w.u8(s.upgrades.brakes);
        w.u8(s.upgrades.tyres);
        w.u8(s.upgrades.suspension);
        w.u8(s.upgrades.armour);
        w.u8(s.upgrades.nitrous);
        for (int p = 0; p < 32; ++p) w.f32(s.part_norm[p]);
        for (int p = 0; p < 16; ++p) w.f32(s.aux_part_norm[p]);
        for (int p = 0; p < 8; ++p)  w.f32(s.aux_door_glass_norm[p]);
        for (int p = 0; p < 6; ++p)  w.f32(s.aux_light_norm[p]);
        w.f32(s.dirt);
        w.f32(s.parked_x);
        w.f32(s.parked_y);
        w.f32(s.parked_z);
        w.f32(s.parked_yaw);
        w.i32(s.parked_room);
    }

    w.i32(g.one_off_count);
    for (int i = 0; i < kMaxOneOffs; ++i) {
        if (i < g.one_off_count) {
            w.u32(fnv1a_cstr(g.one_offs[i].def_id));
            w.str(g.one_offs[i].def_id, sizeof(g.one_offs[i].def_id));
            w.u8(g.one_offs[i].state);
        } else {
            w.u32(0u);
            w.str("", sizeof(g.one_offs[i].def_id));
            w.u8(0u);
        }
    }

    w.u32(static_cast<uint32_t>(kMaxTrials));
    for (int t = 0; t < kMaxTrials; ++t) {
        w.i32(g.best_trial_ticks[t]);
        w.u8(g.trial_medals[t]);
    }

    if (!w.ok || w.pos != kWireTotalBytes) return false;

    uint32_t csum = fnv1a_bytes(out, 12);
    csum = fnv1a_bytes(out + kWireHeaderBytes, kWirePayloadBytes, csum);
    out[12] = static_cast<uint8_t>(csum & 0xFFu);
    out[13] = static_cast<uint8_t>((csum >> 8) & 0xFFu);
    out[14] = static_cast<uint8_t>((csum >> 16) & 0xFFu);
    out[15] = static_cast<uint8_t>((csum >> 24) & 0xFFu);

    if (written) *written = w.pos;
    return true;
}

bool garage_deserialize_wire(const uint8_t* data, size_t len, GarageData& out, bool* read_only_newer) {
    if (read_only_newer) *read_only_newer = false;
    if (!data || len < kWireHeaderBytes) return false;

    WireReader r{data, len, 0, true};
    const uint32_t magic = r.u32();
    const uint32_t ver = r.u32();
    const uint32_t payload_bytes = r.u32();
    const uint32_t stored_csum = r.u32();
    if (!r.ok || magic != kGarageMagic) return false;

    if (ver > kGarageVer) {
        if (read_only_newer) *read_only_newer = true;
        return false;
    }
    if (ver != kGarageVer) return false;
    if (payload_bytes != kWirePayloadBytes || len != kWireTotalBytes) return false;

    uint32_t calc_csum = fnv1a_bytes(data, 12);
    calc_csum = fnv1a_bytes(data + kWireHeaderBytes, kWirePayloadBytes, calc_csum);
    if (calc_csum != stored_csum) return false;

    GarageData tmp{};
    garage_init_default(tmp);

    tmp.pence = r.i32();
    const uint32_t bay_count = r.u32();
    if (bay_count != static_cast<uint32_t>(kGarageBays)) return false;

    for (int b = 0; b < kGarageBays; ++b) {
        OwnedSlot& s = tmp.bays[b];
        const uint16_t flags = r.u16();
        if ((flags & 0xFE00u) != 0u) return false; // reserved bits 9..15 must be 0
        s.occupied       = (flags & (1u << 0)) != 0u;
        s.wrecked        = (flags & (1u << 1)) != 0u;
        s.insured        = (flags & (1u << 2)) != 0u;
        s.outside_garage = (flags & (1u << 3)) != 0u;
        s.quarantined    = (flags & (1u << 4)) != 0u;
        s.has_roof_paint = (flags & (1u << 5)) != 0u;
        s.show_extra     = (flags & (1u << 6)) != 0u;
        s.flooded        = (flags & (1u << 7)) != 0u;
        s.has_aux_health = (flags & (1u << 8)) != 0u;

        if (!r.str(s.def_id, sizeof(s.def_id))) return false;
        if (!r.str(s.livery_id, sizeof(s.livery_id))) return false;

        s.paint[0] = r.u8(); s.paint[1] = r.u8(); s.paint[2] = r.u8();
        s.roof_paint[0] = r.u8(); s.roof_paint[1] = r.u8(); s.roof_paint[2] = r.u8();

        s.upgrades.engine     = r.u8();
        s.upgrades.brakes     = r.u8();
        s.upgrades.tyres      = r.u8();
        s.upgrades.suspension = r.u8();
        s.upgrades.armour     = r.u8();
        s.upgrades.nitrous    = r.u8();

        for (int p = 0; p < 32; ++p) s.part_norm[p] = r.f32();
        for (int p = 0; p < 16; ++p) s.aux_part_norm[p] = r.f32();
        for (int p = 0; p < 8; ++p)  s.aux_door_glass_norm[p] = r.f32();
        for (int p = 0; p < 6; ++p)  s.aux_light_norm[p] = r.f32();
        s.dirt = r.f32();
        s.parked_x = r.f32();
        s.parked_y = r.f32();
        s.parked_z = r.f32();
        s.parked_yaw = r.f32();
        s.parked_room = r.i32();
    }

    tmp.one_off_count = r.i32();
    if (tmp.one_off_count < 0 || tmp.one_off_count > kMaxOneOffs) return false;
    for (int i = 0; i < kMaxOneOffs; ++i) {
        const uint32_t id_hash = r.u32();
        char id_buf[32]{};
        if (!r.str(id_buf, sizeof(id_buf))) return false;
        const uint8_t st = r.u8();
        if (i < tmp.one_off_count) {
            if (id_buf[0] == '\0' || st > 2 || fnv1a_cstr(id_buf) != id_hash) return false;
            copy_fixed_str(tmp.one_offs[i].def_id, sizeof(tmp.one_offs[i].def_id), id_buf);
            tmp.one_offs[i].state = st;
        } else {
            if (id_hash != 0u || id_buf[0] != '\0' || st != 0u) return false;
        }
    }

    const uint32_t trial_cap = r.u32();
    if (trial_cap != static_cast<uint32_t>(kMaxTrials)) return false;
    for (int t = 0; t < kMaxTrials; ++t) {
        tmp.best_trial_ticks[t] = r.i32();
        tmp.trial_medals[t] = r.u8();
    }

    if (!r.ok || r.pos != len) return false;
    if (!validate_garage_invariants(tmp)) return false;

    tmp.read_only = false;
    out = tmp;
    return true;
}

bool garage_load_file(const wchar_t* prod_path, GarageData& out, bool testing, const wchar_t* test_override_path) {
    // Once a GarageData instance is latched read_only, never clear the latch or reset the collection (Finding 6).
    if (out.read_only) return false;

    TargetPathInfo target{};
    if (testing) {
        if (!test_override_path || test_override_path[0] == L'\0') {
            garage_init_default(out);
            return true;
        }
        if (!resolve_and_validate_override(prod_path, test_override_path, true, target)) {
            out.read_only = true;
            return false;
        }
    } else {
        std::wstring raw_prod;
        if (prod_path && prod_path[0] != L'\0') {
            raw_prod = prod_path;
        } else if (!resolve_default_prod_raw(raw_prod)) {
            out.read_only = true;
            return false;
        }
        // Creates and verifies the approved leaf directory (e.g. %LOCALAPPDATA%\TRR) on clean first run (Finding 5).
        if (!resolve_target_file(raw_prod.c_str(), target, true)) {
            out.read_only = true;
            return false;
        }
    }

    if (is_session_path_latched(target.canonical_file)) {
        out.read_only = true;
        return false;
    }

    ScopedProfileMutex lock(target.canonical_file);
    if (!lock.locked) {
        latch_session_path(target.canonical_file);
        out.read_only = true;
        return false;
    }

    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(target.canonical_file.c_str(), GetFileExInfoStandard, &fad)) {
        if (GetLastError() == ERROR_FILE_NOT_FOUND) {
            // Check for an interrupted complete pending save before initializing defaults (Finding 8).
            GarageData recovered{};
            garage_init_default(recovered);
            const PendingScanResult pr = recover_pending_save(target, recovered);
            if (pr == PendingScanResult::NewerConflict) {
                latch_session_path(target.canonical_file);
                out.read_only = true;
                return false;
            }
            if (pr == PendingScanResult::Recovered) {
                recovered.read_only = false;
                recovered.disk_tracked = true;
                recovered.disk_existed = false;
                recovered.disk_checksum = 0;
                recovered.disk_size = 0;
                out = recovered;
                return true;
            }
            garage_init_default(out);
            out.disk_tracked = true;
            out.disk_existed = false;
            out.disk_checksum = 0;
            out.disk_size = 0;
            return true;
        }
        latch_session_path(target.canonical_file);
        out.read_only = true;
        return false;
    }

    if ((fad.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0) {
        latch_session_path(target.canonical_file);
        out.read_only = true;
        return false;
    }
    const bool file_attr_ro = (fad.dwFileAttributes & FILE_ATTRIBUTE_READONLY) != 0;

    std::vector<uint8_t> buf;
    if (!read_file_bytes_exact(target.canonical_file, buf)) {
        latch_session_path(target.canonical_file);
        out.read_only = true;
        return false;
    }

    bool newer = false;
    GarageData loaded{};
    garage_init_default(loaded);
    if (!garage_deserialize_wire(buf.data(), buf.size(), loaded, &newer)) {
        latch_session_path(target.canonical_file);
        out.read_only = true;
        return false;
    }

    loaded.disk_tracked = true;
    loaded.disk_existed = true;
    loaded.disk_checksum = fnv1a_bytes(buf.data(), buf.size());
    loaded.disk_size = static_cast<uint32_t>(buf.size());

    if (file_attr_ro) {
        // File is valid VEH1, but marked read-only on disk: load cars while latching read_only immediately (Finding 6).
        latch_session_path(target.canonical_file);
        loaded.read_only = true;
        out = loaded;
        return false;
    }

    loaded.read_only = false;
    out = loaded;
    return true;
}

bool garage_save_file(const wchar_t* prod_path, const GarageData& g, bool testing, const wchar_t* test_override_path) {
    if (g.read_only) return false;

    TargetPathInfo target{};
    if (testing) {
        if (!test_override_path || test_override_path[0] == L'\0') {
            return false; // testing without disposable override never writes disk
        }
        if (!resolve_and_validate_override(prod_path, test_override_path, true, target)) {
            g.read_only = true;
            return false;
        }
    } else {
        std::wstring raw_prod;
        if (prod_path && prod_path[0] != L'\0') {
            raw_prod = prod_path;
        } else if (!resolve_default_prod_raw(raw_prod)) {
            g.read_only = true;
            return false;
        }
        if (!resolve_target_file(raw_prod.c_str(), target, true)) {
            g.read_only = true;
            return false;
        }
    }

    if (is_session_path_latched(target.canonical_file)) {
        g.read_only = true;
        return false;
    }

    uint8_t wire[kWireTotalBytes]{};
    size_t written = 0;
    if (!garage_serialize_wire(g, wire, sizeof(wire), &written) || written != kWireTotalBytes)
        return false;

    ScopedProfileMutex lock(target.canonical_file);
    if (!lock.locked) {
        latch_session_path(target.canonical_file);
        g.read_only = true;
        return false;
    }

    // Verify expected on-disk baseline under profile mutex before replacement (Finding 7).
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    const BOOL exists_now = GetFileAttributesExW(target.canonical_file.c_str(), GetFileExInfoStandard, &fad);
    if (!exists_now) {
        if (GetLastError() != ERROR_FILE_NOT_FOUND) {
            latch_session_path(target.canonical_file);
            g.read_only = true;
            return false;
        }
        if (g.disk_tracked && g.disk_existed) {
            // Unexpected external deletion conflict.
            latch_session_path(target.canonical_file);
            g.read_only = true;
            return false;
        }
    } else {
        if ((fad.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_READONLY)) != 0) {
            latch_session_path(target.canonical_file);
            g.read_only = true;
            return false;
        }
        if (!g.disk_tracked || !g.disk_existed) {
            // Unexpected creation or unloaded target conflict: never clobber an unread file.
            latch_session_path(target.canonical_file);
            g.read_only = true;
            return false;
        }
        std::vector<uint8_t> cur_disk;
        if (!read_file_bytes_exact(target.canonical_file, cur_disk) ||
            cur_disk.size() != g.disk_size ||
            fnv1a_bytes(cur_disk.data(), cur_disk.size()) != g.disk_checksum) {
            // External modification or newer-version replacement conflict.
            latch_session_path(target.canonical_file);
            g.read_only = true;
            return false;
        }
    }

    // Create a unique sibling exclusively with CREATE_NEW so an existing/hardlinked .tmp is NEVER truncated (Finding 2).
    const DWORD pid = GetCurrentProcessId();
    std::wstring unique_tmp;
    HANDLE tf = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 32; ++attempt) {
        const uint32_t seq = g_tmp_seq.fetch_add(1u, std::memory_order_relaxed);
        unique_tmp = target.canonical_file + L".tmp." + std::to_wstring(pid) + L"." + std::to_wstring(seq);
        tf = CreateFileW(unique_tmp.c_str(), GENERIC_WRITE, 0, nullptr,
                         CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (tf != INVALID_HANDLE_VALUE) break;
        if (GetLastError() != ERROR_FILE_EXISTS) {
            g.read_only = true;
            return false;
        }
    }
    if (tf == INVALID_HANDLE_VALUE) {
        g.read_only = true;
        return false;
    }

    DWORD bytes = 0;
    const BOOL wrote_ok = WriteFile(tf, wire, static_cast<DWORD>(written), &bytes, nullptr);
    const BOOL flushed_ok = wrote_ok && (bytes == static_cast<DWORD>(written)) && FlushFileBuffers(tf);
    LARGE_INTEGER tmp_sz{};
    const BOOL size_ok = flushed_ok && GetFileSizeEx(tf, &tmp_sz) &&
                         (tmp_sz.QuadPart == static_cast<LONGLONG>(written));
    const BOOL closed_ok = CloseHandle(tf);

    if (!size_ok || !closed_ok) {
        DeleteFileW(unique_tmp.c_str());
        g.read_only = true;
        return false;
    }

    // A scanner or a backup that looks at the file for a moment is no reason to give up the garage for the whole run.
    BOOL moved = FALSE;
    for (int attempt = 0; attempt < 10 && !moved; ++attempt) {
        if (attempt) Sleep(20);
        moved = MoveFileExW(unique_tmp.c_str(), target.canonical_file.c_str(),
                            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
        const DWORD why = GetLastError();
        if (!moved && why != ERROR_SHARING_VIOLATION && why != ERROR_ACCESS_DENIED && why != ERROR_LOCK_VIOLATION) break;
    }
    if (!moved) {
        DeleteFileW(unique_tmp.c_str());
        latch_session_path(target.canonical_file);
        g.read_only = true;
        return false;
    }

    g.disk_tracked = true;
    g.disk_existed = true;
    g.disk_checksum = fnv1a_bytes(wire, written);
    g.disk_size = static_cast<uint32_t>(written);
    return true;
}

bool garage_commit_or_rollback(const wchar_t* prod_path, GarageData& g, const GarageData& prior,
                               bool testing, const wchar_t* test_override_path) {
    if (garage_save_file(prod_path, g, testing, test_override_path)) return true;
    const bool latched = g.read_only;
    g = prior;
    g.read_only = latched || prior.read_only;
    return false;
}

void garage_reconcile(GarageData& g, const DefBank& bank, int level_room_count) {
    const int room_cap = (level_room_count > 0 && level_room_count <= kMaxRoomBound)
                       ? level_room_count : 200;
    for (int b = 0; b < kGarageBays; ++b) {
        OwnedSlot& slot = g.bays[b];
        if (!slot.occupied) continue;

        const VehicleDef* def = bank.find(slot.def_id);
        if (!def) {
            // Preserve unknown mod/future vehicle definitions intact without deleting or deploying them.
            slot.quarantined = true;
            continue;
        }

        bool conflict = false;
        if (def->rarity == Rarity::OneOff) {
            const uint8_t st = one_off_state(g, def->id);
            if (st == 2) {
                conflict = true;
            } else {
                for (int prev = 0; prev < b; ++prev) {
                    if (g.bays[prev].occupied && !g.bays[prev].quarantined &&
                        std::strcmp(g.bays[prev].def_id, def->id) == 0) {
                        conflict = true;
                        break;
                    }
                }
                if (!conflict && st == 0) set_one_off_state(g, def->id, 1);
            }
        }
        if (!can_power_upgrade(*def) &&
            (slot.upgrades.engine > 0 || slot.upgrades.nitrous > 0 || slot.upgrades.armour > 0)) {
            conflict = true;
        }
        if (conflict) {
            slot.quarantined = true;
            g.read_only = true;
            continue;
        }
        slot.quarantined = false;

        // Relocate invalid room/coordinates OR underwater flooded cars safely back to their dry Manor bay.
        const bool bad_pose = (slot.parked_room < 0 || slot.parked_room >= room_cap) ||
                              !std::isfinite(slot.parked_x) || std::fabs(slot.parked_x) > kMaxCoordBound ||
                              !std::isfinite(slot.parked_y) || std::fabs(slot.parked_y) > kMaxCoordBound ||
                              !std::isfinite(slot.parked_z) || std::fabs(slot.parked_z) > kMaxCoordBound ||
                              !std::isfinite(slot.parked_yaw) || std::fabs(slot.parked_yaw) > kMaxYawBound ||
                              (!slot.outside_garage && garage_bay_at(slot.parked_x, slot.parked_z, slot.parked_room) != b) ||
                              (slot.outside_garage && slot.flooded);
        if (bad_pose) {
            slot.outside_garage = false;
            slot.parked_x = kManorBays[b].x_blk * kBlockUnits;
            slot.parked_y = kManorBays[b].y_u;
            slot.parked_z = kManorBays[b].z_blk * kBlockUnits;
            slot.parked_yaw = kManorBays[b].yaw_deg;
            slot.parked_room = kManorBays[b].room;
        }
    }
}

void garage_restore_health(const OwnedSlot& slot, const VehicleDef& def, HealthState& out_h) {
    import_named_health(out_h, def, slot.upgrades, slot.part_norm);
    out_h.dirt = clamp01(slot.dirt);

    if (slot.wrecked) {
        out_h.fire_stage = FireStage::Wrecked;
        out_h.engine_hp = 0.0f;
        out_h.fuel_hp = 0.0f;
        out_h.exploded_once = true;
        out_h.scorch = 1.0f;
        return;
    }

    if (slot.has_aux_health) {
        const float s = armour_hp_scale(slot.upgrades);
        for (int i = 0; i < def.part_count && i < 16; ++i) {
            out_h.part_hp[i] = clamp01(slot.aux_part_norm[i]) * def.parts[i].hp * s;
            if (out_h.part_hp[i] <= 0.0f && def.parts[i].bone > 0 && def.parts[i].bone < 32) {
                if (def.parts[i].detachable ||
                    def.parts[i].kind == PartKind::GlassFront ||
                    def.parts[i].kind == PartKind::GlassRear) {
                    out_h.mesh_bits &= ~(1u << def.parts[i].bone);
                }
                if (def.parts[i].alt_bone > 0 && def.parts[i].alt_bone < 32) {
                    out_h.mesh_bits &= ~(1u << def.parts[i].alt_bone);
                }
            }
        }
        for (int i = 0; i < def.door_count && i < 8; ++i) {
            if (def.doors[i].glass_bone >= 0) {
                out_h.door_glass_hp[i] = clamp01(slot.aux_door_glass_norm[i]) * def.damage.door_glass_hp * s;
                if (out_h.door_glass_hp[i] <= 0.0f && def.doors[i].glass_bone > 0 && def.doors[i].glass_bone < 32) {
                    out_h.mesh_bits &= ~(1u << def.doors[i].glass_bone);
                }
            }
        }
        for (int i = 0; i < def.light_count && i < 6; ++i) {
            out_h.light_hp[i] = clamp01(slot.aux_light_norm[i]) * def.lights[i].hp * s;
            if (out_h.light_hp[i] <= 0.0f && def.lights[i].bone > 0 && def.lights[i].bone < 32) {
                out_h.mesh_bits &= ~(1u << def.lights[i].bone);
            }
        }
    }

    if (slot.flooded && def.caps.has_engine) {
        out_h.fire_stage = FireStage::Flooded;
        out_h.burn_timer = 0.0f;
        out_h.fuel_leaking = false;
    }
}

uint8_t one_off_state(const GarageData& g, const char* def_id) {
    if (!def_id || def_id[0] == '\0') return 0;
    const uint32_t h = fnv1a_cstr(def_id);
    const int n = (std::max)(0, (std::min)(g.one_off_count, kMaxOneOffs));
    for (int i = 0; i < n; ++i) {
        if (fnv1a_cstr(g.one_offs[i].def_id) == h &&
            std::strncmp(g.one_offs[i].def_id, def_id, sizeof(g.one_offs[i].def_id)) == 0) {
            return g.one_offs[i].state;
        }
    }
    return 0;
}

bool set_one_off_state(GarageData& g, const char* def_id, uint8_t state) {
    if (g.read_only) return false;
    if (!def_id || state > 2 || !valid_fixed_ascii(def_id, sizeof(g.one_offs[0].def_id), false))
        return false;
    const uint32_t h = fnv1a_cstr(def_id);
    const int n = (std::max)(0, (std::min)(g.one_off_count, kMaxOneOffs));
    int reusable_unseen = -1;
    for (int i = 0; i < n; ++i) {
        const uint32_t cur_h = fnv1a_cstr(g.one_offs[i].def_id);
        if (cur_h == h && std::strcmp(g.one_offs[i].def_id, def_id) == 0) {
            // Permanent loss (state == 2) is terminal during play (Finding 11).
            if (g.one_offs[i].state == 2 && state != 2) return false;
            g.one_offs[i].state = state;
            return true;
        }
        if (g.one_offs[i].state == 0 && reusable_unseen < 0) reusable_unseen = i;
    }
    if (n < kMaxOneOffs) {
        copy_fixed_str(g.one_offs[n].def_id, sizeof(g.one_offs[n].def_id), def_id);
        g.one_offs[n].state = state;
        g.one_off_count = n + 1;
        return true;
    }
    if (reusable_unseen >= 0) {
        copy_fixed_str(g.one_offs[reusable_unseen].def_id, sizeof(g.one_offs[reusable_unseen].def_id), def_id);
        g.one_offs[reusable_unseen].state = state;
        return true;
    }
    return false;
}

bool one_off_is_world_live(const GarageData& g, const char* def_id) {
    if (!def_id || def_id[0] == '\0') return false;
    const int n = (std::max)(0, (std::min)(g.live_one_off_count, kMaxOneOffs));
    for (int i = 0; i < n; ++i) {
        if (std::strcmp(g.live_one_offs[i], def_id) == 0) return true;
    }
    return false;
}

bool set_one_off_world_live(GarageData& g, const char* def_id, bool live) {
    if (!def_id || !valid_fixed_ascii(def_id, sizeof(g.live_one_offs[0]), false))
        return false;
    int n = (std::max)(0, (std::min)(g.live_one_off_count, kMaxOneOffs));
    for (int i = 0; i < n; ++i) {
        if (std::strcmp(g.live_one_offs[i], def_id) == 0) {
            if (!live) {
                for (int k = i + 1; k < n; ++k) {
                    copy_fixed_str(g.live_one_offs[k - 1], sizeof(g.live_one_offs[0]), g.live_one_offs[k]);
                }
                std::memset(g.live_one_offs[n - 1], 0, sizeof(g.live_one_offs[0]));
                g.live_one_off_count = n - 1;
            }
            return true;
        }
    }
    if (!live) return true;
    if (n >= kMaxOneOffs) return false;
    copy_fixed_str(g.live_one_offs[n], sizeof(g.live_one_offs[0]), def_id);
    g.live_one_off_count = n + 1;
    return true;
}

bool spawn_eligible(const VehicleDef& def, const SpawnDef& sp, const GarageData& g,
                    float borough_hour, bool raining, bool clear_sky,
                    float minutes_since_last_spawn, bool site_occupied) {
    if (site_occupied) return false;
    if (!std::isfinite(borough_hour) || !std::isfinite(minutes_since_last_spawn) ||
        !std::isfinite(sp.hour0) || !std::isfinite(sp.hour1)) {
        return false;
    }
    if (minutes_since_last_spawn < kSpawnCooldownMin) return false;

    if (def.rarity == Rarity::OneOff) {
        if (one_off_state(g, def.id) != 0) return false;
        if (one_off_is_world_live(g, def.id)) return false; // already live/released in world (Finding 10)
        for (int b = 0; b < kGarageBays; ++b) {
            if (g.bays[b].occupied && std::strcmp(g.bays[b].def_id, def.id) == 0)
                return false;
        }
    }

    switch (sp.weather) {
    case 0: break;
    case 1: if (raining) return false; break;
    case 2: if (raining || !clear_sky) return false; break;
    case 3: if (!raining) return false; break;
    default: return false;
    }

    float h = std::fmod(borough_hour, 24.0f);
    if (h < 0.0f) h += 24.0f;

    const float span = sp.hour1 - sp.hour0;
    if (sp.hour0 == sp.hour1 || span >= 24.0f) return true;

    float h0 = std::fmod(sp.hour0, 24.0f);
    if (h0 < 0.0f) h0 += 24.0f;
    float h1 = std::fmod(sp.hour1, 24.0f);
    if (h1 < 0.0f) h1 += 24.0f;
    if (sp.hour0 == 0.0f && sp.hour1 == 24.0f) return true;

    if (h0 < h1) {
        return h >= h0 && h < h1;
    }
    return h >= h0 || h < h1;
}

void theft_begin(TheftState& t, int vehicle_instance, int owner_npc, const VehicleDef& def,
                 bool locked, bool driver_glass_already_broken, float x, float y, float z, EventQueue& ev) {
    t = TheftState{};
    t.vehicle_instance = vehicle_instance;
    t.owner_npc = owner_npc;

    // Pedal / engineless vehicles have no cabin lock, glass pane, or ignition to hot-wire (Finding 17).
    if (!locked || !def.caps.has_engine || def.archetype == Archetype::Pedal) {
        t.window_broken = has_boarding_door_glass(def) && driver_glass_already_broken;
        t.phase = TheftPhase::Complete;
        t.ticks_left = 0;
        return;
    }

    const bool has_glass = has_boarding_door_glass(def);
    t.window_broken = has_glass && driver_glass_already_broken;

    ev.push(VehEvent{VehEventKind::TheftStarted, vehicle_instance, owner_npc, x, y, z, 1.0f});
    if (!has_glass || driver_glass_already_broken) {
        t.phase = TheftPhase::Hotwire;
        t.ticks_left = hotwire_ticks_for(def);
        if (def.alarm) {
            t.alarm_active = true;
            t.alarm_ticks = kAlarmDurationTicks;
            t.alarm_pulse_cd = 0;
        }
    } else {
        t.phase = TheftPhase::SmashWindow;
        t.ticks_left = kSmashWindowTicks;
    }
}

void theft_abort(TheftState& t) {
    if (t.phase == TheftPhase::SmashWindow || t.phase == TheftPhase::Hotwire) {
        t.phase = TheftPhase::Aborted;
    }
    t.ticks_left = 0;
    t.alarm_active = false;
    t.alarm_ticks = 0;
    t.alarm_pulse_cd = 0;
}

void theft_step(TheftState& t, const VehicleDef& def, float x, float y, float z, EventQueue& ev) {
    if (t.phase == TheftPhase::None || t.phase == TheftPhase::Aborted) return;

    if (t.alarm_active) {
        if (t.alarm_pulse_cd <= 0) {
            ev.push(VehEvent{VehEventKind::AlarmPulse, t.vehicle_instance, t.owner_npc, x, y, z, 1.0f});
            t.alarm_pulse_cd = kAlarmPulseTicks;
        }
        --t.alarm_pulse_cd;
        if (t.alarm_ticks > 0) --t.alarm_ticks;
        if (t.alarm_ticks <= 0) {
            t.alarm_active = false;
            t.alarm_pulse_cd = 0;
        }
    }

    if (t.phase == TheftPhase::SmashWindow) {
        if (t.ticks_left > 0) --t.ticks_left;
        if (t.ticks_left <= 0) {
            t.window_broken = has_boarding_door_glass(def);
            t.phase = TheftPhase::Hotwire;
            t.ticks_left = hotwire_ticks_for(def);
            if (def.alarm && !t.alarm_active) {
                t.alarm_active = true;
                t.alarm_ticks = kAlarmDurationTicks;
                t.alarm_pulse_cd = 0;
            }
        }
    } else if (t.phase == TheftPhase::Hotwire) {
        if (t.ticks_left > 0) --t.ticks_left;
        if (t.ticks_left <= 0) {
            t.phase = TheftPhase::Complete;
            t.ticks_left = 0;
            ev.push(VehEvent{VehEventKind::TheftComplete, t.vehicle_instance, t.owner_npc, x, y, z, 1.0f});
        }
    }
}

int garage_find_free_bay(const GarageData& g) {
    for (int b = 0; b < kGarageBays; ++b) {
        if (!g.bays[b].occupied) return b;
    }
    return -1;
}

int garage_bay_at(float x_u, float z_u, int room) {
    if (!std::isfinite(x_u) || !std::isfinite(z_u)) return -1;
    if (room != 77 && room != 81) return -1;
    const float x_blk = x_u / kBlockUnits;
    const float z_blk = z_u / kBlockUnits;
    if (z_blk < 45.30f || z_blk > 48.50f) return -1;

    for (int b = 0; b < kGarageBays; ++b) {
        if (std::fabs(x_blk - kManorBays[b].x_blk) <= 0.875f) {
            const int physical_room = (x_blk < 76.0f) ? 77 : 81;
            if (room != kManorBays[b].room && room != physical_room) return -1;
            return b;
        }
    }
    return -1;
}

bool at_coachworks_bay(float x_u, float z_u, int room) {
    if (!std::isfinite(x_u) || !std::isfinite(z_u)) return false;
    if (room != kCoachworksBay.room) return false;
    const float dx_blk = std::fabs(x_u / kBlockUnits - kCoachworksBay.x_blk);
    const float dz_blk = std::fabs(z_u / kBlockUnits - kCoachworksBay.z_blk);
    return dx_blk <= 2.0f && dz_blk <= 1.75f;
}

bool garage_claim_bay(GarageData& g, int bay, const VehicleDef& def, const OwnedSlot& car_state, const HealthState& h) {
    if (g.read_only) return false;
    if (bay < 0 || bay >= kGarageBays) return false;
    if (g.bays[bay].occupied && g.bays[bay].quarantined) return false;

    // Snapshot incoming slot and definition ID BEFORE any release so self-aliased g.bays[bay] is never wiped (Finding 3).
    const OwnedSlot incoming = car_state;
    char target_def_id[32]{};
    copy_fixed_str(target_def_id, sizeof(target_def_id), def.id);
    if (!valid_fixed_ascii(target_def_id, sizeof(target_def_id), false)) return false;

    // Reject claiming an already wrecked car (Finding 9).
    if (incoming.wrecked || h.fire_stage == FireStage::Wrecked) return false;

    if (def.rarity == Rarity::OneOff) {
        if (one_off_state(g, target_def_id) == 2) return false;
        for (int b = 0; b < kGarageBays; ++b) {
            if (b != bay && g.bays[b].occupied && std::strcmp(g.bays[b].def_id, target_def_id) == 0)
                return false;
        }
    }

    // Stage all bay and one-off changes on a working copy for atomic in-memory commit (Finding 3).
    GarageData staged = g;
    const bool re_parking_same_one_off =
        (def.rarity == Rarity::OneOff) &&
        staged.bays[bay].occupied &&
        (std::strcmp(staged.bays[bay].def_id, target_def_id) == 0);
    const bool prior_insured = re_parking_same_one_off && staged.bays[bay].insured;

    if (staged.bays[bay].occupied && !re_parking_same_one_off) {
        garage_release_bay(staged, bay);
    }

    OwnedSlot slot = incoming;
    slot.occupied = true;
    slot.wrecked = false;
    slot.quarantined = false;
    slot.flooded = (h.fire_stage == FireStage::Flooded) && def.caps.has_engine;
    slot.insured = (def.rarity == Rarity::OneOff) ? (incoming.insured || prior_insured) : false;
    copy_fixed_str(slot.def_id, sizeof(slot.def_id), target_def_id);
    if (!valid_fixed_ascii(slot.livery_id, sizeof(slot.livery_id), true)) {
        std::memset(slot.livery_id, 0, sizeof(slot.livery_id));
    }

    slot.upgrades.engine     = (std::min<uint8_t>)(slot.upgrades.engine, 2);
    slot.upgrades.brakes     = (std::min<uint8_t>)(slot.upgrades.brakes, 2);
    slot.upgrades.tyres      = (std::min<uint8_t>)(slot.upgrades.tyres, 2);
    slot.upgrades.suspension = (std::min<uint8_t>)(slot.upgrades.suspension, 2);
    slot.upgrades.armour     = (std::min<uint8_t>)(slot.upgrades.armour, 2);
    slot.upgrades.nitrous    = (std::min<uint8_t>)(slot.upgrades.nitrous, 1);
    if (!can_power_upgrade(def)) {
        slot.upgrades.engine = 0;
        slot.upgrades.nitrous = 0;
        slot.upgrades.armour = 0;
    }

    export_slot_health(slot, h, def);

    if (!slot.outside_garage ||
        !std::isfinite(slot.parked_x) || std::fabs(slot.parked_x) > kMaxCoordBound ||
        !std::isfinite(slot.parked_y) || std::fabs(slot.parked_y) > kMaxCoordBound ||
        !std::isfinite(slot.parked_z) || std::fabs(slot.parked_z) > kMaxCoordBound ||
        !std::isfinite(slot.parked_yaw) || std::fabs(slot.parked_yaw) > kMaxYawBound ||
        slot.parked_room < 0 || slot.parked_room >= kMaxRoomBound) {
        slot.outside_garage = false;
        slot.parked_x = kManorBays[bay].x_blk * kBlockUnits;
        slot.parked_y = kManorBays[bay].y_u;
        slot.parked_z = kManorBays[bay].z_blk * kBlockUnits;
        slot.parked_yaw = kManorBays[bay].yaw_deg;
        slot.parked_room = kManorBays[bay].room;
    }

    if (def.rarity == Rarity::OneOff) {
        if (!set_one_off_state(staged, target_def_id, 1)) return false;
        set_one_off_world_live(staged, target_def_id, false);
    }

    staged.bays[bay] = slot;
    if (!re_parking_same_one_off) bump_bay_gen(staged, bay);
    g = staged;
    return true;
}

void garage_release_bay(GarageData& g, int bay) {
    if (g.read_only) return;
    if (bay < 0 || bay >= kGarageBays) return;
    if (!g.bays[bay].occupied || g.bays[bay].quarantined) return;

    char old_id[32]{};
    copy_fixed_str(old_id, sizeof(old_id), g.bays[bay].def_id);
    const bool was_wrecked = g.bays[bay].wrecked;

    if (old_id[0] != '\0' && one_off_state(g, old_id) == 1) {
        if (was_wrecked) {
            // Forfeiting a wrecked one-off shell without rebuilding destroys it permanently (Finding 9).
            if (!set_one_off_state(g, old_id, 2)) return;
            set_one_off_world_live(g, old_id, false);
        } else {
            // Releasing an intact one-off returns it unowned (state -> 0) and reserves its live world instance
            // until that unowned car actually despawns (Findings 9 & 10).
            if (!set_one_off_state(g, old_id, 0)) return;
            set_one_off_world_live(g, old_id, true);
        }
    }
    reset_bay_to_spot(g.bays[bay], bay);
    bump_bay_gen(g, bay);
}

void garage_sync_deployed(GarageData& g, int bay, const VehicleDef& def, const HealthState& h,
                          float x, float y, float z, float yaw, int room, bool outside) {
    if (!valid_bay_def_match(g, bay, def)) return;
    if (!std::isfinite(x) || std::fabs(x) > kMaxCoordBound ||
        !std::isfinite(y) || std::fabs(y) > kMaxCoordBound ||
        !std::isfinite(z) || std::fabs(z) > kMaxCoordBound ||
        !std::isfinite(yaw) || std::fabs(yaw) > kMaxYawBound ||
        room < 0 || room >= kMaxRoomBound) {
        return;
    }

    // Route any new wreck through the single idempotent wreck handler so uninsured one-offs
    // always transition cleanly to state = 2 before any save (Finding 9).
    if (h.fire_stage == FireStage::Wrecked) {
        if (!g.bays[bay].wrecked) {
            if (!garage_on_owned_wreck(g, bay, def)) return;
        }
        OwnedSlot& wrecked_slot = g.bays[bay];
        wrecked_slot.outside_garage = outside;
        wrecked_slot.parked_x = x;
        wrecked_slot.parked_y = y;
        wrecked_slot.parked_z = z;
        wrecked_slot.parked_yaw = yaw;
        wrecked_slot.parked_room = room;
        return;
    }

    OwnedSlot& slot = g.bays[bay];
    export_slot_health(slot, h, def);
    slot.flooded = (h.fire_stage == FireStage::Flooded) && def.caps.has_engine;
    slot.outside_garage = outside;
    slot.parked_x = x;
    slot.parked_y = y;
    slot.parked_z = z;
    slot.parked_yaw = yaw;
    slot.parked_room = room;
}

void garage_sync_deployed_gen(GarageData& g, int bay, uint32_t expected_gen, const VehicleDef& def,
                              const HealthState& h, float x, float y, float z, float yaw, int room, bool outside) {
    if (bay < 0 || bay >= kGarageBays || g.bay_generation[bay] != expected_gen) return;
    garage_sync_deployed(g, bay, def, h, x, y, z, yaw, room, outside);
}

int32_t garage_repair_cost(const VehicleDef& def, const HealthState& h, const UpgradeLevels& upg) {
    if (h.fire_stage == FireStage::Wrecked) return 0;
    const float ratio = clamp01(overall_damage_ratio(h, def, upg));
    const bool flooded = (h.fire_stage == FireStage::Flooded) && def.caps.has_engine;
    if (ratio <= 1e-4f && !flooded) return 0;

    int32_t cost = 0;
    if (ratio > 1e-4f) {
        cost = 1000 + static_cast<int32_t>(std::lround(ratio * 17000.0f));
    }
    if (flooded) {
        cost = (std::min<int32_t>)(18000, (std::max<int32_t>)(kFloodDrainPence, cost + kFloodDrainPence));
    }
    return cost;
}

bool garage_apply_repair(GarageData& g, int bay, const VehicleDef& def, HealthState& h) {
    if (!valid_bay_def_match(g, bay, def)) return false;
    OwnedSlot& slot = g.bays[bay];
    if (slot.wrecked || h.fire_stage == FireStage::Wrecked) return false;

    const int32_t cost = garage_repair_cost(def, h, slot.upgrades);
    if (cost <= 0 || g.pence < cost) return false;

    // Preserve accumulated dirt in both live HealthState AND saved OwnedSlot (Finding 16).
    const float kept_dirt = clamp01((std::max)(h.dirt, slot.dirt));
    g.pence -= cost;
    repair_full(h, def, slot.upgrades);
    h.fire_stage = FireStage::Clean;
    h.dirt = kept_dirt;
    slot.flooded = false;
    export_slot_health(slot, h, def);
    slot.dirt = kept_dirt;
    return true;
}

bool garage_apply_wash(GarageData& g, int bay, HealthState& h) {
    if (g.read_only) return false;
    if (bay < 0 || bay >= kGarageBays) return false;
    OwnedSlot& slot = g.bays[bay];
    if (!slot.occupied || slot.wrecked || slot.quarantined) return false;
    // Reject charging GBP 15 on an already clean car (Finding 16).
    if (h.dirt <= 1e-4f && slot.dirt <= 1e-4f) return false;
    if (g.pence < kWashPence) return false;

    g.pence -= kWashPence;
    h.dirt = 0.0f;
    slot.dirt = 0.0f;
    return true;
}

int32_t garage_upgrade_cost(UpgradeSlot slot, const UpgradeLevels& cur) {
    switch (slot) {
    case UpgradeSlot::Engine:
        return cur.engine == 0 ? 22000 : (cur.engine == 1 ? 48000 : 0);
    case UpgradeSlot::Brakes:
        return cur.brakes == 0 ? 15000 : (cur.brakes == 1 ? 34000 : 0);
    case UpgradeSlot::TyresSport:
        return cur.tyres == 1 ? 0 : 16000;
    case UpgradeSlot::TyresOffroad:
        return cur.tyres == 2 ? 0 : 32000;
    case UpgradeSlot::SuspensionSport:
        return cur.suspension == 1 ? 0 : 18000;
    case UpgradeSlot::SuspensionRally:
        return cur.suspension == 2 ? 0 : 36000;
    case UpgradeSlot::Armour:
        return cur.armour == 0 ? 24000 : (cur.armour == 1 ? 52000 : 0);
    case UpgradeSlot::Nitrous:
        return cur.nitrous == 0 ? 45000 : 0;
    default:
        return 0;
    }
}

bool garage_apply_upgrade(GarageData& g, int bay, const VehicleDef& def, UpgradeSlot slot, HealthState& h) {
    if (!valid_bay_def_match(g, bay, def)) return false;
    OwnedSlot& car = g.bays[bay];
    if (car.wrecked) return false;

    if (!can_power_upgrade(def) &&
        (slot == UpgradeSlot::Engine || slot == UpgradeSlot::Nitrous || slot == UpgradeSlot::Armour)) {
        return false;
    }

    const int32_t cost = garage_upgrade_cost(slot, car.upgrades);
    if (cost <= 0 || g.pence < cost) return false;

    const UpgradeLevels prev = car.upgrades;
    switch (slot) {
    case UpgradeSlot::Engine:          ++car.upgrades.engine; break;
    case UpgradeSlot::Brakes:          ++car.upgrades.brakes; break;
    case UpgradeSlot::TyresSport:      car.upgrades.tyres = 1; break;
    case UpgradeSlot::TyresOffroad:    car.upgrades.tyres = 2; break;
    case UpgradeSlot::SuspensionSport: car.upgrades.suspension = 1; break;
    case UpgradeSlot::SuspensionRally: car.upgrades.suspension = 2; break;
    case UpgradeSlot::Armour:
        ++car.upgrades.armour;
        rescale_for_armour(h, prev, car.upgrades);
        export_slot_health(car, h, def);
        break;
    case UpgradeSlot::Nitrous:         car.upgrades.nitrous = 1; break;
    default: return false;
    }

    g.pence -= cost;
    return true;
}

bool garage_apply_paint(GarageData& g, int bay, const uint8_t rgb[3], const char* livery_id, bool show_extra, int32_t cost_pence) {
    if (g.read_only) return false;
    if (bay < 0 || bay >= kGarageBays || !rgb || cost_pence < 0) return false;
    OwnedSlot& car = g.bays[bay];
    if (!car.occupied || car.wrecked || car.quarantined) return false;

    // Snapshot potentially self-aliased rgb / livery_id inputs BEFORE mutating car (Finding 15).
    const uint8_t rgb_copy[3] = {rgb[0], rgb[1], rgb[2]};
    char liv_copy[24]{};
    if (livery_id) {
        if (!valid_fixed_ascii(livery_id, sizeof(liv_copy), true)) return false;
        copy_fixed_str(liv_copy, sizeof(liv_copy), livery_id);
    }
    if (g.pence < cost_pence) return false;

    g.pence -= cost_pence;
    car.paint[0] = rgb_copy[0];
    car.paint[1] = rgb_copy[1];
    car.paint[2] = rgb_copy[2];
    if (liv_copy[0] == '\0') {
        car.has_roof_paint = false;
        car.roof_paint[0] = rgb_copy[0];
        car.roof_paint[1] = rgb_copy[1];
        car.roof_paint[2] = rgb_copy[2];
    }
    copy_fixed_str(car.livery_id, sizeof(car.livery_id), liv_copy);
    car.show_extra = show_extra;
    return true;
}

bool garage_apply_livery(GarageData& g, int bay, const VehicleDef& def, const char* livery_id, int32_t cost_pence) {
    if (!valid_bay_def_match(g, bay, def) || !livery_id || cost_pence < 0) return false;
    OwnedSlot& car = g.bays[bay];
    if (car.wrecked) return false;

    char wanted[24]{};
    if (!valid_fixed_ascii(livery_id, sizeof(wanted), false)) return false;
    copy_fixed_str(wanted, sizeof(wanted), livery_id);

    const LiveryDef* found = nullptr;
    for (int i = 0; i < def.livery_count && i < 8; ++i) {
        if (std::strcmp(def.liveries[i].id, wanted) == 0) {
            found = &def.liveries[i];
            break;
        }
    }
    if (!found || g.pence < cost_pence) return false;

    g.pence -= cost_pence;
    copy_fixed_str(car.livery_id, sizeof(car.livery_id), found->id);
    car.paint[0] = found->paint[0];
    car.paint[1] = found->paint[1];
    car.paint[2] = found->paint[2];
    car.has_roof_paint = found->has_roof_paint;
    if (found->has_roof_paint) {
        car.roof_paint[0] = found->roof_paint[0];
        car.roof_paint[1] = found->roof_paint[1];
        car.roof_paint[2] = found->roof_paint[2];
    } else {
        car.roof_paint[0] = found->paint[0];
        car.roof_paint[1] = found->paint[1];
        car.roof_paint[2] = found->paint[2];
    }
    car.show_extra = found->show_extra;
    return true;
}

bool garage_tow_flooded(GarageData& g, int bay, const VehicleDef& def, HealthState& h, int32_t tow_pence) {
    if (!valid_bay_def_match(g, bay, def) || tow_pence < 0) return false;
    OwnedSlot& car = g.bays[bay];
    if (car.wrecked || h.fire_stage == FireStage::Wrecked) return false;
    if (!car.flooded && h.fire_stage != FireStage::Flooded) return false;
    if (g.pence < tow_pence) return false;

    g.pence -= tow_pence;
    car.flooded = false;
    car.outside_garage = false;
    car.parked_x = kManorBays[bay].x_blk * kBlockUnits;
    car.parked_y = kManorBays[bay].y_u;
    car.parked_z = kManorBays[bay].z_blk * kBlockUnits;
    car.parked_yaw = kManorBays[bay].yaw_deg;
    car.parked_room = kManorBays[bay].room;

    if (h.fire_stage == FireStage::Flooded) {
        h.fire_stage = FireStage::Clean;
    }
    export_slot_health(car, h, def);
    return true;
}

bool garage_heirloom(GarageData& g, const VehicleDef& def, int want, const uint8_t paint[3]) {
    if (g.read_only || def.rarity != Rarity::OneOff || one_off_state(g, def.id) != 0 || one_off_is_world_live(g, def.id)) return false;
    for (const OwnedSlot& s : g.bays) if (s.occupied && !std::strcmp(s.def_id, def.id)) return false;
    for (int i = -1; i < kGarageBays; ++i) {
        const int bay = i < 0 ? want : i;
        if (bay < 0 || bay >= kGarageBays || g.bays[bay].occupied) continue;
        if (!set_one_off_state(g, def.id, 1)) return false;
        OwnedSlot& slot = g.bays[bay];
        reset_bay_to_spot(slot, bay);
        slot.occupied = true;
        slot.insured = true;
        copy_fixed_str(slot.def_id, sizeof(slot.def_id), def.id);
        std::memcpy(slot.paint, paint, 3);
        bump_bay_gen(g, bay);
        return true;
    }
    return false;
}

bool garage_buy_one_off_cover(GarageData& g, int bay, const VehicleDef& def) {
    if (!valid_bay_def_match(g, bay, def)) return false;
    OwnedSlot& car = g.bays[bay];
    if (car.wrecked || car.insured) return false;
    if (def.rarity != Rarity::OneOff) return false;
    if (g.pence < kOneOffCoverPence) return false;

    g.pence -= kOneOffCoverPence;
    car.insured = true;
    return true;
}

bool garage_on_owned_wreck_gen(GarageData& g, int bay, uint32_t expected_gen, const VehicleDef& def,
                               bool* out_permanent_loss) {
    if (out_permanent_loss) *out_permanent_loss = false;
    if (!valid_bay_def_match(g, bay, def)) return false;
    if (expected_gen != 0u && g.bay_generation[bay] != expected_gen) return false;

    OwnedSlot& car = g.bays[bay];
    if (def.rarity == Rarity::OneOff && !car.insured) {
        char id_copy[32]{};
        copy_fixed_str(id_copy, sizeof(id_copy), def.id);
        if (!set_one_off_state(g, id_copy, 2)) return false; // verify state update BEFORE clearing bay (Finding 9)
        set_one_off_world_live(g, id_copy, false);
        reset_bay_to_spot(car, bay);
        bump_bay_gen(g, bay);
        if (out_permanent_loss) *out_permanent_loss = true;
        return false;
    }

    car.wrecked = true;
    car.flooded = false;
    for (int p = 0; p < 32; ++p) car.part_norm[p] = 0.0f;
    reset_aux_norms(car, 0.0f);
    car.has_aux_health = true;
    return true;
}

bool garage_on_owned_wreck(GarageData& g, int bay, const VehicleDef& def) {
    return garage_on_owned_wreck_gen(g, bay, 0u, def, nullptr);
}

bool garage_recover_wreck(GarageData& g, int bay, const VehicleDef& def, HealthState& h) {
    if (!valid_bay_def_match(g, bay, def)) return false;
    OwnedSlot& car = g.bays[bay];
    if (!car.wrecked) return false;

    int32_t cost = kRebuildPence;
    if (def.rarity == Rarity::OneOff) {
        if (!car.insured || one_off_state(g, def.id) == 2) return false;
        cost = kOneOffRebuildPence;
    }
    if (g.pence < cost) return false;

    g.pence -= cost;
    car.wrecked = false;
    car.flooded = false;
    car.outside_garage = false;
    car.dirt = 0.0f;
    car.parked_x = kManorBays[bay].x_blk * kBlockUnits;
    car.parked_y = kManorBays[bay].y_u;
    car.parked_z = kManorBays[bay].z_blk * kBlockUnits;
    car.parked_yaw = kManorBays[bay].yaw_deg;
    car.parked_room = kManorBays[bay].room;

    repair_full(h, def, car.upgrades);
    h.fire_stage = FireStage::Clean;
    h.dirt = 0.0f;
    export_slot_health(car, h, def);
    return true;
}

int built_in_activities(const ActivityDef** out_list) {
    constexpr int n = static_cast<int>(sizeof(kBuiltInActivities) / sizeof(kBuiltInActivities[0]));
    // Whoever has made the vehicles slower (vehicle_speed in trr.ini) gets the time for it; who has made them faster, nothing taken off.
    static ActivityDef list[n];
    static float made_for = 0.0f;
    const float share = (std::min)(1.0f, speeds::chosen().load());
    if (made_for != share) {
        for (int i = 0; i < n; ++i) {
            list[i] = kBuiltInActivities[i];
            for (int* t : {&list[i].bronze_ticks, &list[i].silver_ticks, &list[i].gold_ticks}) *t = static_cast<int>(static_cast<float>(*t) / share);
        }
        made_for = share;
    }
    if (out_list) *out_list = list;
    return n;
}

void activity_start(ActivityState& a, const ActivityDef& def, float current_damage_ratio) {
    a = ActivityState{};
    if (!validate_activity_def(def)) return;

    a.kind = def.kind;
    a.def_id = def.id;
    a.next_cp = 0;
    a.elapsed_ticks = 0;
    a.limit_ticks = def.bronze_ticks > 0 ? def.bronze_ticks
                  : (def.silver_ticks > 0 ? def.silver_ticks : def.gold_ticks);
    a.start_damage = clamp01(current_damage_ratio);
    a.bound_def = def;
    a.active = true;
}

void activity_start_for_vehicle(ActivityState& a, const ActivityDef& def, float current_damage_ratio,
                                int vehicle_instance, const VehicleDef& car_def) {
    a = ActivityState{};
    if (vehicle_instance < 0 || car_def.id[0] == '\0') return;
    if (def.kind == ActivityKind::TaxiFare && std::strcmp(car_def.id, "wendover_taxi") != 0)
        return;
    activity_start(a, def, current_damage_ratio);
    if (!a.active) return;
    a.bound_vehicle_instance = vehicle_instance;
    copy_fixed_str(a.bound_vehicle_def_id, sizeof(a.bound_vehicle_def_id), car_def.id);
}

void activity_cancel(ActivityState& a) {
    a = ActivityState{};
}

bool activity_tick(ActivityState& a, const ActivityDef& def, float car_x_u, float car_y_u, float car_z_u,
                   int vehicle_instance, float current_damage_ratio, GarageData& g,
                   int32_t* out_payout, uint8_t* out_medal, EventQueue& ev) {
    if (out_payout) *out_payout = 0;
    if (out_medal) *out_medal = 0;
    if (g.read_only) return false;
    if (!a.active || a.kind == ActivityKind::None) return false;

    // Verify caller supplies the exact immutable definition bound at activity_start (Finding 14).
    if (!validate_activity_def(a.bound_def) || !activity_defs_match(def, a.bound_def))
        return false;
    if (a.bound_vehicle_instance >= 0 && vehicle_instance >= 0 && vehicle_instance != a.bound_vehicle_instance)
        return false;
    if (!std::isfinite(car_x_u) || !std::isfinite(car_y_u) || !std::isfinite(car_z_u))
        return false;

    const ActivityDef& bound = a.bound_def;
    ++a.elapsed_ticks;
    if (a.limit_ticks > 0 && a.elapsed_ticks > a.limit_ticks) {
        a.active = false;
        return false;
    }

    if (a.next_cp < 0 || a.next_cp >= bound.checkpoint_count) {
        a.active = false;
        return false;
    }

    const Checkpoint& cp = bound.points[a.next_cp];
    const float dx = (car_x_u / kBlockUnits) - cp.x_blk;
    const float dz = (car_z_u / kBlockUnits) - cp.z_blk;
    const float r = cp.radius_blk > 0.0f ? cp.radius_blk : 1.0f;
    if (dx * dx + dz * dz > r * r) return false;

    ++a.next_cp;
    if (a.next_cp < bound.checkpoint_count) return false;

    a.active = false;

    uint8_t medal = 0;
    int32_t base_pence = 0;
    if (bound.gold_ticks > 0 && a.elapsed_ticks <= bound.gold_ticks) {
        medal = 3;
        base_pence = bound.gold_pence;
    } else if (bound.silver_ticks > 0 && a.elapsed_ticks <= bound.silver_ticks) {
        medal = 2;
        base_pence = bound.silver_pence;
    } else if (bound.bronze_ticks <= 0 || a.elapsed_ticks <= bound.bronze_ticks) {
        medal = 1;
        base_pence = bound.bronze_pence;
    } else {
        return false;
    }

    const int ev_inst = (vehicle_instance >= 0) ? vehicle_instance : a.bound_vehicle_instance;
    int32_t payout = 0;
    if (a.kind == ActivityKind::TimeTrial) {
        const int idx = bound.id;
        if (idx < 0 || idx >= kMaxTrials) return false;
        // Pay 40% repeat purse + 60% of any improvement over previous best medal purse (Finding 20).
        const uint8_t prev_medal = g.trial_medals[idx];
        const int32_t prev_best_purse = purse_for_medal(bound, prev_medal);
        const int32_t repeat_part = static_cast<int32_t>(std::lround(static_cast<double>(base_pence) * 0.40));
        const int32_t improvement = (std::max<int32_t>)(0, base_pence - prev_best_purse);
        const int32_t improve_part = static_cast<int32_t>(std::lround(static_cast<double>(improvement) * 0.60));
        payout = repeat_part + improve_part;

        if (medal > g.trial_medals[idx]) g.trial_medals[idx] = medal;
        if (g.best_trial_ticks[idx] <= 0 || a.elapsed_ticks < g.best_trial_ticks[idx])
            g.best_trial_ticks[idx] = a.elapsed_ticks;
        ev.push(VehEvent{VehEventKind::TrialComplete, ev_inst, -1, car_x_u, car_y_u, car_z_u, static_cast<float>(medal)});
    } else if (a.kind == ActivityKind::Courier) {
        const float cur_dmg = std::isfinite(current_damage_ratio) ? clamp01(current_damage_ratio) : 1.0f;
        // Compare in double precision with 1-ULP float tolerance at equality (Finding 18).
        const bool intact = (static_cast<double>(cur_dmg) + 1e-7 < static_cast<double>(a.start_damage) + 0.05);
        payout = intact
               ? (base_pence + static_cast<int32_t>(std::lround(static_cast<double>(base_pence) * 0.40)))
               : base_pence;
        ev.push(VehEvent{VehEventKind::CourierComplete, ev_inst, -1, car_x_u, car_y_u, car_z_u, intact ? 1.4f : 1.0f});
    } else if (a.kind == ActivityKind::TaxiFare) {
        payout = base_pence;
        ev.push(VehEvent{VehEventKind::TaxiFareComplete, ev_inst, -1, car_x_u, car_y_u, car_z_u, static_cast<float>(medal)});
    }

    // Report exact credited delta when capped at kMaxPenceBound (Finding 18).
    int32_t credited = 0;
    if (payout > 0 && g.pence < kMaxPenceBound) {
        const int64_t before = g.pence;
        const int64_t after = (std::min<int64_t>)(before + payout, kMaxPenceBound);
        g.pence = static_cast<int32_t>(after);
        credited = static_cast<int32_t>(after - before);
    }
    if (out_payout) *out_payout = credited;
    if (out_medal) *out_medal = medal;
    return true;
}

bool activity_tick(ActivityState& a, const ActivityDef& def, float car_x_u, float car_z_u,
                   float current_damage_ratio, GarageData& g, int32_t* out_payout,
                   uint8_t* out_medal, EventQueue& ev) {
    const float est_y = estimate_finish_height_u(car_x_u, car_z_u);
    return activity_tick(a, def, car_x_u, est_y, car_z_u, a.bound_vehicle_instance,
                         current_damage_ratio, g, out_payout, out_medal, ev);
}

}} // namespace trmod::veh
