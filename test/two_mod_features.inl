// two_mod_test.cpp: the features, each with the mod off and on, in the game that is on (engine.h). The first game's figures
// are printed beside, and what holds there has to hold in the second one.

static bool g_trace = false;
static int status() { return i16(now::INFO_GUN_STATUS); }
static int gun() { return i16(now::INFO_GUN_TYPE); }
static int state() { return f16(now::ITEM_STATE); }
static int carried(int object) { return reinterpret_cast<int(__fastcall*)(int)>(g_base + now::RVA_INV_REQUEST)(object); }

// Runs on the plain: speed, and the direction with a push to the side under modern controls.
static void running(const Place& p) {
    say("-- running, Tomb Raider %s\n", game_name());
    stand(p);
    const Ground under = ground(p.x, p.y - 100, p.z, p.room);
    check(under.floor == p.y && pos()[0] == p.x && pos()[2] == p.z, "she stands on the plain: floor %d, at %d %d %d room %d", under.floor, pos()[0], pos()[1], pos()[2], f16(now::ITEM_ROOM));
    for (int i = 0; i < 8; ++i) {
        hold(AHEAD, 5);
        if (g_trace) say("    %d: at %d %d %d room %d state %d anim %d speed %d yaw %d\n", i * 5 + 5, pos()[0], pos()[1], pos()[2], f16(now::ITEM_ROOM), state(), f16(now::ITEM_ANIM), f16(now::ITEM_SPEED), f16(now::ITEM_ROT_Y));
    }
    const double d = gone(p);
    check(f16(now::ITEM_SPEED) == 47 && d > 1300, "she runs: speed %d, %.0f units in 40 ticks", f16(now::ITEM_SPEED), d);

    int off[2], yaw_moved[2];
    for (int on = 0; on < 2; ++on) {
        stand(p);
        modern(true);
        g_view = p.yaw & 0xFFFF;
        facing_mod.on = on != 0;
        run(3);
        g_axes[0] = 256, g_axes[1] = 256;
        hold(AHEAD | LEFT, 25);
        off[on] = turn(f16(now::ITEM_ROT_Y), p.yaw) * 360 / 65536;
        yaw_moved[on] = turn(static_cast<int>(yaw_to(double(pos()[0]) - p.x, double(pos()[2]) - p.z)), p.yaw) * 360 / 65536;
        g_axes[0] = g_axes[1] = 0;
    }
    check(off[0] < -30 && std::abs(off[1]) <= 6 && yaw_moved[1] < -30, "ahead and left: without Face Forward she turns %d degrees, with it %d, and moves %d degrees to the side", off[0], off[1], yaw_moved[1]);
}

static int draw_ticks() {
    int n = 0;
    hold(DRAW, 1);
    for (; n < 80 && status() != 4; ++n) hold(0, 1);
    return n;
}
static void drawing(const Place& p) {
    say("-- drawing the pistols, Tomb Raider %s\n", game_name());
    stand(p);
    i16(now::INFO_REQUEST_GUN) = 1;
    if (eng::two()) i16(::tr2::INFO_LAST_GUN) = 1;
    const int slow = draw_ticks();
    check(status() == 4 && gun() == 1, "drawn in %d ticks", slow);
    hold(DRAW, 1);
    until(0, 80, [] { return status() == 0; });
    weapon_mod.on = true;
    const int fast = draw_ticks();
    weapon_mod.on = false;
    check(status() == 4 && fast * 2 < slow, "Fast Weapon Swap: %d ticks", fast);
    hold(DRAW, 1);
    until(0, 80, [] { return status() == 0; });
}

