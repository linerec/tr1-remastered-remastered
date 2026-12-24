// From which room Home is drawn while a film's eye flies over it (src/film_home.h): open ground, a street with a roof of air above it,
// a house without a sky, two rooms in one place, and an eye far over all of them. With a GYM.PHD as argument the flights of
// laras_home/films/mansion.film go over the real rooms: no picture without a room, and no jumping to and fro.
#include "../src/film_home.h"
#include "../src/film.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace trmod;
static int g_bad = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); ++g_bad; } } while (0)

struct Made {
    std::vector<std::vector<uint8_t>> sectors;
    std::vector<film_home::Room> rooms;
    void add(int x, int z, int nx, int nz, bool open, int floor, int ceiling) {
        std::vector<uint8_t> s(size_t(nx * nz) * film_home::kStride);
        for (int i = 0; i < nx; ++i) for (int k = 0; k < nz; ++k) {
            uint8_t* const p = &s[size_t(k + i * nz) * film_home::kStride];
            const bool rim = !i || !k || i == nx - 1 || k == nz - 1;
            p[film_home::kFloorAt] = uint8_t(int8_t(rim ? film_home::kWall : floor));
            p[film_home::kCeilingAt] = uint8_t(int8_t(rim ? film_home::kWall : ceiling));
        }
        sectors.push_back(std::move(s));
        film_home::Room r;
        r.x = x * 1024; r.z = z * 1024; r.nx = nx; r.nz = nz; r.open = open;
        rooms.push_back(r);
    }
    void finish() { for (size_t i = 0; i < rooms.size(); ++i) rooms[i].sectors = sectors[i].data(); }
    int under(double x, double y, double z, int before = -1) const { return film_home::below(rooms.data(), int(rooms.size()), int(x * 1024), int(y), int(z * 1024), before); }
};

// The rooms of a TR1 level: only what the search needs.
struct Phd {
    std::vector<uint8_t> b; size_t o = 0; std::vector<film_home::Room> rooms;
    template <class T> T get() { T v{}; if (o + sizeof v > b.size()) { ok = false; return v; } memcpy(&v, &b[o], sizeof v); o += sizeof v; return v; }
    bool ok = true;
    explicit Phd(const char* path) {
        std::ifstream f(path, std::ios::binary);
        b.assign(std::istreambuf_iterator<char>(f), {});
        if (get<uint32_t>() != 0x20) { ok = false; return; }
        const uint32_t pages = get<uint32_t>();
        o += size_t(pages) * 65536 + 4;
        const uint16_t n = get<uint16_t>();
        std::vector<int16_t> other;
        std::vector<size_t> at;
        for (int i = 0; i < n && ok; ++i) {
            film_home::Room r;
            r.x = get<int32_t>(); r.z = get<int32_t>(); o += 8;
            const uint32_t words = get<uint32_t>(); o += size_t(words) * 2;
            const uint16_t doors = get<uint16_t>(); o += size_t(doors) * 32;
            r.nz = get<uint16_t>(); r.nx = get<uint16_t>();
            at.push_back(o); o += size_t(r.nz) * size_t(r.nx) * 8;
            o += 2;
            const uint16_t lights = get<uint16_t>(); o += size_t(lights) * 18;
            const uint16_t statics = get<uint16_t>(); o += size_t(statics) * 18;
            other.push_back(get<int16_t>());
            const uint16_t flags = get<uint16_t>();
            r.open = (flags & 0x100) && !(flags & 1);
            rooms.push_back(r);
        }
        if (!ok) return;
        for (int16_t k : other) if (k >= 0 && k < n) rooms[size_t(k)].open = false;
        twelve.resize(rooms.size());
        for (size_t i = 0; i < rooms.size(); ++i) {              // eight bytes in the file (fd, box, below, floor, above, ceiling), twelve in the engine
            const size_t c = size_t(rooms[i].nx) * size_t(rooms[i].nz);
            if (at[i] + c * 8 > b.size()) { ok = false; return; }
            twelve[i].resize(c * film_home::kStride);
            for (size_t k = 0; k < c; ++k) { twelve[i][k * 12 + film_home::kFloorAt] = b[at[i] + k * 8 + 5]; twelve[i][k * 12 + film_home::kCeilingAt] = b[at[i] + k * 8 + 7]; }
            rooms[i].sectors = twelve[i].data();
        }
    }
    std::vector<std::vector<uint8_t>> twelve;
};

// Visit each authored alternative, even those that would be skipped on this
// visit. Resolve the shot before sampling it: sync needs begin[] and lasts[].
static std::vector<films::Shot> flight_shots(const films::Shot& shot) {
    films::Film one;
    one.shots.push_back(shot);
    one.shots.front().when.clear();
    return films::resolve(one, [](const films::Cond& c) { return c.what == "first"; });
}

