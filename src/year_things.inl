// The days of 1997 on the streets of Kingsmere (included by year_show.cpp). One function a thing, called with s.b set when
// what stands still is put out, and once a picture for what moves, burns, sounds or breathes. Places in blocks from the
// city's corner. Objects speak English; nothing here is a real party, club, shop, song or broadcast.
struct Event { int first, last; const char* name; void (*f)(Stage&); };

using yearplace::face;
constexpr uint32_t kBright[6] = {0xE8402C, 0xF0B428, 0x3CA04A, 0x3078D0, 0xF0EEE4, 0xD85AA0};
// Where on a front's face: right of its middle, up from its foot, out of it.
V3 on_face(const yearplace::Cell& c, float right, float up, float out) { return V3{c.x, c.y, c.z} + face(c.yaw).turn({right, up, out}); }
V3 out_of(float yaw) { return {std::sin(yaw), 0, -std::cos(yaw)}; }
float folk_yaw(float yaw) { return kPi - yaw; }            // of a person who looks the way a front does
void a_board(Stage& s, V3 p, float yaw, int style, const wchar_t* text, const wchar_t* ko = nullptr) { s.add(A_BOARD, p, face(yaw), 0xFFFFFF, bill(style, text)); if (s.b) { s.soft(p, 380, 330, yaw); s.board.push_back({p, text, ko}); } }
void on_wall(Stage& s, const yearplace::Cell& c, float right, float up, float w, float h, int style, const wchar_t* text, float out = -13, const wchar_t* ko = nullptr) {
    if (s.b) s.board.push_back({on_face(c, right, 0, out), text, ko});
    s.add(SHEET, on_face(c, right, up, out), face(c.yaw) * scale(w, h, 1), 0xFFFFFF, w > h ? bill(style, text, 512, int(512 * h / w)) : bill(style, text, int(512 * w / h), 512));
}
// A rope that hangs in its weight, and what hangs on it: f(i, place, share of the way).
void rope(Stage& s, V3 a, V3 c, float sag, uint32_t rgb, float every, const std::function<void(int, V3, float)>& f, float thick = 5) {
    const float l = length(c - a);
    const auto at = [&](float t) { return lerp(a, c, t) - V3{0, 4 * sag * t * (1 - t), 0}; };
    if (s.b) for (int i = 0; i < 10; ++i) s.pole(at(float(i) / 10), at(float(i + 1) / 10), thick, rgb);
    const int n = int(l / every);
    for (int i = 0; i < n; ++i) f(i, at((float(i) + .5f) / float(n)), (float(i) + .5f) / float(n));
}
float yaw_of(V3 along) { return std::atan2(along.z, along.x); }        // a front's yaw whose right is that way
void flag(Stage& s, V3 foot, float high, float wide, int which, float half = 0) {      // a pole and a flag on it
    s.pole(foot, foot + V3{0, high, 0}, 13, 0xE8E6DE);
    s.add(BALL, foot + V3{0, high + 16, 0}, scale(24), 0xD8AE4A);
    if (Item* q = s.add(FLAG_, foot + V3{0, high - 20 - half * high, 0}, scale(wide, wide * .6f, wide), 0xFFFFFF, pic("flag" + std::to_string(which), 320, 192, [=](paint::Canvas& c) { paint::colours(c, which); }))) {
        q->move = yeargl::FLAG;
        q->seed = foot.x * .001f;
        q->reach = 260000;
    }
}
void bunting(Stage& s, V3 a, V3 c, float sag, int kind) {  // 0 mixed, 1 the club's, 2 a ship's signal flags
    const V3 d = c - a;
    const float yaw = yaw_of(d);
    rope(s, a, c, sag, 0xD8D4C8, kind == 2 ? 330.f : 210.f, [&](int i, V3 p, float) {
        if (!s.b) return;
        static const uint32_t club[2] = {0x1C6A72, 0xF2EEDC};
        const int w = 2 + int(mix(uint32_t(i) * 31u + uint32_t(a.x)) % 14);
        Item* q = kind == 2 ? s.add(CLOTH_, p, face(yaw) * scale(230, 200, 230), 0xFFFFFF, pic("flag" + std::to_string(w), 96, 80, [=](paint::Canvas& k) { paint::colours(k, w); }))
                            : s.add(PENNANT, p, face(yaw) * scale(150, 200, 150), kind == 1 ? club[i & 1] : kBright[i % 6]);
        if (q) { q->move = yeargl::HANG; q->seed = float(i) * .7f; q->loose = 1.3f; }
    }, 3);
}
void bulbs(Stage& s, V3 a, V3 c, float sag, float every, bool lit, uint32_t one = 0) {
    static const uint32_t kGlass[6] = {0xD82218, 0xF09618, 0x1E963C, 0x2058D8, 0xF2C264, 0xCC3072};
    const uint32_t line_h = mix(uint32_t(int(a.x) * 7919) ^ uint32_t(int(a.z) * 104729));
    bool prev_dead = false;
    rope(s, a, c, sag, 0x1E2022, every, [&](int i, V3 p, float) {
        if (!s.b) return;
        const uint32_t bh = mix(uint32_t(i + 1) * 2654435761u ^ line_h);
        const bool dead = i > 0 && !prev_dead && (bh % 13u) == 0u;
        prev_dead = dead;
        const uint32_t rgb = one ? one : kGlass[(i * 5) % 6];
        if (Item* q = s.add(BULB, p, scale(1.18f), rgb)) {
            q->glow = (lit && !dead) ? 5.f : 0.f;
            q->move = yeargl::SWING; q->loose = .5f; q->seed = float(i); q->reach = 80000;
        }
        if (lit && !dead) s.light(p - V3{0, 22, 0}, 86, rgb, .78f, 260000);
    });
}

// ================================================================================== every day of the year
void flags(Stage& s) {
    if (!s.b) return;
    const float half = s.between(on(8, 31), on(9, 6)) ? .34f : 0;
    const struct { float u, v, up, high; int which; } f[] = {{266, 267.4f, 0, 5200, 0}, {281, 264.2f, 0, 5200, 0}, {200.5f, 262.5f, 0, 3400, 0}, {326.5f, 91, 0, 3900, 3}, {326.5f, 83, 0, 3900, 7}, {458, 320, 0, 4300, 0}, {255, 414, 0, 4000, 5}, {349, 181, 0, 3900, 2}};
    for (const auto& q : f) if (s.far_(q.u, q.v) < 260) flag(s, s.at(q.u, q.v, q.up), q.high, 900, q.which, half);
}
void washing(Stage& s) {                                   // Mondays above all, and never in the rain
    static std::vector<yearplace::Rope> line;
    if (line.empty()) for (const char* n : {"Tallow Lane", "Pudding Lane", "Oystergate", "Bell Yard", "Candlewick Lane", "Paternoster Lane", "Saddler's Row", "Needle Alley"}) for (const auto& r : yearplace::across(n, 7, 1950, 9)) line.push_back(r);
    if (!s.b) return;
    static std::vector<yearplace::Rope> active;
    active.clear();
    if (s.rain > .08f || s.snow > .05f || s.fog > .5f || !s.between(8.f, 19.5f)) {
        city::playground::clotheslines(active);
        return;
    }
    int n = 0;
    for (const auto& r : line) {
        ++n;
        if (s.far_(r.a.x / B, r.a.z / B) > 60 || roll(uint32_t(n) * 77u + uint32_t(s.day)) > (s.week == 0 ? .95f : s.week == 6 ? .12f : .5f)) continue;
        active.push_back(r);
        rope(s, r.a, r.b, 130, 0xE0DCD0, 485, [](int, V3, float) {}, 4);
    }
    city::playground::clotheslines(active);
}
void lamp_haze(Stage& s) {                                 // what the lamps make of fog
    const float lit = (std::max)(s.lamps, ease((s.fog - .3f) / .3f)), day = 1 - s.night;      // they come on by themselves when it is that thick
    if (s.b || s.fog < .12f || lit < .1f) return;
    int n = 0;
    for (const auto& p : yearplace::posts()) {
        const float d = std::hypot(p.x - s.ex, p.z - s.ez);
        if (d > 46 * B || ++n > 90) continue;
        // Seafront lamp halos are already in the relay-controlled city pass.
        if (p.x >= 321 * B && p.x < 344 * B && p.z > B && p.z < 109 * B) continue;
        const uint32_t rgb = p.kind >= 2 ? 0xFFD8A0 : 0xFFA040;
        const Mat m = face(p.yaw);
        const auto emit = [&](V3 head) {
            s.light(head, 1900, rgb, (.30f - .10f * day) * s.fog * lit, 90000);
            s.light(head, 480, rgb, (.25f + 1.1f * day) * s.fog * lit, 90000);
        };
        if (p.kind == 0) emit(V3{p.x, p.y, p.z} + m.turn({0, 3826, 740}));
        else if (p.kind == 1) { emit(V3{p.x, p.y, p.z} + m.turn({0, 4196, -850})); emit(V3{p.x, p.y, p.z} + m.turn({0, 4196, 850})); }
        else emit({p.x, p.y + (p.kind == 2 ? 1960.f : 1708.f), p.z});
    }
}
void harbour_lights(Stage& s) {                            // breakwater lighthouse revolving optic + port/starboard harbour beacons
    const float on = (std::max)(s.lamps, ease((s.fog - .35f) / .3f));
    if (s.b) {
        // Heritage quayside & curved stone breakwater lamp posts + port/starboard entrance beacons (matching fit_s_night.py)
        const struct { float u, v, h; uint32_t rgb; bool beacon; } posts[] = {
            {408.8f, 181.5f, 1950.f, 0xFF2818, true},
            {333.5f, 241.5f, 1750.f, 0x20FF68, true},
            {306.0f, 236.5f, 1750.f, 0xFFB860, false}, {313.5f, 238.5f, 1750.f, 0xFFB860, false},
            {320.5f, 240.5f, 1750.f, 0xFFB860, false}, {327.0f, 242.5f, 1750.f, 0xFFB860, false},
            {358.1f, 151.3f, 1750.f, 0xFFB860, false}, {371.0f, 153.5f, 1750.f, 0xFFB860, false},
            {383.1f, 158.7f, 1750.f, 0xFFB860, false}, {394.4f, 167.0f, 1750.f, 0xFFB860, false},
            {402.5f, 176.2f, 1750.f, 0xFFB860, false},
        };
        for (const auto& q : posts) if (s.far_(q.u, q.v) < 240) {
            const V3 g = s.at(q.u, q.v);
            const V3 foot = {g.x, (std::max)(g.y, 0.f), g.z};
            const V3 top = {foot.x, foot.y + q.h, foot.z};
            s.pole(foot, top - V3{0, 60.f, 0}, q.beacon ? 24.f : 32.f, 0x22262A);
            if (!q.beacon) s.add(BALL, top + V3{0, 65.f, 0}, scale(95.f, 28.f, 95.f), 0x1E2226);
            if (Item* b = s.add(BULB, top, scale(q.beacon ? 3.2f : 3.6f), q.rgb)) { b->glow = (q.beacon ? 5.5f : 4.2f) * on; b->reach = 360000; }
        }
        return;
    }
    if (on < .05f) return;
    // One flash every eight seconds, in step with the depth-tested cone.
    if (s.far_(406.77f, 181.51f) < 380) {
        const V3 L{406.774f * B, 22.7f * 434.f, 181.508f * B};
        const float ang = float(std::fmod(s.t, 3600.)) * (kPi * .25f);
        const float bx = std::sin(ang), bz = std::cos(ang);
        const float ex = s.ex - L.x, ez = s.ez - L.z, el = (std::max)(1.f, std::hypot(ex, ez));
        const float align = (std::max)(0.f, (ex * bx + ez * bz) / el);
        const float flash = std::pow(align, 28.f);
        // Core lantern flash + soft mist halo
        s.light(L, 520.f + 560.f * flash, 0xFFF5D8, (.95f + 2.8f * flash) * on, 900000);
        s.light(L, 2600.f, 0xFFE8B0, (.22f + .38f * flash + .45f * s.fog) * on, 900000);
        // Air, sea and masonry share the one axis in city_front_lights.h
        // and home_ocean_glsl.h. The light here is just the revolving optic.
    }
    // Flashing navigation beacons (port red on breakwater roundhead, starboard green on harbour-mouth quay)
    const float pulse_r = .35f + .65f * ease(std::sin(float(s.t) * 2.1f) * 2.5f + .5f);
    const float pulse_g = .35f + .65f * ease(std::sin(float(s.t) * 2.1f + 1.8f) * 2.5f + .5f);
    if (s.far_(408.8f, 181.5f) < 280) s.light({408.8f * B, 1960.f, 181.5f * B}, 750.f, 0xFF2818, 1.85f * pulse_r * on, 500000);
    if (s.far_(333.5f, 241.5f) < 220) s.light({333.5f * B, 1760.f, 241.5f * B}, 620.f, 0x20FF68, 1.65f * pulse_g * on, 400000);
}
void shop_clocks(Stage& s) {                               // JOY keep. The town clock already accounts for summer time.
    static const struct { const char* street; int n; } where[] = {{"High Street", 3}, {"High Street", 11}, {"Cheap Street", 5}, {"Cheap Street", 17}, {"Kingsway", 6}, {"Station Parade", 4}};
    const bool on_ = s.day == almanac::kSummerFrom, back = s.day == almanac::kSummerTo;
    int k = 0;
    for (const auto& w : where) {
        ++k;
        const auto* c = yearplace::shop_on(w.street, w.n);
        if (!c || s.far_(c->x / B, c->z / B) > 80) continue;
        const float yaw = c->yaw + kPi / 2, when = 8.6f + .55f * float(k);         // when the man with the steps gets there
        const V3 p = on_face(*c, 0, 1560, 420);
        const Mat m = face(yaw);
        if (s.b) {
            if (auto* dial = s.add(CLOCK_FACE, p, m, 0xFFFFFF, pic("dial", 256, 256, [](paint::Canvas& q) { paint::dial(q); })))
                dial->glow = .54f; // JOY keep
            s.pole(on_face(*c, 0, 1840, 0), p + V3{0, 280, 0}, 14, 0x2C3A36);
        }
        const float shown = s.hour + city::playground::clock_offset(); // JOY keep
        if (!s.b) for (int side : {0, 1}) {
            const Mat f = m * ry(kPi * float(side)) * move({0, 0, 49});
            s.add(HAND, p, f * rz(-shown / 12 * 2 * kPi) * scale(150, 96, 30));
            s.add(HAND, p, f * move({0, 0, 3}) * rz(-std::floor(shown * 60 + .0001f) * kPi / 30) * scale(100, 150, 30)); // JOY keep
        }
        if ((on_ || back) && s.hour > when - .4f && s.hour < when + .12f) {
            const V3 q = on_face(*c, 0, 0, 640);
            const V3 foot{q.x, yearplace::floor(q.x, q.z), q.z};
            if (s.b) { s.add(LADDER, foot, m, 0xFFFFFF); s.soft(foot, 420, 520, yaw); }
            s.person("man", 900 + uint32_t(k), foot + V3{0, 820, 0} + out_of(c->yaw) * 60, folk_yaw(c->yaw) + kPi, city::ActWork);
        }
    }
}

