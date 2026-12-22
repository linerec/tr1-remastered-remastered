// Mouse look over a streamed single window (remote_mouse.cpp).
//
// In tomb123.exe (Steam build 25209630), one function (0x53D0..0x553A) reads the cursor each frame while the game
// window has focus ([0x41F1D4]) and mouse look is on ([0x38FBE0]):
//   1. GetCursorPos(&pos) at 0x5422;
//   2. GetWindowRect(hwnd, &r) at 0x5434 (HWND at 0x4193A8) and centre = ((left + right) / 2, (top + bottom) / 2);
//   3. SetCursorPos(centre) at 0x545D and SetCursor(NULL) at 0x5465;
//   4. first frame ([0xC94FB24] == 0): saves pos at 0xC94FB40 and zeroes dx/dy at 0x38FBE4/0x38FBE8;
//   5. later frames: dx = (pos.x - centre.x) * sign_x, dy = (pos.y - centre.y) * sign_y.
// When mouse look ends it restores the saved cursor with SetCursorPos(saved) at 0x54DF.
//
// A streamed single-window remote-desktop client sends absolute host cursor coordinates and ignores the host's
// SetCursorPos warp, so pos - centre stays non-zero and the view spins endlessly. When [camera] remote_mouse = 1:
//   * GetCursorPos (0x5422) reports centre + delta instead of the raw cursor position, and SetCursorPos (0x545D)
//     is skipped so the host cursor is never warped while looking;
//   * the first frame still hands back the real cursor position (so 0xC94FB40 saves it) and ending mouse look
//     still restores it at 0x54DF;
//   * near or outside a client-area edge the cursor cannot move further that way, so a steady turn is added
//     ([camera] remote_mouse_edge, 0..100, 0 = off);
//   * a single-frame jump larger than a third of the client area (stream re-sync) or a window resize is ignored.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace trmod {
namespace rmouse {

// tomb123.exe (Steam build 25209630, PE header pinned by trg::EXE_TIMESTAMP / trg::EXE_IMAGE_SIZE)
constexpr uint32_t RVA_FN_BEGIN = 0x53D0;
constexpr uint32_t RVA_FN_END = 0x553A;
constexpr uint32_t RVA_CALL_GET_CURSOR_POS = 0x5422;      // FF 15 -> IAT 0x66578
constexpr uint32_t RVA_RET_GET_CURSOR_POS = 0x5428;
constexpr uint32_t RVA_CALL_GET_WINDOW_RECT = 0x5434;     // FF 15 -> IAT 0x665A0
constexpr uint32_t RVA_RET_GET_WINDOW_RECT = 0x543A;
constexpr uint32_t RVA_CALL_SET_CURSOR_WARP = 0x545D;     // FF 15 -> IAT 0x66570
constexpr uint32_t RVA_RET_SET_CURSOR_WARP = 0x5463;
constexpr uint32_t RVA_RET_HIDE_CURSOR = 0x546B;  // SetCursor(NULL), covered by k_expect_warp
constexpr uint32_t RVA_CALL_SET_CURSOR_RESTORE = 0x54DF;  // FF 15 -> IAT 0x66570
constexpr uint32_t RVA_RET_SET_CURSOR_RESTORE = 0x54E5;

constexpr uint32_t RVA_HWND = 0x4193A8;
constexpr uint32_t RVA_WAS_LOOKING = 0xC94FB24;
constexpr uint32_t RVA_SAVED_POS = 0xC94FB40;

constexpr uint32_t RVA_IAT_SET_CURSOR = 0x66538;
constexpr uint32_t RVA_IAT_SET_CURSOR_POS = 0x66570;
constexpr uint32_t RVA_IAT_GET_CURSOR_POS = 0x66578;
constexpr uint32_t RVA_IAT_GET_WINDOW_RECT = 0x665A0;

// Bytes verified before touching the IAT:
// 0x5422..0x5439: call [GetCursorPos]; mov rcx, [hwnd]; lea rdx, [rsp+0x28]; call [GetWindowRect]
constexpr uint8_t k_expect_fetch[24] = {
    0xFF, 0x15, 0x50, 0x11, 0x06, 0x00,
    0x48, 0x8B, 0x0D, 0x79, 0x3F, 0x41, 0x00,
    0x48, 0x8D, 0x54, 0x24, 0x28,
    0xFF, 0x15, 0x66, 0x11, 0x06, 0x00,
};
// 0x545D..0x5471: call [SetCursorPos]; xor ecx, ecx; call [SetCursor]; cmp [was_looking], r15d
constexpr uint8_t k_expect_warp[21] = {
    0xFF, 0x15, 0x0D, 0x11, 0x06, 0x00,
    0x33, 0xC9,
    0xFF, 0x15, 0xCD, 0x10, 0x06, 0x00,
    0x44, 0x39, 0x3D, 0xB2, 0xA6, 0x94, 0x0C,
};
// 0x54D1..0x54E4: mov rcx, [saved_pos]; mov rdx, rcx; shr rdx, 0x20; call [SetCursorPos]
constexpr uint8_t k_expect_restore[20] = {
    0x48, 0x8B, 0x0D, 0x68, 0xA6, 0x94, 0x0C,
    0x48, 0x8B, 0xD1,
    0x48, 0xC1, 0xEA, 0x20,
    0xFF, 0x15, 0x8B, 0x10, 0x06, 0x00,
};

inline bool verify_bytes(const uint8_t* exe) {
    return exe &&
           memcmp(exe + RVA_CALL_GET_CURSOR_POS, k_expect_fetch, sizeof(k_expect_fetch)) == 0 &&
           memcmp(exe + RVA_CALL_SET_CURSOR_WARP, k_expect_warp, sizeof(k_expect_warp)) == 0 &&
           memcmp(exe + 0x54D1, k_expect_restore, sizeof(k_expect_restore)) == 0;
}

struct Point {
    int32_t x = 0;
    int32_t y = 0;
};

struct Rect {
    int32_t left = 0;
    int32_t top = 0;
    int32_t right = 0;
    int32_t bottom = 0;
};

constexpr int kEdgeMarginPx = 4;               // cursor within this many pixels of a client edge (or outside)
constexpr double kEdgeArmMs = 300.0;           // delay before edge turning arms if look begins inside the margin
constexpr double kEdgePxPerSecPerUnit = 9.0;   // remote_mouse_edge=50 -> 450 px/s; 100 -> 900 px/s
constexpr double kMaxDtMs = 100.0;             // cap frame time so a pause never spins the view
constexpr uint64_t kUnreachedWarnMs = 3000;    // log once if look runs this long without reaching pinned call sites

// Matches tomb123.exe 0x543A..0x545C (`cdq; sub eax, edx; sar eax, 1`: signed division by 2 toward zero).
inline Point window_centre(const Rect& wr) {
    return Point{(wr.left + wr.right) / 2, (wr.top + wr.bottom) / 2};
}

inline bool near_edge(Point pos, const Rect& client) {
    const int32_t w = client.right - client.left;
    const int32_t h = client.bottom - client.top;
    const bool near_x = w > 2 * kEdgeMarginPx &&
                        (pos.x < client.left + kEdgeMarginPx || pos.x >= client.right - kEdgeMarginPx);
    const bool near_y = h > 2 * kEdgeMarginPx &&
                        (pos.y < client.top + kEdgeMarginPx || pos.y >= client.bottom - kEdgeMarginPx);
    return near_x || near_y;
}

enum class CallSite {
    Other,
    GetCursorPos,
    GetWindowRect,
    SetCursorPosWarp,
    SetCursorPosRestore,
    HideCursor,
};

inline CallSite classify_return(const void* ret_addr, const uint8_t* exe) {
    if (!exe || !ret_addr) return CallSite::Other;
    const auto* const p = static_cast<const uint8_t*>(ret_addr);
    if (p == exe + RVA_RET_GET_CURSOR_POS) return CallSite::GetCursorPos;
    if (p == exe + RVA_RET_GET_WINDOW_RECT) return CallSite::GetWindowRect;
    if (p == exe + RVA_RET_SET_CURSOR_WARP) return CallSite::SetCursorPosWarp;
    if (p == exe + RVA_RET_SET_CURSOR_RESTORE) return CallSite::SetCursorPosRestore;
    if (p == exe + RVA_RET_HIDE_CURSOR) return CallSite::HideCursor;
    return CallSite::Other;
}

// Fixed test coordinates for the two paired mouse-look reads. Never
// sample the physical pointer, even on first look or while the OS resizes
// the window. No real cursor position is saved or restored in this mode.
struct TestPointer {
    Rect window{};
    bool active() const { return window.right > 0 && window.bottom > 0; }
    Point position() const { return window_centre(window); }
    bool suppress(CallSite site) const {
        return active() && (site == CallSite::SetCursorPosWarp ||
                            site == CallSite::SetCursorPosRestore || site == CallSite::HideCursor);
    }
};

struct FrameOut {
    Point reported;       // point handed back from GetCursorPos at 0x5422
    bool suppress_warp;   // true: skip SetCursorPos(centre) at 0x545D
    bool cache_win_rect;  // true: return the same outer rect to GetWindowRect at 0x5434
};

struct State {
    bool active = false;
    bool need_recenter = false;   // warp was suppressed while looking: if switched off mid-look, report centre once
    bool edge_armed = false;      // cursor seen outside the edge margin since look began (or >= kEdgeArmMs of look)
    double look_ms = 0.0;
    Point prev_pos{};
    Rect prev_client{};
    double rem_x = 0.0;
    double rem_y = 0.0;

