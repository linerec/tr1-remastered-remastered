// Offline test for keys.cpp: the name of a key as the game's own bindings and the device touched last have it. The table
// is the one tomb123.exe starts with (its 0x793C0), laid where the interface table keeps it.
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <string>

#include "../src/common.h"
#include "../src/game_tr1.h"
#include "../src/keys.h"
#include "../src/dash_input.h"

namespace trmod {
uint8_t* g_base = nullptr;
bool game_focused() { return g_base != nullptr; }
}
using namespace trmod;
using namespace trmod::keys;

static int g_bad = 0;
static void check(bool ok, const char* what) {
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_bad;
}
static const int32_t kDefault[28][3] = {
    {0x1, 0x02, 0x6A}, {0x2, 0x03, 0x6B}, {0x4, 0x00, 0x68}, {0x8, 0x01, 0x69}, {0x80, 0x08, 0x61}, {0x10, 0x0A, 0x5E}, {0x40, 0x09, 0x5C},
    {0x20, 0x04, 0x5F}, {0x200, 0x2A, 0x60}, {0x1000, 0x58, 0x5D}, {0x80000, 0x50, 0x75}, {0x20000000, 0x51, 0x66}, {0x40000000, 0x4E, 0x67},
    {0x2000000, 0x6C, 0x64},
    {0x1, 0x2B, 0x6A}, {0x2, 0x27, 0x6B}, {0x4, 0x15, 0x68}, {0x8, 0x18, 0x69}, {0x80, 0x0A, 0x5E}, {0x10, 0x04, 0x5C}, {0x40, 0x19, 0x5F},
    {0x20, 0x6D, 0x66}, {0x200, 0x6E, 0x65}, {0x1000, 0x09, 0x5D}, {0x80000, 0x1A, 0x75}, {0x20000000, 0x17, 0x60}, {0x40000000, 0x08, 0x64},
    {0x2000000, 0x6C, 0x67}};
static uint8_t iface[0x1000];
static void word(uint32_t at, uint32_t v) { memcpy(iface + at, &v, 4); }
static Table table(int device, uint32_t flags) {
    memset(iface, 0, sizeof iface);
    memcpy(iface + tr1::IFACE_BINDINGS, kDefault, sizeof kDefault);
    word(tr1::IFACE_PAD_SCHEME, uint32_t(device));
    word(tr1::IFACE_FLAGS, flags);
    return read(iface);
}
static std::wstring name(const Table& t, Key k) {
    const Cap c = cap(t, k);
    static const wchar_t* const shape[] = {L"", L"", L"", L"<cross>", L"<ring>", L"<square>", L"<triangle>", L"<u>", L"<d>", L"<l>", L"<r>", L"<ud>", L"<lr>",
                                           L"<all>", L"^", L"v", L"<", L">", L"^v", L"<>", L"<^v>", L"<mouse left>", L"<mouse right>", L"<mouse middle>", L"<roll>"};
    return c.there ? std::wstring(shape[c.shape]) + c.text : L"-";
}
static void is(const Table& t, Key k, const wchar_t* want, const char* what) {
    const std::wstring got = name(t, k);
    if (got != want) printf("      got \"%ls\", want \"%ls\"\n", got.c_str(), want);
    check(got == want, what);
}