// ================================================================================== January and February
void sledges(Stage& s) {                                   // on the castle's hill
    if (s.far_(168, 306) > 90) return;
    // JOY winter. The children watch from the grass along the bank.
    if (!s.between(8.5f,16.3f)) return;
    s.person("girl",40,s.at(167.22f,309.81f),-.63f,city::ActPoint);
    s.person("boy",41,s.at(166.81f,309.77f),-.63f,city::ActClap);
    s.crowd(9, 171, 300, 4, 168, 312, 5, [&](int i, V3 p, float yaw) { s.person(i % 3 ? "woman" : "man", 60 + uint32_t(i), p, yaw, i % 2 ? city::ActTalk : city::ActStand); });
    s.noise("child_call", s.at(168, 304), 2.2f, 1, 11); s.noise("laugh", s.at(168, 302), 5, 1, 12);
}
void trees_out(Stage& s) {
    if (!s.b) return;
    int n = 0;
    for (const auto& c : yearplace::doors()) {
        if (std::hypot(c.x - s.ex, c.z - s.ez) > 70 * B || c.seed % 6) continue;
        if (++n > 60) break;
        const V3 q = on_face(c, 420 + 60 * roll(c.seed), 0, 260), p{q.x, yearplace::floor(q.x, q.z) + 60, q.z};
        s.add(FIR_OUT, p, ry(6 * roll(c.seed + 1)) * rz(kPi / 2 - .18f) * scale(.8f + .5f * roll(c.seed + 2)), c.seed % 5 ? 0xC8D0B8 : 0xD8B890);
    }
}
void queue_at(Stage& s, const yearplace::Cell& c, int n, uint32_t seed, const char* const* kinds, int nk, float side = 1, float start_off = 260.f) {      // along the wall from a shop's door
    for (int i = 0; i < n; ++i) {
        const V3 q = on_face(c, side * (start_off + 270.f * float(i) + 50 * roll(seed + uint32_t(i))), 0, 420 + 50 * roll(seed * 3 + uint32_t(i)));
        if (yearplace::built(q.x, q.z)) break;
        const char* kind = kinds[size_t(i) % size_t(nk)];
        const bool child = !std::strcmp(kind, "boy") || !std::strcmp(kind, "girl") || !std::strcmp(kind, "schoolboy") || !std::strcmp(kind, "schoolgirl");
        const int a = int(mix(seed + uint32_t(i) * 17u) % 9);
        const city::Act act = child
            ? (a < 2 ? city::ActTalk : a < 4 ? city::ActLookRound : a == 4 ? city::ActListen : city::ActWait)
            : (a < 2 ? city::ActTalk : a == 2 ? city::ActSmoke : a == 3 ? city::ActRead : city::ActWait);
        s.person(kind, seed + uint32_t(i), {q.x, yearplace::floor(q.x, q.z), q.z}, folk_yaw(c.yaw) + (side > 0 ? kPi / 2 : -kPi / 2) + .4f * (roll(seed + 9u * uint32_t(i)) - .5f),
            act, s.rain > .12f && i % 3 ? city::PersonUmbrella : 0);
    }
}
const char* const kAnybody[] = {"woman", "man", "oldwoman", "youngman", "officewoman", "man", "youngwoman", "oldman"};
const char* const kMothers[] = {"woman", "girl", "woman", "boy", "youngwoman", "man", "boy", "teengirl"};
void the_draw(Stage& s) {
    const auto* c = yearplace::named(yearplace::TOBACCONIST, 193, 326);
    if (!c || s.far_(c->x / B, c->z / B) > 80) return;
    if (s.b) { on_wall(s, *c, -420, 760, 620, 420, 4, L"*TWICE|*A WEEK|now Weds too"); a_board(s, s.at(on_face(*c, -520, 0, 620).x / B, on_face(*c, -520, 0, 620).z / B), c->yaw, 4, L"*THE DRAW|TONIGHT|_draw closes 7.30|*GO ON"); }
    if (s.between(16.5f, 19.5f)) queue_at(s, *c, 17, 500, kAnybody, 8);
}
const yearplace::Cell* chinese() { return yearplace::named(yearplace::CHINESE, 204, 304); }
void year_of_the_ox(Stage& s) {                            // Mrs Lau's end of the High Street
    const auto* c = chinese();
    if (!c || s.far_(c->x / B, c->z / B) > 110) return;
    static std::vector<yearplace::Rope> r;
    if (r.empty() && c->street >= 0) for (const auto& q : yearplace::across(city::kStreet[c->street].name, 5, 2300)) if (std::hypot(q.a.x - c->x, q.a.z - c->z) < 16 * B) r.push_back(q);
    const bool lit = s.lamps > .2f;
    for (const auto& q : r) rope(s, q.a, q.b, 260, 0x3A1814, 520, [&](int i, V3 p, float) {
        if (!s.b) return;
        if (Item* k = s.add(BALL, p - V3{0, 150, 0}, scale(105, 92, 105), 0xC81E1A)) { k->glow = 0; k->move = yeargl::SWING; k->loose = .6f; }
        s.pole(p, p - V3{0, 60, 0}, 5, 0xD8AE4A);
        if (Item* k = s.add(PENNANT, p - V3{0, 240, 0}, scale(40, 120, 40), 0xE8B82A)) { k->move = yeargl::HANG; k->seed = float(i); }
        if (lit) s.light(p - V3{0, 150, 0}, 420, 0xFF4830, .55f);
    });
    if (s.b) on_wall(s, *c, 0, 900, 420, 420, 6, L"*1997|YEAR|OF THE OX|_closed till Monday");
}
void pancakes(Stage& s) {                                  // Shrove Tuesday, noon: down the High Street and back, over the cobbles
    constexpr float kFrom = 2.5f, kRun = 22;        // from the bridge to the market
    static V3 way[2] = {};                                   // the middle of the street, where it starts and where they turn
    static bool there = false;
    if (!there) { float u, v, du, dv; if (!yearplace::along("High Street", kFrom, u, v, du, dv)) return; way[0] = s.at(u, v); if (!yearplace::along("High Street", kFrom + kRun, u, v, du, dv)) return; way[1] = s.at(u, v); there = true; }
    if (std::hypot(way[0].x - s.ex, way[0].z - s.ez) > 110 * B || !s.between(10.f, 14.f)) return;
    const auto on_ = [&](float d, float side, float* yaw) {    // so many blocks on from the line
        float u = 0, v = 0, du = 1, dv = 0;
        yearplace::along("High Street", kFrom + d, u, v, du, dv);
        if (yaw) *yaw = std::atan2(du, dv);
        return s.at(u - dv * side, v + du * side);
    };
    if (s.b) {
        const V3 a = on_(-1, -2.3f, nullptr), c = on_(-1, 2.3f, nullptr);
        for (const V3& p : {a, c}) s.pole(p, p + V3{0, 1500, 0}, 16, 0xE8E6DE);
        for (int side : {0, 1}) if (Item* q = s.add(CLOTH_, lerp(a, c, .5f) + V3{0, 1480, 0} + face(yaw_of(side ? a - c : c - a)).turn({0, 0, 9}), face(yaw_of(side ? a - c : c - a)) * scale(length(c - a), 420, 300), 0xFFFFFF, bill(6, L"*PANCAKE RACE|_ladies' heat, then anybody", 512, 160))) { q->move = yeargl::HANG; q->loose = .2f; }
        for (int i = 0; i < 8; ++i) for (float side : {-2.3f, 2.3f}) s.add(CONE, on_(3.f * float(i), side, nullptr));
    }
    for (int i = 0; i < 9; ++i) {                            // there and back, dropping them
        const float lap = std::fmod(float(std::fmod(s.t, 3600.)) * (1.15f + .10f * roll(uint32_t(i))) + 3.1f * float(i), 2 * kRun), q = lap < kRun ? lap : 2 * kRun - lap;
        float yaw = 0;
        const V3 p = on_(q, -1.4f + .35f * float(i), &yaw);
        if (lap >= kRun) yaw += kPi;
        s.person(i % 4 == 3 ? "man" : i % 4 == 1 ? "oldwoman" : "woman", 700 + uint32_t(i), p, yaw, city::ActRun, 0, lap * B / M_);
        if (s.b) continue;
        const float toss = std::fabs(std::sin(float(s.t) * 2.1f + float(i)));
        const V3 f{std::sin(yaw), 0, std::cos(yaw)}, r{std::cos(yaw), 0, -std::sin(yaw)}, h = p + r * 95.f + f * 150.f + V3{0, 430, 0};
        s.pole(h - f * 60.f, h + f * 60.f, 8, 0x1C1E20);
        s.add(BALL, h + f * 110.f + V3{0, 4, 0}, scale(70, 6, 70), 0x1C1E20);
        s.add(BALL, h + f * 110.f + V3{0, 20 + 420 * toss, 0}, rx(toss * 6) * scale(58, 5, 58), 0xE8C878);
    }
    for (int i = 0; i < 44 && !s.b; ++i) {                     // along both sides, shouting for somebody
        const float side = i & 1 ? 2.9f : -2.9f;
        float yaw = 0;
        const V3 p = on_(.5f * float(i), side + .4f * roll(uint32_t(i)), &yaw);
        if (yearplace::built(p.x, p.z)) continue;
        s.person(kMothers[i % 8], 730 + uint32_t(i), p, yaw + (side > 0 ? 1.f : -1.f) * kPi / 2, i % 5 == 0 ? city::ActPoint : i % 3 ? city::ActLaugh : city::ActTalk);
    }
    const V3 m = on_(kRun * .4f, 0, nullptr);
    s.noise("laugh", m, 1.6f, 1.2f, 21); s.noise("shout", m, 4, 1, 22);
}
void from_the_sea(Stage& s) {                              // small plastic creatures, and somebody who sorts them
    if (s.far_(340, 60) > 90) return;
    if (s.b) for (int i = 0; i < 130; ++i) {
        const float v = 34 + 52 * roll(uint32_t(i) * 3), u = 334 + (v - 20) * .058f + 1.6f * roll(uint32_t(i) * 3 + 1);
        const V3 p = s.at(u, v);
        if (p.y < -2000) continue;
        static const uint32_t ink[] = {0x2E9A4A, 0xD8402C, 0xE8B82A, 0x3078D0, 0xE87A2A, 0x7A4AA0};
        const Mat m = ry(6 * roll(uint32_t(i) * 5)) * scale(1.4f);
        switch (i % 3) {
        case 0: s.add(BALL, p + V3{0, 12, 0}, m * scale(13, 10, 17), ink[i % 6]); for (int k = 0; k < 4; ++k) s.pole(p + V3{0, 8, 0}, p + m.turn({std::cos(k * 1.57f) * 34, 4, std::sin(k * 1.57f) * 34}), 4, ink[i % 6]); break;      // an octopus of a sort
        case 1: s.add(BOX, p + V3{0, 6, 0}, m * scale(22, 5, 44), ink[i % 6]); break;                              // a flipper
        default: s.add(BALL, p + V3{0, 10, 0}, m * scale(9, 9, 28), ink[i % 6]); break;
        }
    }
    if (!s.between(7.f, 17.f) || s.rain > .5f) return;
    s.person("girl", 811, s.at(337.3f, 61), 2.1f, city::ActStand); s.person("woman", 812, s.at(335.4f, 60.2f), 1.5f, city::ActWait);
    s.noise("gull_long", s.at(341, 63), 9, 1, 24);
}
const yearplace::Cell* florist() { return yearplace::named(yearplace::FLORIST, 262, 275); }
void flowers(Stage& s, uint32_t rgb, int buckets, const wchar_t* text, int style = 2) {
    const auto* c = florist();
    if (!c || !s.b || s.far_(c->x / B, c->z / B) > 80 || !s.between(7.5f, 21.f)) return;
    for (int i = 0; i < buckets; ++i) {
        const V3 q = on_face(*c, -900 + 185.f * float(i % 10), 0, 230 + 190.f * float(i / 10)), p{q.x, yearplace::floor(q.x, q.z), q.z};
        s.add(BUCKET, p, ry(float(i)) * scale(.95f + .2f * roll(uint32_t(i))), i % 4 == 3 ? 0xF0EAD8 : rgb);
        s.soft(p, 260, 260);
    }
    const V3 q = on_face(*c, 1120, 0, 420);
    a_board(s, {q.x, yearplace::floor(q.x, q.z), q.z}, c->yaw, style, text);
}
void valentine(Stage& s) {
    flowers(s, 0xC01E28, 20, L"*ROSES|1.50 each|_yes they were|_a pound yesterday");
    const auto* c = florist();
    if (c && s.far_(c->x / B, c->z / B) < 70 && s.between(16.5f, 19.5f)) { static const char* const men[] = {"officeman", "youngman", "man", "oldman", "docker"}; queue_at(s, *c, 13, 850, men, 5); }
}
void mothers(Stage& s) { flowers(s, 0xE8C82A, 20, L"*DAFFS|80p a bunch|MOTHERING|SUNDAY|_she likes daffs"); }

