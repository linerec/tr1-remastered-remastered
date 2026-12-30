// Every kind of thing across every join, in all fifteen stages (stage_walk_test.cpp, `every`, `hunted`, `chain`, `modes`,
// `demo`). Something is done in a stage the way the game does it; she saves and loads there, goes next door, saves and
// loads there, and comes back.

void safely(uint32_t keys, int ticks) {               // nothing kills her meanwhile
    for (int t = 0; t < ticks && g_running; ++t) {
        hp() = 1000;
        at<int16_t>(tr1::lara_info(), tr1::INFO_AIR) = 1800;
        hold(keys, 1);
    }
}
// She takes hold of the block at item `i` and pushes or pulls it, from whichever side it goes. True: it lies elsewhere.
bool move_block(int i) {
    const int32_t was[3] = {at<int32_t>(item(i), tr1::ITEM_POS_X), at<int32_t>(item(i), tr1::ITEM_POS_Y), at<int32_t>(item(i), tr1::ITEM_POS_Z)};
    for (int d = 0; d < 4; ++d)
        for (const uint32_t key : {AHEAD, BACK}) {
            const int dx = d == 1 ? 1 : d == 3 ? -1 : 0, dz = d == 0 ? 1 : d == 2 ? -1 : 0;
            const int x = was[0] - dx * 1024, z = was[2] - dz * 1024;
            uint16_t r = at<uint16_t>(item(i), tr1::ITEM_ROOM);
            void* const f = fn<void* (*)(int, int, int, uint16_t*)>(tr1::RVA_GET_FLOOR)(x, was[1] - 128, z, &r);
            if (fn<int (*)(void*, int, int, int)>(tr1::RVA_GET_HEIGHT)(f, x, was[1] - 128, z) != was[1]) continue;
            if (!put(x >> 10, z >> 10, r, d, was[1])) continue;
            place()[0] = was[0] - dx * 620, place()[2] = was[2] - dz * 620;
            memcpy(her() + 0x6C, place(), 12);
            safely(0, 2);
            safely(ACTION, 40);
            safely(ACTION | key, 20);
            safely(0, 130);
            if (at<int32_t>(item(i), tr1::ITEM_POS_X) != was[0] || at<int32_t>(item(i), tr1::ITEM_POS_Z) != was[2]) return true;
        }
    return false;
}
void wake(std::initializer_list<int> what, int seconds) {   // a trigger with a time on it
    static uint16_t w[8];
    w[0] = 0x8004, w[1] = static_cast<uint16_t>(0x3E00 | seconds);
    int n = 2;
    for (const int i : what) w[n++] = static_cast<uint16_t>(i);
    w[n - 1] |= 0x8000;
    fn<void (*)(uint16_t*, int)>(0xA100)(w, 0);
}
struct Did { int blocks = 0, dead = 0, awake = 0, medi = 0; std::vector<int> doors; };
Did do_things() {
    Did d;
    for (int i = 0; i < items(); ++i) if (object(i) >= 48 && object(i) <= 51 && (flags(i) & 6) != 6 && d.blocks < 3) d.blocks += move_block(i);
    for (int n = 0; n < 8 && !d.medi; ++n) if (nth(0x5D, n) >= 0 && (flags(nth(0x5D, n)) & 6) != 6) d.medi += take_item(nth(0x5D, n));
    for (int i = 0; i < items(); ++i) if (object(i) >= 7 && object(i) <= 34 && (flags(i) & 6) != 6) trigger({i}), ++d.awake;
    safely(0, 40);
    for (int i = 0; i < items(); ++i)
        if (object(i) >= 7 && object(i) <= 34 && at<int16_t>(item(i), tr1::ITEM_HITPOINTS) > 0 && i % 2) at<int16_t>(item(i), tr1::ITEM_HITPOINTS) = 0, ++d.dead;
    trigger({10 << 10 | 0});                         // a secret
    safely(0, 60);
    for (int i = 0; i < items() && d.doors.size() < 3; ++i)
        if (object(i) >= tr1::O_DOOR1 && object(i) <= 64 && (flags(i) & 6) != 6 && !(at<uint16_t>(item(i), tr1::ITEM_CODE_FLAGS) & 0x7E00) && at<int16_t>(item(i), tr1::ITEM_STATE) == 0) d.doors.push_back(i);
    for (const int i : d.doors) wake({i}, 60);
    safely(0, 90);
    return d;
}
bool same_counts(const Counts& a) { const Counts b = counts(); return b.kills == a.kills && b.pickups == a.pickups && b.secrets == a.secrets && b.ticks >= a.ticks && b.ticks < a.ticks + 900; }
Things look_at(int l) { images::peek(l); const Things t = things(); images::unpeek(); return t; }