    void reset_tracking() {
        active = false;
        edge_armed = false;
        look_ms = 0.0;
        prev_pos = Point{};
        prev_client = Rect{};
        rem_x = 0.0;
        rem_y = 0.0;
    }

    void reset() {
        reset_tracking();
        need_recenter = false;
    }

    // Called at GetCursorPos (0x5422) on each mouse-look frame.
    FrameOut step(bool enabled, bool was_looking, Point pos, const Rect& client, const Rect& win,
                  double dt_ms, int edge_rate, bool overlay_open = false) {
        if (!enabled) {
            // Switching off while mouse look runs: the cursor was not warped to centre, so report centre for this
            // one frame (dx = dy = 0) and let SetCursorPos(centre) run so the next frame resumes stock behaviour.
            const bool recenter = need_recenter && was_looking;
            reset();
            if (recenter) return FrameOut{window_centre(win), false, true};
            return FrameOut{pos, false, false};
        }

        const int32_t w = client.right - client.left;
        const int32_t h = client.bottom - client.top;
        const Point centre = window_centre(win);

        if (!was_looking) {
            // First frame of mouse look: pass the real cursor position through so 0x5479 saves the true
            // restore point (the game itself writes dx = dy = 0 on this frame).
            need_recenter = true;
            if (w > 0 && h > 0) {
                active = true;
                prev_pos = pos;
                prev_client = client;
                rem_x = 0.0;
                rem_y = 0.0;
                look_ms = 0.0;
                edge_armed = !overlay_open && !near_edge(pos, client);
            } else {
                reset_tracking();
            }
            return FrameOut{pos, true, true};
        }

        if (w <= 0 || h <= 0) {
            reset_tracking();
            need_recenter = true;
            return FrameOut{centre, true, true};
        }

        if (!active) {
            // Enabled mid-look while was_looking was already 1: seed without producing a jump.
            active = true;
            need_recenter = true;
            prev_pos = pos;
            prev_client = client;
            rem_x = 0.0;
            rem_y = 0.0;
            look_ms = 0.0;
            edge_armed = !overlay_open && !near_edge(pos, client);
            return FrameOut{centre, true, true};
        }

        need_recenter = true;
        const int32_t prev_w = prev_client.right - prev_client.left;
        const int32_t prev_h = prev_client.bottom - prev_client.top;
        const bool resized = (w != prev_w) || (h != prev_h);
        const bool moved = (client.left != prev_client.left) || (client.top != prev_client.top);

        int32_t dx = 0;
        int32_t dy = 0;
        bool jumped = false;

        if (resized) {
            // Window size changed: re-anchor on this frame instead of turning on a layout jump.
            rem_x = 0.0;
            rem_y = 0.0;
            jumped = true;
        } else {
            const int32_t dsx = pos.x - prev_pos.x;
            const int32_t dsy = pos.y - prev_pos.y;
            if (moved) {
                // Window moved: in a streamed window the cursor moves with the client rect (client-relative
                // delta is small); locally the cursor may stay put on the desktop (screen delta is small).
                const int32_t drx = (pos.x - client.left) - (prev_pos.x - prev_client.left);
                const int32_t dry = (pos.y - client.top) - (prev_pos.y - prev_client.top);
                const int64_t r2 = static_cast<int64_t>(drx) * drx + static_cast<int64_t>(dry) * dry;
                const int64_t s2 = static_cast<int64_t>(dsx) * dsx + static_cast<int64_t>(dsy) * dsy;
                dx = r2 <= s2 ? drx : dsx;
                dy = r2 <= s2 ? dry : dsy;
            } else {
                dx = dsx;
                dy = dsy;
            }

            // Stream re-sync guard: ignore a single-frame jump larger than a third of the client area.
            const int32_t max_dx = w / 3;
            const int32_t max_dy = h / 3;
            if (std::abs(dx) > max_dx || std::abs(dy) > max_dy) {
                dx = 0;
                dy = 0;
                rem_x = 0.0;
                rem_y = 0.0;
                jumped = true;
            }
        }

        prev_pos = pos;
        prev_client = client;

        // Edge turning: never runs while the TRR menu, weapon wheel or map is open; arms only after the cursor
        // has been seen outside the edge margin since mouse look began (or after ~300 ms of look).
        if (overlay_open) {
            edge_armed = !near_edge(pos, client);
            look_ms = 0.0;
            rem_x = 0.0;
            rem_y = 0.0;
        } else {
            if (!near_edge(pos, client)) {
                edge_armed = true;
            } else if (!edge_armed && dt_ms > 0.0) {
                const double dt = dt_ms > kMaxDtMs ? kMaxDtMs : dt_ms;
                look_ms += dt;
                if (look_ms >= kEdgeArmMs) edge_armed = true;
            }

            if (edge_armed && !jumped && edge_rate > 0 && dt_ms > 0.0) {
                const int clamped = edge_rate > 100 ? 100 : edge_rate;
                const double dt = dt_ms > kMaxDtMs ? kMaxDtMs : dt_ms;
                const double step_px = clamped * kEdgePxPerSecPerUnit * (dt / 1000.0);

                int dir_x = 0;
                if (w > 2 * kEdgeMarginPx) {
                    if (pos.x < client.left + kEdgeMarginPx) dir_x = -1;
                    else if (pos.x >= client.right - kEdgeMarginPx) dir_x = 1;
                }
                if (dir_x != 0 && dir_x * dx >= 0) {
                    if (dir_x * rem_x < 0.0) rem_x = 0.0;
                    rem_x += dir_x * step_px;
                    const int32_t add = static_cast<int32_t>(rem_x);
                    rem_x -= add;
                    dx += add;
                } else {
                    rem_x = 0.0;
                }

                int dir_y = 0;
                if (h > 2 * kEdgeMarginPx) {
                    if (pos.y < client.top + kEdgeMarginPx) dir_y = -1;
                    else if (pos.y >= client.bottom - kEdgeMarginPx) dir_y = 1;
                }
                if (dir_y != 0 && dir_y * dy >= 0) {
                    if (dir_y * rem_y < 0.0) rem_y = 0.0;
                    rem_y += dir_y * step_px;
                    const int32_t add = static_cast<int32_t>(rem_y);
                    rem_y -= add;
                    dy += add;
                } else {
                    rem_y = 0.0;
                }
            } else {
                rem_x = 0.0;
                rem_y = 0.0;
            }
        }

        return FrameOut{Point{centre.x + dx, centre.y + dy}, true, true};
    }

