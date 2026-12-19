// [scale] configuration loader and startup capability/disabled-reason logger
// (docs/ENGINE_SCALE.md Section 6.4).
//
// Pure parsing, auto-preset resolution, clamping, and log formatting live in header-only helpers
// with no Win32 dependencies so offline tests can exercise them directly. Runtime loading uses
// trmod::cfg_int / cfg_str and GlobalMemoryStatusEx when compiled with common.h.
#pragma once
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <cwctype>

namespace trmod {
namespace scale {

constexpr int AI_SLOTS_STOCK   = 20;
constexpr int AI_SLOTS_DEFAULT = 64;
constexpr int AI_SLOTS_MAX     = 128;

enum class BudgetPreset : uint8_t { Auto = 0, Low = 1, Mid = 2, High = 3 };
enum class CrowdPreset  : uint8_t { Auto = 0, Low = 1, Medium = 2, High = 3 };

struct ScaleConfig {
    bool enabled = true;
    BudgetPreset budget_setting = BudgetPreset::Auto;
    BudgetPreset budget = BudgetPreset::Mid;
    CrowdPreset crowd_setting = CrowdPreset::Auto;
    CrowdPreset crowd = CrowdPreset::Medium;
    int detail_dist_setting = 0;  // 0 = auto from budget preset
    int detail_dist = 72;         // resolved detail draw distance in blocks
    int ai_slots_setting = AI_SLOTS_DEFAULT;
    int ai_slots = AI_SLOTS_DEFAULT;  // clamped to [20, 128]
    bool seamless = true;
    uint64_t system_ram_mib = 0;
};

struct ScaleCapabilities {
    bool room_lookup_ok = false;
    const char* room_lookup_reason = "not initialized";
    bool ai_slots_ok = false;
    int ai_slots_capacity = AI_SLOTS_STOCK;
    const char* ai_slots_reason = "not initialized";
};

inline bool ascii_ieq(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *b) {
        if (std::tolower(static_cast<unsigned char>(*a)) !=
            std::tolower(static_cast<unsigned char>(*b))) {
            return false;
        }
        ++a;
        ++b;
    }
    return *a == 0 && *b == 0;
}

inline BudgetPreset parse_budget_str(const char* s) {
    if (!s) return BudgetPreset::Auto;
    while (*s == ' ' || *s == '\t') ++s;
    if (ascii_ieq(s, "low"))  return BudgetPreset::Low;
    if (ascii_ieq(s, "mid") || ascii_ieq(s, "medium")) return BudgetPreset::Mid;
    if (ascii_ieq(s, "high")) return BudgetPreset::High;
    return BudgetPreset::Auto;
}

inline CrowdPreset parse_crowd_str(const char* s) {
    if (!s) return CrowdPreset::Auto;
    while (*s == ' ' || *s == '\t') ++s;
    if (ascii_ieq(s, "low"))  return CrowdPreset::Low;
    if (ascii_ieq(s, "medium") || ascii_ieq(s, "mid")) return CrowdPreset::Medium;
    if (ascii_ieq(s, "high")) return CrowdPreset::High;
    return CrowdPreset::Auto;
}

inline const char* budget_name(BudgetPreset b) {
    switch (b) {
        case BudgetPreset::Low:  return "low";
        case BudgetPreset::Mid:  return "mid";
        case BudgetPreset::High: return "high";
        case BudgetPreset::Auto: return "auto";
    }
    return "mid";
}

inline const char* crowd_name(CrowdPreset c) {
    switch (c) {
        case CrowdPreset::Low:    return "low";
        case CrowdPreset::Medium: return "medium";
        case CrowdPreset::High:   return "high";
        case CrowdPreset::Auto:   return "auto";
    }
    return "medium";
}

inline int clamp_ai_slots(int v) {
    if (v < AI_SLOTS_STOCK) return AI_SLOTS_STOCK;
    if (v > AI_SLOTS_MAX) return AI_SLOTS_MAX;
    return v;
}

// Resolve Auto budget from installed physical RAM (docs/ENGINE_SCALE.md Section 2.3):
//   < 12 GiB -> low, 12..24 GiB -> mid, >= 24 GiB -> high.
inline BudgetPreset resolve_budget(BudgetPreset setting, uint64_t ram_mib) {
    if (setting != BudgetPreset::Auto) return setting;
    if (ram_mib > 0 && ram_mib < 12288ull) return BudgetPreset::Low;
    if (ram_mib >= 24576ull) return BudgetPreset::High;
    return BudgetPreset::Mid;
}

inline CrowdPreset resolve_crowd(CrowdPreset setting, BudgetPreset resolved_budget) {
    if (setting != CrowdPreset::Auto) return setting;
    switch (resolved_budget) {
        case BudgetPreset::Low:  return CrowdPreset::Low;
        case BudgetPreset::High: return CrowdPreset::High;
        case BudgetPreset::Mid:
        case BudgetPreset::Auto:
        default:                 return CrowdPreset::Medium;
    }
}

// Resolve streamed detail draw distance in blocks (0 = auto from budget preset).
inline int resolve_detail_dist(int setting, BudgetPreset resolved_budget) {
    if (setting > 0) {
        if (setting < 16) return 16;
        if (setting > 512) return 512;
        return setting;
    }
    switch (resolved_budget) {
        case BudgetPreset::Low:  return 48;
        case BudgetPreset::High: return 128;
        case BudgetPreset::Mid:
        case BudgetPreset::Auto:
        default:                 return 72;
    }
}

// Populate derived fields on a ScaleConfig from raw ini values and detected RAM.
inline ScaleConfig resolve_scale_config(bool enabled, const char* budget_s, const char* crowd_s,
                                        int detail_dist_s, int ai_slots_s, bool seamless,
                                        uint64_t ram_mib) {
    ScaleConfig c{};
    c.enabled = enabled;
    c.budget_setting = parse_budget_str(budget_s);
    c.budget = resolve_budget(c.budget_setting, ram_mib);
    c.crowd_setting = parse_crowd_str(crowd_s);
    c.crowd = resolve_crowd(c.crowd_setting, c.budget);
    c.detail_dist_setting = detail_dist_s;
    c.detail_dist = resolve_detail_dist(detail_dist_s, c.budget);
    c.ai_slots_setting = ai_slots_s;
    c.ai_slots = clamp_ai_slots(ai_slots_s);
    c.seamless = seamless;
    c.system_ram_mib = ram_mib;
    return c;
}

// Format the mandatory single-line startup capability / disabled-reason summary for trr.log.
inline int format_scale_summary(const ScaleConfig& cfg, const ScaleCapabilities& cap,
                                char* buf, size_t cap_bytes) {
    if (!buf || cap_bytes == 0) return 0;
    if (!cfg.enabled) {
        return std::snprintf(
            buf, cap_bytes,
            "scale: disabled ([scale] enabled=0); keeping stock single-level room lookup and %d AI slots",
            AI_SLOTS_STOCK);
    }
    const unsigned long long ram_gb = (cfg.system_ram_mib + 512ull) / 1024ull;
    int n = std::snprintf(
        buf, cap_bytes,
        "scale: budget=%s (%llu GB RAM), crowd=%s, detail_dist=%d, ai_slots=%d, seamless=%s",
        budget_name(cfg.budget), ram_gb, crowd_name(cfg.crowd), cfg.detail_dist,
        cap.ai_slots_capacity, cfg.seamless ? "on" : "off");
    if (n < 0 || static_cast<size_t>(n) >= cap_bytes) return n < 0 ? 0 : static_cast<int>(cap_bytes - 1);
    auto append = [&](int k) {
        if (k > 0) {
            n += k;
            if (static_cast<size_t>(n) >= cap_bytes) n = static_cast<int>(cap_bytes - 1);
        }
    };
    if (cap.room_lookup_ok) {
        append(std::snprintf(buf + n, cap_bytes - n, "; room_lookup=guarded (0x53CD0/0xB360/0x54080)"));
    } else {
        append(std::snprintf(buf + n, cap_bytes - n, "; room_lookup=off (%s)",
                             cap.room_lookup_reason ? cap.room_lookup_reason : "disabled"));
    }
    if (cap.ai_slots_ok) {
        append(std::snprintf(buf + n, cap_bytes - n, "; extended_ai=active (%d slots, 0x2FED0/0x304D0/0x2250)",
                             cap.ai_slots_capacity));
    } else {
        append(std::snprintf(buf + n, cap_bytes - n, "; extended_ai=off (%s)",
                             cap.ai_slots_reason ? cap.ai_slots_reason : "disabled"));
    }
    return n;
}

// Header-only runtime config singleton so standalone unit tests need no extra .cpp linkage.
struct ScaleRuntimeState {
    bool loaded = false;
    bool quiet_sub_logs = false;
    ScaleConfig cfg{};
    ScaleCapabilities cap{};
};

inline ScaleRuntimeState& scale_state() {
    static ScaleRuntimeState s{};
    return s;
}

inline const ScaleConfig& scale_cfg() { return scale_state().cfg; }

#ifdef WINAPI
// Forward declarations for runtime integration (only referenced if scale_bounds_init() is called).
bool world_lookup_init();
bool ai_scale_init();
int  ai_scale_capacity();

inline uint64_t query_system_ram_mib() {
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        return static_cast<uint64_t>(ms.ullTotalPhys / (1024ull * 1024ull));
    }
    return 0;
}