// The same without any stage beside it: what the game's own save makes of it.
void alone() {
    for (int l = 1; l < 16; ++l) {
        if (g_from >= 0 && l != g_from) continue;
        global<uint8_t>(0x4F4BEA) = 1;
        start(l);
        run(5);
        const Did d = do_things();
        const Counts c = counts();
        const int kits = carries(0x5D);
        say("level %d alone: %d blocks, %zu doors:", l, d.blocks, d.doors.size());
        for (const int i : d.doors) say(" %d (state %d, timer %d, flags %X)", i, at<int16_t>(item(i), tr1::ITEM_STATE), at<int16_t>(item(i), tr1::ITEM_TIMER), at<uint16_t>(item(i), tr1::ITEM_CODE_FLAGS));
        say(" running %d complete %d\n", g_running, global<int32_t>(0x126284));
        const Things made = things();
        save_slot();
        const bool in = load_slot();
        const int n = differ(made, things(), "own save > loaded", true);
        const Counts e = counts();
        say("    loaded %d level %d, %d differ; kills %d %d pickups %d %d secrets %X %X ticks %d %d kits %d %d\n", in, level(), n, c.kills, e.kills, c.pickups, e.pickups, c.secrets, e.secrets, c.ticks, e.ticks, kits, carries(0x5D));
        global<uint8_t>(0x4F4BEA) = 0;
    }
}
void every() {
    for (int l = 1; l < 16; ++l) {
        if (g_from >= 0 && l != g_from) continue;
        if (!start(l)) { check(false, "level %d starts", l); continue; }
        run(5);
        const Did d = do_things();
        const Counts c = counts();
        const int kits = carries(0x5D);
        say("level %d: %d blocks moved, %zu doors open for a minute, %d creatures awake, %d of them dead, %d pickups, secrets %X\n", l, d.blocks, d.doors.size(), d.awake, d.dead, c.pickups, c.secrets);
        const auto left = [&] { return d.doors.empty() ? 0 : at<int16_t>(item(d.doors[0]), tr1::ITEM_TIMER); };
        const Things made = things();
        const int timer = left();
        save_slot();
        check(load_slot() && level() == l && !differ(made, things(), "saved > loaded", true) && same_counts(c) && carries(0x5D) == kits, "level %d: saved and loaded there (pickups %d %d, medipacks %d %d, secrets %X %X, kills %d %d)", l,
              c.pickups, counts().pickups, kits, carries(0x5D), c.secrets, counts().secrets, c.kills, counts().kills);
        check(d.doors.empty() || (timer > 0 && abs(left() - timer) < 20), "its door's time runs on from %d (%d)", timer, left());
        for (const Join& j : stages::k_joins) {
            if (j.from != l && j.to != l) continue;
            const bool on = j.from == l, both = !j.cut && j.from != 6;
            if (!on && !both) continue;
            const int next = on ? j.to : j.from;
            safely(0, 5);
            if (!stand_in(j, on)) { check(false, "level %d: she stands in the hall to %d", l, next); continue; }
            g_changes.clear();
            const Counts mine = counts();
            const int t0 = left();
            if (!cross(j, on)) { check(false, "level %d: she goes to %d (%s)", l, next, where().c_str()); continue; }
            safely(0, 120);
            check(level() == next && !differ(g_changes[0].left, look_at(l), "left > while away"), "level %d stands still while she is in %d", l, next);
            if (next) {
                save_slot();
                check(load_slot() && level() == next && !differ(g_changes[0].left, look_at(l), "left > a save next door", true), "and in a save made in %d", next);
            }
            if (!both) break;                        // (no way back: the end of this stage)
            if (!stand_in(j, !on) || !cross(j, !on)) { check(false, "level %d: she comes back from %d (%s)", l, next, where().c_str()); break; }
            check(!differ(g_changes[0].left, things(), "left > found", true) && same_counts(mine), "level %d is as she left it, its counts too", l);
            const int lived = static_cast<int>(counts().ticks - mine.ticks);
            check(d.doors.empty() || (left() > 0 && abs(t0 - left() - lived) < 4), "its door had %d ticks when she went and has %d: %d ticks of this stage", t0, left(), lived);
        }
        if (level() != l || d.doors.empty()) continue;
        int shut = 0;
        for (int t = 0; t < 1900 && left() > 0; ++t) safely(0, 1);
        safely(0, 120);
        for (const int i : d.doors) shut += at<int16_t>(item(i), tr1::ITEM_STATE) == 0;
        check(shut == static_cast<int>(d.doors.size()), "and when the minute is over the doors are shut (%d of %zu)", shut, d.doors.size());
    }
}

// A creature at her heels, her guns on it, and she walks through.
void hunted() {
    say("a creature follows her into the hall\n");
    for (const Join& j : stages::k_joins)
        for (const bool on : {true, false}) {
            if (j.cut || (j.from == 6 && !on) || (g_from >= 0 && j.from != g_from)) continue;
            const int l = on ? j.from : j.to;
            start(l);
            run(5);
            int b = -1;
            for (int i = 0; i < items() && b < 0; ++i) if (object(i) >= 7 && object(i) <= 34 && (flags(i) & 6) != 6 && at<int16_t>(item(i), tr1::ITEM_HITPOINTS) > 0) b = i;
            if (b < 0 || !l || !stand_in(j, on)) continue;
            trigger({b});
            run(2);
            fn<void (*)(int16_t, int16_t)>(tr1::RVA_ITEM_NEW_ROOM)(static_cast<int16_t>(b), static_cast<int16_t>(room()));
            memcpy(&at<int32_t>(item(b), tr1::ITEM_POS_X), place(), 12);
            at<int32_t>(item(b), tr1::ITEM_POS_X) += 200;
            uint8_t* const info = static_cast<uint8_t*>(tr1::lara_info());
            at<void*>(info, tr1::INFO_TARGET) = item(b);
            hp() = 1000;
            g_changes.clear();
            const bool over = cross(j, on);
            check(over, "from %d into %d with object %d behind her", l, level(), object(b));
            if (!over) continue;
            const auto* const t = at<uint8_t*>(info, tr1::INFO_TARGET);
            check(!t || (t >= item(0) && t < item(items()) && (t - item(0)) % tr1::ITEM_STRIDE == 0 && at<int16_t>(const_cast<uint8_t*>(t), tr1::ITEM_HITPOINTS) > 0), "her guns do not point into the stage she left");
            hp() = 777;
            hold(0, 150);
            check(hp() == 777 || level() == 0, "it does not bite through the wall (%d)", hp());
            const Things now = look_at(l);
            check(!g_changes.empty() && now.items[static_cast<size_t>(b)] == g_changes[0].left.items[static_cast<size_t>(b)], "it waits there as it was when she went");
        }
}

// The numbers of the stages one after another: walked through, against the game's own way (New Game+ keeps to that).
struct Sheet { uint16_t kills[16], secrets[16]; uint8_t pickups[16]; int run_kills, awards; uint32_t done; };
Sheet play_through(int from, int to, bool own) {
    global<uint8_t>(0x4F4BEA) = own;
    at<uint32_t>(g_iface, 0xAA8) = 0;
    const int awards = g_awards;
    start(from);
    const int before = global<int16_t>(0x4F4C3A);
    for (int l = from; l <= to; ++l) {
        run(5);
        global<int16_t>(RVA_STATS + 0x10) = static_cast<int16_t>(l + 1);
        for (int s = 0; s < 3; ++s) trigger({10 << 10 | s});
        run(3);
        global<uint8_t>(RVA_STATS + 0x1A) = static_cast<uint8_t>(20 + l);      // (New Game+ has no medipacks to take)
        if (l == to || own) {
            global<int32_t>(0x126284) = 1;
            for (int t = 0; t < 900 && level() == l && g_running; ++t) run(1);
            page_on();
            if (l < to) go_on();
        } else if (!stand_in(join(l), true) || !cross(join(l), true)) { check(false, "from %d to %d (%s)", l, l + 1, where().c_str()); break; }
    }
    Sheet s{};
    for (int l = from; l <= to; ++l) {
        const uint8_t* const r = g_base + RVA_RECORDS + l * 0x30;
        memcpy(&s.kills[l], r + 0x20, 2), memcpy(&s.secrets[l], r + 0x28, 2);
        s.pickups[l] = r[0x2A];
    }
    s.run_kills = global<int16_t>(0x4F4C3A) - before, s.done = at<uint32_t>(g_iface, 0xAA8), s.awards = g_awards - awards;
    global<uint8_t>(0x4F4BEA) = 0;
    return s;
}
void chain() {
    say("the statistics at the end of a chain\n");
    for (const auto& c : {std::pair<int, int>{1, 4}, {5, 9}, {10, 12}}) {
        const Sheet a = play_through(c.first, c.second, true), b = play_through(c.first, c.second, false);
        bool same = true;
        for (int l = c.first; l <= c.second; ++l) {
            say("    level %2d: kills %d %d, secrets %X %X, pickups %d %d\n", l, a.kills[l], b.kills[l], a.secrets[l], b.secrets[l], a.pickups[l], b.pickups[l]);
            same = same && a.kills[l] == b.kills[l] && a.secrets[l] == b.secrets[l] && a.pickups[l] == b.pickups[l];
        }
        check(same && a.done == b.done, "levels %d to %d: the same sheet walked through as in the game (levels done %X, %X)", c.first, c.second, a.done, b.done);
        check(a.run_kills == b.run_kills && a.awards == b.awards, "all kills %d and %d, achievements asked for %d and %d times", a.run_kills, b.run_kills, a.awards, b.awards);
    }
}

