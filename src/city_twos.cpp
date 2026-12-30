// See city_twos.h.
#include "city_twos.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>

#include "city_data.h"
#include "city_physics.h"

namespace trmod { namespace city {
namespace {
enum Piece { BODY, FORK, WHEEL_FRONT, WHEEL_REAR, STAND, CRANK, PEDAL_LEFT, PEDAL_RIGHT, SHADE, PIECES };
constexpr uint32_t NONE = 0xFFFFFFFFu;
struct Row {                            // TWOS: x to the left, y up, z ahead; the left ones of a pair
    uint32_t kind, mesh[PIECES];
    float at[PIECES][3], rake, lean, radius, mass, seat[3], grip[3], peg[3], foot[3];
};
static_assert(sizeof(Row) == 212, "TWOS of drive.py");
constexpr float kX0 = kX * 1024.f, kZ0 = kZ * 1024.f, kY0 = 2560.f, kPi = 3.14159265f;

struct Table {
    const void* file = nullptr;
    const Row* row = nullptr;
    int rows = 0;
    const Thing* thing = nullptr;
    size_t things = 0;
    std::vector<uint32_t> two;          // rows of THNG
    std::vector<const char*> name;
    uint32_t first = 0, lid = NONE, box = NONE;
} t;
std::mutex gate;
TwoShown shown;

bool table() {
    size_t n = 0;
    const void* const f = section("TWOS", n);
    if (!f) { t.file = nullptr; return false; }
    if (f == t.file) return true;
    t = {};
    t.row = static_cast<const Row*>(f);
    t.rows = int(n / sizeof(Row));
    size_t bytes = 0;
    t.thing = static_cast<const Thing*>(section("THNG", bytes));
    t.things = bytes / sizeof(Thing);
    const char* s = static_cast<const char*>(section("PNAM", bytes));
    for (size_t at = 0; s && at < bytes; at += strnlen(s + at, bytes - at) + 1) t.name.push_back(s + at);
    if (!t.thing || t.name.empty()) return false;
    for (int k = 0; k < t.rows; ++k) if (t.row[k].kind >= t.name.size()) return false;
    t.first = first_prop();
    for (uint32_t i = 0; i < t.name.size(); ++i) {
        if (!std::strcmp(t.name[i], "cycle_lid")) t.lid = i;
        if (!std::strcmp(t.name[i], "cycle_box")) t.box = i;
    }
    for (uint32_t i = 0; i < t.things; ++i)
        for (int k = 0; k < t.rows; ++k) if (t.thing[i].mesh == t.row[k].kind + t.first) t.two.push_back(i);
    t.file = f;
    return true;
}

struct Q { float x, y, z, w; };
Q mul(Q a, Q b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
Q about(float x, float y, float z, float a) { const float s = std::sin(a / 2); return {x * s, y * s, z * s, std::cos(a / 2)}; }
struct P { float x, y, z; };
P turn(const Q& q, P v) {
    const float tx = 2 * (q.y * v.z - q.z * v.y), ty = 2 * (q.z * v.x - q.x * v.z), tz = 2 * (q.x * v.y - q.y * v.x);
    return {v.x + q.w * tx + q.y * tz - q.z * ty, v.y + q.w * ty + q.z * tx - q.x * tz, v.z + q.w * tz + q.x * ty - q.y * tx};
}
// As city_cars.cpp has it: yaw, nose up, roll to the right; a model looks along its own -z once the renderer has mirrored it.
Q stance(float yaw, float pitch, float roll) {
    return mul(mul(mul(about(0, 1, 0, yaw), about(1, 0, 0, -pitch)), about(0, 0, 1, -roll)), about(0, 1, 0, kPi));
}
P place(const float* p) { return {p[0], p[1], -p[2]}; }        // of the drawing, mirrored
P less(P a, P b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
float mix(float a, float b, float f) { return a + (b - a) * f; }
}

bool two_kind(int kind, TwoKind& out) {
    if (!table() || kind < 0 || kind >= t.rows) return false;
    const Row& r = t.row[kind];
    out = {};
    std::memcpy(out.name, t.name[r.kind], (std::min)(std::strlen(t.name[r.kind]), sizeof out.name - 1));
    const auto turned = [](const float* a, float* b) { b[0] = std::fabs(a[0]); b[1] = -a[1]; b[2] = a[2]; };
    turned(r.seat, out.seat); turned(r.grip, out.grip); turned(r.peg, out.peg); turned(r.foot, out.foot);
    turned(r.at[FORK], out.head); turned(r.at[CRANK], out.crank);
    out.pedals = r.mesh[CRANK] != NONE;
    out.helmet = !out.pedals && t.lid != NONE;
    if (out.pedals) turned(r.at[PEDAL_RIGHT], out.peg);
    out.rake = r.rake; out.lean = r.lean; out.radius = r.radius; out.mass = r.mass;
    out.axle = (r.at[WHEEL_FRONT][2] - r.at[WHEEL_REAR][2]) * .5f;
    return true;
}

bool two_near(float x, float y, float z, float reach, TwoNear& out) {
    out.thing = -1;
    if (!ready() || !cityphys::ready() || z < kZ0 || !table()) return false;
    const float px = x - kX0, py = kY0 - y, pz = z - kZ0;
    float best = reach;
    for (const uint32_t i : t.two) {
        float p[3], q[4];
        if (!cityphys::where(int(i), p, q)) continue;           // somebody has it
        const float dx = px - p[0], dz = pz - p[2];
        if (dx * dx + dz * dz > 1.5e6f || std::fabs(p[1] - py) > 260.f) continue;
        const Q s = {q[0], q[1], q[2], q[3]};
        const P up = turn(s, {0, 1, 0}), ahead = turn(s, {0, 0, -1});
        TwoNear n;
        n.yaw = std::atan2(ahead.x, ahead.z);
        const float cs = std::cos(n.yaw), sn = std::sin(n.yaw);
        n.roll = std::atan2(up.x * cs - up.z * sn, up.y);
        n.lying = std::fabs(n.roll) > .7f;
        if (std::fabs(ahead.y) > .6f) continue;                 // on its nose against a wall
        n.side = dx * cs - dz * sn; n.ahead = dx * sn + dz * cs;
        // Lying, it is as broad as it was high.
        const float body = n.lying ? (n.roll < 0 ? -210.f : 210.f) : 0.f;
        n.away = std::hypot((std::max)(std::fabs(n.side - body) - std::fabs(body), 0.f), (std::max)(std::fabs(n.ahead) - 260.f, 0.f));
        if (n.away >= best) continue;
        best = n.away;
        for (int k = 0; k < t.rows; ++k) if (t.row[k].kind + t.first == t.thing[i].mesh) n.kind = k;
        n.thing = int(i);
        n.x = p[0] + kX0; n.y = kY0 - p[1]; n.z = p[2] + kZ0;
        out = n;
    }
    return out.thing >= 0;
}

void two_show(const TwoShown* it) {
    const std::lock_guard<std::mutex> hold(gate);
    if (it) shown = *it; else shown.thing = -1;
}

void twos_draw(std::vector<Moving>& out, float f) {
    TwoShown d;
    {
        const std::lock_guard<std::mutex> hold(gate);
        d = shown;
    }
    if (d.thing < 0 || !table() || size_t(d.thing) >= t.things) return;
    Moving c;                                                   // with the colour it was given, if any
    if (!thing(unsigned(d.thing), c)) return;
    const Row* r = nullptr;
    for (int k = 0; k < t.rows; ++k) if (t.row[k].kind == c.mesh) r = t.row + k;
    if (!r) return;
    two_draw(out, d, int(r - t.row), c.tint, c.seed, f);
}

void two_draw(std::vector<Moving>& out, const TwoShown& d, int kind, uint32_t tint, uint32_t seed, float f) {
    if (!table() || kind < 0 || kind >= t.rows) return;
    const Row* r = t.row + kind;
    const float yaw = d.yaw0 + std::remainder(d.yaw - d.yaw0, 2 * kPi) * f, pitch = mix(d.pitch0, d.pitch, f);
    const Q body = stance(yaw, pitch, mix(d.roll0, d.roll, f));
    const P at = {mix(d.p0[0], d.p[0], f) - kX0, kY0 - mix(d.p0[1], d.p[1], f), mix(d.p0[2], d.p[2], f) - kZ0};
    const auto model = [&](uint32_t mesh, P p, const Q& q) {
        if (mesh == NONE) return;
        Moving m = {};
        m.p[0] = at.x + p.x * d.scale; m.p[1] = at.y + p.y * d.scale; m.p[2] = at.z + p.z * d.scale;
        m.q[0] = q.x; m.q[1] = q.y; m.q[2] = q.z; m.q[3] = q.w;
        m.mesh = mesh;
        m.tint = tint; m.seed = seed; m.flags = d.flags;
        m.scale = d.scale;
        out.push_back(m);
    };
    const auto add = [&](int piece, P p, const Q& q) { model(r->mesh[piece], p, q); };
    if (d.helmet) {
        const float down = mix(d.foot0, d.foot, f);
        const float angle = mix(d.glance0, d.glance, f)*1.17f;
        const bool big = r->mass > 150;
        P centre{.062f*down, (big ? 1.60f : 1.56f)-.061f*down, big ? .198f+.043f*down : .252f-.020f*down};
        centre.x *= 434; centre.y *= 434; centre.z *= 434;
        model(t.lid, turn(body, centre), mul(body, about(0,1,0,angle)));
    }
    if (d.courier) model(t.box, {0, 0, 0}, body);
    // The bars, and the front wheel in them, turn about the steering head.
    const P head = place(r->at[FORK]), axle = less(place(r->at[WHEEL_FRONT]), head);
    const Q bars = about(0, std::cos(r->rake), std::sin(r->rake), mix(d.steer0, d.steer, f)), fork = mul(body, bars);
    const P hub = turn(bars, axle);
    add(BODY, {0, 0, 0}, body);
    add(FORK, turn(body, head), fork);
    add(WHEEL_FRONT, turn(body, {head.x + hub.x, head.y + hub.y, head.z + hub.z}), mul(fork, about(1, 0, 0, -mix(d.front0, d.front, f))));
    add(WHEEL_REAR, turn(body, place(r->at[WHEEL_REAR])), mul(body, about(1, 0, 0, -mix(d.rear0, d.rear, f))));
    // The stand folds back and up against the frame.
    const float down = std::atan2(r->foot[2] - r->at[STAND][2], r->at[STAND][1] - r->foot[1]);
    const float folded = 1 - mix(d.stand0, d.stand, f);
    const float inward = r->mesh[CRANK] != NONE ? -.43f : 0.f;
    add(STAND, turn(body, place(r->at[STAND])), mul(body, mul(about(0, 1, 0, inward * folded),
                                                              about(1, 0, 0, -(1.48f + down) * folded))));
    if (r->mesh[CRANK] != NONE) {
        const P bb = place(r->at[CRANK]);
        const Q round = about(1, 0, 0, -(d.crank0 + std::remainder(d.crank - d.crank0, 2 * kPi) * f));
        add(CRANK, turn(body, bb), mul(body, round));
        for (const int k : {PEDAL_LEFT, PEDAL_RIGHT}) {         // they stay level
            const P arm = turn(round, less(place(r->at[k]), bb));
            add(k, turn(body, {bb.x + arm.x, bb.y + arm.y, bb.z + arm.z}), body);
        }
    }
    if (d.ground) add(SHADE, {0, 0, 0}, stance(yaw, pitch, 0));
}
} }