// A creature of this level set down before her and held there, so that a shot hits or misses by the aim alone.
static int creature() {                       // the biggest: a bat or a crow is missed by the guns' own spread
    int best = -1, size = 0;
    for (int n = 0; n < item_count(); ++n) {
        const int o = at<int16_t>(items_at(n), now::ITEM_OBJECT);
        if (o <= 0 || o >= now::OBJECT_COUNT || items_at(n) == lara()) continue;
        if (eng::two() && (o == 214 || o == 22 || o == 23 || (o >= 40 && o <= 44) || o == 46 || o == 51)) continue;   // (they seize her, are stone, or only carry who is to be hit)
        const uint16_t f = *reinterpret_cast<uint16_t*>(g_base + now::RVA_OBJECTS + static_cast<uint32_t>(o * now::OBJECT_STRIDE + ::tr1::OBJECT_FLAGS));
        if ((f & 3) != 3 || at<int16_t>(items_at(n), now::ITEM_HITPOINTS) <= 0) continue;
        int32_t sph[64][4] = {};
        const int m = reinterpret_cast<int(__fastcall*)(uint8_t*, int32_t*, int)>(g_base + now::RVA_GET_SPHERES)(items_at(n), &sph[0][0], 1);
        int r = 0;
        for (int i = 0; i < m && i < 64; ++i) r = (std::max)(r, int(sph[i][3]));
        if (r > size) size = r, best = n;
    }
    return best;
}
static void wake(int item) {
    static uint16_t w[3];
    w[0] = 0x8004, w[1] = 0x3E00, w[2] = static_cast<uint16_t>(item | 0x8000);
    reinterpret_cast<void (*)(uint16_t*, int)>(g_base + eng::Rva{0xA100, 0xE040})(w, 0);
}
struct Shots { int hits = 0, hurt = 0, marker = 0, bullets = 0; };
static int bullets(int g) {                 // of the gun in hand
    static const uint32_t off[8] = {0, 0x140, now::INFO_MAGNUM_AMMO, now::INFO_UZI_AMMO, now::INFO_SHOTGUN_AMMO, ::tr2::INFO_M16_AMMO, ::tr2::INFO_GRENADE_AMMO, ::tr2::INFO_HARPOON_AMMO};
    return at<int32_t>(now::lara_info(), off[g & 7]);
}
static Shots shoot(int item, const Place& where, int ticks) {
    Shots s;
    int16_t& hp = at<int16_t>(items_at(item), now::ITEM_HITPOINTS);
    for (int i = 0; i < ticks; ++i) {
        item_to(item, where);
        at<int16_t>(items_at(item), now::ITEM_FALL_SPEED) = 0;
        const int16_t was = hp = 500;
        const int full = bullets(gun());
        f16(now::ITEM_HITPOINTS) = now::LARA_MAX_HITPOINTS;
        hold(ACTION | now::IN_ACTION_MODERN | DRAW, 1);      // (modern controls: the guns are out while the draw key is held)
        if (hp < was) ++s.hits, s.hurt += was - hp;
        if (full != bullets(gun())) ++s.bullets;
        if (g_trace && (i % 6 == 0 || full != bullets(gun())))
            say("      %d: bullets %d, arms left %d %d right %d %d, torso %d, her yaw %d, wanted %d %d, locks %d %d, anim frame %d\n", i, bullets(gun()), i16(now::INFO_LEFT_ARM_Y), i16(now::INFO_LEFT_ARM_Y + 2),
                i16(now::INFO_RIGHT_ARM_Y), i16(now::INFO_RIGHT_ARM_Y + 2), i16(now::INFO_TORSO_Y_ROT), f16(now::ITEM_ROT_Y), i16(now::INFO_TARGET_ANGLES), i16(now::INFO_TARGET_ANGLES + 2),
                i16(now::INFO_LEFT_ARM_LOCK), i16(now::INFO_RIGHT_ARM_LOCK), i16(0x118));
        s.marker = (std::max)(s.marker, hit_marker());
    }
    return s;
}
static void aiming(const Place& p, int request, const char* what) {
    static const int option[] = {0, 0x9D, 0x9F, 0xA0, 0x9E, 0xA2, 0xA3, 0xA1};
    if (eng::two() && !carried(option[request])) return;     // (not in this level)
    say("-- aiming with the %s, Tomb Raider %s\n", what, game_name());
    const int c = creature();
    if (c < 0) { say("    (no creature in this level)\n"); return; }
    const uint8_t* const it = items_at(c);
    const Place home = {at<int32_t>(const_cast<uint8_t*>(it), now::ITEM_POS_X), at<int32_t>(const_cast<uint8_t*>(it), now::ITEM_POS_Y), at<int32_t>(const_cast<uint8_t*>(it), now::ITEM_POS_Z), at<int16_t>(const_cast<uint8_t*>(it), now::ITEM_ROOM), 0, 0};
    const double a = p.yaw * 3.14159265358979 / 32768.0;
    const int far_ = (std::min)(p.length - 1, 3) * 1024;
    Place t = p;
    t.x += static_cast<int>(sin(a) * far_), t.z += static_cast<int>(cos(a) * far_);
    stand(p);
    g_alone = c;
    wake(c);
    i16(now::INFO_REQUEST_GUN) = static_cast<int16_t>(request);
    if (eng::two()) i16(::tr2::INFO_LAST_GUN) = static_cast<int16_t>(request);    // (the draw key brings the last gun there)
    modern(true);
    camera_mod.on = facing_mod.on = aimfire_mod.on = hitfx_mod.on = headshot_mod.on = true;
    g_view = p.yaw & 0xFFFF;
    until(DRAW, 90, [] { return status() == 4; });
    hold(DRAW, 30);
    check(status() == 4 && gun() == request && aim_mode_now(), "in the aim mode with gun %d (asked for %d)", gun(), request);
    double o[3] = {}, d[3] = {};
    const bool ray = aim_ray(o, d);
    check(ray && aim_crosshair_wanted(), "the crosshair is wanted and has its ray");
    if (!ray) { g_alone = -1; stand(p); return; }
    const double yaw_off = turn(static_cast<int>(yaw_to(d[0], d[2])), p.yaw) * 360.0 / 65536;
    check(ray && fabs(yaw_off) < 16, "the ray goes where the camera looks (%.1f degrees off)", yaw_off);
    const double side = (o[0] - pos()[0]) * cos(a) - (o[2] - pos()[2]) * sin(a);
    check(side > 10 && side < 400, "the camera is over her right shoulder: %.0f to the side", side);
    // the creature on the crosshair's line, then a quarter turn away
    Place on = t;
    const double along = ((t.x - o[0]) * d[0] + (t.z - o[2]) * d[2]) / (d[0] * d[0] + d[2] * d[2]);
    on.x = static_cast<int>(o[0] + d[0] * along), on.z = static_cast<int>(o[2] + d[2] * along);
    const Shots hit = shoot(c, on, 240);
    // (marker 2: another one stood in the way and was killed by it)
    check((hit.hits >= 2 && hit.marker >= 1) || hit.marker == 2, "a creature under the crosshair (object %d): %d ticks with a shot, %d with a hit, %d damage, hit marker %d", at<int16_t>(items_at(c), now::ITEM_OBJECT), hit.bullets, hit.hits, hit.hurt, hit.marker);
    g_view = (p.yaw + 0x4000) & 0xFFFF;
    hold(DRAW, 40);
    const Shots miss = shoot(c, on, 60);
    check(miss.hits == 0, "the view a quarter turn away: %d hits (no lock)", miss.hits);
    check(!at<void*>(now::lara_info(), now::INFO_TARGET), "no target is left behind for the engine's camera");
    at<int16_t>(items_at(c), now::ITEM_HITPOINTS) = 500;
    item_to(c, home);
    g_alone = -1;
    stand(p);
    if (status()) { hold(DRAW, 1); until(0, 80, [] { return status() == 0; }); }
}