// New Game+ and the challenge mode keep to the game's own way.
void modes() {
    for (const bool plus : {true, false}) {
        say("%s\n", plus ? "New Game+" : "challenge mode");
        const auto set = [&](bool on) {
            if (plus) global<uint8_t>(0x4F4BEA) = on;
            else at<uint32_t>(g_iface, 0xA94) = (at<uint32_t>(g_iface, 0xA94) & ~1u) | (on ? 1u : 0u);
        };
        for (const int l : {1, 5, 10}) {
            set(true);
            start(l);
            run(5);
            check(!images::resident(l + 1) && !stages::been_in(l + 1), "level %d: nothing lies beside it", l);
            const Join& j = join(l);
            bool walked = stand_in(j, true);
            const auto way = way_to([&](const Spot& s) { return stages::in(j.on, s.x, s.z); });
            const auto over = [&] {                                               // (the creatures of a challenge kill at one blow)
                hp() = 1000;
                for (int i = 0; i < items(); ++i) if (object(i) >= 7 && object(i) <= 34 && at<int16_t>(item(i), tr1::ITEM_HITPOINTS) > 0) at<int16_t>(item(i), tr1::ITEM_HITPOINTS) = 0;
                return !g_running || level() != l;
            };
            // (the creatures a challenge puts into each room kill at one blow: there she is set down on every step of the way)
            if (plus) follow(way, over);
            else for (const Spot& s : way) for (int t = 0; t < 2 && !over(); ++t) put(s.x >> 10, s.z >> 10, s.room, 0, s.y), run(1);
            until(AHEAD, 60, over);
            for (int t = 0; t < 600 && g_running && level() == l; ++t) run(1);
            if (g_result == 0x19) say("    the passport was opened %d times, last for %d; health %d\n", g_menus, g_menu_arg, hp());
            walked = walked && (!g_running ? (g_result & 0x3F) == (l | (plus ? 0 : 0)) || (g_result & 0x3F) == l + 1 : level() == l + 1);
            check(walked, "walking into the hall ends level %d the game's way (running %d, result %X, level %d)", l, g_running, g_result, level());
            page_on();
            check(plus || (g_result & 0x3F) != l + 1, "the page says %X", g_result);      // (a challenge is one level)
            if (plus) go_on();
            else start(l);
            run(5);
            check(plus ? global<uint8_t>(0x4F4BEA) == 1 : (global<uint32_t>(0x4F4CA8) & 1) == 1, "it is still that mode in level %d", level());
            const size_t before_save = g_log.size();
            save_slot();
            // TREK now pairs every slot with the life record, even when there are no other stages.
            bool alone = false;
            for (size_t i = before_save; i < g_log.size(); ++i)
                if (g_log[i].find("slot 3: 0 stages left behind") != std::string::npos) alone = true;
            const int at_ = level();
            check(at<int16_t>(g_slot.data(), 0x628) == at_ && (plus ? g_slot[0x62A] == 1 : (at<uint32_t>(g_slot.data(), 0x6E8) & 1) == 1) &&
                  alone && GetFileAttributesA((folder() + "slot_03.trs").c_str()) != INVALID_FILE_ATTRIBUTES, "a save there holds the mode and no other stages");
            // (the health of a challenge comes from settings the game reads when it starts; here there are none, and she cannot live)
            if (plus) check(load_slot() && level() == at_ && !images::resident(at_ - 1) && global<uint8_t>(0x4F4BEA) == 1, "and it is loaded as it was (level %d)", level());
            set(false);
        }
        global<uint32_t>(0x4F4CA8) &= ~1u;
        start(1);
        run(5);
        check(images::resident(2) && stand_in(join(1), true) && cross(join(1), true) && level() == 2, "a plain game after it is joined again");
    }
}

// The demos of the title, all of them, and a game after them.
void demos() {
    say("the title's demos\n");
    start(2);                                        // (a stage that has a demo, left from its middle)
    run(5);
    title();
    std::map<int, int> seen;
    for (int n = 0; n < 24; ++n) {
        g_start = DEMO;
        g_running = true;
        run(1);
        const int l = level(), t0 = g_ticks;
        const uint32_t* const words = global<uint32_t*>(0x41D170);
        int length = 0;
        while (words && length < 9000 && words[length] != 0xFFFFFFFF) ++length;
        const int32_t from[3] = {place()[0], place()[1], place()[2]};
        double far_ = 0;
        for (int t = 0; t < 9000 && g_running; ++t) {
            run(1);
            if (g_running) far_ = (std::max)(far_, hypot(place()[0] - from[0], place()[2] - from[2]));
        }
        if (seen[l]++) break;                        // (once round)
        check(l > 0 && !g_running && (length < 8 || (g_ticks - t0 > length / 2 && far_ > 1024)), "the demo of level %d plays to its end: %d ticks of %d, she comes %d away", l, g_ticks - t0, length, static_cast<int>(far_));
        g_running = false;
    }
    start(1);
    run(5);
    check(images::resident(2) && !stages::been_in(2) && stand_in(join(1), true) && cross(join(1), true), "a game after them is joined, and knows nothing of them");
}

