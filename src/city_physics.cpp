// city_physics.h on Jolt Physics 5.7.0. Two pictures of the same city: walls::Plan holds every upright outline and
// answers walkers, cars and rays exactly and at once; Jolt gets the ground and walls round the focus, built by a worker
// eight blocks square at a time, and moves whatever was knocked loose. A prop costs nothing until something comes near.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include "tide_floats.h" // JOY tide
#include "tide_bay.h" // JOY tide
#include <windows.h>
#ifndef NDEBUG                          // jolt.lib is a release library, whoever links it
#define NDEBUG
#endif
#ifndef JPH_USE_SSE4_2                  // as thirdparty/jolt_sse was built: no AVX anywhere
#define JPH_USE_SSE4_1
#define JPH_USE_SSE4_2
#endif
#pragma warning(push, 0)
#include <Jolt/Jolt.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/ScaledShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>
#pragma warning(pop)
#include <malloc.h>
#include <atomic>
#include <mutex>
#include <thread>
#include "city_data.h"
#include "flat_grid.h" // JOY flats
#include "tide.h"
#include "city_physics.h"
#include "dive_bed.h" // JOY dive
#include "stride.h" // JOY stride
#include "city_rides.h"
#include "toys.h" // JOY toys
#include "city_fittings.h"
#include "city_walls.h"
#include "city_physics_steps.h"
#include "city_pier.h"
#include "shortage.h"

namespace trmod { namespace cityphys {
namespace {
namespace J = JPH;
using walls::Outline;
using walls::Hit;
using walls::Piece;

// kWater, kBed and kDeck are city_gl.h's: low water, the river's floor, how thick a bridge is.
constexpr float kBlock = 1024.f, kBed = -2560.f - 1700.f, kDeck = 420.f, kKerb = 48.f,
    kDt = 1.f / 30.f;
constexpr float kGravity = 6.f * 900.f / kUnits;                // the game's own: six units per step per step
// blocks; a chunk of the ring may be kReach + 1.5 kChunk away
constexpr int kChunk = 8, kReach = 48, kLeave = 64;
constexpr int kSlots = 768, kCars = 96, kNear = 96;
constexpr float kLight = 40.f;                                  // kg a walker brushes aside
constexpr uint8_t FIXED = 1, LOOSE = 2, BREAKS = 1, TOPPLES = 2, ROLLS = 4;     // bodies.py
constexpr unsigned kLooseBit = 32;

struct BodyRow {
    uint8_t kind, matter, flags, parts;
    uint32_t first;
    float mass, friction, bounce, snap, half[3], mid[3];
};
struct PartRow { uint16_t shape, turn; float share, half[3], mid[3]; };
struct WallRow { float a[2], b[2], half, low, high; uint32_t matter; };
struct PrismRow { uint32_t first, count; float low, high; };
struct DeepRow { float x0, z0, x1, z1, y, low; uint32_t dry, pad; };    // DEEP of ocean.py: a berth dug out
struct PlatRow { float a[3], b[3], half, thick; uint32_t surface, pad[3]; };
static_assert(sizeof(BodyRow) == 48 && sizeof(PartRow) == 32 && sizeof(WallRow) == 32, "bodies.py");
static_assert(sizeof(PrismRow) == 16 && sizeof(PlatRow) == 48, "kingsmere.py");

// ---------------------------------------------------------------------------------------------- memory and time
std::atomic<size_t> g_bytes{0};
std::atomic<uint32_t> g_allocs{0};
DWORD g_control = 0;

void tally(size_t bytes) {
    g_bytes += bytes;
    if (GetCurrentThreadId() == g_control) ++g_allocs;
}
// Jolt takes what it is given for good: no memory has to be thrown (load(), step() and the worker catch it).
void* jolt_alloc(size_t n) {
#ifdef TRR_SHORT
    if (short_refuses(n)) throw std::bad_alloc();
#endif
    void* p = malloc(n);
    if (!p && n) throw std::bad_alloc();
    if (p) tally(_msize(p));
    return p;
}
void* jolt_realloc(void* p, size_t, size_t n) {
    const size_t old = p ? _msize(p) : 0;
#ifdef TRR_SHORT
    if (short_refuses(n)) throw std::bad_alloc();
#endif
    void* q = realloc(p, n);
    if (!q && n) throw std::bad_alloc();
    if (q) { g_bytes -= old; tally(_msize(q)); }
    return q;
}
void jolt_free(void* p) {
    if (p) g_bytes -= _msize(p);
    free(p);
}
// The size goes in front of the block, because _aligned_msize wants to know the alignment again.
void* jolt_aligned(size_t n, size_t a) {
    const size_t head = (std::max)(a, size_t(16));
#ifdef TRR_SHORT
    if (short_refuses(n)) throw std::bad_alloc();
#endif
    auto* p = static_cast<uint8_t*>(_aligned_offset_malloc(n + head, a, 0));
    if (!p) throw std::bad_alloc();
    reinterpret_cast<size_t*>(p + head)[-1] = head;
    reinterpret_cast<size_t*>(p + head)[-2] = n;
    tally(n);
    return p + head;
}
void jolt_aligned_free(void* p) {
    if (!p) return;
    const size_t* h = static_cast<size_t*>(p);
    g_bytes -= h[-2];
    _aligned_free(static_cast<uint8_t*>(p) - h[-1]);
}
void jolt_trace(const char*, ...) {}

int64_t now() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }
float ms(int64_t ticks) {
    static const double f = [] { LARGE_INTEGER q; QueryPerformanceFrequency(&q); return 1000. / double(q.QuadPart); }();
    return float(double(ticks) * f);
}

// ---------------------------------------------------------------------------------------------- what Jolt asks
enum : J::ObjectLayer { STILL, FREE, DRIVEN, FALLEN }; // BODY: don't collide with the walker we just replaced
struct Layers final : J::BroadPhaseLayerInterface {
    J::uint GetNumBroadPhaseLayers() const override { return 2; }
    J::BroadPhaseLayer GetBroadPhaseLayer(J::ObjectLayer l) const override {
        return J::BroadPhaseLayer(l == STILL ? 0 : 1);
    }
};
struct Broad final : J::ObjectVsBroadPhaseLayerFilter {
    bool ShouldCollide(J::ObjectLayer a, J::BroadPhaseLayer b) const override {
        return a == FREE || a == FALLEN || (a == DRIVEN && b == J::BroadPhaseLayer(1));
    }
};
struct Pairs final : J::ObjectLayerPairFilter {
    bool ShouldCollide(J::ObjectLayer a, J::ObjectLayer b) const override {
        return a == FREE || b == FREE || ((a == FALLEN || b == FALLEN) && a != DRIVEN && b != DRIVEN);
    }
};

enum : uint8_t { OFF, ASKED, BUILT, LIVE, GOING };
struct Chunk {
    std::atomic<uint8_t> state{OFF};
    // The ground; what stands on it. Made and freed by the worker, who touches nothing of Jolt's world: a lock he holds
    // while something else has his processor would stop the game.
    J::Ref<J::Shape> shape[2];
    J::BodyID id[2];
    int n = 0;
    bool poor = false;                 // the worker had no memory for it: asked for again a second later
};
struct Slot {                           // a prop that is awake, near something awake, or not where it was
    int thing = -1;
    J::Body* body = nullptr;            // null: out of Jolt's world, kept for the picture
    bool moved = false, broken = false, awake = false, taken = false;
    int quiet = 0, idle = 0;            // steps nobody needed it; steps awake without getting anywhere
    float lastSea = -2560;              // JOY tide. Let sleeping flotsam follow the water.
    int about = 0;                      // steps awake within a hand's breadth of `stay`
    float stay[3] = {};
    float p[3] = {}, q[4] = {}, p0[3] = {}, q0[4] = {};     // p0, q0: what the renderer saw last
    float off[3] = {1e30f, 0, 0};       // where it was when what lies on it was last woken
    float box[6] = {}, seen[4] = {1, 1, 0, 0};      // bounds; where neighbours were already looked for
};
struct Driven {                         // a car's or walker's double, for loose things to run into
    int who = 0;
    bool car = false, in = false;
    J::Body* body = nullptr;
    float half[3] = {}, from[3] = {}, to[3] = {}, turn[4] = {};
    uint32_t seen = 0;
};
struct Snap { int thing; J::Vec3 v; };

struct Listener final : J::ContactListener {
    Snap broke[16];
    std::atomic<int> count{0};
    Heard heard[32];
    int blows = 0, told = 0;
    void hear(const J::Body& a, const J::Body& b, const J::ContactManifold& m);
    void OnContactAdded(const J::Body& a, const J::Body& b, const J::ContactManifold& m, J::ContactSettings&) override;
    J::ValidateResult OnContactValidate(const J::Body& a, const J::Body& b, J::RVec3Arg,
        const J::CollideShapeResult&) override;
};

struct World {
    struct Window { int id; WallRow wall; };
    std::vector<Window> windows;
    Window shattered[32]{};
    int holes=0;
    bool broken(const Piece& p) const {
        if (p.kind!=WALL || p.matter!=GLASS) return false;
        for (int i=0;i<holes;++i) if (shattered[i].id==p.index) return true;
        return false;
    }
    Hill hill; // JOY grid
    // the city file
    sand::Shore beach; // JOY flats
    const int16_t* high = nullptr;
    const uint8_t* surf = nullptr;
    const city::Thing* thing = nullptr;
    const city::Mesh* mesh = nullptr;
    std::vector<BodyRow> fitRows;
    std::vector<PartRow> fitParts;
    const BodyRow* row = nullptr;
    const PartRow* part = nullptr;
    const PlatRow* plat = nullptr;
    const DeepRow* deep = nullptr;
    int size = 0, side = 0, things = 0, plats = 0, deeps = 0;
    uint32_t first_prop = 0;
    std::vector<std::pair<int, int>> salvage;
    std::vector<Outline> flat;          // PART rows in a prop's own axes, z mirrored
    walls::Plan plan;
    struct FloatPiece { size_t piece; int id; float low, high; };
    std::vector<FloatPiece> floats;
    void follow() {
        for (const auto& f:floats) {
            auto& p=plan.piece[f.piece];
            const float h=tide::rise(f.id);
            p.low=f.low+h; p.high=f.high+h;
        }
    }
    steps::Grid tread;
    int original_walls = 0;
    std::vector<Outline> machinery;
    float buried_low = 0, buried_high = 0, buried_x = 0, buried_z = 0;
    std::vector<float> top;             // the highest ground in each of the plan's cells
    std::vector<uint32_t> plat_start;   // PLAT rows by chunk
    std::vector<uint16_t> plat_item;
    std::vector<int16_t> slot_of;       // by thing
    std::vector<J::RefConst<J::Shape>> shape;       // of the props that can move

    // Jolt
    Layers layers;
    Broad broad;
    Pairs pairs;
    Listener listener;
    J::PhysicsSystem sys;
    J::TempAllocatorImplWithMallocFallback scratch{6 << 20};
    J::JobSystemSingleThreaded jobs{J::cMaxPhysicsJobs};

    // streaming
    std::vector<Chunk> chunk;
    std::vector<uint32_t> chunk_start, chunk_item;
    struct Near { int a, b; float d; };
    std::vector<Near> ring;
    std::vector<int> held;              // chunks that are not OFF
    std::thread worker;
    HANDLE bell = CreateSemaphoreW(nullptr, 0, 1 << 20, nullptr);
    int job[256] = {};                  // a chunk, or -1-chunk to throw away
    std::atomic<uint32_t> job_in{0}, job_out{0};
    std::atomic<bool> stop{false};
    int asked = 0, rest = 0;            // rest: so many steps nothing new is asked for
    bool fresh = false;
    std::atomic<float> build_ms{0};
    bool whole = false;                 // Jolt is not in the middle of something: sys.Init() has come to its end, Update() too

    Slot slot[kSlots];
    std::vector<int> spare, used;       // slots
    Driven driven[kCars];
    uint32_t tick = 1;
    int sweep = 0, live = 0;
    Stats stats;
    float calls = 0;

    struct Cand { Outline o; bool soft, off; int slot; } cand[kNear];
    int cands = 0;