int main() {
    const Table modern = table(5, 2), classic = table(5, 0);
    check(modern.good && modern.modern && classic.good && !classic.modern, "the table is read, and which scheme is on");
    is(modern, Use, L"E", "Modern keys: the action key is E");
    is(classic, Use, L"Ctrl", "Classic keys: it is Ctrl");
    is(modern, Jump, L"Space", "Modern: jump is Space");
    is(classic, Jump, L"Alt", "Classic: Alt");
    check(dash_input::old_default(L"V") && dash_input::old_default(L"v") && !dash_input::old_default(L"0x56")
          && !dash_input::old_default(L"X"), "migrate only the old Dash default");
    check(binding_vk(modern, Walk) == VK_MENU && binding_vk(classic, Walk) == VK_SHIFT, "Walk bindings for Dash");
    auto rebound = modern;
    rebound.row[1][4].key = 0x08;
    check(binding_vk(rebound, Walk) == VK_SHIFT && binding_vk(Table{}, Walk) == 0, "custom Walk and missing bindings");
    for (int i = 0; i < 32; ++i)
        check(dash_input::borrow_walk(i & 1, i & 2, i & 4, i & 8, i & 16) == (i == 27), "only forward + left Shift shares Walk");
    is(modern, Walk, L"Alt", "Modern: walk is Alt");
    is(classic, Walk, L"Shift", "Classic: Shift");
    is(modern, Look, L"<mouse middle>", "Modern: look is the wheel pressed");
    is(modern, Back, L"Esc", "back is Esc");
    is(modern, UpDown, L"^v", "up and down in one");
    is(modern, Around, L"<^v>", "all four in one, and not only the two at the sides");
    is(modern, LeftRight, L"<>", "the two at the sides");

    is(table(0, 2), Use, L"Y", "Xbox, Modern: Y");
    is(table(0, 0), Use, L"A", "Xbox, Classic: A");
    is(table(1, 2), Use, L"<triangle>", "PlayStation 5, Modern: the triangle");
    is(table(2, 0), Use, L"<cross>", "PlayStation 4, Classic: the cross");
    is(table(3, 2), Use, L"X", "Switch, Modern: X (where Y is on the others)");
    is(table(0, 2), Back, L"B", "Xbox: back is B");
    is(table(0, 2 | 4), Back, L"A", "and A for who has the two changed over");
    is(table(1, 2), Back, L"<ring>", "PlayStation: back is the ring");
    is(table(0, 2), UpDown, L"<ud>", "a pad: the cross up and down");
    is(table(0, 2), Garage, L"-", "a key the pad does not have has no name");
    is(table(0, 2), Space, L"A", "what Space does is the jump button on a pad");

    Table mine = table(5, 2);
    mine.row[1][6].key = 0x1B;                       // the player has made it G
    is(mine, Use, L"G", "a binding the player has changed");
    mine.row[1][6].key = 0x5F;                       // a pad's button in the key's place: never seen, but not an empty cap
    is(mine, Use, L"E", "nonsense in the key's place: E, which always works");
    memset(iface, 0, sizeof iface);
    word(tr1::IFACE_PAD_SCHEME, 5);
    is(read(iface), Use, L"E", "a table that is not one: E");

    bind(Map, 'M'); bind(Wheel, VK_MBUTTON); bind(Map, OnPad | PadRB); bind(Garage, OnPad | Shared | PadLB);
    is(modern, Map, L"M", "the mod's own keys as trr.ini has them");
    is(modern, Wheel, L"<mouse middle>", "a mouse button");
    is(table(0, 2), Map, L"RB", "and on a pad");
    is(table(1, 2), Map, L"R1", "PlayStation's name for it");
    is(table(0, 0), Map, L"-", "but not where the game has the button itself (Classic: walk)");
    is(table(0, 2), Garage, L"LB", "unless it does no harm there");

    // Back held and the cross, in both schemes; Back alone is the wheel only where the game has the right shoulder.
    bind(Wheel, OnPad | PadRB); bind(Wheel, OnPad | WithBack | PadBack); bind(Map, OnPad | WithBack | PadU); bind(Lights, OnPad | WithBack | PadR);
    bind(Horn, OnPad | Shared | PadL3);
    is(table(0, 0), Map, L"View \u2191", "Classic: the map is Back and up");
    is(table(1, 0), Lights, L"Create \u2192", "the lamps, PlayStation's name for Back");
    is(table(0, 0), Wheel, L"View", "Classic: the wheel is Back held");
    is(table(0, 2), Wheel, L"RB", "Modern: the shoulder still");
    is(table(0, 2), Horn, L"LS", "the horn is the left stick pressed");
    Table unbound = table(0, 2);
    unbound.row[1][12].button = 0x75;
    is(unbound, Horn, L"-", "but not where the game would load a save with it");
    {
        static uint8_t image[tr1::RVA_IFACE_PTR + 16];
        table(0, 0);
        uint8_t* const at = iface;
        memcpy(image + tr1::RVA_IFACE_PTR, &at, 8);
        g_base = image;
        const auto pad = [](int code, bool on) { iface[tr1::IFACE_KEYS_DOWN + code] = on; };
        const auto word_at = [](uint32_t a) { uint32_t v; memcpy(&v, iface + a, 4); return v; };
        Pad p;
        pad(PadBack, true); word(tr1::IFACE_BACK_ALONE, 1); word(tr1::IFACE_HELD_MASK, 0);      // as the game has it after the press
        tick(); p.read();
        check(back_alone() && word_at(tr1::IFACE_HELD_MASK) == 0 && !p.layer(Map), "Back alone: the game's, its inventory comes when it is let go");
        pad(PadU, true);
        tick(); p.read();
        check(p.layer(Map) && !p.layer(Lights) && down(Map) && !down(Lights), "and up: the map");
        check(!back_alone() && word_at(tr1::IFACE_HELD_MASK) == 0xFFFFFFFFu, "then no inventory, and no step forward");
        word(tr1::IFACE_HELD_MASK, 0x200101);
        tick(); p.read();
        check(!p.layer(Map) && word_at(tr1::IFACE_HELD_MASK) == 0x200101, "once, however long they are held");
        pad(PadU, false); pad(PadBack, false);
        tick(); p.read();
        pad(PadU, true);
        tick(); p.read();
        check(!p.layer(Map) && !down(Map) && word_at(tr1::IFACE_HELD_MASK) == 0x200101, "the cross without Back is the game's");
        g_base = nullptr;
    }

    check(key_named(L"use", 3) == Use && key_named(L"F6", 2) == None, "a word in braces");
    int odd = 0;
    for (int code = 0; code < kCodes; ++code) {
        const unsigned vk = vk_of_code(code);
        if (vk && !cap_of_vk(vk).there) { printf("      no name for %#x\n", vk); ++odd; }
    }
    check(!odd && vk_of_code(0x5B) == VK_BACK && vk_of_code(0x5C) == 0 && vk_of_code(200) == 0, "every key the game can bind has a name");
    printf(g_bad ? "%d FAILED\n" : "ALL PASS\n", g_bad);
    return g_bad != 0;
}