// Unfinished Business from Kingsmere's quays, and home.
void unfinished() {
    say("journeys to Unfinished Business\n");
    for (const auto& c : {std::pair<const char*, int>{"hive", 18}, {"cat", 16}}) {
        start(0);
        run(10);
        g_films.clear();
        check(quest::journeys().go.load()(c.first), "she sails for \"%s\"", c.first);
        go_on();
        run(5);
        check(level() == c.second && hp() == 1000 && quest::journeys().home && carries(0x54) == 1, "level %d as the game begins it (%s), the way home open, her pistols %d", c.second, where().c_str(), carries(0x54));
        const int b = nth(0x5D) >= 0 ? nth(0x5D) : nth(0x5E), medi = b < 0 ? -1 : object(b);
        const bool took = b >= 0 && take_item(b);
        const int kits = medi < 0 ? 0 : carries(medi);
        safely(0, 30);
        save_slot();
        check(took && load_slot() && level() == c.second && carries(medi) == kits, "a medipack taken, saved and loaded there (%d of %d)", kits, medi < 0 ? 0 : carries(medi));
        check(quest::journeys().home && quest::journeys().go.load()("home"), "and home");
        go_on();
        run(5);
        check(level() == 0 && hp() == 1000 && (c.second == 18 || (place()[0] >> 10 == 291 && place()[2] >> 10 == 714)), "at home (%s)", where().c_str());
        check(quest::journeys().go.load()(c.first), "out once more");
        go_on();
        run(5);
        check(level() == c.second && carries(medi) == kits && b >= 0 && (flags(b) & 6) == 6, "it is as she left it: medipacks %d of %d", carries(medi), kits);
        global<int32_t>(0x126284) = 1;                                          // (the end of the first of the two)
        for (int t = 0; t < 900 && level() == c.second && g_running; ++t) run(1);
        page_on();
        go_on();
        run(5);
        check(level() == c.second + 1 && !quest::journeys().home, "the next stage follows the game's way (level %d)", level());
    }
}

// How soon a player who runs at once stands at each door, and what she meets when the other stage's look is still being made.
void dash() {
    say("running through at once\n");
    for (const Join& j : stages::k_joins)
        for (const bool on : {true, false}) {
            if ((j.cut || j.from == 6) && !on) continue;
            const int l = on ? j.from : j.to, next = on ? j.to : j.from;
            if (g_from >= 0 && l != g_from) continue;
            start(l);
            g_look_ready = true;
            const Rect& b = on ? j.on : j.back;
            const auto way = way_to([&](const Spot& s) {
                int32_t p[3] = {s.x, 0, s.z};
                if (!on) Way::back(j).point(p);
                return stages::in(b, p[0], p[2]);
            });
            const int t0 = g_ticks;
            if (!way.empty()) {
                follow(way, [&] { hp() = 1000; return level() == next; });
                until(AHEAD, 20, [&] { return level() == next; });
            }
            const int straight = level() == next ? g_ticks - t0 : -1;
            // the look comes two seconds after she has reached the door
            start(l);
            if (!stand_in(j, on)) { check(false, "%d to %d: she stands in the hall", l, next); continue; }
            g_look_ready = false;
            const bool too_early = cross(j, on);
            safely(AHEAD, 60);
            const std::string at_door = where();
            const int alive = level() == l ? hp() : 0;
            g_look_ready = true;
            int wait = 0;
            for (; wait < 90 && level() == l; ++wait) safely(AHEAD, 1);
            say("  %2d to %2d: from its beginning in %d ticks (%.1f s); look late: health %d, let over %d ticks after it is ready%s\n      %s\n", l, next, straight, straight / 30.0, alive, level() == next ? wait : -1, too_early ? " (WENT WITHOUT)" : "", at_door.c_str());
            check(!too_early && level() == next, "%d to %d: she goes over when it is ready", l, next);
        }
    g_look_ready = true;
    // what is asked for when a level starts, the nearest first, and how many doors it has
    const auto wanted = [](int l) { start(l); run(3); return g_wanted; };
    check(wanted(2) == std::vector<int>({1, 3, 4}) && g_doors == 2, "a start in 2 asks for the light and air of 1, 3 and 4 and waits for two");
    check(wanted(4) == std::vector<int>({3, 2, 1}) && g_doors == 1, "a start in 4: 3, 2, 1, and waits for one");
    check(wanted(1) == std::vector<int>({0, 2, 3, 4}) && g_doors == 2, "a start in 1: Home and 2 first");
    check(wanted(0) == std::vector<int>({1, 2, 3, 4}) && g_doors == 1, "a start at Home: 1 first");
    check(wanted(15).empty(), "a stage without a door asks for nothing");
    start(4);
    run(3);
    check(images::resident(0) && images::resident(1), "Home lies in memory from any stage of Peru on");
}

// The end of the two games: behind the credits she comes home, with what she has; who has no home there sees the title.
void after_the_end() {
    say("the end of the games\n");
    const auto to_the_end = [](int l, int last) {
        for (; l <= last; ++l) {
            if (level() != l) return false;
            fn<int (*)(int)>(0x1F7D0)(0x57);         // (the uzis, wherever she is)
            global<int32_t>(0x126284) = 1;
            for (int t = 0; t < 900 && g_running; ++t) run(1);
            page_on();
            if (l < last) go_on(), run(5);
        }
        return (g_result & 0x1C0) == 0x100;
    };
    for (const auto& c : {std::pair<const char*, int>{"island", 15}, {"cat", 17}}) {
        start(0);
        run(10);
        check(quest::journeys().go.load()(c.first), "she sails for \"%s\"", c.first);
        go_on();
        run(5);
        const int first = level();
        check(to_the_end(first, c.second), "levels %d to %d end with the credits and then the title (%X)", first, c.second, g_result);
        check(stages::after_the_end(), "but she has a home");
        g_result = 0;
        go_on();
        run(5);
        check(level() == 0 && hp() == 1000 && g_home_anew && !quest::journeys().home, "at home: %s", where().c_str());
        check(stages::finished(c.second) && stages::been_in(first) && !stages::after_the_end(), "it knows that level %d is finished", c.second);
        const bool out = stand_in(join(0), true) && cross(join(0), true);
        check(out && carries(0x57) == 1, "and her uzis come along to Caves (%d)", carries(0x57));
        start(first);                                // the same from the menu
        run(5);
        check(to_the_end(first, c.second) && !stages::after_the_end(), "a game from the menu ends with the title, as ever");
    }
}

