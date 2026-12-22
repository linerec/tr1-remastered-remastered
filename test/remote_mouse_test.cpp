// Offline test for remote_mouse.h: drives a faithful model of tomb123.exe's mouse-look function
// (0x53D0..0x553A) through HookLogic and classify_return, checking dx/dy, warp suppression,
// saved-position restore, mid-look on/off transitions, edge arming & overlay suppression,
// moved/resized windows, large jumps, unreached-call-site watch and byte pinning.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "../src/remote_mouse.h"

using namespace trmod::rmouse;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

// Simulates tomb123.exe 0x53D0..0x553A calling GetCursorPos (0x5422), GetWindowRect (0x5434),
// SetCursorPos warp (0x545D) and SetCursorPos restore (0x54DF) through HookLogic.
struct GameSim {
    HookLogic hook;
    bool enabled = false;
    uint32_t gen = 0;
    bool was_looking = false;
    Point saved_pos{0, 0};
    int32_t dx = 0;
    int32_t dy = 0;
    int sign_x = 1;
    int sign_y = 1;
    int warp_calls = 0;
    int restore_calls = 0;
    int intercepted_frames = 0;
    Point last_restore{0, 0};

    void set_enabled(bool on) {
        if (on != enabled) {
            enabled = on;
            ++gen;
        }
    }

    // win_at_rect_call lets a test simulate the window moving between 0x5422 and 0x5434.
    void frame(bool looking, Point& cursor, const Rect& client, const Rect& win, double dt_ms, int edge_rate,
               bool remote_ignores_warp, bool overlay_open = false, const Rect* win_at_rect_call = nullptr) {
        if (looking) {
            Point reported = cursor;
            if (hook.wants_cursor_intercept(enabled, gen)) {
                ++intercepted_frames;
                reported = hook.on_get_cursor_pos(enabled, was_looking, cursor, client, win, dt_ms, edge_rate,
                                                  overlay_open);
            }
            Rect wr = win_at_rect_call ? *win_at_rect_call : win;
            hook.on_get_window_rect(&wr);
            const Point centre = window_centre(wr);
            if (!hook.on_set_cursor_warp()) {
                ++warp_calls;
                if (!remote_ignores_warp) cursor = centre;
            }
            if (!was_looking) {
                saved_pos = reported;
                dx = 0;
                dy = 0;
            } else {
                dx = (reported.x - centre.x) * sign_x;
                dy = (reported.y - centre.y) * sign_y;
            }
            was_looking = true;
        } else {
            if (was_looking) {
                hook.on_set_cursor_restore();
                ++restore_calls;
                last_restore = saved_pos;
                if (!remote_ignores_warp) cursor = saved_pos;
                dx = 0;
                dy = 0;
            }
            was_looking = false;
        }
    }
};