static void jumping(const Place& p) {
    say("-- jumps and falls, Tomb Raider %s\n", game_name());
    int top[2];
    for (int on = 0; on < 2; ++on) {
        stand(p);
        jump_mod.on = on != 0;
        top[on] = 0;
        hold(JUMP, 6);
        for (int i = 0; i < 70; ++i) {
            hold(i == 14 ? JUMP : 0, 1);
            top[on] = (std::max)(top[on], p.y - pos()[1]);
        }
        jump_mod.on = false;
    }
    check(top[0] > 400 && top[1] > top[0] + 200, "straight up %d units, with the second jump %d", top[0], top[1]);

    const Ground g = ground(p.x, p.y - 100, p.z, p.room);
    const int height = (std::min)(p.y - g.ceiling - 900, 4096);
    if (height > 2600) {
        int speed[2], hp[2];
        for (int on = 0; on < 2; ++on) {
            stand(p);
            g_safe = false;
            featherfall_mod.on = on != 0;
            pos()[1] = p.y - height;
            f16(now::ITEM_ANIM) = now::ANIM_FALL_FORWARD, f16(now::ITEM_STATE) = f16(now::ITEM_GOAL) = now::ST_FORWARD_JUMP;
            f16(now::ITEM_FRAME) = *reinterpret_cast<const int16_t*>(*reinterpret_cast<uint8_t**>(g_base + now::RVA_ANIMS_PTR) + now::ANIM_FALL_FORWARD * now::ANIM_STRIDE + now::ANIM_FIRST_FRAME);
            f16(now::ITEM_FLAGS) = static_cast<int16_t>(f16(now::ITEM_FLAGS) | now::ITEM_AIRBORNE);
            speed[on] = 0;
            until(0, 200, [&] { speed[on] = (std::max)(speed[on], int(f16(now::ITEM_FALL_SPEED))); return !(f16(now::ITEM_FLAGS) & now::ITEM_AIRBORNE); });
            hp[on] = f16(now::ITEM_HITPOINTS);
        }
        check(speed[0] > 130 && hp[0] < 1000 && speed[1] <= 118 && hp[1] == 1000, "a fall of %d: speed %d and %d health left; Feather Fall: %d and %d", height, speed[0], hp[0], speed[1], hp[1]);
    } else say("    (the ceiling is too low for a fall: %d)\n", height);
}

static void unharmed(const Place& p) {
    say("-- god, oxygen, flying, Tomb Raider %s\n", game_name());
    stand(p);
    g_safe = false;
    god_mod.on = true;
    run(2);
    f16(now::ITEM_HITPOINTS) = 1;
    run(1);
    const int healed = f16(now::ITEM_HITPOINTS);
    f16(now::ITEM_HITPOINTS) = -1;
    run(30);
    check(healed == 1000 && f16(now::ITEM_HITPOINTS) > 900 && state() == now::ST_STOP, "God Mode: healed to %d, brought back to %d, standing", healed, f16(now::ITEM_HITPOINTS));
    god_mod.on = false;
    g_safe = true;
    air_mod.on = true;
    i16(now::INFO_AIR) = 100;
    run(1);
    check(i16(now::INFO_AIR) >= 0x700, "oxygen %d", i16(now::INFO_AIR));
    air_mod.on = false;
    fly_mod.on = true;
    run(40);
    const int swims = i16(now::INFO_WATER_STATUS);
    const uint16_t flags = at<uint16_t>(room_at(f16(now::ITEM_ROOM)), now::ROOM_FLAGS);
    fly_mod.on = false;
    until(0, 200, [] { return i16(now::INFO_WATER_STATUS) == 0 && !(f16(now::ITEM_FLAGS) & now::ITEM_AIRBORNE); });
    run(60);
    check(swims == 1 && !(flags & 1) && i16(now::INFO_WATER_STATUS) == 0, "flying: she swims in the air (%d), the room itself stays dry, and she comes down again", swims);
}

