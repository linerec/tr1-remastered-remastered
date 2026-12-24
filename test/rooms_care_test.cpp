// The front desk of the police and casualty (src/city_rooms_care.cpp) against the real play::Play, without the game and without a
// picture: everything one can do there from beginning to end, with no key and with all of them, the night in the cell as the
// town asks for it, and every line that is said in both languages. Run from the root of the repository.
#define CARE_ALONE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>
#include "../src/city_rooms_play.cpp"
#include "../src/city_rooms_care.cpp"
using namespace trmod;
using namespace trmod::city;
namespace trmod {
HMODULE g_base_module = nullptr;
namespace roomgl { int picture(int, int) { static int n = 0; return n++; } void repaint(int, const uint32_t*) {} }
}

// What the furniture leaves for the game: the uses (a reach) and the marks (below -500: -1000 minus their yaw in degrees) of
// laras_home/city/places_care.py, metres of the room. Made by a script: a room that has been moved about wants a new table.
struct Spot { int room; const char* name; float x, y, z, reach; };
static const Spot kSpots[] = {
    {0, "pd_step", -2.200f, -0.021f, 1.250f, -1180.00f},
    {0, "pd_lost", 3.300f, 1.100f, -2.200f, 1.15f},
    {0, "pd_hinge", 5.230f, 0.000f, -9.910f, -910.00f},
    {0, "pd_wall", 7.705f, 1.400f, -10.650f, -1000.00f},
    {0, "pd_cell", 8.310f, 0.000f, -8.770f, -897.00f},
    {0, "cell", 8.310f, 0.000f, -8.770f, -897.00f},
    {0, "pd_bunk", 8.410f, 0.600f, -10.270f, -910.00f},
    {0, "pd_cot", 7.280f, 1.000f, -9.850f, 1.05f},
    {0, "pd_counter", -1.100f, 0.000f, -4.330f, -1180.00f},
    {0, "pd_bell", -0.730f, 1.093f, -5.369f, -1000.00f},
    {0, "pd_tray", -1.170f, 1.093f, -5.398f, -1000.00f},
    {0, "pd_kell", -1.350f, 1.100f, -6.870f, 11.90f},
    {0, "pd_hand", -1.300f, 1.000f, -5.130f, 1.25f},
    {0, "pd_bellpush", -0.400f, 1.000f, -5.230f, 0.95f},
    {0, "pd_clock", 1.000f, 3.400f, -5.700f, -1000.00f},
    {0, "pd_radio", 3.130f, 1.100f, -11.150f, -910.00f},
    {0, "pd_want0", -8.714f, 2.080f, -3.165f, -1090.00f},
    {0, "pd_want1", -8.714f, 2.160f, -3.575f, -1090.00f},
    {0, "pd_want2", -8.714f, 2.080f, -3.985f, -1090.00f},
    {0, "pd_want3", -8.714f, 2.160f, -4.395f, -1090.00f},
    {0, "pd_want4", -8.714f, 2.080f, -4.805f, -1090.00f},
    {0, "pd_want5", -8.714f, 2.160f, -5.215f, -1090.00f},
    {0, "pd_board", -7.950f, 1.500f, -4.190f, 1.25f},
    {0, "pd_drop", -6.100f, 0.500f, -1.300f, 1.05f},
    {0, "pd_floor", -6.100f, 0.002f, -0.980f, -1020.00f},
    {0, "pd_leaving", -1.200f, 1.000f, -0.600f, -400.00f},
    {0, "pd_lost0", 6.760f, 1.240f, -3.680f, -910.00f},
    {0, "pd_lost1", 6.760f, 1.240f, -3.320f, -910.00f},
    {0, "pd_lost2", 6.760f, 1.240f, -2.920f, -910.00f},
    {0, "pd_lost3", 6.760f, 1.240f, -2.460f, -910.00f},
    {0, "pd_lost4", 6.760f, 1.240f, -2.020f, -910.00f},
    {0, "pd_lost5", 6.760f, 1.240f, -1.380f, -910.00f},
    {0, "pd_lost6", 6.760f, 0.540f, -3.420f, -910.00f},
    {0, "pd_lost7", 6.760f, 0.540f, -2.660f, -910.00f},
    {0, "pd_lost8", 6.760f, 0.540f, -1.880f, -910.00f},
    {0, "pd_lost9", 6.760f, 0.540f, -1.250f, -910.00f},
    {0, "pd_fresh", 6.760f, 1.121f, -0.880f, -910.00f},
    {0, "pd_shelf", 6.760f, 1.120f, -2.300f, -910.00f},
    {1, "cs_step", -2.190f, -0.106f, 1.000f, -1180.00f},
    {1, "cs_bay", -10.720f, -0.106f, 1.500f, -1180.00f},
    {1, "cs_number", -2.890f, 3.610f, -6.773f, -1000.00f},
    {1, "cs_clock", -0.900f, 3.550f, -6.891f, -1000.00f},
    {1, "cs_ticket", -4.700f, 1.100f, -4.150f, 1.05f},
    {1, "cs_drum", -4.780f, 1.030f, -4.350f, -1020.00f},
    {1, "cs_seat", -0.520f, 0.440f, -2.920f, -1180.00f},
    {1, "cs_wait", -0.520f, 0.900f, -3.350f, 0.95f},
    {1, "cs_tank", 3.630f, 0.815f, -2.750f, -910.00f},
    {1, "cs_air", 3.750f, 0.835f, -3.310f, -910.00f},
    {1, "cs_fish", 2.850f, 1.100f, -2.750f, 0.95f},
    {1, "cs_nozzle", 4.750f, 0.378f, -6.240f, -1000.00f},
    {1, "cs_coin", 5.080f, 1.100f, -6.250f, -1000.00f},
    {1, "cs_vend", 4.750f, 1.100f, -5.820f, 0.95f},
    {1, "cs_tube", 7.620f, 2.720f, -6.100f, -942.00f},
    {1, "cs_telly", 7.620f, 2.720f, -6.100f, -400.00f},
    {1, "cs_talk", 0.350f, 1.100f, -9.000f, 11.90f},
    {1, "cs_film", -8.393f, 1.590f, -8.790f, -1090.00f},
    {1, "cs_films", -7.650f, 1.200f, -8.450f, 1.05f},
    {1, "cs_couch", -1.150f, 0.740f, -12.450f, -1000.00f},
    {1, "cs_treat", -1.050f, 1.000f, -11.100f, 1.30f},
    {1, "cs_name", 1.550f, 0.770f, -11.350f, -1000.00f},
    {1, "cs_bed", 1.550f, 0.740f, -13.030f, -1000.00f},
    {1, "cs_bedside", 2.570f, 0.000f, -12.130f, -888.00f},
    {1, "cs_visit", 2.100f, 1.000f, -11.200f, 1.25f},
    {1, "cs_snore", 4.250f, 1.000f, -12.650f, -1000.00f},
    {1, "cs_boots", 4.450f, 0.900f, -9.800f, 0.95f},
    {1, "cs_donor", 7.780f, 0.980f, -11.070f, -1000.00f},
    {1, "cs_table", 7.060f, 0.631f, -8.930f, -1000.00f},
    {1, "cs_plate", 6.980f, 0.631f, -8.870f, -1000.00f},
    {1, "cs_blood", 7.230f, 1.000f, -10.250f, 1.00f},
    {1, "cs_biscuit", 6.960f, 0.800f, -8.480f, 0.85f},
};
static const char* const kModels[] = {"cs_beads", "cs_bin", "cs_biscuit", "cs_biscuits", "cs_blocks", "cs_boxes", "cs_bubble", "cs_chairlet", "cs_crutches", "cs_cup", "cs_curtail", "cs_drip", "cs_fish0", "cs_fish1", "cs_fish2", "cs_fish3", "cs_flowers", "cs_globe", "cs_grapes", "cs_lamp", "cs_leaflets", "cs_magazines", "cs_monitor", "cs_post", "cs_soup", "cs_steel", "cs_stream", "cs_tea", "cs_teddy", "cs_telly", "cs_trolley", "cs_truck", "cs_water", "cs_whale", "cs_wheelchair", "d_hand_h", "d_hand_m", "pd_bike", "pd_bluelamp", "pd_cage", "pd_case", "pd_celldoor", "pd_chair", "pd_clock", "pd_cone", "pd_cup", "pd_deskbell", "pd_disc", "pd_drawers", "pd_fiddle", "pd_flask", "pd_glasses", "pd_glove", "pd_gnome", "pd_harp", "pd_helmet", "pd_keys", "pd_leg", "pd_libbook", "pd_mug", "pd_nick", "pd_pike", "pd_rabbit", "pd_shoe", "pd_swan", "pd_tag", "pd_tag0", "pd_tag1", "pd_tag2", "pd_tag3", "pd_tag4", "pd_tag5", "pd_tag6", "pd_tag7", "pd_tag8", "pd_tag9", "pd_teeth", "pd_tray", "pd_tuba", "pd_whale"};
struct R { const char* name; float w, d, h; };
static const R kR[2] = {{"police_desk", 17.5f, 13.f, 3.95f}, {"casualty", 17.f, 13.2f, 4.35f}};