    ~World() { if (bell) CloseHandle(bell); }
};
World* g = nullptr;
void (*drop_fallen)(J::PhysicsSystem*) = nullptr;
std::mutex g_gate;

// The renderer's copy: three snapshots, one being written, one read, one waiting.
Snapshot g_snap[3];
constexpr uint32_t kFresh = 4;
std::atomic<uint32_t> g_middle{1};
uint32_t g_back = 2, g_front = 0, g_published = 0;

void publish(World* w) {
    Snapshot& s = g_snap[g_back];
    s.count = 0;
    if (w) for (int k : w->used) {
        Slot& a = w->slot[k];
        if (!a.moved || s.count >= int(sizeof s.item / sizeof *s.item)) continue;
        Moved& m = s.item[s.count++];
        m.thing = uint32_t(a.thing);
        m.state = (a.broken ? BROKEN : 0u) | (a.awake ? AWAKE : 0u) | (a.taken ? TAKEN : 0u);
        memcpy(m.p, a.p, sizeof m.p); memcpy(m.q, a.q, sizeof m.q);
        memcpy(m.p0, a.p0, sizeof m.p0); memcpy(m.q0, a.q0, sizeof m.q0);
        memcpy(a.p0, a.p, sizeof a.p); memcpy(a.q0, a.q, sizeof a.q);
    }
    s.step = ++g_published;
    s.when = now();
    g_back = g_middle.exchange(g_back | kFresh, std::memory_order_acq_rel) & 3;
}

// ---------------------------------------------------------------------------------------------- units
// Jolt counts in metres from the middle of the city.
J::Vec3 metres(const World& w, float x, float y, float z) {
    const float c = w.size * kBlock / 2;
    return J::Vec3((x - c) / kUnits, y / kUnits, (z - c) / kUnits);
}
J::Vec3 metres(const World& w, const float* p) { return metres(w, p[0], p[1], p[2]); }
void units(const World& w, J::Vec3Arg v, float* p) {
    const float c = w.size * kBlock / 2;
    p[0] = v.GetX() * kUnits + c; p[1] = v.GetY() * kUnits; p[2] = v.GetZ() * kUnits + c;
}
J::Quat quat(const float* q) { return J::Quat(q[0], q[1], q[2], q[3]).Normalized(); }
float angle(const city::Thing& t) { return t.yaw * (6.28318531f / 65536.f); }

// ---------------------------------------------------------------------------------------------- the ground
int surface(const World& w, int i, int j) {     // SURF by quarter blocks
    const int n = w.size * 4;
    return i < 0 || j < 0 || i >= n || j >= n ? 0 : w.surf[size_t(i) * n + j];
}
int surface(const World& w, float x, float z) { return surface(w, int(floorf(x / 256)), int(floorf(z / 256))); }
bool wet(int s) { return (s & 7) == WATER; }
float land(const World& w, float u, float v) {  // HGHT by half blocks
    if (w.hill.inside(u,v)) return w.hill.at(u*512,v*512);
    const int n = w.size * 2 + 1;
    u = (std::min)((std::max)(u, 0.f), n - 1.001f);
    v = (std::min)((std::max)(v, 0.f), n - 1.001f);
    const int i = int(u), j = int(v);
    const float f = u - i, k = v - j;
    const int16_t* h = w.high + size_t(i) * n + j;
    return (h[0] * (1 - f) + h[n] * f) * (1 - k) + (h[1] * (1 - f) + h[n + 1] * f) * k;
}
float deck(const World& w, float x, float z, int s) { return land(w, x / 512, z / 512) - (s & 8 ? kKerb : 0); }
int chunk_at(const World& w, float x, float z) {
    const int a = int(floorf(x / kBlock)) / kChunk, b = int(floorf(z / kBlock)) / kChunk;
    return x < 0 || z < 0 || a >= w.side || b >= w.side ? -1 : a * w.side + b;
}
float bed(const World& w, float x, float z) {
    return dive::bed(w.deep,w.deeps,x,z,w.beach.at(x,z)); // JOY dive
}
struct Floor { float y; int surface, plat; bool water; };
// The floor under a point as city::ground of city_gl.cpp has it: the river's bed in water, stairs over the rest.
Floor floor_at(const World& w, float x, float y, float z, float climb = 0) {
    const int s = surface(w, x, z);
    const bool water = wet(s) || (s==SAND && w.beach.covers(x,z)) || ((s & 32) && y < -kDeck);
    Floor f = {water ? bed(w, x, z) : deck(w, x, z, s), water ? int(WATER) : s & 7, -1, water};
    if (water && f.y >= tide::sea(x,z) && w.beach.covers(x,z)) { f.surface = SAND; f.water = false; }
    // A gap under a lift or a broken board may have no tread at all.
    // Never substitute the street overhead for the bottom of that gap.
    if (y>w.buried_low && y<w.buried_high && fabsf(x-w.buried_x)<20500 && fabsf(z-w.buried_z)<20500)
        f={w.buried_low,STONE,-1,false};
    bool closed = false, let = false;
    const int c = chunk_at(w, x, z);
    if (c >= 0) for (uint32_t k = w.plat_start[size_t(c)]; k < w.plat_start[size_t(c) + 1]; ++k) {
        const PlatRow& q = w.plat[w.plat_item[k]];
        const float dx = q.b[0] - q.a[0], dz = q.b[2] - q.a[2], l2 = dx * dx + dz * dz, rx = x - q.a[0],
            rz = z - q.a[2];
        const float t = (rx * dx + rz * dz) / l2, off = rx * dz - rz * dx;
        if (!(t >= 0 && t <= 1) || off * off > q.half * q.half * l2) continue;
        const float top = q.a[1] + (q.b[1] - q.a[1]) * t + (tide::deck(q) ? tide::rise(0) : 0.f);
        if (q.surface & 1024) {             // a kerb let down (kerb_drop.py): only the land over it gives way
            if (closed || (f.plat >= 0 && !let) || y < top - q.thick || y > top + q.pad[0] || (let && top < f.y)) continue;
            let = true;
        } else if (q.surface & 512) {
            if (y < top - q.thick || y > (std::min)(q.a[1],q.b[1]) + q.pad[0] || (closed && top < f.y)) continue;
            closed = true;
        } else if (closed || y < top - q.thick || ((q.surface & 256) ? y > top + 3000.f : top < f.y)) continue;
        f = {top, int(q.surface & 7), w.plat_item[k], false};
    }
    if (!closed && w.tread.side) {
        // A coarse platform may run across a flight. Do not keep the
        // height of the platform above a visible tread within the step.
        const float low = f.plat<0 || f.y>y+climb ? f.y-420 : f.y;
        const float top = w.tread.floor(x,z,low,y+climb);
        if (top > -1e8f) { f.y=top; f.water=false; }
    }
    return f;
}

J::Ref<J::Shape> ground_shape(const World& w, int a, int b) {
    // A quarter block is land, carriageway, water or a bridge with water under it. Half blocks of one kind make two
    // triangles, others eight; where kinds meet stands a kerb, a quay or the side of a bridge.
    constexpr int N = kChunk * 4, V = N + 1;
    enum { LAND, ROAD, BED, SOFFIT, LAYERS, HOLLOW = 4 };
    const int i0 = a * N, j0 = b * N;
    J::VertexList v;
    J::IndexedTriangleList t;
    // Retain the half-row along the beach. It carries the step across
    // each groyne and the lips of the pools in the walking surface.
    const bool beach = w.beach.y && i0 >= 328*4 && i0 < (w.beach.outer.y ? 424 : 376)*4 && j0 < 128*4; // JOY flats
    std::vector<int> id(size_t(V) * V * (LAYERS + int(beach)), -1);
    const auto kind = [&](int i, int j) {
        const int s = surface(w, (std::min)((std::max)(i, 0), w.size * 4 - 1),
            (std::min)((std::max)(j, 0), w.size * 4 - 1));
        return (wet(s) || (beach && s==SAND)) ? int(BED) : (s & 8 ? ROAD : LAND) | (s & 32 ? HOLLOW : 0);
    };
    const auto vert = [&](int layer, int i, int j) {
        int& n = id[(size_t(i) * V + j) * LAYERS + layer];
        if (n < 0) {
            n = int(v.size());
            const float y = layer == BED ? bed(w, (i0 + i) * 256.f, (j0 + j) * 256.f)
                : land(w, (i0 + i) / 2.f, (j0 + j) / 2.f)
                - (layer == ROAD ? kKerb : layer == SOFFIT ? kDeck : 0);
            const J::Vec3 m = metres(w, (i0 + i) * 256.f, y, (j0 + j) * 256.f);
            v.push_back(J::Float3(m.GetX(), m.GetY(), m.GetZ()));
        }
        return J::uint32(n);
    };
    const auto tri = [&](J::uint32 p, J::uint32 q, J::uint32 r) { t.push_back(J::IndexedTriangle(p, q, r, 0)); };
    const auto sheet = [&](int layer, int i, int j, int n, bool down = false) {
        const J::uint32 c[4] = {vert(layer, i, j), vert(layer, i, j + n), vert(layer, i + n, j + n),
            vert(layer, i + n, j)};
        if (beach && layer == BED && n == 1 && !down) {
            const auto mid = [&](int u) {
                int& ix = id[(size_t(LAYERS)*V + u)*V + j];
                if (ix < 0) {
                    ix = int(v.size());
                    const float x = (i0 + u)*256.f, z = (j0 + j)*256.f + 128.f;
                    const J::Vec3 p = metres(w, x, bed(w, x, z), z);
                    v.push_back(J::Float3(p.GetX(), p.GetY(), p.GetZ()));
                }
                return J::uint32(ix);
            };
            const J::uint32 l = mid(i), r = mid(i + 1);
            tri(c[0], l, r); tri(c[0], r, c[3]);
            tri(l, c[1], c[2]); tri(l, c[2], r);
        }
        else if (down) { tri(c[0], c[2], c[1]); tri(c[0], c[3], c[2]); }
        else { tri(c[0], c[1], c[2]); tri(c[0], c[2], c[3]); }
    };
    const auto cell = [&](int k, int i, int j, int n) {
        sheet(k & 3, i, j, n);
        if (k & HOLLOW) { sheet(BED, i, j, n); sheet(SOFFIT, i, j, n, true); }
    };
    bool one = true;
    for (int i = 0; i < N && one; ++i) for (int j = 0; j < N && one; ++j) one = kind(i0 + i, j0 + j) == BED;
    for (int i = 0; i < w.deeps && one; ++i)
        one = w.deep[i].x0 > (i0 + N) * 256.f || w.deep[i].x1 < i0 * 256.f
            || w.deep[i].z0 > (j0 + N) * 256.f || w.deep[i].z1 < j0 * 256.f;
    if (one && !beach) sheet(BED, 0, 0, N);
    else {
        bool mixed[N / 2 + 2][N / 2 + 2] = {};
        for (int i = 0; i < N; i += 2) for (int j = 0; j < N; j += 2) {
            const int k = kind(i0 + i, j0 + j);
            mixed[i / 2 + 1][j / 2 + 1] = w.hill.inside((i0+i+1)*.5f,(j0+j+1)*.5f) || (beach && k == BED) || k != kind(i0 + i + 1, j0 + j) || k != kind(i0 + i, j0 + j + 1)
                || k != kind(i0 + i + 1, j0 + j + 1);
        }
        for (int i = 0; i < N / 2; ++i) for (int j = 0; j < N / 2; ++j) {
            const int x = 2 * i, z = 2 * j, k = kind(i0 + x, j0 + z);
            const bool m[4] = {mixed[i][j + 1], mixed[i + 1][j + 2], mixed[i + 2][j + 1], mixed[i + 1][j]};
            if (mixed[i + 1][j + 1]) {
                for (int p = x; p < x + 2; ++p) for (int q = z; q < z + 2; ++q) cell(kind(i0 + p, j0 + q), p, q, 1);
                continue;
            }
            if ((k & HOLLOW) || !(m[0] || m[1] || m[2] || m[3])) { cell(k, x, z, 2); continue; }
            // Share the neighbours' middles, or bodies would catch on the seam.
            const int walk[8][2] = {{0, 0}, {0, 1}, {0, 2}, {1, 2}, {2, 2}, {2, 1}, {2, 0}, {1, 0}};
            J::uint32 rim[8];
            int n = 0;
            for (int c = 0; c < 8; ++c) if (!(c & 1) || m[c / 2]) rim[n++] = vert(k, x + walk[c][0], z + walk[c][1]);
            for (int c = 0; c < n; ++c) tri(vert(k, x + 1, z + 1), rim[c], rim[(c + 1) % n]);
        }
        for (int i = 0; i < N; ++i) for (int j = 0; j < N; ++j) for (int s = 0; s < 2; ++s) {
            const int p = kind(i0 + i, j0 + j), q = s ? kind(i0 + i, j0 + j - 1) : kind(i0 + i - 1, j0 + j);
            if (p == q) continue;
            const auto face = [&](int low, int up, bool to_p) {
                const int i1 = i + (s ? 1 : 0), j1 = j + (s ? 0 : 1);
                const J::uint32 c[4] = {vert(low, i, j), vert(low, i1, j1), vert(up, i1, j1), vert(up, i, j)};
                if ((s != 0) == to_p) { tri(c[0], c[1], c[2]); tri(c[0], c[2], c[3]); }
                else { tri(c[0], c[2], c[1]); tri(c[0], c[3], c[2]); }
            };
            const int kp = p & 3, kq = q & 3;
            if (kp == BED) face(q & HOLLOW ? SOFFIT : BED, kq, true);
            else if (kq == BED) face(p & HOLLOW ? SOFFIT : BED, kp, false);
            else {
                if (kp != kq) face(ROAD, LAND, kp == ROAD);
                if ((p ^ q) & HOLLOW) face(BED, SOFFIT, (p & HOLLOW) != 0);
            }
        }
    }
    J::MeshShapeSettings set(std::move(v), std::move(t));
    const auto made = set.Create();
    return made.IsValid() ? made.Get() : nullptr;
}

J::Ref<J::Shape> piece_shape(const World& w, const Piece& p, J::Vec3& at, J::Quat& turn) {
    Outline o;
    const float mx = (p.x0 + p.x1) / 2, mz = (p.z0 + p.z1) / 2, low = p.low, high = (std::min)(p.high, p.low + 14000);
    w.plan.read(p, mx, mz, o);
    const float h = (std::max)((high - low) / 2 / kUnits, .02f);
    at = metres(w, mx, (low + high) / 2, mz);
    turn = J::Quat::sIdentity();
    J::ShapeSettings::ShapeResult made;
    if (o.n == 1) {
        const float r = o.r / kUnits;
        J::CylinderShapeSettings set(h, r, (std::min)({.03f, h * .5f, r * .5f}));
        made = set.Create();
    } else {
        const float ax = o.x[1] - o.x[0], az = o.z[1] - o.z[0], bx = o.x[2] - o.x[1], bz = o.z[2] - o.z[1];
        const float l = sqrtf(ax * ax + az * az), k = sqrtf(bx * bx + bz * bz);
        const bool square = o.n == 4 && fabsf(ax * bx + az * bz) < .002f * l * k &&
                            fabsf(o.x[0] + o.x[2] - o.x[1] - o.x[3]) < 2 &&
                            fabsf(o.z[0] + o.z[2] - o.z[1] - o.z[3]) < 2;
        if (square) {
            const J::Vec3 half((std::max)(l / 2 / kUnits, .02f), h, (std::max)(k / 2 / kUnits, .02f));
            J::BoxShapeSettings set(half, (std::min)(.03f, half.ReduceMin() * .5f));
            made = set.Create();
            turn = J::Quat::sRotation(J::Vec3::sAxisY(), -atan2f(az, ax));
        } else {
            J::Array<J::Vec3> v;
            for (int i = 0; i < o.n; ++i)
                for (float y : {-h, h}) v.push_back(J::Vec3(o.x[i] / kUnits, y, o.z[i] / kUnits));
            J::ConvexHullShapeSettings set(v, .03f);
            made = set.Create();
        }
    }
    return made.IsValid() ? made.Get() : nullptr;
}
J::Ref<J::Shape> plat_shape(const World& w, const PlatRow& q, J::Vec3& at) {
    const float dx = q.b[0] - q.a[0], dz = q.b[2] - q.a[2], l = (std::max)(sqrtf(dx * dx + dz * dz), 1.f);
    const float nx = -dz / l * q.half, nz = dx / l * q.half;
    at = metres(w, (q.a[0] + q.b[0]) / 2, (q.a[1] + q.b[1]) / 2, (q.a[2] + q.b[2]) / 2);
    J::Array<J::Vec3> v;
    for (const float* p : {q.a, q.b}) for (float s : {-1.f, 1.f})
        for (float y : {p[1], (std::max)(p[1] - q.thick, (std::min)(kBed, p[1] - 60))})
        v.push_back(metres(w, p[0] + nx * s, y, p[2] + nz * s) - at);
    J::ConvexHullShapeSettings set(v, .02f);
    const auto made = set.Create();
    return made.IsValid() ? made.Get() : nullptr;
}

void build(World& w, int c) {
    Chunk& k = w.chunk[size_t(c)];
    k.shape[0] = ground_shape(w, c / w.side, c % w.side);
    J::StaticCompoundShapeSettings all;
    J::Vec3 at = J::Vec3::sZero();
    J::Quat turn = J::Quat::sIdentity();
    for (uint32_t i = w.chunk_start[size_t(c)]; i < w.chunk_start[size_t(c) + 1]; ++i)
        if (const J::Ref<J::Shape> s = piece_shape(w, w.plan.piece[w.chunk_item[i]], at, turn))
            all.AddShape(at, turn, s.GetPtr());
    for (uint32_t i = w.plat_start[size_t(c)]; i < w.plat_start[size_t(c) + 1]; ++i) {
        const PlatRow& q = w.plat[w.plat_item[i]];
        if (chunk_at(w, (q.a[0] + q.b[0]) / 2, (q.a[2] + q.b[2]) / 2) != c) continue;
        if ((q.surface & 1024) || tide::deck(q)) continue;     // floating decks move
        if (const J::Ref<J::Shape> s = plat_shape(w, q, at)) all.AddShape(at, J::Quat::sIdentity(), s.GetPtr());
    }
    if (!all.mSubShapes.empty()) {
        const auto made = all.Create();
        if (made.IsValid()) k.shape[1] = made.Get();
    }
}

void work(World* w) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    for (;;) {
        WaitForSingleObject(w->bell, INFINITE);
        if (w->stop) return;
        const int c = w->job[w->job_out.fetch_add(1, std::memory_order_acq_rel) & 255];
        if (c >= 0) {
            const int64_t t = now();
            if (!shortage::spare(shortage::Tick, [&] { build(*w, c); })) {
                Chunk& k = w->chunk[size_t(c)];
                k.shape[0] = k.shape[1] = nullptr;
                k.poor = true;
            }
            w->build_ms = ms(now() - t);
            w->chunk[size_t(c)].state.store(BUILT, std::memory_order_release);
        } else {
            Chunk& k = w->chunk[size_t(-1 - c)];
            k.shape[0] = k.shape[1] = nullptr;
            k.state.store(OFF, std::memory_order_release);
        }
    }
}
bool ask(World& w, int job) {
    const uint32_t in = w.job_in.load(std::memory_order_relaxed);
    if (in - w.job_out.load(std::memory_order_acquire) >= 250) return false;
    w.job[in & 255] = job;
    w.job_in.store(in + 1, std::memory_order_release);
    ReleaseSemaphore(w.bell, 1, nullptr);
    return true;
}

// ---------------------------------------------------------------------------------------------- props
const BodyRow& row_of(const World& w, int thing) { return w.row[w.thing[thing].mesh - w.first_prop]; }
bool can_move(const BodyRow& r) { return r.kind == LOOSE || (r.kind == FIXED && (r.flags & BREAKS)); }
bool loaded(const World& w, float x, float z) {
    const int c = chunk_at(w, x, z);
    return c >= 0 && w.chunk[size_t(c)].state.load(std::memory_order_relaxed) == LIVE;
}
void home(const World& w, int thing, float* p, float* q) {
    const city::Thing& t = w.thing[thing];
    memcpy(p, t.p, sizeof t.p);
    const float a = -angle(t) / 2;
    q[0] = 0; q[1] = sinf(a); q[2] = 0; q[3] = cosf(a);
    if (!(w.mesh[t.mesh].flags & 4)) return;
    // Vehicles stand as the road lies, two-wheelers on their stands: the turn city_shaders.h gives them, mirrored in z.
    const float ahead = int8_t(t.seed >> 16) / 256.f, left = int8_t(t.seed >> 24) / 256.f;
    const J::Vec3 z = J::Vec3(0, ahead, 1).Normalized(), y = z.Cross(J::Vec3(1, left, 0)).Normalized(), x = y.Cross(z);
    const J::Quat lean = J::Mat44(J::Vec4(x, 0), J::Vec4(y, 0), J::Vec4(z, 0), J::Vec4(0, 0, 0, 1)).GetQuaternion();
    const J::Quat r = (J::Quat(0, q[1], 0, q[3]) * J::Quat(-lean.GetX(), -lean.GetY(), lean.GetZ(), lean.GetW())).Normalized();
    q[0] = r.GetX(); q[1] = r.GetY(); q[2] = r.GetZ(); q[3] = r.GetW();
}
void bounds(const World& w, Slot& s) {
    const J::AABox b = s.body->GetWorldSpaceBounds();
    units(w, b.mMin, s.box);
    units(w, b.mMax, s.box + 3);
}
// Puts a slot's body into Jolt's world, asleep.
bool enter(World& w, Slot& s) {
    const BodyRow& r = row_of(w, s.thing);
    const J::Shape* shape = w.shape[w.thing[s.thing].mesh - w.first_prop];
    if (!shape || s.taken || !loaded(w, s.p[0], s.p[2])) return false;
    const bool free = r.kind == LOOSE || s.broken;
    J::BodyCreationSettings set(shape, metres(w, s.p), quat(s.q),
                                free ? J::EMotionType::Dynamic : J::EMotionType::Static, free ? FREE : STILL);
    const float scale = w.thing[s.thing].scale / 4096.f;
    if (scale != 1) set.SetShape(new J::ScaledShape(shape, J::Vec3::sReplicate(scale)));
    set.mAllowDynamicOrKinematic = true;
    set.mFriction = r.friction;
    set.mRestitution = r.bounce;
    set.mLinearDamping = .08f;
    set.mAngularDamping = r.flags & ROLLS ? .35f : .2f;
    set.mMaxLinearVelocity = 60;
    set.mMaxAngularVelocity = 25;
    set.mMotionQuality = r.mass < 400 ? J::EMotionQuality::LinearCast : J::EMotionQuality::Discrete;
    set.mUserData = uint64_t(&s - w.slot) + 1;
    J::BodyInterface& bi = w.sys.GetBodyInterfaceNoLock();
    s.body = bi.CreateBody(set);
    if (!s.body) return false;
    bi.AddBody(s.body->GetID(), J::EActivation::DontActivate);
    s.awake = false;
    bounds(w, s);
    s.seen[0] = s.seen[1] = 1; s.seen[2] = s.seen[3] = 0;
    return true;
}
void leave(World& w, Slot& s) {
    if (!s.body) return;
    J::BodyInterface& bi = w.sys.GetBodyInterfaceNoLock();
    const J::BodyID id = s.body->GetID();
    bi.RemoveBody(id);
    bi.DestroyBody(id);
    s.body = nullptr;
    s.awake = false;
}
void forget(World& w, int k) {          // back to where the city file has it
    Slot& s = w.slot[k];
    leave(w, s);
    w.slot_of[size_t(s.thing)] = -1;
    s = Slot();
    w.used.erase(std::find(w.used.begin(), w.used.end(), k));
    w.spare.push_back(k);
}
Slot* wake(World& w, int thing) {       // its slot, with a body
    if (thing < 0 || thing >= w.things || !can_move(row_of(w, thing))) return nullptr;
    if (w.slot_of[size_t(thing)] >= 0) {
        Slot& s = w.slot[w.slot_of[size_t(thing)]];
        s.quiet = 0;
        return s.body || enter(w, s) ? &s : nullptr;
    }
    if (w.spare.empty()) return nullptr;
    const int k = w.spare.back();
    Slot& s = w.slot[k];
    s = Slot();
    s.thing = thing;
    home(w, thing, s.p, s.q);
    memcpy(s.p0, s.p, sizeof s.p); memcpy(s.q0, s.q, sizeof s.q);
    if (!enter(w, s)) return nullptr;
    w.spare.pop_back();
    w.used.push_back(k);
    w.slot_of[size_t(thing)] = int16_t(k);
    return &s;
}
void set_free(World& w, Slot& s) {      // off its foot
    if (s.broken || row_of(w, s.thing).kind == LOOSE) return;
    s.broken = s.moved = true;
    J::BodyInterface& bi = w.sys.GetBodyInterfaceNoLock();
    bi.SetObjectLayer(s.body->GetID(), FREE);
    bi.SetMotionType(s.body->GetID(), J::EMotionType::Dynamic, J::EActivation::Activate);
}
void shove(World& w, Slot& s, const float* at, J::Vec3Arg push) {
    w.sys.GetBodyInterfaceNoLock().AddImpulse(s.body->GetID(), push, metres(w, at));
    const J::Vec3 v = s.body->GetLinearVelocity(), a = s.body->GetAngularVelocity();
    if (v.LengthSq() > 45 * 45) s.body->SetLinearVelocity(v.Normalized() * 45);
    if (a.LengthSq() > 18 * 18) s.body->SetAngularVelocity(a.Normalized() * 18);
    s.awake = true;
    s.idle = 0;
}
// The outlines of a moved prop as it lies.
int lying(const World& w, const Slot& s, float ox, float oz, Outline* out, int room) {
    const BodyRow& r = row_of(w, s.thing);
    const float scale = w.thing[s.thing].scale / 4096.f;
    const J::Mat44 m = J::Mat44::sRotation(quat(s.q));
    int n = 0;
    for (uint32_t k = r.first; k < r.first + r.parts && n < room; ++k) {
        const Outline& f = w.flat[k];
        Outline& o = out[n];
        o.kind = PROP; o.matter = r.matter; o.index = s.thing;
        if (f.n == 1 && fabsf(m(1, 1)) > .985f) {
            const J::Vec3 a = m * J::Vec3(f.x[0], f.low, f.z[0]) * scale,
                b = m * J::Vec3(f.x[0], f.high, f.z[0]) * scale;
            o.n = 1; o.r = f.r * scale;
            o.x[0] = s.p[0] - ox + (a.GetX() + b.GetX()) / 2; o.z[0] = s.p[2] - oz + (a.GetZ() + b.GetZ()) / 2;
            o.nx[0] = o.nz[0] = 0; o.cover[0] = -walls::kHidden;
            o.low = s.p[1] + (std::min)(a.GetY(), b.GetY()); o.high = s.p[1] + (std::max)(a.GetY(), b.GetY());
            ++n;
            continue;
        }
        float px[8], pz[8];
        o.low = 1e30f; o.high = -1e30f;
        for (int c = 0; c < 8; ++c) {
            const float x = f.n == 1 ? f.x[0] + (c & 1 ? f.r : -f.r) : f.x[c & 3];
            const float z = f.n == 1 ? f.z[0] + (c & 2 ? f.r : -f.r) : f.z[c & 3];
            const J::Vec3 v = m * J::Vec3(x, c & 4 ? f.high : f.low, z) * scale;
            px[c] = s.p[0] - ox + v.GetX(); pz[c] = s.p[2] - oz + v.GetZ();
            o.low = (std::min)(o.low, s.p[1] + v.GetY());
            o.high = (std::max)(o.high, s.p[1] + v.GetY());
        }
        if (walls::hull(px, pz, 8, o)) ++n;
    }
    return n;
}

// Everything upright near a stretch of ground, seen from (ox, oz). A cand is soft when a walker brushes it aside.
void gather(World& w, float x0, float z0, float x1, float z1, float low, float high, float ox, float oz) {
    w.cands = 0;
#if defined(WITH_RIDES) || defined(TOYS_OFFLINE)
    toys::visit(x0,z0,x1,z1,low,high,[&](const Outline& o) { // JOY toys
        if (w.cands>=kNear) return;
        World::Cand& c=w.cand[w.cands++];
        c.soft=c.off=false; c.slot=-1; c.o=o;
        for (int j=0;j<o.n;++j) { c.o.x[j]-=ox; c.o.z[j]-=oz; }
    });
#endif
    rides::visit(x0,z0,x1,z1,low,high,[&](const Outline& o) {
        if (w.cands >= kNear) return;
        World::Cand& c = w.cand[w.cands++];
        c.soft = c.off = false; c.slot = -1; c.o = o;
        for (int j = 0; j < o.n; ++j) { c.o.x[j] -= ox; c.o.z[j] -= oz; }
    });
    pier::gather(w, kNear, ox, oz, low, high);
    for (const auto& o : w.machinery) {
        if (o.low >= high || o.high <= low || w.cands >= kNear) continue;
        World::Cand& c = w.cand[w.cands++];
        c.soft = c.off = false; c.slot = -1; c.o = o;
        for (int j = 0; j < o.n; ++j) { c.o.x[j] -= ox; c.o.z[j] -= oz; }
    }
    w.plan.look(x0, z0, x1, z1, low, high, [&](uint32_t i) {
        const Piece& p = w.plan.piece[i];
        if (w.broken(p)) return;
        if (p.kind==GROUND && unsigned(p.index)<unsigned(w.plats) && quay::onBrace(w.plat[p.index],ox,oz,low)) return;
        if (w.cands >= kNear) return;
        World::Cand& c = w.cand[w.cands];
        c.soft = c.off = false;
        c.slot = -1;
        if (p.kind == PROP) {
            c.slot = w.slot_of[size_t(p.index)];
            if (c.slot >= 0 && w.slot[c.slot].moved) return;
            const BodyRow& r = row_of(w, p.index);
            c.soft = r.kind == LOOSE && r.mass <= kLight;
        }
        w.plan.read(p, ox, oz, c.o);
        ++w.cands;
    });
    if (w.live) for (int k : w.used) {
        const Slot& s = w.slot[k];
        if (!s.moved || !s.body || s.box[0] > x1 || s.box[3] < x0 || s.box[2] > z1 || s.box[5] < z0 || s.box[1] >= high
            || s.box[4] <= low) continue;
        Outline o[16];
        const int n = lying(w, s, ox, oz, o, 16);
        for (int i = 0; i < n && w.cands < kNear; ++i) {
            if (o[i].low >= high || o[i].high <= low) continue;
            World::Cand& c = w.cand[w.cands++];
            c.o = o[i];
            c.soft = row_of(w, s.thing).mass <= kLight;
            c.off = false;
            c.slot = k;
        }
    }
}
// How much of a way a prop can be moved before it meets something that stays.
float room_for(const World& w, const Slot& s, float dx, float dz) {
    const float mx = (s.box[0] + s.box[3]) / 2, mz = (s.box[2] + s.box[5]) / 2;
    const float R = (std::max)((std::min)(s.box[3] - s.box[0], s.box[5] - s.box[2]) * .4f, 20.f);
    Hit h;
    w.plan.look((std::min)(mx, mx + dx) - R, (std::min)(mz, mz + dz) - R, (std::max)(mx, mx + dx) + R,
                (std::max)(mz, mz + dz) + R, s.box[1] + 60, (std::max)(s.box[4], s.box[1] + 90), [&](uint32_t i) {
        const Piece& p = w.plan.piece[i];
        if (p.kind == PROP) {
            const BodyRow& r = row_of(w, p.index);
            if (p.index == s.thing || (r.kind == LOOSE && r.mass < 400)) return;
        }
        Outline o;
        w.plan.read(p, mx, mz, o);
        walls::sweep(o, 0, 0, dx, dz, R, s.box[1] + 60, int(i), h);
    });
    return (std::min)(h.t, 1.f);
}
void shift(World& w, Slot& s, float dx, float dz) {
    s.p[0] += dx; s.p[2] += dz;
    w.sys.GetBodyInterfaceNoLock().SetPosition(s.body->GetID(), metres(w, s.p), J::EActivation::Activate);
    bounds(w, s);
    if (!s.moved) ++w.live;
    s.awake = s.moved = true;
}

// The double of a car or walker, for step().
void follow(World& w, int who, bool car, const float* from, const float* to, const float* turn, const float* half) {
    Driven* d = nullptr;
    for (Driven& a : w.driven) {
        if (a.seen && a.car == car && a.who == who) { d = &a; break; }
        if (!d || a.seen < d->seen) d = &a;
    }
    if (d->body && (d->who != who || d->car != car || memcmp(d->half, half, sizeof d->half))) {
        J::BodyInterface& bi = w.sys.GetBodyInterfaceNoLock();
        if (d->in) bi.RemoveBody(d->body->GetID());
        bi.DestroyBody(d->body->GetID());
        *d = Driven();
    }
    d->who = who; d->car = car;
    memcpy(d->half, half, sizeof d->half); memcpy(d->from, from, 12); memcpy(d->to, to, 12); memcpy(d->turn, turn, 16);
    d->seen = w.tick;
}
bool near_loose(const World& w, const float* p, float r) {
    for (int k : w.used) {
        const Slot& s = w.slot[k];
        if (s.body && (s.moved || s.awake) && s.box[0] < p[0] + r && s.box[3] > p[0] - r && s.box[2] < p[2] + r
            && s.box[5] > p[2] - r) return true;
    }
    return false;
}
void drive(World& w) {
    J::BodyInterface& bi = w.sys.GetBodyInterfaceNoLock();
    for (Driven& d : w.driven) {
        if (!d.seen) continue;
        const bool on = d.seen == w.tick && w.live && near_loose(w, d.to, (std::max)(d.half[0], d.half[2]) + 1500);
        if (!on) {
            if (d.in) { bi.RemoveBody(d.body->GetID()); d.in = false; }
            continue;
        }
        if (!d.body) {
            const J::Vec3 half = J::Vec3(d.half[0], d.half[1], d.half[2]) / kUnits;
            J::Ref<J::Shape> shape;
            if (d.car) shape = new J::BoxShape(half, (std::min)(.05f, half.ReduceMin() * .5f));
            else shape = new J::CapsuleShape((std::max)(half.GetY() - half.GetX(), .01f), half.GetX());
            J::BodyCreationSettings set(shape, metres(w, d.from), quat(d.turn), J::EMotionType::Kinematic, DRIVEN);
            set.mFriction = .4f;
            d.body = bi.CreateBody(set);
            if (!d.body) continue;
        }
        const float x = d.to[0] - d.from[0], y = d.to[1] - d.from[1], z = d.to[2] - d.from[2];
        const bool jumped = x * x + y * y + z * z > 900 * 900;
        if (!d.in || jumped) bi.SetPositionAndRotation(d.body->GetID(), metres(w, jumped ? d.to : d.from),
            quat(d.turn), J::EActivation::DontActivate);
        if (!d.in) { bi.AddBody(d.body->GetID(), J::EActivation::Activate); d.in = true; }
        bi.MoveKinematic(d.body->GetID(), metres(w, d.to), quat(d.turn), kDt);
    }
}

// A parasol stands in the middle of its table; what is built into each other does not collide.
J::ValidateResult Listener::OnContactValidate(const J::Body& a, const J::Body& b, J::RVec3Arg,
    const J::CollideShapeResult&) {
    if (a.GetUserData() && b.GetUserData()) {
        const float* p = g->thing[g->slot[a.GetUserData() - 1].thing].p;
        const float* q = g->thing[g->slot[b.GetUserData() - 1].thing].p;
        if (fabsf(p[0] - q[0]) + fabsf(p[1] - q[1]) + fabsf(p[2] - q[2]) < 60)
            return J::ValidateResult::RejectAllContactsForThisBodyPair;
    }
    return J::ValidateResult::AcceptAllContactsForThisBodyPair;
}
void Listener::hear(const J::Body& a, const J::Body& b, const J::ContactManifold& m) {
    const J::RVec3 at = m.GetWorldSpaceContactPointOn1(0);
    const float v = fabsf((a.GetPointVelocity(at) - b.GetPointVelocity(at)).Dot(m.mWorldSpaceNormal));
    if (v < .45f || blows >= 32) return;
    const J::Body& one = a.IsDynamic() && a.GetUserData() ? a : b;
    const J::Body& two = &one == &a ? b : a;
    if (!one.IsDynamic() || !one.GetUserData()) return;
    const Slot& s = g->slot[one.GetUserData() - 1];
    Heard& h = heard[blows++];
    const float c = g->size * kBlock / 2;
    h = {{at.GetX() * kUnits + c, at.GetY() * kUnits, at.GetZ() * kUnits + c}, v, row_of(*g, s.thing).mass, s.thing,
         row_of(*g, s.thing).matter, 0, false};
    if (two.GetUserData() && two.GetUserData() <= uint64_t(kSlots)) h.other = row_of(*g, g->slot[two.GetUserData() - 1].thing).matter;
}
void Listener::OnContactAdded(const J::Body& a, const J::Body& b, const J::ContactManifold& m, J::ContactSettings&) {
    hear(a, b, m);
    const J::Body &still = a.IsStatic() ? a : b, &free = a.IsStatic() ? b : a;
    if (!still.IsStatic() || !still.GetUserData() || !free.IsDynamic()) return;
    const Slot& s = g->slot[still.GetUserData() - 1];
    const float mass = 1 / (std::max)(free.GetMotionProperties()->GetInverseMass(), 1e-6f);
    if (fabsf(free.GetLinearVelocity().Dot(m.mWorldSpaceNormal)) * mass < row_of(*g, s.thing).snap) return;
    const int k = count.fetch_add(1);
    if (k < 16) broke[k] = {s.thing, free.GetLinearVelocity()};
}

// ---------------------------------------------------------------------------------------------- one step
void stream(World& w, const float* focus) {
    const int a = int(floorf(focus[0] / kBlock / kChunk)), b = int(floorf(focus[2] / kBlock / kChunk));
    J::BodyInterface& bi = w.sys.GetBodyInterfaceNoLock();
    int waiting = 0, done = 0, dropped = 0;
    if (w.rest > 0) --w.rest;
    for (const World::Near& n : w.ring) {
        const int i = a + n.a, j = b + n.b;
        if (i < 0 || j < 0 || i >= w.side || j >= w.side) continue;
        const int c = i * w.side + j;
        Chunk& k = w.chunk[size_t(c)];
        const uint8_t s = k.state.load(std::memory_order_acquire);
        if (s == LIVE) continue;
        ++waiting;
        if (s == OFF && w.asked < 16 && !w.rest) {
            k.state.store(ASKED, std::memory_order_relaxed);
            if (!ask(w, c)) { k.state.store(OFF, std::memory_order_relaxed); continue; }
            if (std::find(w.held.begin(), w.held.end(), c) == w.held.end()) w.held.push_back(c);
            ++w.asked;
        }
    }
    for (size_t h = 0; h < w.held.size(); ++h) {
        const int c = w.held[h], i = c / w.side, j = c % w.side;
        Chunk& k = w.chunk[size_t(c)];
        const uint8_t s = k.state.load(std::memory_order_acquire);
        const float dx = (std::max)({i * kChunk - focus[0] / kBlock, focus[0] / kBlock - (i + 1) * kChunk, 0.f});
        const float dz = (std::max)({j * kChunk - focus[2] / kBlock, focus[2] / kBlock - (j + 1) * kChunk, 0.f});
        const bool far_ = dx * dx + dz * dz > kLeave * kLeave;
        if (s == BUILT && k.poor) {
            k.poor = false;
            k.state.store(OFF, std::memory_order_relaxed);
            --w.asked;
            w.rest = 30;
        } else if (s == BUILT && !far_ && done < 4) {
            k.n = 0;
            for (int which = 0; which < 2; ++which) if (k.shape[which]) {
                J::BodyCreationSettings set(k.shape[which], J::RVec3::sZero(), J::Quat::sIdentity(),
                    J::EMotionType::Static, STILL);
                set.mFriction = which ? .6f : .8f;
                if (const J::Body* body = bi.CreateBody(set)) k.id[k.n++] = body->GetID();
            }
            if (k.n) bi.AddBodiesFinalize(k.id, k.n, bi.AddBodiesPrepare(k.id, k.n), J::EActivation::DontActivate);
            k.state.store(LIVE, std::memory_order_relaxed);
            --w.asked;
            ++done;
        } else if (far_ && dropped < 2 && (s == LIVE || s == BUILT)) {
            if (s == BUILT) --w.asked;
            else {
                for (int q : w.used)
                    if (w.slot[q].body && chunk_at(w, w.slot[q].p[0], w.slot[q].p[2]) == c) leave(w, w.slot[q]);
                if (k.n) { bi.RemoveBodies(k.id, k.n); bi.DestroyBodies(k.id, k.n); }
                k.n = 0;
            }
            k.state.store(GOING, std::memory_order_relaxed);
            if (!ask(w, -1 - c)) {          // the queue is never this long; if it is, do it here
                k.shape[0] = k.shape[1] = nullptr;
                k.state.store(OFF, std::memory_order_relaxed);
            }
            ++dropped;
        } else if (s == OFF) {
            w.held[h] = w.held.back();
            w.held.pop_back();
            --h;
        }
    }
    w.fresh = w.fresh || done || dropped;
    w.stats.waiting = waiting;
}

// What sleeps on something that moves wakes with it: Jolt sees to that where they touch, but the town sets things down a
// hand's breadth over each other too, and those would stay in the air.
void let_fall(World& w, Slot& s) {
    if (fabsf(s.p[0] - s.off[0]) + fabsf(s.p[1] - s.off[1]) + fabsf(s.p[2] - s.off[2]) < 40) return;
    memcpy(s.off, s.p, sizeof s.off);
    for (int k : w.used) {
        Slot& t = w.slot[k];
        if (&t == &s || !t.body || t.awake || !t.body->IsDynamic() || t.box[1] < s.box[4] - 90 || t.box[1] > s.box[4] + 130) continue;
        if (t.box[0] > s.box[3] || t.box[3] < s.box[0] || t.box[2] > s.box[5] || t.box[5] < s.box[2]) continue;
        w.sys.GetBodyInterfaceNoLock().ActivateBody(t.body->GetID());
        t.awake = true;
        t.idle = 0;
    }
}
void gather_round(World& w) {
    // Whatever a moving thing may meet within the next steps has to be there, asleep.
    int more = 24;
    for (size_t u = 0; u < w.used.size() && more > 0; ++u) {
        Slot& s = w.slot[w.used[u]];
        if (!s.body || !s.awake) continue;
        const J::Vec3 v = s.body->GetLinearVelocity() * kPerStep * 2.f;
        const float x0 = s.box[0] + (std::min)(v.GetX(), 0.f) - 60, x1 = s.box[3] + (std::max)(v.GetX(), 0.f) + 60;
        const float z0 = s.box[2] + (std::min)(v.GetZ(), 0.f) - 60, z1 = s.box[5] + (std::max)(v.GetZ(), 0.f) + 60;
        if (x0 >= s.seen[0] && z0 >= s.seen[1] && x1 <= s.seen[2] && z1 <= s.seen[3]) { let_fall(w, s); continue; }
        const float far_ = 300;
        int found[24], n = 0;
        bool all = true;
        w.plan.look(x0 - far_, z0 - far_, x1 + far_, z1 + far_, s.box[1] - 900, s.box[4] + 900, [&](uint32_t i) {
            const Piece& p = w.plan.piece[i];
            if (p.kind != PROP || p.parts || !can_move(row_of(w, p.index))) return;
            if (w.slot_of[size_t(p.index)] >= 0) { w.slot[w.slot_of[size_t(p.index)]].quiet = 0; return; }
            if (n < 24) found[n++] = p.index; else all = false;
        });
        for (int i = 0; i < n; ++i) {
            if (more-- <= 0) { all = false; break; }
            wake(w, found[i]);
        }
        if (all) { s.seen[0] = x0 - far_; s.seen[1] = z0 - far_; s.seen[2] = x1 + far_; s.seen[3] = z1 + far_; }
        let_fall(w, s);
    }
}

void read_back(World& w) {
    J::BodyInterface& bi = w.sys.GetBodyInterfaceNoLock();
    int awake = 0;
    w.live = 0;
    for (size_t u = 0; u < w.used.size(); ++u) {
        Slot& s = w.slot[w.used[u]];
        if (!s.body) continue;
        const bool was = s.awake;
        s.awake = s.body->IsActive();
        if (!was && !s.awake && s.moved && s.body->IsDynamic() && s.box[1]<-2100) {
            const float sea=tide::sea(s.p[0],s.p[2]);
            if (fabsf(sea-s.lastSea)>12) {
                const bool floating=s.box[1]<(std::max)(sea,s.lastSea) && s.box[4]>(std::min)(sea,s.lastSea);
                s.lastSea=sea;
                if (floating) {
                    bi.ActivateBody(s.body->GetID());
                    s.awake=true;
                    s.idle=0;
                }
            }
        }
        if (was || s.awake) {
            const J::Quat q = s.body->GetRotation();
            const float last[3] = {s.p[0], s.p[1], s.p[2]}, same = fabsf(q.Dot(quat(s.q)));
            units(w, s.body->GetPosition(), s.p);
            // What creeps out of something it was built into would do so for minutes.
            const bool still = fabsf(last[0] - s.p[0]) + fabsf(last[1] - s.p[1]) + fabsf(last[2] - s.p[2]) < 1;
            s.idle = still && same > .99999f ? s.idle + 1 : 0;
            // And what rattles on an edge for six seconds has found its place.
            const float off = fabsf(s.stay[0] - s.p[0]) + fabsf(s.stay[1] - s.p[1]) + fabsf(s.stay[2] - s.p[2]);
            if (off > 110 || !was) { memcpy(s.stay, s.p, sizeof s.stay); s.about = 0; } else ++s.about;
            if (s.awake && (s.idle > 90 || s.about > 180)) { bi.DeactivateBody(s.body->GetID()); s.awake = false; }
            awake += s.awake;
            s.q[0] = q.GetX(); s.q[1] = q.GetY(); s.q[2] = q.GetZ(); s.q[3] = q.GetW();
            bounds(w, s);
            if (!s.moved) {
                float p[3], h[4];
                home(w, s.thing, p, h);
                const float d = h[0] * s.q[0] + h[1] * s.q[1] + h[2] * s.q[2] + h[3] * s.q[3];
                s.moved = fabsf(p[0] - s.p[0]) + fabsf(p[1] - s.p[1]) + fabsf(p[2] - s.p[2]) > 3 || fabsf(d) < .9999f;
            }
            const float x = (s.box[0] + s.box[3]) / 2, z = (s.box[2] + s.box[5]) / 2;
            if (!loaded(w, x, z) || !loaded(w, s.p[0], s.p[2])) { leave(w, s); continue; }
            const Floor f = floor_at(w, x, s.box[4], z);
            // Nothing rolls for ever: posts and barrels would, and what floats would never sleep.
            const J::Vec3 v = s.body->GetLinearVelocity(), a = s.body->GetAngularVelocity();
            if (s.awake && fabsf(v.GetY()) < .5f && (f.water || s.box[1] < f.y + 60)) {
                const float slow = v.LengthSq() < 1.2f ? .92f : .98f;
                s.body->SetLinearVelocity(v * slow);
                s.body->SetAngularVelocity(a * slow);
            }
            const float sea=tide::sea(x,z);
            s.lastSea=sea;
            if (f.water && s.box[1] < sea && s.awake) {
                const float lift = 1000.f * s.body->GetShape()->GetVolume()
                    * s.body->GetMotionProperties()->GetInverseMass();
                s.body->ApplyBuoyancyImpulse(J::Vec3(0, sea / kUnits, 0), J::Vec3::sAxisY(), (std::min)(lift, 1.6f),
                                             .7f, .4f, J::Vec3::sZero(), w.sys.GetGravity(), kDt);
            } else if (s.box[4] < f.y - 20) {                       // a car pressed it through the ground
                const float up[3] = {s.p[0], s.p[1] + f.y + 5 - s.box[1], s.p[2]};
                bi.SetPosition(s.body->GetID(), metres(w, up), J::EActivation::Activate);
                bi.SetLinearAndAngularVelocity(s.body->GetID(), J::Vec3::sZero(), J::Vec3::sZero());
                ++w.stats.lost;
            }
        }
        if (!s.awake) s.seen[0] = s.seen[1] = 1, s.seen[2] = s.seen[3] = 0, s.off[0] = 1e30f;   // it looks round again when it wakes
        w.live += s.moved || s.awake;
    }
    w.stats.awake = awake;
}

bool needed(const World& w, const Slot& s) {        // something awake counts on its being there
    for (int k : w.used) {
        const Slot& a = w.slot[k];
        if (a.awake && a.seen[0] < s.box[3] && a.seen[2] > s.box[0] && a.seen[1] < s.box[5] && a.seen[3] > s.box[2])
            return true;
    }
    return false;
}
void tidy(World& w, const float* focus) {
    for (int n = (std::min)(int(w.used.size()), 32); n > 0 && !w.used.empty(); --n) {
        w.sweep = (w.sweep + 1) % int(w.used.size());
        const int k = w.used[size_t(w.sweep)];
        Slot& s = w.slot[k];
        if (s.awake || s.taken) continue;
        const float dx = s.p[0] - focus[0], dz = s.p[2] - focus[2], d = sqrtf(dx * dx + dz * dz);
        const bool crowded = w.spare.size() < 48 && d > 20 * kBlock;
        if (!s.moved) {
            s.quiet = s.body && needed(w, s) ? 0 : s.quiet + 1;
            if (s.quiet > 4) forget(w, k);
        }
        else if (d > (std::max)(w.thing[s.thing].reach, 64 * kBlock) + 8 * kBlock || crowded) forget(w, k);
        else if (!s.body) enter(w, s);
    }
}

// Friction that keeps a resting thing where it is: a push of fewer m/s in a step does not move it.
float grip(const BodyRow& r) { return r.friction * .85f * kGravity * kDt; }

struct Clock {                          // the caller's bill
    World& w;
    int64_t t = now();
    ~Clock() { w.calls += ms(now() - t); }
};

// Copies the city's outlines and sorts them. Everything it is given has been checked.
void lay_out(World& w, const float* ring, const PrismRow* prism, size_t nq, const WallRow* wall, size_t nw, size_t np,
    size_t nb, const steps::Solid* solid, size_t solids, const std::vector<bool>& replaced,
    const std::vector<float>& eaves) {
    for (size_t i = 0; i < np; ++i) {
        const PartRow& p = w.part[i];
        Outline o = {};
        o.low = p.mid[1] - p.half[1]; o.high = p.mid[1] + p.half[1];
        if (p.shape == 1) {
            o.n = 1; o.r = p.half[0]; o.x[0] = p.mid[0]; o.z[0] = -p.mid[2]; o.cover[0] = -walls::kHidden;
        } else {
            const float a = p.turn * (6.28318531f / 65536), c = cosf(a), s = sinf(a);
            o.n = 4;
            for (int k = 0; k < 4; ++k) {
                const float x = k == 1 || k == 2 ? p.half[0] : -p.half[0], z = k > 1 ? p.half[2] : -p.half[2];
                o.x[k] = x * c - z * s + p.mid[0];
                o.z[k] = x * s + z * c - p.mid[2];
                o.cover[k] = -walls::kHidden;
            }
            walls::normals(o);
        }
        w.flat.push_back(o);
    }
    walls::Plan& plan = w.plan;
    for (size_t i = 0; i < nq; ++i) {
        Outline o = {};
        o.low = prism[i].low; o.high = eaves[i]; o.kind = BUILDING; o.matter = STONE; o.index = int(i);
        plan.ring(ring + 2 * size_t(prism[i].first), int(prism[i].count), o);
    }
    // A strip from a to b, corners to the right of a, of b, to the left of b, of a.
    const auto strip = [](float ax, float az, float bx, float bz, float half) {
        Outline o = {};
        const float dx = bx - ax, dz = bz - az, l = (std::max)(sqrtf(dx * dx + dz * dz), 1e-3f), tx = dx / l * half,
            tz = dz / l * half;
        o.n = 4;
        o.x[0] = ax + tz; o.z[0] = az - tx; o.x[1] = bx + tz; o.z[1] = bz - tx;
        o.x[2] = bx - tz; o.z[2] = bz + tx; o.x[3] = ax - tz; o.z[3] = az + tx;
        for (int c = 0; c < 4; ++c) o.cover[c] = -walls::kHidden;
        walls::normals(o);
        return o;
    };
    for (size_t i = 0; i < nw; ++i) {
        const WallRow& p = wall[i];
        const bool window=uint8_t(p.matter)==GLASS && p.high-p.low>1.5f*434 && p.half<=35;
        if (window) w.windows.push_back({int(i),p});
        // A thin strip high on a building is trim or wire. Retain the
        // ordinary street fences, rails beside a floor (256, fit_j_rails.py) and the plan of an unfitted town.
        if (!window && w.tread.side && p.half < 54.25f && !(p.matter & 256) &&
            p.low > land(w,(p.a[0]+p.b[0])/1024,(p.a[1]+p.b[1])/1024)+1100) continue;
        const float dx = p.b[0] - p.a[0], dz = p.b[1] - p.a[1], l = hypotf(dx, dz);
        if (l < 1e-3f) {                                        // 512: a tree's trunk, round
            if (!(p.matter & 512)) continue;
            Outline o = {};
            o.n = 1; o.x[0] = p.a[0]; o.z[0] = p.a[1]; o.r = p.half; o.cover[0] = -walls::kHidden;
            o.low = p.low; o.high = p.high; o.kind = WALL; o.matter = uint8_t(p.matter); o.index = int(i);
            plan.add(o, 0);
            continue;
        }
        const int cut = (std::max)(1, int(ceilf(l / (2 * walls::kCell))));
        for (int k = 0; k < cut; ++k) {
            const float a = float(k) / cut, b = float(k + 1) / cut;
            Outline o = strip(p.a[0] + dx * a, p.a[1] + dz * a, p.a[0] + dx * b, p.a[1] + dz * b, p.half);
            o.low = p.low; o.high = p.high; o.kind = WALL; o.matter = uint8_t(p.matter); o.index = int(i);
            if (k) o.cover[3] = walls::kHidden;
            if (k + 1 < cut) o.cover[1] = walls::kHidden;
            plan.add(o, 0);
        }
    }
    // Keep the new solids out of the house numbering, used by routes and the liner.
    for (size_t i=0;i<solids;++i) {
        const auto& s=solid[i];
        Outline o={};
        o.kind=WALL; o.matter=STONE; o.index=int(nw+i);
        o.low=s.low; o.high=s.high; o.n=int(s.count);
        for (int k=0;k<o.n;++k) {
            o.x[k]=s.xz[2*k]; o.z[k]=s.xz[2*k+1]; o.cover[k]=-walls::kHidden;
        }
        walls::normals(o);
        plan.add(o,0);
    }
    // Stairs: treads of a hand's height, so whoever goes up them the engine's way never meets one as a wall.
    for (int i = 0; i < w.plats; ++i) {
        const PlatRow& p = w.plat[i];
        if (p.surface & 1024) continue;     // lies in the land
        const float rise = p.b[1] - p.a[1];
        const int cut = (std::max)(1, int(ceilf(fabsf(rise) / 70)));
        const auto under = [&](int k) {
            const float top = p.a[1] + rise * float(rise > 0 ? k : k + 1) / cut;
            return (std::max)(top - p.thick, (std::min)(kBed, top - 60));
        };
        for (int k = 0; k < cut; ++k) {
            const float a = float(k) / cut, b = float(k + 1) / cut, ya = p.a[1] + rise * a, yb = p.a[1] + rise * b;
            Outline o = strip(p.a[0] + (p.b[0] - p.a[0]) * a, p.a[2] + (p.b[2] - p.a[2]) * a,
                p.a[0] + (p.b[0] - p.a[0]) * b, p.a[2] + (p.b[2] - p.a[2]) * b, p.half);
            o.high = (std::min)(ya, yb);
            o.low = under(k);
            o.kind = GROUND; o.matter = uint8_t(p.surface & 7); o.index = i;
            const float step = fabsf(rise) / cut;
            if (k) o.cover[3] = rise > 0 ? o.high - step : walls::kHidden;
            if (k + 1 < cut) o.cover[1] = rise > 0 ? walls::kHidden : o.high - step;
            // From below, where they come down to her, each tread stands out under the next higher one.
            if (rise > 0 && k + 1 < cut) o.bare[1] = under(k + 1);
            if (rise < 0 && k) o.bare[3] = under(k - 1);
            plan.add(o, 0);
        }
    }
    for (int i = 0; i < w.things; ++i) {
        if (replaced[size_t(i)]) continue;
        const city::Thing& t = w.thing[i];
        const BodyRow& r = row_of(w, i);
        const float a = -angle(t), c = cosf(a), s = sinf(a), m = t.scale / 4096.f;
        for (uint32_t k = 0; k < r.parts; ++k) {
            Outline o = w.flat[r.first + k];
            o.low = t.p[1] + o.low * m; o.high = t.p[1] + o.high * m;
            o.r *= m; o.kind = PROP; o.matter = r.matter; o.index = i;
            for (int q = 0; q < o.n; ++q) {
                const float x = o.x[q] * m, z = o.z[q] * m;
                o.x[q] = t.p[0] + x * c + z * s;
                o.z[q] = t.p[2] - x * s + z * c;
            }
            walls::normals(o);
            plan.add(o, int(k));
        }
    }
    plan.finish(w.size * kBlock, BUILDING);
    for (size_t i=0;i<plan.piece.size();++i) {
        const Piece& p=plan.piece[i];
        int id=-1;
        if (p.kind==GROUND && unsigned(p.index)<unsigned(w.plats) && tide::deck(w.plat[p.index])) id=0;
        if (p.kind==PROP) {
            const auto* at=w.thing[p.index].p;
            id=tide::mooring(at[0],at[1],at[2]);
        }
        if (id>=0) w.floats.push_back({i,id,p.low,p.high});
    }
    w.follow();
    const int side = plan.side, per = int(walls::kCell / 512), n = 2 * w.size + 1;
    w.top.assign(size_t(side) * side, -1e30f);
    for (int i = 0; i < side; ++i) for (int j = 0; j < side; ++j)
        for (int p = i * per; p <= (std::min)((i + 1) * per, n - 1); ++p)
            for (int q = j * per; q <= (std::min)((j + 1) * per, n - 1); ++q)
            w.top[size_t(i) * side + j] = (std::max)(w.top[size_t(i) * side + j], w.hill.inside(float(p),float(q)) ? w.hill.at(p*512.f,q*512.f) : float(w.high[size_t(p) * n + q]));

    // By chunks: what never moves, and the stairs.
    const auto chunk_of = [&](float x, float z) {
        const int i = int(x / kBlock) / kChunk, j = int(z / kBlock) / kChunk;
        return size_t((std::min)((std::max)(i, 0), w.side - 1)) * w.side
            + size_t((std::min)((std::max)(j, 0), w.side - 1));
    };
    const auto stays = [&](const Piece& p) {
        if (p.kind == GROUND || (p.kind == PROP && can_move(row_of(w, p.index)))) return false;
        if (p.kind==PROP) {
            const float* a=w.thing[p.index].p;
            if (tide::mooring(a[0],a[1],a[2])>=0) return false;
        }
        return p.low < land(w, (p.x0 + p.x1) / 1024, (p.z0 + p.z1) / 1024) + 12000;             // nothing flies higher
    };
    const size_t chunks = size_t(w.side) * w.side;
    w.chunk = std::vector<Chunk>(chunks);
    w.chunk_start.assign(chunks + 1, 0);
    for (const Piece& p : plan.piece) if (stays(p)) ++w.chunk_start[chunk_of((p.x0 + p.x1) / 2, (p.z0 + p.z1) / 2) + 1];
    for (size_t i = 1; i <= chunks; ++i) w.chunk_start[i] += w.chunk_start[i - 1];
    w.chunk_item.resize(w.chunk_start.back());
    std::vector<uint32_t> at(w.chunk_start.begin(), w.chunk_start.end() - 1);
    for (size_t i = 0; i < plan.piece.size(); ++i) {
        const Piece& p = plan.piece[i];
        if (stays(p)) w.chunk_item[at[chunk_of((p.x0 + p.x1) / 2, (p.z0 + p.z1) / 2)]++] = uint32_t(i);
    }
    w.plat_start.assign(chunks + 1, 0);
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = w.plats; i-- > 0;) {
            const PlatRow& p = w.plat[i];
            const size_t lo = chunk_of((std::min)(p.a[0], p.b[0]) - p.half, (std::min)(p.a[2], p.b[2]) - p.half);
            const size_t hi = chunk_of((std::max)(p.a[0], p.b[0]) + p.half, (std::max)(p.a[2], p.b[2]) + p.half),
                s = size_t(w.side);
            for (size_t x = lo / s; x <= hi / s; ++x) for (size_t z = lo % s; z <= hi % s; ++z) {
                if (pass) w.plat_item[--w.plat_start[x * s + z]] = uint16_t(i);
                else ++w.plat_start[x * s + z];
            }
        }
        if (pass) break;
        for (size_t i = 1; i <= chunks; ++i) w.plat_start[i] += w.plat_start[i - 1];
        w.plat_item.resize(w.plat_start.back());
    }

    // Shapes of what can move, once for all of a kind.
    for (size_t i = 0; i < nb; ++i) {
        J::RefConst<J::Shape> made;
        const BodyRow& r = w.row[i];
        if (can_move(r)) {
            J::StaticCompoundShapeSettings all;
            for (uint32_t k = r.first; k < r.first + r.parts; ++k) {
                const PartRow& p = w.part[k];
                const J::Vec3 h = J::Vec3::sMax(J::Vec3(p.half[0], p.half[1], p.half[2]) / kUnits,
                    J::Vec3::sReplicate(.01f));
                // more than bodies sink in, or every contact costs an EPA
                const float round = (std::min)(.05f, h.ReduceMin() * .5f);
                J::Ref<J::ConvexShapeSettings> s;
                if (p.shape == 1) s = new J::CylinderShapeSettings(h.GetY(), h.GetX(), round);
                else s = new J::BoxShapeSettings(h, round);
                s->SetDensity(p.share * r.mass / (h.GetX() * h.GetY() * h.GetZ()
                    * (p.shape == 1 ? 2 * J::JPH_PI : 8.f)));
                all.AddShape(J::Vec3(p.mid[0], p.mid[1], -p.mid[2]) / kUnits,
                    J::Quat::sRotation(J::Vec3::sAxisY(), p.turn * (-6.28318531f / 65536)), s);
            }
            const auto result = all.Create();
            if (result.IsValid()) made = result.Get();
        }
        w.shape.push_back(made);
    }
}
}