static void ground_helps(const Place& plain_) {
    say("-- slopes and ledges, Tomb Raider %s\n", game_name());
    const Place s = slope();
    if (s.ok()) {
        double d[2];
        for (int on = 0; on < 2; ++on) {
            stand(s);
            noslide_mod.on = on != 0;
            run(45);
            d[on] = gone(s) + std::abs(pos()[1] - s.y);
        }
        check(d[0] > 300 && d[1] < 120, "on a steep slope she slides %.0f units, with Sure Footing %.0f", d[0], d[1]);
    } else say("    (no steep slope in this level)\n");
    const Place w = step(2, 3);
    if (w.ok()) {
        int up[2];
        for (int on = 0; on < 2; ++on) {
            stand(w);
            grab_mod.on = on != 0;
            until(AHEAD, 90, [&] { return w.y - pos()[1] >= w.length * 256; });
            hold(0, 30);
            up[on] = w.y - pos()[1];
        }
        check(up[0] < 128 && up[1] == w.length * 256, "a wall of %d clicks, run into without the action key: %d up, with Auto Grab %d", w.length, up[0], up[1]);
    } else say("    (no such step in this level)\n");
    Place l = step(5, 7);
    if (!l.ok()) l = step(4, 6);
    if (l.ok()) {
        int up[2];
        for (int on = 0; on < 2; ++on) {
            stand(l);
            hold(AHEAD | WALK, 30);                          // close to the wall
            hold(0, 20);
            until(0, 80, [] { return state() == now::ST_STOP; });
            hold(0, 20);
            grab_mod.on = on != 0;
            hold(JUMP, 8);
            hold(0, 160);
            up[on] = l.y - pos()[1];
        }
        check(up[0] < 128 && up[1] == l.length * 256, "a ledge %d clicks up, a jump without the action key: %d up, with Auto Grab %d", l.length, up[0], up[1]);
    } else say("    (no such ledge in this level)\n");
    stand(plain_);
}

// What is drawn, into files to look at: two_mod_test ... "maps FOLDER".
static std::wstring g_maps;
static void picture(const std::wstring& name, const std::vector<uint32_t>& pix, int w, int h) {
    BITMAPFILEHEADER f = {0x4D42, static_cast<DWORD>(sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + pix.size() * 4), 0, 0, sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER)};
    BITMAPINFOHEADER b = {sizeof b, w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    FILE* o = nullptr;
    if (_wfopen_s(&o, (g_maps + L"\\" + name + L"_" + std::to_wstring(now::level()) + L".bmp").c_str(), L"wb") || !o) return;
    fwrite(&f, sizeof f, 1, o), fwrite(&b, sizeof b, 1, o), fwrite(pix.data(), 4, pix.size(), o);
    fclose(o);
}
static void map_picture() {
    if (g_maps.empty()) return;
    constexpr int w = 1280, h = 720;
    static std::vector<uint32_t> pix;
    pix.assign(static_cast<size_t>(w) * h, 0);
    const bool big = map_render_test(pix.data(), w, h, 0), ok = map_render_test(pix.data(), w, h, -1) && big;     // the map, the minimap in its corner
    picture(L"map", pix, w, h);
    check(ok, "its map is drawn");
}
static void wheel_picture() {                // open, the pointer on the second slot, in English and in Korean
    if (g_maps.empty()) return;
    for (int ko = 0; ko < 2; ++ko) {
        box_korean() = ko != 0;
        wheel_key(false, true);
        wheel_key(true, true);
        wheel_mouse_move(70, -100);
        std::vector<uint32_t> px;
        int w = 0, h = 0;
        wheel_test_models(1920, 1080);
        const bool ok = wheel_test_paint(1920, 1080, &px, &w, &h);
        for (uint32_t& p : px) { const uint32_t a = 255 - (p >> 24); p += (70 * a / 255) * 0x010101; }
        picture(ko ? L"wheel_ko" : L"wheel_en", px, w, h);
        wheel_mouse_move(-70, 100);
        wheel_key(false, true);
        check(ok, "the wheel is drawn");
    }
    box_korean() = false;
    run(2);
}