static int failed = 0;
static void check(bool ok, int line, const char* what, const std::string& more = "") { if (!ok && ++failed < 40) printf("FAILED line %d: %s %s\n", line, what, more.c_str()); }
#define CHECK(x, more) check((x), __LINE__, #x, more)

template <class T> static void section(std::vector<uint8_t>& raw, int k, const char* tag, const std::vector<T>& v) {
    struct { char tag[4]; uint32_t stride; uint64_t at, size; } s;
    memcpy(s.tag, tag, 4);
    while (raw.size() % 16) raw.push_back(0);
    s.stride = sizeof(T); s.at = raw.size(); s.size = v.size() * sizeof(T);
    raw.insert(raw.end(), reinterpret_cast<const uint8_t*>(v.data()), reinterpret_cast<const uint8_t*>(v.data() + v.size()));
    memcpy(raw.data() + 32 + sizeof s * size_t(k), &s, sizeof s);
}
static rooms::File two_rooms() {
    std::vector<rooms::Plan> plan(2);
    std::vector<rooms::Use> use;
    std::vector<rooms::Model> model;
    for (int r = 0; r < 2; ++r) {
        strncpy_s(plan[size_t(r)].name, kR[r].name, _TRUNCATE);
        plan[size_t(r)].uses[0] = uint32_t(use.size());
        for (const Spot& s : kSpots) if (s.room == r) {
            rooms::Use u = {};
            memcpy(u.name, s.name, (std::min)(sizeof u.name, strlen(s.name)));
            u.p[0] = s.x; u.p[1] = s.y; u.p[2] = s.z; u.reach = s.reach;
            use.push_back(u);
        }
        plan[size_t(r)].uses[1] = uint32_t(use.size()) - plan[size_t(r)].uses[0];
    }
    for (const char* m : kModels) { rooms::Model q = {}; memcpy(q.name, m, (std::min)(sizeof q.name, strlen(m))); model.push_back(q); }
    rooms::File f;
    f.raw.assign(32 + 3 * 24, 0);
    f.count = 3;
    section(f.raw, 0, "PLAN", plan); section(f.raw, 1, "USES", use); section(f.raw, 2, "MODL", model);
    return f;
}