inline void wide_to_ascii_small(const wchar_t* src, char* dst, size_t cap) {
    if (!dst || cap == 0) return;
    size_t i = 0;
    if (src) {
        for (; src[i] && i + 1 < cap; ++i) {
            dst[i] = (src[i] < 128) ? static_cast<char>(src[i]) : '?';
        }
    }
    dst[i] = '\0';
}

// Read [scale] from trr.ini / trr_test.ini (requires common.h to be included before calling).
inline const ScaleConfig& scale_cfg_load() {
    ScaleRuntimeState& st = scale_state();
    const bool enabled = cfg_int(L"scale", L"enabled", 1) != 0;
    wchar_t wbudget[32] = {};
    wchar_t wcrowd[32] = {};
    cfg_str(L"scale", L"budget", L"auto", wbudget, 32);
    cfg_str(L"scale", L"crowd", L"auto", wcrowd, 32);
    char budget_s[32] = {};
    char crowd_s[32] = {};
    wide_to_ascii_small(wbudget, budget_s, sizeof(budget_s));
    wide_to_ascii_small(wcrowd, crowd_s, sizeof(crowd_s));
    const int detail_dist = cfg_int(L"scale", L"detail_dist", 0);
    const int ai_slots = cfg_int(L"scale", L"ai_slots", AI_SLOTS_DEFAULT);
    const bool seamless = cfg_int(L"scale", L"seamless", 1) != 0;
    st.cfg = resolve_scale_config(enabled, budget_s, crowd_s, detail_dist, ai_slots, seamless,
                                  query_system_ram_mib());
    st.loaded = true;
    return st.cfg;
}

