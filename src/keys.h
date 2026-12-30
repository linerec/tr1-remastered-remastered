// What a key is called just now, and whether it is held: one answer for every prompt, hint and panel of the mod.
//
// The game keeps its own table of bindings in its interface table (game_tr1.h, IFACE_BINDINGS): two schemes (0 Classic,
// 1 Modern) of 14 rows {input bit, key, button}, a key or button being a number of the game's own list. It also keeps
// which of them are down (IFACE_KEYS_DOWN, a byte each: keys, mouse buttons and the buttons of any pad it knows), and
// which kind of device was touched last (IFACE_PAD_SCHEME). So a prompt says "Ctrl" to somebody who plays with the
// Classic keys, "E" to somebody with the Modern ones, whatever they made of it in the game's options, and the pad's own
// button to somebody who holds a pad.
//
// In any text the drawing knows a word in braces is a key: "{use}  Drive", "{up}{down}  Choose". Words it does not know
// are drawn as they are: "{F6}".
#pragma once
#include <cstdint>
#include <string>

namespace trmod {
namespace keys {

enum Key {
    None,
    Use,          // the action key of the bindings; the mod takes E as well
    Back,         // Esc; on a pad what cancels in the game
    Jump, Walk, Look, Draw, Fire, Roll, Sprint,
    Up, Down, Left, Right,      // the arrows; the cross of a pad
    UpDown, LeftRight, Around,  // two or four of them in one cap (names only)
    Enter, Space,               // Enter: also a pad's confirming button. Space: also a pad's jump
    Map, Wheel, Menu, Features, Dash, Torch,     // the mod's own, bind()
    Garage, Lights, Horn, Station, Pager,        // in a vehicle; and what is in her pocket
    Reset, Click, MouseWheel, Signal,  // closed line only
    Count
};
enum Device { Xbox, PlayStation, Switch, Keyboard };
enum Shape { Plain, Round, Pill, Cross, Ring, Square, Triangle, PadUp, PadDown, PadLeft, PadRight, PadUpDown, PadLeftRight,
             PadAll, ArrowUp, ArrowDown, ArrowLeft, ArrowRight, ArrowUpDown, ArrowLeftRight, ArrowAround, MouseLeft, MouseRight, MouseMiddle, MouseRoll };
struct Cap {
    Shape shape = Plain;
    wchar_t text[16] = L"";                      // Plain, Round, Pill: what stands on it
    bool there = false;                          // false: this device has no such key
};

// The game's numbers (the interface table's bytes 0x6D0 on, or a test's copy).
constexpr int kCodes = 117, kRows = 14;
struct Table {
    int device = 5;                              // 0 Xbox, 1 and 2 PlayStation, 3 Switch, 5 keys and mouse
    bool modern = true, swapped = false;         // swapped: B confirms, A cancels
    struct Row { uint32_t bit; int key, button; } row[2][kRows] = {};
    bool good = false;                           // it looks like the table it should be
};
Table read(const uint8_t* interface_table);
Cap cap(const Table& t, Key k);                  // for the device of the table
unsigned binding_vk(const Table& t, Key k);      // keyboard binding, even when the last device was a pad
unsigned binding_vk(Key k);
unsigned vk_of_code(int code);                   // Windows' number for the game's, 0: none (a pad's button)
Cap cap_of_vk(unsigned vk);
Key key_named(const wchar_t* word, int n);       // "use" -> Use; None if it is no such word

// In the game. Any thread but where it says so.
void tick();                                     // game thread, once a tick
void pump();                                     // game thread, instead, while the game is held: only its own loop reads the pads
// The mod's own keys, from trr.ini. OnPad | PadRB: a button of the pad, for as long as the game's bindings leave it free;
// with Shared also when they do not (what the game does with it does no harm there). OnPad | WithBack | PadU: that part of the cross
// while Back (View, Share, -) is held, which the game leaves free in both schemes; PadBack itself there: Back held alone.
constexpr unsigned OnPad = 0x10000, Shared = 0x20000, WithBack = 0x40000;
void bind(Key k, unsigned vk);
Device device();
Cap cap(Key k);
Cap cap(const wchar_t* word, int n);             // a word in braces
bool down(Key k);                                // held, on the keys or on the pad, with the game in front
bool pad_down(int code);                         // a pad's button by the game's number (0x5C A ... 0x6B the cross, down)
enum PadCode { PadA = 0x5C, PadB, PadX, PadY, PadLB, PadRB, PadBack, PadStart, PadL3, PadR3, PadLT, PadRT, PadL, PadR, PadU, PadD };

// The buttons of a pad, once a tick of whoever looks: what is held, what has just been pressed, what has been tapped.
struct Pad {
    uint32_t was = 0, now = 0;
    uint64_t since[16] = {}, up[16] = {};            // when each was pressed, and let go
    uint64_t at = 0;
    static constexpr uint32_t bit(int code) { return 1u << (code - PadA); }
    void read();
    bool layer(Key k) const;                         // pressed just now with Back held, as bind() has it
    bool held(int code, unsigned ms = 0) const { return (now & bit(code)) != 0 && at - since[code - PadA] >= ms; }
    bool hit(int code) const { return (now & ~was & bit(code)) != 0; }
    bool tapped(int code) const { return (was & ~now & bit(code)) != 0 && at - since[code - PadA] < Tap; }
    static constexpr unsigned Tap = 230;             // milliseconds; held longer it is no tap
};
bool ours(Key k, int code);                          // that button of the pad is this key of the mod just now
// Back was held for something of the mod's: letting go of it opens no inventory, and what is held now does nothing in the game.
// Any thread; done on the game's own, as the game does with its own chords. The cross with Back is seen to in tick().
void taken();
bool back_alone();                                   // Back is held, and nothing has been pressed with it yet (a level is played)
// A stick, -1..1, y up, nothing in the middle. false: no pad in use.
bool stick(bool right, float* x, float* y);
// What to call a key where only letters can be drawn: `keyboard` as it stands, or that button of the pad in use.
std::wstring name(const wchar_t* keyboard, int pad_code);

// Presses of a panel, for whoever has its keys: once a tick or a frame. What was down when it began does not count.
struct Presses {
    uint32_t was = ~0u;
    bool hit(Key k) const { return (fresh >> k) & 1u; }
    void read();
    uint32_t fresh = 0;
};

}  // namespace keys
}  // namespace trmod