static float now_ = 0;
static std::set<std::string> said, heard;
static void tick(play::Play& p, const R& r, bool press, uint32_t fresh) {
    p.step(press, fresh, fresh, 1 / 30.f);
    now_ += 1 / 30.f;
    for (const auto& q : p.said) said.insert(q.first);
    for (const auto& q : p.sounds) { heard.insert(q.name); for (float v : q.p) CHECK(v == v && std::fabs(v) < 20, q.name); }
    p.said.clear(); p.sounds.clear();
    std::vector<roomgl::Extra> e;
    std::vector<roomgl::Screen> s;
    p.show(e, s);
    play::dress(0, r.name, 12, p.day, now_, e);
    for (const auto& q : e) {
        CHECK(q.model >= 0 && std::fabs(q.p[0]) < r.w && q.p[1] > -.3f && q.p[1] < r.h && q.p[2] < 0 && q.p[2] > -.4f - r.d, "a thing outside the room");
        CHECK(std::fabs(q.q[0] * q.q[0] + q.q[1] * q.q[1] + q.q[2] * q.q[2] + q.q[3] * q.q[3] - 1) < .01f, "a turn that is none");
    }
    CHECK(e.size() < 90, "too many things");
    float a[3], b[3];
    if (p.view(a, b)) {
        CHECK(std::fabs(a[0]) < r.w * .5f && a[1] > .1f && a[1] < r.h && a[2] < -.3f && a[2] > -.35f - r.d, std::string("her eyes are outside: ") + r.name);
        CHECK(std::hypot(b[0] - a[0], std::hypot(b[1] - a[1], b[2] - a[2])) > .1f, "she looks into her own eye");
    }
}
static const float* at(int room, const std::string& name) {
    static float p[3];
    for (const Spot& s : kSpots) if (s.room == room && name == s.name) { p[0] = s.x; p[1] = s.y; p[2] = s.z; return p; }
    CHECK(false, "no use " + name);
    return p;
}
static void walk_off(play::Play& p, const R& r) { for (int j = 0; p.busy() && j < 30 * 8; ++j) tick(p, r, false, j % 15 == 0 ? 1u << (j / 15 % 2) : 0u); }

