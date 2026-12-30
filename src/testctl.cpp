// The test channel (testctl.h): commands from <dir>\trr_cmd.txt, keys held inside the game, pictures read back from GL.
#include "tide_bay.h" // JOY tide
#include "lock.h"
#include "dive.h" // JOY dive
#include "venice.h"
#include "rig.h"
#include "museum_play.h"
#include "strip_link.h" // JOY strip
#include "lamp.h"
#include "city_crowd_play.h"
#include "city_climb.h"
#include "city_wild_detail.h"
#include "film_loop.h"
#include "home_gate.h"
#include "film_play.h"
#include "film_shoot.h"
#include "city_game.h"
#include "city_rooms.h"
#include "warps.h"
#include "boat.h" // JOY boat
#include "zip.h" // JOY hill
#include "ropeway.h" // JOY rope
#include "beacon.h" // JOY beacon
#include "city_bus.h"
#include "city_rooms_cafe.h"
#include "city_rooms_care.h"
#include "common.h"
#include "hook.h"
#include "engine.h"
#include "gaze.h"
#include "testctl.h"
#include "parlour.h" // VENICE parlour
#include "chamber.h" // JOY chamber
#include "card_clock.h"
#include "street_traffic.h"
#include "quest.h"
#include "weather.h"
#include "litter.h" // JOY leaves
#include "airborne.h"
#include "mist.h" // JOY mist
#include "sea_glow.h"
#include "whale.h"
#include "flat.h"
#include "vehicle_render.h"
#include "editor.h"
#include "machine_hooks.h"
#include "year.h"
#include "mind_hooks.h"
#include "posture.h"
#include "stages.h"
#include "stage_link.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

