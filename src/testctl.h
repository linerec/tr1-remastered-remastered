// The test channel: drives the game from a file while its window stays small and in the background, so a test does
// not take the keyboard or the screen from whoever works on the PC. On only with a trr_test.ini next to the DLL.
//
// It works in the game's input poll (gate.cpp), which every game loop calls: once a tick (30 a second) in a level, once
// a frame on the title, in the ring inventory, on the statistics. "polls" below count those calls.
// <dir>\trr_cmd.txt (written whole, e.g. as a .tmp and renamed): one command a line, run in order from the next poll.
//   hold <keys> <polls>    keys held for that many polls, from now on: names joined by '+' (fwd back left right jump
//                          draw action walk look stepl stepr roll inv enter esc) or a hex mask
//                          optional trailing axis pair X Y (-256..256), defaults to 0 0
//                          under water Modern Controls turn her towards the view only with an axis: hold fwd 90 0 256
//                          shift, rshift or vkey also exercise Dash, never injected into the OS
//   sweep <polls> <period> <yaw> <low> <high>   Home: pan +/- yaw degrees about the current heading,
//                          pitch low..high degrees (positive up). Runs alongside hold. sweep 0 cancels.
//   release                no keys held
//   picture classic|modern the picture of 1996 or the remastered one, as the player's F1 has it. The game may keep it: end with modern
//   wait <polls>           the next command waits that long
//   film watch <name>      at Home: a film of ours, by the old one's name (SNOW) or its place (mountain_gate), though none is due (film_loop.h)
//   until <level> [polls]  the next command waits until that level is live and she is in it for 45 polls, or so many (24: another game is on); 2400 at most
//   tp <x> <y> <z> <room> <yaw degrees>     Lara there (ItemNewRoom), the camera just above her
//   feature <name> 0|1     one of the mod's things on or off for this test, by its section in trr.ini (rock is Graphics, god, camera ...)
//   follow <item> <polls> [dx dy dz]  Home test camera. Optional world offset from feet.
//                                    -1 selects the player, 0 polls stops the camera.
//   beside <item> <side>   position beside a Home road vehicle (84..129, right 1 or left -1)
//   rope in|roof <second>  into or onto the cable car's cabin that is nearest to that second of its round
//   alarm                 nearby disturbance for the Home crowd (no inventory or quest changes)
//   town props              log loose props, ground probes and cable samples (Home only)
//   town frame <shot> <ms>  hold a shot inside an active timed talk (town resume restarts the line, town wrap ends it)
//   town chat <text>      open the nearby resident editor with a UTF-8 question (wait a tick before send)
//   town menu             open the resident memory settings
//   town up/down/left/right/send/close   one editor action without touching the keyboard
//   town traffic           log the active Home circuits, position, yaw, speed, wait and driver per car
//   town weather auto|clear|rain|wet   Home weather for this test session
//   town weather snow | choose clear|rain|snow|auto | hour auto|morning|noon|evening|night   the player's choices (weather.h)
//   town time HH:MM       advance to that borough time (00:00 through 23:59, next day if earlier)
//   town later/day/week   advance only the isolated borough clock by three hours, a day or a week
//   town checkpoint       write, validate and remove a temporary test memory file
//   gate shut|open|slowly|auto   the two great leaves of the caves' entrance on the hill (home_gate.h)
//   gesture <name>        play a [lara] gesture from the level's quest while standing
//   playclip mot <name> [start_frame]   play a GYM.MOT clip on Lara (via home_draw slot 1409)
//   playclip pdp <anim_id> [start_frame] play a 15-mesh PDP animation on Lara
//   playclip stop                       stop test clip playback and return Lara to idle (103)
//   cam orbit <yaw_deg> <pitch_deg> <dist> [target lara|veh <inst>]
//                                       fixed test orbit camera around target until `cam off`
//                                       (yaw 0=behind, +90=right/driver, -90=left, 180=front; pitch>0 above)
//   cam off                             disable the test orbit camera and restore normal camera
//   veh road <1..5>       queue the same Home trip as Cheats > Driving checkpoints
//   veh <subcommand>      vehicle runtime test commands (spawn, cash, damage, burn, aim_shot, drive, bail, exit, state)
//   mapclick <x> <y>  click at client pixels on the next big shotmap (-1 -1 clears)
//   map <step>, <step> ...   plays the real map, its own ticks, for a window far off the desktop: size <w> <h>, open, close,
//                          wait <ms>, zoom <notches>, drag <x> <y>, pan <1 up|2 down|4 left|8 right|0>, point <x> <y>, pin,
//                          wipe, centre, next, light <0|1|2>, mini <0|1>, shot <file.png>, time <words>, end. The game stands
//                          still while it is open, this channel too: open and close belong in one line
//   shotmap <n> <file.png> map from its live state, 0 Lara, 1..n objective, -1 minimap
//   shotui <file.png>     the game frame plus the current quest overlay rendered from its state
//   shot <file.png>        the next frame as the game shows it (after Rough Rock's finish), read back from GL
// The file is taken (deleted) when read; when every command has run, <dir>\trr_cmd.done holds
// "done <n> level <level> lara <x> <y> <z> <room> <yaw degrees>" (lara 0 0 0 -1 0 without her).
// trr_test.ini [test] window=x,y,w,h (optional): keep the window there without activating it.
// This also isolates mouse look from the desktop and disables the interactive overlay input hooks.
//   cafe reserve|hush|wait 0|1, cut, drip, who   what a staged scene asks of the Copper Kettle; who: who is in the room she is in
//   mouseinfo              log counts of virtual reads and suppressed cursor operations (no positions)
// <dir>\trr_focus.txt (optional, read at start): the window handle (decimal) that was in front when the test started
// the game; the game takes the front when it starts and gives it back there during its first 30 seconds.
#pragma once
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

