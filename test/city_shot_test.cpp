// What Lara's bullets do to the things in the street (cityphys::ray and shot): which one, which way, how much; nothing
// behind a wall, no car and no lamp post, and nothing that stood on a thing stays in the air when that is gone.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>
#include "../src/city_data.h"
#include "../src/city_physics.h"
using namespace trmod;
using namespace trmod::cityphys;
static int errors = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d  %s\n", __LINE__, #x); ++errors; } } while (0)
struct BodyRow { uint8_t kind, matter, flags, parts; uint32_t first; float mass, friction, bounce, snap, half[3], mid[3]; };
struct PartRow { uint16_t shape, turn; float share, half[3], mid[3]; };
struct PrismRow { uint32_t first, count; float low, high; };

constexpr float B = 1024;
enum { CRATE, BIN, CONE, CAR, LAMP, KINDS };
static std::vector<int16_t> high(65 * 65, 0);                               // 32 blocks of flat stone
static std::vector<uint8_t> surf(128 * 128, 1);
static float ring[] = {10 * B, 20 * B, 14 * B, 20 * B, 14 * B, 20.3f * B, 10 * B, 20.3f * B};      // a wall; z 20
static PrismRow prism = {0, 4, -200, 3000};
struct GlassWall { float a[2],b[2],half,low,high; uint32_t material; };
static GlassWall glassBay[] = {
    {{24*B-282,8*B},{24*B,8*B},19,0,2543,GLASS},
    {{24*B,8*B},{24*B+282,8*B},19,0,2543,GLASS}
};
static PartRow part[KINDS] = {{0, 0, 1, {156, 150, 156}, {0, 150, 0}}, {1, 0, 1, {130, 270, 130}, {0, 270, 0}}, {1, 0, 1, {60, 160, 60}, {0, 160, 0}},
                              {0, 0, 1, {380, 300, 900}, {0, 300, 0}}, {1, 0, 1, {60, 1900, 60}, {0, 1900, 0}}};
