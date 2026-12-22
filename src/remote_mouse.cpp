// Mouse look over a streamed single window: hooks tomb123.exe's GetCursorPos, GetWindowRect and
// SetCursorPos slots (also SetCursor for background tests), filtered by return address into the
// mouse-look function 0x53D0..0x553A (see remote_mouse.h).
#include <intrin.h>

#include <atomic>
#include <mutex>

#include "common.h"
#include "remote_mouse.h"
#include "trg_size.h"

namespace trmod {
namespace {

using GetCursorPosFn = BOOL(WINAPI*)(LPPOINT);
using SetCursorPosFn = BOOL(WINAPI*)(int, int);
using SetCursorFn = HCURSOR(WINAPI*)(HCURSOR);
using GetWindowRectFn = BOOL(WINAPI*)(HWND, LPRECT);

uint8_t* g_exe = nullptr;
bool g_checked = false;
bool g_supported = false;
bool g_hooked = false;
std::mutex g_hook_mx;

GetCursorPosFn g_orig_get_cursor_pos = nullptr;
SetCursorPosFn g_orig_set_cursor_pos = nullptr;
GetWindowRectFn g_orig_get_window_rect = nullptr;

std::atomic<bool> g_enabled{false};
std::atomic<bool> g_hooked_atomic{false};
std::atomic<bool> g_matched_call{false};
std::atomic<int> g_edge_rate{50};
std::atomic<uint32_t> g_reset_gen{0};

// Game-thread state (only touched from tomb123.exe 0x53D0..0x553A).
rmouse::HookLogic g_logic;
rmouse::TestPointer g_test_pointer;   // immutable once the callbacks are installed
SetCursorFn g_orig_set_cursor = nullptr;
std::atomic<unsigned> g_reads{0}, g_warps{0}, g_restores{0}, g_hides{0};
LARGE_INTEGER g_qpc_freq{};
LARGE_INTEGER g_qpc_prev{};
bool g_qpc_have = false;

// Overlay-thread state (only touched from remote_mouse_tick()).
rmouse::UnreachedWatch g_watch;
ULONGLONG g_watch_last_ms = 0;

bool write_iat(void** slot, void* value) {
    DWORD old = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old)) return false;
    InterlockedExchangePointer(slot, value);
    VirtualProtect(slot, sizeof(void*), old, &old);
    return true;
}

double frame_dt_ms() {
    if (!g_qpc_freq.QuadPart) QueryPerformanceFrequency(&g_qpc_freq);
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    if (!g_qpc_have || !g_qpc_freq.QuadPart) {
        g_qpc_prev = now;
        g_qpc_have = true;
        return 0.0;
    }
    const double dt = static_cast<double>(now.QuadPart - g_qpc_prev.QuadPart) * 1000.0 / g_qpc_freq.QuadPart;
    g_qpc_prev = now;
    return dt > 0.0 ? dt : 0.0;
}