// What a stage takes from her when it begins (the Mines, Unfinished Business) waits at home.
void kept() {
    say("her guns, over stages that begin with an empty bag\n");
    start(0);
    run(10);
    check(stand_in(join(0), true) && cross(join(0), true), "out to Caves");
    fn<int (*)(int)>(0x1F7D0)(0x55);
    fn<int (*)(int)>(0x1F7D0)(0x57);
    fn<int (*)(int)>(0x1F7D0)(0x5E);
    check(stand_in(join(0), false) && cross(join(0), false), "home with a shotgun, uzis and a large medipack");
    for (const auto& c : {std::pair<const char*, int>{"island", 13}, {"cat", 16}, {"hive", 18}, {"greece", 5}}) {
        check(quest::journeys().go.load()(c.first), "she sails for \"%s\"", c.first);
        go_on();
        run(5);
        const bool own = c.second == 5;
        check(level() == c.second && (carries(0x57) == 1) == own && (carries(0x55) == 1) == own, "level %d begins %s", c.second, own ? "with her guns" : "without her guns, as in the game");
        save_slot();
        check(load_slot() && level() == c.second && quest::journeys().go.load()("home"), "saved, loaded, and home");
        go_on();
        run(5);
        const bool out = level() == 0 && stand_in(join(0), true) && cross(join(0), true);
        check(out && carries(0x57) == 1 && carries(0x55) == 1 && carries(0x5E) == 1, "to Caves with shotgun %d, uzis %d, large medipacks %d", carries(0x55), carries(0x57), carries(0x5E));
        check(stand_in(join(0), false) && cross(join(0), false), "home");
    }
    // the first way out leads to an island, Caves comes later
    g_home_file = 0;
    DeleteFileA((folder() + "home.trs").c_str());
    start(1);
    start(0);
    run(10);
    check(!stages::been_in(1) && quest::journeys().go.load()("greece"), "another life: first to Greece");
    go_on();
    run(5);
    fn<int (*)(int)>(0x1F7D0)(0x57);
    check(quest::journeys().go.load()("home"), "she finds uzis there and goes home");
    go_on();
    run(5);
    const bool first = stand_in(join(0), true) && cross(join(0), true);
    check(first && carries(0x57) == 1 && carries(0x54) == 1, "out into Caves for the first time with uzis %d, pistols %d", carries(0x57), carries(0x54));
    // somebody has finished the game and chooses Home from the title
    global<uint8_t>(0x4F4BEA) = 1;
    start(0);
    run(10);
    check(images::resident(1) && !global<uint8_t>(0x4F4BEA) && quest::journeys().go.load()("greece"), "Home after the end of the game has its mountain and its ships");
    global<int32_t>(0x126284) = 0;
}

// A game under test (test_guard.h): the whole end of the first game is played, and nothing reaches the player's account or file.
int g_options_written = 0, g_forgotten = 0;
std::wstring g_program;                              // the game's tomb123.exe
void guarded() {
    say("a test asks for achievements\n");
    // The program's own three functions, in its file mapped here and never started.
    if (uint8_t* const exe = reinterpret_cast<uint8_t*>(LoadLibraryExW(g_program.c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES))) {
        const std::vector<uint8_t> was(exe + 0x1000, exe + 0x11000);
        const bool closed = guard::program(exe);
        bool only_there = true;
        for (uint32_t i = 0; i < was.size(); ++i) {
            const uint32_t at_ = i + 0x1000;
            only_there = only_there && (was[i] == exe[at_] || (at_ >= 0x1010 && at_ < 0x101C) || (at_ >= 0x1050 && at_ < 0x105C) || (at_ >= 0x10E0 && at_ < 0x10EC));
        }
        check(closed && only_there, "tomb123.exe: the writing of the file and the two for achievements are closed, nothing else is changed");
        if (closed) {
            const int before = guard::kept();
            const bool written = reinterpret_cast<bool(__fastcall*)()>(exe + 0x10E0)();
            reinterpret_cast<void(__fastcall*)(int, int)>(exe + 0x1010)(4, 100);
            reinterpret_cast<void(__fastcall*)(int)>(exe + 0x1050)(1);
            check(written && guard::kept() == before + 1, "called there, they come here");
        }
        check(!guard::program(exe) && !guard::program(reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr))), "a program that is not the one known is left as it is");
        FreeLibrary(reinterpret_cast<HMODULE>(exe));
    } else {
        say("  no tomb123.exe beside the folder \"1\": its own functions NOT checked\n");
    }
    void** const award = &at<void*>(g_iface, guard::AWARD);
    void** const options = &at<void*>(g_iface, guard::WRITE_OPTIONS);
    void** const forget = &at<void*>(g_iface, guard::FORGET_AWARDS);
    void* const was[3] = {*award, *options, *forget};
    void* const box_award = *award;
    *options = reinterpret_cast<void*>(static_cast<void(__fastcall*)()>([] { ++g_options_written; }));
    *forget = reinterpret_cast<void*>(static_cast<void(__fastcall*)(int)>([](int) { ++g_forgotten; }));
    const auto play_the_end = [] {
        start(0);
        run(10);
        quest::journeys().go.load()("island");
        for (int l = 13; l <= 15; ++l) {
            go_on();
            run(5);
            if (level() != l) return false;
            global<int32_t>(0x126284) = 1;
            for (int t = 0; t < 900 && g_running; ++t) run(1);
            page_on();
        }
        return (g_result & 0x1C0) == 0x100;
    };
    int asked = g_awards, written = g_options_written, kept = guard::kept();
    bool ended = play_the_end();                     // (first: a check's numbers are worked out before its condition)
    check(ended && g_awards > asked && g_options_written > written && guard::kept() == kept, "without the guard: %d achievements asked for, the options written %d times",
          g_awards - asked, g_options_written - written);
    const int usual = g_awards - asked;
    asked = g_awards, written = g_options_written;
    check(guard::player(g_iface) && !guard::player(g_iface), "the guard is there, once");
    ended = play_the_end();
    check(ended && g_awards == asked && g_options_written == written && guard::kept() - kept >= usual, "with it: %d reach the account, %d writes the file; %d held back",
          g_awards - asked, g_options_written - written, guard::kept() - kept);
    kept = guard::kept();
    for (int n = 0; n < 290; ++n) reinterpret_cast<void(__fastcall*)(int, int)>(*award)(n, 100);
    reinterpret_cast<void(__fastcall*)(int)>(*forget)(1);
    check(g_awards == asked && guard::kept() == kept + 290 && !g_forgotten, "none of the 290 there are gets through, nor the forgetting of all");
    *award = box_award;                              // (as when the account signs in and the program fills its table in anew)
    check(guard::player(g_iface) && *award != box_award, "put back when the program fills its table in again");
    *award = was[0], *options = was[1], *forget = was[2];
    global<uint8_t>(0x4F4BEA) = 0;                   // (the game's last page has left New Game+; the passport takes it back, which the box has not)
}