// The wheel: what is on it, a gun taken by it, the game held while it is open.
static bool pick(int slot) {                 // the pointer on the slot of [wheel] slots, then let go
    int vis[16], n = 0, at_ = -1;
    wheel_key(false, true);
    wheel_key(true, true);
    n = wheel_visible(vis);
    for (int j = 0; j < n; ++j) if (vis[j] == slot) at_ = j;
    if (at_ < 0) { wheel_key(false, true); return false; }
    const double a = 2 * 3.14159265358979 * at_ / n;
    wheel_mouse_move(static_cast<int>(sin(a) * 120), static_cast<int>(-cos(a) * 120));
    wheel_key(false, true);
    return true;
}
static void wheel(const Place& p) {
    say("-- the weapon wheel, Tomb Raider %s\n", game_name());
    stand(p);
    giveall_request(true, false);
    run(3);
    wheel_mod.on = flare_mod.on = true;
    run(3);
    int have = 0, slot_of[32];
    std::string kinds;
    memset(slot_of, -1, sizeof slot_of);
    for (int i = 0; i < 16; ++i) {
        int kind, count;
        bool h, active;
        if (!wheel_slot(i, &kind, &h, &count, &active)) break;
        if (kind >= 0 && kind < 32) slot_of[kind] = i;
        have += h;
        if (h) kinds += " " + std::to_string(kind) + ":" + std::to_string(count);
    }
    // (kinds: 0 pistols 1 shotgun 2 magnums 3 uzis 4 5 medipacks 6 flashlight 7 lamp 8 hook 9 things 10 harpoon 11 M16 12 grenades 13 flares)
    // Of each gun that exists in this level (the last stage has only the shotgun) there is one now, and it is shown.
    const struct { int kind, object; } one_[] = {{0, now::O_PISTOLS}, {1, now::O_SHOTGUN}, {2, now::O_MAGNUMS}, {3, now::O_UZIS}},
        two2[] = {{0, 0x9D}, {1, 0x9E}, {2, 0x9F}, {3, 0xA0}, {11, 0xA1}, {12, 0xA2}, {13, 0xA3}};                  // (as things in her bag)
    const auto* const guns = eng::two() ? two2 : one_;
    int there = 0, shown = 0;
    for (int i = 0; i < (eng::two() ? 7 : 4); ++i) {
        const bool exists = *reinterpret_cast<uint16_t*>(g_base + now::RVA_OBJECTS + static_cast<uint32_t>(guns[i].object * now::OBJECT_STRIDE + ::tr1::OBJECT_FLAGS)) & 1;
        there += exists;
        shown += exists && kinds.find(" " + std::to_string(guns[i].kind) + ":") != std::string::npos;
    }
    check(there && shown == there && have > there, "after Give Weapons %d slots are full, %d of the %d guns of this level (kind:count%s)", have, shown, there, kinds.c_str());

    wheel_picture();
    const int32_t t0 = *reinterpret_cast<int32_t*>(g_base + now::RVA_LEVEL_TIMER);
    wheel_key(false, true);
    wheel_key(true, true);
    for (int i = 0; i < 5; ++i) { run(1); wheel_key(true, true); }
    const int32_t t1 = *reinterpret_cast<int32_t*>(g_base + now::RVA_LEVEL_TIMER);
    const int frac = *reinterpret_cast<int32_t*>(g_base + now::RVA_FRAME_FRAC);
    wheel_key(false, true);
    run(3);
    check(wheel_is_open() == false && t1 == t0 && frac == 256 && *reinterpret_cast<int32_t*>(g_base + now::RVA_LEVEL_TIMER) > t1, "while it is open the game stands still (%d ticks), afterwards it goes on", t1 - t0);

    struct Try { int kind, gun; const char* name; };
    const Try one[] = {{3, 3, "uzis"}, {1, 4, "shotgun"}}, two_[] = {{3, 3, "uzis"}, {1, 4, "shotgun"}, {12, ::tr2::GUN_M16, "M16"}, {13, ::tr2::GUN_GRENADE, "grenade launcher"}, {11, ::tr2::GUN_HARPOON, "harpoon gun"}};
    const Try* t = eng::two() ? two_ : one;
    for (int i = 0; i < (eng::two() ? 5 : 2); ++i) {
        static const int option[] = {0x9D, 0x9E, 0x9F, 0xA0, 0, 0, 0, 0, 0, 0, 0xA1, 0xA2, 0xA3};
        if (eng::two() && !carried(option[t[i].kind])) { say("    (the %s does not exist in this level)\n", t[i].name); continue; }
        const bool on_it = pick(slot_of[t[i].kind]);
        until(0, 160, [&] { return gun() == t[i].gun && status() == 4; });
        if (status() == 0) { hold(DRAW, 1); until(0, 120, [&] { return gun() == t[i].gun && status() == 4; }); }
        check(on_it && gun() == t[i].gun && status() == 4, "the %s taken from the wheel: gun %d, status %d", t[i].name, gun(), status());
    }
    if (eng::two()) {
        if (status()) { hold(DRAW, 1); until(0, 100, [] { return status() == 0; }); }
        const int flares = carried(::tr2::O_FLARE_OPTION);
        const bool on_it = pick(slot_of[14]);
        until(0, 160, [&] { return gun() == ::tr2::GUN_FLARE && status() == 0; });
        check(on_it && gun() == ::tr2::GUN_FLARE && carried(::tr2::O_FLARE_OPTION) == flares - 1, "a flare lit from the wheel: gun %d, %d of %d left; that is no aim mode: %d", gun(), carried(::tr2::O_FLARE_OPTION), flares, aim_mode_now());
        if (carried(::tr2::O_PISTOL_OPTION)) {
            pick(slot_of[0]);
            until(0, 200, [] { return gun() == 1 && status() == 4; });
            check(gun() == 1, "and the pistols again (gun %d)", gun());
        }
    }
    pick(slot_of[0]);
    until(0, 200, [] { return gun() == 1; });
    stand(p);
    if (status()) { hold(DRAW, 1); until(0, 100, [] { return status() == 0; }); }
}