// Is she herself in the picture that is shown as what she sees? She stands where the town has put her, whatever her eyes do; so close to them she is not drawn.
static bool in_the_way(const float* from, const float* look, float x, float z) {
    if (std::hypot(from[0] - x, from[2] - z) < .40f) return false;
    float f[3] = {look[0] - from[0], look[1] - from[1], look[2] - from[2]};
    const float l = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    for (float& v : f) v /= l;
    float r[3] = {-f[2], 0, f[0]};
    const float k = (std::max)(1e-4f, std::hypot(r[0], r[2]));
    for (float& v : r) v /= k;
    const float u[3] = {r[1] * f[2] - r[2] * f[1], r[2] * f[0] - r[0] * f[2], r[0] * f[1] - r[1] * f[0]};
    for (float h = .1f; h < 1.75f; h += .15f) for (int c = 0; c < 8; ++c) {
        const float d[3] = {x + .27f * std::cos(c * .7854f) - from[0], h - from[1], z + .27f * std::sin(c * .7854f) - from[2]};
        const float ahead = d[0] * f[0] + d[1] * f[1] + d[2] * f[2], side = d[0] * r[0] + d[1] * r[1] + d[2] * r[2], up = d[0] * u[0] + d[1] * u[1] + d[2] * u[2];
        if (ahead > .05f && std::fabs(side) < 1.118f * ahead && std::fabs(up) < .629f * ahead) return true;
    }
    return false;
}