// ---------------------------------------------------------------------------------------------- calls
bool g_liner = true;
void liner(bool there) { g_liner = there; }

// What was thrown in the middle of Jolt leaves its locks locked and its trees half made: its destructor waits for the one or reads the other,
// and that ends the game. Then Jolt's part stays where it is, and only what is ours is given back. (It is made anew only where there is
// room for it, city_game.cpp: this does not add up.)
static void take_down(World* w) {
    if (!w) return;
    if (w->whole) { delete w; return; }
    const auto drop = [](auto&... v) { (std::remove_reference_t<decltype(v)>().swap(v), ...); };
    drop(w->fitRows, w->fitParts, w->flat, w->plan.piece, w->plan.corner, w->plan.start, w->plan.item, w->top, w->plat_start, w->plat_item, w->slot_of, w->chunk_start, w->chunk_item, w->ring, w->held, w->spare, w->used);
}

bool load(Section get, std::string& why) {
    close();
    const std::lock_guard<std::mutex> hold(g_gate);
    const auto rows = [&](const char* tag, auto*& p, size_t& n) {
        size_t bytes = 0;
        p = static_cast<std::remove_reference_t<decltype(p)>>(get(tag, bytes));
        n = p ? bytes / sizeof *p : 0;
    };
    const int16_t* high;
    const uint8_t* surf;
    const city::Thing* thing;
    const BodyRow* row;
    const PartRow* part;
    const WallRow* wall;
    const PlatRow* plat;
    const PrismRow* prism;
    const float* ring;
    const city::Mesh* mesh;
    const city::Chunk* chunk;
    size_t nh, ns, nt, nb, np, nw, nl, nq, nr, nm, nc;
    rows("HGHT", high, nh); rows("SURF", surf, ns); rows("THNG", thing, nt); rows("BODY", row, nb);
    rows("PART", part, np); rows("WALL", wall, nw); rows("PLAT", plat, nl); rows("PRSM", prism, nq);
    rows("RING", ring, nr); rows("MESH", mesh, nm); rows("CHNK", chunk, nc);
    const DeepRow* deep;
    const uint32_t* ship;               // hers are the last rows of PLAT and PRSM, and a stretch of WALL
    size_t nd, nh_;
    rows("DEEP", deep, nd); rows("SHIP", ship, nh_);
    static std::vector<WallRow> walls_left;
    if (!g_liner && nh_ >= 10 && ship[0] <= nl && ship[1] <= nq && ship[6] + size_t(ship[7]) <= nw) {
        nl -= ship[0]; nq -= ship[1];
        walls_left.assign(wall, wall + nw);
        walls_left.erase(walls_left.begin() + ship[6], walls_left.begin() + ship[6] + ship[7]);
        wall = walls_left.data(); nw = walls_left.size();
    }
    const int size = int(sqrt(double(ns)) / 4 + .5);
    if (size < 8 || size > 4096 || size % kChunk || ns != size_t(size) * size * 16
        || nh != size_t(2 * size + 1) * (2 * size + 1)) {
        why = "no ground";
        return false;
    }
    Hill hill;
    size_t bytesHill=0;
    const void* patch=get("HILL",bytesHill);
    if (!hill.load(patch,bytesHill,size)) { why="bad HILL"; return false; }
    if (!nb || !np || nm < nc + nb) nb = np = nt = 0;           // a file without bodies: houses and ground only
    const size_t first_prop = nm - nc - nb;
    const char* bad = nl > 60000 || nt > 1u << 24 ? "size" : nullptr;
    for (size_t i = 0; i < nb; ++i) if (row[i].first > np || row[i].parts > np - row[i].first) bad = "BODY";
    for (size_t i = 0; i < nt; ++i) if (thing[i].mesh < first_prop || thing[i].mesh >= first_prop + nb) bad = "THNG";
    for (size_t i = 0; i < nq; ++i)
        if (prism[i].first > nr / 2 || prism[i].count > nr / 2 - prism[i].first || prism[i].count < 3) bad = "PRSM";
    // Walls and stairs are walked along in short steps (walls::Plan): one that reaches far out of the town would take minutes.
    const auto near_ = [most = 2 * size * kBlock](const float* v, size_t n) { while (n && fabsf(v[n - 1]) < most) --n; return !n; };
    if (!near_(ring, nr)) bad = "RING";
    for (size_t i = 0; i < nw; ++i) if (!near_(wall[i].a, 7)) bad = "WALL";               // to its foot and its top
    for (size_t i = 0; i < nl; ++i) if (!near_(plat[i].a, 7)) bad = "PLAT";               // to its width
    for (size_t i = 0; i < np; ++i) if (!near_(part[i].half, 6)) bad = "PART";
    const steps::Face* tread;
    const steps::Solid* solid;
    const steps::Cut* cut;
    const uint32_t* skip;
    size_t nf, no, ncut, nskip;
    rows("STEP",tread,nf); rows("CLMB",solid,no); rows("CEAV",cut,ncut); rows("CFIT",skip,nskip);
    for (size_t i=0;i<nf;++i) if (!near_(tread[i].p,9)) bad="STEP";
    for (size_t i=0;i<no;++i) {
        const auto& s=solid[i];
        if (s.count<3 || s.count>8 || !near_(s.xz,16) || !near_(&s.low,2) || s.high<=s.low) bad="CLMB";
    }
    if (bad) { why = bad; return false; }

    J::Allocate = jolt_alloc; J::Reallocate = jolt_realloc; J::Free = jolt_free;
    J::AlignedAllocate = jolt_aligned; J::AlignedFree = jolt_aligned_free;
    J::Trace = jolt_trace;
    if (!J::VerifyJoltVersionID()) { why = "jolt.lib was built with other switches"; return false; }
    g_control = GetCurrentThreadId();
    World* w = nullptr;
    try {
        J::Factory::sInstance = new J::Factory();
        J::RegisterTypes();
        w = new World;
        w->sys.Init(2048, 0, 4096, 3072, w->layers, w->broad, w->pairs);
        w->whole = true;
        w->hill = hill;
        w->high = high; w->surf = surf; w->thing = thing; w->mesh = mesh; w->row = row; w->part = part; w->plat = plat;
        const int16_t* sands;
        size_t samples;
        rows("SAND", sands, samples);
        w->beach.set(sands, samples);
        rows("FLAT", sands, samples); w->beach.extend(sands, samples); // JOY flats
        if (w->beach.y) tide::sound(w->beach);
        w->deep = deep; w->deeps = int(nd);
        w->size = size; w->side = size / kChunk; w->things = int(nt); w->plats = int(nl);
        w->first_prop = uint32_t(first_prop);
        w->slot_of.assign(nt, -1);
        uint32_t postMesh=~0u; // JOY stride
        size_t nameBytes=0;
        const auto* names=static_cast<const char*>(get("PNAM",nameBytes));
        if(names && nb && np) {
            std::vector<int> tool(nb);
            const char* cursor = names;
            for (size_t i = 0; i < nb; ++i) {
                const auto* zero = static_cast<const char*>(std::memchr(cursor, 0, size_t(names + nameBytes - cursor)));
                if (!zero || zero == cursor) break;
                if (stride::link().posts && !std::strcmp(cursor,"bollard")) postMesh=uint32_t(first_prop+i); // JOY stride
                tool[i] = !std::strcmp(cursor, "bin_street") || !std::strcmp(cursor, "wheelie") ? 1 :
                    !std::strcmp(cursor, "crate") || !std::strcmp(cursor, "pallet") ? 2 :
                    !std::strcmp(cursor, "city_bricks") ? 3 : 0;
                cursor = zero + 1;
            }
            for (size_t i = 0; i < nt; ++i) {
                const int kind = tool[thing[i].mesh - first_prop];
                if (kind && thing[i].p[1] > -20000) w->salvage.emplace_back(int(i), kind);
            }
            w->fitRows.assign(row,row+nb);
            w->fitParts.assign(part,part+np);
            if(fittings::supplement(names,nameBytes,g_liner,w->fitRows,w->fitParts)) {
                w->row=w->fitRows.data();
                w->part=w->fitParts.data();
                np=w->fitParts.size();
            }
        }
        std::vector<bool> replaced(nt);
        for (size_t i=0;i<nskip;++i) if (skip[i]<nt && thing[skip[i]].mesh!=postMesh && !can_move(row_of(*w,int(skip[i])))) replaced[skip[i]]=true; // JOY stride
        std::vector<float> eaves(nq);
        for (size_t i=0;i<nq;++i) eaves[i]=prism[i].high;
        for (size_t k=0;k<ncut;++k) {
            const auto i=cut[k].index;
            if (i<nq && cut[k].high>prism[i].low && cut[k].high<eaves[i]) eaves[i]=cut[k].high;
        }
        w->tread.load(tread,nf,size);
        w->original_walls=int(nw);
        lay_out(*w, ring, prism, nq, wall, nw, np, nb, solid, no, replaced, eaves);
        const int r = kReach / kChunk + 1;
        for (int i = -r; i <= r; ++i) for (int j = -r; j <= r; ++j) {
            const float near_i = float((std::max)(abs(i) - 1, 0)), near_j = float((std::max)(abs(j) - 1, 0));
            if (hypotf(near_i, near_j) * kChunk <= kReach) w->ring.push_back({i, j, hypotf(float(i), float(j))});
        }
        std::sort(w->ring.begin(), w->ring.end(), [](const World::Near& a, const World::Near& b) { return a.d < b.d; });
        w->held.reserve(w->chunk.size());
        w->spare.reserve(kSlots); w->used.reserve(kSlots);
        for (int i = kSlots; i-- > 0;) w->spare.push_back(i);
        w->sys.SetGravity(J::Vec3(0, -kGravity, 0));
        w->sys.SetContactListener(&w->listener);
        J::PhysicsSettings set = w->sys.GetPhysicsSettings();
        set.mMaxInFlightBodyPairs = 2048;
        w->sys.SetPhysicsSettings(set);
#if defined(WITH_RIDES) || defined(TOYS_OFFLINE)
        toys::load(get); // JOY toys
#endif
        g = w;
        w->worker = std::thread(work, w);
    } catch (...) {
        why = "no memory";
        g = nullptr;
        take_down(w);
        if (J::Factory::sInstance) J::UnregisterTypes();
        delete J::Factory::sInstance;
        J::Factory::sInstance = nullptr;
        return false;
    }
    publish(g);
    return true;
}