BOOL WINAPI hook_get_cursor_pos(LPPOINT pt) {
    if (!pt || rmouse::classify_return(_ReturnAddress(), g_exe) != rmouse::CallSite::GetCursorPos)
        return g_orig_get_cursor_pos(pt);

    g_matched_call.store(true, std::memory_order_relaxed);
    if (g_test_pointer.active()) {
        const auto centre = g_test_pointer.position();
        *pt = {centre.x, centre.y};
        g_reads.fetch_add(1, std::memory_order_relaxed);
        return TRUE;
    }
    const bool enabled = g_enabled.load(std::memory_order_acquire);
    const uint32_t gen = g_reset_gen.load(std::memory_order_acquire);
    bool gen_changed = false;
    const bool want = g_logic.wants_cursor_intercept(enabled, gen, &gen_changed);
    if (gen_changed) g_qpc_have = false;
    if (!want) return g_orig_get_cursor_pos(pt);

    POINT real_pos{};
    if (!g_orig_get_cursor_pos(&real_pos)) return FALSE;

    HWND hwnd = nullptr;
    int32_t was_looking = 0;
    __try {
        hwnd = *reinterpret_cast<HWND*>(g_exe + rmouse::RVA_HWND);
        was_looking = *reinterpret_cast<int32_t*>(g_exe + rmouse::RVA_WAS_LOOKING);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_enabled.store(false, std::memory_order_release);
        g_logic.state.reset();
        g_logic.on_fallback();
        log("remote mouse: access violation reading game state; disabling");
        *pt = real_pos;
        return TRUE;
    }

    RECT wr{};
    if (!hwnd || !g_orig_get_window_rect(hwnd, &wr)) {
        g_logic.on_fallback();
        if (!enabled) g_logic.state.reset();
        *pt = real_pos;
        return TRUE;
    }

    RECT cr{};
    POINT origin{0, 0};
    const bool have_client = GetClientRect(hwnd, &cr) && ClientToScreen(hwnd, &origin);
    const rmouse::Rect client = have_client
        ? rmouse::Rect{origin.x + cr.left, origin.y + cr.top, origin.x + cr.right, origin.y + cr.bottom}
        : rmouse::Rect{wr.left, wr.top, wr.right, wr.bottom};
    const rmouse::Rect win{wr.left, wr.top, wr.right, wr.bottom};

    const double dt_ms = enabled ? frame_dt_ms() : 0.0;
    const bool overlay_open = menu_is_open() || wheel_is_open() || map_is_open();
    const rmouse::Point reported =
        g_logic.on_get_cursor_pos(enabled, was_looking != 0, rmouse::Point{real_pos.x, real_pos.y}, client, win, dt_ms,
                                  g_edge_rate.load(std::memory_order_relaxed), overlay_open);
    pt->x = reported.x;
    pt->y = reported.y;
    return TRUE;
}

BOOL WINAPI hook_get_window_rect(HWND hwnd, LPRECT r) {
    if (r && rmouse::classify_return(_ReturnAddress(), g_exe) == rmouse::CallSite::GetWindowRect) {
        g_matched_call.store(true, std::memory_order_relaxed);
        if (g_test_pointer.active()) {
            const auto& win = g_test_pointer.window;
            *r = {win.left, win.top, win.right, win.bottom};
            return TRUE;
        }
        rmouse::Rect cached{};
        if (g_logic.on_get_window_rect(&cached)) {
            r->left = cached.left;
            r->top = cached.top;
            r->right = cached.right;
            r->bottom = cached.bottom;
            return TRUE;
        }
    }
    return g_orig_get_window_rect(hwnd, r);
}

HCURSOR WINAPI test_set_cursor(HCURSOR cursor) {
    if (!cursor && g_test_pointer.suppress(rmouse::classify_return(_ReturnAddress(), g_exe))) {
        g_hides.fetch_add(1, std::memory_order_relaxed);
        return GetCursor();
    }
    return g_orig_set_cursor(cursor);
}

BOOL WINAPI hook_set_cursor_pos(int x, int y) {
    const rmouse::CallSite site = rmouse::classify_return(_ReturnAddress(), g_exe);
    if (g_test_pointer.suppress(site)) {
        auto& count = site == rmouse::CallSite::SetCursorPosWarp ? g_warps : g_restores;
        count.fetch_add(1, std::memory_order_relaxed);
        return TRUE;
    }
    if (site == rmouse::CallSite::SetCursorPosWarp) {
        g_matched_call.store(true, std::memory_order_relaxed);
        if (g_logic.on_set_cursor_warp()) return TRUE;
        return g_orig_set_cursor_pos(x, y);
    }
    if (site == rmouse::CallSite::SetCursorPosRestore) {
        g_matched_call.store(true, std::memory_order_relaxed);
        g_logic.on_set_cursor_restore();
        g_qpc_have = false;
        return g_orig_set_cursor_pos(x, y);
    }
    return g_orig_set_cursor_pos(x, y);
}