namespace trmod {
namespace tr1 = both;           // (tp, the report and the keys work in the second game too)
void map_board_test(const char* cmd);
namespace testctl {
namespace {

bool g_on = false;
// The window that was in front when the test started the game (<dir>\trr_focus.txt, written by the launcher): the game
// takes the front when it starts, and gives it back here for its first kGiveBackMs (the game, in front, may do that).
HWND g_give_back = nullptr;
ULONGLONG g_give_until = 0;
constexpr ULONGLONG kGiveBackMs = 30000;
// trr_test.ini [test] window=x,y,w,h: the game window is kept there (it grows itself when a level loads otherwise)
int g_win[4] = {};
std::wstring g_cmd, g_done;
std::deque<std::string> g_queue;
int g_ran = 0;
bool g_busy = false;       // a file's commands are running (or the last picture is not taken yet)
int g_wait = 0;            // ticks the queue still waits
ViewSweep g_sweep;
int16_t g_test_axes[2] = {};
DashKey g_dash = DashKey::None, g_dash_poll = DashKey::None;
uint32_t g_keys = 0;       // keys held
int g_keys_left = 0;       // for so many more ticks

// trace NAME TICKS: how she moves, a row a tick, to NAME.csv beside the DLL: what the keys were and what came of them.
struct Trace {
    struct Row { int32_t p[3]; int16_t yaw, state, goal, anim, frame, speed, fall; uint16_t air; uint32_t keys; int16_t axes[2]; };
    std::vector<Row> rows;
    std::string name;
    int left = 0;
    void step(uint32_t keys, const int16_t* axes) {
        if (left <= 0) return;
        const uint8_t* const it = tr1::lara_item();
        if (it) {
            const auto word = [&](int off) { return *reinterpret_cast<const int16_t*>(it + off); };
            const auto whole = [&](int off) { return *reinterpret_cast<const int32_t*>(it + off); };
            rows.push_back({{whole(tr1::ITEM_POS_X), whole(tr1::ITEM_POS_Y), whole(tr1::ITEM_POS_Z)}, word(tr1::ITEM_ROT_Y), word(tr1::ITEM_STATE), word(tr1::ITEM_GOAL),
                            word(tr1::ITEM_ANIM), word(tr1::ITEM_FRAME), word(tr1::ITEM_SPEED), word(tr1::ITEM_FALL_SPEED),
                            uint16_t(word(tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE ? 1 : 0), keys, {axes ? axes[0] : int16_t(0), axes ? axes[1] : int16_t(0)}});
        }
        if (--left) return;
        if (FILE* f = _wfopen((std::wstring(module_dir()) + L"\\" + std::wstring(name.begin(), name.end()) + L".csv").c_str(), L"wb")) {
            fputs("tick,x,y,z,yaw,state,goal,anim,frame,speed,fall,air,keys,ax,ay\n", f);
            int n = 0;
            for (const Row& w : rows)
                fprintf(f, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%x,%d,%d\n", n++, w.p[0], w.p[1], w.p[2], w.yaw, w.state, w.goal, w.anim, w.frame, w.speed, w.fall, w.air, w.keys, w.axes[0], w.axes[1]);
            fclose(f);
        }
        log("testctl: trace %s, %d ticks", name.c_str(), int(rows.size()));
        rows.clear();
    }
} g_trace;

// the picture asked for: taken by the render thread at the next SwapBuffers
std::mutex g_shot_mx;
std::string g_shot_path;   // empty: none asked
bool g_shot_done = false, g_shot_ui = false;
int g_shot_map = -2;
std::string g_burst_path;

using SwapFn = BOOL(WINAPI*)(HDC);
SwapFn g_swap = nullptr;
constexpr uint32_t EXE_IAT_SWAPBUFFERS = 0x66008;   // tomb123.exe's import of gdi32 SwapBuffers (as rock.cpp)

using GLenum = unsigned;
using GLint = int;
using GLuint = unsigned;
struct Gl {
    void(WINAPI* GetIntegerv)(GLenum, GLint*);
    void(WINAPI* ReadBuffer)(GLenum);
    void(WINAPI* ReadPixels)(GLint, GLint, int, int, GLenum, GLenum, void*);
    void(WINAPI* PixelStorei)(GLenum, GLint);
    void(WINAPI* BindFramebuffer)(GLenum, GLuint);
    void(WINAPI* BindBuffer)(GLenum, GLuint);
    bool ok;
    bool tried;
} gl{};

bool gl_load() {
    if (gl.tried) return gl.ok;
    gl.tried = true;
    HMODULE ogl = GetModuleHandleW(L"opengl32.dll");
    if (!ogl) return false;
    using WglGet = PROC(WINAPI*)(LPCSTR);
    const WglGet wgl = reinterpret_cast<WglGet>(GetProcAddress(ogl, "wglGetProcAddress"));
    gl.GetIntegerv = reinterpret_cast<decltype(gl.GetIntegerv)>(GetProcAddress(ogl, "glGetIntegerv"));
    gl.ReadBuffer = reinterpret_cast<decltype(gl.ReadBuffer)>(GetProcAddress(ogl, "glReadBuffer"));
    gl.ReadPixels = reinterpret_cast<decltype(gl.ReadPixels)>(GetProcAddress(ogl, "glReadPixels"));
    gl.PixelStorei = reinterpret_cast<decltype(gl.PixelStorei)>(GetProcAddress(ogl, "glPixelStorei"));
    if (wgl) {
        gl.BindFramebuffer = reinterpret_cast<decltype(gl.BindFramebuffer)>(wgl("glBindFramebuffer"));
        gl.BindBuffer = reinterpret_cast<decltype(gl.BindBuffer)>(wgl("glBindBuffer"));
    }
    gl.ok = gl.GetIntegerv && gl.ReadBuffer && gl.ReadPixels && gl.PixelStorei && gl.BindFramebuffer && gl.BindBuffer;
    return gl.ok;
}

void take_shot(HDC dc, const std::string& path, bool with_ui, int map, FILE* stream = nullptr) {
    HWND w = WindowFromDC(dc);
    RECT rc{};
    if (!w || !GetClientRect(w, &rc) || rc.right <= 0 || rc.bottom <= 0 || !gl_load()) {
        log("testctl: no picture (%s): no window or GL", path.c_str());
        return;
    }
    const int width = rc.right < 4096 ? rc.right : 4096, height = rc.bottom < 4096 ? rc.bottom : 4096;
    constexpr GLenum READ_FB = 0x8CA8, READ_FB_BINDING = 0x8CAA, READ_BUFFER = 0x0C02, BACK = 0x0405,
                     PACK_ALIGN = 0x0D05, PACK_BUF = 0x88EB, PACK_BUF_BINDING = 0x88ED, RGBA = 0x1908, UBYTE = 0x1401;
    GLint fb = 0, rb = 0, align = 4, pbo = 0;
    gl.GetIntegerv(READ_FB_BINDING, &fb);
    gl.GetIntegerv(READ_BUFFER, &rb);
    gl.GetIntegerv(PACK_ALIGN, &align);
    gl.GetIntegerv(PACK_BUF_BINDING, &pbo);
    gl.BindFramebuffer(READ_FB, 0);
    gl.ReadBuffer(BACK);
    gl.PixelStorei(PACK_ALIGN, 1);
    gl.BindBuffer(PACK_BUF, 0);
    std::vector<uint8_t> px(static_cast<size_t>(width) * height * 4);
    gl.ReadPixels(0, 0, width, height, RGBA, UBYTE, px.data());
    gl.BindBuffer(PACK_BUF, static_cast<GLuint>(pbo));
    gl.PixelStorei(PACK_ALIGN, align);
    gl.BindFramebuffer(READ_FB, static_cast<GLuint>(fb));
    gl.ReadBuffer(static_cast<GLenum>(rb));
    if (stream) {
        const ULONGLONG ms = GetTickCount64();
        if (fwrite(&width,4,1,stream)!=1 || fwrite(&height,4,1,stream)!=1 ||
            fwrite(&ms,8,1,stream)!=1 || fwrite(px.data(),1,px.size(),stream)!=px.size()) {
            log("testctl: burst write failed");
            burst_left().store(1);
        }
        return;
    }
    std::vector<uint8_t> flip(px.size());
    for (int y = 0; y < height; ++y) {   // GL's rows go up; opaque
        const uint8_t* s = px.data() + static_cast<size_t>(height - 1 - y) * width * 4;
        uint8_t* d = flip.data() + static_cast<size_t>(y) * width * 4;
        memcpy(d, s, static_cast<size_t>(width) * 4);
        for (int x = 0; x < width; ++x) d[x * 4 + 3] = 255;
    }
    if (with_ui || map >= -1) {
        QuestUi u;
        quest_ui_read(&u);
        std::vector<uint32_t> overlay(static_cast<size_t>(width)*height);
        if (with_ui ? quest_ui_render_test(u,GetTickCount64(),overlay.data(),width,height)
                    : map_render_test(overlay.data(),width,height,map)) {
            // an open menu stands over all of it
            std::vector<uint32_t> menu(with_ui && menu_is_open() ? overlay.size() : 0);
            if (!menu.empty() && menu_render_test(menu.data(), width, height))
                for (size_t i = 0; i < overlay.size(); ++i) if (menu[i]) overlay[i] = menu[i];
            for (size_t i=0; i<overlay.size(); ++i) {
                const uint32_t pixel = overlay[i], alpha = pixel >> 24;
                for (int j=0; j<3; ++j) {
                    auto& v = flip[4*i+j];
                    uint32_t colour = (pixel >> (16-8*j)) & 255;
                    v = uint8_t((std::min)(255u,colour + (255-alpha)*v/255));
                }
            }
        }
    }
    std::vector<uint8_t> png;
    png_encode(width, height, flip.data(), png);
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "wb") == 0 && f) {
        fwrite(png.data(), 1, png.size(), f);
        fclose(f);
    } else {
        log("testctl: %s not writable", path.c_str());
    }
}

BOOL WINAPI swap_hook(HDC dc) {
    if (background_window()) {
        HWND w = WindowFromDC(dc);
        RECT r{};
        if (w && GetWindowRect(w, &r) && (r.left != g_win[0] || r.top != g_win[1] || r.right - r.left != g_win[2] ||
                                          r.bottom - r.top != g_win[3])) {
            static int moved = 0;
            if (++moved <= 3) log("testctl: the game window was %ld,%ld %ld x %ld; put back", r.left, r.top, r.right - r.left, r.bottom - r.top);
            SetWindowPos(w, nullptr, g_win[0], g_win[1], g_win[2], g_win[3], SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
        }
    }
    if (g_give_back) {
        HWND w = WindowFromDC(dc);
        if (GetTickCount64() > g_give_until || !IsWindow(g_give_back)) {
            g_give_back = nullptr;
        } else if (w && GetForegroundWindow() == w) {
            static int given = 0;
            const BOOL ok = SetForegroundWindow(g_give_back);
            if (++given <= 3) log("testctl: the game took the front; given back to the window the test started it from (%s)", ok ? "done" : "refused");
        }
    }
    std::string path;
    bool with_ui = false;
    int map = -2;
    {
        std::lock_guard<std::mutex> lk(g_shot_mx);
        if (!g_shot_path.empty() && !g_shot_done) { path = g_shot_path; with_ui = g_shot_ui; map = g_shot_map; }
    }
    if (!path.empty()) {
        take_shot(dc, path, with_ui, map);
        std::lock_guard<std::mutex> lk(g_shot_mx);
        g_shot_done = true;
    }
    if (burst_left().load() > 0) {
        static FILE* output = nullptr;
        if (!output && fopen_s(&output, g_burst_path.c_str(), "wb") != 0) {
            log("testctl: cannot start burst");
            burst_left().store(0);
        } else if (output) {
            RECT client{};
            if (!GetClientRect(WindowFromDC(dc), &client) || client.right > 1024 || client.bottom > 720)
                burst_left().store(1);
            else take_shot(dc, g_burst_path, false, -2, output);
            if (burst_left().load() == 1) {
                fclose(output);
                output = nullptr;
                log("testctl: burst closed");
            }
            --burst_left();
        }
    }
    filmshoot::swap(dc);
    if (offscreen().load() && background_window() && GetForegroundWindow()!=WindowFromDC(dc))
        return TRUE;
    return g_swap(dc);
}

void teleport(int x, int y, int z, int room, double yaw) {
    uint8_t* const lara = tr1::lara_item();
    uint8_t* const items = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR);
    const int rooms = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_ROOM_COUNT);
    if (!lara || !items || room < 0 || room >= rooms) {
        log("testctl: tp: no Lara, or no room %d (0..%d)", room, rooms - 1);
        return;
    }
    const int16_t idx = static_cast<int16_t>((lara - items) / 0xE50);
    if (*reinterpret_cast<int16_t*>(lara + tr1::ITEM_ROOM) != room)
        reinterpret_cast<void (*)(int16_t, int16_t)>(g_base + tr1::RVA_ITEM_NEW_ROOM)(idx, static_cast<int16_t>(room));
    *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_X) = x;
    *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Y) = y;
    *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Z) = z;
    double a = fmod(yaw, 360.0);
    if (a < 0) a += 360.0;
    *reinterpret_cast<uint16_t*>(lara + tr1::ITEM_ROT_Y) = static_cast<uint16_t>(static_cast<int>(a * 65536.0 / 360.0 + 0.5) & 0xFFFF);
    // and the view the same way: with Modern Controls the camera keeps its own yaw (the mouse's, as bike.cpp sets it)
    // and the facing turns her back to it
    int16_t* const view = reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_REF_YAW);
    view[0] = view[1] = *reinterpret_cast<int16_t*>(lara + tr1::ITEM_ROT_Y);
    // the camera just above her, in her room (as Teleport.ps1): no frame drawn from the room it was in
    uint8_t* const cam = g_base + tr1::RVA_CAMERA_POS_X;
    uint8_t* const tgt = g_base + tr1::RVA_CAMERA_TARGET_X;
    const int32_t c[3] = {x, y - 700, z}, t[3] = {x, y - 500, z};
    memcpy(cam, c, 12);
    *reinterpret_cast<int16_t*>(cam + 12) = static_cast<int16_t>(room);
    memcpy(tgt, t, 12);
    *reinterpret_cast<int16_t*>(tgt + 12) = static_cast<int16_t>(room);
}

