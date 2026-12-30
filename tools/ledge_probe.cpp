// What the solids of a finished city file say about one edge: is there room to stand behind it, is there a floor, does a step onto it go through?
//   ledge_probe CITY.TRC X Y Z NX NZ [RISE]     feet before the edge and its outward normal, units of the city (kX0, kY0, kZ0 taken off)
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "../src/city_data.h"
#include "../src/city_physics.h"
#include "../src/city_climb.h"
using namespace trmod;
namespace { city::File file; const void* section(const char* tag, size_t& n) { return file.get<uint8_t>(tag, n); } }
int main(int n, char** v) {
    if (n < 7) return 2;
    std::string why; const std::string name = v[1];
    if (!file.load(std::wstring(name.begin(), name.end()).c_str(), why) || !cityphys::load(&section, why)) { puts(why.c_str()); return 1; }
    const float x = float(atof(v[2])), y = float(atof(v[3])), z = float(atof(v[4])), nx = float(atof(v[5])), nz = float(atof(v[6])), rise = n > 7 ? float(atof(v[7])) : 356;
    printf("ground there %.1f\n", cityphys::ground(x, y, z));
    for (float d : {-300.f, -101.f, 0.f, 27.f, 60.f, 128.f, 192.f, 270.f, 350.f}) {
        const float px = x - nx * (d + 101), pz = z - nz * (d + 101), top = y + rise;
        const auto u = cityphys::under(px, top, pz, 4, 12);
        const auto o = cityphys::over(px, top, pz, 110, 40, nullptr, 0);
        printf("%6.0f in: under %.1f kind %d, over %.1f kind %d, room %d, low room %d\n", d, u.y - top, int(u.kind), o.kind ? o.y - top : -9999.f, int(o.kind), int(cityphys::space(px, top, pz, 762, 94)), int(cityphys::space(px, y, pz, 762, 94)));
    }
    for (float up : {rise, rise + 156, rise - 13}) for (float down : {0.f, 130.f}) {
        cityphys::Walk w;
        w.from[0] = x; w.from[1] = y - down; w.from[2] = z;
        w.to[0] = x - nx * 128; w.to[1] = y + up - down; w.to[2] = z - nz * 128;
        w.who = -1;
        if (down) { w.height = 260; w.climb = 0; }
        const auto s = cityphys::slide(w);
        printf("step to %+.0f%s: goes %.1f of 128, kind %d top %.1f, stuck %d, over %.1f\n", up, down ? " as a swimmer" : "", -((s.pos[0] - x) * nx + (s.pos[2] - z) * nz), int(s.kind), s.top - y, int(s.stuck), s.over > 1e8f ? 9999.f : s.over - y);
    }
    // Her own climbing over the holds of this file: she runs at the edge with the key down.
    using namespace city::climb;
    size_t a = 0, b = 0;
    const void* h = section("HOLD", a); const void* c = section("HCEL", b);
    Space s;
    if (!s.table.bind(h, a, c, b)) { puts("no holds"); return 1; }
    s.clear = [](Point p, Point q) { const float f[] = {p.x, p.y, p.z}, g[] = {q.x, q.y, q.z}; return !cityphys::ray(f, g, cityphys::SEE_FIXED).hit; };
    s.fits = [](Point p, float tall) { return cityphys::space(p.x, p.y, p.z, tall, 94); };
    s.floor = [](Point p) { return std::fabs(cityphys::under(p.x, p.y, p.z, 4, 12).y - p.y) <= 24; };
    for (int i = 0; i < s.table.count; ++i) {
        Hold q; s.table.read(i, q);
        const float mx = (q.a.x + q.b.x) / 2 - x, mz = (q.a.z + q.b.z) / 2 - z, len = std::hypot(q.b.x - q.a.x, q.b.z - q.a.z);
        if (std::hypot(mx, mz) < len / 2 + 500 && std::fabs(q.a.y - y) < 1300)
            printf("hold %d kind %d flags %x: up %.0f, out %.0f, normal along %.2f, room %.0f, length %.0f\n", i, q.kind, q.flags, q.a.y - y, mx * nx + mz * nz, q.nx * nx + q.nz * nz, q.room, len);
    }
    {
        const auto at = [&](float in, float up) { return Point{x - nx * (in + 101), y + up, z - nz * (in + 101)}; };
        for (float d : {101.f, 115.f, 131.f}) printf("off %.0f: feet fit %d, way %d, hand %d, top fit %d\n", d, s.fits(at(-d, 0), 762), s.clear(at(94 - 101 - 94, 400), at(-d, 400)), s.clear(at(-d, 400), at(-8, rise - 8)), s.fits(at(-d, rise + 3), 762));
        for (float d : {128.f, 192.f, 270.f}) printf("in %.0f: floor %d, fit %d, way %d\n", d, s.floor(at(d, rise)), s.fits(at(d, rise), 762), s.clear(at(-101, rise + 12), at(d, rise + 12)));
    }
    Motion m;
    Point p{x + nx * 94, y, z + nz * 94};
    for (int i = 0; i < 60; ++i) {
        Tick t;
        t.p = p; t.face = {-nx, 0, -nz}; t.towards = true; t.key.action = true; t.key.up = 1; t.key.modern = true; t.hand = 726; t.speed = 30;
        t.done = m.move == Vault && m.age >= 35;
        if (t.done) t.p = {m.p.x - nx * 128, m.grip.at.y, m.p.z - nz * 128};
        const Move was = m.move;
        m.step(s, t);
        if (m.move != was || m.stand || m.launch) printf("tick %d: move %d -> %d, clicks %d, in %.0f, up %.0f, exit in %.0f up %.0f, stand %d launch %d\n", i, int(was), int(m.move), m.clicks, -((m.p.x - x) * nx + (m.p.z - z) * nz), m.p.y - y, -((m.exit.x - x) * nx + (m.exit.z - z) * nz), m.exit.y - y, int(m.stand), int(m.launch));
        if (was == Vault && m.move == Free) break;
        if (m.move == Free) { p.x -= nx * 20; p.z -= nz * 20; } else p = m.p;
    }
}
