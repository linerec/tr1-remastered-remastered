// The motorbike's riding model. See bike_sim.h.
#include "bike_sim.h"

#include <algorithm>
#include <cmath>

namespace trmod {
namespace bike {
namespace {

// the outline that meets walls: tyres, bars, the rider's knees, the silencers
struct Probe { float x, z; };
const Probe kProbes[] = {{0, 480}, {-95, 420}, {95, 420}, {-135, 160}, {135, 160}, {-125, -150}, {125, -150},
                         {-95, -420}, {95, -420}, {0, -480}};
constexpr int kCount = sizeof(kProbes) / sizeof(kProbes[0]);

float clamp(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }
float approach(float v, float to, float by) { return v < to ? std::min(to, v + by) : std::max(to, v - by); }
float sign(float v) { return v < 0 ? -1.0f : 1.0f; }
int cell(float v) { return static_cast<int>(std::floor(v / 1024.0f)); }

struct Pose {
    float x, z, yaw;
    void at(const Probe& p, float* wx, float* wz) const {
        const float s = std::sin(yaw), c = std::cos(yaw);
        *wx = x + p.x * c + p.z * s;
        *wz = z - p.x * s + p.z * c;
    }
};

struct Body {
    World& w;
    const Tuning& t;
    const State& s;
    Probe probe(int i) const {
        const float size = t.tyre > 0 ? (s.axle + t.tyre) / 480.f : 1.f;
        return {kProbes[i].x * (t.tyre > 0 && s.axle < 240 ? .83f : 1.f), kProbes[i].z * size};
    }
    float ref[kCount];       // the height each probe rides at
    bool skip[kCount];       // in something already: it may move on (out of it)