static void night(play::Play& p) {
    const R& r = kR[0];
    for (int way = 0; way < 4; ++way) {                     // no key, any key, all keys, and nobody who calls the morning
        now_ = 0;
        p.lara[2] = -9.4f;
        care::lock_up();
        float slept = -1, up = -1, seen_ = -1;
        for (int i = 0; i < 30 * 200 && up < 0; ++i) {
            tick(p, r, way && rand() % 30 == 0, way == 2 ? 1u << rand() % 4 : 0u);
            float a[3], b[3];
            const float* const her = at(0, "pd_cell");
            if (p.view(a, b) && in_the_way(a, b, her[0], her[2])) { if (seen_ < 0) seen_ = now_; }
            if (care::asleep() && slept < 0) slept = now_;
            if (slept >= 0 && way != 3 && now_ > slept + 3 && care::asleep()) care::morning();
            CHECK(!care::returned() || up >= 0, "her things came too early");
            if (slept >= 0 && !p.busy() && now_ > slept + 1) up = now_;
        }
        printf("a night, way %d: asleep after %.1f s, on her feet after %.1f s\n", way, slept, up);
        CHECK(seen_ < 0, "she sees herself in the cell after " + std::to_string(seen_) + " s");
        CHECK(slept > 0 && slept < 45 && up > 0 && up < 80, "she is stuck in the cell");
        CHECK(play::desk.door.load() > .99f, "the door is not open");
        if (way % 2 == 0) { p.start("pd_hand", at(0, "pd_hand")); for (int i = 0; i < 150; ++i) tick(p, r, false, 0); }      // she signs
        else { p.lara[2] = -.6f; for (int i = 0; i < 5; ++i) tick(p, r, false, 0); p.lara[2] = -4; }                        // or walks out
        CHECK(care::returned(), "her things did not come back");
        CHECK(!care::returned(), "her things came back twice");
    }
    care::lock_up();                                        // a game loaded in the middle of it: the cell is empty, and the town is told
    p.enter(-1, "");
    std::vector<roomgl::Extra> e;
    for (int i = 0; i < 400; ++i) play::dress(0, "police_desk", 12, 101, float(i), e);
    CHECK(care::returned(), "a night nobody spends");
    p.enter(0, "police_desk");
    care::fine(12, L"x", L"x"); care::fine(12, L"x", L"x");
    CHECK(!care::fine_paid(), "paid before she came");
    p.start("pd_hand", at(0, "pd_hand"));
    for (int i = 0; i < 150; ++i) {                         // the town says every second that it is open, until it has heard that it is paid
        tick(p, r, false, 0);
        if (i % 30 == 29) care::fine(12, L"x", L"x");
    }
    CHECK(care::fine_paid() && !care::fine_paid(), "a fine is paid once");
    CHECK(!care::g_pounds, "paid, and still asked for");
    care::fine(5, L"x", L"x");
    care::lock_up();                                        // a night there settles it: the town has struck it off by then
    CHECK(!care::g_pounds, "a night, and the fine besides");
    care::g_night = care::Free;
    std::string s;                                          // the police look for her: at the counter she may say it, or not
    CHECK(care::test("sought", s) && play::can_give_up(p), "sought");
    for (int way = 0; way < 3; ++way) {                     // she waits, she walks on, she says it
        play::desk.found = 0;
        CHECK(p.start("pd_hand", at(0, "pd_hand")), "the counter");
        int i = 0;
        for (; i < 30 * 20 && p.busy(); ++i) tick(p, r, way == 2 && i == 40, way == 1 && i == 40 ? 1u : 0u);
        CHECK(!p.busy() && play::can_give_up(p) == (way < 2), "nobody says it for her, and once is enough");
    }
}
static void casualty_hours(play::Play& p) {
    const R& r = kR[1];
    p.day = 170; p.enter(-1, ""); p.enter(1, r.name);
    care::g_health = 400;
    for (int i = 0; i < 30; ++i) tick(p, r, false, 0);
    now_ = 0;
    p.start("cs_treat", at(1, "cs_treat")); tick(p, r, false, 0);
    CHECK(!p.busy(), "nobody is treated without a number");
    p.start("cs_ticket", at(1, "cs_ticket"));
    while (p.busy() && now_ < 20) tick(p, r, false, 0);
    p.start("cs_wait", at(1, "cs_wait"));
    while (p.busy() && now_ < 200) tick(p, r, false, 0);
    printf("a number: called after %.1f s", now_);
    CHECK(now_ > 20 && now_ < 90, "the wait");
    p.start("cs_treat", at(1, "cs_treat"));
    const float t = now_;
    while (p.busy() && now_ < 300) tick(p, r, false, 0);
    printf(", treated in %.1f s\n", now_ - t);
    CHECK(now_ - t > 8 && now_ - t < 20, "the treatment");
    uint32_t c = 0;
    care::patient(7, L"x", L"x", L"x");
    p.start("cs_visit", at(1, "cs_visit"));
    for (int i = 0; i < 900 && p.busy(); ++i) tick(p, r, i % 60 == 50, 0);
    CHECK(care::visited(c) && c == 7 && !care::visited(c), "a visit counts once");
    care::patient(~0u, L"", L"", L"");
}

