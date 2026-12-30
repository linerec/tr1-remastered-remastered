// See keys.h. read() and the caps are pure (test/keys_test.cpp gives them a copy of the game's table).
#include <windows.h>

#include <atomic>
#include <cstring>
#include <cwchar>

#include "common.h"
#include "engine.h"
#include "keys.h"

namespace trmod {
namespace keys {
namespace {

// tomb123.exe 0x91410: Windows' number for each of the game's; its window procedure looks a pressed key up there. The
// buttons of a pad (0x5C..0x6B) have none, the mouse is 0x6C (left), 0x6D (right), 0x6E (middle).
constexpr uint8_t kVk[kCodes] = {
    0x25, 0x27, 0x26, 0x28, 0x20, 0x09, 0x0D, 0x1B, 0x10, 0x11, 0x12, '0',  '1',  '2',  '3',  '4',  '5',  '6',  '7',  '8',
    '9',  'A',  'B',  'C',  'D',  'E',  'F',  'G',  'H',  'I',  'J',  'K',  'L',  'M',  'N',  'O',  'P',  'Q',  'R',  'S',
    'T',  'U',  'V',  'W',  'X',  'Y',  'Z',  0x60, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6B, 0x6D, 0x6A,
    0x6F, 0x6E, 0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x7B, 0xBD, 0xBB, 0xDB, 0xDD, 0xBF, 0xDC,
    0xBC, 0xBE, 0xC0, 0xBA, 0xDE, 0x21, 0x22, 0x24, 0x23, 0x2E, 0x2D, 0x08};

Cap plain(const wchar_t* s, Shape shape = Plain) {
    Cap c;
    c.shape = shape;
    c.there = true;
    wcsncpy_s(c.text, s, _TRUNCATE);
    return c;
}
Cap picture(Shape s) {
    Cap c;
    c.shape = s;
    c.there = true;
    return c;
}

Cap cap_of_button(int device, int code) {
    const bool sony = device == 1 || device == 2, nintendo = device == 3;
    switch (code) {
        case PadA: return sony ? picture(Cross) : plain(nintendo ? L"B" : L"A", Round);
        case PadB: return sony ? picture(Ring) : plain(nintendo ? L"A" : L"B", Round);
        case PadX: return sony ? picture(Square) : plain(nintendo ? L"Y" : L"X", Round);
        case PadY: return sony ? picture(Triangle) : plain(nintendo ? L"X" : L"Y", Round);
        case PadLB: return plain(sony ? L"L1" : nintendo ? L"L" : L"LB", Pill);
        case PadRB: return plain(sony ? L"R1" : nintendo ? L"R" : L"RB", Pill);
        case PadLT: return plain(sony ? L"L2" : nintendo ? L"ZL" : L"LT", Pill);
        case PadRT: return plain(sony ? L"R2" : nintendo ? L"ZR" : L"RT", Pill);
        case PadL3: return plain(sony ? L"L3" : L"LS", Round);
        case PadR3: return plain(sony ? L"R3" : L"RS", Round);
        case PadBack: return plain(device == 1 ? L"Create" : sony ? L"Share" : nintendo ? L"\u2212" : L"View", Pill);
        case PadStart: return plain(sony ? L"Options" : nintendo ? L"+" : L"Menu", Pill);
        case PadL: return picture(PadLeft);
        case PadR: return picture(PadRight);
        case PadU: return picture(PadUp);
        case PadD: return picture(PadDown);
    }
    return {};
}

uint32_t bit_of(Key k) {
    switch (k) {
        case Use: return tr1::IN_ACTION_CLASSIC;
        case Jump: return tr1::IN_JUMP;
        case Walk: return tr1::IN_SLOW;
        case Look: return tr1::IN_LOOK;
        case Draw: return 0x20;
        case Fire: return tr1::IN_ACTION_MODERN;
        case Roll: return 0x1000;
        case Sprint: return 0x40000000;
        default: return 0;
    }
}
const Table::Row* row_of(const Table& t, uint32_t bit) {
    if (t.good && bit)
        for (const auto& r : t.row[t.modern])
            if (r.bit == bit) return &r;
    return nullptr;
}
// Windows' number for a key of ours that no binding of the game has.
unsigned fixed(Key k) {
    switch (k) {
        case Use: return 'E';
        case Back: return VK_ESCAPE;
        case Up: return VK_UP;
        case Down: return VK_DOWN;
        case Left: return VK_LEFT;
        case Right: return VK_RIGHT;
        case Enter: return VK_RETURN;
        case Space: case Jump: return VK_SPACE;
        case Garage: return 'G';
        case Lights: return 'L';
        case Horn: return 'H';
        case Station: return 'N';
        case Pager: return 'O';
        case Reset: return 'R';
        case Click: return VK_LBUTTON;
        default: return 0;
    }
}
// A pad's button for a key of ours that is no action of the game's.
int button(const Table& t, Key k) {
    switch (k) {
        case Back: return t.swapped ? PadA : PadB;
        case Enter: return t.swapped ? PadB : PadA;
        case Up: return PadU;
        case Down: return PadD;
        case Left: return PadL;
        case Right: return PadR;
        case Space: k = Jump; break;
        default: break;
    }
    const Table::Row* r = row_of(t, bit_of(k));
    return r && r->button >= PadA && r->button <= PadD ? r->button : 0;
}

std::atomic<const uint8_t*> g_table{nullptr};
std::atomic<unsigned> g_own[Count];
std::atomic<unsigned> g_pad[Count], g_layer[Count];
std::atomic<bool> g_taken{false};

int ours(const Table& t, Key k) {                    // a pad's button for one of the mod's own keys, if it may have it
    const unsigned mine = g_pad[k].load(std::memory_order_relaxed), code = mine & 0xFFFFu;
    bool bound = !t.good;
    if (t.good) for (const auto& r : t.row[t.modern]) if (unsigned(r.button) == code) bound = true;
    if (t.good && bound && !(mine & Shared)) return 0;
    if (!bound && (code == PadL3 || code == PadR3)) return 0;      // left free they are the game's quick load and quick save
    return int(code);
}
int with_back(Key k) { return int(g_layer[k].load(std::memory_order_relaxed)); }
Cap cap_with_back(int device, int code) {
    Cap c = cap_of_button(device, PadBack);
    static const wchar_t* const arrow[] = {L" \u2190", L" \u2192", L" \u2191", L" \u2193"};      // PadL, PadR, PadU, PadD
    if (code >= PadL && code <= PadD) wcscat_s(c.text, arrow[code - PadL]);
    return c;
}

const struct { const wchar_t* word; Key key; } kWords[] = {
    {L"use", Use}, {L"back", Back}, {L"jump", Jump}, {L"walk", Walk}, {L"look", Look}, {L"draw", Draw}, {L"fire", Fire}, {L"roll", Roll},
    {L"sprint", Sprint}, {L"up", Up}, {L"down", Down}, {L"left", Left}, {L"right", Right}, {L"updown", UpDown}, {L"leftright", LeftRight},
    {L"around", Around}, {L"enter", Enter}, {L"space", Space}, {L"map", Map}, {L"wheel", Wheel}, {L"menu", Menu}, {L"features", Features},
    {L"dash", Dash}, {L"torch", Torch}, {L"garage", Garage}, {L"lights", Lights}, {L"horn", Horn}, {L"station", Station}, {L"pager", Pager},
    {L"reset", Reset}, {L"click", Click}, {L"roller", MouseWheel}, {L"signal", Signal}};

Table now() {
    const uint8_t* const p = g_table.load(std::memory_order_acquire);
    return p ? read(p) : Table();
}

}  // namespace

Table read(const uint8_t* p) {
    Table t;
    const auto word = [&](uint32_t at) { uint32_t v; memcpy(&v, p + at, 4); return v; };
    t.device = int(word(tr1::IFACE_PAD_SCHEME));
    if (t.device < 0 || t.device > 3) t.device = 5;
    const uint32_t flags = word(tr1::IFACE_FLAGS);
    t.modern = (flags & 2u) != 0;
    t.swapped = (flags & 4u) != 0;
    for (int s = 0; s < 2; ++s)
        for (int i = 0; i < kRows; ++i) {
            const uint32_t at = tr1::IFACE_BINDINGS + uint32_t(s * kRows + i) * 12;
            t.row[s][i] = {word(at), int(word(at + 4)), int(word(at + 8))};
        }
    t.good = true;                                   // forward, back, left, right: the first four rows of both schemes
    for (int s = 0; s < 2; ++s)
        for (int i = 0; i < 4; ++i)
            t.good = t.good && t.row[s][i].bit == (1u << i) && t.row[s][i].key >= 0 && t.row[s][i].key < 0x400;
    return t;
}

unsigned binding_vk(const Table& t, Key k) {
    const Table::Row* const r = row_of(t, bit_of(k));
    return r ? vk_of_code(r->key) : 0;
}
unsigned binding_vk(Key k) { return binding_vk(now(), k); }

unsigned vk_of_code(int code) {
    if (code >= 0x6C && code <= 0x6E) return code == 0x6C ? VK_LBUTTON : code == 0x6D ? VK_RBUTTON : VK_MBUTTON;
    return code >= 0 && code < PadA ? kVk[code] : 0u;
}

Cap cap_of_vk(unsigned vk) {
    if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) {
        const wchar_t s[2] = {wchar_t(vk), 0};
        return plain(s);
    }
    wchar_t s[16];
    if (vk >= VK_F1 && vk <= VK_F24) { swprintf_s(s, L"F%u", vk - VK_F1 + 1); return plain(s); }
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) { swprintf_s(s, L"Num %u", vk - VK_NUMPAD0); return plain(s); }
    switch (vk) {
        case VK_LBUTTON: return picture(MouseLeft);
        case VK_RBUTTON: return picture(MouseRight);
        case VK_MBUTTON: return picture(MouseMiddle);
        case VK_XBUTTON1: return plain(L"Mouse 4");
        case VK_XBUTTON2: return plain(L"Mouse 5");
        case VK_UP: return picture(ArrowUp);
        case VK_DOWN: return picture(ArrowDown);
        case VK_LEFT: return picture(ArrowLeft);
        case VK_RIGHT: return picture(ArrowRight);
        case VK_SPACE: return plain(L"Space");
        case VK_TAB: return plain(L"Tab");
        case VK_RETURN: return plain(L"Enter");
        case VK_ESCAPE: return plain(L"Esc");
        case VK_BACK: return plain(L"Backspace");
        case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT: return plain(L"Shift");
        case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL: return plain(L"Ctrl");
        case VK_MENU: case VK_LMENU: case VK_RMENU: return plain(L"Alt");
        case VK_CAPITAL: return plain(L"Caps");
        case VK_PRIOR: return plain(L"PgUp");
        case VK_NEXT: return plain(L"PgDn");
        case VK_HOME: return plain(L"Home");
        case VK_END: return plain(L"End");
        case VK_INSERT: return plain(L"Ins");
        case VK_DELETE: return plain(L"Del");
        case VK_ADD: return plain(L"Num +");
        case VK_SUBTRACT: return plain(L"Num \u2212");
        case VK_MULTIPLY: return plain(L"Num *");
        case VK_DIVIDE: return plain(L"Num /");
        case VK_DECIMAL: return plain(L"Num .");
        case VK_OEM_MINUS: return plain(L"\u2212");
        case VK_OEM_PLUS: return plain(L"=");
        case VK_OEM_4: return plain(L"[");
        case VK_OEM_6: return plain(L"]");
        case VK_OEM_2: return plain(L"/");
        case VK_OEM_5: return plain(L"\\");
        case VK_OEM_COMMA: return plain(L",");
        case VK_OEM_PERIOD: return plain(L".");
        case VK_OEM_3: return plain(L"`");
        case VK_OEM_1: return plain(L";");
        case VK_OEM_7: return plain(L"'");
    }
    return {};
}