bool check_exe() {
    if (g_checked) return g_supported;
    g_checked = true;
    uint8_t* const exe = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    if (!exe) return false;
    auto* const dos = reinterpret_cast<IMAGE_DOS_HEADER*>(exe);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    auto* const nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(exe + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->FileHeader.TimeDateStamp != trg::EXE_TIMESTAMP ||
        nt->OptionalHeader.SizeOfImage != trg::EXE_IMAGE_SIZE) {
        log("remote mouse: the game's exe is not the supported build (time stamp %08lX, size %lX); left alone",
            nt->FileHeader.TimeDateStamp, nt->OptionalHeader.SizeOfImage);
        return false;
    }
    if (!rmouse::verify_bytes(exe)) {
        log("remote mouse: mouse-look bytes in tomb123.exe differ; left alone");
        return false;
    }
    void* const p_get = *reinterpret_cast<void**>(exe + rmouse::RVA_IAT_GET_CURSOR_POS);
    void* const p_set = *reinterpret_cast<void**>(exe + rmouse::RVA_IAT_SET_CURSOR_POS);
    void* const p_rect = *reinterpret_cast<void**>(exe + rmouse::RVA_IAT_GET_WINDOW_RECT);
    if (!p_get || !p_set || !p_rect) {
        log("remote mouse: expected IAT slots are empty; left alone");
        return false;
    }
    g_exe = exe;
    g_supported = true;
    return true;
}

bool ensure_hooked() {
    std::lock_guard<std::mutex> lk(g_hook_mx);
    if (g_hooked) return true;
    if (!check_exe()) return false;

    // The host exe's IAT outlives any FreeLibrary of this DLL: pin the module before installing hooks.
    HMODULE pinned = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                            reinterpret_cast<LPCWSTR>(&hook_get_cursor_pos), &pinned)) {
        log("remote mouse: could not pin module (%lu); left alone", GetLastError());
        return false;
    }

    void** const s_get = reinterpret_cast<void**>(g_exe + rmouse::RVA_IAT_GET_CURSOR_POS);
    void** const s_set = reinterpret_cast<void**>(g_exe + rmouse::RVA_IAT_SET_CURSOR_POS);
    void** const s_rect = reinterpret_cast<void**>(g_exe + rmouse::RVA_IAT_GET_WINDOW_RECT);

    // Save originals while g_enabled is still false so any concurrent call on the game thread passes through.
    g_orig_get_cursor_pos = reinterpret_cast<GetCursorPosFn>(*s_get);
    g_orig_set_cursor_pos = reinterpret_cast<SetCursorPosFn>(*s_set);
    g_orig_get_window_rect = reinterpret_cast<GetWindowRectFn>(*s_rect);

    if (!write_iat(s_get, reinterpret_cast<void*>(&hook_get_cursor_pos))) {
        log("remote mouse: IAT slot GetCursorPos not writable (%lu); left alone", GetLastError());
        return false;
    }
    if (!write_iat(s_rect, reinterpret_cast<void*>(&hook_get_window_rect))) {
        write_iat(s_get, reinterpret_cast<void*>(g_orig_get_cursor_pos));
        log("remote mouse: IAT slot GetWindowRect not writable (%lu); left alone", GetLastError());
        return false;
    }
    if (!write_iat(s_set, reinterpret_cast<void*>(&hook_set_cursor_pos))) {
        write_iat(s_rect, reinterpret_cast<void*>(g_orig_get_window_rect));
        write_iat(s_get, reinterpret_cast<void*>(g_orig_get_cursor_pos));
        log("remote mouse: IAT slot SetCursorPos not writable (%lu); left alone", GetLastError());
        return false;
    }
    if (g_test_pointer.active()) {
        auto** s_cursor = reinterpret_cast<void**>(g_exe + rmouse::RVA_IAT_SET_CURSOR);
        g_orig_set_cursor = reinterpret_cast<SetCursorFn>(*s_cursor);
        if (!g_orig_set_cursor || !write_iat(s_cursor, reinterpret_cast<void*>(&test_set_cursor))) {
            write_iat(s_set, reinterpret_cast<void*>(g_orig_set_cursor_pos));
            write_iat(s_rect, reinterpret_cast<void*>(g_orig_get_window_rect));
            write_iat(s_get, reinterpret_cast<void*>(g_orig_get_cursor_pos));
            log("testctl: could not isolate the mouse-look hide call");
            return false;
        }
    }
    g_hooked = true;
    g_hooked_atomic.store(true, std::memory_order_release);
    log("remote mouse: hooked tomb123.exe IAT (GetCursorPos +0x%X, GetWindowRect +0x%X, SetCursorPos +0x%X) "
        "for mouse-look 0x%X..0x%X (applies to TR1-3)",
        rmouse::RVA_IAT_GET_CURSOR_POS, rmouse::RVA_IAT_GET_WINDOW_RECT, rmouse::RVA_IAT_SET_CURSOR_POS,
        rmouse::RVA_FN_BEGIN, rmouse::RVA_FN_END);
    return true;
}

}  // namespace