// midway: a step ended in its middle; whom Jolt has locked is not known, so nothing more is asked of it: it all goes at once.
static void end_world(bool midway) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g) return;
    World* w = g;
    w->stop = true;
    ReleaseSemaphore(w->bell, 1, nullptr);
    if (w->worker.joinable()) w->worker.join();
    if (drop_fallen) drop_fallen(midway ? nullptr : &w->sys);
    if (!midway) {
        while (!w->used.empty()) forget(*w, w->used.back());
        J::BodyInterface& bi = w->sys.GetBodyInterfaceNoLock();
        for (Driven& d : w->driven) if (d.body) {
            if (d.in) bi.RemoveBody(d.body->GetID());
            bi.DestroyBody(d.body->GetID());
        }
        for (Chunk& k : w->chunk) if (k.state == LIVE && k.n) {
            bi.RemoveBodies(k.id, k.n);
            bi.DestroyBodies(k.id, k.n);
        }
    }
    g = nullptr;
    take_down(w);
    J::UnregisterTypes();
    delete J::Factory::sInstance;
    J::Factory::sInstance = nullptr;
    publish(nullptr);
}
void close() {
#if defined(WITH_RIDES) || defined(TOYS_OFFLINE)
    toys::load(nullptr); // JOY toys
#endif
    end_world(false);
}