// ================================================================================== March and April
void bath_man(Stage& s) {
    const V3 p = s.at(204.2f, 318);
    if (s.far_(204.2f, 318) > 90 || !s.between(9.f, 17.f)) return;
    if (s.b) {
        s.add(BATH, p, ry(kPi / 2)); s.soft(p, 460, 800);
        a_board(s, p + V3{-150, 0, -620}, 0, 2, L"*IN CUSTARD|since 9|for the hospice|*HE FEELS IT");
        s.add(BUCKET, p + V3{380, 0, -330}, scale(.8f), 0xD8AE4A);
    }
    s.person("man", 870, p + V3{0, -20, 60}, kPi, city::ActSit);
    s.crowd(9, 204.2f, 315.8f, 2.4f, 204.2f, 318, 87, [&](int i, V3 q, float yaw) { s.person(kMothers[i % 8], 872 + uint32_t(i), q, yaw, i % 2 ? city::ActLaugh : city::ActTalk); });
    s.noise("laugh", p, 5, 1, 31);
}
void posters(Stage& s) {                                   // in one window in nine, from the day it was called; the morning after, some are still there
    if (!s.b) return;
    const bool over = s.day > on(5, 1);
    int n = 0;
    for (const auto& c : yearplace::windows()) {
        if (std::hypot(c.x - s.ex, c.z - s.ez) > 44 * B) continue;
        const uint32_t k = mix(c.seed * 31u + 7u);
        if (k % 5 || (over && k % 2) || (s.day < on(3, 27) && k % 15) || ++n > 700) continue;
        const int party = c.seed % 11 == 0 ? 4 : c.seed % 7 == 0 ? 3 : int((uint32_t(c.street + 1) * 5u + (k >> 9) % 4) % 3);        // streets lean one way
        const bool ground = c.module == 14 || c.module == 15;
        const float up = ground ? 985.f : 845.f, w = ground ? 262.f : 236.f;
        s.add(SHEET, on_face(c, (k >> 4 & 1 ? 1.f : -1.f) * (ground ? 128.f : 118.f), up, -34), face(c.yaw) * rz(.05f * (roll(k) - .5f)) * scale(w, w * 1.38f, 1), 0xFFFFFF,
            pic("vote" + std::to_string(party), 288, 400, [=](paint::Canvas& q) { paint::election(q, party); }));
    }
    if (over) return;
    n = 0;
    for (const auto& p : yearplace::posts()) {               // and wired to the lamp posts, one over the other
        const uint32_t k = mix(uint32_t(p.x) * 7u + uint32_t(p.z));
        if (std::hypot(p.x - s.ex, p.z - s.ez) > 70 * B || k % 3 || p.kind == 3 || (s.day < on(4, 4) && k % 12) || ++n > 120) continue;
        const Mat m = face(p.yaw + (k >> 6 & 1 ? kPi / 2 : 0.f));
        for (int i = 0; i < 1 + int(k >> 8 & 1); ++i) {
            const int party = int((k >> 10) + uint32_t(i) * 2u) % 5;
            s.add(TWO, V3{p.x, p.y + 1120 + 360.f * float(i), p.z} + m.turn({0, 0, 46}), m * scale(255, 340, 14), 0xFFFFFF, pic("vote" + std::to_string(party), 288, 400, [=](paint::Canvas& q) { paint::election(q, party); }));
        }
    }
}
V3 comet_way(const Stage& s) {                             // along the ground, towards it
    const double jd = almanac::julian(s.day, s.hour);
    const auto a = almanac::look(almanac::comet(jd).at, jd);
    return {float(std::sin(a.az)), float(a.el), float(std::cos(a.az))};
}
void look_up(Stage& s) {                                   // the comet's evenings: at every open place somebody stands still
    const double jd = almanac::julian(s.day, s.hour);
    const V3 way = comet_way(s);
    if (s.night < .45f || way.y < .05f || s.rain > .05f || s.fog > .2f || almanac::comet_magnitude(jd) > 1. || (s.hour > 23.5f || s.hour < 12)) return;
    const float yaw = std::atan2(way.x, way.z);
    static const struct { float u, v; int n; bool scope; } where[] = {{192.6f, 234.3f, 12, true}, {300, 384, 12, true}, {92, 262, 9, false}, {343, 181.5f, 8, false}, {266, 334, 11, true}, {199, 236.2f, 6, false}, {329, 88, 7, false}, {150, 215.5f, 5, false}};
    int k = 0;
    for (const auto& w : where) {
        ++k;
        if (s.far_(w.u, w.v) > 80) continue;
        const V3 p = s.at(w.u, w.v);
        if (w.scope) {
            if (s.b) { s.add(TELESCOPE, p, ry(-yaw)); s.soft(p, 420, 420); a_board(s, p + V3{900, 0, 200}, .3f, 2, L"*COMET|free look|_K'mere Astronomical Soc.|_Do NOT move it"); }
            s.person("oldman", 880 + uint32_t(k), p + V3{std::sin(yaw), 0, std::cos(yaw)} * -330.f, yaw, city::ActStand);
        }
        s.crowd(w.n, w.u, w.v, 3.4f, w.u + way.x * 100, w.v + way.z * 100, uint32_t(k) * 71u, [&](int i, V3 q, float) {
            s.person(i % 5 == 2 ? "boy" : i % 5 == 4 ? "girl" : kAnybody[i % 8], 890 + uint32_t(k * 20 + i), q, yaw + .3f * (roll(uint32_t(i + k * 9)) - .5f), i % 6 == 5 ? city::ActPoint : city::ActLookUp);
        });
    }
}
// Cones and tape round a place, and a stretcher: city_watch.cpp says where.
void put_there(Stage& s) {
    Extra list[40];
    const int n = extras ? extras(list, 40) : 0;
    for (int i = 0; i < n; ++i) {
        const Extra& e = list[i];
        const V3 p{e.p[0], e.p[1], e.p[2]}, way{std::sin(e.yaw), 0, std::cos(e.yaw)};
        if (e.kind == 0) { s.add(CONE, p, ry(e.yaw)); s.pole(p + V3{0, 250, 0}, p + V3{0, 440, 0}, 7, 0x303030); }
        else if (e.kind == 1) {                             // blue and white by turns, a little slack, a little wind
            const int k = (std::max)(2, int(e.length / 190));
            for (int j = 0; j < k; ++j) {
                const float a = (float(j) + .5f) / float(k), sag = 60 * a * (1 - a) * 4 * (e.length / 2200), sway = 9 * std::sin(float(s.t) * 2.1f + float(j + i * 3) * .7f) * (.3f + s.wind);
                s.add(BOX, p + way * (e.length * a) + V3{0, 425 - sag + sway, 0}, ry(e.yaw) * scale(3, 32, e.length / float(k) * 1.01f), j & 1 ? 0xF4F4F0 : 0x1C3F9C);
            }
        } else if (e.kind == 3) { // BRAWL: the constable's truncheon and service pistol
            const V3 tip=p+way*125+V3{0,90,0};
            s.pole(p-way*25,tip,9,0x2A2424);
            s.pole(tip,tip+way*10,10,0x161717);
        } else if (e.kind == 4) {
            s.add(BOX,p+way*20+V3{0,26,0},ry(e.yaw)*scale(15,21,88),0x24292F);
            s.pole(p+V3{0,-21,0},p+V3{0,27,0},10,0x161A20);
        } else if (e.kind == 5) { // BRAWL
            const V3 bloom=p+way*36+V3{0,95,0};
            s.pole(p-way*20-V3{0,51,0},bloom,2,0x416636);
            s.add(BALL,p+way*26+V3{0,42,0},ry(e.yaw)*scale(9,5,24),0x557C40);
            s.add(BALL,bloom,scale(16,20,16),0x9D1835);
            s.add(BALL,bloom+V3{0,11,0},scale(18,9,18),0xDC3755);
        } else if (e.kind == 8) {                           // a carrier bag on its side
            s.add(BOX, p + V3{0, 62, 0}, ry(e.yaw) * scale(150, 110, 190), 0xE6E9EC);
            s.add(BOX, p + V3{0, 66, 0}, ry(e.yaw) * scale(152, 34, 120), 0x2E7D4F);
        } else if (e.kind == 9) s.add(BALL, p + V3{0, 17, 0}, scale(17), 0xF0861E);
        else if (e.kind == 10) { s.add(BOX, p + V3{0, 10, 0}, ry(e.yaw) * scale(48, 18, 82), 0x5B2B22); s.add(BOX, p + V3{0, 11, 0}, ry(e.yaw) * scale(50, 5, 84), 0xC9A24B); }
        else if (e.kind == 11) {                            // a guitar case, its lid up, and what people have thrown in
            s.add(BOX, p + V3{0, 24, 0}, ry(e.yaw) * scale(440, 44, 150), 0x1D1A18);
            s.add(BOX, p + V3{0, 47, 0}, ry(e.yaw) * scale(420, 4, 132), 0x7A1F2B);
            for (int j = 0; j < 7; ++j) s.add(BOX, p + V3{std::sin(float(j) * 2.4f) * 120, 51, std::cos(float(j) * 3.1f) * 40}, ry(float(j)) * scale(9, 2, 9), j & 1 ? 0xC98A3A : 0xC9CBD0);
        } else if (e.kind == 2) {
            const V3 side{std::cos(e.yaw), 0, -std::sin(e.yaw)};
            s.add(BOX, p + V3{0, 300, 0}, ry(e.yaw) * scale(230, 40, e.length), 0xE8E4D8);
            for (int j = -1; j < 2; j += 2) s.pole(p + side * (125.f * float(j)) - way * (e.length * .62f) + V3{0, 300, 0}, p + side * (125.f * float(j)) + way * (e.length * .62f) + V3{0, 300, 0}, 8, 0x8A8F94);
        }
    }
}
void eaten_moon(Stage& s) {                                // 24 March, before dawn: the night shift comes out to look
    if (!s.between(3.6f, 5.8f)) return;
    const double jd = almanac::julian(s.day, s.hour);
    const auto a = almanac::moon_sight(jd);
    for (const auto& w : {V3{203, 0, 262.5f}, V3{262, 0, 402}, V3{372, 0, 302}}) {
        s.crowd(4, w.x, w.z, 1.4f, w.x + float(std::sin(a.az)) * 50, w.z + float(std::cos(a.az)) * 50, uint32_t(w.x), [&](int i, V3 p, float yaw) { s.person(i % 2 ? "docker" : "police", 940 + uint32_t(i), p, yaw, i ? city::ActLookUp : city::ActSmoke); });
    }
}
const yearplace::Cell* purbright() { return yearplace::named(yearplace::RADIO, 210, 289); }
void in_the_window(Stage& s, const yearplace::Cell& c, int which, int sets, int people, uint32_t seed) {       // televisions in a shop, and who stops
    if (s.far_(c.x / B, c.z / B) > 70) return;
    if (!s.b) {
        static double done[8] = {-9, -9, -9, -9, -9, -9, -9, -9};
        const std::string name = "screen" + std::to_string(which);
        const int id = pic(name, 256, 192, [&](paint::Canvas& q) { paint::screen(q, which, float(s.t)); });
        if (id >= 0 && s.t - done[which & 7] > .12) {
            done[which & 7] = s.t;
            paint::Canvas q(256, 192);
            paint::screen(q, which, float(std::fmod(s.t, 1000.)));
            yeargl::repaint(id, 256, 192, q.rgba().data());
        }
        for (int i = 0; i < sets; ++i) if (Item* q = s.add(SHEET, on_face(c, -560 + 470.f * float(i % 3), 470 + 330.f * float(i / 3), -18), face(c.yaw) * scale(380, 285, 1), 0xFFFFFF, id)) { q->mesh = st.mesh[SHEET]; q->glow = 1; q->tint[0] = q->tint[1] = q->tint[2] = 2.2f; }
        s.light(on_face(c, 0, 620, 260), 1300, which == 1 ? 0xE09060 : which == 2 ? 0xE0D0C0 : 0x90A8E0, .20f + .08f * std::sin(float(s.t) * 5));
    }
    const V3 m = on_face(c, 0, 0, 900);
    s.crowd(people, m.x / B, m.z / B, 1.5f + .12f * float(people), c.x / B, c.z / B, seed, [&](int i, V3 p, float yaw) { s.person(kAnybody[i % 8], seed + uint32_t(i), p, yaw, i % 5 == 1 ? city::ActTalk : i % 5 == 3 ? city::ActPoint : city::ActStand, s.rain > .12f && i % 2 ? city::PersonUmbrella : 0); });
}
void channel_five(Stage& s) {
    if (s.day == on(3, 30) && s.between(17.5f, 19.f)) if (const auto* c = purbright()) in_the_window(s, *c, s.hour < 18 ? 3 : 2, 6, 24, 1000);
    if (!s.b) return;
    if (const auto* c = purbright(); c && s.far_(c->x / B, c->z / B) < 90) { const V3 q = on_face(*c, 1250, 0, 420); a_board(s, {q.x, yearplace::floor(q.x, q.z), q.z}, c->yaw, 1, s.day < on(3, 30) ? L"*TUNED|for channel FIVE|_10 pounds|_or cake" : L"*FIVE|is snow?|_Ask inside.|_It isn't meant|_to be snow"); }
}
void retuners(Stage& s) {                                  // January to March: a van, a ladder, a card through the door
    if (!s.b) return;
    int n = 0;
    for (const auto& c : yearplace::doors()) if (std::hypot(c.x - s.ex, c.z - s.ez) < 60 * B && mix(c.seed + uint32_t(s.day / 3) * 77u) % 14 == 0 && ++n < 40)
        on_wall(s, c, 60, 620, 96, 132, 1, L"*WE CALLED|to tune your|video.|*YOU WERE|OUT", -84);
}
void old_railway(Stage& s) {                               // the last night of March, and the first of April
    const V3 p = s.at(259.5f, 408.5f);
    if (s.far_(259.5f, 408.5f) > 100) return;
    const bool last = s.day == on(3, 31);
    if (last && s.between(22.4f, 24.f)) {
        if (s.b) { const V3 a = s.at(256, 408), c = s.at(263, 408); s.pole(a, a + V3{0, 1100, 0}, 14, 0xE8E6DE); s.pole(c, c + V3{0, 1100, 0}, 14, 0xE8E6DE); if (Item* q = s.add(CLOTH_, lerp(a, c, .5f) + V3{0, 1080, 0}, face(0) * scale(length(c - a), 700, 400), 0xFFFFFF, bill(7, L"*LAST TRAIN 23.55|_mind the gap where the railway was", 512, 60))) { q->move = yeargl::HANG; q->loose = .2f; } }
        s.crowd(36, 259.5f, 405, 6, 260, 418, 1040, [&](int i, V3 q, float yaw) { s.person(i % 4 == 0 ? "oldman" : i % 4 == 1 ? "docker" : kAnybody[i % 8], 1040 + uint32_t(i), q, yaw, i % 5 == 0 ? city::ActTalk : i % 5 == 3 ? city::ActSmoke : city::ActStand); });
        s.noise("horn_train", s.at(262, 425), 20, 1, 41); s.noise("tannoy", s.at(260, 418), 14, 1, 42);
    }
    if (!last && s.between(6.5f, 18.f)) {
        if (s.b) {
            s.add(LADDER, p, face(0)); s.soft(p, 420, 520);
            s.add(TWO, p + V3{520, 360, 260}, face(.15f) * rx(-.18f) * scale(900, 560, 16), 0xFFFFFF, bill(7, L"*KINGSMERE|*CENTRAL|_national railway", 512, 318));
            s.add(TWO, p + V3{-620, 360, 260}, face(-.2f) * rx(-.18f) * scale(900, 560, 16), 0xFFFFFF, bill(4, L"*Kingsmere!|_a new way of being late", 512, 318));
        }
        s.person("builder", 1080, p + V3{0, 0, -350}, 0, city::ActLookUp); s.person("builder", 1081, p + V3{330, 0, -430}, -.6f, city::ActTalk);
    }
}
void all_fools(Stage& s) {                                 // somebody has been up there again
    if (!s.b) return;
    s.add(CONE, s.at(266, 341, 5600), scale(1.5f)); s.add(CONE, s.at(198, 295, 1960), scale(1.1f));
    if (s.far_(337, 60) < 90) a_board(s, s.at(333.5f, 66), kPi / 2, 5, L"*WET PAINT|PLEASE DO NOT|TOUCH THE SEA");
    if (s.far_(200, 262) < 80) a_board(s, s.at(202.6f, 263.5f), .4f, 3, L"BRIDGE CLOSED|FOR IRONING");
}

