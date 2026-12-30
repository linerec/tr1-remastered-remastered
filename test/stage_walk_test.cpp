// The stages in the game's own engine, offline (stage_box.h): stage_walk_test <tomb1_orig.dll> <the game's folder "1">
#include "stage_box.h"
#include "../src/quest.h"

#include <algorithm>

using namespace box;
using stages::Join;
using stages::Rect;
using stages::Way;

// What a stage is worth remembering: every item but Lara, its doors' and blocks' sectors, its flips.
struct Things {
    std::vector<std::vector<uint8_t>> items;
    std::vector<uint8_t> sectors, floor_data;
    struct Of { int room, x, z; };
    std::vector<Of> of;                              // whose sector
    int32_t flip = 0;
    uint16_t flips[10] = {};
};
Things things() {
    Things t;
    for (int i = 0; i < items(); ++i) {
        const uint8_t* const p = item(i);
        std::vector<uint8_t> v(p, p + 0x6C);
        v.insert(v.end(), p + tr1::ITEM_FLAGS, p + tr1::ITEM_FLAGS + 8);
        memset(&v[0], 0, 8);                         // the sector's height under it, what touches it: worked out each tick
        memset(&v[0x40], 0, 8);                      // (pointers)
        memset(&v[0x48], 0, 16);
        if (p == her()) v.clear();
        t.items.push_back(v);
    }
    for (int r = 0; r < global<int16_t>(tr1::RVA_ROOM_COUNT); ++r) {
        uint8_t* const rm = tr1::rooms() + r * tr1::ROOM_SIZE;
        const uint8_t* const s = at<uint8_t*>(rm, tr1::ROOM_SECTORS);
        const int n = at<int16_t>(rm, tr1::ROOM_NX) * at<int16_t>(rm, tr1::ROOM_NZ);
        for (int i = 0; i < n; ++i) {
            const size_t k = t.sectors.size();
            t.sectors.insert(t.sectors.end(), s + i * tr1::SECTOR_STRIDE, s + (i + 1) * tr1::SECTOR_STRIDE);
            t.sectors[k + 2] = t.sectors[k + 3] = t.sectors[k + 6] = t.sectors[k + 7] = 0;                       // (nobody's)
            t.of.push_back({r, (at<int32_t>(rm, tr1::ROOM_X) >> 10) + i / at<int16_t>(rm, tr1::ROOM_NZ), (at<int32_t>(rm, tr1::ROOM_Z) >> 10) + i % at<int16_t>(rm, tr1::ROOM_NZ)});
        }
    }
    t.flip = global<int32_t>(0x420D64);
    memcpy(t.flips, &global<uint16_t>(0x41D760), sizeof t.flips);
    return t;
}
// `loosely`: two runs of the same level: which way a creature looks and moves is chance, a frame is a matter of time.
int differ(Things a, Things b, const char* what, bool loosely = false) {
    int n = 0;
    if (loosely)
        for (auto* t : {&a, &b})
            for (auto& v : t->items) {
                if (v.empty()) continue;
                const int o = *reinterpret_cast<const int16_t*>(&v[0x10]);
                memset(&v[0x1A], 0, 8);              // frame, room and links
                memset(&v[0x28], 0, 2);              // the box it is in
                if (o >= 5 && o <= 35 && *reinterpret_cast<const int16_t*>(&v[0x26]) <= 0) memset(&v[0xC], 0, 4);   // (a mummy burst to pieces: the game's own save forgets that too)
                memset(&v[0x70], 0, 4);              // (drawn or not)
                // What the game's own save forgets, with no stage beside it (`alone` shows it): that somebody looked, what
                // touches it, a block's last push, a dead mummy's mark, the step a trap is in, the camera's target.
                v[0x6C] &= 0xBF, memset(&v[8], 0, 4);
                if (o >= 48 && o <= 51) memset(&v[0x3C], 0, 2);
                if (o >= 5 && o <= 35 && *reinterpret_cast<const int16_t*>(&v[0x26]) <= 0) v[0x2D] &= 0x7F;
                if (o >= 35 && o <= 47) memset(&v[0x18], 0, 2);
                if (o == 169) memset(&v[0x2C], 0, 2);
                if (o >= tr1::O_DOOR1 && o <= tr1::O_TRAPDOOR2 && *reinterpret_cast<const int16_t*>(&v[0x2A]) > 0) v[0x2A] = 1, v[0x2B] = 0;   // (its time runs)
                if (o >= tr1::O_DOOR1 && o <= tr1::O_TRAPDOOR2) memset(&v[0x18], 0, 2);   // (how far it has swung; the state counts)
                if (o >= 5 && o <= 35 && *reinterpret_cast<const int16_t*>(&v[0x26]) <= 0) v[0x6C] = 0, v[0x26] = v[0x27] = 0;   // (dead: the game's own save lays one that is still falling to rest at once)
                memset(&v[0x22], 0, 4);
                if ((o >= 5 && o <= 35) || (o >= 0x54 && o <= 0x96)) memset(&v[0x64], 0, 6), memset(&v[0x12], 0, 8), memset(&v[0x58], 0, 12);
            }
    for (size_t i = 0; i < a.items.size() && i < b.items.size(); ++i)
        if (a.items[i] != b.items[i]) {
            if (++n > 6) continue;
            say("    %s: item %zu (object %d) differs:", what, i, a.items[i].empty() ? 0 : *reinterpret_cast<const int16_t*>(&a.items[i][0x10]));
            for (size_t k = 0; k + 1 < a.items[i].size() && k + 1 < b.items[i].size(); k += 2)
                if (memcmp(&a.items[i][k], &b.items[i][k], 2)) say(" +%zX %04X>%04X", k, *reinterpret_cast<const uint16_t*>(&a.items[i][k]), *reinterpret_cast<const uint16_t*>(&b.items[i][k]));
            say("\n");
        }
    if (a.sectors != b.sectors) {
        size_t k = 0, m = 0;
        for (size_t i = 0; i < a.sectors.size() && i < b.sectors.size(); ++i) if (a.sectors[i] != b.sectors[i]) { if (!m++) k = i; }
        const Things::Of& o = a.of[k / tr1::SECTOR_STRIDE];
        say("    %s: %zu bytes of the sectors differ, first +%zu of sector %d %d in room %d: %02X > %02X\n", what, m, k % tr1::SECTOR_STRIDE, o.x, o.z, o.room, a.sectors[k], b.sectors[k]);
        ++n;
    }
    if (a.flip != b.flip || memcmp(a.flips, b.flips, sizeof a.flips)) { say("    %s: the flips differ\n", what); ++n; }
    return n;
}