    // Called when mouse look ends (SetCursorPos(saved) at 0x54DF).
    void on_end() { reset(); }
};

// Pure per-call decision state shared by remote_mouse.cpp's IAT hooks and remote_mouse_test.cpp.
struct HookLogic {
    State state;
    uint32_t last_gen = 0;
    bool have_frame_rect = false;
    Rect frame_win_rect{};
    bool suppress_warp = false;

    // True when GetCursorPos at 0x5422 must inspect game state; false in steady-state disabled pass-through.
    bool wants_cursor_intercept(bool enabled, uint32_t gen, bool* gen_changed = nullptr) {
        const bool changed = (gen != last_gen);
        if (gen_changed) *gen_changed = changed;
        if (changed) {
            state.reset_tracking();
            have_frame_rect = false;
            suppress_warp = false;
            last_gen = gen;
        }
        return enabled || state.need_recenter;
    }

    Point on_get_cursor_pos(bool enabled, bool was_looking, Point real_pos, const Rect& client, const Rect& win,
                            double dt_ms, int edge_rate, bool overlay_open) {
        const FrameOut out = state.step(enabled, was_looking, real_pos, client, win, dt_ms, edge_rate, overlay_open);
        frame_win_rect = win;
        have_frame_rect = out.cache_win_rect;
        suppress_warp = out.suppress_warp;
        return out.reported;
    }