void write_done() {
    int x = 0, y = 0, z = 0, room = -1;
    double yaw = 0, pitch = 0;
    int wet = 0, air = 0;
    if (uint8_t* const lara = tr1::lara_item()) {
        x = *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_X);
        y = *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Y);
        z = *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Z);
        room = *reinterpret_cast<int16_t*>(lara + tr1::ITEM_ROOM);
        yaw = *reinterpret_cast<uint16_t*>(lara + tr1::ITEM_ROT_Y) * 360.0 / 65536.0;
        pitch = *reinterpret_cast<int16_t*>(lara + tr1::ITEM_ROT_X) * 360.0 / 65536.0;
        wet = *reinterpret_cast<int16_t*>(tr1::lara_info() + tr1::INFO_WATER_STATUS);
        air = *reinterpret_cast<int16_t*>(tr1::lara_info() + tr1::INFO_AIR);
    }
    FILE* f = nullptr;
    if (_wfopen_s(&f, g_done.c_str(), L"w") == 0 && f) {
        fprintf(f, "done %d level %d lara %d %d %d %d %.0f pitch %.0f water %d air %d\n", g_ran, tr1::level(),
                x, y, z, room, yaw, pitch, wet, air);
        fclose(f);
    }
}

int g_until = -1, g_there = 0, g_waited = 0, g_enough = 45;   // the level waited for, polls it is there, polls waited; how many are enough
// Runs commands until one waits or requests a shot. True while work, a wait, or a shot is pending.
bool run_queue() {
    if (wait_tick_consume(g_wait)) return true;
    if (g_until >= 0) {                                 // `until N`: the live level is N and she stands in it (0x18: another game is on)
        // The first game keeps local numbers. Visitors start at 201 and 401.
        const bool there = (eng::two() || eng::active_three()) && g_until > eng::TWO_LEVELS ? tr1::level() == g_until && tr1::lara_item()
            : *reinterpret_cast<int32_t*>(g_base + ::tr1::RVA_LEVEL_NUMBER) == g_until && (::tr1::lara_item() || g_until == 0x18);
        g_there = there ? g_there + 1 : 0;
        if (g_there < g_enough && ++g_waited < 2400) return true;
        if (g_there < g_enough) log("testctl: level %d did not come", g_until);
        g_until = -1;
    }
    {
        std::lock_guard<std::mutex> lk(g_shot_mx);
        if (!g_shot_path.empty()) {
            if (!g_shot_done) return true;   // the picture is not taken yet
            g_shot_path.clear();
        }
    }
    while (!g_queue.empty()) {
        std::istringstream in(g_queue.front());
        g_queue.pop_front();
        ++g_ran;
        std::string op;
        in >> op;
        if (op == "offscreen" && background_window()) {
            int on=0;
            in >> on;
            offscreen().store(on==1);
            log("testctl: offscreen %d",int(offscreen().load()));
        } else if (op == "sweep" && background_window()) {
            if (!g_sweep.read(in)) log("testctl: invalid sweep");
        } else if (op == "rooms") {
            std::string what;
            int n = 0;
            in >> what;
            if (what == "list") room_list() = true;
            else if (what == "near" && in >> n && n >= 1 && n <= 64) room_mode() = n;
            else if (what == "normal" || what == "off") room_mode() = what == "off" ? -1 : 0;
            else log("testctl: rooms near <1..64> | normal | off | list");
        } else if (op == "care") {                              // the station's cell, a fine, somebody in the visitors' bed (city_rooms_care.h)
            std::string what, says;
            in >> what;
            log("testctl: %s", city::care::test(what, says) ? says.c_str() : "care lock|morning|state|fine|hurt|home");
        } else if (op == "chamber") { // JOY chamber
            if (!chamber::test(in,teleport)) log("testctl: chamber door|one|down|ears|first|second|four|vent|mist|third|rise|fourth|out|dummy|sleep|answer|book");
        } else if (op == "parlour") { // VENICE parlour
            if (!parlour::test(in,teleport)) log("testctl: parlour tray|act 1..3|done|record|sit");
        } else if (op == "cafe") {                              // the Copper Kettle: what a staged scene asks of it (city_rooms_cafe.h)
            std::string what;
            int on = 1;
            in >> what >> on;
            if (what == "reserve") city::cafe::reserve(on != 0);
            else if (what == "cut") city::cafe::reserve(true, true);
            else if (what == "hush") city::cafe::hush(on != 0);
            else if (what == "wait") city::cafe::wait_up(on != 0);
            else if (what == "drip") city::cafe::drip();
            else if (what == "who") city::rooms_log();
            else log("testctl: cafe reserve|hush|wait 0|1, cut, drip, who");
        } else if (op == "ear" && cfg_testing()) { // BANG
            int seconds;
            std::string name,extra;
            if (in >> seconds >> name && seconds>=1 && seconds<=300 && name.size()<=64 &&
                name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos &&
                !(in>>extra)) city::ear(seconds,name.c_str());
            else log("testctl: ear 1..300 NAME (letters, digits, _ or -)");
        } else if (op == "ears") {                              // ears tape SECONDS (city_ears.cpp)
            std::string what;
            int seconds = 0;
            in >> what >> seconds;
            if (what == "tape") city::ears_tape(seconds);
        } else if (op == "mouseinfo") {
            remote_mouse_test_status();
        } else if (op == "hold") {
            std::string keys;
            int ticks = 0;
            in >> keys >> ticks;
            int x=0,y=0;
            uint32_t mask = 0;
            DashKey dash = DashKey::None;
            if (!(in >> x >> y)) x=y=0;
            if (x < -256 || x > 256 || y < -256 || y > 256) {
                log("testctl: hold: axes out of range");
            } else if (parse_keys(keys, mask, &dash)) {
                g_keys = mask;
                g_dash = dash;
                g_test_axes[0]=static_cast<int16_t>(x);
                g_test_axes[1]=static_cast<int16_t>(y);
                g_keys_left=ticks;
            }
            else log("testctl: hold: no key '%s'", keys.c_str());
        } else if (op == "trace") {
            std::string name;
            int ticks = 0;
            if (in >> name >> ticks && ticks > 0 && ticks <= 9000 && name.size() <= 64 &&
                name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") == std::string::npos) {
                g_trace.name = name; g_trace.left = ticks; g_trace.rows.clear(); g_trace.rows.reserve(size_t(ticks));
            } else log("testctl: trace NAME 1..9000 (small letters, digits, _)");
        } else if (op == "hotkey") {   // the game's own weapon and medipack keys by number (game_tr1.h, game_tr2.h)
            int n = -1;
            uint8_t* const ifc = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
            if (in >> n && ifc && n >= 0 && n <= 10) *reinterpret_cast<int32_t*>(ifc + tr1::IFACE_HOTKEY) = n;
        } else if (op == "light") {    // the torch on or off, as its key does it
            if (flare_mod.available && flare_mod.on) flare_press_key();
        } else if (op == "guns") {     // every gun with ammunition, as the menu's row gives them
            giveall_request(true, false);
        } else if (op == "picture") {  // picture classic|modern: 1996's or the remastered one, as F1 has it (the exe flips this bit in its poll, 0x2989)
            std::string which;
            in >> which;
            uint8_t* const ifc = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
            if (!ifc || (which != "classic" && which != "modern")) { log("testctl: picture classic|modern"); continue; }
            uint8_t& bits = ifc[tr1::IFACE_FLAGS];
            bits = static_cast<uint8_t>(which == "modern" ? bits | tr1::IFACE_NEW_GFX : bits & ~tr1::IFACE_NEW_GFX);
            log("testctl: picture %s", which.c_str());
        } else if (op == "modern") {   // modern 0|1: the controls as in the game's own menu, for this run only
            int on = 1;
            in >> on;
            uint8_t* const ifc = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
            if (!ifc) continue;
            ifc[tr1::IFACE_FLAGS] = uint8_t(on ? ifc[tr1::IFACE_FLAGS] | 2 : ifc[tr1::IFACE_FLAGS] & ~2);
            *reinterpret_cast<int32_t*>(ifc + tr1::IFACE_SCHEME) = on ? 1 : 3;
            log("testctl: controls %s", on ? "modern" : "classic");
        } else if (op == "release") {
            g_keys = 0;
            g_keys_left = 0;
        } else if (op == "trial") {    // card_clock.h: one spot drawn in another way, for the times in "rock: passes"
            int way = 0;
            in >> way;
            card::trial = in ? way : 0;
            log("testctl: trial %d", card::trial.load());
        } else if (op == "card") {     // card_clock.h: as if the graphics card needed N percent of the time
            int n = 100, t = -1;
            in >> n;
            card::percent = in && n >= 10 && n <= 2000 ? n : 100;
            in >> t;
            card::tier = in && t >= 0 && t <= 4 ? t : -1;
            log("testctl: card %d percent, quality %d", card::percent.load(), in ? t : -1);
        } else if (op == "until") {
            int n = -1;
            if (in >> n && n >= 0) {
                g_until = n;
                g_there = g_waited = 0;
                g_enough = in >> n && n > 0 ? n : 45;
                return true;
            }
        } else if (op == "wait") {
            int n = 0;
            if (in >> n && wait_command_begin(g_wait, n)) return true;
        } else if (op == "beside") {
            int index=0, side=1;
            auto base=*reinterpret_cast<uint8_t**>(g_base+tr1::RVA_ITEMS_PTR);
            if(in>>index>>side && street::fleet(index) && (side==1 || side==-1) && base &&
               tr1::level()==0 &&
               street::state().ready && !bike_riding()){
                auto it=base+index*tr1::ITEM_STRIDE;
                auto pos=[&](int off){return *reinterpret_cast<int32_t*>(it+off);};
                auto field=[&](int off){return *reinterpret_cast<int16_t*>(it+off);};
                const auto b=street::spec(field(tr1::ITEM_OBJECT));
                float a=field(tr1::ITEM_ROT_Y)*street::pi/32768;
                int x=pos(tr1::ITEM_POS_X)+int(std::cos(a)*side*b.door+std::sin(a)*(b.seat+180));
                int z=pos(tr1::ITEM_POS_Z)+int(-std::sin(a)*side*b.door+std::cos(a)*(b.seat+180));
                teleport(x,pos(tr1::ITEM_POS_Y),z,field(tr1::ITEM_ROOM),a*180/street::pi-90*side);
                log("testctl: beside vehicle %d side %d",index,side);
            }
        } else if (op == "follow") {
            int target=0, ticks=0;
            if (in >> target >> ticks) {
                int dx,dy,dz;
                if(in >> dx >> dy >> dz)quest_test_follow(target,ticks,dx,dy,dz);
                else quest_test_follow(target,ticks);
            }
        } else if (op == "lamp" && lamp::link().test) {
            std::string cmd; std::getline(in >> std::ws,cmd); lamp::link().test(cmd.c_str());
        } else if (op == "hook" && hook::link().test) {
            std::string cmd; std::getline(in >> std::ws,cmd); hook::link().test(cmd.c_str());
        } else if ((op=="strip" || op=="plane") && strip::hooks.test) { // JOY strip
            std::string arg; std::getline(in >> std::ws,arg); strip::hooks.test((op+" "+arg).c_str());
        } else if (op == "museum") {   // museum lay peru | take peru | at helmet | state
            std::string cmd;
            std::getline(in >> std::ws, cmd);
            museum::test(cmd);
        } else if (op == "lock") {     // lock open | shut | bet | state
            std::string cmd;
            in >> cmd;
            if (cmd == "open" || cmd == "shut") lock::ask(cmd == "open");
            else if (cmd == "bet") log("testctl: the bet %s", lock::begin_bet() ? "is on" : "waits for open gates");
            log("%s", lock::state().c_str());
        } else if (op == "dive" && dive::inspect) { // JOY dive
            std::string cmd; in >> cmd; dive::inspect(cmd.c_str());
        } else if (op == "venice") {   // venice now BITS | mark NAME (venice.h)
            std::string cmd, name;
            in >> cmd >> name;
            if (cmd == "now") venice::test = unsigned(atoi(name.c_str()));
            for (int i = 0; cmd == "mark" && i < venice::Marks; ++i)
                if (name == venice::k_marks[i]) venice::happened(venice::Mark(i));
            log("testctl: venice now %u, done %u", venice::now.load(), venice::done.load());
        } else if (op == "rig") {      // rig now BITS | mark NAME (rig.h)
            std::string cmd, name;
            in >> cmd >> name;
            if (cmd == "now") rig::test = unsigned(atoi(name.c_str()));
            for (int i = 0; cmd == "mark" && i < rig::Marks; ++i)
                if (name == rig::k_marks[i]) rig::happened(rig::Mark(i));
            log("testctl: rig now %u, done %u", rig::now.load(), rig::done.load());
        } else if (op == "town") {
            std::string cmd;
            std::getline(in >> std::ws,cmd);
            quest_test_town(cmd.c_str());
        } else if (op == "ai") {   // ai start demo | stop | check (the AI panel's companion)
            std::string cmd;
            std::getline(in >> std::ws, cmd);
            if (!ai_test(cmd.c_str())) log("testctl: ai refused: %s", cmd.c_str());
        } else if (op == "alarm") {
            quest_test_alarm();
        } else if (op == "gate") {    // gate shut|open|slowly|auto: the leaves of the caves' entrance (home_gate.h)
            std::string how;
            in >> how;
            home_gate::leaves(how == "shut" ? home_gate::Shut : how == "open" ? home_gate::Open : how == "slowly" ? home_gate::Slowly : home_gate::ByThemselves);
        } else if (op == "gesture") {
            std::string name;
            if (!(in >> name) || !quest_test_gesture(name.c_str()))
                log("testctl: gesture refused: %s", name.c_str());
        } else if (op == "playclip") {
            std::string rest;
            std::getline(in >> std::ws, rest);
            PlayclipCmd pc{};
            if (!parse_playclip_command(rest.c_str(), pc)) {
                log("testctl: playclip bad syntax: %s", rest.c_str());
            } else if (pc.kind == PlayclipKind::Stop) {
                quest_test_playclip("stop", "", 0);
            } else if (pc.kind == PlayclipKind::Mot) {
                if (!quest_test_playclip("mot", pc.clip_name, pc.start_frame))
                    log("testctl: playclip mot refused: %s", pc.clip_name);
            } else if (pc.kind == PlayclipKind::Pdp) {
                char idbuf[16];
                std::snprintf(idbuf, sizeof(idbuf), "%d", pc.anim_id);
                if (!quest_test_playclip("pdp", idbuf, pc.start_frame))
                    log("testctl: playclip pdp refused: %d", pc.anim_id);
            }
        } else if (op == "camtrace") {
            int n = 0;
            if (in >> n && n >= 0 && n <= 1200) camera_samples().store(n);
        } else if (op == "cam") {
            std::string rest;
            std::getline(in >> std::ws, rest);
            CamCmd cc{};
            if (!parse_cam_command(rest.c_str(), cc)) {
                log("testctl: cam refused: %s", rest.c_str());
            } else if (cc.kind == CamCmdKind::Off) {
                veh_rt::clear_test_orbit();
                log("testctl: cam off");
            } else if (cc.kind == CamCmdKind::Orbit) {
                veh_rt::set_test_orbit_config(cc.target == CamTargetKind::Vehicle, cc.veh_inst_id,
                                              cc.yaw_deg, cc.pitch_deg, cc.dist);
                log("testctl: cam orbit yaw=%.1f pitch=%.1f dist=%.0f target=%s%s",
                    cc.yaw_deg, cc.pitch_deg, cc.dist,
                    cc.target == CamTargetKind::Vehicle ? "veh " : "lara",
                    cc.target == CamTargetKind::Vehicle ? std::to_string(cc.veh_inst_id).c_str() : "");
            }
        } else if (op == "film") {    // film watch NAME (film_loop.h): a film of ours, from Home, though none is due
            std::string what, name;
            int turn = -1;
            in >> what >> name;
            if (what == "auto") { filmplay::by_itself(name == "1"); continue; }                      // film auto 1: the ones that come by themselves (the flight over the house), too
            if (what == "key") { int length = 0; in >> length; filmplay::key_at(std::atoi(name.c_str()), length); continue; }      // film key AT MS: the key that leaves a film, held so long
            if (what == "way") { if (!filmshoot::way(name)) log("testctl: no pictures of the way into %s", name.c_str()); continue; }      // film way DIR: a picture every 100 ms from the film's last one on (film_shoot.h)
            if (what == "shoot") {                                                                   // film shoot NAME DIR 30 [TURN] (film_shoot.h)
                std::string dir;
                int fps = 30;
                in >> dir >> fps;
                if (!(in >> turn)) turn = -1;
                if (!filmshoot::ask(dir, fps) || !filmplay::watch_file(name.c_str(), turn)) log("testctl: film cannot be shot: %s into %s", name.c_str(), dir.c_str());
                continue;
            }
            if (!(in >> turn)) turn = -1;
            if (what != "watch" || (!filmplay::watch_file(name.c_str(), turn) && !film::watch(name.c_str()))) log("testctl: film refused: %s %s", what.c_str(), name.c_str());
        } else if (op == "stage") {   // stage goto N | save | load | state (stages.cpp)
            std::string cmd;
            std::getline(in >> std::ws, cmd);
            if (!(city::stage::channel() && city::stage::channel()(cmd.c_str())) && !stages::test(cmd.c_str())) log("testctl: stage refused: %s", cmd.c_str());
        } else if (op == "sky") {   // sky <hour 0..24> | clock: the light's hour, over a scene's and the player's
            std::string h;
            in >> h;
            const float hour = h == "clock" ? -1.f : static_cast<float>(std::atof(h.c_str()));
            weather::test_hour().store(hour < 0.f || hour >= 24.f ? -1.f : hour);
            log("testctl: sky %s", h.c_str());
        } else if (op == "leaves") { // JOY leaves
            char answer[256];
            litter::command(in,answer,sizeof answer);
            log("testctl: %s",answer);
        } else if (op == "sea") {
            std::string word, file; in >> word;
            if (word == "dump") { in >> file; sea_file() = file; sea_turn().store(2); }
            else if (word == "own") sea_turn().store(3);
            else { sea_file() = word; sea_turn().store(1); }
        } else if (op == "glow") {      // glow HUNDREDTHS | glow auto: the sea sparkle (sea_glow.h)
            std::string word; in >> word;
            seaglow::forced = word == "auto" ? -1.f : (std::min)(1.f, (std::max)(0.f, float(std::atof(word.c_str())) / 100.f));
        } else if (op == "whale") {     // whale [SECOND [hold]]: the great whale, from there; hold: and time stands still for it (whale.h)
            double from = 0; std::string word; if (!(in >> from)) from = 0; in >> word; whale::ask(from, word == "hold");
        } else if (op == "mist") { // JOY mist
            std::string word;
            float thick = 0, top = 0, creep = 0;
            in >> word;
            if (word == "off") mist::force(-1, 0, 0);
            else if (std::istringstream(word) >> thick && in >> top >> creep && thick >= 0 && thick <= 1 && top >= 1 && top <= 1000 && creep >= 0 && creep <= 1)
                mist::force(thick, top, creep);
            else log("testctl: mist THICK TOP CREEP | off");
        } else if (op == "fly") {       // fly KIND HUNDREDTHS (-1 = as the day has it) | fly all PERCENT: what is in the air (airborne.h)
            std::string k; int n = -1;
            in >> k >> n;
            if (k == "all") airborne::amount = (std::max)(0, n) / 100.f; else airborne::force[(std::min)(8, (std::max)(0, std::atoi(k.c_str())))] = n;
            log("testctl: fly %s %d", k.c_str(), n);
        } else if (op == "flat") {      // flat state | flat try PICTURE X Y Z | flat clear | flat forget: the flat things of 1996 (flat.h)
            flat::test(in);
        } else if (op == "tide") { // JOY tide
            std::string word;
            in >> word;
            float metres;
            if (word=="auto") tide::manual=tide::byTable;
            else if (std::istringstream(word)>>metres && metres>=-2.2f && metres<=1.f) tide::manual=metres;
            else { log("testctl: tide auto | metres (-2.2 to 1)"); continue; }
            log("testctl: tide %s",word.c_str());
        } else if (op == "weather") {   // weather clear|rain|snow|auto [speed 0..3]
            std::string k;
            int speed = -1;
            in >> k >> speed;
            if (k == "gap" && background_window()) {
                if (speed >= 0 && speed <= 120) weather_gap().store(speed);
                continue;
            }
            if (k == "clear") weather::set(weather::Clear);
            else if (k == "rain") weather::set(weather::Rain);
            else if (k == "snow") weather::set(weather::Snow);
            else if (k == "fog") weather::set(weather::Fog);
            else if (k == "auto") weather::set_mode(weather::kAuto);
            else { log("testctl: weather: no kind '%s'", k.c_str()); continue; }
            if (speed >= 0) weather::set_speed(speed);
            log("testctl: weather %s", k.c_str());
        } else if (op == "veh") {
            std::string cmd;
            std::getline(in >> std::ws, cmd);
            auto fn = testctl_veh_handler();
            if (!fn || !fn(cmd.c_str())) log("testctl: veh refused: %s", cmd.c_str());
        } else if (op == "editor") {   // editor on | off | cam .. | ptr .. | click .. | ask .. (editor.h)
            std::string rest;
            std::getline(in >> std::ws, rest);
            if (!editor_test(rest.c_str())) log("testctl: editor refused: %s", rest.c_str());
        } else if (op == "machine") {  // machine <...>: a telephone, a television, a recorder (machines.cpp, tests())
            std::string rest;
            std::getline(in >> std::ws, rest);
            if (const auto f = machines::hooks().test.load()) f(rest.c_str()); else log("testctl: no machines here");
        } else if (op == "year") {     // year <...>: the calendar of Kingsmere (year_play.cpp)
            std::string rest;
            std::getline(in >> std::ws, rest);
            if (const auto f = year::hooks().test.load()) f(rest.c_str()); else log("testctl: no year here");
        } else if (op == "mind") {     // mind <...>: what the people of Kingsmere think (city_mind_play.cpp)
            std::string rest;
            std::getline(in >> std::ws, rest);
            if (const auto f = mindplay::hooks().test.load()) f(rest.c_str()); else log("testctl: no minds here");
        } else if (op == "wild" && !eng::two()) {
            std::string what;
            in >> what;
            city::wild::report(what.c_str(), &trmod::log);
            if (what=="water") if (const auto* it=::tr1::lara_item()) {
                const auto value=[&](int offset) { return *reinterpret_cast<const int16_t*>(it+offset); };
                log("wild water engine room %d state %d anim %d frame %d",value(::tr1::ITEM_ROOM),
                    value(::tr1::ITEM_STATE),value(::tr1::ITEM_ANIM),value(::tr1::ITEM_FRAME));
            }
        } else if (op == "climb" && !eng::two()) {
            std::string rest;
            std::getline(in >> std::ws, rest);
            int to[4] = {};
            if (city::climb::test(rest.c_str(), to)) teleport(to[0], to[1], to[2], 253, to[3]);
        } else if (op == "crowd") {    // crowd <...>: people before her, to brush past (city_crowd_play.cpp)
            std::string rest;
            std::getline(in >> std::ws, rest);
            int to[4] = {};
            if (city::crowd_test(rest.c_str(), to)) teleport(to[0], to[1], to[2], 253, to[3]);
        } else if (op == "bus") {      // bus <...>: the number 9 and the A37 (city_bus.cpp)
            std::string rest;
            std::getline(in >> std::ws, rest);
            city::bus_test(rest.c_str());
        } else if (op == "feature") {  // feature <name> 0|1: one of the mod's things on or off for this test ("rock" is Graphics)
            std::string name;
            int on = -1;
            in >> name >> on;
            bool done = false;
            for (int i = 0; i < mod_list().n && (on == 0 || on == 1); ++i) {
                Mod* const m = mod_list().mods[i];
                if (name != m->name || !m->available) continue;
                m->on = on != 0;
                if (m->on_toggle) m->on_toggle(m->on);
                done = true;
            }
            log(done ? "testctl: %s %s" : "testctl: feature <name> 0|1 (%s %s)", name.c_str(), on > 0 ? "on" : "off");
        } else if (op == "heal") {     // heal: whole again, with all her breath
            uint8_t* const lara = tr1::lara_item();
            if (lara && *reinterpret_cast<int16_t*>(lara + tr1::ITEM_HITPOINTS) > 0) {
                *reinterpret_cast<int16_t*>(lara + tr1::ITEM_HITPOINTS) = 1000;
                *reinterpret_cast<int16_t*>(tr1::lara_info() + tr1::INFO_AIR) = 1800;
            }
        } else if (op == "upright") {  // upright 0..1: how much of her carriage (posture.h), to see her with and without it
            float v = 1;
            if (in >> v) posture::much() = v < 0 ? 0 : v > 1 ? 1 : v;
            log("testctl: upright %.2f", posture::much());
        } else if (op == "wear") {     // wear 1..14: her clothes (lara_hd.cpp), not kept
            int n = 0;
            if (!(in >> n) || eng::two() || !lara_hd_wear(n)) log("testctl: she cannot wear %d", n);
        } else if (op == "gaze") {     // gaze 0|1: the lens as it was, or close behind her (gaze.h)
            int n = 1; in >> n; gaze::close_ = n != 0;
        } else if (op == "mouse") {    // mouse YAW PITCH TICKS: the hand turns so many degrees a tick (gaze.h)
            double a = 0, b = 0; int n = 1; in >> a >> b >> n; gaze::hand(int(a * 65536 / 360), int(b * 65536 / 360), n);
        } else if (op == "face") {     // face DEGREES: she turns on the spot, to the right
            double by = 0;
            uint8_t* const lara = tr1::lara_item();
            if (in >> by && lara) {
                *reinterpret_cast<int16_t*>(lara + tr1::ITEM_ROT_Y) += static_cast<int16_t>(static_cast<int>(by * 65536.0 / 360.0) & 0xFFFF);
                int16_t* const view = reinterpret_cast<int16_t*>(g_base + tr1::RVA_MOVE_REF_YAW);
                view[0] = view[1] = *reinterpret_cast<int16_t*>(lara + tr1::ITEM_ROT_Y);
            }
        } else if (op == "train") {    // train LINE SECONDS: that line's next train is so far into its visit (city_deep_plan.h)
            int line = 2;
            float at = 0;
            if (in >> line >> at) city::rooms_train(line, at);
        } else if (op == "closed") {   // closed HEX PASS LEVEL: the closed line's story stands there (city_closed.h, Bit)
            unsigned flags = 0;
            int pass = 1, level = 0;
            if (in >> std::hex >> flags >> std::dec) { in >> pass >> level; city::rooms_closed(flags, pass, level); }
        } else if (op == "beach") {
            std::string word;
            in >> word;
            if (word=="rescue") word="lifeboat";
            if (word=="lighthouse") word="beam";
            if (word=="crabber") word="dawn";
            if (word=="plankton") word="glow";
            bool ok=false;
            for (int i=0;i<warps::count;++i) {
                const auto& p=warps::places[i];
                if (p.kind==warps::Street && p.room && word==p.room) { ok=warps::request(i); break; }
            }
            log("testctl: beach %s %s",word.c_str(),ok ? "queued" : "unknown or unavailable");
        } else if (op == "boat") { // JOY boat
            std::string cmd; std::getline(in >> std::ws,cmd);
            int n=boat::test(cmd.c_str());
            if (n>0 && wait_command_begin(g_wait,n)) return true;
        } else if (op == "hill") { // JOY hill
            std::string line, cabin;
            int n;
            double at[4];
            if (in >> line >> cabin >> n && line == "line" && cabin == "cabin" && n >= 0 && rope::hill_cabin(n,at) >= 0)
                teleport(int(at[0]),int(at[1]),int(at[2]),253,at[3]);
            else log("testctl: hill line cabin N unavailable");
        } else if (op == "zip") { // JOY hill
            std::string cmd;
            double seconds=0, at[4];
            in >> cmd;
            if (cmd=="at" && !(in >> seconds)) continue;
            if (cmd=="let") { std::string go; in >> go; cmd+=" "+go; }
            if (zip::test(cmd.c_str(),seconds,at)) teleport(int(at[0]),int(at[1]),int(at[2]),253,at[3]);
        } else if (op == "rope") {     // rope in | roof SECOND: into or onto the cabin that is nearest to that second of its round
            std::string cmd;
            float second = 0;
            double at[4];
            in >> cmd >> second;
            const int k = rope::near_to(second, cmd == "roof", at);
            if (k >= 0) teleport(int(at[0]), int(at[1]), int(at[2]), 253, at[3]);
            log("testctl: rope %s %.0f: cabin %d", cmd.c_str(), second, k);
        } else if (op == "beacon") { // JOY beacon
            double at[4];
            if (beacon::test(in,at)) teleport(int(at[0]),int(at[1]),int(at[2]),253,at[3]);
        } else if (op == "warp") {     // warp N: that place of the list in the cheats (warps.h)
            int place = -1;
            if (in >> place) warps::request(place + warps::seas);         // -5..-1: the thing in the fog
        } else if (op == "tp") {
            g_sweep.left=0;
            int x = 0, y = 0, z = 0, room = -1;
            double yaw = 0;
            in >> x >> y >> z >> room >> yaw;
            if (in) teleport(x, y, z, room, yaw);
            else log("testctl: tp needs x y z room yaw");
        } else if (op == "burst") {
            int count = 0;
            std::string path;
            if (in >> count && std::getline(in >> std::ws, path) && !path.empty() &&
                count > 0 && count <= 1200 && !burst_left().load()) {
                g_burst_path = path;
                burst_left().store(count);
            } else log("testctl: invalid or overlapping burst");
        } else if (op=="board") {
            std::string args;
            if(std::getline(in >> std::ws,args))map_board_test(args.c_str());
        } else if (op=="mapclick") {
            int x=0,y=0;
            if (in>>x>>y) map_click_test(x,y);
        } else if (op=="map" && background_window()) {
            std::string steps;
            if(std::getline(in >> std::ws,steps))map_play_test(steps.c_str());
        } else if (op == "menu" && background_window()) {      // menu open, down 2, enter, shot FILE, close
            std::string steps;
            if (std::getline(in >> std::ws, steps)) menu_play_test(steps.c_str());
        } else if (op == "shot" || op == "shotui" || op == "shotmap") {
            int target = -2;
            if (op == "shotmap" && (!(in>>target) || target < -1)) continue;
            std::string path;
            std::getline(in >> std::ws, path);
            std::lock_guard<std::mutex> lk(g_shot_mx);
            g_shot_path = path;
            g_shot_ui = op == "shotui";
            g_shot_map = target;
            g_shot_done = false;
            return true;
        } else if (!op.empty() && op[0] != '#') {
            log("testctl: unknown command '%s'", op.c_str());
        }
    }
    return g_wait > 0;
}

}  // namespace