// ================================================================================== May
void polling(Stage& s) {
    static const float where[][2] = {{224, 396}, {178, 115}, {72, 195}, {286, 36}};
    const bool open = s.between(6.8f, 22.f);
    for (const auto& w : where) {
        if (s.far_(w[0], w[1]) > 100) continue;
        const auto* c = yearplace::near_door(w[0], w[1]);
        if (!c) continue;
        if (s.b) {
            for (int side : {-1, 1}) { const V3 q = on_face(*c, 640.f * float(side), 0, 560); a_board(s, {q.x, yearplace::floor(q.x, q.z), q.z}, c->yaw, 5, L"*POLLING|*STATION|_7 am to 10 pm"); }
            on_wall(s, *c, 470, 900, 420, 560, 5, L"*POLLING|*STATION|_No dogs inside.|_No telling.", 14);
        }
        if (!open) continue;
        static const char* const voters[] = {"oldwoman", "officeman", "woman", "man", "oldman", "youngwoman", "docker", "teengirl"};
        queue_at(s, *c, s.hour > 17 && s.hour < 20 ? 14 : 5, 1100 + uint32_t(w[0]), voters, 8);
        const V3 q = on_face(*c, -330, 0, 430);
        s.person("police", 1190 + uint32_t(w[0]), {q.x, yearplace::floor(q.x, q.z), q.z}, folk_yaw(c->yaw), city::ActStand);
        const V3 d = on_face(*c, -420, 0, 900);
        s.person("dog", 1191, {d.x, yearplace::floor(d.x, d.z), d.z}, folk_yaw(c->yaw) + kPi, city::ActStand);
    }
}
void the_count(Stage& s) {                                 // the night of 1 May at the City Hall: boxes come in at a run
    const bool night = s.day == on(5, 1) ? s.hour > 21.7f : s.hour < 3.6f;
    if (!night || s.far_(275, 262) > 130) return;
    const float h = s.hour < 4 ? s.hour + 24 : s.hour;
    const V3 door = s.at(275, 264.5f), kerb = s.at(279, 252);
    if (s.b) {
        for (int i = 0; i < 5; ++i) s.add(BARRIER, s.at(268 + 2.5f * float(i), 257.5f), face(0));
        for (int i = 0; i < 3; ++i) { const V3 p = s.at(270 + 4.f * float(i), 265.4f, 900); s.light(p, 2600, 0xFFE8C0, .16f); }
    }
    if (h < 25.5f) for (int i = 0; i < 4; ++i) {
        const float q = std::fmod(float(std::fmod(s.t, 1000.)) + 6.f * float(i), 24.f), f = q / 7;
        if (f > 1) continue;
        const V3 p0 = lerp(kerb, door, f), p{p0.x, yearplace::floor(p0.x, p0.z), p0.z};
        const float yaw = toward(kerb, door);
        s.person(i % 2 ? "teenboy" : "youngwoman", 1210 + uint32_t(i), p, yaw, city::ActRun, 0, f * length(door - kerb) / M_);
        if (!s.b) s.add(BALLOT, p + V3{std::sin(yaw) * 130, 400, std::cos(yaw) * 130}, ry(-yaw), 0xFFFFFF, bill(5, L"*KINGSMERE|*EAST", 256, 220));
    }
    const bool told = h > 26.66f;
    s.crowd(46, 272, 255.5f, 7, 275, 270, 1230, [&](int i, V3 p, float yaw) { s.person(kAnybody[i % 8], 1230 + uint32_t(i), p, yaw, told && i % 3 ? (i % 2 ? city::ActLaugh : city::ActTalk) : i % 4 == 1 ? city::ActSmoke : i % 4 == 2 ? city::ActTalk : city::ActStand); }, true);
    if (told && h < 27.2f) { s.noise("roar", s.at(272, 262), 6, .5f, 51); s.noise("shout", s.at(272, 256), 1.2f, 1.2f, 52); }
}
void morning_after(Stage& s) {
    if (!s.b || s.far_(197, 300) > 90) return;
    if (const auto* c = yearplace::named(yearplace::TOBACCONIST, 193, 326)) { const V3 q = on_face(*c, 700, 0, 420); a_board(s, {q.x, yearplace::floor(q.x, q.z), q.z}, c->yaw, 5, L"KINGSMERE COURIER|*WELL!|*THAT'S|*THAT"); }
    if (const auto* c = yearplace::named(yearplace::COOP, 215, 300)) { const V3 q = on_face(*c, 700, 0, 420); a_board(s, {q.x, yearplace::floor(q.x, q.z), q.z}, c->yaw, 5, L"KINGSMERE COURIER|*SWAN|*SAVED"); }
}
void maypole_(Stage& s) {
    const float u = 295, v = 375;
    if (s.far_(u, v) > 120) return;
    const V3 p = s.at(u, v);
    if (s.b) {
        s.add(MAYPOLE, p); s.soft(p, 700, 700);
        for (int i = 0; i < 6; ++i) { const float a = float(i) * 1.047f; bunting(s, p + V3{0, 2300, 0}, s.at(u + 6 * std::cos(a), v + 6 * std::sin(a), 700), 200, 0); }
        a_board(s, s.at(291, 370), 0, 3, L"*MAY DAY|DANCING 2.00|_in mackintoshes");
    }
    if (!s.between(12.f, 17.f)) return;
    const float turn_ = float(std::fmod(s.t * .32, 6.2831853));
    for (int i = 0; i < 12; ++i) {
        const bool in = i % 2 == 0;
        const float a = (in ? turn_ : -turn_) + float(i) * 2 * kPi / 12, r = 1500 + 160 * std::sin(float(s.t) * 1.6f + (in ? 0.f : kPi));
        const V3 q0{p.x + std::cos(a) * r, 0, p.z + std::sin(a) * r}, q{q0.x, yearplace::floor(q0.x, q0.z), q0.z};
        const float yaw = std::atan2(in ? -std::sin(a) : std::sin(a), in ? std::cos(a) : -std::cos(a));
        s.person(in ? "schoolgirl" : "schoolboy", 1300 + uint32_t(i), q, yaw, city::ActWalk, 0, float(std::fmod(s.t, 5000.)) * 1.12f);
        if (!s.b) s.pole(p + V3{0, 2430, 0}, q + V3{0, 420, 0}, 7, kBright[i % 6]);
    }
    s.crowd(40, u + 3, v - 5, 4, u, v, 1320, [&](int i, V3 q, float yaw) { s.person(kMothers[i % 8], 1320 + uint32_t(i), q, yaw, i % 3 ? city::ActStand : city::ActTalk, s.rain > .05f && i % 2 ? city::PersonUmbrella : 0); });
    s.noise("child_call", p, 3, .8f, 61); s.noise("ices", s.at(306, 370), 40, 1, 62);
}
void one_each(Stage& s) {
    const auto* c = yearplace::named(yearplace::TOYS, 201, 320);
    if (!c || s.far_(c->x / B, c->z / B) > 90) return;
    if (s.b) { on_wall(s, *c, -300, 780, 700, 460, 4, L"*THEY'RE HERE|*ONE EACH|_please feed at 11 and 3"); const V3 q = on_face(*c, -700, 0, 430); a_board(s, {q.x, yearplace::floor(q.x, q.z), q.z}, c->yaw, 1, L"*NO MORE|till Thursday.|It is only|*AN EGG"); }
    if (s.between(6.5f, 11.f)) queue_at(s, *c, 34, 1400, kMothers, 8, 1.f, 1150.f);
}
void season_ends(Stage& s) {                               // Sunday 11 May: Weir Park, colours out all over the west of the town
    if (s.b) {
        int n = 0;
        for (const auto& c : yearplace::windows()) if (std::hypot(c.x - s.ex, c.z - s.ez) < 60 * B && c.x < 215 * B && mix(c.seed + 99) % 13 == 0 && ++n < 60)
            if (Item* q = s.add(CLOTH_, on_face(c, 0, c.module == 14 || c.module == 15 ? 415.f : 325.f, 60), face(c.yaw) * scale(520, 330, 300), 0xFFFFFF, pic("flag1", 320, 192, [](paint::Canvas& k) { paint::colours(k, 1); }))) { q->move = yeargl::HANG; q->loose = .5f; q->seed = float(n); }
        if (s.far_(50, 183) < 130) for (int i = 0; i < 5; ++i) {
            const V3 a = s.at(46, 172 + 5.f * float(i), 0), b = s.at(53, 172 + 5.f * float(i), 0);
            if (yearplace::road(a.x, a.z) || yearplace::road(b.x, b.z)) continue;
            s.pole(a, a + V3{0, 1850, 0}, 12, 0x3A3834); s.pole(b, b + V3{0, 1700, 0}, 12, 0x3A3834);
            bunting(s, a + V3{0, 1800, 0}, b + V3{0, 1650, 0}, 120, 1);
        }
    }
    if (s.far_(50, 183) > 130) return;
    if (s.between(13.2f, 15.1f) || s.between(16.7f, 17.8f)) {
        const bool in = s.hour < 16;
        for (int i = 0; i < 60; ++i) {
            const float q = std::fmod(float(std::fmod(s.t, 2000.)) * 1.3f + 1.7f * float(i), 60.f), u = 47.5f + (in ? 60 - q : q) * M_ / B * .9f, v = 178 + 9 * roll(uint32_t(i)) + u * .02f;
            const V3 p = s.at(u, v);
            if (yearplace::built(p.x, p.z)) continue;
            s.person(i % 6 == 0 ? "boy" : i % 6 == 3 ? "oldman" : i % 6 == 5 ? "youngwoman" : "youngman", 1450 + uint32_t(i), p, in ? -kPi / 2 : kPi / 2, i % 7 == 2 ? city::ActTalk : city::ActWalk, 0, q);
        }
        s.noise("shout", s.at(52, 183), 1.5f, 1, 71); s.noise("horn_car", s.at(60, 190), 5, 1, 72);
    }
}
// The river from Mill Bridge to Victoria Bridge, middle of the stream: 0..1.
V3 stream(float f, float side) {
    static const float p[][2] = {{118, 231}, {136, 236}, {156, 240}, {178, 246}, {201, 248}, {222, 243}, {244, 235}, {268, 226}, {296, 215}, {330, 206}, {372, 205}};
    const float x = f * 9.999f;
    const int i = (std::min)(9, int(x));
    const float g = x - float(i), dx = p[i + 1][0] - p[i][0], dz = p[i + 1][1] - p[i][1], l = std::hypot(dx, dz);
    return {(p[i][0] + dx * g - dz / l * side) * B, tide::water(0,p[i][1]+dz*g+dx/l*side) + 26, (p[i][1] + dz * g + dx / l * side) * B};
}
void ducks(Stage& s) {                                     // Spring Bank Holiday, two o'clock: a thousand of them, and one is Mrs Pell's
    if (s.far_(201, 248) > 190) return;
    const float f = (s.hour - 14) / 1.35f;
    if (s.b && s.far_(201, 248) < 110) {
        for (int i = 0; i < 3; ++i) bunting(s, s.at(199.2f, 236.5f + 8.f * float(i), 900), s.at(200.2f, 244.5f + 8.f * float(i), 900), 160, 0);
        a_board(s, s.at(202.2f, 262.8f), .2f, 6, L"*DUCK RACE|2.00|1,000 ducks|one winner|_no swans");
    }
    if (!s.b && f > 0 && f < 1.25f) {
        const float now = float(s.t);
        for (int i = 0; i < 1000; ++i) {
            const float r = roll(uint32_t(i) * 3u), q = f * (.86f + .20f * r) - .02f * roll(uint32_t(i) * 3u + 1) + .004f * std::sin(now * .4f + float(i));
            if (q < 0 || q > .98f) continue;
            const float side = 6.5f * (roll(uint32_t(i) * 3u + 2) - .5f) * (.35f + 1.2f * ease(q * 3)) + .5f * std::sin(now * .23f + float(i) * 1.7f);
            const V3 p = stream(q, side);
            if (std::hypot(p.x - s.ex, p.z - s.ez) > 130 * B) continue;
            s.add(DUCK, p + V3{0, 14 * std::sin(now * 1.9f + float(i)), 0}, ry(now * .3f * (r - .5f) + float(i)) * rz(.14f * std::sin(now * 1.7f + float(i) * 2)) * scale(2.1f));
        }
    }
    if (!s.between(12.8f, 15.8f)) return;
    for (int i = 0; i < 46; ++i) {                           // along both rails of the old bridge
        const bool east = i & 1;
        const float v = 239 + 18.f * float(i / 2) / 23 + .3f * roll(uint32_t(i)), u = 200 + (v - 234) / 30 * 3 + (east ? 1.75f : -1.75f);
        s.person(kMothers[i % 8], 1520 + uint32_t(i), s.at(u, v), east ? kPi / 2 : -kPi / 2, i % 6 == 3 ? city::ActPoint : i % 6 == 5 ? city::ActLaugh : city::ActRail);
    }
    s.crowd(40, 192, 261.5f, 5, 196, 248, 1580, [&](int i, V3 p, float yaw) { s.person(kMothers[i % 8], 1580 + uint32_t(i), p, yaw, i % 4 ? city::ActStand : city::ActPoint); });
    s.noise("child_call", s.at(200, 250), 1.1f, 1, 81); s.noise("laugh", s.at(200, 246), 2.4f, 1, 82); s.noise("shout", s.at(201, 254), 4, 1, 83);
}