int main() {
    // Window at (100, 50) with border/title bar: outer rect (100, 50, 1396, 809), client (108, 81, 1388, 801) -> 1280x720.
    const Rect win{100, 50, 1396, 809};
    const Rect client{108, 81, 1388, 801};
    const Point centre = window_centre(win);

    printf("1. remote_mouse = 0: stock behaviour unchanged, pure pass-through\n");
    {
        GameSim g;
        Point cur{420, 310};
        g.frame(true, cur, client, win, 16.67, 50, false);
        check(g.intercepted_frames == 0 && g.dx == 0 && g.dy == 0 && g.saved_pos.x == 420 && g.saved_pos.y == 310,
              "first frame passes straight through, saves real cursor and zeroes dx/dy");
        check(g.warp_calls == 1 && cur.x == centre.x && cur.y == centre.y,
              "local PC warps cursor to window centre");
        cur.x += 12;
        cur.y -= 7;
        g.frame(true, cur, client, win, 16.67, 50, false);
        check(g.intercepted_frames == 0 && g.dx == 12 && g.dy == -7 && g.warp_calls == 2,
              "next frame passes straight through, reports delta from centre and warps again");
        g.frame(false, cur, client, win, 16.67, 50, false);
        check(g.restore_calls == 1 && g.last_restore.x == 420 && g.last_restore.y == 310 && g.dx == 0 && g.dy == 0,
              "leaving mouse look restores saved cursor");
    }
    {
        // Confirm the fault with remote_mouse=0 when remote desktop ignores SetCursorPos.
        GameSim g;
        Point cur{centre.x + 80, centre.y - 30};
        g.frame(true, cur, client, win, 16.67, 50, true);
        g.frame(true, cur, client, win, 16.67, 50, true);
        const int32_t d1 = g.dx;
        g.frame(true, cur, client, win, 16.67, 50, true);
        check(d1 == 80 && g.dx == 80 && g.dy == -30, "with remote_mouse=0 and unwarped cursor, view keeps spinning");
    }

    printf("2. remote_mouse = 1: delta mode without warping\n");
    {
        GameSim g;
        g.set_enabled(true);
        Point cur{500, 400};
        g.frame(true, cur, client, win, 16.67, 50, true);
        check(g.dx == 0 && g.dy == 0 && g.warp_calls == 0 && g.saved_pos.x == 500 && g.saved_pos.y == 400,
              "first frame: saves real cursor, zeroes dx/dy, suppresses warp");
        // Cursor sits off-centre without moving: must produce 0, 0.
        g.frame(true, cur, client, win, 16.67, 50, true);
        check(g.dx == 0 && g.dy == 0 && g.warp_calls == 0, "stationary off-centre cursor produces (0, 0)");
        cur.x += 18;
        cur.y -= 9;
        g.frame(true, cur, client, win, 16.67, 50, true);
        check(g.dx == 18 && g.dy == -9 && g.warp_calls == 0, "movement (+18, -9) reported directly without warp");
        cur.x -= 6;
        cur.y += 14;
        g.frame(true, cur, client, win, 16.67, 50, true);
        check(g.dx == -6 && g.dy == 14, "subsequent movement (-6, +14) reported accurately");
        // Window moves between 0x5422 and 0x5434: cached rect keeps reported - centre equal to delta.
        const Rect shifted_win{win.left + 80, win.top + 40, win.right + 80, win.bottom + 40};
        cur.x += 11;
        cur.y -= 4;
        g.frame(true, cur, client, win, 16.67, 50, true, false, &shifted_win);
        check(g.dx == 11 && g.dy == -4, "GetWindowRect hand-off keeps delta exact if window moves mid-frame");
        // Verify game invert signs still work through reported - centre.
        g.sign_x = -1;
        g.sign_y = -1;
        cur.x += 5;
        cur.y -= 3;
        g.frame(true, cur, client, win, 16.67, 50, true);
        check(g.dx == -5 && g.dy == 3, "game invert-X / invert-Y signs apply cleanly");
        g.sign_x = 1;
        g.sign_y = 1;
        // Leaving mouse look restores saved cursor and resets state.
        g.frame(false, cur, client, win, 16.67, 50, true);
        check(g.restore_calls == 1 && g.last_restore.x == 500 && g.last_restore.y == 400 && g.dx == 0 && g.dy == 0,
              "leaving mouse look calls SetCursorPos(saved) with original first-frame pos");
        // Re-entering mouse look at a far-away cursor pos must not produce a delta from the prior session.
        cur = Point{1100, 650};
        g.frame(true, cur, client, win, 16.67, 50, true);
        check(g.dx == 0 && g.dy == 0 && g.saved_pos.x == 1100 && g.saved_pos.y == 650,
              "re-entering mouse look starts a fresh first frame");
        cur.x += 7;
        g.frame(true, cur, client, win, 16.67, 50, true);
        check(g.dx == 7 && g.dy == 0, "normal deltas resume after re-entry");
    }

    printf("3. Client-area edges, edge arming, overlays and remote_mouse_edge\n");
    {
        GameSim g;
        g.set_enabled(true);
        // Start inside the client area (outside margin) -> edge turning is armed.
        Point cur{client.right - 20, 400};
        g.frame(true, cur, client, win, 20.0, 50, true);
        // Move to right edge (client.right - 2, inside margin): normal delta + edge turn.
        cur.x = client.right - 2;
        g.frame(true, cur, client, win, 20.0, 50, true);
        g.frame(true, cur, client, win, 20.0, 50, true);
        check(g.dx > 0 && g.dy == 0, "within right client edge turns right steadily");
        const int32_t right_50 = g.dx;
        // Outside right client edge also turns right.
        cur.x = client.right + 15;
        g.frame(true, cur, client, win, 20.0, 50, true);
        g.frame(true, cur, client, win, 20.0, 50, true);
        check(g.dx == right_50 && g.dy == 0, "outside right client edge turns at the same steady rate");
        // Pulling back left from the right edge must not fight the player.
        cur.x = client.right - 3;
        g.frame(true, cur, client, win, 20.0, 50, true);
        check(g.dx < 0, "moving away from right edge immediately turns left without fighting");
        // remote_mouse_edge = 0 disables edge turning.
        cur.x = client.right - 1;
        g.frame(true, cur, client, win, 20.0, 0, true);
        g.frame(true, cur, client, win, 20.0, 0, true);
        check(g.dx == 0 && g.dy == 0, "remote_mouse_edge=0 turns off edge turning");
    }
    {
        // Edge arming: starting mouse look with cursor already inside the edge margin must NOT turn immediately.
        GameSim g;
        g.set_enabled(true);
        Point cur{client.right - 1, 400};
        g.frame(true, cur, client, win, 20.0, 50, true);  // first frame at edge (unarmed)
        int32_t early_sum = 0;
        for (int i = 0; i < 14; ++i) {  // 14 * 20 ms = 280 ms (< 300 ms)
            g.frame(true, cur, client, win, 20.0, 50, true);
            early_sum += g.dx;
        }
        check(early_sum == 0, "look starting inside edge margin does not turn for the first ~300 ms");
        // Next frame crosses 300 ms -> edge turning arms and starts turning.
        g.frame(true, cur, client, win, 20.0, 50, true);
        check(g.dx > 0 && g.dy == 0, "holding at the edge past 300 ms arms edge turning");
    }
    {
        // Edge arming by moving outside the edge margin once (arms immediately without waiting 300 ms).
        GameSim g;
        g.set_enabled(true);
        Point cur{client.right - 1, 400};
        g.frame(true, cur, client, win, 20.0, 50, true);  // first frame at edge (unarmed)
        g.frame(true, cur, client, win, 20.0, 50, true);  // 20 ms: still unarmed
        check(g.dx == 0, "still unarmed at 20 ms while cursor stays in edge margin");
        cur.x = client.right - 10;                        // move outside the 4 px margin -> arms!
        g.frame(true, cur, client, win, 20.0, 50, true);
        cur.x = client.right - 1;                         // return to edge -> turns right away
        g.frame(true, cur, client, win, 20.0, 50, true);
        g.frame(true, cur, client, win, 20.0, 50, true);
        check(g.dx > 0 && g.dy == 0, "moving outside edge margin once arms edge turning immediately");
    }
    {
        // Overlay open (TRR menu, weapon wheel or map): edge turning NEVER runs, and closing at an edge stays calm.
        GameSim g;
        g.set_enabled(true);
        Point cur{client.left + 400, 400};
        g.frame(true, cur, client, win, 20.0, 50, true);  // armed inside client
        cur.x = client.right - 1;
        g.frame(true, cur, client, win, 20.0, 50, true);
        g.frame(true, cur, client, win, 20.0, 50, true);
        check(g.dx > 0, "edge turning active before overlay opens");
        int32_t overlay_sum = 0;
        for (int i = 0; i < 30; ++i) {  // 600 ms with menu / wheel open at the edge
            g.frame(true, cur, client, win, 20.0, 50, true, /*overlay_open=*/true);
            overlay_sum += std::abs(g.dx) + std::abs(g.dy);
        }
        check(overlay_sum == 0, "edge turning never runs while TRR menu or weapon wheel is open");
        // Overlay closes while cursor is still parked at the edge: stays disarmed for ~300 ms.
        g.frame(true, cur, client, win, 20.0, 50, true, /*overlay_open=*/false);
        check(g.dx == 0 && g.dy == 0, "closing overlay with cursor at edge does not immediately spin");
    }
    {
        // Left, top and bottom edges (and rate scaling 50 vs 100, plus frame-rate independence).
        auto run_edge = [&](Point pos, int edge_rate, int frames, double dt_ms) {
            GameSim g;
            g.set_enabled(true);
            // Seed inside the client area so edge turning is armed, then move to pos (within jump guard via 2 steps).
            Point cur{(client.left + client.right) / 2, (client.top + client.bottom) / 2};
            g.frame(true, cur, client, win, dt_ms, edge_rate, true);
            cur = pos;
            g.frame(true, cur, client, win, dt_ms, edge_rate, true);  // re-anchor if jump
            int32_t sx = 0, sy = 0;
            for (int i = 0; i < frames; ++i) {
                g.frame(true, cur, client, win, dt_ms, edge_rate, true);
                sx += g.dx;
                sy += g.dy;
            }
            return Point{sx, sy};
        };
        const Point left_30 = run_edge(Point{client.left + 1, 400}, 50, 30, 1000.0 / 30.0);
        const Point left_60 = run_edge(Point{client.left + 1, 400}, 50, 60, 1000.0 / 60.0);
        const Point left_120 = run_edge(Point{client.left + 1, 400}, 50, 120, 1000.0 / 120.0);
        check(left_30.x < -400 && left_30.y == 0 && std::abs(left_30.x - left_60.x) <= 1 &&
                  std::abs(left_60.x - left_120.x) <= 1,
              "left edge turns left at a constant rate across 30/60/120 Hz");
        const Point top_50 = run_edge(Point{500, client.top - 5}, 50, 30, 1000.0 / 30.0);
        const Point bot_100 = run_edge(Point{500, client.bottom + 5}, 100, 30, 1000.0 / 30.0);
        check(top_50.x == 0 && top_50.y < -400 && bot_100.x == 0 && bot_100.y > 800 &&
                  std::abs(bot_100.y + 2 * top_50.y) <= 2,
              "top/bottom edges work and remote_mouse_edge=100 is twice as fast as 50");
        // Cursor well inside client area: no edge turning.
        const Point mid = run_edge(Point{client.left + 40, client.top + 40}, 50, 10, 16.67);
        check(mid.x == 0 && mid.y == 0, "interior of client area has no edge turning");
    }

    printf("4. Moved and resized window (including negative monitor coords)\n");
    {
        GameSim g;
        g.set_enabled(true);
        Rect c1 = client, w1 = win;
        Point cur{c1.left + 500, c1.top + 300};
        g.frame(true, cur, c1, w1, 16.67, 50, true);
        // Move window by (+240, +120); streamed cursor rides with window plus (+6, -4) player move.
        Rect c2{c1.left + 240, c1.top + 120, c1.right + 240, c1.bottom + 120};
        Rect w2{w1.left + 240, w1.top + 120, w1.right + 240, w1.bottom + 120};
        cur.x += 240 + 6;
        cur.y += 120 - 4;
        g.frame(true, cur, c2, w2, 16.67, 50, true);
        check(g.dx == 6 && g.dy == -4, "moved window (cursor riding with window): keeps exact player delta");
        // Move window again while cursor stays put on the desktop: must not spin.
        Rect c3{c2.left - 300, c2.top - 50, c2.right - 300, c2.bottom - 50};
        Rect w3{w2.left - 300, w2.top - 50, w2.right - 300, w2.bottom - 50};
        g.frame(true, cur, c3, w3, 16.67, 50, true);
        check(g.dx == 0 && g.dy == 0, "moved window (cursor fixed on desktop): does not spin");
        // Edge detection follows the new client rect.
        cur = Point{c3.right - 1, c3.top + 300};
        g.frame(true, cur, c3, w3, 20.0, 50, true);  // (may be a jump if > w/3, so step one more)
        g.frame(true, cur, c3, w3, 20.0, 50, true);
        check(g.dx > 0 && g.dy == 0, "edge turning uses the moved window's client rect");
        // Resize window: transition frame re-anchors to (0, 0), next frame tracks normally.
        Rect c4{c3.left, c3.top, c3.left + 1600, c3.top + 900};
        Rect w4{w3.left, w3.top, w3.left + 1616, w3.top + 939};
        cur = Point{c4.left + 800, c4.top + 450};
        g.frame(true, cur, c4, w4, 16.67, 50, true);
        check(g.dx == 0 && g.dy == 0, "resized window re-anchors cleanly without spinning");
        cur.x += 9;
        cur.y += 4;
        g.frame(true, cur, c4, w4, 16.67, 50, true);
        check(g.dx == 9 && g.dy == 4, "deltas resume right after resize");
    }
    {
        // Secondary monitor with negative screen coordinates.
        GameSim g;
        g.set_enabled(true);
        const Rect nc{-1920, 0, -640, 720};
        const Rect nw{-1928, -31, -632, 728};
        Point cur{-1300, 360};
        g.frame(true, cur, nc, nw, 16.67, 50, true);
        cur.x -= 11;
        cur.y += 5;
        g.frame(true, cur, nc, nw, 16.67, 50, true);
        check(g.dx == -11 && g.dy == 5, "negative-coordinate monitor tracks deltas accurately");
        cur.x = nc.left + 1;
        g.frame(true, cur, nc, nw, 20.0, 50, true);
        g.frame(true, cur, nc, nw, 20.0, 50, true);
        check(g.dx < 0 && g.dy == 0, "negative-coordinate monitor detects left client edge");
    }

    printf("5. Large jump guard and mid-look enable / disable transitions\n");
    {
        GameSim g;
        g.set_enabled(true);
        Point cur{client.left + 300, client.top + 300};
        g.frame(true, cur, client, win, 16.67, 50, true);
        // Jump > w/3 (1280/3 = 426): +500 px in one frame must be ignored.
        cur.x += 500;
        g.frame(true, cur, client, win, 16.67, 50, true);
        check(g.dx == 0 && g.dy == 0, "horizontal jump > client_w/3 is ignored");
        // Next normal small movement works from the new position.
        cur.x += 10;
        cur.y -= 3;
        g.frame(true, cur, client, win, 16.67, 50, true);
        check(g.dx == 10 && g.dy == -3, "small delta right after jump works from new cursor pos");
        // Jump straight to the right edge: ignored on that frame, edge turn starts on the following frame.
        cur.x = client.right - 1;
        g.frame(true, cur, client, win, 20.0, 50, true);
        check(g.dx == 0 && g.dy == 0, "jump straight onto an edge produces (0, 0) on the jump frame");
        g.frame(true, cur, client, win, 20.0, 50, true);
        check(g.dx > 0 && g.dy == 0, "edge turning begins on the next frame if still at the edge");
    }
    {
        // Switching remote_mouse ON mid-look, then OFF mid-look (must NOT jerk the view!).
        GameSim g;
        Point cur{500, 400};
        g.frame(true, cur, client, win, 16.67, 50, false);  // stock frame 1 -> warps to centre
        g.set_enabled(true);
        cur = Point{centre.x + 260, centre.y - 140};
        g.frame(true, cur, client, win, 16.67, 50, false);
        check(g.dx == 0 && g.dy == 0 && g.warp_calls == 1, "enabling remote_mouse mid-look seeds with (0, 0)");
        cur.x += 14;
        g.frame(true, cur, client, win, 16.67, 50, false);
        check(g.dx == 14 && g.dy == 0 && g.warp_calls == 1, "subsequent frame after mid-look enable tracks delta cleanly");
        // Now switch remote_mouse OFF while mouse look is still running and cursor is ~274 px off centre!
        g.set_enabled(false);
        const int prev_intercepts = g.intercepted_frames;
        g.frame(true, cur, client, win, 16.67, 50, false);
        check(g.dx == 0 && g.dy == 0 && g.warp_calls == 2 && cur.x == centre.x && cur.y == centre.y,
              "disabling remote_mouse mid-look reports centre for one frame (zero jerk) and lets warp run");
        // Next frame: cursor is at centre, hook passes straight through without intercepting.
        cur.x += 9;
        cur.y -= 5;
        g.frame(true, cur, client, win, 16.67, 50, false);
        check(g.dx == 9 && g.dy == -5 && g.intercepted_frames == prev_intercepts + 1 && g.warp_calls == 3,
              "frame after mid-look disable resumes stock pass-through cleanly");
    }
    {
        // Switching OFF while NOT looking must NOT corrupt the next session's saved cursor position.
        GameSim g;
        g.set_enabled(true);
        Point cur{300, 250};
        g.frame(true, cur, client, win, 16.67, 50, false);
        g.frame(false, cur, client, win, 16.67, 50, false);  // ends look
        g.set_enabled(false);
        cur = Point{333, 222};
        const int prev_intercepts = g.intercepted_frames;
        g.frame(true, cur, client, win, 16.67, 50, false);
        check(g.saved_pos.x == 333 && g.saved_pos.y == 222 && g.intercepted_frames == prev_intercepts,
              "disabling outside mouse look leaves next session's first-frame saved cursor untouched");
    }

    printf("6. Return-address filter, unreached-call-site watch and byte verification\n");
    {
        const uint8_t* const fake_base = reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(0x140000000ULL));
        check(classify_return(fake_base + RVA_RET_GET_CURSOR_POS, fake_base) == CallSite::GetCursorPos &&
                  classify_return(fake_base + RVA_RET_GET_WINDOW_RECT, fake_base) == CallSite::GetWindowRect &&
                  classify_return(fake_base + RVA_RET_SET_CURSOR_WARP, fake_base) == CallSite::SetCursorPosWarp &&
                  classify_return(fake_base + RVA_RET_SET_CURSOR_RESTORE, fake_base) == CallSite::SetCursorPosRestore &&
                  classify_return(fake_base + 0x5D88, fake_base) == CallSite::Other &&
                  classify_return(fake_base + 0x123456, fake_base) == CallSite::Other,
              "classify_return matches only the four pinned call sites");
    }
    {
        UnreachedWatch w;
        check(!w.poll(true, true, 1000) && !w.poll(true, true, 3999),
              "unreached watch stays quiet before 3 s of mouse look");
        // Brief pause resets the timer.
        check(!w.poll(true, false, 4000) && !w.poll(true, true, 4100) && !w.poll(true, true, 6500),
              "leaving mouse look resets the unreached watch timer");
        check(w.poll(true, true, 7100), "logs once after 3 s of mouse look with zero matched calls");
        check(!w.poll(true, true, 12000), "unreached watch never logs a second time");
        UnreachedWatch w2;
        w2.on_match();
        check(!w2.poll(true, true, 1000) && !w2.poll(true, true, 10000),
              "any matched call silences the unreached watch permanently");
    }
    {
        std::vector<uint8_t> fake_exe(0x6000, 0xCC);
        memcpy(fake_exe.data() + RVA_CALL_GET_CURSOR_POS, k_expect_fetch, sizeof(k_expect_fetch));
        memcpy(fake_exe.data() + RVA_CALL_SET_CURSOR_WARP, k_expect_warp, sizeof(k_expect_warp));
        memcpy(fake_exe.data() + 0x54D1, k_expect_restore, sizeof(k_expect_restore));
        check(verify_bytes(fake_exe.data()), "verify_bytes passes when expected bytes match");
        fake_exe[RVA_CALL_GET_CURSOR_POS + 2] ^= 0x01;
        check(!verify_bytes(fake_exe.data()), "verify_bytes rejects a changed GetCursorPos displacement");
        fake_exe[RVA_CALL_GET_CURSOR_POS + 2] ^= 0x01;
        fake_exe[RVA_CALL_SET_CURSOR_WARP + 1] ^= 0x01;
        check(!verify_bytes(fake_exe.data()), "verify_bytes rejects a changed SetCursorPos warp byte");
        fake_exe[RVA_CALL_SET_CURSOR_WARP + 1] ^= 0x01;
        fake_exe[0x54DF] ^= 0x01;
        check(!verify_bytes(fake_exe.data()), "verify_bytes rejects a changed SetCursorPos restore byte");
    }

    {
        TestPointer local;
        check(!local.active() && !local.suppress(CallSite::SetCursorPosWarp) &&
              !local.suppress(CallSite::SetCursorPosRestore) && !local.suppress(CallSite::HideCursor),
              "ordinary launches keep the real mouse and remote-mouse behaviour");
        for (const Rect& r : {Rect{0,0,512,320}, Rect{0,0,513,321}}) {
            TestPointer background{r};
            Point saved = background.position();
            const auto testCentre = window_centre(background.window);
            check(background.active() && saved.x == testCentre.x && saved.y == testCentre.y &&
                  saved.x == 256 && saved.y == 160, "test pointer has zero mouse-look delta on even and odd windows");
            check(background.suppress(CallSite::SetCursorPosWarp) && background.suppress(CallSite::SetCursorPosRestore) &&
                  background.suppress(CallSite::HideCursor), "test look cannot warp, restore or hide the pointer");
            check(!background.suppress(CallSite::Other), "unrelated calls are unchanged");
        }
        std::vector<uint8_t> image(0x6000);
        check(classify_return(image.data()+RVA_RET_HIDE_CURSOR, image.data()) == CallSite::HideCursor &&
              classify_return(image.data()+RVA_RET_HIDE_CURSOR+1, image.data()) == CallSite::Other,
              "only the verified mouse-look hide call matches");
    }

    printf(g_fail ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
