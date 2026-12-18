// The test channel: drives the game from a file while its window stays small and in the background, so a test does
// not take the keyboard or the screen from whoever works on the PC. On only with a trr_test.ini next to the DLL.
//
// It works in the game's input poll (gate.cpp), which every game loop calls: once a tick (30 a second) in a level, once
// a frame on the title, in the ring inventory, on the statistics. "polls" below count those calls.
// <dir>\trr_cmd.txt (written whole, e.g. as a .tmp and renamed): one command a line, run in order from the next poll.
//   hold <keys> <polls>    keys held for that many polls, from now on: names joined by '+' (fwd back left right jump
//                          draw action walk look stepl stepr roll inv enter esc) or a hex mask
//   release                no keys held
//   wait <polls>           the next command waits that long
//   tp <x> <y> <z> <room> <yaw degrees>     Lara there (ItemNewRoom), the camera just above her
//   follow <item> <polls> [dx dy dz]  Home test camera. Optional world offset from feet.
//                                    -1 selects the player, 0 polls stops the camera.
//   beside <item> <side>   position beside a Home road vehicle (84..129, right 1 or left -1)
//   alarm                 nearby disturbance for the Home crowd (no inventory or quest changes)
//   town frame <shot> <ms>  hold a shot inside an active timed talk (town resume restarts the line, town wrap ends it)
//   town chat <text>      open the nearby resident editor with a UTF-8 question (wait a tick before send)
//   town menu             open the resident memory settings
//   town up/down/left/right/send/close   one editor action without touching the keyboard
//   town weather auto|clear|rain|wet   Home weather for this test session
//   town weather snow | choose clear|rain|snow|auto | hour auto|morning|noon|evening|night   the player's choices (weather.h)
//   town time HH:MM       advance to that borough time (00:00 through 23:59, next day if earlier)
//   town later/day/week   advance only the isolated borough clock by three hours, a day or a week
//   town checkpoint       write, validate and remove a temporary test memory file
//   gesture <name>        play a [lara] gesture from the level's quest while standing
//   shotmap <n> <file.png> map from its live state, 0 Lara, 1..n objective, -1 minimap
//   shotui <file.png>     the game frame plus the current quest overlay rendered from its state
//   shot <file.png>        the next frame as the game shows it (after Rough Rock's finish), read back from GL
// The file is taken (deleted) when read; when every command has run, <dir>\trr_cmd.done holds
// "done <n> level <level> lara <x> <y> <z> <room> <yaw degrees>" (lara 0 0 0 -1 0 without her).
// trr_test.ini [test] window=x,y,w,h (optional): the game window is kept there, never activated.
// <dir>\trr_focus.txt (optional, read at start): the window handle (decimal) that was in front when the test started
// the game; the game takes the front when it starts and gives it back there during its first 30 seconds.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace trmod {
namespace testctl {

void install();   // proxy init, before the mods: the SwapBuffers hook (rock's then goes around it)
// The game's input poll returned `flags` (gate.cpp, block: its axes block): the commands run, the keys held are added.
uint32_t poll(uint32_t flags, void* block);

// The keys a `hold` names ("fwd+jump", "0x11"), or false.
inline bool parse_keys(const std::string& s, uint32_t& out) {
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

}  // namespace testctl
}  // namespace trmod
