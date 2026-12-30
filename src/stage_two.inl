// Tomb Raider II from inside a tick of the first game (docs/STAGES.md, "The other game"). Included from stage_images.cpp.
//
// tomb2.dll lies in the process from the start; the exe calls one of the three games at a time through one table. Here its
// run() is called in the middle of a tick of the live TR1 stage: it sets itself up as ever, and where it would show its
// title, a stage of it is loaded and played. Then run() ends and the tick goes on. All that the two share is the exe's:
// which game is on, the level's three texture arrays, the memory and the sound samples it hands out, its variables.
namespace two {
constexpr uint32_t RVA_RUN_TITLE = 0x75060, RVA_LOAD = 0x6D9E0, RVA_LOOP = 0x25840, RVA_NEW_GAME = 0x67A60;
constexpr uint32_t RVA_COMPLETE = 0x164C24, RVA_LARA = 0x37CBB0, RVA_RECORDS = 0x53272C, RVA_LEVEL = 0x15F208, RVA_INPUT = 0x434EA0;
constexpr uint32_t RVA_BLOCK = 0x532720, RVA_SNAPSHOT = 0x67F00, RVA_MAKE_RECORD = 0x67CA0, RVA_KIT = 0x54B70, RVA_COUNT = 0x3AF80, RVA_ADD = 0x3A650;
constexpr uint32_t RVA_PAGE = 0x15F2A8, RVA_RING = 0x142DA8;   // what the passport was left with: 1 and 5 "restart level"
constexpr uint32_t RECORD = 0x30;
// What its own sequence does before a level and behind it (0x26D90, 0x25580): see before_level() and behind_level().
constexpr uint32_t RVA_SEQUENCES = 0xFA970, RVA_SEQUENCE = 0x26D90, RVA_STATISTICS = 0x25AE0, RVA_MODIFY = 0x67AF0, RVA_COUNTERS = 0x7DAF0;
constexpr uint32_t RVA_STATS = 0x532D2C, RVA_NEW_GAME_PLUS = 0x532D46, RVA_RUN_FLAGS = 0x532DCC, RVA_MARKS = 0x532D6C;
constexpr uint32_t IFACE_DONE_BITS = 0xAA8, IFACE_MODES = 0xA94;
enum Line : int16_t { Film = 0, Level = 1, Cut = 3, Complete = 5, GameComplete = 6, End = 0x14 };
constexpr uint32_t X_GAME = 0xF0438;                 // int32: which of the three is on (the table's +0x18 reads it)
// The game last set (+0x20 writes it): files are looked for in its folder, and the exe goes on with it when run() ends. TR2
// sets it to 0 and back to what +0x18 says whenever it loads an outfit, so it has to be put back here.
constexpr uint32_t X_GAME_SET = 0x41F1C4;
constexpr uint32_t RUN_ENDS = 0x700, NO_LEGAL_PAGES = 0x20000;
constexpr uint32_t IFACE_LEVEL_OUTFIT = 0x0C, IFACE_CHOSEN = 0xA90, BLOCK_OUTFIT = 0x690;   // int32, uint8; in the save block, int32
constexpr int NO_LEVEL = 0x18;                       // (the title's number: the rest of the mod stands aside there)
constexpr int k_things[] = {0xAE, 0xAF, 0xB0, 0xB1, 0xC1, 0xC2, 0xC3, 0xC4, 0xCD, 0xCE};   // puzzle pieces, keys, finds: they stay there
// Where she comes to her feet in a stage, and where the way home is then: x y z.
// 180 pictures from a fresh start, hands off. 3 is in a boat, 5 wakes on the floor, 7 and 9 start under water.
struct Foot { int level, x, y, z, state = 2; const char* file = ""; };
constexpr Foot k_feet[] = {
    {1, 64176, 5376, 26090, 2, "WALL"}, {2, 58880, 0, 23288, 2, "VENICE"}, {3, 73216, 4859, 19968, 1, "BOAT"},
    {4, 79360, 2816, 31212, 2, "OPERA"}, {5, 46592, -1536, 90624, 8, "RIG"}, {6, 49664, -256, 57856, 2, "PLATFORM"},
    {7, 28160, -4096, 41472, 13, "UNWATER"}, {8, 66048, -4352, 29184, 2, "KEEL"}, {9, 92672, 5376, 79360, 13, "LIVING"},
    {10, 48640, -2048, 52736, 2, "DECK"}, {11, 95322, -256, 17920, 2, "SKIDOO"}, {12, 96768, 3455, 16896, 2, "MONASTRY"},
    {13, 3584, -5632, 36352, 2, "CATACOMB"}, {14, 61952, 7936, 66048, 2, "ICECAVE"}, {15, 7680, -22784, 81408, 2, "XIAN"},
    {16, 82432, -9216, 55808, 2, "FLOATING"}, {17, 73216, -9472, 78336, 2, "EMPRTOMB"}
};
uint8_t* g_two = nullptr;
using Title = uint32_t(__fastcall*)();
Title g_title = nullptr;
using Picture = void(__fastcall*)();
Picture g_picture = nullptr;
Visit* g_visit = nullptr;                            // the one under way
ULONGLONG g_until = 0, g_told = 0, g_first = 0;
int g_pictures = 0, g_shots = 0;
bool g_act_was = true, g_goes_back = false, g_aside = false;
ULONGLONG g_refused = 0;                             // she wanted to save there

template <class F> F fn(uint32_t rva) { return reinterpret_cast<F>(g_two + rva); }
template <class T> T& var(uint32_t rva) { return *reinterpret_cast<T*>(g_two + rva); }
uint8_t* record(int level) { return g_two + RVA_RECORDS + level * RECORD; }
uint8_t* lara() { return var<uint8_t*>(RVA_LARA); }
void* own(void** p, size_t n) {
    if (!*p) *p = VirtualAlloc(nullptr, n, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    return *p;
}
void* __fastcall pool() { static void* p = nullptr; return own(&p, 0x2000000); }
void* __fastcall samples() { static void* p = nullptr; return own(&p, 0x4000000); }   // (its voices point into them)
double ms_since(ULONGLONG t) { return static_cast<double>(GetTickCount64() - t); }
void tell(const char* when) {
    uint8_t* const it = lara();
    if (it) log("stages: TR2 %s: level %d room %d at %d %d %d, state %d anim %d hp %d", when, var<int>(RVA_LEVEL), at<int16_t>(it, tr1::ITEM_ROOM),
                at<int32_t>(it, tr1::ITEM_POS_X), at<int32_t>(it, tr1::ITEM_POS_Y), at<int32_t>(it, tr1::ITEM_POS_Z),
                at<int16_t>(it, tr1::ITEM_STATE), at<int16_t>(it, tr1::ITEM_ANIM), at<int16_t>(it, tr1::ITEM_HITPOINTS));
}
void leave() {
    g_goes_back = true;
    var<int32_t>(RVA_COMPLETE) = 1;
}
// The way home: she stands where she came to her feet, and is asked.
void way_home() {
    const uint32_t now = var<uint32_t>(RVA_INPUT) & (tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN);
    const bool act = now && !g_act_was;
    g_act_was = now != 0;
    uint8_t* const it = lara();
    const int state = it ? at<int16_t>(it, tr1::ITEM_STATE) : -1;
    bool here = false;
    for (const Foot& f : k_feet)
        here = here || (it && f.level == var<int>(RVA_LEVEL) && (state == 2 || state == f.state || (f.state == 1 && state == 0)) && at<int16_t>(it, tr1::ITEM_HITPOINTS) > 0 &&
                        std::abs(at<int32_t>(it, tr1::ITEM_POS_X) - f.x) < 1280 && std::abs(at<int32_t>(it, tr1::ITEM_POS_Y) - f.y) < 512 &&
                        std::abs(at<int32_t>(it, tr1::ITEM_POS_Z) - f.z) < 1280);
    const bool told = g_refused && GetTickCount64() - g_refused < 8000;
    quest_prompt(told ? g_visit->save_words : here ? g_visit->home_words : L"");
    if (here && act && !told && !var<int32_t>(RVA_COMPLETE)) leave();
}
using Track = void(__fastcall*)(const char*, int, int, int);
Track g_track = nullptr;
void __fastcall track(const char* name, int loop, int other, int volume) {   // a test: what music it asks for
    log("stages: TR2's music %s, loop %d, volume %d", name ? name : "none", loop, volume);
    if (g_track) g_track(name, loop, other, volume);
}
void __fastcall picture() {                          // behind each picture of the other game
    if (g_picture) g_picture();
    if (!g_visit) return;
    if (sound_mod.pre) sound_mod.pre();              // (Home's own music and places fall silent: another game is on)
    if (g_aside) return;
    if (!g_pictures++) {
        tell("first picture");
        log("stages: %.0f ms after she went", ms_since(g_first));
    }
    way_home();
    if (!g_visit->seconds) return;
    const ULONGLONG t = GetTickCount64();
    if (t - g_told >= 1000) {
        g_told = t;
        tell("plays");
        log("stages: its sound %.1f dB, %d pictures", city::game_loudness(), g_pictures);
    }
    if (!g_visit->shots.empty() && t >= g_first + 3000ull * (static_cast<ULONGLONG>(g_shots) + 1)) testctl::shot((g_visit->shots + std::to_string(++g_shots) + ".bmp").c_str(), true);
    if (t >= g_until && !g_goes_back) {
        if (g_visit->finish) var<int32_t>(RVA_COMPLETE) = 1;
        else leave();
    }
}
// The start records of the two games have one layout for what both know: bullets for magnums, uzis and shotgun, medipacks,
// the last gun, the bits of the four guns. `besides`: she keeps what the other record has too.
void kit_over(const uint8_t* one, uint8_t* to, bool besides) {
    const auto put = [&](uint32_t off, uint32_t from, uint32_t bytes) {
        uint32_t a = 0, b = 0;
        memcpy(&a, one + from, bytes), memcpy(&b, to + off, bytes);
        a = (std::min)(besides ? a + b : a, bytes == 1 ? 255u : 9999u);
        memcpy(to + off, &a, bytes);
    };
    for (const uint32_t off : {2u, 4u, 6u}) put(off, off, 2);
    put(0x0E, 8, 1), put(0x0F, 9, 1);
    if (one[0x0C]) to[0x13] = one[0x0C];
    uint16_t &bits = at<uint16_t>(to, 0x2C), hers;
    memcpy(&hers, one + 0x2C, 2);
    bits = static_cast<uint16_t>((besides ? bits : bits & ~0x1E) | (hers & 0x1E));
}
void kit_back(uint8_t* from, uint8_t* one) {
    memcpy(one, from, 8);
    one[8] = from[0x0E], one[9] = from[0x0F], one[0x0C] = from[0x13] > 4 ? 1 : from[0x13];
    uint16_t bits, hers;
    memcpy(&bits, one + 0x2C, 2), memcpy(&hers, from + 0x2C, 2);
    bits = static_cast<uint16_t>((bits & ~0x1E) | (hers & 0x1E) | 1);
    memcpy(one + 0x2C, &bits, 2);
}
// Each level of TR2 has a sequence of its own, a list of int16: films, its music, what all its secrets are worth, the level,
// its last scene, "complete". The lines before the level or behind it. The Wall films are shown in Home. The other old films stay in their sequence.
enum Part { Before, Behind, AfterPage };
std::vector<int16_t> lines(int level, Part part, bool films = false) {
    std::vector<int16_t> out;
    const int16_t* p = var<const int16_t*>(RVA_SEQUENCES + static_cast<uint32_t>(level) * 8);
    Part here = Before;
    for (int n = 0; p && n < 64 && *p >= 0 && *p <= 16; ++n) {
        const int words = *p == Cut || *p == Complete || *p == GameComplete || *p == 13 || *p == 14 || *p == 16 ? 1 : 2;
        if (*p == Level) here = Behind;
        else if (*p == Complete || *p == GameComplete) here = AfterPage;
        else if (here == part && (*p == Film ? films : part != AfterPage)) out.insert(out.end(), p, p + words);
        p += words;
    }
    out.push_back(End);
    return out;
}
void play_lines(const std::vector<int16_t>& l, int kind) {      // kind 1: a new level, 2: from the save block
    fn<uint64_t(__fastcall*)(const int16_t*, uint32_t)>(RVA_SEQUENCE)(l.data(), static_cast<uint32_t>(kind));
}
// A level that begins, as the sequence and the runner 0x25580 do it: its music, the reward for all its secrets, a start
// record, time and kills from nothing, the marks the achievements go by.
void before_level(int level, bool from_block, bool films) {
    g_aside = true;
    play_lines(lines(level, Before, films), from_block ? 2 : 1);
    g_aside = false;
    if (from_block) return;
    var<int32_t>(RVA_LEVEL) = level;
    fn<void(__fastcall*)(int)>(RVA_MODIFY)(level);
    memset(g_two + RVA_STATS, 0, 24);
    fn<void (*)()>(RVA_COUNTERS)();
    var<uint64_t>(RVA_RUN_FLAGS + 4) = 1;
    var<uint32_t>(RVA_RUN_FLAGS + 0x0C) = 0;
    const uint32_t modes = at<uint32_t>(iface(), IFACE_MODES), flags = (modes & 1) | (var<uint32_t>(RVA_RUN_FLAGS) & ~1u);
    var<uint32_t>(RVA_RUN_FLAGS) = ((modes >> 3 ^ flags) & 2) ^ flags;
    if (flags & 1) var<uint32_t>(RVA_MARKS) &= ~3u;
}
// And one that is finished: its last scene; the mark in the book of finished levels, which opens the level in the menu; the
// statistics page with the record, the achievements and the writing of the options. The next level is not begun.
void behind_level(int level, bool films) {
    g_aside = true;
    quest_prompt(L"");
    const std::vector<int16_t> l = lines(level, Behind, films);
    if (l.size() > 1) play_lines(l, 1);
    at<uint32_t>(iface(), IFACE_DONE_BITS + 4) |= 1u << ((level - 1) & 31);
    var<int32_t>(RVA_LEVEL) = level;
    fn<int (*)()>(RVA_STATISTICS)();
    // A film behind Complete (the last expedition) follows the statistics.
    if (films) {
        const auto after = lines(level, AfterPage, true);
        if (after.size() > 1) play_lines(after, 1);
    }
    g_aside = false;
    const uint8_t* const r = record(level);
    uint32_t time;
    memcpy(&time, r + 0x14, 4);
    log("stages: TR2 level %d is finished in its own book: time %u ticks, finished levels %X", level, time, at<uint32_t>(iface(), IFACE_DONE_BITS + 4));
}
// The stage, from its beginning or as she left it. False: not loaded.
bool begin(Visit& v, bool again, bool first) {
    const ULONGLONG t = GetTickCount64();
    const bool before = v.block.size() == 0x6800;
    var<uint8_t>(RVA_NEW_GAME_PLUS) = 0;             // (the passport's choice in the game's own menu, perhaps an hour ago)
    if (first) fn<void (*)()>(RVA_NEW_GAME)();
    // Its loader (0x6E000) dresses her for the stage unless the player has chosen: so her own clothes are the choice. Its
    // list of outfits is the first game's too, the training clothes among them.
    if (v.outfit > 0) {
        at<int32_t>(iface(), IFACE_LEVEL_OUTFIT) = 0;
        at<uint8_t>(iface(), IFACE_CHOSEN) = static_cast<uint8_t>(v.outfit);
        at<int32_t>(iface(), tr1::IFACE_OUTFIT) = v.outfit;
    }
    if (before) memcpy(g_two + RVA_BLOCK, v.block.data(), v.block.size());
    trek::Trip* const trip = v.trip;
    const bool films = trip && v.level != 1 && !before && !again && !trip->films[trip->index()];
    before_level(v.level, before, films);
    if (before && v.outfit > 0) memcpy(g_two + RVA_BLOCK + BLOCK_OUTFIT, &v.outfit, 4);
    else if (!before) {
        auto* const start = record(v.level);
        if (trip && trip->packed) {
            memcpy(start, trip->bag, 0x14);
            memcpy(start + 0x2C, trip->bag + 0x2C, 2);
            kit_over(v.kit, start, false);
        } else kit_over(v.kit, start, !trip || !trip->brought);
    }
    if (!fn<int(__fastcall*)(int, int)>(RVA_LOAD)(v.level, before ? 2 : 1) || !lara()) return false;
    if (before) {
        int things[sizeof k_things / sizeof k_things[0]], k = 0;
        for (const int o : k_things) things[k++] = fn<int(__fastcall*)(int)>(RVA_COUNT)(o);
        fn<void(__fastcall*)(int)>(RVA_MAKE_RECORD)(v.level);
        kit_over(v.kit, record(v.level), false);
        fn<void(__fastcall*)()>(RVA_KIT)();
        k = 0;
        for (const int o : k_things)
            for (int n = things[k++]; n > 0; --n) fn<int(__fastcall*)(int)>(RVA_ADD)(o);
        at<int16_t>(lara(), tr1::ITEM_HITPOINTS) = static_cast<int16_t>(again ? tr1::LARA_MAX_HITPOINTS : v.health);
    }
    if (trip) {
        trip->films[trip->index()] = 1;
        if (!before && trip->packed) {
            int k = 0;
            for (const int o : k_things)
                for (int n = trip->things[k++] - fn<int(__fastcall*)(int)>(RVA_COUNT)(o); n > 0; --n)
                    fn<int(__fastcall*)(int)>(RVA_ADD)(o);
        }
    }
    log("stages: TR2 level %d loaded %s in %.0f ms", v.level, before ? "as she left it" : "from its beginning", ms_since(t));
    return true;
}
uint32_t __fastcall title_hook() {
    if (!g_visit) return g_title();
    Visit& v = *g_visit;
    if (v.end != Visit::NotThere) return RUN_ENDS;   // (its title a second time: run() is to end)
    log("stages: TR2 is set up %.0f ms after she went", ms_since(g_first));
#ifdef STAGE_BOX
    if (two_own_way) {                                 // (to compare with: the game's own sequence from its first line to its last)
        var<uint8_t>(RVA_NEW_GAME_PLUS) = 0;
        fn<void (*)()>(RVA_NEW_GAME)();
        fn<uint64_t(__fastcall*)(const int16_t*, uint32_t)>(RVA_SEQUENCE)(var<const int16_t*>(RVA_SEQUENCES + static_cast<uint32_t>(v.level) * 8), 1);
        v.end = Visit::Finished;
        return RUN_ENDS;
    }
#endif
    bool first = true, again = false;
    uint8_t entry[0x6D0];                       // the run before this level, restored on a death
    for (;;) {
        if (again) memcpy(g_two + RVA_BLOCK, entry, sizeof entry);
        else memcpy(entry, g_two + RVA_BLOCK, sizeof entry);
        if (!begin(v, again, first)) break;
        v.end = Visit::NotThere;
        g_goes_back = false;
        g_act_was = true;
        const int r = fn<int(__fastcall*)(int)>(RVA_LOOP)(0);
        tell("ends");
        uint8_t* const it = lara();
        const int hp = it ? at<int16_t>(it, tr1::ITEM_HITPOINTS) : 0;
        if (var<int32_t>(RVA_COMPLETE)) {
            v.end = g_goes_back ? Visit::Back : Visit::Finished;
        } else if (hp <= 0 && var<int32_t>(RVA_PAGE) == 1 && var<int32_t>(RVA_RING) == 5) {
            log("stages: she died there and starts the stage again");
            again = true;
            continue;                                // (as she came into it)
        } else {
            v.end = Visit::Out;
        }
        log("stages: TR2's level loop says 0x%X after %d pictures", r, g_pictures);
        if (v.end == Visit::Out) break;              // (dead, or its passport's way out: what she had when she went)
        v.health = hp;
        uint8_t home[RECORD];                        // (that game's own record of her home: lent)
        memcpy(home, record(0), sizeof home);
        fn<void(__fastcall*)(int)>(RVA_MAKE_RECORD)(0);
        kit_back(record(0), v.kit);
        if (v.trip) {
            memcpy(v.trip->bag, record(0), RECORD);
            v.trip->packed = 1;
            int k = 0;
            for (const int o : k_things) v.trip->things[k++] = static_cast<uint16_t>(fn<int(__fastcall*)(int)>(RVA_COUNT)(o));
        }
        memcpy(record(0), home, sizeof home);
        v.block.clear();
        if (v.end == Visit::Back) {
            fn<void(__fastcall*)(int)>(RVA_SNAPSHOT)(0);
            v.block.assign(g_two + RVA_BLOCK, g_two + RVA_BLOCK + 0x6800);
            if (v.trip) v.trip->back(v.block);
        } else {
            behind_level(v.level, v.trip && !v.trip->brought);
            const uint8_t* const result = record(v.level);        // (as the first game's: time, kills, secrets)
            memcpy(&v.ticks, result + 0x14, 4);
            v.kills = at<uint32_t>(record(v.level), 0x20) & 0xFFFF;
            v.secrets = at<uint32_t>(record(v.level), 0x28) & 0xFFFF;
            if (v.trip && v.trip->finish({v.ticks, v.kills, v.secrets}) && v.trip->waiting()) {
                if (v.checkpoint) v.checkpoint();
                v.level = v.trip->level;
                v.end = Visit::Out;
                first = again = false;
                continue;
            }
        }
        break;
    }
    if (v.end == Visit::NotThere) v.end = Visit::Out;
    return RUN_ENDS;
}
travel::EngineFile engine{L"tomb2.dll", tr2::EXPECTED_DLL_SHA256};
bool ready() {
    if (engine.check(false) != trek::Ready) return false;
    static bool tried = false;
    if (tried) return g_two != nullptr;
    tried = true;
    auto* const m = reinterpret_cast<uint8_t*>(GetModuleHandleW(L"tomb2.dll"));
    static const uint8_t expect[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x4C, 0x8B, 0x1D};
    static const uint8_t loop[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18};
    void* orig = nullptr;
    if (!m || memcmp(m + RVA_LOOP, loop, sizeof loop) || !GetProcAddress(reinterpret_cast<HMODULE>(m), "run") ||
        !install_entry_hook(m + RVA_RUN_TITLE, expect, sizeof expect, 5, reinterpret_cast<void*>(&title_hook), &orig)) {
        log("stages: tomb2.dll is not there or not the known one");
        return false;
    }
    g_title = reinterpret_cast<Title>(orig);
    g_two = m;
    return true;
}
}  // namespace two

trek::Access check_two(const regions::Region& r, bool refresh) {
    const auto access = two::engine.check(refresh);
    if (access != trek::Ready) return access;
    static int first = -1, last = -1;
    static trek::Access result = trek::Missing;
    if (refresh || first != r.first || last != r.last) {
#ifdef STAGE_BOX
        const wchar_t* root = L"..\\2";
#else
        const std::wstring dir = std::wstring(module_dir()) + L"\\..\\2";
        const auto* root = dir.c_str();
#endif
        result = travel::files(root, r, two::k_feet);
        first = r.first;
        last = r.last;
    }
    return result;
}
bool two_there() { return ready() && two::ready(); }
// One of the second game's films, shown by the first: where its file lies goes by the game last set.
void film_of_two(const char* name) {
    int32_t& game_set = *reinterpret_cast<int32_t*>(exe() + two::X_GAME_SET);
    const int32_t was = game_set;
    log("films: %s", name);
    game_set = 1;
    reinterpret_cast<int(__fastcall*)(const char*)>(g_base + 0x73A60)(name);
    game_set = was;
}
// Her passport there would write a save of TR2 that knows nothing of Home: who loads it from the menu has lost the way back.
bool refuse_two() {
    if (!two::g_visit) return false;
    two::g_refused = GetTickCount64();
    log("stages: no save in TR2 while she is there from Home");
    return true;
}
bool visit_two(Visit& v) {
    v.end = Visit::NotThere;
    if (g_look || two::g_visit || v.level < 1 || v.level > 18 || !two_there()) return false;
    // of the first game
    uint8_t* const save = g_base + 0x4F45C0;
    const std::vector<uint8_t> block(save, save + 0x6800);
    void* const her = global<void*>(tr1::RVA_LARA_ITEM_PTR);
    const int32_t number = global<int32_t>(tr1::RVA_LEVEL_NUMBER);
    // of the exe
    constexpr Span vars[] = {{0x340, 0x378}, {0x6BC, 0x6CC}, {0x6E4, 0x6E8}, {0x7E0, 0x7FC}, {0x824, 0x828}, {0x840, 0x858}, {0xA8E, 0xA94}, {0xAE4, 0xAF8}};
    constexpr uint32_t more[] = {0x0C, 0x800, 0x80C};                       // (int32s its run() sets)
    int32_t kept_more[3];
    for (int i = 0; i < 3; ++i) kept_more[i] = at<int32_t>(iface(), more[i]);
    uint8_t kept[8][0x38];
    for (int i = 0; i < 8; ++i) memcpy(kept[i], iface() + vars[i].lo, vars[i].hi - vars[i].lo);
    constexpr uint32_t slots[] = {0x28, 0x38, 0x2F0, 0x2A0};
    void* was[4];
    for (int i = 0; i < 4; ++i) was[i] = at<void*>(iface(), slots[i]);
    travel::Handoff shared;
    int32_t& game = *reinterpret_cast<int32_t*>(exe() + two::X_GAME);
    int32_t& game_set = *reinterpret_cast<int32_t*>(exe() + two::X_GAME_SET);
    const int32_t game_was = game, set_was = game_set;

    two::g_first = GetTickCount64();
    shared.silence();
    global<void*>(tr1::RVA_LARA_ITEM_PTR) = nullptr; // for the mod nothing is being played now
    global<int32_t>(tr1::RVA_LEVEL_NUMBER) = two::NO_LEVEL;
    at<void*>(iface(), 0x28) = reinterpret_cast<void*>(&two::pool);
    at<void*>(iface(), 0x38) = reinterpret_cast<void*>(&two::samples);
    two::g_picture = reinterpret_cast<two::Picture>(was[2]);
    at<void*>(iface(), 0x2F0) = reinterpret_cast<void*>(&two::picture);
    if (v.seconds) {
        two::g_track = reinterpret_cast<two::Track>(was[3]);
        at<void*>(iface(), 0x2A0) = reinterpret_cast<void*>(&two::track);
        city::game_loudness();                       // (from here on)
    }
    at<int32_t>(iface(), 0x6BC) = 1;                 // no loading picture, no fade, no wait
    at<uint32_t>(iface(), 0x854) |= two::NO_LEGAL_PAGES;
    shared.begin();
    game = game_set = 1;
    two::g_pictures = two::g_shots = 0;
    two::g_refused = 0;
    two::g_until = two::g_first + static_cast<ULONGLONG>(v.seconds) * 1000;
    two::g_visit = &v;
    other_game() = true;
    quest_leaves();
    log("stages: into TR2, level %d", v.level);
    reinterpret_cast<void(__fastcall*)(void*)>(GetProcAddress(reinterpret_cast<HMODULE>(two::g_two), "run"))(iface());
    two::g_visit = nullptr;
    other_game() = false;
    quest_prompt(L"");
    const ULONGLONG t = GetTickCount64();
    game = game_was;
    game_set = set_was;
    shared.end();
    for (int i = 0; i < 4; ++i) at<void*>(iface(), slots[i]) = was[i];
    for (int i = 0; i < 8; ++i) memcpy(iface() + vars[i].lo, kept[i], vars[i].hi - vars[i].lo);
    for (int i = 0; i < 3; ++i) at<int32_t>(iface(), more[i]) = kept_more[i];
    memcpy(save, block.data(), block.size());
    global<void*>(tr1::RVA_LARA_ITEM_PTR) = her;
    global<int32_t>(tr1::RVA_LEVEL_NUMBER) = number;
    shared.music();
    static const char* const how[] = {"it did not start", "by the way she came", "the stage is finished", "she died or left by the passport"};
    log("stages: back from TR2 after %.1f s: %s; the last %.0f ms in this game", two::ms_since(two::g_first) / 1000.0, how[v.end], two::ms_since(t));
    return v.end != Visit::NotThere;
}