Cap cap(const Table& t, Key k) {
    if (k <= None || k >= Count) return {};
    if (t.device <= 3) {
        if (k == UpDown) return picture(PadUpDown);
        if (k == LeftRight) return picture(PadLeftRight);
        if (k == Around) return picture(PadAll);
        if (const int mine = ours(t, k)) return cap_of_button(t.device, mine);
        if (const int code = with_back(k)) return cap_with_back(t.device, code);
        return cap_of_button(t.device, button(t, k));
    }
    if (k == UpDown) return picture(ArrowUpDown);
    if (k == LeftRight) return picture(ArrowLeftRight);
    if (k == Around) return picture(ArrowAround);
    if (k == MouseWheel) return picture(MouseRoll);
    const Table::Row* const r = row_of(t, bit_of(k));
    if (r) {
        const Cap c = cap_of_vk(vk_of_code(r->key));
        if (c.there) return c;
    }
    if (const unsigned mine = g_own[k].load(std::memory_order_relaxed)) return cap_of_vk(mine);
    return cap_of_vk(fixed(k));
}

Key key_named(const wchar_t* word, int n) {
    for (const auto& w : kWords)
        if (int(wcslen(w.word)) == n && !_wcsnicmp(w.word, word, size_t(n))) return w.key;
    return None;
}