// ================================================================================== June and July
void bank(Stage& s) {
    const auto* c = yearplace::named(yearplace::SAVINGS_BANK, 257, 286);
    if (!c || s.far_(c->x / B, c->z / B) > 80) return;
    if (s.b) { on_wall(s, *c, 0, 760, 760, 460, 7, L"*WE ARE|*A BANK|_since midnight. Nothing else has changed."); a_board(s, s.at(on_face(*c, -900, 0, 430).x / B, on_face(*c, -900, 0, 430).z / B), c->yaw, 0, L"*SHARES|have you had|your letter?|_No, we haven't|_had it either"); }
    if (s.between(8.6f, 12.5f)) queue_at(s, *c, 22, 1650, kAnybody, 8);
}
void exams(Stage& s) {
    static const float where[][2] = {{224, 396}, {178, 115}, {72, 195}};
    for (const auto& w : where) {
        const auto* c = yearplace::near_door(w[0], w[1]);
        if (!c || s.far_(w[0], w[1]) > 90) continue;
        const V3 g = on_face(*c, 0, 0, 800);
        if (s.b) { for (int side : {-1, 1}) { const V3 q = on_face(*c, 560.f * float(side), 0, 480); a_board(s, {q.x, yearplace::floor(q.x, q.z), q.z}, c->yaw, 3, L"*QUIET|*PLEASE|EXAMINATIONS|_that means you"); } }
        if (s.week < 5 && (s.between(8.3f, 9.1f) || s.between(11.9f, 13.4f) || s.between(15.3f, 16.4f)))
            s.crowd(14, g.x / B, g.z / B, 2.6f, c->x / B, c->z / B, 1700 + uint32_t(w[0]), [&](int i, V3 p, float yaw) { s.person(i % 2 ? "teengirl" : "teenboy", 1700 + uint32_t(w[0]) + uint32_t(i), p, yaw + float(i % 3) * 2, i % 4 == 0 ? city::ActTalk : i % 4 == 1 ? city::ActListen : city::ActRead, s.rain > .12f && i % 3 == 0 ? city::PersonUmbrella : 0); });
    }
}
void fair(Stage& s) {                                      // four days in Queen's Park, all of them wet
    const float u = 296, v = 377;
    if (s.far_(u, v) > 170) return;
    const bool open = s.between(12.f, 22.6f), lit = s.lamps > .15f || s.rain > .3f;
    const V3 mid = s.at(u, v);
    const float turn_ = open ? float(std::fmod(s.t * .62, 6.2831853)) : 0;
    if (s.b) {
        s.add(RIDE_POST, mid)->reach = 260000; s.soft(mid, 5200, 5200, 0, .3f);
        static const wchar_t* const text[] = {L"*HOOK A DUCK|_a prize every time, within reason", L"*COCONUTS|_genuine", L"*GOLDFISH|_ask about the goldfish", L"*TEAS|*HOT|_hotter than July", L"*MADAME ZOLA|_knew you were coming"};
        for (int i = 0; i < 5; ++i) {
            const float a = .5f + 1.26f * float(i), r = 6.0f;
            const V3 p = s.at(u + r * std::cos(a), v + r * std::sin(a));
            const float yaw = std::atan2(-std::cos(a), std::sin(a));
            s.add(BOOTH, p, face(yaw)); s.soft(p, 1700, 1300, yaw);
            if (Item* q = s.add(SHEET, p + face(yaw).turn({0, 1190, 410}), face(yaw) * rx(-.9f) * scale(1000, 230, 1), 0xFFFFFF, bill(6, text[i], 512, 120))) q->reach = 90000;
            for (int k = 0; k < 9 && i < 3; ++k) s.add(i == 0 ? DUCK : BALL, p + face(yaw).turn({-520 + 130.f * float(k), i == 0 ? 420.f : 640.f, i == 0 ? 330.f : -380.f}), i == 0 ? scale(1.3f) : scale(46), i == 1 ? 0x5A3E26 : i == 2 ? 0xE8803A : 0xFFFFFF);
        }
        for (int i = 0; i < 8; ++i) {                        // poles round the field, and bulbs from them to the ride
            const float a = 2 * kPi * float(i) / 8 + .2f;
            const V3 p = s.at(u + 8 * std::cos(a), v + 8 * std::sin(a)), n = s.at(u + 8 * std::cos(a + kPi / 4), v + 8 * std::sin(a + kPi / 4));
            s.pole(p, p + V3{0, 1900, 0}, 20, 0x8A8478);
            bulbs(s, p + V3{0, 1880, 0}, n + V3{0, 1880, 0}, 260, 210, open && lit);
        }
        for (int i = 0; i < 9; ++i) { const float a = float(i) * 2.4f, r = 3.4f + 4 * roll(uint32_t(i) * 9); const V3 p = s.at(u + r * std::cos(a), v + r * std::sin(a), 4); if (Item* q = s.add(BALL, p, scale(500 + 500 * roll(uint32_t(i)), 1.5f, 420 + 300 * roll(uint32_t(i) + 5)), 0x3A3A34)) q->tint[3] = 1; }
        a_board(s, s.at(291, 368), .2f, 6, L"*FUN FAIR|THUR - SUN|_rain included|_in the price");
        s.solid.push_back({mid.x, mid.z, 2350, mid.y});
    } else {
        s.add(RIDE_TOP, mid, ry(turn_))->reach = 260000;
        const float fly = open ? .62f : .06f;
        for (int i = 0; i < 16; ++i) {
            const float a = -turn_ + 2 * kPi * float(i) / 16;
            const V3 p{mid.x + std::cos(a) * 1440, mid.y + 2540, mid.z + std::sin(a) * 1440};
            s.add(RIDE_SEAT, p, ry(-a - kPi / 2) * rx(-(fly + .05f * std::sin(float(s.t) * 1.3f + float(i)))), kBright[i % 6]);
            if (open && lit) s.light({mid.x + std::cos(a) * 1530, mid.y + 2610, mid.z + std::sin(a) * 1530}, 170, 0xFFE0A0, 1.f, 300000);
            if (open && i % 3 != 1) {
                const V3 q = p + V3{std::cos(a), 0, std::sin(a)} * (1560 * std::sin(fly)) - V3{0, 1560 * std::cos(fly) + 250, 0};
                s.person(i % 2 ? "teengirl" : i % 4 ? "teenboy" : "girl", 1800 + uint32_t(i), q, std::atan2(std::sin(a), -std::cos(a)) + kPi, city::ActSit);
            }
        }
        s.prop("gallopers", s.at(336, 386), .4f); s.prop("helter", s.at(315, 414), .2f);
        s.prop("lorry_box", s.at(286, 379), .2f, 0xFF6A3A2A); s.prop("caravan", s.at(306, 370), 1.2f, 0xFFE8E4D8);
    }
    if (!open) return;
    s.crowd(44, u, v, 6.4f, u, v, 1830, [&](int i, V3 p, float yaw) {
        if (std::hypot(p.x - mid.x, p.z - mid.z) < 2600) return;
        s.person(kMothers[i % 8], 1830 + uint32_t(i), p, yaw + (i % 3 ? 0.f : 2.f), i % 5 == 0 ? city::ActEat : i % 5 == 2 ? city::ActTalk : i % 5 == 3 ? city::ActLookUp : city::ActStand, s.rain > .06f && i % 5 > 1 ? city::PersonUmbrella : 0);
    });
    s.noise("generator", s.at(286, 379), 6, 1, 91); s.noise("arcade", mid, 3, 1, 92); s.noise("child_call", mid, 1.6f, 1.1f, 93); s.noise("laugh", mid, 3.5f, 1, 94); s.noise("organ", s.at(336, 386), 22, .7f, 95);
}
void five_o_clock(Stage& s) {                              // Monday 30 June: Mrs Lau's, the set over the counter
    const auto* c = chinese();
    if (!c || s.far_(c->x / B, c->z / B) > 80) return;
    if (s.b) {
        on_wall(s, *c, 640, 640, 230, 320, 1, L"*OPEN|AT FIVE|as always");
        on_wall(s, *c, -760, 1000, 200, 290, 0, L"*1|_July");
        const V3 t = on_face(*c, -100, 0, 380);
        (void)t;
    }
    if (!s.between(15.8f, 18.6f)) return;
    in_the_window(s, *c, 0, 1, 7, 1900);
    const V3 in = on_face(*c, 200, 0, 520);
    s.person("oldwoman", 1920, {in.x, yearplace::floor(in.x, in.z), in.z}, folk_yaw(c->yaw) + kPi, city::ActStand);
    if (s.hour > 17 && s.hour < 17.5f) { s.noise("firework", on_face(*c, 0, 600, 0), 2.2f, .25f, 101); s.noise("phone", on_face(*c, 300, 500, 0), 12, .7f, 102); }
}
void mars(Stage& s) { if (s.between(18.6f, 21.5f)) if (const auto* c = purbright()) in_the_window(s, *c, 1, 6, 9, 1950); }
void regatta(Stage& s) {                                   // every boat in the basin in all the flags it has
    static const float mast[][2] = {{327, 253}, {329, 253}, {331, 254}, {332, 248}, {336, 255}, {335, 249}, {337, 249}, {339, 256}, {341, 250}, {344, 251}, {346, 251}, {348, 252}, {351, 252}, {341, 256}, {348, 258}, {350, 258}};
    if (s.far_(340, 252) > 160) return;
    if (s.b) {
        for (const auto& m : mast) { const V3 p{m[0] * B + 300, tide::water(m[0],m[1]+300/B), m[1] * B + 300}; bunting(s, p + V3{-1900, 480, 380}, p + V3{0, 4600, 0}, 90, 2); bunting(s, p + V3{0, 4600, 0}, p + V3{2000, 420, -400}, 90, 2); }
        for (int i = 0; i < 5; ++i) bunting(s, s.at(330 + 5.f * float(i), 261, 1500), s.at(335 + 5.f * float(i), 261, 1500), 200, 0);
        a_board(s, s.at(331, 262), .1f, 7, L"*REGATTA|SUNDAY|Greasy pole 3.00|_Mayor 3.10");
    }
    if (s.between(10.5f, 18.f)) s.crowd(60, 340, 262.5f, 9, 340, 250, 2000, [&](int i, V3 p, float yaw) { s.person(kMothers[i % 8], 2000 + uint32_t(i), p, yaw, i % 5 == 0 ? city::ActEat : i % 5 == 3 ? city::ActTalk : city::ActStand); });
    s.noise("horn_tug", s.at(338, 246), 22, .8f, 111); s.noise("laugh", s.at(340, 261), 3, 1, 112);
}
void chalk_streets(Stage& s) {                             // the holidays: hopscotch, goals, two who run
    if (s.rain > .12f) return;
    int n = 0;
    for (const auto& c : yearplace::doors()) {
        const float d = std::hypot(c.x - s.ex, c.z - s.ez) / B;
        const uint32_t k = mix(c.seed + 501u);
        if (d > 46 || k % 7) continue;
        if (++n > 26) break;
        const V3 q = on_face(c, 520, 0, 780), p{q.x, yearplace::floor(q.x, q.z) + 5, q.z};
        if (yearplace::road(q.x, q.z) || yearplace::built(q.x, q.z)) continue;
        const int w = int(k >> 5) % 5;
        if (s.b) { s.add(DECAL, p, ry(-c.yaw + (w == 0 ? kPi / 2 : 0)) * (w == 0 ? scale(560, 1, 1500) : scale(760, 1, 560)), 0xFFFFFF, pic("chalk" + std::to_string(w), w == 0 ? 192 : 384, w == 0 ? 512 : 288, [=](paint::Canvas& g) { paint::chalk(g, w); })); continue; }
        if (d > 34 || !s.between(9.5f, 20.f) || (k >> 9) % 3) continue;
        const float a = float(s.t) * (.8f + .3f * roll(k)) + float(k % 60);
        for (int i = 0; i < 2; ++i) { const V3 r{q.x + std::cos(a + float(i) * 1.1f) * 380, 0, q.z + std::sin(a + float(i) * 1.1f) * 380}; if (!yearplace::built(r.x, r.z)) s.person(i ? "girl" : "boy", k % 9000 + uint32_t(i), {r.x, yearplace::floor(r.x, r.z), r.z}, std::atan2(-std::sin(a + float(i) * 1.1f), std::cos(a + float(i) * 1.1f)), city::ActRun, 0, a * .88f); }
        s.noise("child_call", p, 7, .9f, k % 1000);
    }
}
void break_up(Stage& s) {
    static const float where[][2] = {{224, 396}, {178, 115}, {72, 195}, {286, 36}, {56, 59}};
    if (!s.between(14.6f, 16.6f)) return;
    for (const auto& w : where) {
        const auto* c = yearplace::near_door(w[0], w[1]);
        if (!c || s.far_(w[0], w[1]) > 90) continue;
        const V3 g = on_face(*c, 0, 0, 1000);
        s.crowd(30, g.x / B, g.z / B, 4.5f, c->x / B, c->z / B, 2100 + uint32_t(w[0]), [&](int i, V3 p, float) {
            const float a = float(s.t) * (.5f + roll(uint32_t(i))) + float(i);
            if (i % 3) s.person(i % 2 ? "schoolgirl" : "schoolboy", 2100 + uint32_t(i), p, float(i) * 2.f, i % 5 == 0 ? city::ActLaugh : city::ActTalk);
            else { const V3 q{p.x + std::cos(a) * 420, 0, p.z + std::sin(a) * 420}; if (!yearplace::built(q.x, q.z)) s.person("schoolboy", 2140 + uint32_t(i), {q.x, yearplace::floor(q.x, q.z), q.z}, std::atan2(-std::sin(a), std::cos(a)), city::ActRun, 0, a * .97f); }
        });
        if (!s.b) for (int i = 0; i < 26; ++i) {              // exercise books, thrown up
            const float q = std::fmod(float(std::fmod(s.t, 600.)) * .5f + .33f * float(i), 2.6f), h = 1500 * std::sin(q / 2.6f * kPi);
            if (Item* k = s.add(SHEET, V3{g.x + 1600 * (roll(uint32_t(i)) - .5f), g.y + 500 + h, g.z + 1600 * (roll(uint32_t(i) + 50) - .5f)}, ry(q * 3 + float(i)) * rx(q * 4) * scale(90, 125, 1), i % 4 ? 0xF4F0E4 : 0xE8B8C0)) k->reach = 40000;
        }
        s.noise("bed_kids", g, 6, 1, 121); s.noise("child_call", g, .8f, 1.1f, 122);
    }
}
void new_letter(Stage& s) {                                // 1 August: eleven of them met at the roundabout to look at each other
    if (s.day != on(8, 1) || s.far_(245, 299) > 120) return;
    static const char* const car[] = {"hatch90", "saloon", "city", "executive", "estate", "coupe", "people", "hatch90", "saloon", "city", "hatch90"};
    for (int i = 0; i < 11; ++i) {
        const float a = 2 * kPi * float(i) / 11, r = 4.6f;
        const V3 p = s.at(245 + r * std::cos(a), 299 + r * std::sin(a));
        s.prop(car[i], p, std::atan2(std::cos(a), std::sin(a)) + kPi, 0xFF000000u | (i % 3 == 0 ? 0x8A1E1Eu : i % 3 == 1 ? 0x1E4A7Au : 0xB8BCC0u), 4000 + uint32_t(i), s.lamps > .2f ? 1u : 0u);
        if (!s.b) { s.add(BALL, p + V3{0, 640, 0}, scale(90, 46, 60), 0xD8402C); for (int k : {-1, 1}) s.add(BALL, p + V3{100.f * float(k), 640, 0}, rz(.4f * float(k)) * scale(80, 40, 44), 0xD8402C); }
    }
    if (s.between(9.f, 19.f)) s.crowd(16, 245, 299, 2.6f, 245, 304, 2200, [&](int i, V3 p, float) { s.person(i % 4 ? "man" : "woman", 2200 + uint32_t(i), p, float(i) * 1.3f, i % 3 ? city::ActTalk : city::ActPoint); }, true);
}

// ================================================================================== the beach, the heat
#include "city_beach_show.inl"
void sandcastles(Stage& s) {
    // August Bank Holiday. Three rows in the bay above Punch, out of the
    // way of the paths and the ball game. The jury comes even in the rain.
    if (s.far_(342,35)>90) return;
    if (s.b) {
        a_board(s,s.at(331.6f,45),kPi/2,6,L"*SANDCASTLES|judging 2.00|_or before|_the tide");
        return;
    }
    if (!s.between(9.5f,18.8f)) return;
    for(int i=0;i<30;++i) {
        float u=337.6f+(i%10)*.993f;
        float v=(i<10 ? 33.6f : i<20 ? 34.64f : 37.8f)-.09f*(u-331.3f);
        V3 p=strand::sand({u,v});
        if (p.y<strand::water(p)+16) continue;
        float growth=std::clamp((s.hour-9.5f)*.36f,.15f,1.f);
        auto form=i%5==2 ? strand::Keep : i%5==4 ? strand::Mounds : strand::Fort;
        float size=.76f+.53f*roll(i+1);
        strand::put(s,form,p,strand::bed(p,float(i))*scale(size,size*growth,size));
        if (s.hour>=14 && (i==9 || i==16 || i==22)) {
            V3 mark=strand::land(p+V3{0,0,315});
            s.add(STAKE,mark,face(kPi/2)*scale(.49f),0xFFFFFF,bill(5,i==9 ? L"*1st" : i==16 ? L"*2nd" : L"*3rd",256,340));
        }
        if (i%5==1 && s.between(10.f,16.f)) {
            V3 judge=strand::land(p+V3{326,0,218});
            s.person(i%2 ? "woman" : "oldman",2500+i,judge,toward(judge,p),
                i%2 ? city::ActWriteDown : city::ActPoint,s.rain>.06f ? city::PersonUmbrella : 0);
        }
    }
    s.noise("child_call",s.at(338,35),3,1,141);
}

// ================================================================================== September
void quiet_week(Stage& s) {                                // no name, no reason given: the florist is open late, a man buys his wife's favourites
    flowers(s, 0xF0EEE4, 30, L"*OPEN LATE|this week|_take your time", 1);
    const auto* c = florist();
    if (c && s.far_(c->x / B, c->z / B) < 80 && s.between(8.f, 21.5f)) {
        const V3 q = on_face(*c, 330, 0, 640), p{q.x, yearplace::floor(q.x, q.z), q.z};
        s.person("oldman", 2611, p, folk_yaw(c->yaw) + kPi - .3f, city::ActStand);
        if (s.b) s.add(BUNCH, p + V3{0, 330, 0} + out_of(c->yaw) * -110.f, face(c->yaw) * rx(.5f) * scale(1.2f), 0x8AA8E0);
    }
    if (s.b && s.day == on(9, 6)) {                          // Saturday
        int n = 0;
        for (const auto& k : yearplace::shops()) if (std::hypot(k.x - s.ex, k.z - s.ez) < 60 * B && k.seed % 3 == 0 && ++n < 60) on_wall(s, k, 260, 800, 210, 280, 1, k.seed % 2 ? L"*CLOSED|until 2" : L"*Back|after|two");
    }
    if (s.b && s.far_(204, 262) < 80) { s.add(BUNCH, s.at(202.2f, 236.4f), rx(1.3f), 0xE8D8E0); s.add(BUNCH, s.at(202.5f, 236.1f), ry(1) * rx(1.3f), 0xE8C84A); s.add(BUNCH, s.at(202.0f, 235.9f), ry(2) * rx(1.3f), 0xC04050); }
}
void two_sizes(Stage& s) {                                 // beside the butter cross on the market place
    if (!s.b || s.far_(196, 293) > 80) return;
    a_board(s, s.at(197.8f, 292.6f), .5f, 2, L"*2 SIZES|of 50p|SAME MONEY|_I'll tell you|_which is which");
}
void back_to_school(Stage& s) {
    const auto* c = yearplace::named(yearplace::TAILOR, 210, 300);
    if (!c || !s.b || s.far_(c->x / B, c->z / B) > 80) return;
    on_wall(s, *c, 0, 820, 900, 420, 4, s.day < on(8, 1) ? L"*BACK TO SCHOOL!|_yes, already" : L"*BACK TO SCHOOL|_blazers with room to grow");
}
void dark_moon(Stage& s) {                                 // 16 September: everybody along the fish quay, and nobody says much
    if (s.far_(344, 182) > 130) return;
    const double jd = almanac::julian(s.day, s.hour);
    const auto a = almanac::moon_sight(jd);
    if (!s.between(18.6f, 22.f)) return;
    const float yaw = float(a.az);
    if (s.b) { a_board(s, s.at(336.5f, 183.5f), -.6f, 2, L"*MOONRISE|7.17|ALREADY|*EATEN"); s.add(TELESCOPE, s.at(341, 182.2f), ry(-yaw)); }
    for (int i = 0; i < 64; ++i) {
        const float u = 331.5f + .32f * float(i) + .2f * roll(uint32_t(i)), v = 180.6f + 1.9f * roll(uint32_t(i) * 7u + 3) + (i % 3 == 0 ? 0.f : .9f);
        const V3 p = s.at(u, v);
        if (yearplace::built(p.x, p.z) || p.y < -1000) continue;
        if (std::hypot(u - 346.4f, v - 182.4f) < 1.1f) continue;   // his place
        s.person(i % 9 == 4 ? "boy" : i % 9 == 7 ? "girl" : kAnybody[i % 8], 2700 + uint32_t(i), p, yaw + .22f * (roll(uint32_t(i) + 77) - .5f), i % 11 == 5 ? city::ActPoint : i % 3 == 0 ? city::ActRail : city::ActLookUp);
    }
}
void blind_man(Stage& s) {                                 // what he asks, and what he makes of the answer: year_play.cpp
    if (!s.between(18.9f, 22.f) || s.far_(346.4f, 182.4f) > 80) return;
    Told told;
    { const std::lock_guard<std::mutex> hold(g_told_lock); told = g_told; }
    const V3 p = s.at(346.4f, 182.4f);
    const float yaw = float(almanac::moon_sight(almanac::julian(s.day, s.hour)).az);
    const V3 f{std::sin(yaw), 0, std::cos(yaw)}, r{std::cos(yaw), 0, -std::sin(yaw)};
    s.person("oldman", 2790, p, yaw, told.words[2] >= 0 ? city::ActTalk : city::ActStand);
    if (!s.b) s.pole(p + r * 120.f + f * 60.f + V3{0, 400, 0}, p + r * 130.f + f * 190.f, 7, 0xF4F2EC);
    if (told.words[2] < 0) return;
    for (int i = 0; i < 5; ++i) {                            // those who stand by him have turned round to listen
        const float a = yaw + 1.1f + .95f * float(i);
        const V3 q = p + V3{std::sin(a), 0, std::cos(a)} * (560.f + 90.f * float(i % 2));
        s.person(kAnybody[(i * 3 + 1) % 8], 2795 + uint32_t(i), {q.x, yearplace::floor(q.x, q.z), q.z}, toward(q, p), i % 2 ? city::ActListen : city::ActStand);
    }
}
void long_race(Stage& s) {                                 // 21 September, two o'clock: nine yachts go out and do not come back until spring
    if (s.far_(380, 190) > 260 || !s.between(12.5f, 16.5f)) return;
    const float f = (s.hour - 14) / 1.6f;
    if (!s.b) for (int i = 0; i < 9; ++i) {
        const float q = (std::max)(0.f, f * (.9f + .035f * float(i)) + .015f * float(i));
        if (q > 1.4f) continue;
        const float u = 398 + 190 * q + 5.f * float(i % 3), v = 172 - 60 * q - 5.f * float(i / 3) + 3 * std::sin(float(s.t) * .1f + float(i)), yaw = 1.85f + .05f * std::sin(float(s.t) * .3f + float(i)), heel = -.12f - .22f * s.wind;
        const V3 p{u * B, tide::water(u,v) + 20 * std::sin(float(s.t) * 1.1f + float(i)), v * B};
        s.prop("yacht_sloop", p, yaw - kPi / 2, 0xFFF0EEE6, 900 + uint32_t(i), 0, 1.7f);
        const Mat m = ry(-yaw + kPi / 2) * rx(heel);
        if (Item* k = s.add(SAIL, p + m.turn({80, 900, 0}), m * scale(-2600, 6900, 1500), 0xF4F2EA)) k->reach = 500000;
        if (Item* k = s.add(SAIL, p + m.turn({260, 700, 0}), m * scale(2500, 6200, -2600), kBright[i % 6])) k->reach = 500000;
    }
    if (s.b) a_board(s, s.at(341, 183), -.4f, 7, L"*THE LONG|*RACE|2.00|_back in May");
    s.crowd(70, 343, 183, 9, 390, 178, 2800, [&](int i, V3 p, float yaw) { s.person(kAnybody[i % 8], 2800 + uint32_t(i), p, yaw, i % 5 == 0 ? city::ActPoint : i % 5 == 1 ? city::ActTalk : city::ActStand); });
    if (f > 0 && f < .3f) { s.noise("horn_ship", s.at(414, 278), 12, 1, 151); s.noise("horn_tug", s.at(390, 190), 4, 1, 152); s.noise("shout", s.at(343, 183), 1.5f, 1, 153); }
}