    bool on_get_window_rect(Rect* out_win) {
        if (!have_frame_rect) return false;
        have_frame_rect = false;
        if (out_win) *out_win = frame_win_rect;
        return true;
    }

    bool on_set_cursor_warp() {
        if (!suppress_warp) return false;
        suppress_warp = false;
        return true;
    }

    void on_set_cursor_restore() {
        state.on_end();
        have_frame_rect = false;
        suppress_warp = false;
    }

    void on_fallback() {
        have_frame_rect = false;
        suppress_warp = false;
    }
};

// Detects once if mouse look runs for kUnreachedWarnMs with remote_mouse on and zero calls from pinned call sites.
struct UnreachedWatch {
    bool matched = false;
    bool warned = false;
    bool looking_now = false;
    uint64_t look_since_ms = 0;

    void on_match() { matched = true; }

    void reset_timer() {
        looking_now = false;
        look_since_ms = 0;
    }

    bool poll(bool enabled, bool was_looking, uint64_t now_ms) {
        if (matched || warned || !enabled || !was_looking) {
            looking_now = false;
            return false;
        }
        if (!looking_now) {
            looking_now = true;
            look_since_ms = now_ms;
            return false;
        }
        if (now_ms >= look_since_ms && now_ms - look_since_ms >= kUnreachedWarnMs) {
            warned = true;
            return true;
        }
        return false;
    }
};

}  // namespace rmouse
}  // namespace trmod
