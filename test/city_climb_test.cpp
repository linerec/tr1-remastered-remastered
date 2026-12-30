// The same step as the game. Optional trace (first argument) is in city units.
#include "../src/city_climb.h"
#include "../src/city_grain.h"
#include "../src/city_walls.h"
#ifdef CLIMB_DETAIL_TEST // JOY climb
#include "../src/city_physics.h"
#include "lara_moves_rig.h"
namespace trmod { void log(const char*,...) {} }
#endif
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <new>
using namespace trmod::city::climb;
namespace walls = trmod::cityphys::walls;
static int allocations;
void* operator new(size_t n) {
    ++allocations;
    if (void* p = std::malloc(n)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }

namespace {
namespace inspect { void compare_table(const Table&); } // JOY climb
#include "city_climb_wall.inl"
FILE* trace;
void draw(const char* name, const Motion& m) {
    if (trace) std::fprintf(trace, "%s %d %.2f %.2f %.2f %.2f %.2f %.2f\n", name, int(m.move),
        m.p.x, m.p.y, m.p.z, m.grip.at.x, m.grip.at.y, m.grip.at.z);
}
walls::Outline box[5];
int count;
void prism(float l, float r, float front, float back, float bottom, float top) {
    auto& o = box[count++];
    const float x[] = {l,r,r,l}, z[] = {front,front,back,back};
    assert(walls::hull(x, z, 4, o));
    o.low = bottom; o.high = top;
}
bool fits(Point p, float height) {
    if (p.y < 0) return false;
    for (int i = 0; i < count; ++i) {
        auto& o = box[i];
        float x, z;
        if (o.low < p.y + height && o.high > p.y + 1 && walls::sunk(o,p.x,p.z,94,1e9f,x,z) > 0) return false;
    }
    return true;
}
bool clear(Point a, Point b) {
    const float p[] = {a.x,a.y,a.z}, d[] = {b.x-a.x,b.y-a.y,b.z-a.z};
    float t = 1, n[3];
    for (int i = 0; i < count; ++i) if (walls::pierce(box[i],p,d,t,n)) return false;
    return true;
}
bool floor_at(Point p) { return !fits({p.x,p.y-5,p.z}, 4); }
Hold edge(float y) { return {{-500,y,0},{500,y,0},0,-1,Ledge,Top,1200}; }
Tick tick(float y) {
    Tick t;
    t.air = true; t.key.action = true; t.face.z = 1; t.p = {0,y-870,-110};
    return t;
}
void angles() {
    for (int i = 0; i < 360; ++i) {
        float a = i * .01745329252f, s = sinf(a), c = cosf(a);
        Hold h{{-500*c,1300,500*s},{500*c,1300,-500*s},-s,-c,Ledge,Top,900};
        Space w{{&h,nullptr,1}};
        for (int j = 0; j < 5; ++j) {
            inspect::Actor m;
            Tick t = tick(j == 1 ? 1191.f : 1192.f);
            const float x = j == 2 ? 674.f : 673.f;
            const float b = a + (j == 3 ? 61.f : 60.f) * .01745329252f;
            t.p.x = x*c - 110*s; t.p.z = -x*s - 110*c;
            t.face = {sinf(b),0,cosf(b)};
            m.step(w,t);
            assert(m.held() == (j == 0 || j == 4));
            if (m.held()) {
                assert(distance(m.grip.at,h) < .1f);
                t.key.action = false;
                m.step(w,t);
                assert(m.launch && !m.held());
            }
        }
    }
}
void catches() {
    Hold h[] = {edge(1800),edge(1100)};
    Space w{{h,nullptr,2},clear,fits,floor_at};
    Tick t = tick(1800);
    inspect::Actor m;
    t.key.action = false;
    for (int i = 0; i <= 4; ++i) {
        t.key.action = i == 4;
        m.step(w,t); t.p.y -= 117;
    }
    assert(m.held() && m.grip.at.y == 1800);
    t.key.action = false; m.step(w,t); assert(m.launch);
    t.key.action = true;
    for (int j = 1; j < 26 && !m.held(); ++j) {
        t.p.y = 930.f - 3*j*(j+1); t.fall = 6.f*j;
        m.step(w,t); draw("drop",m);
    }
    assert(m.held() && m.grip.at.y == 1100 && m.p.y >= 0);
    t = tick(1800);
    prism(-800,800,-48,-28,0,2000);
    m = {}; m.step(w,t); assert(!m.held());
    count = 0; prism(-800,800,-380,100,1710,1760);
    m = {}; m.step(w,t); assert(!m.held());
    count = 0; prism(-500,500,0,1000,0,1800);
    m = {}; m.step(w,t); assert(m.held());
    t.key.up = 1; t.key.slow = true;
    for (int i = 0; i < 6; ++i) m.step(w,t);
    assert(m.move == Pull && m.high);
    t.done = true; m.step(w,t); assert(m.stand && fits(m.p,762) && m.p.z > 0);
    count = 0;
    for (int n = 2; n <= 4; ++n) {
        h[0] = edge(n*256.f);
        prism(-500,500,0,500,0,h[0].a.y);
        t = tick(870); t.air = false; t.towards = true; m = {}; m.step(w,t);
        assert(m.move == Vault && m.clicks == n);
        for (int j = 0; j < 180; ++j) m.step(w,t);
        assert(m.launch && !m.held() && m.p.y >= 0);
        h[0].flags |= Hands; m = {}; m.step(w,t); assert(!m.held());
        count = 0;
    }
}
void turn(int dir) {
    Hold h[] = {edge(1500),edge(1500)};
    h[1].a = {500,1500,0}; h[1].b = {500,1500,dir*1200.f}; h[1].nx = float(dir); h[1].nz = 0;
    if (dir < 0) prism(500,1400,-1500,0,0,1500);
    prism(-600,500,0,1500,0,1500);
    Space w{{h,nullptr,2},clear,fits,floor_at};
    inspect::Actor m; Tick t = tick(1500);
    m.step(w,t); t.key.side = 1;
    for (int i = 0; i < 110; ++i) {
        m.step(w,t); assert(m.move == Hang && fits(m.p,762));
        draw(dir > 0 ? "outer" : "inner",m);
    }
    assert(m.p.z * dir > 380);
    t.key.side = -1;
    for (int i = 0; i < 115; ++i) { m.step(w,t); assert(fits(m.p,762)); }
    assert(m.p.x < 250);
    count = 0;
}
void others() {
    Hold h = edge(1400);
    Space w{{&h,nullptr,1},clear,fits};
    for (int k : {Pipe,Ladder,Rope}) {
        h = {{0,0,0},{0,3200,0},0,-1,uint16_t(k),Wet};
        inspect::Actor m; auto t = tick(1120); m.step(w,t); assert(m.move == Clinging);
        t.key.wet = true; m.step(w,t); assert(m.p.y < 250);
        t.key.up = 1;
        // Hand over hand: what holds stays where it is, one hand holds at any time, and on a ladder it holds a rung.
        Point before[4]{};
        unsigned was = 0;
        float moved[4]{};
        for (int j = 0; j < 120; ++j) {
            m.step(w,t); if (k == Pipe) draw("pipe",m);
            const auto& e = m.effort.plants;
            for (int i = 0; i < 4; ++i) {
                if ((e.fixed & was) & (1u<<i)) {
                    if (std::fabs(e.point[i].y-before[i].y) > 1.5f) printf("FAIL glide: kind %d limb %d by %.1f\n",k,i,e.point[i].y-before[i].y), fflush(stdout);
                    assert(std::fabs(e.point[i].y-before[i].y) <= 1.5f);
                }
                if (j) moved[i] += e.point[i].y-before[i].y;
                before[i] = e.point[i];
                assert(e.point[i].y >= h.a.y-1 && e.point[i].y <= h.b.y+1);
                if (k == Ladder && (e.fixed & (1u<<i))) {
                    const float off = (e.point[i].y-m.column.first)/m.column.pitch;
                    assert(std::fabs(off-std::nearbyint(off)) < .02f);
                }
            }
            assert(e.fixed & 3);
            was = e.fixed;
        }
        for (int i = 0; i < 2; ++i) assert(moved[i] > 700);
        assert(m.p.y > 1100);
        t.key.roll = true; t.key.up = -1;
        m.step(w,t); assert(m.tug == (k == Rope));
        for (int j = 0; j < 40 && m.held(); ++j) { m.step(w,t); assert(m.p.y >= 0); }
        assert(m.launch);
    }
    // Along a ledge the same: what holds does not glide, one hand goes at a time, and at rest they lie as wide as before.
    for (int way : {-1,1}) {
        h = edge(1400); h.a.x = -1500; h.b.x = 1500;
        inspect::Actor m; auto t = tick(1400); m.step(w,t); assert(m.move == Hang);
        for (int j = 0; j < 8; ++j) m.step(w,t);
        t.key.side = way;
        Point before[2]{}; unsigned was = 0; float moved[2]{};
        for (int j = 0; j < 90; ++j) {
            if (j == 60) t.key.side = 0;
            m.step(w,t);
            const auto& e = m.effort.plants;
            assert(e.fixed & 3);
            for (int i = 0; i < 2; ++i) {
                if ((e.fixed & was) & (1u<<i)) assert(std::hypot(e.point[i].x-before[i].x,e.point[i].y-before[i].y,e.point[i].z-before[i].z) < .5f);
                if (j) moved[i] += e.point[i].x-before[i].x;
                before[i] = e.point[i];
            }
            was = e.fixed;
        }
        assert((was & 3) == 3 && std::fabs(moved[0]) > 400 && std::fabs(moved[1]) > 400);
        assert(std::fabs(std::fabs(before[0].x-before[1].x)-190) < 26);
    }
    h = {{0,2700,0},{0,1500,3300},0,0,Line};
    inspect::Actor m; auto t = tick(2700); m.step(w,t); assert(m.move == Riding);
    for (int j = 0; j < 130 && m.held(); ++j) { m.step(w,t); draw("line",m); }
    assert(m.launch && m.speed > 30);
    h = edge(1800); h.kind = Bar;
    t = tick(1800); t.speed = 52; m = {}; m.step(w,t);
    for (int j = 0; j < 65; ++j) { m.step(w,t); draw("bar",m); assert(fits(m.p,762)); }
    t.key.action = false; m.step(w,t); assert(m.launch && m.speed > 1);
    h.kind = Awning; h.room = 600;
    for (int j : {0,1}) {
        t = tick(2800); t.fall = 154; t.p.z = 400; m = {}; m.step(w,t); assert(m.move == Spring);
        for (int i = 0; i < 4; ++i) { t.key.jump = i == 1 && j; m.step(w,t); }
        // Gravity adds six units per tick. The spring is set by height in metres.
        const float metres = j ? 3.45f : .84f;
        assert(m.launch && m.fall == -(3.f + std::sqrt(12.f * 434.f * metres)));
        t.key.jump = false;
        m.step(w,t); assert(m.stand && m.p.y == 1800);
    }
    h.kind = Beam; h.room = 56;
    t.air = false; t.p.y = 1800; t.p.z = 32;
    m = {}; m.step(w,t); assert(m.stand && m.p.z < 28);
}
void controls() {
    Hold h[] = {edge(1500),edge(1980)};
    Space w{{h,nullptr,2},clear,fits};
    auto t = tick(1500);
    t.key.modern = true;
    inspect::Actor m; m.step(w,t);
    t.key.action = false;
    for (int i = 0; i < 5; ++i) m.step(w,t);
    assert(m.held());
    t.key.roll = true; m.step(w,t); assert(!m.held() && m.launch);
    t = tick(1500); m = {}; m.step(w,t);
    for (int i = 0; i < 5; ++i) m.step(w,t);
    t.key.jump = true; t.key.up = 1;
    m.leap(w,t); assert(m.launch && m.fall < -90); // JOY climb
    t.key.jump = false; t.key.up = 0;
    for (int j = 1; j <= 9 && !m.held(); ++j) {
        t.p.y = 630.f + 99*j - 3*j*(j+1); m.step(w,t);
    }
    assert(m.held() && m.grip.at.y == 1980);
    for (int j = 0; j < 5; ++j) m.step(w,t);
    t.key.jump = true;
    m.leap(w,t); assert(m.launch && m.face.z < -.99f); // JOY climb
    h[0] = {{500,1980,-1600},{-500,1980,-1600},0,1,Ledge,Hands};
    t.key.jump = false; t.face = m.face;
    const float speed = m.speed, rise = -m.fall;
    for (int i = 1; i <= 31 && !m.held(); ++i) {
        t.p.y = 1110.f + rise*i - 3*i*(i+1); t.p.z = -101.f - speed*i;
        m.step(w,t);
    }
    assert(m.held() && m.grip.at.z == -1600);
    t.key.up = 1;
    for (int i = 0; i < 12; ++i) m.step(w,t);
    assert(m.move == Hang);
    t = tick(1500); h[0] = edge(1500); h[1] = edge(1500);
    for (int gap : {130,131}) {
        h[1].a.x = 500.f + gap; h[1].b.x = 1300;
        m = {}; m.step(w,t); t.key.side = 1;
        for (int i = 0; i < 70; ++i) m.step(w,t);
        assert((m.p.x > 650) == (gap == 130));
    }
    h[0] = {{0,0,0},{0,2800,0},0,-1,Ladder};
    h[1] = edge(1550); h[1].a.x = 180;
    t = tick(1500); m = {}; m.step(w,t); assert(m.move == Clinging);
    t.key.side = 1;
    for (int i = 0; i < 18; ++i) m.step(w,t);
    assert(m.move == Hang && m.grip.h.kind == Ledge);
    // The fifth tick has no grace left.
    t = tick(1550); t.p.x = 340; t.key.action = false; m = {}; m.step(w,t);
    t.p.y += 240;
    for (int j = 0; j < 4; ++j) m.step(w,t);
    t.key.action = true; m.step(w,t); assert(!m.held());
}
#include "city_climb_body.inl" // JOY climb
// Optional real-city pass. Only the prism polygons (no ground, Jolt,
// moving props or game). Test the midpoints of their exposed top edges.
walls::Plan plan;
bool outside(Point p, float height) {
    bool ok = true;
    plan.look(p.x-94,p.z-94,p.x+94,p.z+94,p.y+2,p.y+height,[&](uint32_t i) {
        walls::Outline o;
        plan.read(plan.piece[i],p.x,p.z,o);
        float nx, nz;
        if (walls::sunk(o,0,0,94,walls::kHidden,nx,nz) > 0) ok = false;
    });
    return ok;
}
void town(const char* path) {
    FILE* file = nullptr;
    fopen_s(&file,path,"rb"); assert(file);
    uint32_t header[8];
    assert(fread(header,sizeof header,1,file) == 1 && !memcmp(header,"TRCITY01",8));
    struct Section { char tag[4]; uint32_t stride; uint64_t offset, size; } ring = {}, houses = {};
    for (unsigned i = 0; i < header[2]; ++i) {
        Section s;
        assert(fread(&s,sizeof s,1,file) == 1);
        if (!memcmp(s.tag,"RING",4)) ring = s;
        if (!memcmp(s.tag,"PRSM",4)) houses = s;
    }
    assert(ring.stride == 8 && houses.stride == 16 && ring.size && houses.size);
    std::vector<float> points(ring.size/4);
    _fseeki64(file,ring.offset,SEEK_SET);
    assert(fread(points.data(),4,points.size(),file) == points.size());
    _fseeki64(file,houses.offset,SEEK_SET);
    for (unsigned i = 0; i < houses.size/16; ++i) {
        struct Prism { uint32_t first,n; float low,high; } prism;
        assert(fread(&prism,16,1,file) == 1 && (prism.first+prism.n)*2 <= points.size());
        walls::Outline o = {};
        o.index = int(i); o.low = prism.low; o.high = prism.high; o.kind = 2;
        plan.ring(points.data()+2*prism.first,int(prism.n),o);
    }
    fclose(file);
    plan.finish(512*1024.f,2);
    int grips = 0, skipped = 0, pulls = 0;
    const int initial = allocations;
    for (const auto& piece : plan.piece) {
        walls::Outline o;
        plan.read(piece,0,0,o);
        for (int i = 0; i < o.n; ++i) {
            const int j = (i+1)%o.n;
            if (!o.seen(i,o.high-1) || hypotf(o.x[i]-o.x[j],o.z[i]-o.z[j]) < 450) continue;
            Hold h{{o.x[i],o.high,o.z[i]},{o.x[j],o.high,o.z[j]},o.nx[i],o.nz[i],Ledge,Top,1200};
            Tick t = tick(o.high);
            t.p.x = (h.a.x+h.b.x)*.5f + h.nx*110; t.p.z = (h.a.z+h.b.z)*.5f + h.nz*110;
            t.face = {-h.nx,0,-h.nz};
            Space w{{&h,nullptr,1},nullptr,outside,[](Point p) {
                p.y -= 5;
                return !outside(p,4);
            }};
            inspect::Actor m;
            m.step(w,t);
            if (!m.held()) { ++skipped; continue; }
            assert(outside(m.p,762)); ++grips;
            t.key.up = 1;
            for (int k = 0; k < 4; ++k) m.step(w,t);
            if (m.move == Pull) {
                t.done = true;
                m.step(w,t); assert(m.stand && outside(m.p,762)); ++pulls;
            }
        }
    }
    assert(grips > 0 && pulls > 0 && allocations == initial);
    std::printf("PRSM: %zu houses, %d clear hangs, %d obstructed, %d pull exits, no new after layout\n",
        size_t(houses.size/16),grips,skipped,pulls);
}
void directory() {
    static uint32_t first[129*129];
    Hold h = edge(1620);
    h.a.x += 4020; h.b.x += 4020; h.a.z = h.b.z = 8194;
    h.flags |= Loose;
    Space w;
    std::fill(first + 257,first + 129*129,1u);
    assert(w.table.bind(&h,48,first,sizeof first));
    auto t = tick(1620); t.p.x += 4200; t.p.z += 8194;
    inspect::Actor m; m.step(w,t); assert(m.held() && m.grip.row == 0);
    for (int j = 0; j < 40; ++j) m.step(w,t);
    assert(!m.held());
    first[28] = 2; assert(!w.table.bind(&h,48,first,sizeof first));
    first[28] = 0;
    assert(w.table.bind(&h,44,first,sizeof first));
    Hold result; assert(w.table.read(0,result) && result.kind == Ledge && result.a.x == h.a.x);
    assert(!w.table.read(1,result) && !w.table.read(-1,result));
    first[257] = first[258] = 0;
    assert(w.table.bind(&h,48,first,sizeof first) && w.table.side == 129);
    m = {}; m.step(w,t); assert(m.held());
    first[259] = 3;
    assert(!w.table.bind(&h,48,first,sizeof first));
}
}
#ifdef CLIMB_DETAIL_TEST // JOY climb
#include "city_climb_stance.inl"
#endif
int main(int argc, char** argv) {
#ifdef CLIMB_DETAIL_TEST // JOY climb
    if (argc>4) return survey(argv[2],argv[3],argv[4]);
#endif
    if (argc > 1) fopen_s(&trace,argv[1],"w");
    angles(); catches(); turn(1); turn(-1); others(); controls(); directory();
    if (trace) std::fclose(trace);
    inspect::walls_test();
    inspect::body_test(); // JOY climb
    if (argc > 2) { town(argv[2]); inspect::fitted(argv[2]); }
    const int initial = allocations;
    const auto start = std::chrono::steady_clock::now();
    Hold h[96];
    for (int j = 0; j < 96; ++j) h[j] = edge(1500 + j*10.f);
    Space w{{h,nullptr,96},clear,fits};
    int n = 0;
    for (int j = 0; j < 50000; ++j) {
        inspect::Actor m; m.step(w,tick(1500.f + j % 850)); n += m.held();
    }
    const auto elapsed = std::chrono::steady_clock::now() - start;
    assert(allocations == initial && n == 50000);
    std::printf("city_climb: 360 angles, 50000 catches against 96 rows including validation, %.3f us/step, %d new\n",
        std::chrono::duration<double,std::micro>(elapsed).count()/n, allocations-initial);
    std::printf("Pins L/R hands %d/%d feet %d/%d, worst length %.4f units, hinge %.3f deg, wrist %.3f deg. %d checks, %d failures\n",
        inspect::marks[0],inspect::marks[1],inspect::marks[2],inspect::marks[3],inspect::worst_length,
        inspect::worst_plane,inspect::worst_wrist,inspect::checks,inspect::issues);
    return inspect::issues != 0;
}