// ================================================================================== October and November
void harvest(Stage& s) {
    if (s.far_(152, 274) > 90) return;
    const V3 p = s.at(152.5f, 276);
    if (s.b) {
        for (int i = 0; i < 9; ++i) s.add(SHEAF, p + V3{260.f * float(i % 3) - 300, 0, 380.f * float(i / 3) - 400}, ry(float(i)));
        s.add(TRESTLE, p + V3{-900, 0, 0}, ry(kPi / 2), 0xF0EADA); s.soft(p + V3{-900, 0, 0}, 400, 1000);
        for (int i = 0; i < 24; ++i) { const V3 q = p + V3{-900 + 90.f * float(i % 3) - 90, 326, 96.f * float(i / 3) - 330}; if (i % 4 == 1) s.add(PUMPKIN, q, scale(.5f), 0xFFFFFF); else if (i % 4 == 2) s.add(BALL, q + V3{0, 30, 0}, scale(30), 0x3E6A32); else s.pole(q, q + V3{0, 58, 0}, 24, kBright[i % 5]); }
        a_board(s, p + V3{-900, 0, -900}, 0, 7, L"*HARVEST|SUNDAY 10.15|Tins welcome|_not the curry");
    }
    if (s.between(9.2f, 12.2f)) s.crowd(24, 149.5f, 275, 4, 157, 276, 2900, [&](int i, V3 q, float yaw) { s.person(i % 3 ? "oldwoman" : "man", 2900 + uint32_t(i), q, yaw, i % 2 ? city::ActTalk : city::ActStand); });
}
void fallen_leaves(Stage& s) {                             // raked together under the trees, and what the wind makes of it
    static const float where[][2] = {{300, 392}, {308, 401}, {296, 404}, {288, 385}, {318, 388}, {84, 262}, {92, 256}, {98, 266}, {106, 260}, {162, 309}, {172, 304}, {323, 246}, {250, 268}, {251, 290}, {285, 262}, {262, 256}, {202, 344}, {193, 372}};
    const float much = ease(float(s.day - 280) / 18) * (1 - ease(float(s.day - 328) / 14));
    if (much < .1f) return;
    int n = 0;
    for (const auto& w : where) {
        ++n;
        if (s.far_(w[0], w[1]) > 70) continue;
        const V3 p = s.at(w[0], w[1]);
        if (yearplace::built(p.x, p.z) || yearplace::road(p.x, p.z)) continue;
        if (s.b) s.add(LEAVES, p, ry(float(n)) * scale(.6f + .7f * much, .5f + .7f * much, .6f + .7f * much));
        else for (int i = 0; i < 16; ++i) {                    // some come down, some go along the ground
            const float l = 2.4f + 3 * roll(uint32_t(i * 7 + n)), q = std::fmod(float(std::fmod(s.t, 3000.)) + l * roll(uint32_t(i + n * 31)), l) / l, a = 6.28f * roll(uint32_t(i * 3 + n * 17));
            const V3 k = p + V3{std::cos(a) * 1500 - s.from[0] * s.wind * 3800 * q + 90 * std::sin(q * 14 + a), 2300 * (1 - q) + 20, std::sin(a) * 1500 - s.from[1] * s.wind * 3800 * q + 90 * std::cos(q * 12 + a)};
            static const uint32_t ink[] = {0xC8842A, 0xA8521E, 0xD8A83A, 0x8A4A20};
            if (Item* m = s.add(SHEET, k, ry(q * 9 + a) * rx(q * 13 + a) * scale(34, 26, 1), ink[i % 4])) { m->mesh = st.mesh[BOX]; for (int r = 0; r < 3; ++r) m->m[r][2] *= 2; m->reach = 30000; }
        }
    }
}
void lamps_on_steps(Stage& s) {                            // Diwali, two streets by the south shore
    if (s.lamps < .1f || (s.hour > 23.6f || s.hour < 12)) return;
    static const int a = city::street_by_name("Garibaldi Street"), c2 = city::street_by_name("Alma Street");
    int n = 0;
    for (const auto& c : yearplace::doors()) {
        if ((c.street != a && c.street != c2) || std::hypot(c.x - s.ex, c.z - s.ez) > 80 * B || c.seed % 3 == 1 || ++n > 60) continue;
        for (int i = 0; i < 7; ++i) {
            const V3 q = on_face(c, -230 + 76.f * float(i), i % 2 ? 152.f : 78.f, i % 2 ? 90.f : 250.f);
            if (s.b) { if (Item* k = s.add(DIYA, q, scale(1.5f))) k->glow = 6; }
            else if (n < 26) s.light(q + V3{16, 60, 0}, 150 + 25 * std::sin(float(s.t) * 7 + float(i * 5 + n)), 0xFFB040, .85f);
        }
    }
    if (s.far_(258, 63) < 70) s.crowd(16, 258, 63, 5, 258, 66, 3000, [&](int i, V3 p, float) { s.person(i % 3 == 2 ? "girl" : i % 3 ? "woman" : "man", 3000 + uint32_t(i), p, float(i), i % 2 ? city::ActTalk : city::ActEat); });
}
void halloween(Stage& s) {
    if (s.lamps < .05f || s.hour < 12) return;
    int n = 0;
    for (const auto& c : yearplace::doors()) {
        if (std::hypot(c.x - s.ex, c.z - s.ez) > 60 * B || mix(c.seed + 31) % 5 || ++n > 40) continue;
        const V3 p = on_face(c, 330, 0, 190);
        if (s.b) { if (Item* q = s.add(PUMPKIN, {p.x, yearplace::floor(p.x, p.z), p.z}, face(c.yaw) * scale(1.2f))) q->glow = 5; }
        else s.light({p.x, yearplace::floor(p.x, p.z) + 70, p.z}, 240 + 30 * std::sin(float(s.t) * 9 + float(n)), 0xFF9020, .7f);
        if (n % 9 == 4 && s.hour < 21) for (int i = 0; i < 4; ++i) {      // three ghosts and a mother
            const V3 g0 = on_face(c, -500 + 260.f * float(i), 0, 620), g{g0.x, yearplace::floor(g0.x, g0.z), g0.z};
            s.person(i == 3 ? "woman" : i % 2 ? "girl" : "boy", 3050 + uint32_t(n * 5 + i), g, folk_yaw(c.yaw) + kPi, city::ActStand);
            if (!s.b && i < 3) { for (int k = 0; k < 4; ++k) if (Item* q = s.add(CLOTH_, g + V3{0, 610, 0}, ry(kPi / 2 * float(k)) * move({0, 0, 105}) * rx(-.10f) * scale(250, 520, 100), 0xF0EEE8)) { q->move = yeargl::HANG; q->loose = .5f; } s.add(BALL, g + V3{0, 600, 0}, scale(112, 84, 112), 0xF0EEE8); }
        }
    }
}
void penny_for_the_guy(Stage& s) {
    static const float where[][2] = {{198.6f, 288}, {203.6f, 322}, {222, 291.5f}};
    int n = 0;
    for (const auto& w : where) {
        ++n;
        if (s.far_(w[0], w[1]) > 80 || !s.between(10.f, 18.5f) || s.rain > .3f || (s.week < 5 && s.hour < 15.6f)) continue;
        const V3 p = s.at(w[0], w[1]);
        if (s.b) { s.add(GUY, p, ry(float(n))); s.soft(p, 460, 700, -float(n)); s.add(TWO, p + V3{260, 150, 200}, face(-.3f) * rx(-.2f) * scale(300, 220, 10), 0xFFFFFF, bill(1, L"*PENNY FOR|*THE GUY|_10p really", 384, 280)); }
        s.person("boy", 3200 + uint32_t(n * 3), p + V3{-420, 0, 90}, 2.6f, city::ActStand); s.person(n % 2 ? "girl" : "boy", 3201 + uint32_t(n * 3), p + V3{430, 0, -60}, -2.4f, city::ActWait);
        s.noise("child_call", p, 9, .8f, 160 + uint32_t(n));
    }
}
void rockets(Stage& s, float every, float u, float v, float wide, float high, uint32_t salt, float reach = 400) {          // a clock of slots; each has a rocket or has none
    if (s.b || s.far_(u, v) > reach) return;
    for (int back = 0; back < 5; ++back) {
        const double slot = std::floor(s.t / 1.1) - back;
        const uint32_t k = mix(uint32_t(int64_t(slot)) * 2654435761u ^ salt * 977u);
        if (float(k & 0xFFFF) / 65536.f > 1.1f / every) continue;
        const float age = float(s.t - slot * 1.1), up = 1.35f + .5f * roll(k + 1), h = high * (.6f + .6f * roll(k + 2));
        const V3 foot = s.at(u + wide * (roll(k + 3) - .5f), v + wide * (roll(k + 4) - .5f)), top = foot + V3{1500 * (roll(k + 5) - .5f), h, 1500 * (roll(k + 6) - .5f)};
        if (age < up) { const float f = age / up, e = 1 - (1 - f) * (1 - f); for (int i = 0; i < 6; ++i) { const float g = (std::max)(0.f, e - .025f * float(i)); s.light(lerp(foot, top, g), 90 - 11.f * float(i), 0xFFC070, 1.6f - .24f * float(i), 600000); } continue; }
        const float a = age - up;
        if (a < s.dt * 1.5f) { const float o[3] = {top.x, top.y, top.z}; if (ears) ears("firework", o, 1.1f); }
        if (a > 2.6f) continue;
        const uint32_t rgb = kBright[k >> 7 & 3 ? (k >> 9) % 6 : 1], two = kBright[(k >> 12) % 6];
        const int n = 46 + int(k >> 15 & 31), kind = int(k >> 20) % 4;
        const float r = (1700 + 1200 * roll(k + 7)) * (1 - std::exp(-a * 2.6f)), fall = 330 * a * a, dim = (1 - a / 2.6f) * (a > 1.3f ? .55f + .45f * roll(uint32_t(s.t * 30) + k) : 1.f);
        if (a < .16f) s.light(top, 5200, 0xFFF4E0, 1.5f, 900000);
        for (int i = 0; i < n; ++i) {
            const float y = 1 - 2 * (float(i) + .5f) / float(n), q = std::sqrt(1 - y * y), t = float(i) * 2.39996f, w = kind == 2 ? .25f + .75f * float(i % 2) : .9f + .2f * roll(k + uint32_t(i) * 3u);
            const V3 d{std::cos(t) * q * w, y * w, std::sin(t) * q * w};
            s.light(top + d * r - V3{0, fall * (kind == 1 ? 1.9f : 1.f), 0}, 120, kind == 3 && i % 2 ? two : rgb, 1.5f * dim, 900000);
            if (i % 2 == 0) s.light(top + d * (r * .9f) - V3{0, fall * .8f, 0}, 75, rgb, .7f * dim, 900000);
        }
    }
}
void bonfire(Stage& s) {                                   // 5 November, on the sand
    const float u = 337, v = 42;
    if (s.far_(u, v) > 420) return;
    const V3 p = s.at(u, v);
    const float burn = ease((s.hour - 18.6f) / .5f) * (1 - .75f * ease((s.hour - 21.5f) / 2)), left = 1 - .72f * ease((s.hour - 19.2f) / 3);
    if (s.b && s.far_(u, v) < 160) {
        s.add(PYRE, p, scale(1, left, 1), burn > .3f ? 0x4A4038 : 0xFFFFFF); s.soft(p, 3300, 3300, 0, .5f);
        if (s.hour < 19.4f) s.add(GUY, p + V3{0, 2050 * left, 0}, ry(1.5f) * scale(1.2f));
        for (int i = 0; i < 18; ++i) { const float a = 2 * kPi * float(i) / 18, r = 3.6f; const V3 q = s.at(u + r * std::cos(a), v + r * std::sin(a)); if (q.y > -2300 && std::cos(a) < .6f) s.add(BARRIER, q, ry(-a + kPi / 2)); }
        a_board(s, s.at(331.6f, 45), kPi / 2, 3, L"*BONFIRE|FIRE 6.30|ROCKETS 7.30|_dogs indoors");
        s.solid.push_back({p.x, p.z, 1300, p.y});
    }
    if (!s.b && burn > .02f) {
        for (int i = 0; i < 26; ++i) {
            const float a = float(i) * 2.4f, r = 760 * std::sqrt(float(i) / 26), h = (1500 + 1500 * (1 - r / 800)) * burn * (.8f + .35f * std::sin(float(s.t) * (3 + float(i % 5)) + float(i)));
            if (Item* q = s.add(FLAME, p + V3{std::cos(a) * r, 120 + 500 * left * (1 - r / 900), std::sin(a) * r}, ry(a) * scale(900 * burn, h, 900 * burn))) { q->glow = 1.5f; q->seed = float(i) * .7f; q->reach = 400000; }
        }
        const float fl = .86f + .14f * std::sin(float(s.t) * 11) * std::sin(float(s.t) * 7.3f);
        s.light(p + V3{0, 1300, 0}, 9000, 0xFF7A20, .20f * burn * fl, 900000); s.light(p + V3{0, 900, 0}, 3600, 0xFFA040, .34f * burn * fl, 900000);
        for (int i = 0; i < 70; ++i) {                         // sparks
            const float l = 2 + 2 * roll(uint32_t(i)), q = std::fmod(float(std::fmod(s.t, 2000.)) + l * roll(uint32_t(i) + 99), l) / l, a = 6.28f * roll(uint32_t(i) * 3);
            s.light(p + V3{std::cos(a) * 500 + 260 * std::sin(q * 9 + a) - s.from[0] * 2600 * q * q, 1400 + 4200 * q, std::sin(a) * 500 + 260 * std::cos(q * 7 + a) - s.from[1] * 2600 * q * q}, 26, 0xFF9030, 1.7f * (1 - q) * burn, 200000);
        }
        for (int i = 0; i < 12; ++i) {
            const float q = std::fmod(float(std::fmod(s.t, 2000.)) * .11f + float(i) / 12, 1.f);
            const V3 k = p + V3{-s.from[0] * 9000 * q * q + 300 * std::sin(float(i)), 1900 + 5200 * q, -s.from[1] * 9000 * q * q};
            if (Item* m = s.add(SMOKE, k, ry(-toward(k, {s.ex, s.ey, s.ez})) * scale(-(1500 + 3800 * q), 1500 + 3800 * q, 1), 0x8A8278)) { m->tint[3] = .42f * (1 - q) * burn; m->glow = .55f * (1 - q); m->seed = float(i); m->reach = 300000; }
        }
    }
    if (s.between(18.2f, 22.2f)) {
        for (int i = 0; i < 110; ++i) {
            const float a = kPi / 2 + kPi * (float(i) + .5f) / 110 + .06f * roll(uint32_t(i)), r = 4.4f + 2.6f * roll(uint32_t(i) * 5) + 1.2f * float(i % 3);
            const V3 q = s.at(u + r * std::cos(a), v + 1.5f * r * std::sin(a));
            if (q.y < -2200 || yearplace::built(q.x, q.z)) continue;
            s.person(kMothers[i % 8], 3300 + uint32_t(i), q, toward(q, p) + .3f * (roll(uint32_t(i)) - .5f), i % 5 == 0 ? city::ActLookUp : i % 5 == 2 ? city::ActEat : city::ActStand);
            if (!s.b && i % 9 == 4) { const float w = float(s.t) * 9 + float(i); for (int k = 0; k < 7; ++k) s.light(q + V3{std::cos(w - float(k) * .3f) * 240, 620 + std::sin(w - float(k) * .3f) * 240, 60}, 40 - 4.f * float(k), 0xFFF4D0, 1.8f - .2f * float(k), 90000); }        // a sparkler writes
        }
        s.noise("child_call", p, 1, 1.1f, 171); s.noise("laugh", p, 3, 1, 172);
    }
    if (s.between(19.5f, 21.3f)) rockets(s, 1.5f, 343, 30, 5, 9500, 3);
}
void back_gardens(Stage& s) {                              // that night, and a little for a fortnight round it
    if (s.lamps < .3f || s.hour < 12) return;
    const float every = s.day == on(11, 5) ? 3.2f : 26.f;
    for (int i = 0; i < 6; ++i) { const float a = 1.05f * float(i) + .4f; rockets(s, every * (1 + .2f * float(i)), s.ex / B + 95 * std::cos(a), s.ez / B + 95 * std::sin(a), 40, 5200, 40 + uint32_t(i), 1e9f); }
}
void poppies(Stage& s) {
    static const struct { float u, v, yaw; } where[] = {{258, 405.5f, 3.1f}, {203.4f, 330, 4.5f}, {198.8f, 286, 1.2f}, {249.5f, 283, 1.5f}};
    int n = 0;
    for (const auto& w : where) {
        ++n;
        if (s.far_(w.u, w.v) > 80 || !s.between(8.f, 17.8f)) continue;
        const V3 p = s.at(w.u, w.v), d{std::sin(w.yaw), 0, std::cos(w.yaw)};
        s.person(n % 2 ? "oldman" : "oldwoman", 3500 + uint32_t(n), p, w.yaw, city::ActStand);
        if (s.b) { const V3 q = p + d * 130 + V3{0, 440, 0}; s.add(BOX, q, ry(-w.yaw) * scale(250, 26, 170), 0xB8AE96); for (int i = 0; i < 22; ++i) s.add(BALL, q + V3{210 * (roll(uint32_t(i)) - .5f), 18, 130 * (roll(uint32_t(i) + 50) - .5f)}, scale(13, 6, 13), i % 4 ? 0xC0221C : 0x2A4A26); s.pole(q + V3{70, 0, 0}, q + V3{70, 110, 0}, 36, 0xC0221C); }
    }
    const V3 m = s.at(266, 341);                             // the column: wreaths against its steps
    if (s.far_(266, 341) > 120) return;
    const bool sunday = s.day == on(11, 9), two = s.day == on(11, 11);
    if (s.b) for (int i = 0; i < (s.day >= on(11, 9) ? 15 : 3); ++i) { const float a = -2.6f + .30f * float(i); s.add(WREATH, m + V3{std::cos(a) * 1650, 250, std::sin(a) * 1650}, ry(-a + kPi / 2) * rx(-.7f)); }
    if ((sunday && s.between(10.4f, 11.6f)) || (two && s.between(10.85f, 11.15f)))
        s.crowd(sunday ? 90 : 34, 266, 334, sunday ? 8.f : 5.f, 266, 341, 3520, [&](int i, V3 p, float yaw) { s.person(i % 4 == 0 ? "oldman" : i % 4 == 1 ? "officeman" : i % 4 == 2 ? "oldwoman" : kMothers[i % 8], 3520 + uint32_t(i), p, yaw, city::ActStand); });
}
const yearplace::Cell* closing_window() {                  // upstairs, near the lodging
    const yearplace::Cell* c = nullptr;
    float best = 1e9f;
    for (const auto& q : yearplace::windows()) { const float d = std::hypot(q.x / B - 188, q.z / B - 224); if (q.module < 10 && q.y > 1000 && d < best) { best = d; c = &q; } }
    return c;
}
void last_closedown(Stage& s) {                            // one window over Bankside, and what comes out of it: year_play.cpp has the sound
    const float h = s.hour < 4 ? s.hour + 24 : s.hour;
    if (h < 23.2f || h > 25.2f || (s.day == on(11, 9) && s.hour > 4) || (s.day == on(11, 8) && s.hour < 4)) return;
    const auto* c = closing_window();
    if (!c || s.b || s.far_(c->x / B, c->z / B) > 120) return;
    const bool off = h > 24.86f;
    const float dot = h > 24.86f && h < 24.875f ? 1.f : 0.f, l = off ? dot : .75f + .25f * std::sin(float(s.t) * 3) * std::sin(float(s.t) * 1.7f);
    if (Item* q = s.add(SHEET, on_face(*c, 0, 705, -30), face(c->yaw) * scale(500, 730, 1), 0x9AB4FF)) { q->tint[0] *= .5f * l; q->tint[1] *= .55f * l; q->tint[2] *= .8f * l; q->mesh = st.mesh[BOX]; q->glow = 1; }
    if (l > .05f) s.light(on_face(*c, 0, 705, 120), 1500, 0x90A8F0, .34f * l);
}
std::vector<yearplace::Rope>& streets_dressed() {
    static std::vector<yearplace::Rope> r;
    if (r.empty()) for (const char* n : {"High Street", "Cheap Street", "Kingsway", "Station Parade"}) for (const auto& q : yearplace::across(n, 8.5f, n[0] == 'K' || n[0] == 'S' ? 2700.f : 2350.f)) r.push_back(q);
    return r;
}
void christmas(Stage& s) {                                 // up from the tenth of November, dark until the twenty-second, five o'clock, through Twelfth Night (Jan 5)
    const bool late = s.day < 6;
    const bool before_ = !late && (s.day < on(11, 22) || (s.day == on(11, 22) && s.hour < 17.f));
    const bool gale = s.day == 357 && s.hour > 15.5f, after = s.day > 357 || late;
    const bool lit = !before_ && (s.hour > 15.4f || s.hour < 8.3f) && !(s.hour > 1.f && s.hour < 5.5f);
    if (s.b) {
        int n = 0;
        for (const auto& q : streets_dressed()) {
            ++n;
            if (s.far_(q.a.x / B, q.a.z / B) > 105) continue;
            const bool down = (gale || after) && n % 9 == 4;     // the storm had this one
            bulbs(s, q.a, down ? V3{q.b.x, q.b.y - 2150, q.b.z} : q.b, down ? 60.f : 320.f, 165, lit && !down, n % 3 == 0 ? 0xFFE0A0 : 0);
            if (!down && n % 2 == 0) { const V3 m = lerp(q.a, q.b, .5f) - V3{0, 420, 0}; if (Item* k = s.add(n % 4 ? BELL : STAR, m, face(yaw_of(q.b - q.a)), n % 4 ? 0xFFD060 : 0xF4F0FF)) { k->glow = lit ? 5.f : .1f; k->move = yeargl::SWING; k->loose = .35f; k->reach = 160000; } if (lit) s.light(m + V3{0, 90, 0}, 800, n % 4 ? 0xFFC850 : 0xE0E8FF, .30f, 300000); }
        }
        if (s.far_(258, 336) < 150 && (s.day >= on(11, 20) || late)) {                          // the harbour's tree, on the square
            const V3 p = s.at(262, 335);
            s.add(FIR, p)->reach = 300000; s.soft(p, 3000, 3000); s.solid.push_back({p.x, p.z, 700, p.y});
            for (int i = 0; i < 150; ++i) { const float t = std::pow(float(i) / 150, .8f), a = float(i) * 2.4f, y = 420 + 3350 * t, r = 1120 * std::pow(1 - t, .85f) + 40; const V3 k = p + V3{std::cos(a) * r, y - r * .20f, std::sin(a) * r}; if (Item* m = s.add(BULB, k, scale(1.7f), kBright[i % 6])) { m->glow = lit ? 5.5f : .1f; m->reach = 90000; } if (lit) s.light(k, 120, kBright[i % 6], 1, 400000); }
            if (Item* k = s.add(STAR, p + V3{0, 3960, 0}, scale(1.1f), 0xFFE080)) { k->glow = lit ? 6.f : .1f; k->reach = 260000; }
            if (lit) s.light(p + V3{0, 4080, 0}, 1300, 0xFFE090, .5f, 500000);
        }
        if (s.far_(256, 404) < 150 && (s.day >= on(11, 22) || late)) {                          // festive tree on Kingsmere Central Station forecourt
            const V3 p = s.at(255.8f, 404.2f);
            s.add(FIR, p, scale(.72f))->reach = 280000; s.soft(p, 2100, 2100); s.solid.push_back({p.x, p.z, 520, p.y});
            for (int i = 0; i < 100; ++i) { const float t = std::pow(float(i) / 100, .8f), a = float(i) * 2.4f, y = 300 + 2400 * t, r = 800 * std::pow(1 - t, .85f) + 30; const V3 k = p + V3{std::cos(a) * r, y - r * .20f, std::sin(a) * r}; if (Item* m = s.add(BULB, k, scale(1.3f), kBright[i % 6])) { m->glow = lit ? 5.2f : .1f; m->reach = 80000; } if (lit) s.light(k, 105, kBright[i % 6], .85f, 300000); }
            if (Item* k = s.add(STAR, p + V3{0, 2860, 0}, scale(.85f), 0xFFE080)) { k->glow = lit ? 5.8f : .1f; k->reach = 240000; }
            if (lit) s.light(p + V3{0, 2940, 0}, 1050, 0xFFE090, .42f, 400000);
        }
        if (!before_ && (s.day >= on(12, 6) || late)) {                    // and small ones in the windows, a wreath on a door
            n = 0;
            for (const auto& c : yearplace::windows()) if ((c.module == 14 || c.module == 15) && std::hypot(c.x - s.ex, c.z - s.ez) < 46 * B && mix(c.seed + 5) % 4 == 0 && ++n < 70) for (int i = 0; i < 9; ++i) {
                const float t = float(i) / 9, a = float(i) * 2.4f; const V3 k = on_face(c, std::cos(a) * 95 * (1 - t), 480 + 330 * t, -20);
                if (Item* m = s.add(BALL, k, scale(9), kBright[(i + n) % 6])) m->reach = 40000;
                if (lit) s.light(k, 34, kBright[(i + n) % 6], 1.1f, 60000);
            }
            n = 0;
            for (const auto& c : yearplace::doors()) if (std::hypot(c.x - s.ex, c.z - s.ez) < 46 * B && mix(c.seed + 15) % 5 == 0 && ++n < 50) s.add(WREATH_DOOR, on_face(c, 0, 850, -92), face(c.yaw));
        }
    }
    if (s.day == on(11, 22) && s.between(16.2f, 18.3f) && s.far_(260, 330) < 130) {      // the switch
        s.crowd(110, 260, 331, 9, 262, 337, 3700, [&](int i, V3 p, float yaw) { s.person(kMothers[i % 8], 3700 + uint32_t(i), p, yaw, s.hour >= 17 && s.hour < 17.25f ? (i % 2 ? city::ActLookUp : city::ActPoint) : i % 3 == 1 ? city::ActTalk : city::ActStand); }, true);
        if (s.hour >= 17 && s.hour < 17.12f) { s.noise("shout", s.at(260, 331), .5f, 1.2f, 181); s.noise("child_call", s.at(260, 331), .4f, 1.2f, 182); }
    }
}
void council_ladder(Stage& s) {                            // the fortnight before: two men and a drum of cable
    if (!s.between(8.f, 15.8f) || s.week > 4 || s.rain > .3f) return;
    const auto& r = streets_dressed();
    if (r.empty()) return;
    const auto& q = r[size_t(s.day * 5) % r.size()];
    const V3 d = unit(q.b - q.a), p0 = q.a + d * 700, p{p0.x, yearplace::floor(p0.x, p0.z), p0.z};
    if (std::hypot(p.x - s.ex, p.z - s.ez) > 80 * B) return;
    if (s.b) { s.add(LADDER, p, face(yaw_of(d))); for (int i = 0; i < 3; ++i) s.add(CONE, p + V3{500.f * float(i - 1), 0, 620}); }
    s.person("builder", 3820, p + V3{0, 820, 0}, toward(q.b, q.a), city::ActWork); s.person("builder", 3821, p + V3{420, 0, 200}, toward(p, q.a), city::ActLookUp);
}