// She stands somewhere in the hall of `j`, on the side from which it goes `on` (or back).
bool stand_in(const Join& j, bool on) {
    if (on && j.from == 10) {                        // (before the hall's own locked doors: the key is turned)
        if (!put(40, 46, j.room_from, 0)) return false;
        trigger({73, 74});
        run(90);
        return true;
    }
    if (on && j.begins) return put(18, 19, j.room_from, 3);                // (the corridor that ends in the shaft)
    const Rect& a = on ? j.back : j.on;
    const int mx = (a.x0 + a.x1) / 2, mz = (a.z0 + a.z1) / 2;             // (from the middle: things stand at the walls)
    for (int away = 0; away < 8; ++away)
    for (int x = a.x0; x <= a.x1; ++x)
        for (int z = a.z0; z <= a.z1; ++z) {
            if (abs(x - mx) + abs(z - mz) != away) continue;
            int32_t p[3] = {x * 1024 + 512, 0, z * 1024 + 512};
            if (!on) Way::on(j).point(p);
            if (!put(p[0] >> 10, p[2] >> 10, on ? j.room_from : j.room_to, 0)) continue;
            run(1);
            return true;
        }
    return false;
}
// Every change of stages, as it was the moment before and the moment after.
struct Change { int from, to; Things left, found; };
std::vector<Change> g_changes;
int g_from = -1;                                     // (the command line: only the join out of this level)
void watch(bool before) {
    static Things was;
    static int level_was;
    if (before) {
        level_was = level();
        was = things();
    } else if (level() != level_was) {
        g_changes.push_back({level_was, level(), was, things()});
    }
}
// She runs through the hall until she is in the other stage.
bool cross(const Join& j, bool on) {
    const Rect& b = on ? j.on : j.back;
    const int to = on ? j.to : j.from;
    const auto way = way_to([&](const Spot& s) {
        int32_t p[3] = {s.x, 0, s.z};
        if (!on) Way::back(j).point(p);
        return stages::in(b, p[0], p[2]);
    });
    if (way.empty() && !j.begins) { say("    no way over the floor\n"); return false; }
    g_look_on = &watch;
    follow(way, [&] { return level() == to; });
    if (j.begins) {                                  // over the edge, and nothing pressed while she drops
        at<int16_t>(her(), tr1::ITEM_ROT_Y) = static_cast<int16_t>(0xC000);
        until(AHEAD, 80, [&] { return level() == to || (at<uint16_t>(her(), tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE); });
    }
    const bool ok = until(j.begins ? 0 : AHEAD, j.cut ? 150 : 20, [&] { return level() == to; });
    g_look_on = nullptr;
    return ok;
}

void crossings() {
    for (const Join& j : stages::k_joins) {
        if (g_from >= 0 && j.from != g_from) continue;
        say("%d to %d\n", j.from, j.to);
        g_changes.clear();
        if (!start(j.from)) { check(false, "level %d starts", j.from); continue; }
        run(5);
        check(images::resident(j.to), "level %d lies beside level %d", j.to, j.from);
        if (!stand_in(j, true)) { check(false, "she can be put into the hall of level %d", j.from); continue; }
        hp() = 777;
        const bool on = cross(j, true);
        check(on, "she walks on into level %d (%s)", j.to, where().c_str());
        if (!on) continue;
        check(hp() == 1000, "she is well there: a new level");
        hp() = 555;
        if (j.cut) say("    the camera at %d %d %d, %d from her\n", global<int32_t>(0x420C40), global<int32_t>(0x420C44), global<int32_t>(0x420C48),
                       static_cast<int>(hypot(global<int32_t>(0x420C40) - place()[0], global<int32_t>(0x420C48) - place()[2])));
        hold(0, 60);
        if (j.cut) {                                 // one way, and she lives
            check(level() == j.to && hp() == 555, "%s", where().c_str());
            check(!differ(g_changes[0].left, [&] { images::peek(j.from); const Things t = things(); images::unpeek(); return t; }(), "the earlier stage"), "level %d lies as she left it", j.from);
            continue;
        }
        if (j.from == 6) continue;                   // (a swim with the current: there is no way back in the game either)
        if (!stand_in(j, false)) { check(false, "she can be put into the hall of level %d", j.to); continue; }
        const bool back = cross(j, false);
        check(back, "and back into level %d (%s)", j.from, where().c_str());
        if (!back) continue;
        check(hp() == 555, "her health comes along");
        check(!differ(g_changes[0].left, g_changes[1].found, "the earlier stage"), "level %d is as she left it", j.from);
        hold(0, 5);
        const bool again = stand_in(j, true) && cross(j, true);
        check(again && hp() == 555, "and again, for she has been there");
        check(again && !differ(g_changes[1].left, g_changes[2].found, "the later stage"), "level %d is as she left it", j.to);
    }
}

// A stage entered on foot for the first time against the same one started the game's own way and walked to the same place.
void first_time() {
    for (const Join& j : stages::k_joins) {
        if (g_from >= 0 && j.from != g_from) continue;
        if (!j.from) continue;
        say("level %d: started, and walked into from %d\n", j.to, j.from);
        if (!start(j.to)) { check(false, "level %d starts", j.to); continue; }
        run(3);
        const auto goal = [&](const Spot& s) {
            int32_t p[3] = {s.x, 0, s.z};
            Way::back(j).point(p);
            return stages::in(j.on, p[0], p[2]);
        };
        const auto way = j.cut ? std::vector<Spot>() : way_to(goal);       // (there she comes in where the stage begins)
        if (way.empty() && !j.cut) { check(false, "a way from its start to the strip"); continue; }
        follow(way, [&] { return goal(spot()); });
        hold(0, 200);
        const Things own = things();
        say("    %s\n", where().c_str());
        if (!start(j.from) || (run(5), !stand_in(j, true)) || !cross(j, true)) { check(false, "she walks in"); continue; }
        hold(0, 200);
        say("    %s\n", where().c_str());
        check(!differ(own, things(), "own start > walked in", true), "level %d is the same either way", j.to);
    }
}

const Join& join(int from) { return *stages::join_from(from); }
constexpr uint32_t OPTION = 0x100;
constexpr uint32_t RVA_STATS = 0x4F4BCC, RVA_RECORDS = 0x4F45CC;
struct Counts { uint32_t ticks, kills, pickups, secrets, shots; };
Counts counts() {
    uint8_t* const p = g_base + RVA_STATS;
    return {at<uint32_t>(p, 4), at<uint16_t>(p, 0x10), at<uint8_t>(p, 0x1A), at<uint16_t>(p, 0x18), at<uint32_t>(p, 8)};
}
int nth(int object_, int n = 0) {
    for (int i = 0; i < items(); ++i) if (object(i) == object_ && !n--) return i;
    return -1;
}
// A creature of the live level dies as from her shots.
void kill(int i) {
    trigger({i});
    run(3);
    at<int16_t>(item(i), tr1::ITEM_HITPOINTS) = 0;
    run(60);
}
// She takes what lies at item `i`: stands on it and presses the action key, by the engine's own pickup.
bool take_item(int i) {
    const int32_t* const p = &at<int32_t>(item(i), tr1::ITEM_POS_X);
    const int o = object(i), had = carries(o);
    if (!put(p[0] >> 10, p[2] >> 10, at<int16_t>(item(i), tr1::ITEM_ROOM), 0)) return false;
    memcpy(place(), p, 12);
    run(2);
    until(ACTION, 90, [&] { return carries(o) > had; });
    run(40);
    return carries(o) > had;
}
void save_slot() {                                  // as the game's save menu: the snapshot, then the slot through the interface
    fn<void (*)(int)>(0x3C3C0)(0);
    at<int(__fastcall*)(int, const void*)>(g_iface, 0xD8)(3, g_base + 0x4F45C0);
}
bool load_slot() {                                  // the passport, the slot read, the runner once more
    g_menu = Menu::Load;
    hold(OPTION, 2);
    if (g_running) return false;
    go_on();
    run(3);
    return g_running;
}

void saves() {
    say("saving in a stage with another one left behind\n");
    start(1);
    run(5);
    const int wolf = nth(7), medi = nth(0x5D);
    kill(wolf);
    const bool took = medi >= 0 && take_item(medi);
    check(took, "a medipack taken in Caves (item %d)", medi);
    const int medis = carries(0x5D);
    g_changes.clear();
    if (!stand_in(join(1), true) || !cross(join(1), true)) { check(false, "into Vilcabamba"); return; }
    check(carries(0x5D) == medis, "the medipack comes along (%d, %d)", medis, carries(0x5D));
    const int medi2 = nth(0x5D);
    check(medi2 >= 0 && take_item(medi2), "a medipack taken in Vilcabamba (item %d)", medi2);
    run(5);
    const Things two = things();
    const Counts c = counts();
    save_slot();
    say("    %s\n    %s\n", g_log.back().c_str(), where().c_str());
    // things go on, then the save is loaded
    stand_in(join(1), false) && cross(join(1), false);
    run(50);
    check(load_slot(), "the save is loaded (%s)", where().c_str());
    check(level() == 2, "she is in Vilcabamba");
    check(!differ(two, things(), "saved > loaded", true), "Vilcabamba is as it was saved");
    check(counts().pickups == c.pickups && counts().kills == c.kills, "its counts too");
    check(carries(0x5D) == medis + 1, "her medipacks: %d of %d", carries(0x5D), medis + 1);
    const Things left = g_changes[0].left;
    g_changes.clear();
    check(stand_in(join(1), false) && cross(join(1), false), "back to Caves");
    if (!g_changes.empty()) check(!differ(left, g_changes[0].found, "left > after the save", true), "Caves is as she left it");
    check(at<int16_t>(item(wolf), tr1::ITEM_HITPOINTS) <= 0, "the dead wolf is dead (hp %d, flags %X)", at<int16_t>(item(wolf), tr1::ITEM_HITPOINTS), flags(wolf));
}

void deaths() {
    say("dying in the second stage\n");
    start(1);
    run(5);
    const int medi = nth(0x5D);
    take_item(medi);
    const int medis = carries(0x5D);
    stand_in(join(1), true) && cross(join(1), true);
    check(level() == 2, "in Vilcabamba with %d medipacks", medis);
    const int medi2 = nth(0x5D);
    take_item(medi2);
    check(carries(0x5D) == medis + 1, "one more there");
    g_menu = Menu::Restart;
    g_menus = 0;
    hp() = 0;
    for (int i = 0; i < 400 && g_running; ++i) run(1);
    check(!g_running && g_menus == 1 && g_result == 2, "she dies, the passport opens, level 2 starts again (result %d)", g_result);
    go_on();
    run(3);
    check(level() == 2 && hp() == 1000, "%s", where().c_str());
    check(carries(0x5D) == medis, "with what she came in with: %d of %d", carries(0x5D), medis);
    check(at<int16_t>(item(medi2), tr1::ITEM_FLAGS) != 6 && counts().pickups == 0, "the medipack lies there again");
    check(images::resident(1), "Caves still lies beside it");
    g_changes.clear();
    check(stand_in(join(1), false) && cross(join(1), false), "she can go back to Caves");
    check((flags(medi) & 6) == 6, "where the medipack is still taken");
    // items found in a later stage, then back and dying in the earlier one
    say("dying in the first stage after finding things in the second\n");
    start(1);
    run(5);
    stand_in(join(1), true) && cross(join(1), true);
    take_item(nth(0x5D));
    const int with = carries(0x5D);
    stand_in(join(1), false) && cross(join(1), false);
    hp() = 0;
    for (int i = 0; i < 400 && g_running; ++i) run(1);
    go_on();
    run(3);
    const int now = carries(0x5D);
    stand_in(join(1), true) && cross(join(1), true);
    check(now == with || (flags(nth(0x5D)) & 6) != 6, "the medipack of Vilcabamba is neither hers nor there: she had %d, has %d, item flags %X", with, now, flags(nth(0x5D)));
}

void things_carried() {
    say("keys stay with their stage\n");
    start(1);
    run(5);
    fn<int (*)(int)>(0x1F7D0)(0x81);
    stand_in(join(1), true) && cross(join(1), true);
    // (Vilcabamba has a key of its own kind; Caves none)
    check(carries(0x81) == 0, "a key of Caves is not carried into Vilcabamba (%d)", carries(0x81));
    fn<int (*)(int)>(0x1F7D0)(0x81);
    fn<int (*)(int)>(0x1F7D0)(0x6E);
    const int k = carries(0x81), z = carries(0x6E);
    stand_in(join(1), false) && cross(join(1), false);
    stand_in(join(1), true) && cross(join(1), true);
    check(carries(0x81) == k && carries(0x6E) == z && k == 1 && z == 1, "Vilcabamba's key and idol wait there (%d %d)", carries(0x81), carries(0x6E));
    save_slot();
    check(load_slot() && carries(0x81) == 1 && carries(0x6E) == 1, "and after a save (%d %d)", carries(0x81), carries(0x6E));
    stand_in(join(1), false) && cross(join(1), false);
    save_slot();                                     // in Caves, the keys lie in Vilcabamba
    check(load_slot() && level() == 1, "saved and loaded in Caves");
    stand_in(join(1), true) && cross(join(1), true);
    check(level() == 2 && carries(0x81) == 1 && carries(0x6E) == 1, "and after a save made in Caves (%d %d)", carries(0x81), carries(0x6E));
}

// She dies, and the passport starts the stage again (the engine offers that only to the dead).
bool die_and_restart() {
    g_menu = Menu::Restart;
    const int l = level();
    hp() = 0;
    for (int i = 0; i < 400 && g_running; ++i) run(1);
    if (g_running || g_result != l) return false;
    go_on();
    run(5);
    return g_running && level() == l && hp() == 1000;
}
int lights(int level_, int room_, bool hd) {        // of a room of a stage, live or not
    uint8_t* const d = level_ == level() ? g_base + images::DATA_LO : images::data_mut(level_);
    uint8_t* const rm = at<uint8_t*>(d, tr1::RVA_ROOMS_PTR - images::DATA_LO) + room_ * tr1::ROOM_SIZE;
    return hd ? at<int32_t>(rm, 0x68) : at<int16_t>(rm, 0x46);
}
void restarts() {
    say("a stage started again and again\n");
    for (const Join& j : stages::k_joins) {
        if (!j.from) continue;
        for (const bool later : {true, false}) {    // the live one is the later, the earlier of the two
            start(later ? j.to : j.from);
            run(5);
            const int other = later ? j.from : j.to, room_ = later ? j.room_from : j.room_to;
            const int a = lights(other, room_, false), c = lights(other, room_, true);
            bool all = true;
            for (int k = 0; k < 4; ++k) all = die_and_restart() && all;
            check(all, "she dies in level %d four times and starts again", level());
            check(lights(other, room_, false) == a && lights(other, room_, true) == c, "the hall of %d keeps its lights while %d starts four times: %d and %d, then %d and %d",
                  other, level(), a, c, lights(other, room_, false), lights(other, room_, true));
        }
    }
}
// The game's own way for the same: killed, saved, loaded in one stage, no other in play.
void own_saves() {
    say("the game's own save, one stage\n");
    for (const int l : {5, 10, 11}) {
        start(l);
        run(5);
        for (int i = 0; i < items(); ++i) if (object(i) >= 7 && object(i) <= 34) trigger({i});
        for (int t = 0; t < 60; ++t) { hp() = 1000; run(1); }
        for (int i = 0; i < items(); ++i) if (object(i) >= 7 && object(i) <= 34 && i % 2) at<int16_t>(item(i), tr1::ITEM_HITPOINTS) = 0;
        for (int t = 0; t < 60; ++t) { hp() = 1000; run(1); }
        const Things was = things();
        save_slot();
        load_slot();
        differ(was, things(), "saved > loaded", true);
    }
}
// Everything in the earlier stage is set going (doors, trapdoors, creatures, floods), half the creatures die; then she
// walks on, saves there, loads, and comes back.
void storm() {
    for (const Join& j : stages::k_joins) {
        if (!j.from || j.from == 6 || j.cut || (g_from >= 0 && j.from != g_from)) continue;
        say("level %d turned upside down, %d entered, saved and loaded there\n", j.from, j.to);
        start(j.from);
        run(5);
        if (!stand_in(j, true)) { check(false, "she stands in the hall"); continue; }
        int doors = 0, beasts = 0, dead = 0;
        for (int i = 0; i < items(); ++i) {
            const int o = object(i);
            const bool door = o >= tr1::O_DOOR1 && o <= tr1::O_TRAPDOOR2, beast = o >= 7 && o <= 34;
            if ((flags(i) & 6) == 6 || !(door || beast)) continue;
            if (door && at<uint16_t>(item(i), tr1::ITEM_CODE_FLAGS) & 0x4000) continue;   // (open from the start: a trigger shuts it)
            trigger({i});
            doors += door, beasts += beast;
        }
        for (int m = 0; m < 3 && j.from != 3; ++m) trigger({3 << 10 | m});        // (the Lost Valley's flood is the way itself)
        for (int t = 0; t < 60; ++t) { hp() = 1000; run(1); }
        for (int i = 0; i < items(); ++i)
            if (object(i) >= 7 && object(i) <= 34 && at<int16_t>(item(i), tr1::ITEM_HITPOINTS) > 0 && i % 2) {
                at<int16_t>(item(i), tr1::ITEM_HITPOINTS) = 0;
                ++dead;
            }
        for (int t = 0; t < 60; ++t) { hp() = 1000; run(1); }
        if (!stand_in(j, true)) { check(false, "she stands in the hall"); continue; }
        g_changes.clear();
        if (!cross(j, true)) { check(false, "she walks on (%s)", where().c_str()); continue; }
        for (int t = 0; t < 200; ++t) { hp() = 1000; run(1); }           // (its doors are still opening)
        const Things later = things();
        save_slot();
        if (!load_slot() || level() != j.to) { check(false, "saved and loaded"); continue; }
        check(!differ(later, things(), "saved > loaded", true), "level %d: %d doors opened, %d creatures woken, %d of them killed; level %d is as it was saved", j.from, doors, beasts, dead, j.to);
        if (!stand_in(j, false) || !cross(j, false)) {  check(false, "she walks back (%s)", where().c_str()); continue; }
        check(!differ(g_changes[0].left, things(), "left > after the save", true), "level %d is as she left it", j.from);
    }
}
void memory() {
    say("what each stage takes of the pool\n");
    for (int l = 0; l < 20; ++l) {
        if (!start(l)) { check(false, "level %d starts", l); continue; }
        run(3);
        say("    level %2d: %.1f MiB, %d rooms, %d items\n", l, global<int32_t>(0x3C7900) / 1048576.0, global<int16_t>(tr1::RVA_ROOM_COUNT), items());
    }
}
// What she did in the stages outlasts Home: quit and begun again, died in, loaded from a save of Home's own journal.
struct Life { int medi, wolf; uint32_t seen; };
bool same_life(const Life& l, const char* how) {    // she is at home; she goes out and looks
    if (!stand_in(join(0), true) || !cross(join(0), true)) { check(false, "%s: she goes out (%s)", how, where().c_str()); return false; }
    const bool gun = carries(0x55) == 1, medi = carries(0x5D) == 1 && (flags(l.medi) & 6) == 6, wolf = at<int16_t>(item(l.wolf), tr1::ITEM_HITPOINTS) <= 0;
    check(gun && medi && wolf, "%s: her shotgun %d, the medipack %d taken %d, the wolf dead %d", how, gun, carries(0x5D), (flags(l.medi) & 6) == 6, wolf);
    return gun && medi && wolf;
}
void home() {
    say("Home keeps what she did in the stages\n");
    g_home_file = 1;
    DeleteFileA((folder() + "home.trs").c_str());
    start(0);
    run(5);
    check(stand_in(join(0), true) && cross(join(0), true), "she goes out into Caves");
    check(hp() == 1000 && carries(0x54) == 1 && !carries(0x55), "well, with her pistols");
    const Life l = {nth(0x5D), nth(7), 0};
    take_item(l.medi);
    kill(l.wolf);
    fn<int (*)(int)>(0x1F7D0)(0x55);                // a shotgun
    check(stand_in(join(1), true) && cross(join(1), true), "on into Vilcabamba");
    const int medi2 = nth(0x5D);
    trigger({nth(0x3A)});
    run(60);
    const Things two = things();
    check(stand_in(join(1), false) && cross(join(1), false), "back to Caves");
    hp() = 321;
    check(stand_in(join(0), false) && cross(join(0), false) && hp() == 321, "and home, as hurt as she was");
    check(carries(0x54) == 0 && carries(0x55) == 0, "without her guns");
    Sleep(300);                                     // (the file is written on a thread)
    title();
    start(0);
    run(5);
    same_life(l, "quit at home, Home begun again");
    check(stand_in(join(1), true) && cross(join(1), true), "on into Vilcabamba");
    check(!differ(two, things(), "left > two starts later", true), "which is as she left it");
    stand_in(join(1), false) && cross(join(1), false);
    stand_in(join(0), false) && cross(join(0), false);
    Sleep(300);
    // she dies at home
    g_menu = Menu::Title;
    hp() = 0;
    for (int i = 0; i < 400 && g_running; ++i) run(1);
    check(!g_running, "she dies at home: the title (result %X)", g_result);
    start(0);
    run(5);
    same_life(l, "died at home, Home begun again");
    stand_in(join(0), false) && cross(join(0), false);
    Sleep(300);
    // Home's own journal: saved, more done, loaded
    wchar_t dir[MAX_PATH];
    swprintf_s(dir, L"%hs", folder().c_str());
    const std::wstring at_ = std::wstring(dir) + L"journal";
    CreateDirectoryW(at_.c_str(), nullptr);
    stages::keep_beside(at_, 0x1234567812345678ull);
    stand_in(join(0), true) && cross(join(0), true);
    const int late = nth(7, 1);
    kill(late);
    fn<int (*)(int)>(0x1F7D0)(0x57);                // uzis, and one more wolf
    stand_in(join(0), false) && cross(join(0), false);
    Sleep(300);
    stages::recall_from(at_, 0x1234567812345678ull);
    global<int32_t>(0x126284) = 1;                  // home_resume.inl ends the level, home_flow.inl starts Home again
    run(3);
    check(!g_running || level() == 0, "Home's save is loaded (result %X)", g_result);
    if (!g_running || level()) start(0);
    run(5);
    same_life(l, "a save of Home's journal");
    check(carries(0x57) == 0 && at<int16_t>(item(late), tr1::ITEM_HITPOINTS) > 0, "what came after the save has not been (uzis %d, wolf %d)", carries(0x57), at<int16_t>(item(late), tr1::ITEM_HITPOINTS));
    stand_in(join(0), false) && cross(join(0), false);
    Sleep(300);
    // one from before the stages were kept
    stages::recall_from(at_, 0x99ull);
    title();
    start(0);
    run(5);
    check(stand_in(join(0), true) && cross(join(0), true) && !carries(0x55) && carries(0x54) == 1 && (flags(l.medi) & 6) != 6, "an old save of Home without that file loads as before: the stages from their beginning (%d %d %X, %s)", carries(0x55), carries(0x54), flags(l.medi), where().c_str());
    // a new game is a new life, and what lay there is still in home.1.trs once she comes home in it
    title();
    start(1);
    run(5);
    check(!carries(0x55) && (flags(l.medi) & 6) != 6, "a new game begins anew");
    stand_in(join(0), false) && cross(join(0), false);
    Sleep(300);
    check(GetFileAttributesA((folder() + "home.1.trs").c_str()) != INVALID_FILE_ATTRIBUTES, "the other life's file is kept once");
    // damaged, and none
    FILE* f = nullptr;
    if (!fopen_s(&f, (folder() + "home.trs").c_str(), "r+b") && f) { fseek(f, 400, SEEK_SET); fwrite("xxxxxxxxxxxxxxxx", 1, 16, f); fclose(f); }
    title();
    start(0);
    run(5);
    check(g_running && level() == 0, "a damaged file does no harm (%s)", g_log.back().c_str());
    (void)medi2;
    g_home_file = 0;
}
// The other way from Home into Caves, the game's own with its films, when she has been there; and the next stage by the
// statistics page when she has been in it.
void by_the_games_way() {
    say("Caves by the story's door, when she has been there\n");
    start(0);
    run(5);
    stand_in(join(0), true) && cross(join(0), true);
    const int medi = nth(0x5D);
    take_item(medi);
    fn<int (*)(int)>(0x1F7D0)(0x55);
    fn<int (*)(int)>(0x1F7D0)(0x81);
    const int key = carries(0x81);
    stand_in(join(0), false) && cross(join(0), false);
    hp() = 432;
    global<int32_t>(0x126284) = 1;                  // quest.cpp, "chapter caves"
    run(3);
    if (!g_running) { g_start = 1; g_running = true; run(3); }
    run(3);
    const auto& b = stages::k_begin[1];
    check(level() == 1 && std::abs(place()[0] - b.x) < 64 && std::abs(place()[2] - b.z) < 64, "she stands where Caves begins (%s)", where().c_str());
    check(carries(0x55) == 1 && carries(0x54) == 1 && carries(0x5D) == 1 && carries(0x81) == key, "with what she has: %d %d %d, and Caves' key %d", carries(0x55), carries(0x54), carries(0x5D), carries(0x81));
    check((flags(medi) & 6) == 6 && hp() == 432, "the medipack is taken there; no better than she was (hp %d)", hp());
    say("from Qualopec to the Folly and what lies behind her\n");
    start(1);
    run(5);
    take_item(nth(0x5D));
    for (int f = 1; f < 4; ++f) if (!stand_in(join(f), true) || !cross(join(f), true)) check(false, "on foot to %d (%s)", f + 1, where().c_str());
    const int had = carries(0x5D);
    global<int32_t>(0x126284) = 1;
    run(3);
    check(!g_running && g_result == 0x144, "Qualopec ends the game's way (%X)", g_result);
    memcpy(g_base + 0x4F45CC + 5 * 0x30, g_base + 0x4F45CC + 0x19 * 0x30, 0x30);   // (its statistics page, not run here)
    g_start = 5;
    g_running = true;
    run(5);
    check(level() == 5 && carries(0x5D) == had, "St Francis' Folly, %d medipacks", carries(0x5D));
    save_slot();
    check(load_slot() && stages::been_in(1) && stages::been_in(4) && stages::block_of(1) && stages::block_of(4), "a save made there knows the stages of Peru");
}
// No end trigger is left where a stage is joined on, on the floor or under a door that may yet open; and where none is
// joined the game's own is untouched.
void ends() {
    say("the end triggers of all stages\n");
    static const int own[16] = {0, 2, 1, 2, 0, 1, 1, 1, 1, 16, 4, 4, 0, 2, 0, 2};   // in the files, those of flipped rooms too
    for (int l = 1; l < 16; ++l) {
        start(l);
        run(5);
        const uint16_t* const fd = global<uint16_t*>(tr1::RVA_FLOOR_DATA);
        const auto ends_level = [&](int first) {
            const uint16_t* p = fd + first;
            for (uint16_t w = 0; first && !(w & 0x8000);) {
                w = *p++;
                const int t = w & 0x1F;
                if (t >= 1 && t <= 3) ++p;
                if (t != 4) continue;
                for (++p;;) {
                    uint16_t a = *p++;
                    if ((a >> 10 & 15) == 7) return true;
                    if ((a >> 10 & 15) == 1) a = *p++;
                    if (a & 0x8000) return false;
                }
            }
            return false;
        };
        int floor = 0, under = 0;
        for (int r = 0; r < global<int16_t>(tr1::RVA_ROOM_COUNT); ++r) {
            uint8_t* const rm = tr1::rooms() + r * tr1::ROOM_SIZE;
            for (int i = 0; i < at<int16_t>(rm, tr1::ROOM_NX) * at<int16_t>(rm, tr1::ROOM_NZ); ++i)
                floor += ends_level(at<uint16_t>(at<uint8_t*>(rm, tr1::ROOM_SECTORS), static_cast<uint32_t>(i) * tr1::SECTOR_STRIDE));
        }
        for (int i = 0; i < items(); ++i) {          // (trapdoors, bridges and blocks leave a sector's data alone)
            uint8_t* const half = object(i) >= tr1::O_DOOR1 && object(i) < tr1::O_TRAPDOOR1 ? at<uint8_t*>(item(i), tr1::ITEM_CREATURE) : nullptr;
            for (uint32_t h = 0; half && h < 4; ++h) under += at<void*>(half, h * 0x18) && ends_level(at<uint16_t>(half, h * 0x18 + 8));
        }
        if (stages::join_from(l)) check(!floor && !under, "level %d: none left (%d, %d under doors)", l, floor, under);
        else check(floor + under >= own[l], "level %d: the game's own (%d, %d under doors)", l, floor, under);
    }
}
// The halls' triangles on the card, and the rock round the cave's mouth, however often she dies in Caves.
uint64_t mesh_sum(int l) {
    uint8_t* const d = l == level() ? g_base + images::DATA_LO : images::data_mut(l);
    const int32_t* const m = at<int32_t*>(d, 0x333B60 - images::DATA_LO);
    uint64_t h = 14695981039346656037ull;
    for (const int k : {1, 2}) for (const uint8_t b : g_buffers[static_cast<unsigned>(m[k])]) h = (h ^ b) * 1099511628211ull;
    return h;
}
void card() {
    say("the halls on the card\n");
    with_card();
    start(1);
    run(5);
    for (const std::string& t : g_log) if (t.find("triangles") != std::string::npos) say("    %s\n", t.c_str());
    // the door Caves begins behind: nothing of it may stand in the tunnel (it wears picture 830, the only one there with it)
    const auto left_standing = [](int l, int r, int z0, int z1, int above) {
        uint8_t* const d = l == level() ? g_base + images::DATA_LO : images::data_mut(l);
        const int32_t* const m = at<int32_t*>(d, 0x333B60 - images::DATA_LO);
        const auto &ib = g_buffers[static_cast<unsigned>(m[1])], &vb = g_buffers[static_cast<unsigned>(m[2])];
        uint8_t* const rm = at<uint8_t*>(d, tr1::RVA_ROOMS_PTR - images::DATA_LO) + r * tr1::ROOM_SIZE;
        std::map<int, int> n;
        for (int i = 0; i < at<int32_t>(rm, 0x78); ++i)
            for (int k = 0; k < 3; ++k) {
                const int32_t* const part = reinterpret_cast<int32_t*>(at<uint8_t*>(rm, 0x80) + i * 0x2C + 0x14) + k * 2;
                for (int q = 0; q + 2 < part[1]; q += 3) {
                    uint32_t c[3];
                    for (int e = 0; e < 3; ++e) c[e] = m[4] == 4 ? reinterpret_cast<const uint32_t*>(ib.data())[part[0] + q + e] : reinterpret_cast<const uint16_t*>(ib.data())[part[0] + q + e];
                    if (c[0] == c[1] || c[1] == c[2]) continue;
                    bool in_ = true;
                    for (const uint32_t e : c) {
                        const int16_t* const p = reinterpret_cast<const int16_t*>(vb.data() + e * 20);
                        in_ = in_ && p[2] + at<int32_t>(rm, tr1::ROOM_Z) >= z0 && p[2] + at<int32_t>(rm, tr1::ROOM_Z) < z1 && p[1] < above;
                    }
                    if (in_) ++n[vb[c[0] * 20 + 11]];
                }
            }
        return n;
    };
    int posts = 0;
    for (const auto& [picture, n] : left_standing(1, 0, 2900, 3290, 3060)) posts += n, say("    layer %d: %d triangles still at Caves' first line\n", picture, n);
    check(posts < 60, "of Caves' old front door nothing stands in the tunnel (%d small pieces of the cave's own rock)", posts);
    const uint64_t home_ = mesh_sum(0), two = mesh_sum(2);
    bool all = true;
    for (int i = 0; i < 3; ++i) all = die_and_restart() && all;
    check(all && mesh_sum(0) == home_ && mesh_sum(2) == two, "Caves starts three times again: the tunnel's mouth and Vilcabamba's hall stay as they are");
}
// By ship: out to Greece, home again from its first step, out again; the story's order; and nothing of it in the way.
bool sail(const char* where) { return quest::journeys().go.load()(where); }
void journeys() {
    say("journeys\n");
    g_home_file = 0;
    start(0);
    run(5);
    check(quest::journeys().go.load() && !quest::journeys().home && !sail("home") && !sail("france") && level() == 0, "nobody sails home from Home, or to nowhere");
    // Peru on foot, Qualopec ends the game's way, on to the Folly
    stand_in(join(0), true) && cross(join(0), true);
    const int medi = nth(0x5D);
    take_item(medi);
    fn<int (*)(int)>(0x1F7D0)(0x55);
    for (int f = 1; f < 4; ++f) stand_in(join(f), true) && cross(join(f), true);
    check(level() == 4, "in Qualopec (%s)", where().c_str());
    global<int32_t>(0x126284) = 1;
    run(3);
    check(!g_running && g_result == 0x144, "it ends the game's way (%X)", g_result);
    g_films.clear();
    memcpy(g_base + 0x4F45CC + 5 * 0x30, g_base + 0x4F45CC + 0x19 * 0x30, 0x30);
    g_start = 5;
    g_running = true;
    run(5);
    check(level() == 5 && g_films.size() == 1 && g_films[0] == "LIFT.FMV", "and the Folly begins with its film, as in the game");
    check(quest::journeys().home, "there the way home is open: she came from Home, on foot through Peru");
    const int kit = carries(0x5D);
    kill(nth(7) >= 0 ? nth(7) : nth(12));
    const int beast = nth(7) >= 0 ? nth(7) : nth(12);
    g_films.clear();
    check(stages::finished(4) && !stages::finished(5) && !stages::finished(9), "Peru is finished in this life, before any save; Greece is not");
    check(sail("home"), "she goes home");
    hp() = 444;
    run(4);
    check(level() == 0 && g_films.empty() && g_home_anew && g_home_words.find("gate_open") != std::string::npos, "Home without a film, and Home knows its story (%s)", where().c_str());
    check(place()[0] >> 10 == 220 && place()[2] >> 10 == 776 && room() == 253 && hp() == 1000 && !quest::journeys().home, "on the quay, and well: a voyage takes days");
    check(!carries(0x55), "her guns are put away");
    run(30);
    check(images::resident(1) && !images::resident(5), "Peru lies beside Home, Greece does not");
    // and out again from another place
    put(236, 800, 253, 1);
    run(2);
    hp() = 444;
    const int x = place()[0];
    check(sail("greece"), "out to Greece once more");
    run(4);
    check(level() == 5 && g_films.empty() && carries(0x55) == 1 && carries(0x5D) == kit, "no film this time; her shotgun and %d medipacks (%s)", carries(0x5D), where().c_str());
    check(at<int16_t>(item(beast), tr1::ITEM_HITPOINTS) <= 0 && hp() == 444, "what she killed there is dead, and she is no better (hp %d)", hp());
    save_slot();
    check(load_slot() && level() == 5 && g_home_words.find("gate_open") != std::string::npos, "a save there knows Home's story");
    check(stages::finished(4), "the save knows that Peru is finished");
    check(quest::journeys().home && sail("home"), "home from the saved game");
    run(4);
    check(level() == 0 && place()[0] == x && at<uint16_t>(her(), tr1::ITEM_ROT_Y) == 0xC000, "she steps off where she had left (%s)", where().c_str());
    stand_in(join(0), true) && cross(join(0), true);
    check(level() == 1 && (flags(medi) & 6) == 6 && carries(0x55) == 1, "Caves is as she left it, by ship and through a save (%X, %s)", flags(medi), where().c_str());
    // the switch: home first
    g_home_first = 1;
    start(4);
    run(5);
    global<int32_t>(0x126284) = 1;
    run(3);
    g_start = 5;
    g_running = true;
    run(5);
    check(level() == 0 && place()[0] >> 10 == 151 && place()[2] >> 10 == 60, "home_first=1: from Qualopec she comes home down the hill (%s)", where().c_str());
    say("the book: %ls\n", trmod::stages::region_done("peru", false).c_str());
    g_home_first = 0;
    // the menu's own ways
    start(6);
    run(120);
    check(!quest::journeys().home && !stages::finished(4), "no way home in a stage from the menu, and another life");
    g_films.clear();
    start(5);
    run(3);
    check(level() == 5 && hp() == 1000 && g_films.size() == 1 && !stages::been_in(4) && !quest::journeys().home, "the Folly from the menu is the game's own, with its film");
}
// A stage begins where stages.h says it does.
void begins() {
    say("where the stages begin\n");
    for (int l = 1; l < stages::k_begin_count; ++l) {
        const auto& b = stages::k_begin[l];
        if (!start(l)) { check(false, "level %d starts", l); continue; }
        check(place()[0] == b.x && std::abs(place()[1] - b.y) < 512 && std::abs(place()[2] - b.z) < 512 && room() == b.room && at<uint16_t>(her(), tr1::ITEM_ROT_Y) >> 14 == b.yaw, "level %d: %s", l, where().c_str());
    }
}

void statistics() {
    say("the statistics\n");
    start(1);
    run(5);
    global<int16_t>(RVA_STATS + 0x10) = 2;          // (a kill is counted where a shot hits)
    trigger({10 << 10 | 1});                        // a secret
    run(2);
    take_item(nth(0x5D));
    const Counts a = counts();
    say("    Caves: %u ticks, %u kills, %u pickups, secrets %X\n", a.ticks, a.kills, a.pickups, a.secrets);
    stand_in(join(1), true) && cross(join(1), true);
    const uint8_t* const r = g_base + RVA_RECORDS + 0x30;
    say("    record of Caves: ticks %u kills %u pickups %u; done bits %X, kills of the run %d, level of the save %d\n", *reinterpret_cast<const uint32_t*>(r + 0x14),
        *reinterpret_cast<const uint32_t*>(r + 0x20), r[0x2A], at<uint32_t>(g_iface, 0xAA8), global<int16_t>(0x4F4C3A), global<int16_t>(0x4F4BE8));
    check(counts().ticks < 300 && !counts().kills && !counts().pickups, "Vilcabamba counts from nothing (%u ticks)", counts().ticks);
    const uint32_t t2 = counts().ticks;
    stand_in(join(1), false) && cross(join(1), false);
    check(counts().kills == a.kills && counts().pickups == a.pickups && counts().ticks >= a.ticks, "Caves counts on");
    check(counts().secrets == a.secrets && a.secrets, "and its secret is found (%X)", counts().secrets);
    ++global<int16_t>(RVA_STATS + 0x10);
    stand_in(join(1), true) && cross(join(1), true);
    check(global<int16_t>(0x4F4C3A) == static_cast<int>(a.kills) + 1, "the run's kills are not counted twice (%d)", global<int16_t>(0x4F4C3A));
    check(counts().ticks >= t2, "Vilcabamba counts on");
}

#include "../src/film_hook.h"
#include "../src/test_guard.h"
#include "stage_every.inl"
#include "../src/film_loop.h"
#include "stage_film.inl"

int wmain(int argc, wchar_t** argv) {
    if (argc < 3 || !box::open(argv[1], argv[2])) { printf("usage: stage_walk_test tomb1_orig.dll game\\1 (or it could not be loaded)\n"); return 2; }
    for (int i = 3; i < argc; ++i) {
        if (!wcscmp(argv[i], L"-v")) g_loud = true;
        if (argv[i][0] == L'j') g_from = _wtoi(argv[i] + 1);
    }
    check(install_stages(), "the stages install over the engine");
    const std::wstring only = argc > 3 ? argv[3] : L"";
    g_program = std::wstring(argv[2]) + L"\\..\\tomb123.exe";
    if (only.empty() || only == L"cross") crossings();
    if (only.empty() || only == L"first") first_time();
    if (only.empty() || only == L"save") saves();
    if (only.empty() || only == L"death") deaths();
    if (only.empty() || only == L"keys") things_carried();
    if (only.empty() || only == L"counts") statistics();
    if (only.empty() || only == L"restarts") restarts();
    if (only.empty() || only == L"home") home();
    if (only.empty() || only == L"storm") storm();
    if (only.empty() || only == L"ways") by_the_games_way();
    if (only.empty() || only == L"journeys") journeys();
    if (only.empty() || only == L"begins") begins();
    if (only.empty() || only == L"ends") ends();
    if (only.empty() || only == L"every") every();
    if (only.empty() || only == L"hunted") hunted();
    if (only.empty() || only == L"chain") chain();
    if (only.empty() || only == L"modes") modes();
    if (only.empty() || only == L"demo") demos();
    if (only.empty() || only == L"ub") unfinished();
    if (only.empty() || only == L"dash") dash();
    if (only.empty() || only == L"end") after_the_end();
    if (only.empty() || only == L"kept") kept();
    if (only.empty() || only == L"books") books();
    if (only.empty() || only == L"films") films();
    if (only.empty() || only == L"menu") from_the_menu();
    if (only.empty() || only == L"shell") film_shell();
    if (only.empty() || only == L"guarded") guarded();
    if (only == L"alone") alone();
    if (only == L"own") own_saves();
    if (only.empty() || only == L"card") card();     // (the last: from here on everything is loaded)
    if (only == L"memory") memory();
    printf("RESULT: %s\n", g_fail ? "FAIL" : "ALL PASS");
    return g_fail ? 1 : 0;
}