// BODY: one world, one control thread, one solver step.
JPH::PhysicsSystem* fallen(std::unique_lock<std::mutex>& lock, float& centre, void (*clear)(JPH::PhysicsSystem*)) {
    lock = std::unique_lock<std::mutex>(g_gate);
    drop_fallen = clear;
    if (!g) return nullptr;
    centre = g->size*kBlock/2;
    return &g->sys;
}

bool ready() { const std::lock_guard<std::mutex> hold(g_gate); return g != nullptr; }
bool shatter_window(const Ray& contact) {
    if (!contact.hit || contact.kind!=WALL || contact.matter!=GLASS) return false;
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g || g->holes>=32) return false;
    for (int i=0;i<g->holes;++i) if (g->shattered[i].id==contact.index) return false;
    for (const auto& q:g->windows) if (q.id==contact.index) {
        if (contact.at[1]<q.wall.low+104 || contact.at[1]>q.wall.high) return false;
        g->shattered[g->holes++]=q;
        // A curved station bay is tessellated into narrow strips. Drop
        // one adjoining section too, for a clear shoulder-width opening.
        if (g->holes<32 && hypotf(q.wall.a[0]-q.wall.b[0],q.wall.a[1]-q.wall.b[1])<360) {
            for (const auto& side:g->windows) {
                if (side.id==q.id || fabsf(side.wall.low-q.wall.low)>2 || fabsf(side.wall.high-q.wall.high)>2) continue;
                if (hypotf(side.wall.a[0]-q.wall.b[0],side.wall.a[1]-q.wall.b[1])>1 &&
                    hypotf(side.wall.b[0]-q.wall.a[0],side.wall.b[1]-q.wall.a[1])>1) continue;
                bool gone=false;
                for (int i=0;i<g->holes;++i) if (g->shattered[i].id==side.id) gone=true;
                if (!gone) { g->shattered[g->holes++]=side; break; }
            }
        }
        return true;
    }
    return false;
}
void open_windows(float (*rows)[4]) {
    const std::lock_guard<std::mutex> hold(g_gate);
    const int n=g?g->holes:0;
    for (int i=0;i<n;++i) {
        const auto& w=g->shattered[i].wall;
        float* a=rows[i*2]; float* b=rows[i*2+1];
        a[0]=w.a[0]; a[1]=w.a[1]; a[2]=w.low; a[3]=w.high;
        b[0]=w.b[0]-w.a[0]; b[1]=w.b[1]-w.a[1];
        b[2]=1.f/(std::max)(1.f,b[0]*b[0]+b[1]*b[1]); b[3]=w.half+10;
    }
    if (n<32) rows[n*2+1][3]=0;
}
void machinery(const walls::Outline* boxes, size_t count, float low, float high, float x, float z) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g) return;
    g->buried_low = low; g->buried_high = high;
    g->buried_x = x; g->buried_z = z;
    g->machinery.clear();
    if (count) g->machinery.assign(boxes, boxes + count);
}
#include "hook_outlines.inl"
#include "boat_outlines.inl" // JOY boat
bool under_slope(float x,float y,float z,float& top) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g || !g->hill.inside(x/512,z/512)) return false;
    Hill::Grade grade;
    top=g->hill.at(x,z,&grade);
    return y<top && y>top-900;
}
bool incline(float x,float y,float z,Hill::Grade& grade) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g || !g->hill.inside(x/512,z/512)) return false;
    const int s=surface(*g,x,z);
    if (wet(s) || fabsf(y-deck(*g,x,z,s))>36) return false;
    grade=g->hill.slope(x,z);
    return true;
}
float ground(float x, float y, float z) {
    const std::lock_guard<std::mutex> hold(g_gate);
    return g ? floor_at(*g, x, y, z).y : 0;
}
// JOY try: a roof can be over grass, cobbles or water. Check the actual tread.
bool roof_pitch(float x,float y,float z) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g || !g->tread.side) return false;
    const auto& t=g->tread;
    const size_t c=size_t(t.cell(x))*t.side+t.cell(z);
    for (uint32_t i=t.first[c];i<t.first[c+1];++i) {
        const auto n=t.item[i];
        const auto& slope=t.gradient[n];
        if (t.faces[n].layer==steps::Roof && slope.dx*slope.dx+slope.dz*slope.dz>.01f &&
            std::fabs(t.height(n,x,z)-y)<12 && t.faces[n].inside(x,z)) return true;
    }
    return false;
}
void treads(float x,float y,float z,float climb,float& best) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g || !g->tread.side) return;
    const float below = best>y+climb ? 420.f : 100.f;
    const float top=g->tread.floor(x,z,(std::max)(y-700,best-below),y+climb);
    if (top > -1e8f) best=top;
}
Stats stats() {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (g) return g->stats;
    Stats s;
    s.bytes = g_bytes;
    return s;
}