// ================================================================================== December
void the_doll(Stage& s) {
    const auto* c = yearplace::named(yearplace::TOYS, 201, 320);
    if (!c || s.far_(c->x / B, c->z / B) > 90) return;
    if (s.b) on_wall(s, *c, -300, 780, 700, 460, 1, s.day == on(12, 6) ? L"*2 LEFT|be nice" : L"*SORRY.|*NO.|We don't know either.");
    if (s.day == on(12, 6) && s.between(6.f, 12.f)) queue_at(s, *c, 40, 3900, kMothers, 8, 1.f, 1150.f);
}
void last_ribs(Stage& s) {
    const auto* c = yearplace::named(yearplace::BUTCHER, 209, 300);
    if (!c || s.far_(c->x / B, c->z / B) > 80) return;
    if (s.b) { const V3 q = on_face(*c, -900, 0, 430); a_board(s, {q.x, yearplace::floor(q.x, q.z), q.z}, c->yaw, 2, s.day == on(12, 15) ? L"*RIBS|LAST DAY|against the law|_from midnight" : L"*BEEF|(the bone|has been taken|into custody)"); }
    if (s.day == on(12, 15) && s.between(8.f, 17.5f)) queue_at(s, *c, 26, 3950, kAnybody, 8);
}
void last_post(Stage& s) {
    const auto* c = yearplace::named(yearplace::TOBACCONIST, 188, 335);      // the post office is at the back of it
    if (!c || s.far_(c->x / B, c->z / B) > 80) return;
    const V3 q = on_face(*c, -760, 0, 420), p{q.x, yearplace::floor(q.x, q.z), q.z};
    if (s.b && s.between(8.f, 18.f)) { s.add(SACKS, p, ry(.3f)); s.soft(p, 800, 500); }
    if (s.between(9.f, 17.5f)) queue_at(s, *c, 15, 3990, kAnybody, 8);
}
void lantern_walk(Stage& s) {                              // the shortest day: along the Embankment, home before the soup is cold
    if (!s.between(16.3f, 18.2f) || s.far_(240, 245) > 160) return;
    const float l = yearplace::length("Embankment"), go = (s.hour - 16.5f) / 1.4f * (l + 30);
    static const uint32_t ink[] = {0xFFA848, 0xFF7A38, 0xFFC878, 0xE85A40, 0x88B8F0, 0xFFB050};
    for (int i = 0; i < 66; ++i) {
        const float d = go - .55f * float(i / 2) + .2f * roll(uint32_t(i));
        float u, v, du, dv;
        if (d < 0 || !yearplace::along("Embankment", d, u, v, du, dv)) continue;
        const float side = (i & 1 ? .55f : -.35f) + .3f * roll(uint32_t(i) * 3);
        const V3 p = s.at(u - dv * side, v + du * side);
        const float yaw = std::atan2(du, dv), walked = d * B / M_;
        s.person(i % 5 == 4 ? "woman" : i % 2 ? "girl" : "boy", 4000 + uint32_t(i), p, yaw, city::ActWalk, 0, walked);
        if (s.b || i % 5 == 4) continue;
        const float bob = .06f * std::sin(walked * 4.4f + float(i));
        if (Item* q = s.add(LANTERN, p, ry(-yaw) * rx(bob) * scale(.92f), ink[i % 6])) q->glow = 1.05f;
        s.light(p + V3{std::sin(yaw) * 60, 640, std::cos(yaw) * 60}, 760, ink[i % 6], .10f);
        s.light(p + V3{0, 12, 0}, 700, ink[i % 6], .025f);
    }
}
void gale(Stage& s) {                                      // Christmas Eve, and what is left of it on Christmas morning
    if (s.b) {
        static const float bough[][3] = {{251.5f, 270, 1}, {205, 346, 2}, {322, 244, 3}, {298, 380, 4}, {262, 348, 5}, {92, 254, 6}, {193, 388, 7}};
        if (s.hour > 15 || s.day == 358) for (const auto& w : bough) if (s.far_(w[0], w[1]) < 90) { const V3 p = s.at(w[0], w[1], 120); for (int i = 0; i < 7; ++i) { const float a = w[2] + .5f * float(i); s.pole(p + V3{-900 + 260.f * float(i), 0, 0}, p + V3{-600 + 260.f * float(i) + std::cos(a) * 700, 260 * roll(uint32_t(i)), std::sin(a) * 900}, 26 - 3.f * float(i % 4), 0x5A4632); } s.pole(p + V3{-1200, 0, -100}, p + V3{1100, 60, 60}, 60, 0x4E3C2A); for (int i = 0; i < 3; ++i) s.add(CONE, p + V3{-900 + 900.f * float(i), -120, 1100}); }
        return;
    }
    if (s.wind < .6f || s.rain > .45f) return;
    for (int i = 0; i < 40; ++i) {                             // papers, a hat, somebody's list
        const float l = 2.2f + 2 * roll(uint32_t(i)), q = std::fmod(float(std::fmod(s.t, 1000.)) + l * roll(uint32_t(i) + 70), l) / l;
        const uint32_t k = mix(uint32_t(i) * 77u + uint32_t(s.t / l + roll(uint32_t(i) + 70)) * 13u);
        const float x = s.ex + (roll(k) - .5f) * 16000 - s.from[0] * (q - .5f) * 15000, z = s.ez + (roll(k + 1) - .5f) * 16000 - s.from[1] * (q - .5f) * 15000;
        const float y = yearplace::floor(x, z) + 60 + 900 * roll(k + 2) * std::fabs(std::sin(q * 7 + float(i)));
        if (yearplace::built(x, z)) continue;
        if (Item* m = s.add(BOX, {x, y, z}, ry(q * 12 + float(i)) * rx(q * 17) * scale(i % 9 ? 95.f : 190.f, i % 9 ? 2.5f : 75.f, i % 9 ? 130.f : 190.f), i % 9 ? (i % 3 ? 0xF0EEE4u : 0xD8C8A0u) : 0x2A2A2Eu)) m->reach = 20000;
    }
}
void christmas_day(Stage& s) {                             // nobody about but the new bicycles
    if (!s.between(9.f, 15.6f)) return;
    int n = 0;
    for (const auto& c : yearplace::doors()) {
        const float d = std::hypot(c.x - s.ex, c.z - s.ez) / B;
        if (d > 40 || mix(c.seed + 811) % 11 || ++n > 7) continue;
        const V3 q = on_face(c, 0, 0, 1500);
        const float a = float(s.t) * .55f + float(n) * 2;
        const V3 p{q.x + std::cos(a) * 700, 0, q.z + std::sin(a) * 700};
        if (yearplace::built(p.x, p.z)) continue;
        const V3 f{p.x, yearplace::floor(p.x, p.z), p.z};
        const float yaw = std::atan2(-std::sin(a), std::cos(a));
        s.prop("bicycle", f, yaw, 0xFF000000u | kBright[n % 6], uint32_t(n), 0, .8f);
        s.person(n % 2 ? "boy" : "girl", 4200 + uint32_t(n), f + V3{0, 60, 0}, yaw, city::ActSit);
        const V3 w = on_face(c, 200, 0, 420);
        s.person("man", 4220 + uint32_t(n), {w.x, yearplace::floor(w.x, w.z), w.z}, folk_yaw(c.yaw), n % 2 ? city::ActLaugh : city::ActStand);
    }
}
void dip(Stage& s) {                                       // Boxing Day, eleven: in, a scream, out
    if (!s.between(10.f, 12.f) || s.far_(338, 55) > 140) return;
    if (s.b) a_board(s, s.at(332, 60), kPi / 2, 3, L"*THE DIP|11.00|_The council|_advises against");
    const float t = (s.hour - 11) * 180;                       // seconds of ours since the whistle
    for (int i = 0; i < 34; ++i) {
        const float v = 46 + .55f * float(i), start = 334.5f + (v - 40) * .08f, go = t * (2.3f + 1.2f * roll(uint32_t(i))) * M_ / B, turn_ = 6.5f + 2.5f * roll(uint32_t(i) * 3);
        const float x = t < 0 ? 0 : go < turn_ ? go : (std::max)(0.f, 2 * turn_ - go);
        const V3 p = s.at(start + x, v);
        const bool run = t > 0 && x > .01f;
        s.person(i % 3 == 0 ? "youngwoman" : i % 3 == 1 ? "man" : "oldman", 4300 + uint32_t(i), {p.x, (std::max)(p.y, tide::sea(p.x,p.z) - 420), p.z}, go < turn_ ? kPi / 2 : -kPi / 2, run ? city::ActRun : t < 0 ? city::ActWait : city::ActLaugh, 0, go * B / M_);
    }
    s.crowd(40, 332.5f, 56, 5, 345, 56, 4350, [&](int i, V3 p, float yaw) { s.person(kAnybody[i % 8], 4350 + uint32_t(i), p, yaw, i % 2 ? city::ActLaugh : city::ActPoint); });
    if (t > 0 && t < 26) { s.noise("shout", s.at(341, 55), .5f, 1.3f, 191); s.noise("laugh", s.at(333, 55), 1, 1.2f, 192); }
}
void last_night(Stage& s) {                                // 31 December: the quay at midnight. The horns are the city's own (city_sound.cpp); here are the lights
    const float h = s.day == 0 ? s.hour + 24 : s.hour;
    if (h < 21.5f || h > 25.f) return;
    s.crowd(90, 343, 183.2f, 11, 390, 200, 4400, [&](int i, V3 p, float yaw) { s.person(kAnybody[i % 8], 4400 + uint32_t(i), p, yaw, h > 24 && h < 24.3f ? (i % 3 ? city::ActLaugh : city::ActLookUp) : i % 4 == 1 ? city::ActTalk : i % 4 == 2 ? city::ActSmoke : city::ActStand); });
    if (s.b) a_board(s, s.at(338, 184), -.4f, 7, L"*GOOD NIGHT|500 kc/s|by hand|_at midnight");
    if (s.b || h < 24) return;
    // Every ship sends up what is out of date anyway: red flares that hang there, and lights the whole harbour with them.
    static const float ship[][2] = {{414, 278}, {410, 336}, {382, 229}, {458, 226}, {338, 253}, {352, 158}, {368, 156}, {384, 184}, {372, 220}, {430, 200}};
    const float t = (h - 24) * 180;
    if (t > 75) return;
    for (int i = 0; i < 10; ++i) for (int k = 0; k < 3; ++k) {
        const float at_ = 2.f + 6.f * float(k * 3) + 5 * roll(uint32_t(i * 3 + k)), a = t - at_;
        if (a < 0 || a > 24) continue;
        const float up = 11000 * (1 - std::exp(-a * 1.1f)) - 190 * a, l = (1 - ease((a - 17) / 7)) * (.86f + .14f * std::sin(float(s.t) * 21 + float(i)));
        const V3 p{ship[i][0] * B - s.from[0] * 160 * a + 1500 * (roll(uint32_t(i + k * 9)) - .5f), tide::water(ship[i][0],ship[i][1]) + 900 + up, ship[i][1] * B - s.from[1] * 160 * a};
        const uint32_t rgb = (i + k) % 5 == 4 ? 0xF4F4FF : (i + k) % 5 == 3 ? 0x60FF80 : 0xFF3020;
        s.light(p, 420, rgb, 2.4f * l, 900000); s.light(p, 5200, rgb, .22f * l, 900000); s.light({p.x, tide::sea(p.x,p.z) + 30, p.z}, 3600, rgb, .06f * l, 900000);
        for (int j = 1; j < 6; ++j) if (Item* m = s.add(SMOKE, p + V3{-s.from[0] * 260.f * float(j), 330.f * float(j), -s.from[1] * 260.f * float(j)}, ry(-toward(p, {s.ex, s.ey, s.ez})) * scale(-(300 + 190.f * float(j)), 300 + 190.f * float(j), 1), 0xB0A8A0)) { m->tint[3] = .30f * l * (1 - float(j) / 7); m->glow = rgb == 0xFF3020 ? 1.2f * l : .4f * l; m->seed = float(j); m->reach = 500000; }
    }
}
void museum(Stage& s) {                                    // the toll house at the bridge's head: open from Thursday to Sunday
    const V3 p = s.at(195.6f, 262.6f);
    if (s.far_(195.6f, 262.6f) > 160) return;
    const float yaw = 1.95f;                                  // its door looks at the bridge
    if (!s.b) return;
    const bool here_ = g_museum_drawn;                        // rooms.trr has it before us, walls and all
    if (Item* q = here_ ? nullptr : s.add(TOLLHOUSE, p, face(yaw))) { q->reach = 260000; q->glow = s.lamps > .2f ? 1.6f : .05f; }        // (of its lantern only: LAMP)
    s.soft(p, 3300, 3300, yaw, .45f);
    s.solid.push_back({p.x, p.z, 1210, p.y, true});
    if (s.lamps > .2f && !here_) s.light(p + V3{0, 2290, 0}, 900, 0xFFC870, .35f);
    if (s.far_(195.6f, 262.6f) > 60) return;
    const Mat m = face(yaw);
    if (!here_) s.add(TWO, p + m.turn({0, 1118, 1130}), m * scale(560, 120, 12), 0xFFFFFF, bill(7, L"*TOLL HOUSE MUSEUM", 512, 110));
    const bool open = s.week >= 3 && s.between(10.f, 16.f);
    if (!here_) s.add(TWO, p + m.turn({-420, 640, 1100}), m * scale(180, 250, 8), 0xFFFFFF, bill(1, open ? L"*OPEN|mind|the step" : L"*SHUT|Thurs - Sun|10 till 4"));
    a_board(s, p + m.turn({820, 0, 1750}), yaw, 1, L"*TIE THIS|to one thing|you would want|*KEPT");
}