// The corners chance does not find: all of a shelf, the second time on one day, too pale, quite well.
static void start(play::Play& p, int room, const char* what) { CHECK(p.start(what, at(room, what)), std::string("cannot be started: ") + what); tick(p, kR[room], false, 0); }
static void sit_out(play::Play& p, int room, float most, float press_every = 0) {
    for (int i = 1; p.busy() && i < int(most * 30); ++i) tick(p, kR[room], press_every > 0 && i % int(press_every * 30) == 0, 0);
}
static void corners_of_the_station(play::Play& p) {
    const R& r = kR[0];
    p.enter(-1, ""); p.enter(0, r.name); p.lara[2] = -4;
    for (const char* what : {"pd_lost", "pd_board"}) {      // once round, and round again for whom the police look for
        for (int wanted = 0; wanted < 2; ++wanted) {
            care::g_sought = wanted != 0;
            start(p, 0, what);
            for (int i = 0; i < 11 * 12; ++i) tick(p, r, false, i % 12 == 6 ? 8u : 0u);
            walk_off(p, r);
        }
        care::g_sought = false;
    }
    start(p, 0, "pd_cot");
    for (int i = 0; i < 30 * 12; ++i) tick(p, r, i % 45 == 40, 0);
    walk_off(p, r);
}
static void corners_of_casualty(play::Play& p) {
    const R& r = kR[1];
    p.enter(-1, ""); p.enter(1, r.name); p.lara[2] = -4;
    for (int i = 0; i < 4; ++i) {                           // three times hurt, once well: number, chair, couch
        const bool well = i == 3;
        care::g_health = int16_t(well ? 1000 : 120 + 200 * i);
        start(p, 1, "cs_ticket"); sit_out(p, 1, 20);
        start(p, 1, "cs_wait"); sit_out(p, 1, 200);
        start(p, 1, "cs_treat"); sit_out(p, 1, 60);
        CHECK(care::g_health == 1000, "treated, and still at " + std::to_string(care::g_health));
        for (int k = 0; k < 60; ++k) tick(p, r, false, 0);
    }
    p.day += 200;                                           // long after she gave blood last
    care::g_health = 300; start(p, 1, "cs_blood"); CHECK(!p.busy(), "too pale to give blood");
    care::g_health = 1000; start(p, 1, "cs_blood");
    for (int i = 0; i < 30 * 5; ++i) tick(p, r, false, i == 30 * 4 ? 1u : 0u);
    CHECK(!p.busy() && care::g_health == 1000, "she may change her mind");
    for (int day = 0; day < 2; ++day) {                     // given, asked again the same day, and the day after
        start(p, 1, "cs_blood"); CHECK(p.busy() == (day == 0), "twelve weeks between"); sit_out(p, 1, 40);
        CHECK(care::g_health == 960, "it costs a little");
        if (!day) { start(p, 1, "cs_blood"); CHECK(!p.busy(), "twice on one day"); ++p.day; }
    }
    care::g_health = 400;
    for (int i = 0; i < 6; ++i) { start(p, 1, "cs_vend"); sit_out(p, 1, 60); }       // every button
    for (int i = 0; i < 5; ++i, ++p.day) {                  // five days at the bed
        care::patient(7, L"x", L"x", L"x");
        start(p, 1, "cs_visit"); sit_out(p, 1, 30, 1.5f);
        CHECK(!p.busy(), "a visit ends");
        uint32_t c; care::visited(c);
    }
    care::patient(~0u, L"", L"", L"");
}

