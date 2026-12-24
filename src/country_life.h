// What lives, smokes and shines between the manor's gate and Kingsmere: sheep, cows, rooks, gulls, a tractor, people on
// the footpaths, chimneys, the lighthouse's beam, the cat's eyes of the A37. GYM.LND says where (laras_home/shire/life.py),
// year_gl.h, city::people and city::move draw it, in the pass that draws Kingsmere.
#pragma once
#include <cstring>
#include <string>
#include <vector>

#include "city_crowd.h"
#include "city_gl.h"
#include "city_people.h"
#include "country_floor.h"
#include "country_herd.h"
#include "machine_kit.h"

namespace trmod { namespace country {
enum Spot : uint16_t { HerdSpot, Rooks, Gulls, Smoke, Eye, Beam, Halo, Tractor, Walk, Sits };
// a..d, line and n by kind (life.py says which). Level blocks, heights over the street, yaw 0 north, radians east.
struct Place { uint16_t kind, flags; uint32_t seed; float x, up, z, yaw, a, b, c, d; int32_t line, n; };
static_assert(sizeof(Place) == 48, "PLCE");
struct Model { std::string name; kit::Mesh mesh; };
struct Life {
    std::vector<Place> place;
    std::vector<std::vector<P2>> line;
    std::vector<Model> model;
    std::vector<Season> season;                            // by picture, then day
    Gait gait;
    Frame frame[2] = {};                                   // sheep, cow
};
namespace life_detail {
struct Read {
    const uint8_t* p; size_t left; bool ok = true;
    template <class T> T one() { T v = {}; many(&v, 1); return v; }
    template <class T> void many(T* v, size_t n) {
        if (!ok || left / sizeof(T) < n) { ok = false; return; }
        memcpy(v, p, n * sizeof(T)); p += n * sizeof(T); left -= n * sizeof(T);
    }
    template <class T> std::vector<T> list(size_t n) { std::vector<T> v; if (ok && left / sizeof(T) >= n) { v.resize(n); many(v.data(), n); } else ok = false; return v; }
    std::string name() { char c[17] = {}; many(c, 16); return c; }
};
}
// False when a part does not hold what it says; then nothing lives there.
inline bool read(const Field& f, Life& out) {
    out = {};
    bool good = true;
    for (const Field::Part& part : f.more) {
        life_detail::Read r{part.data.data(), part.data.size()};
        if (!strcmp(part.tag, "PLCE")) out.place = r.list<Place>(r.one<uint32_t>());
        else if (!strcmp(part.tag, "SEAS")) out.season = r.list<Season>(r.one<uint32_t>());
        else if (!strcmp(part.tag, "GAIT")) {
            const uint32_t n = r.one<uint32_t>(), m = r.one<uint32_t>();
            out.gait.seconds = r.one<float>();
            out.gait.thigh = r.list<float>(n); out.gait.knee = r.list<float>(n);
            out.gait.look = r.list<float>(m); out.gait.nod = r.list<float>(m);
            r.ok = r.ok && out.gait.seconds > .1f;
        } else if (!strcmp(part.tag, "BODY")) {
            r.many(out.frame, 2);
            for (const Frame& k : out.frame) r.ok = r.ok && k.stride > .1f;
        } else if (!strcmp(part.tag, "LINE")) {
            const uint32_t n = r.one<uint32_t>();
            for (uint32_t i = 0; i < n && r.ok; ++i) out.line.push_back(r.list<P2>(r.one<uint32_t>()));
        } else if (!strcmp(part.tag, "MESH")) {
            const uint32_t n = r.one<uint32_t>();
            for (uint32_t i = 0; i < n && r.ok; ++i) {
                Model m;
                m.name = r.name();
                const uint32_t nv = r.one<uint32_t>(), ni = r.one<uint32_t>();
                m.mesh.v = r.list<kit::Vertex>(nv);
                m.mesh.i = r.list<uint32_t>(ni);
                for (uint32_t k : m.mesh.i) r.ok = r.ok && k < nv;
                out.model.push_back(std::move(m));
            }
        } else continue;
        good = good && r.ok && r.left == 0;
    }
    for (const Place& p : out.place) good = good && p.kind <= Sits && p.line < int32_t(out.line.size()) && std::fabs(p.x) < 2000 && std::fabs(p.z) < 2000;
    if (!good) out = {};
    return good && !out.place.empty();
}
// ---- render thread; `her` in level units, null when she is not there
void life_before(const city::View& v, const float* her, std::vector<city::Moving>& props);
void life_close();
std::string life_story();                                  // for tests
struct Animal { int id; int kind; float p[3]; float loud; };     // city units; kind as citysound::Animal: 0 sheep 1 cow 2 rook 3 dog 5 tractor
// Lara and those on the footpaths, as in town (city_crowd_play.cpp). Control thread; city units, y up; who: good for this step.
int passers(float x, float y, float z, float reach, crowd::Body* out, int room);
void pass_nudge(const crowd::Push& p);
bool pass_meet(crowd::Body& out);                          // for a test: somebody who is on his way just now, near or far
void pass_step(const crowd::Her& her, float dt);           // once a step
int life_animals(Animal* out, int room);                   // any thread: what makes a noise near by
} }  // namespace trmod::country