int main(int argc, char** argv) {
    {
        const auto phone = films::read("film t\nset home\nshot 9 10000\nwhen again\ncam 0 world 1 0 0 0 1 1 1\nsync .48 2 0\nsay a|dry|One.|One.\nsay b|dry|Two.|Two.\n");
        CHECK(phone.wrong.empty() && phone.shots.size() == 1);
        if (!phone.shots.empty()) {
            const auto result = flight_shots(phone.shots.front());
            CHECK(result.size() == 1 && result[0].begin.size() == 2 && result[0].lasts.size() == 2);
            if (!result.empty() && result[0].begin.size() == 2 && result[0].lasts.size() == 2)
                CHECK(std::fabs(films::part(result[0], float(result[0].begin[1])) - .48f) < 1e-5f);
        }
    }
    {
        // Replay the rendered eye between the two requested marks at a telephone cut.
        film_home::Cut cut;
        cut.aim(4, 37146, -1662, 50434, 0);
        CHECK(!cut.pending(37146, -1662, 50434, 0));
        cut.aim(5, 39094, -1766, 48277, 100);
        CHECK(cut.pending(37899, -1702, 49600, 110));
        cut.aim(5, 39094, -1766, 48277, 120);
        CHECK(cut.pending(38721, -1746, 48690, 125));
        CHECK(!cut.pending(39094, -1766, 48277, 140));
        cut.aim(5, 41000, -1766, 48277, 150);
        CHECK(!cut.pending(39800, -1766, 48277, 155));
        cut.aim(6, 38000, -1766, 48277, 200);
        CHECK(!cut.pending(39000, -1766, 48277, 265));
        // Flight to the desk insert, same shot. The interpolated camera
        // would pass through a chair for just one rendered frame.
        cut.aim(6,37463,-1779,48469,400,1);
        CHECK(!cut.pending(37463,-1779,48469,401));
        cut.aim(6,39042,-1844,48303,432,2);
        CHECK(cut.pending(38215,-1809,48390,444));
        CHECK(!cut.pending(39042,-1844,48303,455));
        cut.aim(6,38900,-1820,48308,465,2);
        CHECK(!cut.pending(38980,-1830,48304,466));
    }
    Made m;
    for (int i = 0; i < film_home::kFirstOutdoors; ++i) m.add(0, 0, 6, 6, true, 10, -30);           // the manor's own: never
    m.add(0, 0, 22, 22, true, 10, -40);          // 32 a garden
    m.add(20, 0, 22, 22, true, 6, -40);          // 33 a lawn beside it
    m.add(4, 4, 8, 8, false, 10, -10);           // 34 a house in the garden: no sky
    m.add(12, 12, 6, 6, true, 10, 2);            // 35 a sunk court in the garden, low
    m.finish();
    CHECK(m.under(10, 2000, 3) == 32);
    CHECK(m.under(30, 1000, 3) == 33);
    CHECK(m.under(7, 1000, 7) == 32);            // over the house: the garden it stands in
    CHECK(m.under(15, 1500, 15) == 35 || m.under(15, 1500, 15) == 32);
    CHECK(m.under(15, -3000, 15) == 32);         // above the court's low air: the garden's
    CHECK(m.under(10, -60000, 3) == 32);         // far over the roofs
    CHECK(m.under(30, -60000, 3) == 33);
    CHECK(m.under(-90, -60000, 3) == 32);        // beyond the edge of everything
    CHECK(m.under(20.9, -60000, 3, 32) == 32);   // on the seam it stays where it was
    CHECK(m.under(20.9, -60000, 3, 33) == 33);
    CHECK(film_home::below(nullptr, 0, 0, 0, 0, -1) == -1);
    CHECK(film_home::clear(2) == 1.f && film_home::clear(60) > 3.f && film_home::clear(20) > 1.2f && film_home::clear(20) < film_home::clear(30));
    m.rooms[34].indoors = true;                  // an eye in the house is in the house's air, over its roof it is not
    CHECK(film_home::inside(m.rooms.data(), int(m.rooms.size()), 7 * 1024, 1000, 7 * 1024) == 34);
    CHECK(film_home::inside(m.rooms.data(), int(m.rooms.size()), 7 * 1024, -10 * 256 - 1, 7 * 1024) == -1);
    CHECK(film_home::inside(m.rooms.data(), int(m.rooms.size()), 4 * 1024 + 200, 1000, 7 * 1024) == -1);      // in its wall
    CHECK(film_home::inside(m.rooms.data(), int(m.rooms.size()), 10 * 1024, 2000, 3 * 1024) == -1);
    CHECK(film_home::inside(nullptr, 0, 0, 0, 0) == -1);
    double p[3]; const float step[3] = {1, 2, 3};
    film_home::to_level(step, p);
    CHECK(p[0] == 58368 + 434 && p[1] == 2560 - 868 && p[2] == 40960 + 1302);

    // A flight goes through its stops, begins and ends at rest where it is told to, and neither its speed nor its bend jumps.
    const films::Film f = films::read("film t\nset home\nshot 1 1000\nfly 0 1 0 0 0 0 0 9 > .3 2 5 1 0 5 1 9 > .5 1 9 4 2 9 4 9 > 1 1 20 0 0 20 0 9\nease both\n"
        "shot 2 1000\nfly 0 1 0 0 0 0 0 9 > 1 1 10 0 0 10 0 9\nease no\nshot 3 1000\nwhen turn 2 of 5 & !night\ncam 0 world 1 0 0 0 1 1 1\n");
    for (const auto& w : f.wrong) { printf("%s\n", w.c_str()); ++g_bad; }
    CHECK(f.shots.size() == 3);
    // `then stand`: in the film's own metres, turned and moved with them.
    const films::Film t = films::read("film t\nset home\norigin 10 1 20 90\nthen stand 2 3 15\nshot 1 1000\ncam 0 world 1 0 0 0 1 1 1\n");
    for (const auto& w : t.wrong) { printf("%s\n", w.c_str()); ++g_bad; }
    CHECK(t.stays && std::fabs(t.stay.p[0] - 13) < 1e-3f && std::fabs(t.stay.p[1] - 1) < 1e-3f && std::fabs(t.stay.p[2] - 18) < 1e-3f && std::fabs(t.stay.yaw - 105) < 1e-3f);
    CHECK(!f.stays);
    if (f.shots.size() == 3) {
        const films::Cam& c = f.shots[0].cams[0];
        float a[7], b[7], d[7];
        films::flight(c, .3f, a); CHECK(std::fabs(a[0] - 5) < 1e-3f && std::fabs(a[1] - 1) < 1e-3f && std::fabs(a[6] - 2) < 1e-3f);
        films::flight(c, .5f, a); CHECK(std::fabs(a[0] - 9) < 1e-3f && std::fabs(a[2] - 2) < 1e-3f);
        films::flight(c, 1.f, a); CHECK(std::fabs(a[0] - 20) < 1e-3f);
        films::flight(c, .004f, a); CHECK(std::fabs(a[0]) < .01f);          // at rest: a hundredth of the way it would have gone
        const float e = .01f;
        float worst = 0;
        for (float fraction = 2 * e; fraction < 1 - 2 * e; fraction += e) {
            films::flight(c, fraction - e, a); films::flight(c, fraction, b); films::flight(c, fraction + e, d);
            const float bend = (a[0] - 2 * b[0] + d[0]) / (e * e);
            worst = (std::max)(worst, std::fabs(bend));
        }
        CHECK(worst < 400);
        films::flight(f.shots[1].cams[0], .25f, a); CHECK(std::fabs(a[0] - 2.5f) < 1e-3f);       // two stops and no ease: a straight line
        const films::Conds& w = f.shots[2].when;
        CHECK(w.size() == 2 && w[0].what == "turn" && films::turn(w[0], 1) && films::turn(w[0], 6) && !films::turn(w[0], 0) && !films::turn(w[0], 5));
        CHECK(films::read("film t\nshot 1 900\nwhen turn 6 of 5\ncam 0 world 1 0 0 0 1 1 1\n").wrong.size() == 1);
        CHECK(films::read("film t\nskip once\nshot 1 900\ncam 0 world 1 0 0 0 1 1 1\n").skip_once);
    }

    if (argc > 2) {
        const Phd level(argv[1]);
        CHECK(level.ok && level.rooms.size() > 250);
        std::ifstream script(argv[2], std::ios::binary);
        const films::Film film = films::read(std::string(std::istreambuf_iterator<char>(script), {}));
        for (const auto& w : film.wrong) { printf("%s\n", w.c_str()); ++g_bad; }
        for (const auto& raw : film.shots) {
            const auto shots = flight_shots(raw);
            CHECK(shots.size() == 1);
            if (shots.empty()) continue;
            const auto& s = shots.front();
            int room = -1, changes = 0, back = 0, was = -1, since = -9999;
            std::string way;
            for (int ms = 0; ms <= s.total && level.ok; ms += 33) {
                const films::View v = films::camera(s, float(ms), {});
                film_home::to_level(v.eye, p);
                const int r = film_home::below(level.rooms.data(), int(level.rooms.size()), int(p[0]), int(p[1]), int(p[2]), room);
                CHECK(r >= film_home::kFirstOutdoors);
                if (r != room) { ++changes; back += r == was && ms - since < 250; since = ms; was = room; room = r; way += " " + std::to_string(r); }
            }
            printf("shot at line %d: %d ms, rooms%s\n", s.line, s.total, way.c_str());
            CHECK(back == 0);
            CHECK(changes < 24);
        }
    }
    printf(g_bad ? "%d failed\n" : "film_home: all well\n", g_bad);
    return g_bad != 0;
}
