// The gate from Lara's Home to Tomb Raider II's Great Wall and back (stage_two.inl, stages.cpp), with both games' engines in
// a test process (stage_box.h): stage_two_test <tomb1_orig.dll> <the game's folder "1"> <tomb2.dll>
#include "stage_box.h"
#include "../src/quest.h"
#include "../src/film_hook.h"
#include "../src/test_guard.h"

using namespace box;
static uint8_t* g_t = nullptr;
template <class T> static T& two(uint32_t r) { return *reinterpret_cast<T*>(g_t + r); }
static uint8_t* her2() { return two<uint8_t*>(0x37CBB0); }
static int has2(int o) { return reinterpret_cast<int(__fastcall*)(int)>(g_t + 0x3AF80)(o); }
static int g_plan = 0, g_pics = 0, g_deaths = 0;
static uint32_t g_keys2 = 0;
static std::wstring g_seen_prompt;
static int g_wears = 0, g_dressed = 0, g_scenes = 0, g_pages = 0;
static std::vector<uint8_t> g_begins, g_worth;
static int g_music = 0;
static int64_t g_saved = -1;
static std::wstring g_save_prompt;
static int g_hp_in = 0, g_shotgun_in = 0, g_medi_in = 0, g_flares = 0;
static int g_last = 0, g_frame = 0, g_stop = 0, g_die = 0;
static std::vector<int> g_route;
static int __fastcall along(uint8_t* it) {
    const int lv = two<int>(0x15F208);
    if (lv != g_last) {
        g_last = lv;
        g_frame = box::g_page = 0;
        g_route.push_back(lv);
        printf("entry %d: guns %d %d %d %d %d %d, flares %d, packs %d %d, key %d\n", lv, has2(0x88), has2(0x89), has2(0x8A),
               has2(0x8B), has2(0x8C), has2(0x8D), has2(0x98), has2(0x95), has2(0x96), has2(0xC1));
        if (g_plan == 6 && lv >= 3)
            check(has2(0x88) && has2(0x8A) && has2(0x8B) && has2(0x8C) && has2(0x8D) && has2(0x98) == 1 &&
                  has2(0x95) == lv + 1 && has2(0x96) == 2 && has2(0xC1) == 1, "supplies on entry to %d", lv);
    }
    ++g_frame;
    box::g_keys = 0;
    if (g_frame == 6 && g_plan == 6) {
        const auto add = reinterpret_cast<int(__fastcall*)(int)>(g_t + 0x3A650);
        if (lv == 2) for (int o : {0x8B, 0x8C, 0x8D, 0x98, 0xC1}) add(o);
        if (lv != g_stop) add(0x95);
    }
    if (lv == g_die && g_frame == 35) {
        g_die = 0;
        at<int16_t>(it, 0x26) = 0;
    }
    if (lv == g_stop && g_frame > 185 && g_frame % 2 && !g_prompt.empty()) box::g_keys = ACTION;
    if (g_frame == 180) check(g_prompt.empty() == (at<int16_t>(it, 0x26) <= 0), "return prompt only when alive at %d", lv);
    if ((lv != g_stop && g_frame == 200 && at<int16_t>(it, 0x26) > 0) || g_frame > 520) two<int>(0x164C24) = 1;
    return 1;
}
// the draw phase of TR2: what happens there. Plans: 1 look, hurt her, take a medipack, go to the way home and use it; 2 finish the stage; 3 die once, then as 1; 4 leave by the passport
static int __fastcall draw2() {
    ++g_pics;
    uint8_t* const it = her2();
    if (g_plan >= 6) return along(it);
    if (g_pics == 1) { g_wears = at<int32_t>(g_iface, 0x348); g_dressed = two<void*>(0x427F10 + g_wears * 0x68) != nullptr; g_hp_in = at<int16_t>(it, 0x26); g_shotgun_in = has2(0x88); g_medi_in = has2(0x95); g_flares = has2(0x98); }
    box::g_keys = 0;
    if (!g_prompt.empty()) g_seen_prompt = g_prompt;
    if (g_plan == 3 && g_pics == 30) at<int16_t>(it, 0x26) = 0;
    if (g_plan == 2 && g_pics == 2) g_begins.assign(g_t + 0x532720, g_t + 0x532720 + 0x6D0);
    if (g_pics == 2) {                               // what all its secrets are worth, by object; the level's music
        g_worth.assign(g_t + 0x5396C0, g_t + 0x539700);
        g_music = two<int32_t>(0x434D40);
    }
    if (g_plan == 5 && g_pics == 30) {               // she saves there, as its passport does (0x26720)
        g_saved = reinterpret_cast<int64_t(__fastcall*)(int)>(g_t + 0x26720)(3);
        g_seen_prompt.clear();
    }
    if (g_plan == 5 && g_pics == 40) g_save_prompt = g_prompt;
    if (g_plan == 5 && g_pics == 60) g_plan = 1, g_pics = 200;
    if (g_plan == 2 && g_pics == 40) two<int32_t>(0x164C24) = 1;
    if (g_plan == 4 && g_pics == 40) box::g_keys = 0x100;
    if ((g_plan == 1 || g_plan == 3) && g_pics > 200) {
        if (g_pics == 201 && g_plan == 1) { at<int16_t>(it, 0x26) = 432; reinterpret_cast<int(__fastcall*)(int)>(g_t + 0x3A650)(0x95); reinterpret_cast<int(__fastcall*)(int)>(g_t + 0x3A650)(0xC1); }
        if (g_pics > 220 && g_pics % 2) box::g_keys = ACTION;
    }
    return 1;
}
static int __fastcall passport2(int why) {      // TR2's inventory: at once "restart level", or the way out
    ++g_deaths;
    if (g_plan >= 6) g_last = 0;
    two<int32_t>(0x15F2A8) = why == 5 ? 1 : 2;
    two<int32_t>(0x142DA8) = 5;
    g_pics = why == 5 ? 100 : g_pics;
    return why == 5 ? 1 : 0x500;
}
// its last scene and its statistics page: no picture, and a key as soon as the page waits for one
static int __fastcall scene2() { ++g_scenes; return 4; }
static void __fastcall page2(uint32_t) { ++g_pages; box::g_page = 1; }
struct Books2 { std::vector<uint8_t> profile, block, begins, worth; std::vector<std::pair<int, int>> asked; int options = 0, scenes = 0, pages = 0, music = 0; };
static int trip(int plan) { g_plan = plan; g_pics = 0; g_seen_prompt.clear(); stages::test("two 1 60"); run(1); box::g_page = 0; run(2); return g_pics; }
int wmain(int argc, wchar_t** argv) {
    if (argc < 4 || !box::open(argv[1], argv[2])) return 2;
    wchar_t temp[MAX_PATH];
    if (!GetTempPathW(MAX_PATH, temp)) return 2;
    g_loud = argc > 4;
    check(install_stages(), "installed");
    g_t = reinterpret_cast<uint8_t*>(LoadLibraryW(argv[3]));
    auto jump2 = [](uint32_t rva, void* to) { uint8_t* const f = g_t + rva; DWORD was; VirtualProtect(f, 12, PAGE_EXECUTE_READWRITE, &was); f[0] = 0x48, f[1] = 0xB8; memcpy(f + 2, &to, 8); f[10] = 0xFF, f[11] = 0xE0; };
    jump2(0x140A0, reinterpret_cast<void*>(&draw2));
    jump2(0x94510, reinterpret_cast<void*>(&i_nothing));
    jump2(0x38810, reinterpret_cast<void*>(&passport2));
    jump2(0x13F60, reinterpret_cast<void*>(&scene2));
    jump2(0xA36E0, reinterpret_cast<void*>(&page2));
    for (const uint32_t r : {0xA34E0, 0x3B940, 0xBE280, 0x94A80, 0xBAC20}) jump2(r, reinterpret_cast<void*>(&i_nothing));   // what that page draws
    g_home_file = 1;
    DeleteFileA((folder() + "home.trs").c_str());
    start(0);
    run(10);
    check(images::visitor(2) && images::visitor(2)->run == images::visit_two && !images::visitor(1) &&
          images::visitor(3) && !images::visitor(4) && !stages::test("trek india"), "no fallthrough from a missing visitor");
    const auto& gate = regions::k_regions[regions::find("wall")];
    check(trek::wall_access(false, true) == trek::Ready, "the door knows this installation before her choice");
    check(images::test_files(argv[3], temp, gate) == trek::Missing && images::test_files(L"missing.dll", temp, gate) == trek::Missing,
          "missing stage and missing visitor refused");
    check(images::test_files(argv[1], temp, gate) == trek::Different, "a different DLL refused before hooking");
    // she has been out: pistols, uzis, two medipacks
    const auto& j = *stages::join_from(0);
    put(144, 19, j.room_from, 3); run(1);
    until(AHEAD, 200, [&] { return level() == 1; });
    fn<int (*)(int)>(0x1F7D0)(0x57); fn<int (*)(int)>(0x1F7D0)(0x5D); fn<int (*)(int)>(0x1F7D0)(0x5D);
    put(72, 10, j.room_to, 2); run(1);
    until(AHEAD, 300, [&] { return level() == 0; });
    check(level() == 0, "home, her things put away (%s)", where().c_str());
    static int volume = -1;
    at<void*>(g_iface, 0x2B0) = reinterpret_cast<void*>(static_cast<void(__fastcall*)(int)>([](int v) { volume = v; }));
    at<int16_t>(g_iface, 0x85E) = 7;
    hold(0, 40);
    hp() = 700;
    const std::vector<uint8_t> v(g_iface, g_iface + sizeof g_iface);
    const int x = place()[0];
    check(!stages::finished_two(1) && stages::region_done("wall", false).empty(), "not finished yet: nothing for the book");
    g_outfit = 2;                                                               // (the training clothes of Home)
    trip(1);
    check(volume == 180, "the music is set to the player's volume again (%d)", volume);
    check(g_wears == 1 && g_dressed, "from Home in the training clothes she goes there in the expedition's: outfit %d, its model %s", g_wears, g_dressed ? "loaded" : "NOT loaded");
    check(g_pics > 200 && level() == 0 && place()[0] == x && !other_game(), "through the gate to the Great Wall and back to where she stood");
    check(g_hp_in == 1000 && g_shotgun_in == 1 && g_medi_in == 3 && g_flares == 2, "there: health %d (new), the Wall's own shotgun %d, medipacks %d (two of hers, one of its own), flares %d", g_hp_in, g_shotgun_in, g_medi_in, g_flares);
    check(g_seen_prompt == L"Back home", "where she came to her feet she is asked");
    objectives::Page goals;
    trek::pins(goals);
    check(goals.count == 1 && goals.pins[0].x == x && wcsstr(goals.pins[0].name, L"Great Wall") &&
          wcsstr(trek::offer(trek::Ready, false, trek::waiting()), L"Resume"), "the waiting Wall has her door marked on the map");
    check(hp() == 432, "back with the health she had there: %d", hp());
    stages::test("kitlog");
    say("    %s\n", g_log.back().c_str());
    size_t d = 0;
    for (size_t i = 0; i < v.size(); ++i) d += v[i] != g_iface[i];
    check(!d, "the exe's variables are as they were (%zu differ)", d);
    char path[64] = {};
    at<void(__fastcall*)(const char*, char*)>(g_iface, 0x10)("DATA\\LEVEL4.PHD", path);
    check(!strcmp(path, "DATA\\LEVEL4.PHD") && !at<int32_t>(g_exe, 0xF0438), "and files are looked for in the first game's folder (%s)", path);
    // out into Caves: what she brought is there
    put(144, 19, j.room_from, 3); run(1);
    until(AHEAD, 200, [&] { return level() == 1; });
    check(carries(0x55) == 1 && carries(0x57) == 1 && !carries(0x56) && carries(0x5D) == 4, "in Caves: shotgun %d, uzis %d, magnums %d, medipacks %d", carries(0x55), carries(0x57), carries(0x56), carries(0x5D));
    fn<int (*)(int)>(0x1FF80)(0x5D);                                            // one used
    put(72, 10, j.room_to, 2); run(1);
    until(AHEAD, 300, [&] { return level() == 0; });
    Sleep(300);
    start(0);                                                                   // Home begun anew
    run(10);
    hp() = 555;
    g_outfit = 10;                                                              // (dressed for town)
    trip(1);
    check(g_wears == 10 && g_dressed, "dressed otherwise since: outfit %d, its model %s", g_wears, g_dressed ? "loaded" : "NOT loaded");
    check(g_hp_in == 555 && g_medi_in == 3 && has2(0xC1) >= 1, "again, after Home was begun anew: as she left it: health %d, medipacks %d (one used in Caves), the Wall's key %d", g_hp_in, g_medi_in, has2(0xC1));
    // saved in Caves; at Home again she finishes the Wall; then the save is loaded: the Wall is as it was when she saved
    put(144, 19, j.room_from, 3); run(1);
    until(AHEAD, 200, [&] { return level() == 1; });
    const int kits = carries(0x5D);
    fn<void (*)(int)>(0x3C3C0)(0);
    at<int(__fastcall*)(int, const void*)>(g_iface, 0xD8)(4, g_base + 0x4F45C0);
    put(72, 10, j.room_to, 2); run(1);
    until(AHEAD, 300, [&] { return level() == 0; });
    trip(2);
    check(level() == 0 && stages::two_block(1).empty(), "the Wall is finished after the save");
    g_menu = Menu::Load;
    hold(0x100, 2);
    go_on();
    run(3);
    check(g_running && level() == 1 && carries(0x5D) == kits, "the save made in Caves is loaded (%s; medipacks %d)", where().c_str(), carries(0x5D));
    put(72, 10, j.room_to, 2); run(1);
    until(AHEAD, 300, [&] { return level() == 0; });
    trip(1);
    check(level() == 0 && g_medi_in == kits && g_seen_prompt == L"Back home" && has2(0xC1) == 3, "from there to the Wall as it was at the save: medipacks %d of %d, its keys %d (two, and one more each time)", g_medi_in, kits, has2(0xC1));

    trip(3);
    check(g_deaths == 1 && level() == 0, "she dies there once, starts again and comes home (%s)", where().c_str());
    hp() = 600;
    trip(4);
    check(hp() == 600 && level() == 0, "out by the passport: home as she was");
    int asked = g_awards;
    trip(2);
    const std::wstring page = stages::region_done("wall", false);
    check(stages::finished_two(1) && page.find(L"The Great Wall: ") == 0, "the Wall is behind her, and in the book: %ls", page.c_str());
    check(level() == 0 && stages::two_block(1).empty(), "the stage finished: home, and it begins anew next time");
    check(g_awards > asked && g_pages, "and its own statistics page is shown, which asks for %d achievements", g_awards - asked);
    // A game under test (test_guard.h). What those statistics would ask for (0x7EB50), for every stage; the table is the same one.
    const auto all_stages = [] {
        const int32_t level_was = two<int32_t>(0x15F208), complete_was = two<int32_t>(0x164C24);
        for (int l = 1; l <= 18; ++l) {
            two<int32_t>(0x15F208) = l, two<int32_t>(0x164C24) = 1;
            reinterpret_cast<void (*)()>(g_t + 0x7EB50)();
        }
        two<int32_t>(0x15F208) = level_was, two<int32_t>(0x164C24) = complete_was;
    };
    check(two<uint8_t*>(0x434EB0) == g_iface, "the second game has the table of the first");
    asked = g_awards;
    all_stages();
    const int usual = g_awards - asked, kept = guard::kept();
    void *const award = at<void*>(g_iface, guard::AWARD), *const options = at<void*>(g_iface, guard::WRITE_OPTIONS);
    guard::player(g_iface);
    asked = g_awards;
    all_stages();
    check(usual > 0 && g_awards == asked && guard::kept() - kept == usual, "the second game's 18 stages: %d achievements asked for; in a test %d get through, %d held back", usual,
          g_awards - asked, guard::kept() - kept);
    at<void*>(g_iface, guard::AWARD) = award, at<void*>(g_iface, guard::WRITE_OPTIONS) = options;
    // straight from the Wall to Greece: the turn in the game that ended in a crash
    trip(1);
    check(quest::journeys().go.load()("greece"), "home from the Wall she sails for Greece");
    go_on();
    run(5);
    check(g_running && level() == 5 && hp() == 1000, "and arrives (%s)", where().c_str());
    check(quest::journeys().home && quest::journeys().go.load()("home"), "and home");
    go_on();
    run(5);
    trip(1);
    check(level() == 0 && g_pics > 200, "and to the Wall once more");
    // a slot written in the other game does not touch the first game's file
    fn<void (*)(int)>(0x3C3C0)(0);
    at<int(__fastcall*)(int, const void*)>(g_iface, 0xD8)(3, g_base + 0x4F45C0);
    const std::string f3 = folder() + "slot_03.trs";
    WIN32_FILE_ATTRIBUTE_DATA t1{}, t2{};
    check(GetFileAttributesExA(f3.c_str(), GetFileExInfoStandard, &t1) != 0, "slot 3 has its stages beside it");
    at<int32_t>(g_exe, 0xF0438) = 1;
    Sleep(30);
    at<int(__fastcall*)(int, const void*)>(g_iface, 0xD8)(3, g_base + 0x4F45C0);
    at<int32_t>(g_exe, 0xF0438) = 0;
    check(GetFileAttributesExA(f3.c_str(), GetFileExInfoStandard, &t2) && !memcmp(&t1.ftLastWriteTime, &t2.ftLastWriteTime, 8), "TR2's slot 3 leaves it alone");
    // The game's books: its own sequence for the Wall from the first line to the last, and the way through the gate
    const auto wall = [&](bool own) {
        g_home_file = 0;
        DeleteFileA((folder() + "home.trs").c_str());
        start(14);
        run(3);
        start(0);
        run(10);
        g_outfit = 0;
        memset(g_iface + 0x9D8, 0, 0xAE0 - 0x9D8);
        memset(g_t + 0x532720, 0xCC, 0x6D0);         // (what a game of an hour ago has left there)
        memset(g_t + 0x532720, 0, 0x0C);
        g_asked.clear();
        g_options = g_scenes = g_pages = 0;
        images::two_own_way = own;
        trip(2);
        images::two_own_way = false;
        box::g_page = 0;
        Books2 b;
        b.profile.assign(g_iface + 0x9D8, g_iface + 0xAE0);
        b.block.assign(g_t + 0x532720, g_t + 0x532720 + 0x6D0);
        b.begins = g_begins, b.asked = g_asked, b.options = g_options, b.scenes = g_scenes, b.pages = g_pages, b.worth = g_worth, b.music = g_music;
        return b;
    };
    const Books2 a = wall(true), b = wall(false);
    const auto differ = [](const char* what, const std::vector<uint8_t>& x, const std::vector<uint8_t>& y, uint32_t base) {
        int n = 0;
        for (size_t i = 0; i < x.size() && i < y.size(); ++i)
            if (x[i] != y[i] && n++ < 24) printf("    %s +0x%X: the game's own %02X, ours %02X\n", what, base + static_cast<uint32_t>(i), x[i], y[i]);
        return n;
    };
    const int dp = differ("profile", a.profile, b.profile, 0x9D8), ds = differ("begins", a.begins, b.begins, 0x532720), db = differ("block", a.block, b.block, 0x532720);
    std::string first, second;
    for (const auto& [n, k] : a.asked) first += " " + std::to_string(n) + ":" + std::to_string(k);
    for (const auto& [n, k] : b.asked) second += " " + std::to_string(n) + ":" + std::to_string(k);
    printf("    achievements, the game's own:%s; ours:%s; scenes' pictures %d and %d, pages %d and %d, options written %d and %d\n", first.c_str(), second.c_str(), a.scenes, b.scenes, a.pages, b.pages, a.options, b.options);
    check(!ds, "the Wall begins with the same start record, counters and marks (%d bytes differ)", ds);
    check(!dp && !db && b.profile[0xAAC - 0x9D8] == 1, "finished, the two books are the same (%d and %d bytes differ), the Wall marked in the book of levels", dp, db);
    check(!a.asked.empty() && a.asked == b.asked && a.scenes && a.scenes == b.scenes && b.pages && a.options && a.options == b.options, "the same scene, page and achievements, the options written as often");
    const auto worth = [](const std::vector<uint8_t>& w) { return w.size() > 0x3C && w[0x20 + 6] == 1 && w[0x20 + 13] == 2 && w[0x20 + 15] == 1 && w[0x1C] == 4; };
    check(a.worth == b.worth && worth(b.worth) && a.music == b.music && b.music == 33, "all its secrets are worth a grenade launcher and three things more, as in the game; its music is track %d", b.music);
    // and when she comes back to it, or wants to save there
    trip(1);
    trip(1);
    check(worth(g_worth) && g_music == 33, "the same when she comes back to the stage as she left it");
    const std::vector<uint8_t> slot_was = g_slot;
    trip(5);
    check(!g_saved && g_slot == slot_was && g_save_prompt.find(L"No saving here") == 0 && level() == 0, "a save there is refused, nothing is written, and she is told: %ls", g_save_prompt.c_str());
    check(at<int(__fastcall*)(int, const void*)>(g_iface, 0xD8)(3, g_t + 0x532720) == 1 && g_slot != slot_was, "outside a visit a save of the second game is written as ever");
    g_slot = slot_was;                               // (that one had no level in it: the second game reads all slots as it sets up)
    // The two films before the Wall: once in a life, ours before the switch, the old ones behind the first that is not ours
    static std::string asked_films;
    static int shows = 0;                            // which of ours there are: 1 ANCIENT, 2 MODERN
    const auto opened = [] { std::string o; for (const std::string& f : g_films) o += " " + f; return o; };
    const auto look = [&](int ours_there) {
        shows = ours_there;
        asked_films.clear();
        g_films.clear();
        stages::test("films");
        trip(1);
        return asked_films + " >" + opened();
    };
    const auto new_life = [&] {
        g_home_file = 0;
        DeleteFileA((folder() + "home.trs").c_str());
        start(14);
        run(3);
        start(0);
        run(10);
    };
    new_life();
    const bool never = stages::been_on_the_wall();
    const std::string both = look(0);
    check(!never && stages::been_on_the_wall(), "a new life has not been on the Wall; behind the first visit it has");
    check(both == " > ANCIENT.FMV MODERN.FMV" && g_music == 33 && worth(g_worth) && at<int32_t>(g_iface, 0x6BC) == 0, "the first visit to the Wall has the game's two films, then the stage begins as ever (%s)", both.c_str());
    check(look(0) == " >", "the second has none");
    g_home_file = 1;
    Sleep(300);
    start(0);
    run(10);
    check(stages::been_on_the_wall(), "and still has after Home was begun anew");
    check(look(0) == " >", "nor has a visit after Home was begun anew");
    film::player() = [](const film::Due& d) {
        asked_films += std::string(" ") + d.old + (d.first ? " first" : " again") + (d.live && level() == 0 && !other_game() ? " at Home" : "");
        return (shows & (strcmp(d.old, "MODERN.FMV") ? 1 : 2)) != 0;
    };
    for (const auto& c : {std::pair<int, const char*>{0, " ANCIENT.FMV first at Home MODERN.FMV first at Home > ANCIENT.FMV MODERN.FMV"},
                          {2, " ANCIENT.FMV first at Home MODERN.FMV first at Home > ANCIENT.FMV"}, {1, " ANCIENT.FMV first at Home MODERN.FMV first at Home > MODERN.FMV"},
                          {3, " ANCIENT.FMV first at Home MODERN.FMV first at Home >"}}) {
        new_life();
        const std::string got = look(c.first);
        check(got == c.second, "ours %d:%s", c.first, got.c_str());
    }
    const std::string later = look(1);
    check(later == " ANCIENT.FMV again at Home >", "a later visit asks for ours alone:%s", later.c_str());
    // MODERN of ours with Home itself as its set: it has only begun when it answers, and the Wall waits until it is over
    film::player() = [](const film::Due& d) {
        asked_films += std::string(" ") + d.old + (g_film_ticks ? " under a film" : "");
        g_film_ticks = 25;
        return true;
    };
    new_life();
    asked_films.clear();
    stages::test("films");
    g_plan = 1, g_pics = 0;
    stages::test("two 1 60");
    run(20);
    const bool first_one = asked_films == " ANCIENT.FMV" && !g_pics;
    run(25);
    const bool second_one = asked_films == " ANCIENT.FMV MODERN.FMV" && !g_pics && !stages::been_on_the_wall();
    run(40);
    box::g_page = 0;
    check(first_one && second_one && g_pics && level() == 0 && stages::been_on_the_wall(), "films in the live Home are played one behind the other, then the Wall begins (%d %d %d)", first_one, second_one, g_pics);
    film::player() = nullptr;
    // A boat, death, home and a cold read of the snapshot. Common ammunition and the three other guns travel once.
    const int venice = regions::find("venice");
    trek::Life life;
    auto& visit = life.trips[venice];
    visit.begin(venice, 2, {});
    images::Visit v2;
    v2.level = 2; v2.trip = &visit; v2.home_words = L"Back home";
    v2.kit[8] = 3; v2.kit[9] = 2; v2.kit[0x2C] = 0x1B; v2.kit[6] = 36; v2.kit[4] = 80;
    g_plan = 6; g_die = g_stop = 3;
    check(images::visit_two(v2) && v2.end == images::Visit::Back && visit.state == trek::Away && visit.level == 3 &&
          g_route == std::vector<int>({2, 3, 3}), "Venice to the boat, death and home");
    const auto saved = trek::write(life);
    life = {};
    check(trek::read(saved.data(), saved.size(), life), "cold read of the visit");
    v2.block = visit.block;
    g_last = g_stop = 0;
    check(images::visit_two(v2) && v2.end == images::Visit::Finished && visit.state == trek::Finished &&
          g_route == std::vector<int>({2, 3, 3, 3, 4}), "boat and opera in one visit");
    check(v2.kit[8] == 6 && v2.kit[9] == 2 && v2.kit[6] == 36 && v2.kit[4] == 80 && (v2.kit[0x2C] & 0x1B) == 0x1B,
          "home once with all supplies: %d %d and %d %d", v2.kit[8], v2.kit[9], v2.kit[6], v2.kit[4]);
    new_life();
    g_home_file = 1;
    check(!stages::test("trek venice 1") && !stages::test("trek china 18") && !stages::test("trek rig 0") &&
          !stages::test("trek mars") && !stages::test("trek rig extra") && !stages::test("trek peru"), "test gate respects spans");
    auto go = [&](const char* cmd, int stop, int die, std::vector<int> expected) {
        g_route.clear();
        g_plan = 7; g_last = g_frame = 0; g_die = die; g_stop = stop;
        const bool ok = stages::test(cmd);
        if (ok) { run(1); box::g_page = 0; run(3); }
        check(ok && g_route == expected && level() == 0, "%s: %zu level starts, home at %d", cmd, g_route.size(), stop);
    };
    go("trek venice 2", 0, 0, {2, 3, 4});
    const int rig = regions::find("rig");
    auto& current = trek::current();
    check(current.trips[venice].brought && !stages::region_done("=venice", false).empty(), "Venice is in the book on return");
    go("trek rig", 7, 6, {5, 6, 6, 7});
    check(current.trips[rig].state == trek::Away && !current.trips[rig].brought && stages::finished_two(6) &&
          !stages::finished_two(7), "the underwater start has the way home");
    const auto local = folder();
    const std::wstring dir(local.begin(), local.end());
    start(0); run(5);
    check(current.trips[rig].level == 7 && current.trips[rig].block.size() == trek::BlockSize && current.trips[venice].brought,
          "restart resumes the paused rig and remembers Venice");
    goals = {}; goals.ko = true;
    trek::pins(goals);
    check(goals.count == 1 && wcsstr(goals.pins[0].name, L"3/6") && goals.pins[0].name[0] > 127, "Korean goal gives the stage and return point");
    stages::keep_beside(dir, 101);
    go("trek rig", 0, 0, {7, 8, 9, 10});
    start(0); run(5);
    check(current.trips[rig].brought && current.seen(rig, 7) && !stages::region_done("rig", false).empty(), "rig and films survive restart");
    for (int i = 2; i <= 10; ++i) {
        uint32_t ticks, kills, secrets;
        stages::record_of_two(i, &ticks, &kills, &secrets);
        check(stages::finished_two(i) && ticks > 0, "level %d after restart: %u ticks %u kills secrets %X", i, ticks, kills, secrets);
    }
    stages::recall_from(dir, 101); start(0); run(5);
    check(current.trips[rig].waiting() && !stages::finished_two(10) && current.trips[venice].brought, "earlier journal has no later results");
    stages::recall_from(dir, 999); start(0); run(5);
    check(current.empty() && !stages::finished_two(2), "a separate life has no Venice");
    go("trek tibet", 0, 0, {11, 12, 13, 14});
    go("trek xian", 0, 0, {15, 16, 17});
    check(current.trips[regions::find("china")].brought && stages::finished_two(17), "last level returns before the epilogue");
    printf("RESULT: %s\n", g_fail ? "FAIL" : "ALL PASS");
    return g_fail;
}