// key|English|Korean, and nothing said that is not there; nor anything there that is never said: such a thing gives up in begin(), and nobody notices.
static void words() {
    std::ifstream in("laras_home/city/rooms_words_care.txt", std::ios::binary);
    CHECK(in.good(), "run me from the root of the repository");
    std::set<std::string> known;
    std::string l;
    while (std::getline(in, l)) {
        if (l.empty() || l[0] == '#') continue;
        const size_t a = l.find('|'), b = a == std::string::npos ? a : l.find('|', a + 1);
        CHECK(b != std::string::npos && b > a + 1 && b + 1 < l.size(), l.substr(0, 30));
        if (b == std::string::npos) continue;
        const std::string k = l.substr(0, a), en = l.substr(a + 1, b - a - 1), ko = l.substr(b + 1);
        CHECK(known.insert(k).second, "twice: " + k);
        CHECK(l.find('|', b + 1) == std::string::npos && l.back() != '\r', k);
        CHECK((en.find("{t}") == std::string::npos) == (ko.find("{t}") == std::string::npos), "{t} in one language only: " + k);
        CHECK((en.find("{use}") == std::string::npos) == (ko.find("{use}") == std::string::npos), "{use} in one language only: " + k);
        for (const std::string* q : {&en, &ko}) for (size_t i = q->find('E'); i != std::string::npos; i = q->find('E', i + 1)) {      // a key has no name of its own
            const auto letter = [&](size_t j) { return j < q->size() && isalpha(uint8_t((*q)[j])); };
            CHECK((i && letter(i - 1)) || letter(i + 1), "a key by its letter: " + k);
        }
        CHECK(ko.find("\xEB\x8B\xB9\xEC\x8B\xA0") == std::string::npos, "the narrator says \"you\" to her: " + k);
        bool korean = false;
        for (unsigned char c : ko) korean |= c >= 0xEA && c <= 0xED;      // the first byte of a syllable
        CHECK(korean || en == "{t}", "not in Korean: " + k);
    }
    for (const auto& s : said) CHECK(known.count(s), "no words for " + s);
    for (const Spot& s : kSpots) if (s.reach > 0) CHECK(known.count(std::string("do_") + s.name), std::string("no prompt for ") + s.name);
    for (const auto& k : known) if (!k.compare(0, 3, "pd_") || !k.compare(0, 3, "cs_")) CHECK(said.count(k), "never said: " + k);
    std::ifstream py("laras_home/city/sound_rooms_care.py", std::ios::binary);
    CHECK(py.good(), "no list of sounds");
    while (std::getline(py, l)) if (!l.compare(0, 8, "@sound('")) { const std::string k = l.substr(8, l.find('\'', 8) - 8); CHECK(heard.count(k), "never heard: " + k); }
    printf("%d lines in two languages, %d of them said here, %d sounds\n", int(known.size()), int(said.size()), int(heard.size()));
}

int main() {
    const rooms::File f = two_rooms();
    play::open({}, f);
    for (int k = 0; k < 2; ++k) {
        const R& r = kR[k];
        std::vector<std::string> all;
        for (const Spot& s : kSpots) if (s.room == k && s.reach > 0) all.push_back(s.name);
        play::Play p;
        p.day = 100; p.hour = 14; p.lara[2] = -4;
        p.enter(k, r.name);
        for (const auto& n : all) {                         // each by itself, longer than anybody has patience; then a step away
            CHECK(p.start(n, at(k, n)), "cannot be started: " + n);
            for (int i = 0; p.busy() && i < 30 * 200; ++i) tick(p, r, false, 0);
            walk_off(p, r);
            CHECK(!p.busy(), "does not end: " + n);
        }
        srand(5);
        for (int run = 0; run < 400; ++run) {               // at random, with fingers on everything
            if (run % 40 == 0) { p.day += 1; p.enter(-1, ""); p.enter(k, r.name); }
            const auto& n = all[size_t(rand()) % all.size()];
            p.start(n, at(k, n));
            for (int i = rand() % 700; i > 0; --i) tick(p, r, rand() % 20 == 0, rand() % 25 == 0 ? 1u << rand() % 4 : 0u);
            walk_off(p, r);
            CHECK(!p.busy(), "holds her: " + n);
            for (int i = 0; i < 60; ++i) tick(p, r, false, 0);
        }
        printf("%s: %d things to do\n", r.name, int(all.size()));
        if (k == 0) night(p); else casualty_hours(p);
        if (k == 0) corners_of_the_station(p); else corners_of_casualty(p);
    }
    words();
    puts(failed ? "FAIL" : "ALL PASS");
    return failed ? 1 : 0;
}
