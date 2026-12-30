// Included by stage_images.cpp. See game_tr3.h for the native layout.
namespace three {
using namespace tr3;
using Load = int(__fastcall*)(int, int);
using Title = uint32_t(__fastcall*)();
uint8_t* base = nullptr;
Load load = nullptr;
Title title = nullptr;
Visit* current = nullptr;
bool loaded = false, again = false, back = false, held = false;
ULONGLONG refused = 0;
void (__fastcall* present)() = nullptr;

template<class F> F fn(uint32_t rva) { return reinterpret_cast<F>(base + rva); }
template<class T> T& var(uint32_t rva) { return at<T>(base, rva); }
uint8_t* player() { return var<uint8_t*>(RVA_LARA_ITEM_PTR); }
uint8_t* record(int n) { return base + RVA_RECORDS + n * RECORD; }

// Do not offer the engine a player's slot during a visit. Its own save is a
// memory snapshot and goes home with the caller. An empty slot begins with zero.
void* __fastcall empty_slot(int) { static uint32_t empty[4] = {}; return empty; }
int __fastcall no_save(int, const void*) { save_refused(); return 0; }
void* __fastcall pool() { static void* p = nullptr; return two::own(&p, 0x2000000); }
void* __fastcall scratch() { static void* p = nullptr; return two::own(&p, 0x4000000); }
void* __fastcall samples() { static void* p = nullptr; return two::own(&p, 0x4000000); }

// At picture 180 with no input. 5 and 10 surface in water, 14 wakes on the floor.
struct Foot { int level, room, x, y, z, state; const char* file; };
constexpr Foot feet[] = {
    {1, 4, 28160, -256, 28160, 2, "JUNGLE"},
    {2, 18, 94720, -512, 26112, 2, "TEMPLE"},
    {3, 1, 84480, -256, 58880, 2, "QUADCHAS"},
    {4, 20, 3584, -15360, 47616, 2, "TONYBOSS"},
    {5, 7, 18944, 1250, 21601, 13, "SHORE"},
    {6, 90, 11776, -5376, 74240, 2, "CRASH"},
    {7, 50, 73216, -25984, 55808, 2, "RAPIDS"},
    {8, 0, 46592, -8839, 59928, 2, "TRIBOSS"},
    {9, 52, 41472, -21504, 41472, 2, "ROOFS"},
    {10, 21, 70957, -818, 98816, 13, "SEWER"},
    {11, 36, 81408, -17920, 39424, 2, "TOWER"},
    {12, 4, 51712, 0, 50688, 2, "OFFICE"},
    {13, 0, 23040, -286, 7108, 2, "NEVADA"},
    {14, 2, 16896, 0, 24064, 8, "COMPOUND"},
    {15, 31, 64000, 3072, 52736, 2, "AREA51"},
    {16, 12, 32256, -3713, 4608, 2, "ANTARC"},
    {17, 40, 59904, 1024, 25088, 2, "MINES"},
    {18, 9, 98816, 0, 69120, 2, "CITY"},
    {19, 5, 61952, -512, 62976, 2, "CHAMBER"},
};
const Foot* start(int level) {
    for (const auto& f : feet) if (f.level == level) return &f;
    return nullptr;
}
void __fastcall picture() {
    present();
    if (!current || !loaded || back || var<int>(RVA_COMPLETE)) return;
    if (sound_mod.pre) sound_mod.pre();
    const auto& f = *start(current->level);
    auto* it = player();
    const bool here = it && at<int16_t>(it, ITEM_ROOM) == f.room &&
        (at<int16_t>(it, ITEM_STATE) == f.state || at<int16_t>(it, ITEM_STATE) == 2) &&
        at<int16_t>(it, ITEM_HITPOINTS) > 0 && std::abs(at<int>(it, ITEM_POS_X) - f.x) < 1280 &&
        std::abs(at<int>(it, ITEM_POS_Y) - f.y) < 512 && std::abs(at<int>(it, ITEM_POS_Z) - f.z) < 1280;
    const bool down = (var<uint32_t>(RVA_INPUT_FLAGS) & (tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN)) != 0;
    const bool told = refused && GetTickCount64() - refused < 8000;
    quest_prompt(told ? current->save_words : here ? current->home_words : L"");
    if (here && !told && down && !held) {
        back = true;
        var<int>(RVA_COMPLETE) = 1;
    }
    held = down;
}

// Home's first four weapon bits and three ammunition counts have the same
// meaning. A new start adds the level's gifts once. A return replaces the shared
// part, leaving the local weapons, flares, crystals and artefacts there.
void kit_over(const uint8_t* home, uint8_t* r, bool fresh) {
    for (unsigned off : {2u, 4u, 6u}) {
        uint16_t bullets;
        memcpy(&bullets, home + off, 2);
        auto& n = at<uint16_t>(r, off);
        n = static_cast<uint16_t>((std::min)(9999, bullets + (fresh ? n : 0)));
    }
    for (unsigned i = 0; i < 2; ++i) {
        auto& n = r[REC_MEDI + i];
        n = static_cast<uint8_t>((std::min)(255, home[8 + i] + (fresh ? n : 0)));
    }
    if (home[0xC] && home[0xC] <= 4) r[REC_GUN] = home[0xC];
    auto& bits = r[REC_BITS];
    bits = static_cast<uint8_t>((fresh ? bits : bits & ~0x1E) | (home[0x2C] & 0x1E));
}
constexpr int things[] = {O_PUZZLE1, O_PUZZLE1+1, O_PUZZLE1+2, O_PUZZLE1+3,
    O_KEY1, O_KEY1+1, O_KEY1+2, O_KEY1+3, O_PICKUP1, O_PICKUP2};
void kit_back(Visit& v) {
    uint8_t* const r = record(0);
    uint8_t keep[RECORD];
    memcpy(keep, r, RECORD);
    fn<void(*)(int)>(RVA_MAKE_RECORD)(0);
    memcpy(v.kit, r, 8);
    memcpy(v.kit + 8, r + REC_MEDI, 2);
    v.kit[0xC] = r[REC_GUN] > 4 ? 1 : r[REC_GUN];
    v.kit[0x2C] = static_cast<uint8_t>((v.kit[0x2C] & ~0x1E) | (r[REC_BITS] & 0x1E) | 1);
    if (v.trip) {
        memcpy(v.trip->bag, r, RECORD);
        v.trip->packed = 1;
        for (size_t i = 0; i < std::size(things); ++i)
            v.trip->things[i] = static_cast<uint16_t>(fn<int(*)(int)>(RVA_INV_REQUEST)(things[i]));
    }
    memcpy(r, keep, RECORD);
}

// 0x3CE00 makes the start record, resets statistics, counters and mode flags,
// then calls Load. Intervene here so the engine itself does all those steps.
int __fastcall load_hook(int level, int kind) {
    if (!current || current->level != level || (kind != 1 && kind != 2)) return load(level, kind);
    Visit& v = *current;
    auto* const trip = v.trip;
    if (kind == 1) {
        auto* const r = record(level);
        if (trip && trip->packed) {
            memcpy(r, trip->bag, REC_GUN + 1);
            memcpy(r + REC_BITS, trip->bag + REC_BITS, 2);
            kit_over(v.kit, r, false);
        } else kit_over(v.kit, r, !trip || !trip->brought);
    }
    if (!load(level, kind) || !player()) return 0;
    if (kind == 2) {
        int counts[std::size(things)];
        for (size_t i = 0; i < std::size(things); ++i) counts[i] = fn<int(*)(int)>(RVA_INV_REQUEST)(things[i]);
        fn<void(*)(int)>(RVA_MAKE_RECORD)(level);
        kit_over(v.kit, record(level), false);
        fn<void(*)()>(RVA_KIT)();
        for (size_t i = 0; i < std::size(things); ++i)
            for (int n = counts[i]; n > 0; --n) fn<int(*)(int)>(RVA_INV_ADD_ITEM)(things[i]);
        at<int16_t>(player(), ITEM_HITPOINTS) = static_cast<int16_t>(again ? tr1::LARA_MAX_HITPOINTS : v.health);
    }
    if (trip && kind == 1 && trip->packed) {
        for (size_t i = 0; i < std::size(things); ++i)
            for (int n = trip->things[i] - fn<int(*)(int)>(RVA_INV_REQUEST)(things[i]); n > 0; --n)
                fn<int(*)(int)>(RVA_INV_ADD_ITEM)(things[i]);
    }
    loaded = true;
    return 1;
}

// Split only on instruction boundaries. The engine plays music, weather, setup
// and the closing scene. The caller handles films and the next destination.
struct Script {
    std::vector<int16_t> before, after;
    bool read(int level) {
        const auto* p = var<const int16_t*>(RVA_SEQUENCES + level * 8);
        bool passed = false;
        for (int i = 0; i < 64 && p; ) {
            const int op = p[i++];
            if (op == End) {
                before.push_back(End);
                after.push_back(End);
                return passed;
            }
            if (op == Complete || op == GameComplete) continue;
            if (op == Cut || op == RemoveGuns || op == RemoveAmmo || op == Rain || op == Dry || op == Snow) {
                (passed ? after : before).push_back(static_cast<int16_t>(op));
                continue;
            }
            if (i >= 64) return false;
            const int arg = p[i++];
            if (op == Film) continue;
            if (op == Level) {
                if (passed || arg != level) return false;
                passed = true;
            } else if (op == Angle || op == Music || op == Start || op == Reward || op == DeathHeight) {
                auto& out = passed ? after : before;
                out.push_back(static_cast<int16_t>(op));
                out.push_back(static_cast<int16_t>(arg));
            } else return false;
        }
        return false;
    }
};
void play(const std::vector<int16_t>& part, int kind) {
    fn<uint64_t(*)(const int16_t*, int)>(RVA_SEQUENCE)(part.data(), kind);
}
void finish(Visit& v, const Script& script) {
    quest_prompt(L"");
    if (script.after.size() > 1) play(script.after, 1);
    var<int>(RVA_LEVEL_NUMBER) = v.level;
    at<uint32_t>(iface(), IFACE_DONE) |= 1u << (v.level - 1);
    fn<int(*)()>(RVA_STATISTICS)();
    auto* r = record(v.level);
    v.ticks = at<uint32_t>(r, REC_TICKS);
    v.kills = at<uint32_t>(r, REC_KILLS);
    v.secrets = at<uint16_t>(r, REC_SECRETS);
}
uint32_t __fastcall title_hook() {
    if (!current) return title();
    Visit& v = *current;
    if (v.end != Visit::NotThere) return RUN_ENDS;
    uint8_t entry[BLOCK_STREAM];
    var<uint8_t>(RVA_NEW_GAME_PLUS) = 0;
    fn<void(*)()>(RVA_NEW_GAME)();
    again = false;
    for (;;) {
        Script script;
        if (!script.read(v.level)) {
            log("stages: unknown sequence in third game level %d", v.level);
            return RUN_ENDS;
        }
        const int kind = v.block.empty() ? 1 : 2;
        loaded = back = false;
        held = true;
        var<int>(RVA_COMPLETE) = 0;
        if (again) memcpy(base + RVA_BLOCK, entry, sizeof entry);
        else memcpy(entry, base + RVA_BLOCK, sizeof entry);
        if (kind == 2) memcpy(base + RVA_BLOCK, v.block.data(), BLOCK_SIZE);
        if (v.outfit > 0) {
            at<int>(iface(), two::IFACE_LEVEL_OUTFIT) = 0;
            at<uint8_t>(iface(), two::IFACE_CHOSEN) = static_cast<uint8_t>(v.outfit);
            at<int>(iface(), tr1::IFACE_OUTFIT) = v.outfit;
            if (kind == 2) var<int>(RVA_BLOCK + BLOCK_OUTFIT) = v.outfit;
        }
        play(script.before, kind);
        const auto result = fn<uint64_t(*)(int, int)>(RVA_RUN_LEVEL)(v.level, kind);
        if (!loaded) return RUN_ENDS;
        loaded = false;
        const int hp = player() ? at<int16_t>(player(), ITEM_HITPOINTS) : 0;
        if (!var<int>(RVA_COMPLETE)) {
            if (hp <= 0 && var<int>(RVA_PAGE) == 1 && var<int>(RVA_RING) == 5 && result == static_cast<unsigned>(v.level)) {
                again = true;
                continue;
            }
            v.end = Visit::Out;
            break;
        }
        v.health = hp;
        kit_back(v);
        if (back) {
            fn<void(*)(int)>(RVA_SNAPSHOT)(0);
            v.block.assign(base + RVA_BLOCK, base + RVA_BLOCK + BLOCK_SIZE);
            if (v.trip) v.trip->back(v.block);
            v.end = Visit::Back;
        } else {
            v.block.clear();
            finish(v, script);
            v.end = Visit::Finished;
            if (v.trip && v.trip->finish({v.ticks, v.kills, v.secrets}) && v.trip->waiting()) {
                if (v.checkpoint) v.checkpoint();
                v.level = v.trip->level;
                v.end = Visit::Out;
                again = false;
                continue;
            }
        }
        break;
    }
    return RUN_ENDS;
}

travel::EngineFile engine{L"tomb3.dll", EXPECTED_DLL_SHA256};
bool ready() {
    if (engine.check(false) != trek::Ready) return false;
    if (base) return base == reinterpret_cast<uint8_t*>(engine.known);
    HMODULE m = engine.known;
    if (!GetProcAddress(m, "run")) return false;
    auto* image = reinterpret_cast<uint8_t*>(m);
    const auto hook = [image](uint32_t rva, void* f, void** original) {
        for (const Entry& e : k_entries) if (rva == e.rva) {
            uint8_t bytes[16];
            memcpy(bytes, image + rva, sizeof bytes);
            return bytes[0] != 0xE9 && install_entry_hook(image + rva, bytes, sizeof bytes, e.steal, f, original);
        }
        return false;
    };
    if (!load && !hook(RVA_LOAD, reinterpret_cast<void*>(&load_hook), reinterpret_cast<void**>(&load))) return false;
    if (!hook(RVA_RUN_TITLE, reinterpret_cast<void*>(&title_hook), reinterpret_cast<void**>(&title))) return false;
    base = image;
    return true;
}
}  // namespace three