    Body(World& w_, const Tuning& t_, const State& s_, const Pose& old) : w(w_), t(t_), s(s_) {
        for (int i = 0; i < kCount; ++i) {
            float x, z;
            old.at(probe(i), &x, &z);
            const float y = s.y() + (s.yf - s.yr) * probe(i).z / (2 * s.axle);
            const Ground g = w.at(x, y, z);
            skip[i] = g.wall || g.floor < y - 2 * t.climb;
            // the higher of the bike and its ground: a wheel still rising onto a step counts from the step
            ref[i] = g.wall ? y : std::min(y, g.floor);
        }
    }
    bool blocked(int i, float x, float z) const {
        const Ground g = w.at(x, ref[i], z);
        if (g.wall) return true;
        if (g.floor < ref[i] - t.climb) return true;                        // a step too high
        if (g.steep && g.floor < ref[i] - 12) return true;                  // up a slope she cannot stand on
        return s.ground() && g.floor > ref[i] + t.drop;                     // over the edge of a cliff
    }
    bool fits(const Pose& p) const {
        for (int i = 0; i < kCount; ++i) {
            float x, z, px, pz;
            p.at(probe(i), &x, &z);
            if ((!skip[i] && blocked(i, x, z)) || w.solid(x, ref[i], z, &px, &pz)) return false;
        }
        return true;
    }
};

// Where TR's wall grid lets the probe go: back over the sector border(s) it crossed into something solid (DoShift).
void shift_out(const Body& b, int i, float ox, float oz, float nx, float nz, float* sx, float* sz) {
    *sx = *sz = 0;
    const int cx = cell(ox), cz = cell(oz), dx = cell(nx), dz = cell(nz);
    const float bx = dx > cx ? (cx + 1) * 1024.0f - 2 : cx * 1024.0f + 2;
    const float bz = dz > cz ? (cz + 1) * 1024.0f - 2 : cz * 1024.0f + 2;
    if (dx == cx && dz == cz) {
        *sx = ox - nx;
        *sz = oz - nz;
    } else if (dz == cz) {
        *sx = bx - nx;
    } else if (dx == cx) {
        *sz = bz - nz;
    } else {
        const bool along_z = b.blocked(i, ox, nz), along_x = b.blocked(i, nx, oz);
        if (along_z) *sz = bz - nz;
        if (along_x) *sx = bx - nx;
        if (!along_z && !along_x) {   // a corner met corner on: the shorter way
            if (std::fabs(bx - nx) < std::fabs(bz - nz)) *sx = bx - nx;
            else *sz = bz - nz;
        }
    }
}

// Its nose against something narrow (a tree, a person, the end of a hedge): with the gas on she shoves it sideways, the
// shorter way or the way she steers, until it can go on past.
void beside(const Body& b, float steer, Pose* p) {
    const float sn = std::sin(p->yaw), cs = std::cos(p->yaw);
    for (float d = 30; d <= 510; d += 40) {
        for (int k = 0; k < 2; ++k) {
            const float way = (steer < 0 ? -1.0f : 1.0f) * (k ? -1 : 1);
            if (k && std::fabs(steer) > 0.3f) break;
            const float out = way * d, now = way * std::min(d, 13.0f);
            const Pose past = {p->x + out * cs + 70 * sn, p->z - out * sn + 70 * cs, p->yaw};
            const Pose next = {p->x + now * cs, p->z - now * sn, p->yaw};
            if (!b.fits(past) || !b.fits(next)) continue;
            *p = next;
            return;
        }
    }
}

void engine(State& s, const Input& in, const Tuning& t, bool held) {
    static const float kTop[] = {0.24f, 0.42f, 0.62f, 0.82f, 1.02f};   // each gear's share of the top speed
    const float v = std::fabs(s.speed) / t.top;
    float want = 1050, load = in.gas;
    if (s.shift > 0) --s.shift;
    if (held) {
        want = 1050 + 5200 * in.gas;                                   // revving on the spot
        s.gear = 0;
    } else if (v > 0.015f || in.gas > 0.02f) {
        const float r = v / kTop[s.gear];
        if (r > 0.93f && s.gear < 4 && s.shift == 0) { ++s.gear; s.shift = 5; }
        else if (s.gear > 0 && v / kTop[s.gear - 1] < 0.72f && s.shift == 0) { --s.gear; s.shift = 3; }
        want = 1300 + 5300 * v / kTop[s.gear];
        if (s.gear == 0) want = std::max(want, 1050 + 2300 * in.gas);  // the clutch slips as it moves off
        if (!s.gr) want += 1500 * in.gas;                              // the rear wheel spins free in the air
        if (s.shift > 2) load *= 0.15f;
    }
    s.rpm += clamp(want - s.rpm, -420, 620);
    if (s.rpm < 1000) s.rpm = 1000;
    s.load += (load - s.load) * 0.45f;
}

// One axle over its ground. limit: how fast it may be lifted.
void axle(float& y, float& vy, bool& on, const Ground& g, const Tuning& t, float speed, float* landed) {
    const float was = y;
    const float f = g.wall ? y : g.floor;
    const float fall = y + vy + t.gravity;
    const float stick = on ? t.stick + (speed < 60 ? 40.0f : 0.0f) : 0.0f;
    if (fall + stick >= f) {
        if (!on && vy > 14) *landed = std::max(*landed, vy);
        if (f < y) {
            // up a slope at once; up a step over a few ticks, as the tyre climbs it
            const float lift = t.tyre > 0 ? t.climb : 34 + speed * 0.8f;
            y = std::max(f, y - lift);
        } else {
            y = f;
        }
        on = true;
        vy = clamp(y - was, -(8 + speed * 0.16f), 60);
    } else {
        on = false;
        vy = std::min(vy + t.gravity, 150.0f);
        y += vy;
    }
}

}  // namespace

float wrap(float a) {
    while (a > kPi) a -= 2 * kPi;
    while (a < -kPi) a += 2 * kPi;
    return a;
}

float State::pitch() const { return std::atan2(yr - yf, 2 * (reach > 0 ? reach : axle)); }

// The contact leaves the bottom of a tyre before its centre reaches a kerb.
// Sweep both ways so walking it backwards and rolling down use the same edge.
Ground wheel(World& w, const State& s, const Tuning& t, bool front) {
    const float sn = std::sin(s.yaw), cs = std::cos(s.yaw);
    const float d = (front ? 1.f : -1.f) * (s.reach > 0 ? s.reach : s.axle);
    const float x = s.x + sn*d, z = s.z + cs*d, y = front ? s.yf : s.yr;
    Ground g = w.at(x, y, z);
    if (g.wall || t.tyre <= 0) return g;
    const float base = g.floor;
    for (float side : {-1.f, 1.f}) {
        const float r = side * t.tyre;
        const auto at = [&](float u) { return w.at(x + sn*r*u, y, z + cs*r*u); };
        const Ground end = at(.99f);
        if (!end.wall && std::fabs(base - end.floor) < 4) continue;
        // Follow the upper envelope even when a step meets a slope. Using
        // only the height at the far edge missed the crest on short treads.
        float last = base;
        for (int i=1; i<=6; ++i) {
            float u = i*.165f;
            const Ground p = i==6 ? end : at(u);
            if (p.wall || base-p.floor>t.climb) break;
            if (last-p.floor>8) {
                float a=u-.165f, b=u;
                for (int j=0; j<3; ++j) {
                    const float mid=.5f*(a+b);
                    const Ground q=at(mid);
                    if (!q.wall && q.floor < .5f*(last+p.floor)) b=mid; else a=mid;
                }
                u=b;
            }
            g.floor = std::min(g.floor, p.floor + t.tyre*(1-std::sqrt(1-u*u)));
            last = p.floor;
        }
    }
    return g;
}

void resettle(State& s, World& w, const Tuning& t) {
    // The street sweep can shorten a step or displace it sideways. Do not
    // apply gravity twice or cancel a hop while correcting its contacts.
    for (int i=0; i<2; ++i) {
        if (!(i ? s.gf : s.gr)) continue;
        const Ground g=wheel(w,s,t,i!=0);
        float& y=i?s.yf:s.yr;
        if (!g.wall && std::fabs(g.floor-y)<=t.climb) y=g.floor;
    }
}

void place(State& s, World& w, float x, float y, float z, float yaw, float axle) {
    s = State();
    s.axle = axle;
    s.x = x;
    s.z = z;
    s.yaw = s.dir = yaw;
    const float dx = std::sin(yaw) * s.axle, dz = std::cos(yaw) * s.axle;
    const Ground f = w.at(x + dx, y, z + dz), r = w.at(x - dx, y, z - dz);
    s.yf = f.wall ? y : f.floor;
    s.yr = r.wall ? y : r.floor;
    s.rpm = 1000;
}

void step(State& s, const Input& raw, World& w, const Tuning& t, float idle_lean) {
    Input in = raw;
    in.gas = clamp(in.gas, 0, 1);
    in.brake = clamp(in.brake, 0, 1);
    in.steer = clamp(in.steer, -1, 1);
    s.crash = s.landed = 0;

    // the bars: a tap is a nudge, letting go straightens quicker than turning in
    const bool more = std::fabs(in.steer) > std::fabs(s.steer) && in.steer * s.steer >= 0;
    s.steer = approach(s.steer, in.steer, more ? 0.15f : 0.26f);

    // engine and brakes work through the rear wheel and both wheels
    const bool held = in.hand && in.gas > 0.1f && std::fabs(s.speed) < 6;
    if (s.ground()) {
        float v = s.speed;
        if (in.brake > 0.05f) {
            if (v > 1) {
                v = std::max(0.0f, v - t.brake * in.brake);
                s.back_wait = 0;
            } else if (++s.back_wait > 5 && in.gas < 0.05f) {          // standing: after a moment she walks it back
                v = std::max(-t.reverse * in.brake, v - 1.4f);
            }
        } else {
            s.back_wait = 0;
        }
        if (in.hand) v = approach(v, 0, t.hand);
        if (s.gr && in.gas > 0.02f && !held && in.brake < 0.5f) {
            if (v < 0) v = std::min(t.accel * in.gas, v + t.brake);    // rolled back: straight into going on
            else if (s.shift <= 2) v += t.accel * in.gas * (1 - std::pow(std::min(v / t.top, 1.0f), 1.7f));
        } else if (in.brake < 0.05f) {
            v = approach(v, 0, t.coast + std::fabs(v) * 0.006f);
        }
        // up and down hill; her foot holds it on a slope when it stands
        const float hill = 3.6f * std::sin(s.pitch());
        if (std::fabs(v) > 1.5f || in.gas > 0.02f || std::fabs(hill) > 1.9f) v -= hill;
        if (v > t.top * 1.12f) v = t.top * 1.12f;
        s.speed = v;
    }

    // turning
    const float a = std::fabs(s.speed);
    float rate = std::min(a / t.circle, t.side / std::max(a, 1.0f)) * s.steer * sign(s.speed);
    if (in.hand && a > 30) rate *= 1.75f;
    if (a < 16 && in.gas > 0.1f && s.ground()) {                        // nose to a wall: she walks it round
        const float walk = 0.055f * s.steer;
        if (std::fabs(walk) > std::fabs(rate)) rate = walk;
    }
    if (!s.ground()) rate = s.turn * 0.97f;
    s.turn += (rate - s.turn) * 0.38f;
    const Pose old = {s.x, s.z, s.yaw};
    s.yaw = wrap(s.yaw + s.turn);
    if (s.ground()) {
        const float slip = wrap(s.yaw - s.dir);
        s.dir = wrap(s.dir + slip * (in.hand && a > 30 ? 0.10f : 0.45f));
        s.speed *= 1 - 0.07f * std::fabs(std::sin(wrap(s.yaw - s.dir)));
        if (a < 3) s.dir = s.yaw;
    }

    // moving, and out of whatever it ran into
    const float flat = std::cos(s.pitch());
    const float gone_x = std::sin(s.dir) * s.speed * flat, gone_z = std::cos(s.dir) * s.speed * flat;
    // In legs shorter than a lamp post is thick with its margin; the first that meets something is the last of the tick.
    const int legs = std::max(1, std::min(24, static_cast<int>(std::ceil(std::fabs(s.speed) / 45.0f))));
    Pose p = {s.x, s.z, s.yaw}, aim = p, from = old;
    bool hit = false, clear = false;
    float front = 0, side = 0;
    for (int leg = 0; leg < legs && !hit; ++leg) {
    if (leg) from = p;
    p.x += gone_x / legs;
    p.z += gone_z / legs;
    aim = p;
    const Body body(w, t, s, from);
    clear = false;
    for (int round = 0; round < 4 && !clear; ++round) {
        clear = true;
        float mx = 0, mz = 0, twist = 0;
        const float sn = std::sin(p.yaw), cs = std::cos(p.yaw);
        for (int i = 0; i < kCount; ++i) {
            float ox, oz, nx, nz, dx = 0, dz = 0;
            from.at(body.probe(i), &ox, &oz);
            p.at(body.probe(i), &nx, &nz);
            if (!body.skip[i] && body.blocked(i, nx, nz)) shift_out(body, i, ox, oz, nx, nz, &dx, &dz);
            float px = 0, pz = 0;
            if (w.solid(nx, body.ref[i], nz, &px, &pz)) {
                dx += px;
                dz += pz;
            }
            if (dx == 0 && dz == 0) continue;
            clear = false;
            if (std::fabs(dx) > std::fabs(mx)) mx = dx;
            if (std::fabs(dz) > std::fabs(mz)) mz = dz;
            const float rx = nx - p.x, rz = nz - p.z;
            twist += (dx * rz - dz * rx) / (rx * rx + rz * rz);        // the push turns the body about its middle
            front += dx * sn + dz * cs;
            side += dx * cs - dz * sn;
        }
        if (clear) break;
        hit = true;
        p.x += mx;
        p.z += mz;
        if (round < 2) p.yaw = wrap(p.yaw + clamp(twist, -0.05f, 0.05f));
    }
    }
    if (hit && !clear) p = from;                                        // wedged: back to where it stood
    const Body body(w, t, s, from);
    if (hit) {
        // What it met pushed it out along its normal. The speed into it is lost; the speed along it stays, and the nose
        // follows. Only a square hit stops the bike.
        float nx = p.x - aim.x, nz = p.z - aim.z;
        const float push = std::sqrt(nx * nx + nz * nz), was = std::fabs(s.speed);
        const float vx = std::sin(s.dir) * s.speed, vz = std::cos(s.dir) * s.speed;
        if (push > 0.5f && was > 0.5f) {
            nx /= push;
            nz /= push;
            const float into = std::max(0.0f, -(vx * nx + vz * nz)), square = into / was;
            const float tx = vx + nx * into, tz = vz + nz * into;       // what is left, along it
            if ((square > 0.78f || !clear) && was > 34) {
                s.crash = was;
                s.crash_side = std::fabs(front) >= std::fabs(side) ? (s.speed >= 0 ? 0 : 1) : (side > 0 ? 2 : 3);
                s.speed *= -0.14f;                                      // and a little back
                s.turn = 0;
            } else {
                const float left = std::sqrt(tx * tx + tz * tz) * (1 - 0.22f * square);
                if (left > 3) {
                    const float along = s.speed >= 0 ? std::atan2(tx, tz) : std::atan2(-tx, -tz);
                    s.dir = along;
                    Pose round = p;
                    round.yaw = wrap(p.yaw + clamp(wrap(along - p.yaw), -0.09f, 0.09f));
                    if (body.fits(round)) p = round;
                }
                s.speed = left * sign(s.speed);
            }
        } else if (!clear) {
            s.speed = 0;
        }
        if (a < 16 && in.gas > 0.1f && s.ground()) beside(body, in.steer, &p);
    }
    s.x = p.x;
    s.z = p.z;
    s.yaw = p.yaw;

    // the axles
    const float v = std::fabs(s.speed);
    Ground f = wheel(w, s, t, true), r = wheel(w, s, t, false);
    if (t.tyre > 0 && s.gf && s.gr && !f.wall && !r.wall) {
        // The distance between hubs stays constant. On the harbour ramps
        // projecting a flat wheelbase would leave the lower tyre in the air.
        for (int i = 0; i < 3; ++i) {
            const float dy = .5f * (f.floor - r.floor);
            const float span = std::max(.62f*s.axle, std::sqrt(std::max(0.f, s.axle*s.axle - dy*dy)));
            const float last = s.reach > 0 ? s.reach : s.axle;
            if (std::fabs(last-span) < 1) break;
            s.reach = .5f*(last+span);
            f = wheel(w, s, t, true); r = wheel(w, s, t, false);
        }
    }
    axle(s.yf, s.vf, s.gf, f, t, v, &s.landed);
    axle(s.yr, s.vr, s.gr, r, t, v, &s.landed);
    const float most = 2 * s.axle * 0.8f;                               // the frame: one end hangs from the other
    if (s.yf - s.yr > most) { s.yf = s.yr + most; s.vf = std::min(s.vf, s.vr + 10); }
    if (s.yr - s.yf > most) { s.yr = s.yf + most; s.vr = std::min(s.vr, s.vf + 10); }

    // leaning into the bend
    float lean = std::atan(s.speed * s.turn / t.lean_g);
    if (std::fabs(s.speed) < 5 && in.gas < 0.05f) lean = idle_lean;
    lean = clamp(lean, -t.lean_max, t.lean_max);
    s.lean += (lean - s.lean) * 0.24f;

    if (s.gf) s.spin_f += s.speed;
    if (!in.hand) s.spin_r += s.gr ? s.speed : s.speed + 40 * in.gas;
    engine(s, in, t, held);
}

Input halt(const State& s) {
    Input in;
    in.brake = s.speed > 1 ? 1.0f : 0.0f;
    in.hand = s.speed < -0.5f;
    return in;
}

bool room_beside(const State& s, World& w, int side, float out, float* y) {
    const float c = std::cos(s.yaw), n = std::sin(s.yaw);
    for (float d = 180; ; d += 110) {
        if (d > out) d = out;
        const float x = s.x + side * d * c, z = s.z - side * d * n;
        const Ground g = w.at(x, s.y(), z);
        float px, pz;
        if (g.wall || g.steep || std::fabs(g.floor - s.y()) > 260 || w.solid(x, s.y(), z, &px, &pz)) return false;
        *y = g.floor;
        if (d >= out) return true;
    }
}

}  // namespace bike
}  // namespace trmod