#include "year_tags.inl"
#include "year_fame.inl"
#include "year_months.inl"
#include "year_moments.inl"

std::vector<Spot_> scopes_today(const Stage& s) {
    std::vector<Spot_> o{tag_spots()[size_t(kTags - 1)]};
    if (s.day >= on(3, 12) && s.day <= on(4, 24) && s.night > .45f) { const V3 way = comet_way(s); const float yaw = std::atan2(way.x, way.z); o.push_back({s.at(192.6f, 234.3f), yaw, true}); o.push_back({s.at(300, 384), yaw, true}); }
    if (s.day == on(9, 16) && s.between(18.6f, 22.f)) o.push_back({s.at(341, 182.2f), float(almanac::moon_sight(almanac::julian(s.day, s.hour)).az), true});
    return o;
}

#include "winter_show.inl" // JOY winter
const Event kEvent[] = {
    {0,364,"rink",rink}, {0,364,"thaw",thaw}, // JOY winter
    {0, 364, "her-name", her_name}, {0, 364, "glass", shop_glass}, {0, 364, "stands", stands}, {0, 364, "moments", street_moments}, {on(5, 15), on(9, 28), "baskets", hanging_baskets}, {on(1, 6), on(11, 9), "banners", banners}, {on(11, 22), 364, "carols", market_tree}, {0, 364, "her-bills", her_bills}, {0, 364, "half-past-six", her_on_the_news}, {0, 364, "tags", tags}, {0, 364, "tuesday", tuesday}, {0, 364, "room", museum_room}, {0, 364, "flags", flags}, {0, 364, "washing", washing}, {0, 364, "haze", lamp_haze}, {0, 364, "harbour", harbour_lights}, {0, 364, "clocks", shop_clocks}, {0, 364, "museum", museum},
    {1, 5, "sledges", sledges}, {4, 11, "trees-out", trees_out}, {on(2, 1), on(2, 28), "draw", the_draw}, {on(2, 6), on(2, 9), "ox", year_of_the_ox}, {on(2, 11), on(2, 11), "pancakes", pancakes},
    {on(2, 13), on(4, 30), "sea-toys", from_the_sea}, {on(2, 13), on(2, 14), "valentine", valentine}, {on(3, 6), on(3, 9), "mothers", mothers}, {on(3, 14), on(3, 14), "bath", bath_man},
    {on(3, 17), on(5, 9), "posters", posters}, {on(3, 24), on(3, 24), "eaten-moon", eaten_moon}, {on(3, 12), on(4, 24), "comet", look_up}, {0, on(3, 29), "retuners", retuners}, {on(3, 10), on(4, 20), "five", channel_five},
    {on(3, 31), on(4, 2), "railway", old_railway}, {on(4, 1), on(4, 2), "fools", all_fools}, {on(4, 30), on(5, 1), "polling", polling}, {on(5, 1), on(5, 2), "count", the_count}, {on(5, 2), on(5, 3), "after", morning_after},
    {on(5, 5), on(5, 5), "maypole", maypole_}, {on(5, 9), on(5, 17), "eggs", one_each}, {on(5, 11), on(5, 17), "season", season_ends}, {on(5, 26), on(5, 26), "ducks", ducks}, {on(6, 2), on(6, 7), "bank", bank},
    {on(5, 19), on(6, 20), "exams", exams}, {on(6, 25), on(6, 29), "fair", fair}, {on(6, 30), on(6, 30), "five-o-clock", five_o_clock}, {on(7, 4), on(7, 5), "mars", mars}, {on(7, 19), on(7, 20), "regatta", regatta},
    {on(7, 23), on(7, 23), "break-up", break_up}, {on(7, 24), on(9, 2), "chalk", chalk_streets}, {on(8, 1), on(8, 1), "letter", new_letter}, {0, 364, "beach", strand::show},
    {on(8, 25), on(8, 25), "castles", sandcastles}, {on(8, 31), on(9, 6), "quiet", quiet_week}, {on(9, 1), on(9, 30), "two-sizes", two_sizes}, {on(7, 24), on(9, 6), "back-to-school", back_to_school},
    {on(9, 16), on(9, 16), "dark-moon", dark_moon}, {on(9, 16), on(9, 16), "blind-man", blind_man}, {on(9, 21), on(9, 21), "long-race", long_race}, {on(10, 4), on(10, 5), "harvest", harvest}, {on(10, 8), on(12, 6), "leaves", fallen_leaves}, {on(10, 30), on(10, 30), "lamps", lamps_on_steps},
    {on(10, 31), on(10, 31), "halloween", halloween}, {on(10, 25), on(11, 5), "guy", penny_for_the_guy}, {on(11, 5), on(11, 5), "bonfire", bonfire}, {on(10, 28), on(11, 9), "gardens", back_gardens}, {on(11, 1), on(11, 11), "poppies", poppies},
    {on(11, 8), on(11, 9), "closedown", last_closedown}, {on(11, 10), 364, "christmas", christmas}, {0, 5, "christmas", christmas}, {on(11, 10), on(11, 21), "ladder", council_ladder}, {on(12, 6), on(12, 24), "doll", the_doll},
    {on(12, 15), on(12, 20), "ribs", last_ribs}, {on(12, 12), on(12, 20), "post", last_post}, {on(12, 21), on(12, 21), "lanterns", lantern_walk}, {357, 358, "gale", gale}, {358, 358, "christmas-day", christmas_day}, {359, 359, "dip", dip},
    {364, 364, "last-night", last_night}, {0, 0, "last-night", last_night}};