// The game's books after a chain of stages: walked through our halls, and by the game's own ends. Everything it writes down at
// the end of a level (0x17760, 0x189E0, 0x49460) and at the beginning of one (0x17180), byte by byte.
struct Books {
    std::vector<uint8_t> profile, records, run;
    std::vector<std::pair<int, int>> asked;
    std::vector<std::vector<uint8_t>> begins;        // the run's counters and the stage's, as each stage begins
    int options = 0;
};
std::vector<uint8_t> bytes_of(uint32_t lo, uint32_t hi) { return {g_base + lo, g_base + hi}; }
Books play_books(int from, int to, bool own) {
    Books b;
    start(14);                                       // (the run before this one goes on no longer)
    run(3);
    memset(g_iface + 0x9D8, 0, 0xAE0 - 0x9D8);
    memset(g_base + 0x4F45C0, 0, 0x6800);
    fn<void (*)()>(0x3C010)();                       // a new game's start records
    start(from);
    g_asked.clear();
    g_options = 0;
    const auto profile_was = std::vector<uint8_t>(g_iface + 0x850, g_iface + 0xAE0);
    for (int l = from; l <= to; ++l) {
        run(5);
        b.begins.push_back(bytes_of(0x4F4BEA, 0x4F4CB0));
        for (int s_ = 0; s_ < 3; ++s_) trigger({10 << 10 | s_});
        run(3);
        const uint32_t numbers[] = {static_cast<uint32_t>(l), 0, 30u + static_cast<uint32_t>(l), 20u + static_cast<uint32_t>(l), 40u + static_cast<uint32_t>(l)};
        global<uint32_t>(RVA_STATS) = numbers[0];    // packs used; shots, hits, kills
        for (int i = 2; i < 5; ++i) global<uint32_t>(RVA_STATS + static_cast<uint32_t>(i) * 4) = numbers[i];
        global<uint8_t>(RVA_STATS + 0x1A) = static_cast<uint8_t>(5 + l);
        if (l == to || own) {
            global<int32_t>(0x126284) = 1;
            for (int t = 0; t < 900 && level() == l && g_running; ++t) run(1);
            page_on();
            if (l < to) go_on();
        } else if (!stand_in(join(l), true) || !cross(join(l), true)) {
            check(false, "from %d to %d (%s)", l, l + 1, where().c_str());
            break;
        }
    }
    b.profile = std::vector<uint8_t>(g_iface + 0x850, g_iface + 0xAE0);
    b.records = bytes_of(RVA_RECORDS, RVA_RECORDS + 0x1A * 0x30);
    b.run = bytes_of(0x4F4BE8, 0x4F4CB0);
    b.asked = g_asked, b.options = g_options;
    return b;
}
int differ(const char* what, const std::vector<uint8_t>& a, const std::vector<uint8_t>& b, uint32_t base, bool (*fine)(uint32_t)) {
    int n = 0;
    for (size_t i = 0; i < a.size() && i < b.size(); ++i)
        if (a[i] != b[i] && !fine(base + static_cast<uint32_t>(i)) && n++ < 12) say("    %s +0x%X: the game's own %02X, ours %02X\n", what, base + static_cast<uint32_t>(i), a[i], b[i]);
    return n;
}
void books() {
    say("the game's books\n");
    for (const auto& c : {std::pair<int, int>{1, 4}, {5, 9}, {10, 12}}) {
        const Books a = play_books(c.first, c.second, true), b = play_books(c.first, c.second, false);
        const auto none = [](uint32_t) { return false; };
        const auto time_and_way = [](uint32_t off) { const uint32_t f = off % 0x30; return (f >= 0x14 && f < 0x18) || (f >= 0x24 && f < 0x28); };
        const int p = differ("profile", a.profile, b.profile, 0x850, none), r = differ("records", a.records, b.records, 0, time_and_way), u = differ("run", a.run, b.run, 0x4F4BE8, none);
        check(!p && !r && !u, "levels %d to %d: the book of finished levels, the start records and the run's counters: %d, %d and %d bytes differ", c.first, c.second, p, r, u);
        std::string x, y;
        for (const auto& [n, k] : a.asked) x += " " + std::to_string(n) + ":" + std::to_string(k);
        for (const auto& [n, k] : b.asked) y += " " + std::to_string(n) + ":" + std::to_string(k);
        say("    achievements, the game's own:%s\n    achievements, ours:          %s\n", x.c_str(), y.c_str());
        check(a.asked == b.asked && !a.asked.empty() && b.options >= a.options && a.options, "the same %d achievements in the same order; the options written %d and %d times", static_cast<int>(a.asked.size()), a.options, b.options);
        int d = 0;
        for (size_t i = 0; i < a.begins.size() && i < b.begins.size(); ++i) d += differ(("level " + std::to_string(c.first + static_cast<int>(i)) + " begins").c_str(), a.begins[i], b.begins[i], 0x4F4BEA, none);
        check(!d && a.begins.size() == b.begins.size(), "and each stage begins with the same counters (%d bytes differ)", d);
    }
    const auto asked = [](int n) { int k = 0; for (const auto& [number, count] : g_asked) k += number == n; return k; };
    // Home ends when she goes out, on foot or by ship: all thirteen exercises are worth something (0x17180)
    for (const bool by_ship : {true, false})
        for (const bool all : {true, false}) {
            start(0);
            run(10);
            global<uint16_t>(0x4F4C68) = all ? 0x1FFF : 0x1FFE;
            g_asked.clear();
            bool out;
            if (by_ship) {
                out = quest::journeys().go.load()("greece");
                go_on();
                run(5);
                out = out && level() == 5;
            } else {
                out = stand_in(join(0), true) && cross(join(0), true);
            }
            const int n = asked(0x10);
            check(out && n == (all ? 1 : 0), "out of Home %s after %s exercises: asked for %d times", by_ship ? "by ship" : "on foot", all ? "all" : "twelve", n);
        }
    // She finishes Caves, comes back, kills and finds more there, and goes home instead of on
    start(1);
    run(5);
    global<int16_t>(RVA_STATS + 0x10) = 3;
    bool ok = stand_in(join(1), true) && cross(join(1), true) && stand_in(join(1), false) && cross(join(1), false);
    global<int16_t>(RVA_STATS + 0x10) = 7;
    global<uint8_t>(RVA_STATS + 0x1A) = 9;
    trigger({10 << 10 | 1});
    run(2);
    ok = ok && stand_in(join(0), false) && cross(join(0), false);
    const uint8_t* const r = g_base + RVA_RECORDS + 0x30;
    const int kills = at<uint16_t>(const_cast<uint8_t*>(r), 0x20), total = global<int16_t>(0x4F4C3A), found = r[0x2A], secrets = r[0x28];
    check(ok && kills == 7 && total == 7 && found >= 9 && secrets == 2, "finished, and left again by the other door: the record has kills %d, finds %d, secrets %X; the run %d kills", kills, found, secrets, total);
    // A secret found, then she dies and begins the stage again: it lies there again, and counts once
    start(1);
    run(5);
    ok = stand_in(join(1), true) && cross(join(1), true);
    trigger({10 << 10 | 0});
    run(2);
    const int once = global<uint8_t>(0x4F4BF9);
    ok = ok && die_and_restart() && level() == 2;
    const int again = global<uint8_t>(0x4F4BF9);
    trigger({10 << 10 | 0});
    run(2);
    const int twice = global<uint8_t>(0x4F4BF9);
    check(ok && once == 1 && !again && twice == 1, "a secret before she died and the same one after: counted %d, then %d, then %d", once, again, twice);
}