trek::Access check_three(const regions::Region& r, bool refresh) {
    const auto access = three::engine.check(refresh);
    if (access != trek::Ready) return access;
#ifdef STAGE_BOX
    const wchar_t* root = L"..\\3";
#else
    const std::wstring dir = std::wstring(module_dir()) + L"\\..\\3";
    const auto* root = dir.c_str();
#endif
    return travel::files(root, r, three::feet);
}
bool refuse_three() {
    if (!three::current) return false;
    three::refused = GetTickCount64();
    log("stages: no save in TR3 while she is there from Home");
    return true;
}
bool three_there() {
    if (!ready() || !three::ready()) return false;
    const auto open = eng::gate_three();
    return !open || open(three::base, &at<int>(exe(), eng::EXE_GAME));
}
bool visit_three(Visit& v) {
    v.end = Visit::NotThere;
    if (g_look || other_game() || !three::start(v.level) || !three_there()) return false;
    if (!v.block.empty() && (v.block.size() != tr3::BLOCK_SIZE || at<int16_t>(v.block.data(), tr3::BLOCK_LEVEL) != v.level)) return false;
    if (!three::pool() || !three::scratch() || !three::samples()) return false;
    if (v.block.empty()) v.block.reserve(tr3::BLOCK_SIZE);
    auto& game = at<int>(exe(), two::X_GAME);
    auto& last = at<int>(exe(), two::X_GAME_SET);
    auto& item = global<void*>(tr1::RVA_LARA_ITEM_PTR);
    auto& number = global<int>(tr1::RVA_LEVEL_NUMBER);
    const int game_was = game, last_was = last, level_was = number;
    void* const her = item;
    // Restore only borrowed callbacks, run variables and completion bits.
    // Leave live bindings, volume and device state alone.
    constexpr Span borrowed[] = {
        {0x0C, 0x10}, {0x28, 0x40}, {0xD8, 0xE8}, {0x2F0, 0x2F8}, {0x340, 0x378},
        {0x6BC, 0x6CC}, {0x6E4, 0x6E8}, {0x7E0, 0x7FC}, {0x804, 0x808}, {0x810, 0x814},
        {0x824, 0x828}, {0x840, 0x858}, {0xA8E, 0xA94}, {0xAB0, 0xAB4}, {0xAC0, 0xAC4}, {0xAE4, 0xAF8}
    };
    uint8_t* const t = iface();
    uint8_t saved[std::size(borrowed)][0x38];
    for (size_t i = 0; i < std::size(borrowed); ++i) memcpy(saved[i], t + borrowed[i].lo, borrowed[i].hi - borrowed[i].lo);
    travel::Handoff shared;
    shared.silence();
    item = nullptr;
    number = two::NO_LEVEL;
    at<void*(*)()>(t, 0x28) = &three::pool;
    at<void*(*)()>(t, 0x30) = &three::scratch;
    at<void*(*)()>(t, 0x38) = &three::samples;
    at<int(*)(int, const void*)>(t, 0xD8) = &three::no_save;
    at<void*(*)(int)>(t, 0xE0) = &three::empty_slot;
    three::present = at<void(*)()>(t, 0x2F0);
    at<void(*)()>(t, 0x2F0) = &three::picture;
    at<int>(t, 0x358) = -1;
    at<int>(t, 0x6BC) = 1;
    at<uint32_t>(t, 0x854) |= tr3::NO_LEGAL_PAGES;
    shared.begin();
    game = last = 2;
    three::current = &v;
    three::refused = 0;
    other_game() = true;
    quest_leaves();
    log("stages: into TR3, level %d", v.level);
    reinterpret_cast<void(*)(void*)>(GetProcAddress(reinterpret_cast<HMODULE>(three::base), "run"))(t);
    three::current = nullptr;
    other_game() = false;
    quest_prompt(L"");
    game = game_was;
    last = last_was;
    shared.end();
    for (size_t i = 0; i < std::size(borrowed); ++i) memcpy(t + borrowed[i].lo, saved[i], borrowed[i].hi - borrowed[i].lo);
    item = her;
    number = level_was;
    shared.music();
    log("stages: back from TR3, level %d, result %d", v.level, int(v.end));
    return v.end != Visit::NotThere;
}