static void map_case(const Place& p) {
    say("-- the map, Tomb Raider %s\n", game_name());
    stand(p);
    map_mod.on = true;
    run(3);
    static trmap::Level L;
    int x = 0, z = 0;
    const bool there = map_test_view(&L, &x, &z);
    int seen = trmap::count_seen(L), kinds[8] = {}, by_hand = 0;
    for (const trmap::Mark& m : L.marks) ++kinds[m.kind & 7];
    for (int n = 0; n < item_count(); ++n) by_hand += trmap::mark_kind(at<int16_t>(items_at(n), now::ITEM_OBJECT), nullptr) != 0;
    check(there && L.number == now::level() && static_cast<int>(L.rooms.size()) == room_count() && x == pos()[0] && z == pos()[2], "level %d, %zu rooms, she is where she stands", L.number, L.rooms.size());
    check(seen > 5, "%d sectors seen from here", seen);
    check(!L.marks.empty() && static_cast<int>(L.marks.size()) <= by_hand && static_cast<int>(L.marks.size()) >= by_hand - 4, "%zu marks (of %d such items in the level): levers %d, keyholes %d, puzzle slots %d, doors %d, trapdoors %d",
          L.marks.size(), by_hand, kinds[trmap::kMarkLever], kinds[trmap::kMarkKeyhole], kinds[trmap::kMarkPuzzle], kinds[trmap::kMarkDoor], kinds[trmap::kMarkHatch]);
    int needs = 0;
    for (const trmap::Mark& m : L.marks) needs += m.lock >= trmap::kLockOther;
    check(needs > 0, "%d doors know that they need a lever, a key or more", needs);
    g_axes[0] = 0;
    hold(AHEAD, 40);
    map_test_view(&L, &x, &z);
    check(trmap::count_seen(L) >= seen, "after a few steps %d", trmap::count_seen(L));
    map_picture();
    stand(p);
}

static void light_case(const Place& p) {
    say("-- the flashlight, Tomb Raider %s\n", game_name());
    const Place w = step(2, 3);
    stand(w.ok() ? w : p);
    run(3);
    const int none = *reinterpret_cast<int32_t*>(g_base + now::RVA_DYN_COUNT);
    flare_mod.on = true;
    flare_press_key();
    run(10);
    FlashlightState s = {};
    const bool lit = flashlight_state(&s);
    const int n = *reinterpret_cast<int32_t*>(g_base + now::RVA_DYN_COUNT);
    const uint8_t* const e = g_base + now::RVA_DYN_LIGHTS;
    const int32_t* const at_ = reinterpret_cast<const int32_t*>(e);
    const bool wall = s.range < 2800;                        // (a wall further off gets no light back)
    check(lit && n == none + wall && (!wall || dist(at_, pos()) < 3200), "lit: the beam %.0f long, %d moving light more", s.range, n - none);
    flare_press_key();
    run(3);
    check(!flashlight_is_on() && *reinterpret_cast<int32_t*>(g_base + now::RVA_DYN_COUNT) == none, "and out again");
    flare_mod.on = false;
}