void shot(const char* path, bool ui) {      // from inside a tick that lasts (stage_two.inl): the next picture into a file
    std::lock_guard<std::mutex> lk(g_shot_mx);
    g_shot_path = path;
    g_shot_ui = ui;
    g_shot_map = -2;
    g_shot_done = false;
}

void install() {
    if (!cfg_testing()) return;
    g_cmd = std::wstring(module_dir()) + L"\\trr_cmd.txt";
    g_done = std::wstring(module_dir()) + L"\\trr_cmd.done";
    DeleteFileW(g_cmd.c_str());
    DeleteFileW(g_done.c_str());
    wchar_t win[64] = L"";
    const std::wstring ini = std::wstring(module_dir()) + L"\\trr_test.ini";
    if (GetPrivateProfileStringW(L"test", L"window", L"", win, 64, ini.c_str()) > 0 &&
        swscanf_s(win, L"%d,%d,%d,%d", &g_win[0], &g_win[1], &g_win[2], &g_win[3]) == 4 && g_win[2] >= 160 && g_win[3] >= 120) {
        background_window() = true;
        if (!remote_mouse_isolate(g_win[2], g_win[3])) {
            // Do not let an unattended launcher send Enter into an unprotected game.
            log("testctl: mouse isolation unavailable, background commands disabled");
            return;
        }
    }
    const std::wstring focus = std::wstring(module_dir()) + L"\\trr_focus.txt";
    FILE* ff = nullptr;
    if (_wfopen_s(&ff, focus.c_str(), L"r") == 0 && ff) {
        unsigned long long h = 0;
        if (fscanf_s(ff, "%llu", &h) == 1 && h) {
            g_give_back = reinterpret_cast<HWND>(static_cast<uintptr_t>(h));
            g_give_until = GetTickCount64() + kGiveBackMs;
        }
        fclose(ff);
        DeleteFileW(focus.c_str());
    }
    auto** slot = reinterpret_cast<SwapFn*>(reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr)) + EXE_IAT_SWAPBUFFERS);
    DWORD old = 0;
    if (*slot && VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old)) {
        g_swap = *slot;
        *slot = &swap_hook;
        VirtualProtect(slot, sizeof(void*), old, &old);
    } else {
        log("testctl: SwapBuffers not hooked: no pictures");
    }
    g_on = true;
    log("testctl: on (trr_test.ini): commands from %ls; the window %s", g_cmd.c_str(),
        background_window() ? "kept where [test] window= says" : "where the game puts it");
}