static BodyRow body[KINDS];
static city::Mesh mesh[KINDS + 1];
static city::Chunk chunk[1];
static std::vector<city::Thing> thing;
template<class T> static const void* give(const T* p, size_t n, size_t& bytes) { bytes = n * sizeof(T); return p; }
static const void* get(const char* tag, size_t& n) {
    n = 0;
    if (!strcmp(tag, "HGHT")) return give(high.data(), high.size(), n);
    if (!strcmp(tag, "SURF")) return give(surf.data(), surf.size(), n);
    if (!strcmp(tag, "RING")) return give(ring, 8, n);
    if (!strcmp(tag, "PRSM")) return give(&prism, 1, n);
    if (!strcmp(tag, "WALL")) return give(glassBay, 2, n);
    if (!strcmp(tag, "PART")) return give(part, KINDS, n);
    if (!strcmp(tag, "BODY")) return give(body, KINDS, n);
    if (!strcmp(tag, "MESH")) return give(mesh, KINDS + 1, n);
    if (!strcmp(tag, "CHNK")) return give(chunk, 1, n);
    if (!strcmp(tag, "THNG")) return give(thing.data(), thing.size(), n);
    return nullptr;
}
static int put(int kind, float x, float y, float z) {
    city::Thing t = {};
    t.p[0] = x * B; t.p[1] = y; t.p[2] = z * B; t.scale = 4096; t.mesh = uint16_t(kind); t.reach = 90 * B;
    thing.push_back(t);
    return int(thing.size()) - 1;
}
static const float focus[3] = {12 * B, 0, 12 * B};
static const Moved* find(int id) {
    const Snapshot& s = moved();
    for (int i = 0; i < s.count; ++i) if (int(s.item[i].thing) == id) return s.item + i;
    return nullptr;
}
// So many bullets from z 4 along +z at (x, y), each of which must find it; then how fast its foot goes at most, m/s, or
// how far it leans, degrees.
static float fire(int id, float x, float y, float power, int bullets, bool lean = false) {
    restore();
    step(focus);
    const float a[3] = {x * B, y, 4 * B}, b[3] = {x * B, y, 30 * B}, way[3] = {0, 0, 1};
    for (int i = 0; i < bullets; ++i) {
        const Ray r = ray(a, b);
        CHECK(r.hit && r.kind == PROP && r.index == id);
        CHECK(shot(r.index, r.at, way, power));
    }
    float most = 0;
    for (int i = 0; i < 20; ++i) {
        step(focus);
        if (const Moved* m = find(id)) { CHECK(fabsf(m->p[0] - x * B) < 60); 
            const float up = 1 - 2 * (m->q[0] * m->q[0] + m->q[2] * m->q[2]);
            most = (std::max)(most, lean ? acosf((std::min)(up, 1.f)) * 57.3f : (m->p[2] - m->p0[2]) / kPerStep);
        }
    }
    return most;
}
int main() {
    const float kg[KINDS] = {22, 38, 3, 1200, 115};
    for (int k = 0; k < KINDS; ++k) {
        const bool post = k == LAMP;
        body[k] = {uint8_t(post ? 1 : 2), uint8_t(k == CRATE ? WOOD : k == CONE ? PLASTIC : STEEL), uint8_t(post ? 1 : 0), 1, uint32_t(k), kg[k], .5f, .1f, post ? 4500.f : 0.f, {}, {}};
        memcpy(body[k].half, part[k].half, 12); memcpy(body[k].mid, part[k].mid, 12);
    }
    const int bin = put(BIN, 4, 0, 10), cone = put(CONE, 6, 0, 10), car = put(CAR, 8, 0, 10), lamp = put(LAMP, 9.5f, 0, 10), hidden = put(CRATE, 12, 0, 21);
    const int low = put(CRATE, 16, 0, 10), top = put(CRATE, 16, 360, 10);   // the upper one a hand's breadth over the lower
    std::string why;
    CHECK(load(get, why));
    for (int i = 0; i < 4000 && (i < 5 || stats().waiting); ++i) { step(focus); std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
    CHECK(!stats().waiting);
    {
        const float origin[]={24*B-65,520,7*B}, end[]={24*B-65,520,9*B};
        const auto window=ray(origin,end);
        CHECK(window.hit && window.kind==WALL && window.matter==GLASS);
        Walk leap{};
        leap.from[0]=leap.to[0]=24*B-65;
        leap.from[1]=leap.to[1]=190;
        leap.from[2]=8*B-270;
        leap.to[2]=8*B+270;
        CHECK(slide(leap).pos[2]<8*B);
        CHECK(ray(origin,end).hit); // aiming alone must not open the window
        CHECK(shatter_window(window));
        CHECK(!shatter_window(window) && !ray(origin,end).hit);
        CHECK(slide(leap).pos[2]>8*B+240);
        float rows[64][4]{};
        open_windows(rows);
        CHECK(rows[1][3]>0 && rows[3][3]>0 && rows[5][3]==0);
    }

    // The heavier the gun the harder; a cone flies, a bin rocks at a pistol's bullet and falls at a shotgun's.
    const float pistol = fire(bin, 4, 470, 4, 1, true), magnum = fire(bin, 4, 470, 8, 1, true), shotgun = fire(bin, 4, 470, 3.5f, 6, true);
    for (int i = 0; i < 300; ++i) step(focus);
    const Moved* m = find(bin);
    CHECK(m && 1 - 2 * (m->q[0] * m->q[0] + m->q[2] * m->q[2]) < .4f);       // it lies
    const float light = fire(cone, 6, 200, 4, 1);
    printf("a bin leans %.1f degrees at a pistol, %.1f magnum, %.1f shotgun; a cone goes at %.2f m/s\n", pistol, magnum, shotgun, light);
    CHECK(pistol > 1 && magnum > pistol * 1.4f && shotgun > magnum * 1.4f && light > 1 && light < 6);

    // A car, a lamp post: the ray finds them, they stand and nothing wakes. Behind the wall nothing is hit.
    restore();
    step(focus);
    const float way[3] = {0, 0, 1};
    for (int id : {car, lamp}) {
        const float x = thing[size_t(id)].p[0], a[3] = {x, 300, 4 * B}, b[3] = {x, 300, 30 * B};
        const Ray r = ray(a, b);
        CHECK(r.index == id && !shot(id, r.at, way, 8));
    }
    const float a[3] = {12 * B, 150, 4 * B}, b[3] = {12 * B, 150, 30 * B};
    CHECK(ray(a, b).kind == BUILDING);
    step(focus);
    CHECK(!stats().bodies && !find(hidden));

    // The lower crate goes: the upper one comes down, and both sleep.
    fire(low, 16, 100, 8, 6);
    for (int i = 0; i < 400; ++i) step(focus);
    CHECK(find(low) && find(low)->p[2] > 10.2f * B);
    CHECK(find(top) && find(top)->p[1] < 320 && !stats().awake);
    close();
    printf("%s\n", errors ? "RESULT FAIL" : "ALL PASS");
    return errors != 0;
}

#include "stubs_section.h"