int heard(Heard* out, int room) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g) return 0;
    const int n = (std::min)(room, g->listener.blows);
    memcpy(out, g->listener.heard, size_t(n) * sizeof *out);
    g->listener.blows = g->listener.told = 0;
    return n;
}
int struck(Heard* out, int room) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g) return 0;
    Listener& l = g->listener;
    const int from = (std::min)(l.told, l.blows), n = (std::min)(room, l.blows - from);
    memcpy(out, l.heard + from, size_t(n) * sizeof *out);
    l.told = l.blows;
    return n;
}
int rolling(Rolling* out, int room) {
    const std::lock_guard<std::mutex> hold(g_gate);
    int n = 0;
    if (g) for (int k : g->used) {
        const Slot& s = g->slot[k];
        if (n >= room || !s.awake || !s.body) continue;
        const float v = s.body->GetLinearVelocity().Length(), a = s.body->GetAngularVelocity().Length();
        if (v < .25f) continue;
        const BodyRow& r = row_of(*g, s.thing);
        const float x = (s.box[0] + s.box[3]) / 2, z = (s.box[2] + s.box[5]) / 2;
        out[n++] = {s.thing, {x, s.box[1], z}, v, a, r.mass, r.matter, (r.flags & ROLLS) != 0, s.box[1] < floor_at(*g, x, s.box[4], z).y + 40};
    }
    return n;
}

static void one_step(const float focus[3]) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g) return;
    World& w = *g;
    g_control = GetCurrentThreadId();
    const int64_t t0 = now();
    w.follow(); // JOY tide
    stream(w, focus);
    const int64_t t1 = now();
    gather_round(w);
    drive(w);
    const int64_t t2 = now();
    // Sixty hertz while there is time for it; a pile-up makes do with thirty.
    if (w.fresh || w.sys.GetNumActiveBodies(J::EBodyType::RigidBody))
    {
        w.whole = false;
        w.sys.Update(kDt, w.stats.awake > 48 || w.stats.solve_ms > 2.5f ? 1 : 2, &w.scratch, &w.jobs);
        w.whole = true;
    }
    w.fresh = false;
    const int64_t t3 = now();
    read_back(w);
    for (int i = 0, n = (std::min)(w.listener.count.exchange(0), 16); i < n; ++i) {
        const Snap& b = w.listener.broke[i];
        Slot* s = wake(w, b.thing);
        if (!s || s->broken) continue;
        set_free(w, *s);
        if (w.listener.blows < 32) w.listener.heard[w.listener.blows++] = {{s->p[0], s->p[1], s->p[2]}, b.v.Length(), row_of(w, s->thing).mass, s->thing,
                                                                          row_of(w, s->thing).matter, 0, true};
        const float at[3] = {s->p[0], s->p[1] + 300, s->p[2]};
        shove(w, *s, at, b.v * (row_of(w, s->thing).mass * .5f));
        ++w.live;
    }
    tidy(w, focus);
    publish(&w);
    ++w.tick;
    int moved = 0;
    for (int k : w.used) moved += w.slot[k].moved;
    w.stats.moved = moved;
    w.stats.bodies = int(w.used.size());
    w.stats.chunks = int(w.held.size()) - w.asked;
    w.stats.stream_ms = ms(t1 - t0);
    w.stats.solve_ms = ms(t3 - t2);
    w.stats.ms = ms(now() - t0);
    w.stats.build_ms = w.build_ms;
    w.stats.calls_ms = w.calls;
    w.calls = 0;
    w.stats.allocs = g_allocs.exchange(0);
    w.stats.bytes = g_bytes;
}
void step(const float focus[3]) {
    if (!shortage::spare(shortage::Tick, [&] { one_step(focus); })) end_world(true);          // made again in the next tick (city_game.cpp)
}

// The nearest free spot for somebody something was put on top of: on his side of the walls, if there is one.
static bool find_room(World& w, float ox, float oz, float R, float low, float high, float& px, float& pz) {
    constexpr float far_ = 1200;
    gather(w, ox - far_ - R, oz - far_ - R, ox + far_ + R, oz + far_ + R, low, high, ox, oz);
    bool any = false;
    for (float r = 40; r <= far_; r += 50) for (int k = 0; k < 16; ++k) {
        const float x = r * cosf(k * .392699f), z = r * sinf(k * .392699f);
        bool free = true;
        for (int i = 0; i < w.cands && free; ++i) {
            float nx, nz;
            free = w.cand[i].soft || walls::sunk(w.cand[i].o, x, z, R, low, nx, nz) <= 0;
        }
        if (!free) continue;
        Hit between;
        for (int i = 0; i < w.cands && between.i < 0; ++i) if (!w.cand[i].soft) walls::sweep(w.cand[i].o, 0, 0, x, z, 1, low, i, between);
        if (between.i < 0) { px = x; pz = z; return true; }
        if (!any) { px = x; pz = z; any = true; }
    }
    return any;
}

Stand slide(const Walk& a) {
    Stand out;
    memcpy(out.pos, a.to, sizeof out.pos);
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g) return out;
    World& w = *g;
    const Clock clock{w};
    const float skin = 2, R = a.radius + skin, low = a.to[1] + a.climb,
        high = a.to[1] + (std::max)(a.height, a.climb + 10);
    const float wx = a.to[0] - a.from[0], wz = a.to[2] - a.from[2], ox = a.from[0], oz = a.from[2], pad = R + 40;
    if (!(fabsf(wx) < 20000 && fabsf(wz) < 20000)) return out;          // a teleport is none of this
    gather(w, ox + (std::min)(wx, 0.f) - pad, oz + (std::min)(wz, 0.f) - pad, ox + (std::max)(wx, 0.f) + pad,
        oz + (std::max)(wz, 0.f) + pad, low, high, ox, oz);
    if (a.passes) for (int i = 0; i < w.cands; ++i)
        if (w.cand[i].o.kind == PROP && std::find(a.pass, a.pass + a.passes, w.cand[i].o.index) != a.pass + a.passes) w.cand[i].off = true;
    // Nobody walks into a house: what he overlaps before his step he met going up or down. An archway above him, or a roof
    // less than a metre over his soles, would else throw him out at its nearest side, however far off that is.
    for (int i = 0; i < w.cands; ++i) {
        World::Cand& c = w.cand[i];
        if (c.soft || c.off) continue;
        float nx, nz;
        const float deep = walls::sunk(c.o, 0, 0, R, walls::kHidden, nx, nz);       // also a house shut in by its neighbours
        // JOY mend: if the last tick of a fall crosses a roof, land on
        // the roof. The side solver would start buried by the whole block.
        if (a.from[1] >= c.o.high && low < c.o.high && deep > R &&
            (c.o.kind == BUILDING || c.o.kind == GROUND || (c.o.kind == WALL && c.o.index < w.original_walls)) &&
            walls::sunk(c.o, wx, wz, 0, walls::kHidden, nx, nz) > 0) {
            c.off = true;
            out.on = (std::max)(out.on, c.o.high);
            continue;
        }
        if (deep > skin + 1.6f && c.o.low >= low) { c.off = true; out.over = (std::min)(out.over, c.o.low); }
        else if (deep > R + 40 && c.o.high <= a.to[1] + 420 && (c.o.kind == BUILDING || c.o.kind == GROUND)) {
            c.off = true;
            if (c.o.kind == BUILDING) out.on = (std::max)(out.on, c.o.high);        // (a landing a step above him is only no wall)
        }
    }
    float px = 0, pz = 0;
    bool roomy = false, clear_ = true;
    for (int again = 0; again < 3; ++again) {
        px = pz = 0;
        // Out of whatever he stands in, deepest first.
        const auto clear = [&] {
            float deep = 0;
            for (int k = 0; k < 16; ++k) {
                float nx = 0, nz = 0;
                deep = k ? .8f : 1.6f;          // whole units make that much, and pushing it out would show
                for (int i = 0; i < w.cands; ++i) if (!w.cand[i].soft && !w.cand[i].off) {
                    float x = 0, z = 0;
                    const float d = walls::sunk(w.cand[i].o, px, pz, R, low, x, z);
                    if (d > deep) { deep = d; nx = x; nz = z; }
                }
                if (nx == 0 && nz == 0) return 0.f;
                px += nx * deep; pz += nz * deep;
            }
            return deep;
        };
        out.stuck = clear() > skin && !(roomy = find_room(w, ox, oz, R, low, high, px, pz));
        clear_ = px == 0 && pz == 0;
        if (roomy) break;
        float dx = wx, dz = wz, left = 1, face = -1e-4f, mx[8], mz[8];
        int walls_n = 0;
        out.kind = NOTHING;
        out.index = -1;
        for (int k = 0; k < 8 && !out.stuck; ++k) {
            if (dx * dx + dz * dz < .01f) break;
            Hit h;
            for (int i = 0; i < w.cands; ++i)
                if (!w.cand[i].soft && !w.cand[i].off) walls::sweep(w.cand[i].o, px, pz, dx, dz, R, low, i, h);
            if (h.i < 0) { px += dx; pz += dz; break; }
            px += dx * h.t; pz += dz * h.t;
            if ((dx * dx + dz * dz) * h.t * h.t > 1) walls_n = 0;       // he has left the last ones
            left *= 1 - h.t;
            const float head = wx * h.nx + wz * h.nz;
            if (head < face) {
                const Outline& o = w.cand[h.i].o;
                face = head;
                out.normal[0] = h.nx; out.normal[2] = h.nz;
                out.kind = Kind(o.kind); out.matter = o.matter; out.index = o.index; out.top = o.high;
            }
            // Along the wall that lets him keep most of his way without running into another he touches. Where there is
            // none he stands in a corner, and stays.
            mx[walls_n] = h.nx; mz[walls_n] = h.nz;
            ++walls_n;
            float most = 1e-4f;
            dx = dz = 0;
            for (int i = 0; i < walls_n; ++i) {
                const float in = (std::min)(wx * mx[i] + wz * mz[i], 0.f), ex = (wx - mx[i] * in) * left,
                    ez = (wz - mz[i] * in) * left;
                bool free = ex * wx + ez * wz > most;
                for (int j = 0; j < walls_n && free; ++j) free = j == i || ex * mx[j] + ez * mz[j] > -.02f;   // one rail of many short pieces turns by a hair at each
                if (free) { most = ex * wx + ez * wz; dx = ex; dz = ez; }
            }
        }
        // Light things give way, unless they cannot.
        bool wedged = false;
        for (int i = 0; i < w.cands && a.who >= 0; ++i) {
            World::Cand& c = w.cand[i];
            float nx = 0, nz = 0;
            if (!c.soft || c.off) continue;
            const float deep = walls::sunk(c.o, px, pz, a.radius, low, nx, nz);
            if (deep < .5f) continue;
            const int thing = c.o.index;
            const BodyRow& r = row_of(w, thing);
            Slot* s = wake(w, thing);
            const bool fits = s && room_for(w, *s, -nx * deep, -nz * deep) > .6f;
            for (int k = 0; k < w.cands; ++k) if (w.cand[k].o.kind == PROP && w.cand[k].o.index == thing) {
                w.cand[k].off = fits;
                w.cand[k].soft = false;
            }
            if (!fits) { wedged = true; continue; }
            shift(w, *s, -nx * deep, -nz * deep);
            const J::Vec3 n(-nx, 0, -nz);
            const float want = (std::max)({-(wx * nx + wz * nz) * 1.15f, deep * .3f, 6.f}) / kPerStep;
            const float more = want - s->body->GetLinearVelocity().Dot(n);
            const float y = s->box[1] + (s->box[4] - s->box[1]) * (r.flags & TOPPLES ? .62f : .4f);
            const float at[3] = {(s->box[0] + s->box[3]) / 2 + nx * 20, y, (s->box[2] + s->box[5]) / 2 + nz * 20};
            if (more > 0) shove(w, *s, at, (n + J::Vec3(0, .1f, 0)) * (more * r.mass));
            out.pushed = thing;
        }
        if (!wedged) break;
    }
    // Something heavy but loose: he leans on it with some seventy kilos of force.
    if (out.kind == PROP && a.who >= 0) {
        const BodyRow& r = row_of(w, out.index);
        const int k = w.slot_of[size_t(out.index)];
        const float into = -(wx * out.normal[0] + wz * out.normal[2]) / kPerStep,
            give = (std::min)(700.f * kDt / r.mass, into);
        const bool tips = r.kind == LOOSE && r.flags & TOPPLES;         // a motorcycle on its stand
        if ((r.kind == LOOSE || (k >= 0 && w.slot[k].broken)) && (tips || give > grip(r))) if (Slot* s = wake(w, out.index)) {
            const J::Vec3 n(-out.normal[0], 0, -out.normal[2]);
            const float at[3] = {ox + px + n.GetX() * R, (std::min)(a.to[1] + 350, s->box[4]), oz + pz + n.GetZ() * R};
            if (s->body->GetLinearVelocity().Dot(n) < into) shove(w, *s, at, n * (give * r.mass));
            out.pushed = out.index;
        }
    }
    // JOY grid. Cross a crag downhill in free fall. Uphill it is a
    // face, even if this particular step would only rise by a few units.
    if (w.hill.inside((ox+px)/512,(oz+pz)/512)) {
        const auto slope=w.hill.slope(ox+px,oz+pz);
        const float into=slope.x*px+slope.z*pz;
        if (into>0 && Hill::footing(slope)==Hill::Wall) {
            const auto floor=floor_at(w,ox+px,a.from[1],oz+pz);
            if (!floor.water && floor.plat<0 && floor.y>a.from[1]+.5f) {
                const float length=hypotf(slope.x,slope.z);
                out.normal[0]=-slope.x/length; out.normal[2]=-slope.z/length;
                px+=out.normal[0]*into/length; pz+=out.normal[2]*into/length;
                out.kind=GROUND; out.matter=STONE; out.top=floor.y;
            }
        }
    }
    const float ww = wx * wx + wz * wz;
    // Pressed into a corner he stands: the last half centimetre, there and back in whole units, would be a tremor.
    if (out.stuck || (clear_ && out.kind != NOTHING && ww > 400 && px * px + pz * pz < 9)) px = pz = 0;
    out.pos[0] = ox + px; out.pos[2] = oz + pz;
    out.done = ww > 1e-4f ? (std::min)((std::max)((px * wx + pz * wz) / ww, 0.f), 1.f) : 1.f;
    if (a.who >= 0 && (w.live || out.pushed >= 0)) {
        const float half[3] = {a.radius, a.height / 2, a.radius}, none[4] = {0, 0, 0, 1};
        const float f[3] = {a.from[0], a.from[1] + half[1], a.from[2]},
            t[3] = {out.pos[0], a.to[1] + half[1], out.pos[2]};
        follow(w, a.who, false, f, t, none, half);
    }
    return out;
}

Under under(float x, float y, float z, float climb, float radius) {
    Under out;
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g) return out;
    World& w = *g;
    const Clock clock{w};
    const Floor f = floor_at(w, x, y, z, climb);
    out.y = f.y;
    out.kind = GROUND;
    out.matter = uint8_t(f.surface);
    out.index = f.plat;
    gather(w, x - radius, z - radius, x + radius, z + radius, out.y, y + climb, x, z);
    for (int i = 0; i < w.cands; ++i) {
        const Outline& o = w.cand[i].o;
        float nx, nz;
        if (o.kind == GROUND || (o.kind == WALL && o.index >= w.original_walls) || o.high > y + climb || o.high <= out.y
            || walls::sunk(o, 0, 0, radius, walls::kHidden, nx, nz) <= 0) continue;     // whatever stands beside it
        out.y = o.high; out.kind = Kind(o.kind); out.matter = o.matter; out.index = o.index;
    }
    return out;
}