// ------------------------------------------------------------------------------------------------ in the game

// Game thread.
static void give_back() {
    static bool was = false;
    bool with = false;
    if (pad_down(PadBack)) for (const auto& l : g_layer) { const int code = int(l.load(std::memory_order_relaxed)); with = with || (code && code != PadBack && pad_down(code)); }
    if (with && !was) g_taken.store(true);
    was = with;
    if (!g_taken.exchange(false)) return;
    if (auto* const p = const_cast<uint8_t*>(g_table.load(std::memory_order_acquire))) {
        *reinterpret_cast<volatile uint32_t*>(p + tr1::IFACE_HELD_MASK) = 0xFFFFFFFFu;
        *reinterpret_cast<volatile int32_t*>(p + tr1::IFACE_BACK_ALONE) = 0;
    }
}
void taken() { g_taken.store(true); }
bool back_alone() {
    const uint8_t* const p = g_table.load(std::memory_order_acquire);
    return p && *reinterpret_cast<const volatile int32_t*>(p + tr1::IFACE_BACK_ALONE) != 0;
}
void tick() {
    if (!g_base) return;
    // (one table for all the games, but each knows it only once it has been started)
    const uint8_t* const p = *reinterpret_cast<const uint8_t* const*>(g_base + both::RVA_IFACE_PTR);
    if (p) g_table.store(p, std::memory_order_release);
    give_back();
}
void bind(Key k, unsigned vk) {
    if (k <= None || k >= Count) return;
    (vk & WithBack ? g_layer : vk & OnPad ? g_pad : g_own)[k].store(vk & (Shared | 0xFFFFu), std::memory_order_relaxed);
}
void pump() {
    // tomb123.exe 0x4850: its messages, then every pad it knows into the table above. Only if this is the exe it was read in.
    static const uint8_t begins[] = {0x48, 0x83, 0xEC, 0x78, 0x48, 0x8B, 0x05, 0x25, 0xD8, 0x0C, 0x00, 0x48, 0x33, 0xC4};
    static const auto fn = []() -> void (*)() {
        auto* const exe = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
        if (g_table.load() != exe + 0x38F400 || memcmp(exe + 0x4850, begins, sizeof begins) != 0) return nullptr;
        return reinterpret_cast<void (*)()>(exe + 0x4850);
    }();
    if (fn) fn();
    give_back();
}
Device device() {
    const int d = now().device;
    return d == 0 ? Xbox : d == 1 || d == 2 ? PlayStation : d == 3 ? Switch : Keyboard;
}
Cap cap(Key k) { return cap(now(), k); }
Cap cap(const wchar_t* word, int n) {
    const Key k = key_named(word, n);
    if (k != None) return cap(k);
    wchar_t s[16] = L"";
    wcsncpy_s(s, word, size_t(n) < 15 ? size_t(n) : 15);
    return plain(s);
}
bool pad_down(int code) {
    const uint8_t* const p = g_table.load(std::memory_order_acquire);
    return p && code >= PadA && code <= PadD && p[tr1::IFACE_KEYS_DOWN + uint32_t(code)] != 0 && now().device <= 3;
}
bool down(Key k) {
    if (k <= None || k >= Count || !game_focused()) return false;
    const Table t = now();
#if defined(TRR_KEYS_PAD_TEST)
    // The offline fixture supplies the interface and pad state. The person
    // using the computer must not contribute a simultaneous keyboard chord.
    const auto held = [](unsigned) { return false; };
#else
    const auto held = [](unsigned vk) { return vk && (GetAsyncKeyState(int(vk)) & 0x8000) != 0; };
#endif
    if (held(fixed(k)) || held(g_own[k].load(std::memory_order_relaxed))) return true;
    const Table::Row* const r = row_of(t, bit_of(k));
    if (r && held(vk_of_code(r->key))) return true;
    if (t.device > 3) return false;
    if (const int code = with_back(k)) if (code != PadBack && pad_down(PadBack) && pad_down(code)) return true;
    const int mine = ours(t, k), b = mine ? mine : button(t, k);
    return b && pad_down(b);
}
bool Pad::layer(Key k) const {
    const int code = with_back(k);
    return code && code != PadBack && held(PadBack) && hit(code);
}
void Pad::read() {
    was = now;
    now = 0;
    at = GetTickCount64();
    for (int code = PadA; code <= PadD; ++code) {
        if (!pad_down(code)) continue;
        now |= bit(code);
        if (!(was & bit(code))) since[code - PadA] = at;
    }
}
bool ours(Key k, int code) { return ours(now(), k) == code; }
bool stick(bool right, float* x, float* y) {
    *x = *y = 0;
    const uint8_t* const p = g_table.load(std::memory_order_acquire);
    if (!p || now().device > 3) return false;
    int32_t v[2];
    memcpy(v, p + (right ? tr1::IFACE_STICK_RIGHT : tr1::IFACE_STICK_LEFT), 8);
    const auto of = [](int32_t q) { return q > 127 ? 1.f : q < -127 ? -1.f : float(q) / 127.f; };
    const float a = of(v[0]), b = of(v[1]);
    if (a * a + b * b < .2f * .2f) return true;
    *x = a;
    *y = b;
    return true;
}
std::wstring name(const wchar_t* keyboard, int code) {
    const Table t = now();
    if (t.device > 3) return keyboard;
    const Cap c = cap_of_button(t.device, code);
    switch (c.shape) {
        case Cross: return L"\u2715";
        case Ring: return L"\u25cb";
        case Square: return L"\u25a1";
        case Triangle: return L"\u25b3";
        default: return c.text;
    }
}
void Presses::read() {
    uint32_t is = 0;
    for (int k = Use; k < Count && k < 32; ++k)
        if (down(Key(k))) is |= 1u << k;
    fresh = was == ~0u ? 0u : is & ~was;
    was = is;
}

}  // namespace keys
}  // namespace trmod