// A gunman behind her back: how often he hits her, without Fair Combat and with it.
static void behind_her(const Place& p) {
    int who = -1;
    for (int n = 0; n < item_count() && who < 0; ++n) {
        const int o = at<int16_t>(items_at(n), now::ITEM_OBJECT);
        const bool gunman = eng::two() ? (o >= 16 && o <= 18) || o == 20 || o == 30 || o == 31 || (o >= 48 && o <= 50) : o == 27;
        if (gunman && at<int16_t>(items_at(n), now::ITEM_HITPOINTS) > 0) who = n;
    }
    if (who < 0) return;
    say("-- a gunman behind her (object %d), Tomb Raider %s\n", at<int16_t>(items_at(who), now::ITEM_OBJECT), game_name());
    // As in the aim trial, keep other creatures from walking into the
    // firing lane or damaging her during either 1,500-tick measurement.
    g_alone = who;
    stand(p);
    wake(who);
    int hits[2] = {};
    const double a = p.yaw * 3.14159265358979 / 32768.0;
    Place her = p, his = p;                                  // she further along the plain, he where it begins
    const int far_ = (std::min)(p.length - 1, 4) * 1024;
    her.x += static_cast<int>(sin(a) * far_), her.z += static_cast<int>(cos(a) * far_);
    for (int on = 0; on < 2; ++on) {
        stand(her);
        g_safe = false;
        modern(true);
        camera_mod.on = aimfire_mod.on = fireproof_mod.on = true;    // (nobody's flame-thrower counts here)
        fair_mod.on = on != 0;
        g_view = p.yaw & 0xFFFF;
        run(20);
        for (int i = 0; i < 1500; ++i) {
            item_to(who, his);
            at<int16_t>(items_at(who), now::ITEM_ROT_Y) = static_cast<int16_t>(p.yaw);
            at<int16_t>(items_at(who), now::ITEM_HITPOINTS) = 100;
            const int16_t hp = f16(now::ITEM_HITPOINTS) = now::LARA_MAX_HITPOINTS;
            hold(0, 1);
            if (f16(now::ITEM_HITPOINTS) < hp) ++hits[on];
        }
        fair_mod.on = false;
    }
    g_safe = true;
    if (hits[0] < 8) say("    (he hardly fires: %d hits)\n", hits[0]);
    else check(hits[1] * 5 < hits[0] * 3, "hits in 1500 ticks: %d, with Fair Combat %d", hits[0], hits[1]);
    at<int16_t>(items_at(who), now::ITEM_HITPOINTS) = 0;
    run(5);
    stand(p);
}

// She is set on fire (the second game's own function for it): it hurts, and with Fireproof it does not and goes out.
static void on_fire(const Place& p) {
    say("-- on fire, Tomb Raider %s\n", game_name());
    int hp[2], burns[2];
    for (int on = 0; on < 2; ++on) {
        stand(p);
        g_safe = false;
        f16(now::ITEM_HITPOINTS) = now::LARA_MAX_HITPOINTS;
        fireproof_mod.on = on != 0;
        two_fn<void (*)()>(0x7D760)();
        const bool lit = (i16(now::INFO_FLAGS_3C) & 0x10) != 0;
        run(30);
        hp[on] = lit ? f16(now::ITEM_HITPOINTS) : -1;
        burns[on] = (i16(now::INFO_FLAGS_3C) & 0x10) != 0;
        fireproof_mod.on = true;                             // (and out)
        run(5);
    }
    fireproof_mod.on = false;
    g_safe = true;
    check(hp[0] >= 0 && hp[0] < 900 && burns[0] && hp[1] == 1000 && !burns[1], "alight for 30 ticks: %d health left (still burning: %d); with Fireproof %d (burning: %d)", hp[0], burns[0], hp[1], burns[1]);
}

// Knee deep in water, the second game only: she draws, aims and runs as on land.
static void wading() {
    Place w;
    for (int r = 0; r < room_count() && !w.ok(); ++r) {      // a dry room's floor sector that opens into water a step below
        uint8_t* const R = room_at(r);
        if (at<uint16_t>(R, now::ROOM_FLAGS) & 1) continue;
        const int nx = at<int16_t>(R, now::ROOM_NX), nz = at<int16_t>(R, now::ROOM_NZ);
        for (int xi = 1; xi < nx - 1 && !w.ok(); ++xi)
            for (int zi = 1; zi < nz - 1 && !w.ok(); ++zi) {
                const uint8_t* s = at<uint8_t*>(R, now::ROOM_SECTORS) + (xi * nz + zi) * now::SECTOR_STRIDE;
                const int below = s[now::SECTOR_PIT];
                if (below == 255 || below >= room_count() || !(at<uint16_t>(room_at(below), now::ROOM_FLAGS) & 1)) continue;
                const int x = at<int32_t>(R, now::ROOM_X) + xi * 1024 + 512, z = at<int32_t>(R, now::ROOM_Z) + zi * 1024 + 512, top = static_cast<int8_t>(s[now::SECTOR_FLOOR]) * 256;
                const Ground g = ground(x, top + 32, z, below);
                if (g.ok && g.floor - top >= 400 && g.floor - top <= 640) w = {x, g.floor, z, below, 0, g.floor - top};
            }
    }
    if (!w.ok()) return;
    say("-- wading, %d deep, Tomb Raider %s\n", w.length, game_name());
    stand(w);
    run(20);
    if (i16(now::INFO_WATER_STATUS) != ::tr2::WATER_WADE) { say("    (she does not wade there: %d)\n", i16(now::INFO_WATER_STATUS)); return; }
    modern(true);
    camera_mod.on = facing_mod.on = aimfire_mod.on = true;
    i16(::tr2::INFO_LAST_GUN) = 1;
    until(DRAW, 90, [] { return status() == 4; });
    hold(DRAW, 10);
    check(status() == 4 && aim_mode_now() && aim_crosshair_wanted(), "she wades (%d) with her pistols out, in the aim mode", i16(now::INFO_WATER_STATUS));
    until(0, 90, [] { return status() == 0; });
}