bool remote_mouse_isolate(int width, int height) {
    // proxy startup, before the normal camera configuration or any menu thread
    g_test_pointer.window = {0, 0, width, height};
    if (!ensure_hooked()) return false;
    log("testctl: desktop mouse isolated for the test window");
    return true;
}

void remote_mouse_test_status() {
    log("testctl: mouse isolated=%d reads=%u blocked: warp=%u restore=%u hide=%u",
        int(g_test_pointer.active() && g_hooked_atomic.load()), g_reads.load(), g_warps.load(),
        g_restores.load(), g_hides.load());
}

void remote_mouse_init() {
    if (testctl::background_window()) return;
    int edge = cfg_int(L"camera", L"remote_mouse_edge", 50);
    if (edge < 0) edge = 0;
    if (edge > 100) edge = 100;
    g_edge_rate.store(edge, std::memory_order_relaxed);
    const bool want = cfg_int(L"camera", L"remote_mouse", 0) != 0;
    if (want) {
        remote_mouse_set(true);
    } else {
        // Leave tomb123.exe untouched when remote_mouse=0; hooks install on demand if switched on in Customize.
        g_enabled.store(false, std::memory_order_release);
    }
}

bool remote_mouse_on() { return g_enabled.load(std::memory_order_acquire); }

void remote_mouse_set(bool on) {
    if (testctl::background_window()) return;
    if (on) {
        if (!ensure_hooked()) {
            g_enabled.store(false, std::memory_order_release);
            return;
        }
        g_reset_gen.fetch_add(1, std::memory_order_acq_rel);
        g_enabled.store(true, std::memory_order_release);
        log("remote mouse: ON (edge=%d)", g_edge_rate.load(std::memory_order_relaxed));
    } else {
        const bool was = g_enabled.exchange(false, std::memory_order_acq_rel);
        g_reset_gen.fetch_add(1, std::memory_order_acq_rel);
        if (was) log("remote mouse: OFF");
    }
}

void remote_mouse_tick() {
    if (g_watch.warned) return;
    if (g_matched_call.load(std::memory_order_relaxed)) {
        g_watch.on_match();
        return;
    }
    const bool enabled = g_enabled.load(std::memory_order_acquire);
    if (!enabled || !g_hooked_atomic.load(std::memory_order_acquire)) {
        g_watch.reset_timer();
        return;
    }
    const ULONGLONG now = GetTickCount64();
    if (g_watch_last_ms && now - g_watch_last_ms < 200) return;
    g_watch_last_ms = now;

    int32_t was_looking = 0;
    __try {
        was_looking = *reinterpret_cast<const volatile int32_t*>(g_exe + rmouse::RVA_WAS_LOOKING);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    if (g_watch.poll(true, was_looking != 0, now)) {
        bool slot_changed = false;
        __try {
            const void* const cur_get = *reinterpret_cast<void* const*>(g_exe + rmouse::RVA_IAT_GET_CURSOR_POS);
            const void* const cur_rect = *reinterpret_cast<void* const*>(g_exe + rmouse::RVA_IAT_GET_WINDOW_RECT);
            const void* const cur_set = *reinterpret_cast<void* const*>(g_exe + rmouse::RVA_IAT_SET_CURSOR_POS);
            slot_changed = cur_get != reinterpret_cast<void*>(&hook_get_cursor_pos) ||
                           cur_rect != reinterpret_cast<void*>(&hook_get_window_rect) ||
                           cur_set != reinterpret_cast<void*>(&hook_set_cursor_pos);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
        log("remote mouse: mouse look ran for %llu s with no calls from the pinned call sites%s",
            static_cast<unsigned long long>(rmouse::kUnreachedWarnMs / 1000),
            slot_changed ? " (an IAT slot was overwritten by another hook or overlay)"
                         : " (another hook or overlay may be intercepting mouse look)");
    }
}

}  // namespace trmod
