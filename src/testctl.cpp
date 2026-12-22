// The test channel (testctl.h): commands from <dir>\trr_cmd.txt, keys held inside the game, pictures read back from GL.
#include "common.h"
#include "game_tr1.h"
#include "testctl.h"
#include "street_traffic.h"
#include "quest.h"
#include "weather.h"
#include "vehicle_render.h"
#include "editor.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

namespace trmod {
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
uint32_t g_keys = 0;       // keys held
int g_keys_left = 0;       // for so many more ticks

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
    if (offscreen().load() && background_window() && GetForegroundWindow()!=WindowFromDC(dc))
        return TRUE;
    return g_swap(dc);
}

void teleport(int x, int y, int z, int room, double yaw) {
    uint8_t* const lara = tr1::lara_item();
    uint8_t* const items = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR);
    const int rooms = *reinterpret_cast<int16_t*>(g_base + 0x420C30);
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
    double yaw = 0;
    if (uint8_t* const lara = tr1::lara_item()) {
        x = *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_X);
        y = *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Y);
        z = *reinterpret_cast<int32_t*>(lara + tr1::ITEM_POS_Z);
        room = *reinterpret_cast<int16_t*>(lara + tr1::ITEM_ROOM);
        yaw = *reinterpret_cast<uint16_t*>(lara + tr1::ITEM_ROT_Y) * 360.0 / 65536.0;
    }
    FILE* f = nullptr;
    if (_wfopen_s(&f, g_done.c_str(), L"w") == 0 && f) {
        fprintf(f, "done %d level %d lara %d %d %d %d %.0f\n", g_ran, *reinterpret_cast<int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER),
                x, y, z, room, yaw);
        fclose(f);
    }
}

// Runs commands until one waits or requests a shot. True while work, a wait, or a shot is pending.
bool run_queue() {
    if (wait_tick_consume(g_wait)) return true;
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
        } else if (op == "mouseinfo") {
            remote_mouse_test_status();
        } else if (op == "hold") {
            std::string keys;
            int ticks = 0;
            in >> keys >> ticks;
            int x=0,y=0;
            if (!(in >> x >> y)) x=y=0;
            if (x < -256 || x > 256 || y < -256 || y > 256) {
                log("testctl: hold: axes out of range");
            } else if (parse_keys(keys, g_keys)) {
                g_test_axes[0]=static_cast<int16_t>(x);
                g_test_axes[1]=static_cast<int16_t>(y);
                g_keys_left=ticks;
            }
            else log("testctl: hold: no key '%s'", keys.c_str());
        } else if (op == "release") {
            g_keys = 0;
            g_keys_left = 0;
        } else if (op == "wait") {
            int n = 0;
            if (in >> n && wait_command_begin(g_wait, n)) return true;
        } else if (op == "beside") {
            int index=0, side=1;
            auto base=*reinterpret_cast<uint8_t**>(g_base+tr1::RVA_ITEMS_PTR);
            if(in>>index>>side && street::fleet(index) && (side==1 || side==-1) && base &&
               *reinterpret_cast<int32_t*>(g_base+tr1::RVA_LEVEL_NUMBER)==0 &&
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
        } else if (op == "sky") {   // sky <hour 0..24> | clock: the light's hour, over a scene's and the player's
            std::string h;
            in >> h;
            const float hour = h == "clock" ? -1.f : static_cast<float>(std::atof(h.c_str()));
            weather::test_hour().store(hour < 0.f || hour >= 24.f ? -1.f : hour);
            log("testctl: sky %s", h.c_str());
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
        if (!block || !game_in_level() || *reinterpret_cast<int32_t*>(g_base+tr1::RVA_LEVEL_NUMBER)!=0) {
            g_sweep.left=0;
        } else {
            auto* view=reinterpret_cast<int16_t*>(static_cast<uint8_t*>(block)+4);
            g_sweep.step(view[0],view[tr1::CAMERA_INPUT_PITCH/2]);
            view[1]=view[0];
            view[6]=view[tr1::CAMERA_INPUT_PITCH/2];
        }
    }
    if (g_keys_left > 0) {
        --g_keys_left;
        flags |= g_keys;
        if (block) {
            int16_t* axes = static_cast<int16_t*>(block);
            axes[0] = g_test_axes[0];
            axes[1] = g_test_axes[1];
        }
    }
    return flags;
}

}  // namespace testctl
}  // namespace trmod