// Films: a player of our own is asked at each place, the first time and later; without one, or if it says no, the old film plays.
std::string g_asked_films, g_film_at;
bool film_player(const film::Due& d);
extern bool g_shows;
void from_the_menu() {                                  // a test's word: what the menu's choice does, out of the running Home
    say("the menu's choice, from Home\n");
    const auto steps = [] {
        std::string s;
        for (const std::string& l : g_log) if (!l.compare(0, 5, "menu:")) s += l.substr(17) + "; ";
        return s;
    };
    const film::Player before = film::player();
    film::player() = &film_player;
    g_shows = true;
    g_home_file = 0;
    start(0);
    run(5);
    const std::string fresh = where();
    put(75, 40, 77, 0);
    run(2);
    auto* const kit = g_base + 0x4F45CC;
    for (const int n : {1, 0, 0}) {
        kit[0x30 * 7 + 8] = 9;                          // (something from a game before)
        g_asked_films.clear();
        g_log.clear();
        g_scene = 6;
        g_ask_films = true;
        g_slot.clear();
        const bool taken = stages::from_the_menu(n);
        run(14);
        g_ask_films = false;
        const std::string want = n ? " caves/CAFE.FMV first due; caves/SNOW.FMV first due seen;" : " home/MANSION.FMV first due;";
        check(taken && g_running && level() == n && g_asked_films == want, "%s: level %d,%s", n ? "New Game" : "Lara's Home", level(), g_asked_films.c_str());
        check(g_slot.empty() && !stages::from_the_menu(2) && stages::from_the_menu(n) == !n, "nothing is written; not from a stage, no other choice");
        const std::string s = steps();
        const size_t load = s.find("the level is loaded"), tick = s.find("the first tick"), move = s.find("she can move");
        check(!s.find(n ? "New Game is chosen" : "Lara's Home is chosen") && s.find("behind it") < load && load < tick && tick < move && move != std::string::npos, "its steps: %s", s.c_str());
        if (n) check(!kit[0x30 * 7 + 8] && !stages::been_in(0) && !stages::finished(1), "a new life");
        else {
            check(where() == fresh, "in the house, where Home begins (%s)", where().c_str());
        }
        if (!n) run(14);                                // (the one asked for in the check above)
        start(0);
        run(5);
    }
    film::player() = before;
    g_shows = false;
}
bool g_shows = false;
bool film_player(const film::Due& d) {
    g_asked_films += std::string(" ") + d.place + "/" + d.old + (d.first ? " first" : " again") + (d.due ? " due" : "") + (d.live ? " live" : "") + (d.seen ? " seen;" : ";");
    if (d.live && !strcmp(d.place, "mountain_gate")) g_film_at = where();
    return g_shows;
}
void films() {
    say("films\n");
    const auto due = [](const char* name) {              // (as the game's own calls come in, proxy.cpp and home_flow.inl)
        g_films.clear();
        g_asked_films.clear();
        stages::film(name);
        return g_asked_films + " > " + (g_films.empty() ? "ours" : g_films[0]);
    };
    g_home_file = 0;
    start(14);
    run(3);
    start(0);
    run(5);
    check(due("LIFT.FMV") == " > LIFT.FMV", "nobody asked: the old film");
    film::player() = &film_player;
    g_shows = false;
    check(due("LIFT.FMV") == " folly/LIFT.FMV first due; > LIFT.FMV", "ours says no: the old film (%s)", due("LIFT.FMV").c_str());
    g_shows = true;
    check(due("LIFT.FMV") == " folly/LIFT.FMV first due; > ours", "ours says yes: %s", due("LIFT.FMV").c_str());
    check(due("MANSION.FMV") == " home/MANSION.FMV again due; > ours", "Home, where she has been: %s", due("MANSION.FMV").c_str());
    check(due("NOSUCH.FMV") == " > NOSUCH.FMV", "a film nobody knows plays as ever");
    // by ship to Greece, home, and there again
    check(quest::journeys().go.load()("greece"), "to Greece");
    go_on();
    run(5);
    g_asked_films.clear();
    check(level() == 5 && quest::journeys().go.load()("home"), "and home");
    go_on();
    run(5);
    check(g_asked_films.empty() && quest::journeys().go.load()("greece"), "nothing is asked on the way home");
    go_on();
    run(5);
    check(level() == 5 && g_asked_films == " folly/LIFT.FMV again;", "the second voyage asks for ours alone:%s", g_asked_films.c_str());
    // The mountain's gate: from the forecourt through the passage and the tunnel into Caves, every step on foot
    const auto new_life = [] {
        g_home_file = 0;
        DeleteFileA((folder() + "home.trs").c_str());
        start(14);
        run(3);
        start(0);
        run(10);
        g_asked_films.clear();
        g_film_at.clear();
    };
    const auto turn_to = [](int quarter) { at<int16_t>(her(), tr1::ITEM_ROT_Y) = static_cast<int16_t>(quarter * 0x4000); };
    const auto taken = [] { return place()[0] == 161280 && place()[2] < 33 * 1024; };     // (the film has set her down in the passage)
    const auto up_to_the_door = [&] {                   // up the snowy ramp, along the forecourt, through the doorway
        check(put(164, 43, 91, 2), "on the ramp below the forecourt");
        run(2);
        until(AHEAD, 300, [&] { return place()[2] < 37 * 1024 || taken(); });
        if (taken()) return;
        turn_to(3);
        until(AHEAD, 300, [&] { return place()[0] < 157 * 1024 + 700; });
        turn_to(2);
        until(AHEAD, 200, [&] { return place()[2] < 32 * 1024; });
    };
    const auto on_into_caves_from_the_door = [&] {      // from the forecourt's middle: to the doorway, in, and on
        turn_to(3);
        until(AHEAD, 300, [&] { return place()[0] < 157 * 1024 + 700; });
        turn_to(2);
        until(AHEAD, 700, [&] { return place()[2] < 19 * 1024 + 700; });
        turn_to(3);
        until(AHEAD, 700, [&] { return level() == 1; });
        return level() == 1;
    };
    const auto on_into_caves = [&] {                    // the passage, the bend, the hall
        turn_to(2);
        until(AHEAD, 500, [&] { return place()[2] < 19 * 1024 + 700; });
        turn_to(3);
        until(AHEAD, 700, [&] { return level() == 1; });
        return level() == 1;
    };
    box_knows() = {"campaign"};
    new_life();
    g_shows = true;
    up_to_the_door();
    check(g_asked_films.empty(), "before the story opens the gate nothing is asked for");
    box_knows() = {"campaign", "gate_open"};
    new_life();
    g_shows = false;
    up_to_the_door();
    check(g_asked_films == " mountain_gate/ first live;" && level() == 0, "no film of ours yet: asked once, she walks on (%s)", where().c_str());
    check(on_into_caves(), "through the passage into Caves without a cut (%s)", where().c_str());
    new_life();
    g_shows = true;
    at<int16_t>(tr1::lara_info(), tr1::INFO_GUN_STATUS) = 0;
    up_to_the_door();
    check(g_asked_films == " mountain_gate/ first live;" && level() == 0 && place()[0] == 161280 && std::abs(place()[2] - 32646) < 1024 && room() == 91,
          "the film begins at %s; behind it she stands at %s", g_film_at.c_str(), where().c_str());
    const std::string behind = where();
    hold(0, 30);
    check(where() == behind && at<int16_t>(her(), tr1::ITEM_STATE) == 2, "and stands still");
    check(on_into_caves() && hp() == 1000 && carries(0x54) == 1, "from there into Caves, well and with her pistols (%s)", where().c_str());
    g_asked_films.clear();
    check(stand_in(join(0), false) && cross(join(0), false), "home");
    up_to_the_door();
    check(g_asked_films.empty() && on_into_caves(), "the next walk: nothing interrupts her");
    // who has seen it at the town hall is asked with that said; a new game knows nothing of it
    new_life();
    const std::string cafe = due("CAFE.FMV"), snow = due("SNOW.FMV");
    check(cafe == " caves/CAFE.FMV first due; > ours" && snow == " caves/SNOW.FMV first due seen; > ours", "a new game: %s; then %s", cafe.c_str(), snow.c_str());
    new_life();
    g_films.clear();
    stages::film("CAFE.FMV", true);
    const std::string hall = g_asked_films;
    g_asked_films.clear();
    up_to_the_door();
    check(hall == " town_hall/CAFE.FMV first due live;" && g_asked_films == " mountain_gate/ first live seen;" && g_films.empty(), "seen at the town hall (%s), the gate says so (%s)", hall.c_str(), g_asked_films.c_str());
    g_home_file = 1;
    Sleep(300);
    start(14);
    run(3);
    start(0);
    run(10);
    g_asked_films.clear();
    up_to_the_door();
    check(g_asked_films.empty() && level() == 0, "once in a life: not again after the game was closed, though she has not been in Caves (%s)", g_asked_films.c_str());
    g_home_file = 0;
    check(stages::on_foot(1), "Caves lies beside Home: the story does not end Home at that door");
    // A film whose set is Home itself has only begun when it answers: while it leads her about nothing of ours looks where she is
    new_life();
    g_outfit = 2;
    film::player() = [](const film::Due& d) { return film_player(d) && (g_film_ticks = 40) > 0; };
    g_blinks = 0;
    up_to_the_door();
    const bool stood = place()[0] == 161280 && g_film_ticks > 0;
    put(160, 36, 91, 2);                         // (the film's mark for her)
    hold(0, 10);
    const bool quiet = !g_blinks && g_outfit == 2 && g_film_ticks > 0;
    g_film_ticks = 0;
    hold(0, 10);
    check(stood && quiet && g_blinks == 1 && g_outfit == 1 && g_asked_films == " mountain_gate/ first live;", "a film in the live Home: no change of clothes under it, and it is asked for once (%s)", g_asked_films.c_str());
    // Her clothes: the house's own stay out of the mountain, behind a blink on the forecourt; what the player chose stays his
    film::player() = nullptr;
    const auto walk_out = [&](int outfit, std::string* seen) {
        g_outfit = outfit;
        g_blinks = 0;
        g_noises.clear();
        put(164, 43, 91, 2);
        run(5);
        hold(AHEAD, 60);                             // running up the ramp
        std::string where_changed;
        bool ran = true;
        for (int t = 0; t < 120 && place()[2] >= 37 * 1024; ++t) {      // (not up to the wall: things stand beside the gateway there)
            const int was = g_outfit, z = place()[2];
            hold(AHEAD, 1);
            ran = ran && at<int16_t>(her(), tr1::ITEM_STATE) == 1 && place()[2] < z;
            if (g_outfit != was) where_changed = std::to_string(was) + ">" + std::to_string(g_outfit) + " at z " + std::to_string(place()[2] >> 10);
        }
        *seen = where_changed;
        return ran;
    };
    std::string seen;
    new_life();
    bool ran = walk_out(2, &seen);
    check(ran && g_blinks == 1 && g_outfit == 1 && (seen == "2>1 at z 38" || seen == "2>1 at z 37") && g_noises == std::vector<std::string>{"change_clothes"}, "in the house's clothes she changes on the forecourt, running on in her step: %s, %d blink, %s", seen.c_str(), g_blinks,
          g_noises.empty() ? "no sound" : g_noises[0].c_str());
    check(on_into_caves_from_the_door() && g_outfit == 1, "and goes into Caves so (outfit %d)", g_outfit);
    check(stand_in(join(0), false) && cross(join(0), false) && g_outfit == 1, "home again she keeps it on (outfit %d)", g_outfit);
    for (const int o : {1, 9, 18, 44}) {
        ran = walk_out(o, &seen);
        check(ran && !g_blinks && g_outfit == o && g_noises.empty(), "outfit %d is the player's: no blink, no change", o);
    }
    ran = walk_out(2, &seen);
    check(ran && g_blinks == 1 && g_outfit == 1, "every later time she leaves in the house's clothes the same (%s)", seen.c_str());
    g_outfit = 1;
    box_knows().clear();
    film::player() = nullptr;
}