inline const ScaleConfig& scale_cfg_ensure() {
    ScaleRuntimeState& st = scale_state();
    if (!st.loaded) return scale_cfg_load();
    return st.cfg;
}

// One-call entry point for proxy.cpp: loads [scale], installs bounds-checked room lookup and
// extended 64-slot AI hooks (each degrading cleanly on mismatch or config), and logs summary.
inline bool scale_bounds_init() {
    const ScaleConfig& cfg = scale_cfg_load();
    ScaleRuntimeState& st = scale_state();
    ScaleCapabilities& cap = st.cap;
    cap = ScaleCapabilities{};
    if (!cfg.enabled) {
        cap.room_lookup_ok = false;
        cap.room_lookup_reason = "[scale] enabled=0";
        cap.ai_slots_ok = false;
        cap.ai_slots_capacity = AI_SLOTS_STOCK;
        cap.ai_slots_reason = "[scale] enabled=0";
        char line[384];
        format_scale_summary(cfg, cap, line, sizeof(line));
        log("%s", line);
        return false;
    }
    st.quiet_sub_logs = true;
    cap.room_lookup_ok = world_lookup_init();
    cap.ai_slots_ok = ai_scale_init();
    cap.ai_slots_capacity = ai_scale_capacity();
    st.quiet_sub_logs = false;
    char line[384];
    format_scale_summary(cfg, cap, line, sizeof(line));
    log("%s", line);
    return cap.room_lookup_ok || cap.ai_slots_ok;
}
#endif

}  // namespace scale
}  // namespace trmod