// How wide it is where it is narrowest, seen from above: nobody stands on a railing, a post or the back of a chair.
static float narrow(const Outline& o) {
    if (o.n < 3) return 2 * o.r;
    float least = 1e9f;
    for (int i = 0; i < o.n; ++i) {
        const int j = (i + 1) % o.n;
        const float ex = o.x[j] - o.x[i], ez = o.z[j] - o.z[i], l = std::hypot(ex, ez);
        if (l < 1.f) continue;
        float far_ = 0;
        for (int k = 0; k < o.n; ++k) far_ = (std::max)(far_, std::fabs((o.x[k] - o.x[i]) * ez - (o.z[k] - o.z[i]) * ex) / l);
        least = (std::min)(least, far_);
    }
    return least + 2 * o.r;
}
int rims(float x, float y, float z, Rim* out, int room) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g) return 0;
    World& w = *g;
    const Clock clock{w};
    gather(w, x - 580, z - 580, x + 580, z + 580, y + 110, y + 1550, x, z);
    int n = 0;
    for (int i = 0; i < w.cands && n < room; ++i) {
        const Outline& o = w.cand[i].o;
        if (w.cand[i].soft || o.kind == GROUND || o.high > y + 1550 || narrow(o) < kFoothold) continue;
        if (o.n == 1) {
            const float d = hypotf(o.x[0], o.z[0]);
            if (d < o.r || d > o.r + 480) continue;
            const float nx = -o.x[0] / d, nz = -o.z[0] / d, r = (std::min)(o.r * .5f, 160.f);
            const float ax = x + o.x[0] + nx * o.r, az = z + o.z[0] + nz * o.r;
            out[n++] = {ax + nz * r, az - nx * r, ax - nz * r, az + nx * r, nx, nz, o.high, Kind(o.kind), o.index};
        } else for (int k = 0; k < o.n && n < room; ++k) {
            const int j = (k + 1) % o.n;
            if (!o.seen(k, o.high - 1) || fabsf(o.x[k] * o.nx[k] + o.z[k] * o.nz[k]) > 580) continue;
            out[n++] = {x + o.x[k], z + o.z[k], x + o.x[j], z + o.z[j], o.nx[k], o.nz[k], o.high, Kind(o.kind), o.index};
        }
    }
    return n;
}
void channel(float x, float y, float z, float radius, float& bed_, float& roof) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g) return;
    World& w=*g;
    const Clock clock{w};
    const int c=chunk_at(w,x,z);
    if (c>=0) for (uint32_t k=w.plat_start[c];k<w.plat_start[c+1];++k) {
        const auto& q=w.plat[w.plat_item[k]];
        if (!(q.surface&512)) continue;
        const float dx=q.b[0]-q.a[0], dz=q.b[2]-q.a[2], l2=dx*dx+dz*dz;
        if (l2<1) continue;
        const float u=x-q.a[0], v=z-q.a[2], t=(u*dx+v*dz)/l2, off=u*dz-v*dx;
        if (t<0 || t>1 || off*off>q.half*q.half*l2) continue;
        const float top=q.a[1]+t*(q.b[1]-q.a[1]);
        if (top<=y+2) bed_=(std::max)(bed_,top);
        else roof=(std::min)(roof,top-q.thick);
    }
    gather(w,x-radius,z-radius,x+radius,z+radius,bed_,roof,x,z);
    for (int i=0;i<w.cands;++i) {
        const auto& o=w.cand[i].o;
        float nx,nz;
        if (w.cand[i].soft || walls::sunk(o,0,0,radius,walls::kHidden,nx,nz)<=0) continue;
        if (o.high<=y+2) bed_=(std::max)(bed_,o.high);
        else if (o.low>=y-2) roof=(std::min)(roof,o.low);
    }
}
bool space(float x, float y, float z, float height, float radius) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g) return false;
    World& w = *g;
    const Clock clock{w};
    if (floor_at(w, x, y, z).y > y + 1) return false;
    gather(w, x - radius, z - radius, x + radius, z + radius, y + 2, y + height, x, z);
    for (int i = 0; i < w.cands; ++i) {
        const Outline& o = w.cand[i].o;
        float nx, nz;
        if (!w.cand[i].soft && walls::sunk(o, 0, 0, radius, walls::kHidden, nx, nz) > 0) return false;
    }
    return true;
}
Under over(float x, float y, float z, float climb, float radius, const int* pass, int passes) {
    Under out;
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g) return out;
    World& w = *g;
    const Clock clock{w};
    gather(w, x - radius, z - radius, x + radius, z + radius, y - 700, y + climb, x, z);
    for (int i = 0; i < w.cands; ++i) {
        const Outline& o = w.cand[i].o;
        float nx, nz;
        // JOY try: a light drum gives way at the hip but its upright lid takes a boot.
        // A tipped drum has a polygonal outline. Never turn that into a flat deck.
        if (w.cand[i].soft && !(o.kind == PROP && o.n == 1 && o.r >= 100 && o.high - o.low >= 200 &&
            (row_of(w,o.index).flags & ROLLS) && o.x[0]*o.x[0] + o.z[0]*o.z[0] <= o.r*o.r)) continue;
        if (o.kind == GROUND || (o.kind == WALL && o.index >= w.original_walls) || o.high > y + climb || (out.kind != NOTHING && o.high <= out.y)
            || (o.kind == PROP && std::find(pass, pass + passes, o.index) != pass + passes)
            || walls::sunk(o, 0, 0, radius, walls::kHidden, nx, nz) <= 0 || (o.kind == PROP && narrow(o) < kFoothold)) continue;     // whatever stands beside it
        out.y = o.high; out.kind = Kind(o.kind); out.matter = o.matter; out.index = o.index;
    }
    return out;
}

Push push_box(const Box& b) {
    Push out;
    memcpy(out.pos, b.to, sizeof out.pos); memcpy(out.vel, b.vel, sizeof out.vel);
    out.spin = b.spin;
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g) return out;
    World& w = *g;
    const Clock clock{w};
    const float ox = b.from[0], oz = b.from[2], skin = 4;
    float dx = b.to[0] - ox, dz = b.to[2] - oz;
    if (!(fabsf(dx) < 8000 && fabsf(dz) < 8000)) return out;
    Outline m = {};
    float cx[8], cz[8], tall = 0, wide = 0, deep = 0;
    const J::Mat44 turn = J::Mat44::sRotation(quat(b.turn));
    for (int k = 0; k < 8; ++k) {
        const J::Vec3 v = turn * J::Vec3(k & 1 ? b.half[0] : -b.half[0], k & 2 ? b.half[1] : -b.half[1],
                                         k & 4 ? b.half[2] : -b.half[2]);
        cx[k] = v.GetX(); cz[k] = v.GetZ();
        tall = (std::max)(tall, v.GetY()); wide = (std::max)(wide, fabsf(cx[k])); deep = (std::max)(deep, fabsf(cz[k]));
    }
    if (!walls::hull(cx, cz, 8, m)) return out;
    const float low = b.to[1] - tall + 50, high = b.to[1] + tall, pad = skin + 30;
    gather(w, ox + (std::min)(dx, 0.f) - wide - pad, oz + (std::min)(dz, 0.f) - deep - pad,
           ox + (std::max)(dx, 0.f) + wide + pad, oz + (std::max)(dz, 0.f) + deep + pad, low, high, ox, oz);

    float px = 0, pz = 0, vx = b.vel[0], vz = b.vel[2], spin = b.spin;
    // kg, units
    const float im = 1 / (std::max)(b.mass, 1.f), ii = im * 3 / (b.half[0] * b.half[0] + b.half[2] * b.half[2]);
    bool threw = false;
    const auto go = [&](float x, float z) {
        px += x; pz += z;
        for (int k = 0; k < m.n; ++k) { m.x[k] += x; m.z[k] += z; }
    };
    enum { STANDS, SNAPS, FLIES };
    const auto what = [&](const World::Cand& c) -> int {
        if (c.o.kind != PROP) return STANDS;
        if (c.slot >= 0 && w.slot[c.slot].moved) return FLIES;
        const BodyRow& r = row_of(w, c.o.index);
        return r.kind == LOOSE ? FLIES : r.flags & BREAKS ? SNAPS : STANDS;
    };
    const auto note = [&](const Outline& o, const float* x, const float* z, int n, float nx, float nz, float y,
        float j, bool gave) {
        for (int k = 0; k < n && out.count < 8; ++k)
            out.touch[out.count++] = {{ox + x[k], y, oz + z[k]}, {nx, 0, nz}, j / n / kPerStep, o.index, Kind(o.kind),
                o.matter, gave};
    };
    // Turned into something since the last step: out again, the shortest way.
    const auto clear = [&](int rounds) {
        for (int k = 0; k < rounds; ++k) {
            float worst = .5f, nx = 0, nz = 0;
            for (int i = 0; i < w.cands; ++i) if (!w.cand[i].off && what(w.cand[i]) != FLIES) {
                float x = 0, z = 0;
                const float d = walls::sunk(w.cand[i].o, m, skin, low, x, z);
                if (d > worst) { worst = d; nx = x; nz = z; }
            }
            if (worst <= .5f) return;
            go(nx * worst, nz * worst);
        }
    };
    clear(6);
    for (int k = 0; k < 16; ++k) {
        Hit h;
        for (int i = 0; i < w.cands; ++i) {
            const World::Cand& c = w.cand[i];
            if (c.off) continue;
            walls::sweep(c.o, m, dx, dz, skin, low, i, h);
            float x = 0, z = 0;
            // it came to us
            if (h.t > 0 && what(c) == FLIES && walls::sunk(c.o, m, 0, low, x, z) > 0) h = {0, x, z, i};
        }
        if (h.i < 0) { go(dx, dz); break; }
        go(dx * h.t, dz * h.t);
        dx *= 1 - h.t; dz *= 1 - h.t;
        const float left = 1 - h.t, nx = h.nx, nz = h.nz;
        World::Cand& c = w.cand[h.i];
        float tx[2], tz[2];
        const int n = walls::touch(c.o, m, nx, nz, tx, tz);
        const float rx = (tx[0] + tx[n - 1]) / 2 - px, rz = (tz[0] + tz[n - 1]) / 2 - pz;
        const float y = ((std::max)(low, c.o.low) + (std::min)(high, c.o.high)) / 2;
        const float arm = rz * nx - rx * nz, K = im + arm * arm * ii;
        const float vn = vx * nx + vz * nz + spin * arm, was = vx * nx + vz * nz;
        const auto kick = [&](float jx, float jz) { vx += jx * im; vz += jz * im; spin += (rz * jx - rx * jz) * ii; };
        int kind = what(c);
        const BodyRow* r = c.o.kind == PROP ? &row_of(w, c.o.index) : nullptr;
        float j = vn < 0 ? -vn / K : 0;
        if (kind == SNAPS && j / kPerStep < r->snap) kind = STANDS;
        const float mass = r ? r->mass : 1.f;
        // What rests on its own weight takes some pushing.
        if (kind == FLIES && mass > 60 && (c.slot < 0 || !w.slot[c.slot].awake)
            && (vn >= 0 || -vn / (K + 1 / mass) / mass / kPerStep < grip(*r))) kind = STANDS;
        Slot* s = kind == STANDS ? nullptr : wake(w, c.o.index);
        if (kind != STANDS && !s) {
            if (mass <= kLight) { c.off = true; continue; }
            kind = STANDS;
        }
        if (kind == STANDS) {
            j *= vn < -3 * kPerStep ? 1.12f : 1.f;
            const float ax = -nz, az = nx, side = rz * ax - rx * az, slip = vx * ax + vz * az + spin * side;
            const float rub = (std::min)((std::max)(-slip / (im + side * side * ii), -.35f * j), .35f * j);
            kick(nx * j + ax * rub, nz * j + az * rub);
            note(c.o, tx, tz, n, nx, nz, y, j, false);
            const float into = dx * nx + dz * nz;
            if (into < 0) { dx -= nx * into; dz -= nz * into; }
            continue;
        }
        // All of the thing's parts fly together.
        for (int i = 0; i < w.cands; ++i)
            if (w.cand[i].o.kind == PROP && w.cand[i].o.index == c.o.index) w.cand[i].off = true;
        float take = 0;                 // the ground's share of the blow
        if (kind == SNAPS) { take = r->snap * kPerStep; set_free(w, *s); ++w.live; }
        const float at[3] = {ox + (tx[0] + tx[n - 1]) / 2, y, oz + (tz[0] + tz[n - 1]) / 2};
        const J::Vec3 v = s->body->GetPointVelocity(metres(w, at)) * kPerStep, away(-nx, 0, -nz);
        const float rel = vn + take * K - (v.GetX() * nx + v.GetZ() * nz);
        // it is off already, or rests against the car: step() sees to that
        if (kind == FLIES && rel > -7) continue;
        j = rel < 0 ? -rel * 1.15f / (K + 1 / mass) : 0;
        kick(nx * (j + take), nz * (j + take));
        shove(w, *s, at, (away + J::Vec3(0, .07f, 0)) * (j / kPerStep));
        note(c.o, tx, tz, 1, nx, nz, y, j + take, true);
        threw = true;
        // For the rest of this step it runs ahead of the car; a heavy one that cannot holds the car up.
        const float run = (std::min)((std::max)(s->body->GetLinearVelocity().Dot(away) * kPerStep, 0.f), 600.f) * left;
        const float part = run > 1 ? room_for(w, *s, -nx * run, -nz * run) : 1.f;
        shift(w, *s, -nx * run * part, -nz * run * part);
        float keep = was < -1e-3f ? (std::min)((std::max)((vx * nx + vz * nz) / was, 0.f), 1.f) : 1.f;
        if (mass > b.mass * .2f) keep *= part;
        const float into = dx * nx + dz * nz;
        if (into < 0) { dx -= nx * into * (1 - keep); dz -= nz * into * (1 - keep); }
    }
    clear(6);
    for (int i = 0; i < w.cands && !out.stuck; ++i) {
        float x, z;
        if (!w.cand[i].off && what(w.cand[i]) != FLIES) out.stuck = walls::sunk(w.cand[i].o, m, 0, low, x, z) > 20;
    }
    if (out.stuck) px = pz = vx = vz = spin = 0;
    out.pos[0] = ox + px; out.pos[2] = oz + pz;
    out.vel[0] = vx; out.vel[2] = vz; out.spin = spin;
    if (w.live || threw) follow(w, b.who, true, b.from, out.pos, b.turn, b.half);
    return out;
}

Ray ray(const float a[3], const float b[3], unsigned see) {
    Ray out;
    memcpy(out.at, b, sizeof out.at);
#ifdef INSIDE_STATIC_RAYS // JOY inside: offline only, after load, no step or writes while the readers run
    const World& w = *g;
#else
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g) return out;
    World& w = *g;
    const Clock clock{w};