namespace trmod {
namespace testctl {

// Drive the same camera inputs as a mouse turn, before movement and camera
// collision. No desktop events. One period is a complete left/right cycle.
struct ViewSweep {
    int left=0, period=0, span=0, low=0, high=0;
    int age=0, centre=0;
    bool read(std::istream& in) {
        *this={};
        int n=0;
        if (!(in >> n)) return false;
        if (n==0) return true;
        if (!(in >> period >> span >> low >> high) || n<0 || n>3600 ||
            period<8 || period>3600 || span<0 || span>180 || low < -75 || high>75 || high<low)
            return false;
        left=n;
        return true;
    }
    void step(int16_t& yaw, int16_t& pitch) {
        if (!left) return;
        if (!age) centre=yaw;
        const double angle=6.283185307179586*(age%period)/period;
        const double units=65536.0/360.0;
        yaw=static_cast<int16_t>(centre+int(std::lround(units*span*std::sin(angle))));
        pitch=static_cast<int16_t>(std::lround(units*(low+(high-low)*0.5*(1-std::cos(angle)))));
        ++age;
        --left;
    }
};

// sea FILE | sea own : the sea's colour is compiled again from the words of FILE (home_ocean_glsl.h kFs) while the game runs; "sea dump FILE" writes them there.
inline std::string& sea_file() { static std::string f; return f; }
inline std::atomic<int>& sea_turn() { static std::atomic<int> n{0}; return n; }     // 1 read, 2 write, 3 back to its own

// burst N PATH: next N presented frames in one file. Each record is
// uint32 width, height, uint64 uptime_ms, then bottom-up RGBA8 pixels.
// Use with a small test window. Recording does not block the input queue.
inline std::atomic<int>& burst_left() { static std::atomic<int> n{0}; return n; }

// Background testing at native resolution: the driver can block an
// occluded window for 250 ms per swap. "offscreen 1" renders and captures
// without presenting to the desktop. "offscreen 0" resumes normal swaps.
inline std::atomic<bool>& offscreen() { static std::atomic<bool> on{false}; return on; }

// weather gap N: drop the reported HD flag for N weather observations.
// The real flag, room submissions and graphics mode remain untouched.
inline std::atomic<int>& weather_gap() { static std::atomic<int> n{0}; return n; }

// rooms near N | normal | off: draw every outdoor room within N blocks of the camera that is in view, over what the
// portals show (N 1..64); the usual list; the portals alone. A picture that changes with "near" shows a room missing
// from the list, or two rooms with their own idea of the same ground. "rooms list" logs the next frame's rooms.
inline std::atomic<int>& room_mode() { static std::atomic<int> n{0}; return n; }
inline std::atomic<bool>& room_list() { static std::atomic<bool> on{false}; return on; }

// camtrace N: record the next N rendered views in the test log, up to 1200.
inline std::atomic<int>& camera_samples() { static std::atomic<int> count{0}; return count; }

void install();   // proxy init, before the mods: the SwapBuffers hook (rock's then goes around it)
// The game's input poll returned `flags` (gate.cpp, block: its axes block): the commands run, the keys held are added.
uint32_t poll(uint32_t flags, void* block);

// The keys a `hold` names ("fwd+jump", "0x11"), or false.
enum class DashKey { None, Left, Right, V };
DashKey dash_key();    // only the current poll, separate from the 32 game bits
inline bool parse_keys(const std::string& s, uint32_t& out, DashKey* dash = nullptr) {
    if (dash) *dash = DashKey::None;
    struct K { const char* name; uint32_t bits; };
    static const K k[] = {{"fwd", 0x1}, {"back", 0x2}, {"left", 0x4}, {"right", 0x8}, {"jump", 0x10},
                          {"draw", 0x20}, {"action", 0x40 | 0x2000000}, {"walk", 0x80}, {"look", 0x200},
                          {"stepl", 0x400}, {"stepr", 0x800}, {"roll", 0x1000}, {"inv", 0x100},
                          {"enter", 0x100000}, {"esc", 0x200000}};
    out = 0;
    if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        char* end = nullptr;
        out = static_cast<uint32_t>(strtoul(s.c_str() + 2, &end, 16));
        return end && *end == 0;
    }
    size_t at = 0;
    while (at <= s.size()) {
        size_t plus = s.find('+', at);
        if (plus == std::string::npos) plus = s.size();
        const std::string name = s.substr(at, plus - at);
        bool found = false;
        if (dash && (name == "shift" || name == "rshift" || name == "vkey")) {
            if (*dash != DashKey::None) return false;
            *dash = name == "shift" ? DashKey::Left : name == "rshift" ? DashKey::Right : DashKey::V;
            found = true;
        }
        for (const K& e : k)
            if (name == e.name) {
                out |= e.bits;
                found = true;
            }
        if (!found) return false;
        at = plus + 1;
    }
    return true;
}

// A PNG of w x h RGBA pixels, rows from the top (stored, not compressed: quick and simple).
inline void png_encode(int w, int h, const uint8_t* rgba, std::vector<uint8_t>& out) {
    auto crc_table = [] {
        static uint32_t t[256];
        for (uint32_t n = 0; n < 256; ++n) {
            uint32_t c = n;
            for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[n] = c;
        }
        return t;
    };
    static const uint32_t* const tab = crc_table();
    auto put32 = [&](uint32_t v) {
        for (int i = 3; i >= 0; --i) out.push_back(static_cast<uint8_t>(v >> (i * 8)));
    };
    auto chunk = [&](const char* type, const std::vector<uint8_t>& data) {
        put32(static_cast<uint32_t>(data.size()));
        const size_t start = out.size();
        out.insert(out.end(), type, type + 4);
        out.insert(out.end(), data.begin(), data.end());
        uint32_t c = 0xFFFFFFFFu;
        for (size_t i = start; i < out.size(); ++i) c = tab[(c ^ out[i]) & 0xFF] ^ (c >> 8);
        put32(c ^ 0xFFFFFFFFu);
    };
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    out.assign(sig, sig + 8);
    std::vector<uint8_t> ihdr;
    for (uint32_t v : {static_cast<uint32_t>(w), static_cast<uint32_t>(h)})
        for (int i = 3; i >= 0; --i) ihdr.push_back(static_cast<uint8_t>(v >> (i * 8)));
    const uint8_t rest[5] = {8, 6, 0, 0, 0};   // 8 bits, RGBA
    ihdr.insert(ihdr.end(), rest, rest + 5);
    chunk("IHDR", ihdr);
    std::vector<uint8_t> raw;
    raw.reserve(static_cast<size_t>(h) * (w * 4 + 1));
    for (int y = 0; y < h; ++y) {
        raw.push_back(0);
        raw.insert(raw.end(), rgba + static_cast<size_t>(y) * w * 4, rgba + static_cast<size_t>(y + 1) * w * 4);
    }
    std::vector<uint8_t> z = {0x78, 0x01};
    uint32_t a = 1, b = 0;
    for (uint8_t v : raw) {
        a = (a + v) % 65521;
        b = (b + a) % 65521;
    }
    for (size_t at = 0; at < raw.size() || at == 0; at += 65535) {
        const size_t n = raw.size() - at < 65535 ? raw.size() - at : 65535;
        z.push_back(at + n >= raw.size() ? 1 : 0);
        z.push_back(static_cast<uint8_t>(n));
        z.push_back(static_cast<uint8_t>(n >> 8));
        z.push_back(static_cast<uint8_t>(~n));
        z.push_back(static_cast<uint8_t>(~n >> 8));
        z.insert(z.end(), raw.begin() + at, raw.begin() + at + n);
        if (raw.empty()) break;
    }
    const uint32_t adler = (b << 16) | a;
    for (int i = 3; i >= 0; --i) z.push_back(static_cast<uint8_t>(adler >> (i * 8)));
    chunk("IDAT", z);
    chunk("IEND", {});
}

// ---------------------------------------------------------------------------
// Test-only orbit camera (`cam orbit` / `cam off`) & `playclip` parsers
// ---------------------------------------------------------------------------
enum class CamCmdKind : uint8_t { Invalid = 0, Orbit, Off };
enum class CamTargetKind : uint8_t { Lara = 0, Vehicle = 1 };

struct CamCmd {
    CamCmdKind    kind        = CamCmdKind::Invalid;
    CamTargetKind target      = CamTargetKind::Lara;
    int           veh_inst_id = -1;
    float         yaw_deg     = 0.0f;
    float         pitch_deg   = 15.0f;
    float         dist        = 1600.0f;
};

// Parse remainder after `cam`:
//   off
//   orbit <yaw_deg> <pitch_deg> <dist> [target lara | target veh <inst> | lara | veh <inst>]
inline bool parse_cam_command(const char* args, CamCmd& out) {
    out = CamCmd{};
    if (!args) return false;
    std::istringstream in(args);
    std::string sub;
    if (!(in >> sub)) return false;
    if (sub == "off") {
        std::string extra;
        if (in >> extra) return false;
        out.kind = CamCmdKind::Off;
        return true;
    }
    if (sub != "orbit") return false;
    double yaw = 0.0, pitch = 0.0, dist = 0.0;
    if (!(in >> yaw >> pitch >> dist)) return false;
    if (!std::isfinite(yaw) || !std::isfinite(pitch) || !std::isfinite(dist) || dist < 120.0 || dist > 600000.0) {
        return false;
    }
    if (pitch < -85.0) pitch = -85.0;
    if (pitch >  85.0) pitch =  85.0;

    out.kind = CamCmdKind::Orbit;
    out.yaw_deg = static_cast<float>(yaw);
    out.pitch_deg = static_cast<float>(pitch);
    out.dist = static_cast<float>(dist);
    out.target = CamTargetKind::Lara;

    std::string tok;
    if (in >> tok) {
        if (tok == "target") {
            if (!(in >> tok)) return false;
        }
        if (tok == "lara") {
            out.target = CamTargetKind::Lara;
        } else if (tok == "veh") {
            int inst = -1;
            if (!(in >> inst) || inst < 0) return false;
            out.target = CamTargetKind::Vehicle;
            out.veh_inst_id = inst;
        } else {
            return false;
        }
        std::string extra;
        if (in >> extra) return false;
    }
    return true;
}

// Orbit camera eye in TR1 world space (Y down; yaw_deg 0=behind target, +90=right/driver side,
// -90=left side, 180=front looking back at target; pitch_deg>0 elevates camera above target).
inline void compute_orbit_eye(float tx, float ty, float tz, float target_yaw_rad,
                              float yaw_deg, float pitch_deg, float dist,
                              float& out_ex, float& out_ey, float& out_ez) {
    constexpr float kPiC = 3.14159265358979323846f;
    const float a = yaw_deg * (kPiC / 180.0f);
    float p = pitch_deg;
    if (p < -85.0f) p = -85.0f;
    if (p >  85.0f) p =  85.0f;
    const float pr = p * (kPiC / 180.0f);
    const float horiz = dist * std::cos(pr);
    const float lx = horiz * std::sin(a);
    const float ly = -dist * std::sin(pr);
    const float lz = -horiz * std::cos(a);
    const float cs = std::cos(target_yaw_rad);
    const float sn = std::sin(target_yaw_rad);
    out_ex = tx + cs * lx + sn * lz;
    out_ey = ty + ly;
    out_ez = tz - sn * lx + cs * lz;
}

enum class PlayclipKind : uint8_t { Invalid = 0, Mot, Pdp, Stop };

struct PlayclipCmd {
    PlayclipKind kind        = PlayclipKind::Invalid;
    char         clip_name[64] = {};
    int          anim_id     = -1;
    int          start_frame = 0;
};

// Parse remainder after `playclip`:
//   mot <clip_name> [start_frame]
//   pdp <anim_id> [start_frame]
//   stop
inline bool parse_playclip_command(const char* args, PlayclipCmd& out) {
    out = PlayclipCmd{};
    if (!args) return false;
    std::istringstream in(args);
    std::string sub;
    if (!(in >> sub)) return false;
    if (sub == "stop") {
        std::string extra;
        if (in >> extra) return false;
        out.kind = PlayclipKind::Stop;
        return true;
    }
    if (sub == "mot") {
        std::string name;
        if (!(in >> name) || name.empty() || name.size() >= sizeof(out.clip_name)) return false;
        int sf = 0;
        if (in >> sf) {
            if (sf < 0) return false;
        } else if (!in.eof()) {
            return false;
        }
        std::string extra;
        if (in >> extra) return false;
        out.kind = PlayclipKind::Mot;
        std::memcpy(out.clip_name, name.c_str(), name.size() + 1);
        out.start_frame = sf;
        return true;
    }
    if (sub == "pdp") {
        int aid = -1;
        if (!(in >> aid) || aid < 0 || aid > 4096) return false;
        int sf = 0;
        if (in >> sf) {
            if (sf < 0) return false;
        } else if (!in.eof()) {
            return false;
        }
        std::string extra;
        if (in >> extra) return false;
        out.kind = PlayclipKind::Pdp;
        out.anim_id = aid;
        out.start_frame = sf;
        return true;
    }
    return false;
}

// Pure wait-tick helper used by run_queue() so solo/trailing `wait N` waits all N polls.
// Returns true if the current poll is consumed by waiting (caller returns true without finishing).
inline bool wait_tick_consume(int& pending_wait) {
    if (pending_wait > 0) {
        --pending_wait;
        return true;
    }
    return false;
}

inline bool wait_command_begin(int& pending_wait, int ticks) {
    if (ticks <= 0) return false;
    pending_wait = ticks - 1;
    return true;
}

}  // namespace testctl
}  // namespace trmod