// In the second game's boat or on its skidoo: with every mod on she drives as she does with none.
static void driving() {
    say("-- in a vehicle, Tomb Raider %s\n", game_name());
    const int item = i16(::tr2::INFO_VEHICLE);
    uint8_t* const v = items_at(item);
    std::vector<uint8_t> boat(v, v + now::ITEM_STRIDE), her(lara(), lara() + now::ITEM_STRIDE), info(now::lara_info(), now::lara_info() + 0x1B0);
    uint8_t* const own = at<uint8_t*>(v, 0x50);              // (the boat's speed and tilt)
    std::vector<uint8_t> kept(own, own + 0x80);
    const std::vector<uint8_t> camera(g_base + now::RVA_CAMERA_POS_X, g_base + now::RVA_CAMERA_POS_X + 0x80);
    auto& dice = two_at<uint32_t>(::tr2::RVA_RANDOM);
    const uint32_t seed = dice;
    int32_t end[3][4];
    for (int k = 0; k < 3; ++k) {                            // without, without once more, with
        const bool on = k == 2;
        memcpy(own, kept.data(), kept.size()), memcpy(g_base + now::RVA_CAMERA_POS_X, camera.data(), camera.size());
        memcpy(v, boat.data(), boat.size()), memcpy(lara(), her.data(), her.size()), memcpy(now::lara_info(), info.data(), info.size());
        dice = seed;
        all_mods(on);
        god_mod.on = fly_mod.on = false;                     // (God Mode is for her health; flying makes the boat's water of every room)
        hold(AHEAD, 60);
        hold(AHEAD | LEFT, 20);
        memcpy(end[k], v + now::ITEM_POS_X, 12), end[k][3] = at<int16_t>(v, now::ITEM_ROT_Y);
    }
    all_mods(false);
    check(!memcmp(end[0], end[1], sizeof end[0]), "twice without the mod: the same way (%d %d and %d %d)", end[0][0], end[0][2], end[1][0], end[1][2]);
    check(!memcmp(end[0], end[2], sizeof end[0]) && dist(end[0], reinterpret_cast<const int32_t*>(boat.data() + now::ITEM_POS_X)) > 500, "80 ticks: %d %d %d yaw %d without the mod, %d %d %d yaw %d with all of it on",
          end[0][0], end[0][1], end[0][2], end[0][3], end[2][0], end[2][1], end[2][2], end[2][3]);
    i16(::tr2::INFO_VEHICLE) = -1;                           // (out of it, for the trials on foot; the exe's own word of it too)
    at<int32_t>(g_iface, 0x7F4) = 0;
}

static void features() {
    g_spots.clear();
    for (int n = 0; n < item_count(); ++n) {
        uint8_t* const it = items_at(n);
        g_spots.push_back({{at<int32_t>(it, now::ITEM_POS_X), at<int32_t>(it, now::ITEM_POS_Y), at<int32_t>(it, now::ITEM_POS_Z)}, at<int16_t>(it, now::ITEM_ROOM)});
    }
    g_alone = -1;
    std::vector<int> blocked;                                // (statues and the like stand on some: she has to be able to run there)
    Place p = strip();
    for (int i = 0; i < 12 && p.ok(); ++i) {
        stand(p);
        hold(AHEAD, 40);
        if (gone(p) > 1300) break;
        blocked.push_back(p.room);
        p = strip(blocked);
    }
    if (!p.ok() || p.length < 4) { g_alone = kAll; say("    (no plain to run on in this level: %d sectors)\n", p.length); return; }
    say("    a plain for the trials: %d sectors long in room %d at %d %d %d\n", p.length, p.room, p.x, p.y, p.z);
    if (const uint8_t* anims = *reinterpret_cast<uint8_t**>(g_base + now::RVA_ANIMS_PTR))
        check(*reinterpret_cast<const int16_t*>(anims + now::ANIM_TURN_GRAB * now::ANIM_STRIDE + ::tr1::ANIM_NEXT_ANIM) == now::ANIM_TURN_GRAB_SPIN,
              "the turn-round grab goes on with animation %d", *reinterpret_cast<const int16_t*>(anims + now::ANIM_TURN_GRAB * now::ANIM_STRIDE + ::tr1::ANIM_NEXT_ANIM));
    running(p);
    drawing(p);
    jumping(p);
    unharmed(p);
    ground_helps(p);
    light_case(p);
    map_case(p);
    wheel(p);
    aiming(p, 1, "pistols");
    aiming(p, 4, "shotgun");
    if (eng::two()) aiming(p, ::tr2::GUN_M16, "M16");
    if (eng::two()) aiming(p, 2, "automatic pistols"), wading(), on_fire(p);
    behind_her(p);
    g_alone = kAll;
    stand(p);
}