#endif
    const float d[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, zero[3] = {0, a[1], 0};
    float best = 1, n[3] = {};
    const auto take = [&](Kind kind, int matter, int index) {
        out.hit = true;
        out.kind = kind; out.matter = uint8_t(matter); out.index = index;
        memcpy(out.normal, n, sizeof n);
    };
    // Walks the squares of a grid of Q units between t0 and t1; see(i, j, t, e, side) says whether to go on.
    const auto walk = [&](float Q, float t0, float t1, auto visit) {
        const int si = d[0] > 0 ? 1 : -1, sj = d[2] > 0 ? 1 : -1;
        const bool go_x = fabsf(d[0]) > 1e-6f, go_z = fabsf(d[2]) > 1e-6f;
        int i = int(floorf((a[0] + d[0] * t0) / Q)), j = int(floorf((a[2] + d[2] * t0) / Q));
        const float ux = go_x ? Q / fabsf(d[0]) : 1e30f, uz = go_z ? Q / fabsf(d[2]) : 1e30f;
        float tx = go_x ? ((i + (si > 0)) * Q - a[0]) / d[0] : 1e30f;
        float tz = go_z ? ((j + (sj > 0)) * Q - a[2]) / d[2] : 1e30f;
        int side = -1;                                          // 0: came in across x, 1: across z
        for (float t = t0; t <= t1;) {
            const float e = (std::min)({tx, tz, t1});
            if (!visit(i, j, t, (std::max)(e, t), side)) return;
            if (e >= t1) return;
            side = tz < tx;
            if (side) { t = (std::max)(t, tz); j += sj; tz += uz; } else { t = (std::max)(t, tx); i += si; tx += ux; }
        }
    };
    const auto soil = [&](int i, int j, float t, float e, int side) {
        const int s = surface(w, i, j);
        const float x0 = a[0] + d[0] * t, z0 = a[2] + d[2] * t, x1 = a[0] + d[0] * e, z1 = a[2] + d[2] * e;
        const float y0 = a[1] + d[1] * t, y1 = a[1] + d[1] * e, h0 = deck(w, x0, z0, s), h1 = deck(w, x1, z1, s);
        const float roof0 = h0 - kDeck + (s & 8 ? kKerb : 0), roof1 = h1 - kDeck + (s & 8 ? kKerb : 0);
        const auto across = [&](float g0, float g1) { best = t + (e - t) * g0 / (g0 - g1); };
        const bool shore=(wet(s) || s==SAND) && w.beach.covers(x0,z0);
        if (shore || wet(s) || ((s & 32) && y0 < roof0)) { // JOY tide
            const float sea0=tide::sea(x0,z0), sea1=tide::sea(x1,z1);
            const float floor0=bed(w,x0,z0), floor1=bed(w,x1,z1);
            // Test both planes. At the edge a ray may meet sand before the sea.
            const bool splash=y0>=sea0 && y1<sea1;
            const bool land=y0>=floor0 && y1<floor1;
            if (!land && !splash && (shore || wet(s) || y1<=roof1)) return true;
            const bool water=splash && (!land || (y0-sea0)*(floor1-y1)<(y0-floor0)*(sea1-y1));
            if (water) across(y0-sea0,y1-sea1);
            else if (land) across(y0-floor0,y1-floor1);
            else across(y0-roof0,y1-roof1);
            n[0]=n[2]=0; n[1]=land || splash ? 1.f : -1.f;
            take(GROUND,water ? WATER : land ? (shore ? SAND : GRAVEL) : STONE,-1);
            return false;
        }
        if (y0 < h0-2000 && y1 < h1-2000) { const int k = floor_at(w, x0, y0, z0).plat; if (k >= 0 && (w.plat[k].surface & 256)) return true; }  // buried floor
        // the side of a kerb, a quay, a bridge; from inside nothing
        if (y0 < h0 - .5f) {
            if (side < 0) return true;
            best = t;
            n[0] = side ? 0.f : d[0] > 0 ? -1.f : 1.f; n[1] = 0; n[2] = side ? (d[2] > 0 ? -1.f : 1.f) : 0.f;
            take(GROUND, y0 < h0 - kKerb - 2 ? int(STONE) : s & 7, -1);
            return false;
        }
        // JOY grid. Along a line within a quarter block the height
        // difference is quadratic. Even two clear ends can hide a crest.
        if (w.hill.inside((i+.5f)/2,(j+.5f)/2)) {
            const double dt=double(e)-t;
            const auto h=w.hill.along(i,j,a[0]+d[0]*double(t),a[2]+d[2]*double(t),d[0]*dt,d[2]*dt);
            const double c=(std::max)(0.,a[1]+d[1]*double(t)-h.start+(s&8 ? kKerb : 0));
            const double a2=-h.square, b2=d[1]*dt-h.linear, last=c+b2+a2;
            const double disc=b2*b2-4*a2*c;
            if (last>=0 && !(a2>0 && b2<0 && -b2<2*a2 && disc>0)) return true;
            const double root=sqrt((std::max)(0.,disc));
            const double fraction=b2<0 ? 2*c/(root-b2) : (-b2-root)/(2*a2);
            best=t+(e-t)*float(std::clamp(fraction,0.,1.));
        } else {
            if (y1 >= h1) return true;
            across((std::max)(y0 - h0, 0.f), (std::min)(y1 - h1, -1e-6f));
        }
        const float gx = (a[0] + d[0] * best) / 512, gz = (a[2] + d[2] * best) / 512;
        n[0] = -(land(w, gx + .1f, gz) - land(w, gx - .1f, gz)) / 102.4f;
        n[2] = -(land(w, gx, gz + .1f) - land(w, gx, gz - .1f)) / 102.4f;
        n[1] = 1 / sqrtf(1 + n[0] * n[0] + n[2] * n[2]);
        n[0] *= n[1]; n[2] *= n[1];
        take(GROUND, s & 7, -1);
        return false;
    };
#if defined(WITH_RIDES) || defined(TOYS_OFFLINE)
    if (see >> BUILDING & 1) toys::visit(fminf(a[0],b[0]),fminf(a[2],b[2]),fmaxf(a[0],b[0]),fmaxf(a[2],b[2]), // JOY toys
        fminf(a[1],b[1]),fmaxf(a[1],b[1]),[&](const Outline& o) {
            if (o.kind==WALL) return;                               // JOY rope: a cabin's glass
            if (walls::pierce(o,a,d,best,n)) take(BUILDING,o.matter,o.index);
        });
#endif
    if (see >> BUILDING & 1) rides::visit((std::min)(a[0],b[0]),(std::min)(a[2],b[2]),(std::max)(a[0],b[0]),(std::max)(a[2],b[2]),
        (std::min)(a[1],b[1]),(std::max)(a[1],b[1]),[&](const Outline& o) {
            if (walls::pierce(o,a,d,best,n)) take(BUILDING,o.matter,o.index);
        });
    if (see >> BUILDING & 1) pier::ray(a, d, best, n, [&](int matter, int index) { take(BUILDING, matter, index); });
    if (see >> BUILDING & 1) for (const auto& o : w.machinery)
        if (walls::pierce(o, a, d, best, n)) take(BUILDING, o.matter, o.index);
    const bool buried = a[1] > w.buried_low && a[1] < w.buried_high &&
        fabsf(a[0]-w.buried_x)<20500 && fabsf(a[2]-w.buried_z)<20500;
    const int side = w.plan.side;
    const float whole = side * walls::kCell - .5f;
    float t0 = 0, t1 = 1;
    for (int k = 0; k < 3; k += 2) {    // the part over the plan
        if (fabsf(d[k]) < 1e-6f) { if (a[k] < 0 || a[k] > whole) t1 = -1; continue; }
        const float p = -a[k] / d[k], q = (whole - a[k]) / d[k];
        t0 = (std::max)(t0, (std::min)(p, q));
        t1 = (std::min)(t1, (std::max)(p, q));
    }
    // Inside the hall the terrain is far overhead. Intersect the actual tread
    // planes instead, including sloping ones, from either side.
    if (buried && (see >> GROUND & 1) && t0 <= t1) walk(kChunk*kBlock,t0,t1,[&](int i,int j,float t,float e,int) {
        if (t>=best) return false;
        if (i<0 || j<0 || i>=w.side || j>=w.side) return true;
        const size_t c=size_t(i)*w.side+j;
        for (uint32_t k=w.plat_start[c]; k<w.plat_start[c+1]; ++k) {
            const auto& q=w.plat[w.plat_item[k]];
            if (!(q.surface&512)) continue;
            const float x=q.b[0]-q.a[0], z=q.b[2]-q.a[2], l2=x*x+z*z;
            if (l2<1) continue;
            const float slope=(q.b[1]-q.a[1])/l2;
            const float u=a[0]-q.a[0], v=a[2]-q.a[2], rate=d[1]-slope*(x*d[0]+z*d[2]);
            if (fabsf(rate)<1e-5f) continue;
            const float at=(q.a[1]-a[1]+slope*(x*u+z*v))/rate;
            if (at<=0 || at<t || at>e || at>=best) continue;
            const float dx=u+at*d[0], dz=v+at*d[2], along=x*dx+z*dz, across=x*dz-z*dx;
            if (along<0 || along>l2 || across*across>q.half*q.half*l2) continue;
            best=at;
            n[1]=(rate>0 ? -1.f : 1.f)/sqrtf(1+slope*slope*l2);
            n[0]=-slope*x*n[1]; n[2]=-slope*z*n[1];
            take(GROUND,STONE,w.plat_item[k]);
        }
        return true;
    });
    if (t0 <= t1) walk(walls::kCell, t0, t1, [&](int i, int j, float t, float e, int) {
        if (t >= best) return false;
        if (i < 0 || j < 0 || i >= side || j >= side) return true;
        const size_t c = size_t(i) * side + j;
        if ((see >> GROUND & 1) && w.tread.ray(c,a,d,t,e,best,n)) take(GROUND,STONE,-1);
        for (uint32_t k = w.plan.start[c]; k < w.plan.start[c + 1]; ++k) {
            const Piece& p = w.plan.piece[w.plan.item[k]];
            if (w.broken(p)) continue;
            if (!(see >> p.kind & 1)) continue;
            if (p.kind == PROP) {
                if (!(see & kLooseBit) && row_of(w, p.index).kind == LOOSE) continue;
                const int s = w.slot_of[size_t(p.index)];
                if (s >= 0 && w.slot[s].moved) continue;
            }
            Outline o;
            w.plan.read(p, a[0], a[2], o);
            if (o.n == 1 && p.kind == WALL && !(see & SEE_STEMS)) continue;
            if (walls::pierce(o, zero, d, best, n)) take(Kind(p.kind), p.matter, p.index);
        }
        const float lowest = (std::min)(a[1] + d[1] * t, a[1] + d[1] * e);
        if (!buried && (see >> GROUND & 1) && lowest < (std::max)(w.top[c], tide::sea(0,0)>-2560 ? tide::sea(0,0) : -2560.f) + 1) walk(256, t, (std::min)(e, best), soil);
        return true;
    });
    if ((see >> PROP & 1) && (see & kLooseBit)) for (int k : w.used) {
        const Slot& s = w.slot[k];
        if (!s.moved || s.taken) continue;
        const J::Quat back = quat(s.q).Conjugated();
        const float scale = w.thing[s.thing].scale / 4096.f;
        const J::Vec3 from = back * (J::Vec3(a[0] - s.p[0], a[1] - s.p[1], a[2] - s.p[2]) / scale),
            dir = back * (J::Vec3(d[0], d[1], d[2]) / scale);
        const BodyRow& r = row_of(w, s.thing);
        const J::Vec3 mid(r.mid[0], r.mid[1], -r.mid[2]), half(r.half[0], r.half[1], r.half[2]);
        const float u = (std::min)((std::max)((mid - from).Dot(dir) / (std::max)(dir.LengthSq(), 1e-9f), 0.f), best);
        if ((from + dir * u - mid).LengthSq() > half.LengthSq()) continue;
        const float f[3] = {from.GetX(), from.GetY(), from.GetZ()}, v[3] = {dir.GetX(), dir.GetY(), dir.GetZ()};
        for (uint32_t q = r.first; q < r.first + r.parts; ++q) {
            Outline o = w.flat[q];
            const float in[3] = {f[0], f[1], f[2]};
            if (!walls::pierce(o, in, v, best, n)) continue;
            const J::Vec3 m = quat(s.q) * J::Vec3(n[0], n[1], n[2]);
            n[0] = m.GetX(); n[1] = m.GetY(); n[2] = m.GetZ();
            take(PROP, r.matter, s.thing);
        }
    }
    out.t = best;
    for (int k = 0; k < 3; ++k) out.at[k] = a[k] + d[k] * best;
    return out;
}

void impulse(int thing, const float at[3], const float push[3]) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g || thing < 0 || thing >= g->things || !can_move(row_of(*g, thing))) return;
    World& w = *g;
    const Clock clock{w};
    const BodyRow& r = row_of(w, thing);
    const J::Vec3 v(push[0], push[1], push[2]);
    const int k = w.slot_of[size_t(thing)];
    if (r.kind == FIXED && !(k >= 0 && w.slot[k].broken) && v.Length() < r.snap) return;
    if (Slot* s = wake(w, thing)) { set_free(w, *s); shove(w, *s, at, v); ++w.live; }
}

bool shot(int thing, const float at[3], const float way[3], float power) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g || thing < 0 || thing >= g->things || !can_move(row_of(*g, thing))) return false;
    World& w = *g;
    const Clock clock{w};
    const BodyRow& r = row_of(w, thing);
    const int k = w.slot_of[size_t(thing)];
    if (r.mass > 400 || (r.kind == FIXED && !(k >= 0 && w.slot[k].broken))) return false;
    Slot* s = wake(w, thing);
    if (!s) return false;
    // Down at the ground it would only press the thing to it.
    const J::Vec3 v(way[0], (std::max)(way[1], -.2f) * .5f + .12f, way[2]);
    shove(w, *s, at, v * (std::min)(power * (1 + (std::min)(r.mass, 60.f) / 12), r.mass * 9));
    ++w.live;
    return true;
}

void blast(const float at[3], float radius, float power) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g || radius <= 0) return;
    World& w = *g;
    const Clock clock{w};
    int hit[96], n = 0;
    w.plan.look(at[0] - radius, at[2] - radius, at[0] + radius, at[2] + radius, at[1] - radius, at[1] + radius,
        [&](uint32_t i) {
        const Piece& p = w.plan.piece[i];
        if (n < 96 && p.kind == PROP && !p.parts && w.slot_of[size_t(p.index)] < 0
            && can_move(row_of(w, p.index))) hit[n++] = p.index;
    });
    for (int k : w.used) if (n < 96 && w.slot[k].body) hit[n++] = w.slot[k].thing;
    for (int i = 0; i < n; ++i) {
        const BodyRow& r = row_of(w, hit[i]);
        const int k = w.slot_of[size_t(hit[i])];
        float p[3], q[4];
        home(w, hit[i], p, q);
        if (k >= 0) { memcpy(p, w.slot[k].p, sizeof p); memcpy(q, w.slot[k].q, sizeof q); }
        const J::Vec3 mid = J::Vec3(p[0], p[1], p[2]) + quat(q)
            * J::Vec3(r.mid[0], (std::min)(r.mid[1], 500.f), -r.mid[2]);
        const J::Vec3 way = mid - J::Vec3(at[0], at[1], at[2]);
        const float d = way.Length(), fall = 1 - d / radius;
        if (fall <= 0) continue;
        const float area = (r.half[0] + r.half[2]) * 2 * (std::min)(r.half[1], 600.f) * 2 / (kUnits * kUnits);
        const J::Vec3 v = (way / (std::max)(d, 1.f) + J::Vec3(0, .35f, 0)) * (power * area * fall * fall);
        if (r.kind == FIXED && !(k >= 0 && w.slot[k].broken) && v.Length() < r.snap) continue;
        if (v.Length() / r.mass < .3f) continue;
        Slot* s = wake(w, hit[i]);
        if (!s) continue;
        set_free(w, *s);
        const float where[3] = {mid.GetX(), mid.GetY() - (std::min)(r.half[1], 500.f) * .2f, mid.GetZ()};
        shove(w, *s, where, v);
        ++w.live;
    }
}

const Snapshot& moved() {
    if (g_middle.load(std::memory_order_acquire) & kFresh)
        g_front = g_middle.exchange(g_front, std::memory_order_acq_rel) & 3;
    return g_snap[g_front];
}

bool where(int thing, float p[3], float q[4]) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g || thing < 0 || thing >= g->things) return false;
    const int k = g->slot_of[size_t(thing)];
    if (k < 0 || !g->slot[k].moved) { home(*g, thing, p, q); return true; }
    if (g->slot[k].taken) return false;
    memcpy(p, g->slot[k].p, 12); memcpy(q, g->slot[k].q, 16);
    return true;
}
int strays(int* out, int room) {
    const std::lock_guard<std::mutex> hold(g_gate);
    int n = 0;
    if (g) for (const int k : g->used) if (n < room && g->slot[k].moved && !g->slot[k].taken) out[n++] = g->slot[k].thing;
    return n;
}
int salvage(const float at[3], int& type, float p[3]) {
    const std::lock_guard<std::mutex> hold(g_gate);
    int id = -1;
    float best = 2.25f * kUnits;
    if (g) for (const auto& entry : g->salvage) {
        const int i = entry.first, k = g->slot_of[size_t(i)];
        if (k >= 0 && (g->slot[k].taken || g->slot[k].broken)) continue;
        const float* a = k >= 0 && g->slot[k].moved ? g->slot[k].p : g->thing[i].p;
        if (std::fabs(a[1] - at[1]) > kUnits || std::fabs(a[0] - at[0]) > best) continue;
        const float dist = std::hypot(a[0] - at[0], a[2] - at[2]);
        if (dist < best) { best = dist; type = entry.second; id = i; memcpy(p, a, 12); }
    }
    return id;
}
bool take(int thing) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g) return false;
    if (thing < 0 || thing >= g->things || !can_move(row_of(*g, thing))) return false;
    // The spare ones lie under the map's corner, where no ground is loaded: a slot will do, it needs no body.
    if (g->slot_of[size_t(thing)] < 0) {
        if (g->spare.empty()) return false;
        const int k = g->spare.back();
        g->slot[k] = Slot();
        g->slot[k].thing = thing;
        home(*g, thing, g->slot[k].p, g->slot[k].q);
        memcpy(g->slot[k].p0, g->slot[k].p, sizeof g->slot[k].p); memcpy(g->slot[k].q0, g->slot[k].q, sizeof g->slot[k].q);
        g->spare.pop_back();
        g->used.push_back(k);
        g->slot_of[size_t(thing)] = int16_t(k);
    }
    Slot* const s = &g->slot[g->slot_of[size_t(thing)]];
    if (s->taken) return false;
    leave(*g, *s);
    s->moved = s->taken = true;
    s->p[1] = s->p0[1] = -1e6f;
    for (int k = 0; k < 6; ++k) s->box[k] = -1e9f;
    ++g->live;
    return true;
}
void put(int thing, const float p[3], const float q[4]) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g || thing < 0 || thing >= g->things) return;
    const int k = g->slot_of[size_t(thing)];
    if (k < 0) return;
    Slot& s = g->slot[k];
    s.taken = false;
    s.moved = true;
    memcpy(s.p, p, 12); memcpy(s.q, q, 16); memcpy(s.p0, p, 12); memcpy(s.q0, q, 16);
    enter(*g, s);
    ++g->live;
}
void fling(int thing, const float vel[3], float spin) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g || thing < 0 || thing >= g->things) return;
    const int k = g->slot_of[size_t(thing)];
    if (k < 0 || !g->slot[k].body) return;
    Slot& s = g->slot[k];
    J::BodyInterface& bi = g->sys.GetBodyInterfaceNoLock();
    bi.SetLinearAndAngularVelocity(s.body->GetID(), J::Vec3(vel[0], vel[1], vel[2]) * (30.f / kUnits), J::Vec3(0, spin * 30.f, 0));
    s.awake = true;
    ++g->live;
}
void restore(int thing) {
    const std::lock_guard<std::mutex> hold(g_gate);
    if (!g) return;
    if (thing < 0) while (!g->used.empty()) forget(*g, g->used.back());
    else if (thing < g->things && g->slot_of[size_t(thing)] >= 0) forget(*g, g->slot_of[size_t(thing)]);
}
} }