DashKey dash_key() { return g_dash_poll; }

uint32_t poll(uint32_t flags, void* block) {
    if (!g_on) return flags;
    if (!g_busy) {
        FILE* f = nullptr;
        if (_wfopen_s(&f, g_cmd.c_str(), L"rb") == 0 && f) {
            std::string text;
            char buf[4096];
            size_t n;
            while ((n = fread(buf, 1, sizeof buf, f)) > 0) text.append(buf, n);
            fclose(f);
            DeleteFileW(g_cmd.c_str());
            DeleteFileW(g_done.c_str());
            std::istringstream in(text);
            std::string line;
            while (std::getline(in, line)) {
                while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
                if (!line.empty()) g_queue.push_back(line);
            }
            g_ran = 0;
            g_wait = 0;
            g_busy = true;
        }
    }
    if (g_busy && !run_queue()) {
        g_busy = false;
        write_done();
    }
    if (g_sweep.left) {
        if (!block || !game_in_level() || tr1::level()!=0) {
            g_sweep.left=0;
        } else {
            auto* view=reinterpret_cast<int16_t*>(static_cast<uint8_t*>(block)+4);
            g_sweep.step(view[0],view[tr1::CAMERA_INPUT_PITCH/2]);
            view[1]=view[0];
            view[6]=view[tr1::CAMERA_INPUT_PITCH/2];
        }
    }
    g_dash_poll = g_keys_left > 0 ? g_dash : DashKey::None;
    if (g_keys_left > 0) {
        --g_keys_left;
        flags |= g_keys;
        if (block) {
            int16_t* axes = static_cast<int16_t*>(block);
            axes[0] = g_test_axes[0];
            axes[1] = g_test_axes[1];
        }
    }
    g_trace.step(flags, static_cast<const int16_t*>(block));
    return flags;
}

}  // namespace testctl
}  // namespace trmod
