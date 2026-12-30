// The town keeps drawing undisturbed THNGs. After the first touch only we
// draw them. One propfx body per article, no second copy in Jolt or the level.
#include "tide_bay.h" // JOY tide
#include "city_loose.h"
#include "over.h" // JOY over
#include "toys.h" // JOY toys
#include "city_splash.h" // JOY bots
#include "city_data.h"
#include "city_cars.h"
#include "city_life.h"
#include "city_sound.h"
#include "city_trifle.h"
#include "prop_physics.h"
#include <algorithm>
#include <array>
#include <mutex>

namespace trmod { namespace loose {
namespace {
using namespace propfx;
constexpr float metre = 434, tick = metre / 30, keep = 120 * metre;
constexpr int capacity = 48, crumbs = 288;
enum Kind { Bag, Carton, Crate, Bottle, Can, Cone, Bin, Bucket, Pot, Bundle, Football, Chair, Board, MilkCrate, Fruit, Paper, Table, Kinds };
struct Row { int mesh, kind; float radius, half, mass; int torn; };
static_assert(sizeof(Row) == 24, "fit_loose.ROW");
struct Feel { float bounce, drag; const char* hit; int perSecond; float pitch; };
constexpr Feel feel[Kinds] = {
    {.14f,.16f,"hit_bags",4,1}, {.12f,.24f,"paper_big",3,.74f}, {.18f,.22f,"hit_wood",4,1},
    {.22f,.082f,"hit_glass",5,1.2f}, {.32f,.075f,"kc_tin",5,1.16f}, {.22f,.2f,"hit_plastic",3,.93f},
    {.18f,.18f,"hit_steel",3,.82f}, {.24f,.13f,"hit_plastic",4,1.1f}, {.12f,.2f,"hit_stone",3,1.32f},
    {.07f,.26f,"paper_big",3,.86f}, {.68f,.035f,"hit_rubber",4,1.21f}, {.15f,.21f,"hit_wood",3,1.15f},
    {.13f,.29f,"hit_wood",3,.93f}, {.26f,.2f,"hit_plastic",4,.91f}, {.33f,.084f,"hit_earth",3,1.3f},
    {.05f,.31f,"paper_bag",3,1}, {.11f,.27f,"hit_steel",2,.85f}
};
V down(const float* p) { return {p[0], -p[1], p[2]}; }
float flat(V a) { return a.x*a.x + a.z*a.z; }
float sq(float x) { return x*x; }
struct Article {
    Body b;
    Material m{};
    V home{}, previous{};
    float yaw = 0, size = 1, lastAngle = 0, press = 0, bend = 0, flex = 0;
    int thing = -1, kind = 0, mesh = -1, torn = -1, next = -1, cell = -1;
    unsigned tint = ~0u, seed = 0;
    bool outside = true, split = false, changed = false, queued = false, centred = false;
    bool advanced = false, displaced = false;
    bool floats() const {
        return kind==Bag || kind==Crate || kind==Bottle || kind==Football ||
            kind==Board || kind==Fruit || kind==Carton;
    }
    float height() const { return m.halfHeight ? m.halfHeight : m.radius; }
    void reset() {
        b = {}; b.p = previous = home; b.quiet = 12;
        lastAngle = press = bend = flex = 0;
        split = changed = queued = advanced = displaced = false;
    }
};
struct Picture {
    city::Moving m{};
    int row = -1;
    V p{}, last{}, axis{};
    float yaw = 0, angle = 0, old = 0, pivot = 0;
};
struct Scene {
    std::vector<Picture> show;
    std::vector<unsigned> restore;
    std::vector<uint8_t> hidden;
    V wind{};
    struct Spill { int mesh; V p, v; float radius; } fruit[240]{};
    int count = 0, room = 0;
    std::mutex gate;
} scene;
bool spillIntoStreet(int mesh, const float* p, const float* v, float radius) {
    const std::lock_guard<std::mutex> lock(scene.gate);
    if (scene.count >= scene.room || scene.count >= 240) return false;
    scene.fruit[scene.count++] = {mesh, down(p), down(v)*(1.f/30), radius};
    return true;
}
struct Street {
    const void* file = nullptr;
    std::vector<Article> items;
    std::vector<int> byThing, changed, awake, waiting;
    std::array<int, 256*256> head; // JOY grid
    Row scraps[3]{};
    int firstCrumb = 0;
    unsigned now = 0, last[Kinds]{}, noise = 0;
    V feet{}, before{}, gust{};
    float stride = 0;
    bool legs = false;
    city::CarPose cars[32]{}, old[32]{};
    int parked = 0;
    crowd::Body kids[96]{};
    int young = 0;
} g;

// Four-block cells. Only the cells beside a contact and the list of displaced
// things are visited. A sleeping article has no solver slot or ground queries.
int cell(float x) { return (std::min)(255, (std::max)(0, int(x / 4096))); }
void locate(int i, bool present = true) {
    Article& a = g.items[i];
    const int c = present ? cell(a.b.p.x)*256 + cell(a.b.p.z) : -1;
    if (c == a.cell) return;
    if (a.cell >= 0) {
        int* link = &g.head[a.cell];
        while (*link != i) link = &g.items[*link].next;
        *link = a.next;
    }
    a.cell = c;
    if (c >= 0) { a.next = g.head[c]; g.head[c] = i; }
}
template<class F> void nearTo(V p, float reach, F f) {
    for (int x = cell(p.x-reach); x <= cell(p.x+reach); ++x)
        for (int z = cell(p.z-reach); z <= cell(p.z+reach); ++z)
            for (int i = g.head[256*x+z]; i >= 0;) {
                const Article& a = g.items[i];
                const int next = a.next;
                if (a.outside && flat(p-a.b.p) <= reach*reach) f(i);
                i = next;
            }
}
void make(Article& a, const Row& r, V foot, float size) {
    a.kind = r.kind; a.mesh = r.mesh; a.torn = r.torn; a.size = size; a.centred = false;
    a.m = {r.mass, r.radius*size, r.half*size, feel[r.kind].bounce, feel[r.kind].drag};
    a.home = foot - V{0, a.height(), 0};
    a.reset();
}
bool open() {
    size_t n = 0, bytes = 0;
    const auto* rows = static_cast<const Row*>(city::section("LOOS", bytes));
    if (!rows || bytes % sizeof(Row)) return false;
    if (g.file == rows) return true;
    const auto* things = static_cast<const city::Thing*>(city::section("THNG", n));
    if (!things || n % sizeof(city::Thing)) return false;
    n /= sizeof(city::Thing);
    g.file = rows;
    g.head.fill(-1);
    g.byThing.assign(n, -1);
    const int first = int(city::first_prop());
    std::vector<const Row*> lookup(65536);
    for (size_t i = 0; i < bytes/sizeof(Row); ++i) {
        const Row& r = rows[i];
        if (r.mesh < 0 || r.mesh >= 65536-first || unsigned(r.kind) >= Kinds ||
            !(r.radius >= 1 && r.radius < 1000 && r.half >= 0 && r.half < 1500 && r.mass > 0)) continue;
        lookup[first+r.mesh] = &r;
        // -2 is a street article, never one of the scraps shaken out of bin bags.
        if (r.torn != -2 && (r.kind == Can || r.kind == Paper || r.kind == Fruit)) g.scraps[r.kind == Can ? 0 : r.kind == Paper ? 1 : 2] = r;
    }
    g.items.clear(); g.changed.clear(); g.awake.clear(); g.waiting.clear();
    for (size_t i = 0; i < n; ++i) {
        const city::Thing& t = things[i];
        if (!lookup[t.mesh] || t.reach <= 0 || !t.scale) continue;
        Article a;
        make(a, *lookup[t.mesh], down(t.p), t.scale/4096.f);
        a.yaw = -t.yaw*(street::pi/32768); a.tint = t.tint; a.seed = t.seed; a.thing = int(i);
        if (a.kind == Bin && a.m.radius < 145) a.m.mass = 15;
        g.byThing[i] = int(g.items.size());
        g.items.push_back(a);
        locate(g.byThing[i]);
    }
    g.firstCrumb = int(g.items.size());
    const size_t total = g.items.size()+crumbs;
    g.items.resize(total); g.changed.reserve(total); g.awake.reserve(capacity); g.waiting.reserve(total);
    const std::lock_guard<std::mutex> lock(scene.gate);
    scene.show.clear(); scene.restore.clear(); scene.show.reserve(total); scene.restore.reserve(total);
    scene.hidden.assign(n,0);
    scene.count = 0; scene.room = crumbs;
    return true;
}

float distance(int i) { return squared(g.items[i].b.p-g.feet); }
void wake(int i) {
    Article& a = g.items[i];
    if (!a.changed) { a.changed = true; g.changed.push_back(i); }
    if (a.queued) return;
    a.queued = true;
    if (g.awake.size() < capacity) g.awake.push_back(i);
    else {
        int* farthest = &g.awake[0];
        for (int& j : g.awake) if (distance(j) > distance(*farthest)) farthest = &j;
        if (distance(i) < distance(*farthest)) std::swap(*farthest, i);
        g.waiting.push_back(i);
    }
}
// Release the load above the missing support, including a second course
// of tins or a shopping bag which straddled three larger sacks.
void lift(int i, int depth = 0) {
    Article& a = g.items[i];
    if (a.queued || depth > 12) return;
    wake(i); a.b.quiet = 0;
    nearTo(a.b.p, a.m.radius+420, [&](int j) {
        Article& b = g.items[j];
        const V d = b.b.p-a.b.p;
        if (d.y >= -4 || -d.y > a.b.support(a.m)+b.b.support(b.m)+60 ||
            flat(d) > sq(a.m.radius+b.m.radius+12)) return;
        lift(j, depth+1);
    });
}
void hear(Article& a, float speed, bool hers) {
    if (speed < 9 || flat(a.b.p-g.feet) > sq(30*metre)) return;
    const auto& f = feel[a.kind];
    unsigned& last = g.last[a.kind];
    if (!last || g.now-last >= unsigned((29+f.perSecond)/f.perSecond)) {
        const float p[] = {a.b.p.x, -a.b.p.y, a.b.p.z};
        citysound::play(f.hit, p, limit(speed/65, .16f, .93f), f.pitch*(.96f+.01f*float(a.seed%9)));
        last = g.now;
    }
    if (speed > 21 && (!g.noise || g.now-g.noise >= 22)) {
        trifle::clatter(a.b.p.x, -a.b.p.y, a.b.p.z, hers);
        g.noise = g.now;
    }
}
void burst(Article& a) {
    if (a.split || a.torn < 0) return;
    a.split = true;
    int k = 0;
    for (int i = g.firstCrumb; i < int(g.items.size()) && k < 3; ++i) {
        Article& b = g.items[i];
        if (b.changed || g.scraps[k].mass <= 0) continue;
        const float angle = float(a.seed%30)+2.1f*k;
        const V dir{std::cos(angle), 0, std::sin(angle)};
        const V p = a.b.p - V{0,a.m.radius*.9f,0};
        make(b, g.scraps[k], p, .85f);
        b.yaw = angle; b.seed = a.seed+unsigned(k);
        b.b.kick(b.m, a.b.v*.25f + dir*(18.f+k*3) - V{0,14.f+5*k,0});
        locate(i); wake(i); ++k;
    }
}
void kick(int i, V impulse, bool hers, bool tear = false) {
    Article& a = g.items[i];
    lift(i);
    a.b.kick(a.m, impulse);
    const float speed = norm(impulse);
    if (a.kind == Bag) {
        a.b.spin *= .68f;
        a.flex = .4f;
        if (tear) burst(a);
    }
    hear(a, speed, hers);
}

// A swept shin and instep on either side of the path. The foot on the
// advancing side supplies most of the impulse, even on a glancing touch.
void feet(float yaw) {
    const V travel = g.feet-g.before;
    const float speed = norm(horizontal(travel));
    if (speed > 270 || std::fabs(travel.y) > 600 || (speed < 1 && travel.y < 8)) return;
    const V way = unit(horizontal(travel), {std::sin(yaw),0,std::cos(yaw)});
    const V across{way.z,0,-way.x};
    g.stride = std::fmod(g.stride+speed*.0092f, 2*street::pi);
    const float swing = std::sin(g.stride);
    nearTo(g.feet, 740, [&](int i) {
        Article& a = g.items[i];
        Body& b = a.b;
        if (b.lock) return;
        const float h = b.support(a.m), bottom = b.p.y+h, top = b.p.y-h;
        if ((a.kind==Crate || a.kind==Bin || a.kind==Table) && std::fabs(top-g.feet.y)<6 && std::fabs(travel.y)<8 && city::over::standing()) return; // JOY over
        if (bottom < g.feet.y-(travel.y > 8 ? 610 : 285) || top > g.feet.y+24) return;
        const bool land = travel.y > 8 && top > g.before.y-100 && flat(b.p-g.feet) < sq(135+a.m.radius);
        V push{};
        float closest = 1e9f;
        for (float side : {-1.f, 1.f}) {
            const V leading = across*(side*48) + way*(49+side*swing*49);
            const V start = g.before+leading;
            const V nearest = start+horizontal(travel)*limit(dot(horizontal(b.p-start),travel)/(speed*speed+1),0,1);
            const V d = horizontal(b.p-nearest);
            const float q = flat(d);
            if (q >= closest || (!land && (q > sq(a.m.radius+62) || dot(d,way) < -a.m.radius*.55f))) continue;
            closest = q;
            push = unit(way*(land?.19f:.72f)+unit(d,way)*(land?.86f:.46f),way);
        }
        if (closest > 1e8f) return;
        const float force = limit(1.32f/(.77f+.15f*std::sqrt(a.m.mass)), .44f, 1.6f);
        const float run = limit((speed-23)/42, 0, 1);
        const float forward = (land ? travel.y*.52f+speed*.46f : speed*(.65f+.61f*run))*force;
        const float up = land ? forward*.38f : forward*(.05f+.36f*run);
        kick(i, push*forward-V{0,up,0}, true, speed > 74 && (a.seed+g.now)%3 == 0);
    });
}

// Relative to the box of the car, measured at both ends of its step.
void traffic(bool riding, float yaw) {
    const int n = city::life_round(g.feet.x,-g.feet.y,g.feet.z,14000,g.cars,31);
    int count = n;
    if (riding) {
        auto& c = g.cars[count++];
        c = {}; c.p[0] = g.feet.x; c.p[1] = -g.feet.y; c.p[2] = g.feet.z;
        c.q[1] = std::sin(.5f*yaw); c.q[3] = std::cos(.5f*yaw);
    }
    size_t bytes = 0;
    const auto* model = static_cast<const city::Mesh*>(city::section("MESH",bytes));
    for (int k = 0; k < count; ++k) {
        const auto& c = g.cars[k];
        const V p = down(c.p);
        V was = p;
        for (int j = 0; j < g.parked; ++j) if (g.old[j].same(c)) { was = down(g.old[j].p); break; }
        if (flat(was-p) > sq(700)) was = p;
        // Traffic poses include the model's half turn (its nose is local -Z).
        const float turn = 2*std::atan2(c.q[1],c.q[3]) - (k < n ? street::pi : 0.f);
        float half = 375, front = 880, rear = 880;
        const unsigned id = city::first_prop()+unsigned(c.number);
        if (model && c.number >= 0 && id < bytes/sizeof(city::Mesh)) {
            const auto& m = model[id];
            const float length = std::sqrt((std::max)(1.f,m.r*m.r-2*half*half));
            front = (std::max)(350.f,length-m.c[2]); rear = (std::max)(350.f,length+m.c[2]);
        }
        const Contact hit{was,p,turn,half,front,rear,1200};
        const V along{std::sin(turn),0,std::cos(turn)}, right{along.z,0,-along.x};
        const float speed = norm(horizontal(p-was));
        nearTo(p, (std::max)(front,rear)+920,[&](int i) {
            Article& a = g.items[i];
            if ((!a.queued && speed < 1) || !hit.overlaps(a.b.p,a.m.radius)) return;
            const V d = a.b.p-p;
            const float u = dot(d,right), v = dot(d,along);
            const float side = half+a.m.radius-std::fabs(u);
            const float end = (v > 0 ? front : rear)+a.m.radius-std::fabs(v);
            const V out = side < end ? right*(u < 0 ? -1.f : 1.f) : along*(v < 0 ? -1.f : 1.f);
            const float towards = (std::max)(dot(p-was-a.b.v,out),(std::min)(side,end)*.36f);
            if (towards > .5f) kick(i,out*(std::min)(160.f,towards*1.15f)-V{0,(std::min)(28.f,speed*.23f),0},k == n);
        });
    }
    g.parked = count;
    std::copy_n(g.cars,count,g.old);
}

// Ground and moving supports are heights in the solver's down-positive frame.
// Use the last centre for the horizontal sweep, even after pair separation.
void against(Article& a) {
    auto& b = a.b;
    const float h = b.support(a.m);
    cityphys::Walk w;
    w.who = -1; w.radius = a.m.radius; w.climb = 5; w.height = 2*h;
    w.from[0] = a.previous.x; w.from[1] = -a.previous.y-h; w.from[2] = a.previous.z;
    w.to[0] = b.p.x; w.to[1] = -b.p.y-h; w.to[2] = b.p.z;
    const auto stop = cityphys::slide(w);
    if (stop.stuck) {
        b.p.x = a.previous.x; b.p.z = a.previous.z; b.v.x = b.v.z = 0;
    } else {
        b.p.x = stop.pos[0]; b.p.z = stop.pos[2];
        const V n{stop.normal[0],0,stop.normal[2]};
        const float speed = -dot(b.v,n);
        if (speed > 0) {
            b.v = b.v+n*(speed*(1+a.m.bounce));
            b.spin *= -.46f;
            hear(a,speed,false);
        }
    }
    const float floor = -cityphys::under(b.p.x,-a.previous.y-h,b.p.z,10,a.m.radius*.54f).y;
    if (b.p.y+h > floor) {
        b.p.y = floor-h;
        b.v.y = (std::min)(0.f,b.v.y);
    }
}
bool clear(V from, V to, float radius) {
    for (int j = 0; j < g.young; ++j) {
        const auto& c = g.kids[j];
        if (-(std::min)(from.y,to.y) < c.y-radius || -(std::max)(from.y,to.y) > c.y+c.tall*metre+radius) continue;
        const V d = horizontal(to-from);
        const V offset{c.x-from.x,0,c.z-from.z};
        if (dot(offset,d) < 0) continue; // a child has approached a still prop, let it roll away
        const float t = limit(dot(offset,d)/(1+flat(d)),0,1);
        if (flat(offset-d*t) < sq(radius+c.half+c.deep+70)) return false;
    }
    return true;
}
void advance(int i) {
    Article& a = g.items[i];
    a.advanced = a.displaced = true;
    auto& b = a.b;
    a.previous = b.p; a.lastAngle = b.angle;
    const float before = b.v.y;
    const float oldH = b.support(a.m);
#ifdef WITH_RIDES
    toys::P foot{b.p.x,-b.p.y-oldH,b.p.z}; // JOY toys
    if (toys::carry(foot)) { b.p={foot.x,-foot.y-oldH,foot.z}; b.quiet=0; }
#endif
    const auto base = cityphys::under(b.p.x,-b.p.y-oldH,b.p.z,10,a.m.radius*.54f);
    V slope{};
    int supports = 0;
    auto ground = [&](V from, V to, const Material& m, float& floor) {
        floor = -cityphys::ground(to.x,-from.y,to.z);
        if (base.kind != cityphys::GROUND && base.y > -floor)
            floor = -cityphys::under(to.x,-from.y-oldH,to.z,10,m.radius*.54f).y;
        // A kerb is too low for the city wall sweep to see on every street.
        if (floor < from.y+oldH-18 && floor < -cityphys::ground(from.x,-from.y,from.z)-18) return false;
        if (flat(from-to) > .0001f && !clear(from,to,(std::max)(m.radius,oldH))) return false;
        slope = {}; supports = 0;
        nearTo(to,m.radius+390,[&](int j) {
            if (j == i) return;
            const Article& s = g.items[j];
            const V delta = s.b.p-to;
            const float r = m.radius+s.m.radius;
            if (delta.y < 4 || flat(delta) > sq(r*.91f)) return;
            // Bottles stand inside an open crate on its bottom slats.
            const bool milk = s.kind == MilkCrate && a.kind == Bottle && std::fabs(s.b.angle) < .1f;
            float top = s.b.p.y - s.b.support(s.m);
            if (milk) top = s.b.p.y+s.height()-10;
            else if (!m.halfHeight && !s.m.halfHeight)
                top = s.b.p.y-std::sqrt((std::max)(0.f,r*r-flat(delta)))+m.radius;
            if (top >= from.y+oldH-9 && top < floor) floor = top;
            if (!m.halfHeight && !s.m.halfHeight && std::fabs(top-to.y-oldH) < 12) {
                slope = slope-horizontal(delta)*(1/r);
                ++supports;
            }
        });
        return true;
    };
    b.step(a.m,ground);
    const float line=-tide::sea(b.p.x,b.p.z);
    if (a.previous.y+oldH < line && b.p.y+b.support(a.m) >= line && before>4 &&
        (city::lies(b.p.x+city::kX*1024,b.p.z+city::kZ*1024)&7)==6) { // JOY bots
        city::water_entry().offer(b.p.x,b.p.z,limit((before+a.m.radius*.24f)/83,.27f,1.45f));
        b.v=b.v*.43f;
    }
    if (b.p.y+oldH>line && base.matter==cityphys::WATER) {
        b.v.x*=.91f; b.v.z*=.91f;
        if (a.floats()) {
            const float at=line-.18f*oldH;
            b.p.y+=(at-b.p.y)*.19f;
            b.v.y*=.24f;
            b.quiet=0;
        }
    }
    // Roll out of a saddle once the props which held it on both sides part.
    if (supports && b.v.y == 0 && flat(slope) > sq(supports*.19f)) {
        b.v = b.v+slope*(2.4f/supports);
        b.quiet = 0;
    }
    if (before > 7 && b.v.y <= 0) {
        hear(a,before,false);
        if (a.kind == Bag) {
            a.press = limit(before*.006f,0,.28f);
            a.flex -= a.press*1.6f;
        }
    }
    if (a.kind == Bag) {
        a.press *= .76f;
        a.flex = .78f*a.flex-.32f*a.bend-.065f*b.spin;
        a.bend = limit(a.bend+a.flex,-.9f,.9f);
        b.spin *= .78f;
    }
}
void pairs(int i) {
    Article& a = g.items[i];
    nearTo(a.b.p,a.m.radius+400,[&](int j) {
        if (j == i) return;
        Article& b = g.items[j];
        if (b.advanced && j < i) return;
        V d = b.b.p-a.b.p;
        const float range = a.m.radius+b.m.radius;
        if (flat(d) >= range*range || std::fabs(d.y) >= a.b.support(a.m)+b.b.support(b.m)-.5f) return;
        if ((a.kind == MilkCrate && b.kind == Bottle && std::fabs(a.b.angle) < .1f) ||
            (b.kind == MilkCrate && a.kind == Bottle && std::fabs(b.b.angle) < .1f)) return;
        const bool round = !a.m.halfHeight && !b.m.halfHeight;
        if (round && squared(d) >= range*range-.5f) return;
        if (!b.queued && a.b.quiet && round && squared(d) >= sq(range-.5f)) return; // JOY net: resting contact must not wake the pile
        if (!b.queued) lift(j);
        if (!b.displaced) {
            b.previous = b.b.p; b.lastAngle = b.b.angle;
            b.displaced = true;
        }
        // The Home solver uses spheres. A pair of cans which overlap in
        // height push on their sides, independent of the height of the rim.
        const float y = b.b.p.y, vy = b.b.v.y, uy = a.b.v.y;
        if (!round) { b.b.p.y = a.b.p.y; a.b.v.y = b.b.v.y = 0; }
        const V old = b.b.v;
        collide(a.b,a.m,b.b,b.m);
        if (!round) { b.b.p.y = y; b.b.v.y = vy; a.b.v.y = uy; }
        const V transfer = horizontal(b.b.v-old);
        if (flat(transfer) > 4) {
            b.b.axis = cross(V{0,-1,0},unit(transfer));
            b.b.spin = limit(norm(transfer)/b.m.radius*.51f,0,.26f);
            hear(b,norm(transfer),false);
        }
    });
}
void settle() {
    for (int i:g.changed) {
        auto& a=g.items[i];
        const auto p=a.b.p;
        if (!a.queued && a.floats() && p.y>1800 && p.y+a.height()>-tide::sea(p.x,p.z) &&
            cityphys::under(p.x,-p.y,p.z).matter==cityphys::WATER) {
            wake(i); a.b.quiet=0;
        }
    }
    if (g.awake.empty()) return;
    const size_t count = g.awake.size();
    std::array<int, capacity> ids{};
    std::copy_n(g.awake.begin(),count,ids.begin());
    g.young = 0;
    const int n = city::life_bodies(g.feet.x,-g.feet.y,g.feet.z,50*metre,g.kids,96);
    for (int k = 0; k < n; ++k) if (g.kids[k].trait & crowd::Young) g.kids[g.young++] = g.kids[k];
    for (size_t k = 0; k < count; ++k) advance(ids[k]);
    for (size_t k = 0; k < count; ++k) pairs(ids[k]);
    // Separation can push a sleeper below the paving on the very tick
    // it wakes. Sweep both participants, even when all 48 slots were full.
    for (int i : g.changed) {
        Article& a = g.items[i];
        if (!a.displaced) continue;
        a.advanced = a.displaced = false;
        if (!clear(a.previous,a.b.p,(std::max)(a.m.radius,a.height()))) {
            a.b.p.x = a.previous.x; a.b.p.z = a.previous.z; a.b.v.x = a.b.v.z = 0;
        }
        against(a);
        locate(i);
        if (a.b.asleep()) {
            a.press = a.flex = a.bend = 0; a.b.lock = 0; a.queued = false;
            a.previous = a.b.p; a.lastAngle = a.b.angle;
        }
    }
    for (auto* v : {&g.awake,&g.waiting})
        v->erase(std::remove_if(v->begin(),v->end(),[](int i){return !g.items[i].queued;}),v->end());
    while (!g.waiting.empty()) {
        auto best = std::min_element(g.waiting.begin(),g.waiting.end(),[](int a,int b){return distance(a)<distance(b);});
        if (g.awake.size() == capacity) {
            auto last = std::max_element(g.awake.begin(),g.awake.end(),[](int a,int b){return distance(a)<distance(b);});
            if (distance(*best) >= distance(*last)) break;
            std::iter_swap(best,last);
            continue;
        }
        g.awake.push_back(*best); *best = g.waiting.back(); g.waiting.pop_back();
    }
}
void publish() {
    const std::lock_guard<std::mutex> lock(scene.gate);
    g.gust = scene.wind;
    scene.show.clear();
    for (size_t k = 0; k < g.changed.size();) {
        const int i = g.changed[k];
        Article& a = g.items[i];
        if (!a.outside || (distance(i) > keep*keep && squared(a.home-g.feet) > keep*keep)) {
            if (a.queued) {
                for (auto* v : {&g.awake,&g.waiting}) v->erase(std::remove(v->begin(),v->end(),i),v->end());
            }
            if (a.thing >= 0) scene.restore.push_back(unsigned(a.thing) | (a.outside ? 0u : 0x80000000u));
            a.reset(); locate(i,a.thing >= 0);
            g.changed[k] = g.changed.back(); g.changed.pop_back();
            continue;
        }
        Picture pic;
        pic.row = a.thing;
        pic.p = a.b.p; pic.last = a.previous; pic.yaw = a.yaw; pic.pivot = a.centred ? 0.f : a.height();
        pic.axis = a.b.axis; pic.angle = a.b.angle; pic.old = a.lastAngle;
        pic.m.mesh = unsigned(a.split ? a.torn : a.mesh);
        pic.m.scale = a.size; pic.m.tint = a.tint; pic.m.seed = a.seed;
        if (a.kind == Bag) {
            // Mesh-local height of the pivot, squeeze and lag at the neck.
            pic.m.seed = unsigned(pic.pivot/a.size) | (unsigned(255*a.press)<<8) | (unsigned(128+120*a.bend)<<16);
        }
        scene.show.push_back(pic);
        ++k;
    }
    scene.room = crumbs;
    for (int i : g.changed) if (i >= g.firstCrumb) --scene.room;
}
void fruit() {
    Scene::Spill batch[240];
    int n;
    {
        const std::lock_guard<std::mutex> lock(scene.gate);
        n = scene.count;
        std::copy_n(scene.fruit,n,batch);
        scene.room -= n; scene.count = 0;
    }
    for (int i = g.firstCrumb; n && i < int(g.items.size()); ++i) {
        Article& a = g.items[i];
        if (a.changed) continue;
        const auto& f = batch[--n];
        make(a,{f.mesh,Fruit,f.radius,0,.17f,-1},f.p+V{0,f.radius,0},1);
        a.centred = true;
        locate(i); kick(i,f.v,true);
    }
}
} // namespace

// JOY over. Give the runner only what is still upright, including moved crates.
void resting(float x,float z,void (*take)(float,float,float,float,float,int)) {
    if (!g.file) return;
    nearTo({x,0,z},2100, [&](int i) {
        const Article& a=g.items[i];
        if ((a.kind==Crate || a.kind==Bin || a.kind==Table) && a.b.asleep() && std::fabs(a.b.angle)<.12f)
            take(a.b.p.x,-a.b.p.y,a.b.p.z,a.m.radius,a.height(),a.kind);
    });
}
void step(const float feet_[3], float yaw, bool legs, bool riding) {
    if (!open()) return;
    ++g.now;
    g.before = g.feet; g.feet = down(feet_);
    fruit();
    if (legs && g.legs) feet(yaw);
    g.legs = legs;
    traffic(riding,yaw);
    if (g.now%15 == 0 && flat(g.gust) > .16f) nearTo(g.feet,28*metre,[](int i) {
        Article& a = g.items[i];
        if (a.kind == Paper && !a.queued && (a.seed+g.now/15)%8 == 0)
            kick(i,g.gust*36-V{0,14,0},false);
    });
    settle();
    publish();
}
bool set_out(int thing, bool out) {
    if (!open() || unsigned(thing) >= g.byThing.size() || g.byThing[thing] < 0) return false;
    g.items[g.byThing[thing]].outside = out;
    return true;
}
void shut() {
    const std::lock_guard<std::mutex> lock(scene.gate);
    scene.show.clear(); scene.restore.clear(); scene.hidden.clear();
    scene.wind = {}; scene.room = scene.count = 0;
    g.file = nullptr; g.legs = false; g.parked = 0; g.gust = {};
}
int trace(const float from[3], const float way[3], float& distance_) {
    if (!open()) return -1;
    const V start = down(from), dir = down(way);
    int best = -1;
    const float range = (std::min)(distance_,120*metre);
    for (float d = 0; d < range && d < distance_; d += 3072) {
        nearTo(start+dir*(d+1536),2150,[&](int i) {
            const Article& a = g.items[i];
            // Ray against a closed cylinder about the current tipping axis.
            const V up = a.b.rotation().y;
            const V delta = start-a.b.p;
            const float y = dot(delta,up), vy = dot(dir,up);
            const V h = delta-up*y, v = dir-up*vy;
            const float aa = dot(v,v), bb = dot(h,v), cc = dot(h,h)-sq(a.m.radius), disc = bb*bb-aa*cc;
            if (disc < 0 || (aa < 1e-6f && cc > 0)) return;
            float lo = 0, hi = distance_;
            if (aa > 1e-6f) { const float s = std::sqrt(disc); lo = (std::max)(lo,(-bb-s)/aa); hi = (std::min)(hi,(-bb+s)/aa); }
            if (std::fabs(vy) < 1e-5f) { if (std::fabs(y) > a.height()) return; }
            else {
                const float t = -y/vy, r = a.height()/std::fabs(vy);
                lo = (std::max)(lo,t-r); hi = (std::min)(hi,t+r);
            }
            if (hi >= lo && lo < distance_) { best = i; distance_ = lo; }
        });
    }
    return best;
}
void shot(int id, const float way[3], float power) {
    if (unsigned(id) >= g.items.size()) return;
    const float speed = limit(power*32/(1+.48f*g.items[id].m.mass),12,135);
    kick(id,down(way)*speed-V{0,speed*.27f,0},true,true);
}
bool hook(float x, float y, float z, float u, float v, float w) {
    const float from[] = {x,y,z};
    const V d{u-x,v-y,w-z}, dir = unit(d);
    const float way[] = {dir.x,dir.y,dir.z};
    float reach = norm(d);
    const int id = trace(from,way,reach);
    if (id < 0) return false;
    kick(id,down(way)*38-V{0,21,0},true);
    return true;
}
void draw(const city::View& v, std::vector<city::Moving>& list, float share) {
    const std::lock_guard<std::mutex> lock(scene.gate);
    auto& hidden = scene.hidden;
    scene.wind = {-v.from[0]*v.wind,0,-v.from[1]*v.wind};
    spill = &spillIntoStreet;
    for (unsigned row : scene.restore) {
        const unsigned i = row & 0x7fffffffu;
        if (i >= hidden.size()) continue;
        if (i == row) city::hide(i,false);
        hidden[i] = 0;
    }
    scene.restore.clear();
    for (const auto& a : scene.show) {
        if (unsigned(a.row) < hidden.size() && !hidden[a.row]) { city::hide(unsigned(a.row),true); hidden[a.row] = 1; }
        city::Moving m = a.m;
        const V p = a.last+(a.p-a.last)*share;
        const float t = (a.old+(a.angle-a.old)*share)*.5f;
        const float s = std::sin(t), c = std::cos(t), u = std::sin(a.yaw*.5f), w = std::cos(a.yaw*.5f);
        const float x = -s*a.axis.x, z = -s*a.axis.z;
        m.q[0] = x*w-z*u; m.q[1] = c*u; m.q[2] = z*w+x*u; m.q[3] = c*w;
        m.p[0] = p.x+2*z*c*a.pivot;
        m.p[1] = -p.y-(1-2*(x*x+z*z))*a.pivot;
        m.p[2] = p.z-2*x*c*a.pivot;
        list.push_back(m);
    }
}
} }
