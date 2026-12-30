#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "tide_floats.h" // JOY tide
#include "tide_bay.h" // JOY tide
#include "city_climb.h"
#include "wonders.h" // JOY wonder
#include "city_rides.h"
#include "toys.h" // JOY toys
#include "city_grain.h"
#include "city_physics.h"
#include "country_floor.h"
#ifndef CITY_CLIMB_TEST
#include "city_wild_detail.h"
#endif

#include <algorithm>
#include <atomic> // JOY climb
#include <cmath>
#include <cstring>

namespace trmod { namespace city { namespace climb {
namespace {
constexpr float reach = 870, front = 101, lateral = .4f * 434, vertical = .25f * 434, join = .3f * 434;
Point operator+(Point a, Point b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Point operator-(Point a, Point b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Point operator*(Point p, float k) { return {p.x * k, p.y * k, p.z * k}; }
Point lift(float y) { return {0, y, 0}; }
Point flat(Point p) { return {p.x, 0, p.z}; }
Point right(Point face) { return {face.z, 0, -face.x}; }
float dot(Point a, Point b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float len(Point a) { return std::sqrt(dot(a, a)); }
Point unit(Point a) { return a * (1 / (std::max)(.001f, len(a))); }
float limit(float x, float lo, float hi) { return (std::max)(lo, (std::min)(hi, x)); }
Point along(const Hold& h, float f) { return h.a + (h.b - h.a) * f; }
Point nearest(Point p, const Hold& h, bool horizontal = false) {
    Point v = h.b - h.a;
    if (horizontal) v.y = 0;
    return along(h, limit(dot(p - h.a, v) / (std::max)(.001f, dot(v, v)), 0, 1));
}
bool pole(int k) { return k == Pipe || k == Ladder || k == Rope; }
bool clear(const Space& w, Point a, Point b) { return !w.clear || w.clear(a, b); }
bool fits(const Space& w, Point p, float ht = 762) { return !w.fits || w.fits(p, ht); }
bool same(const Hold& a, const Hold& b) {
    return a.kind == b.kind && len(a.a - b.a) < 2 && len(a.b - b.b) < 2;
}
// Retrofitted walls have their own sorted run. Keep every saved HOLD index
// valid, including those used by ropes and the hook and lamp systems.
Table wall_grips;
const void* wall_base = nullptr;
template<class F> void near_by(const Table& table, Point p, F visit) {
    for (int i = 0; i < table.extra; ++i) visit(table.moving[i], -1);
    const auto run = [&](const Table& source, int offset, int i, int end) {
        Hold h;
        for (; i < end; ++i) if (source.read(i, h)) {
            if ((std::min)(h.a.y,h.b.y) > table.high || (std::max)(h.a.y,h.b.y) < table.low) continue;
            if (table.first && (std::fabs(h.a.x + h.b.x - 2*p.x) > 6656 ||
                std::fabs(h.a.z + h.b.z - 2*p.z) > 6656)) continue;
            visit(h, table.first ? offset + i : -1);
        }
    };
    if (!table.first) { run(table, 0, 0, table.count); return; }
    // The far end may be two blocks from its cell. HCEL is row-major from the SW.
    const int x = int(std::floor(p.x / 4096)), z = int(std::floor(p.z / 4096));
    const int width=table.side>=256 ? 256 : 128; // JOY grid
    for (int j = (std::max)(0, z - 1); j <= (std::min)(width-1, z + 1); ++j) {
        const int a = j * table.side + (std::max)(0, x - 1), b = j * table.side + (std::min)(width, x + 2);
        if (a < b) run(table, 0, int(table.first[a]), int(table.first[b]));
        if (table.rows == wall_base && wall_grips.first && (wall_grips.side>=256)==(width==256)) {
            const int lo = j * wall_grips.side + (std::max)(0, x - 1);
            const int hi = j * wall_grips.side + (std::min)(width, x + 2);
            if (lo < hi) run(wall_grips, table.count, int(wall_grips.first[lo]), int(wall_grips.first[hi]));
        }
    }
}
bool possible(const Space& w, Point from, Point feet, Point at, Point n) {
#ifndef CITY_CLIMB_TEST
    if (wild::gone({at.x,at.y,at.z})) return false;
#endif
    return fits(w, feet) && clear(w, from + lift(400), feet + lift(400)) &&
        clear(w, feet + lift(400), at + n * 8 - lift(8));
}
// Before a vault she stands off the edge as far as whatever sticks out under it wants: a kerb, a plinth, a nosing.
float off_edge(const Space& w, Point from, const Point& at, Point n) {
#ifndef CITY_CLIMB_TEST
    if (wild::gone({at.x,at.y,at.z})) return 0;
#endif
    for (float d : {front, front + 14, front + 30}) {
        const Point feet = at + n * d - lift(at.y - from.y);
        if (possible(w, from, feet, at, n)) return d;
        // A nosing hides the edge from below; her hands come down on it from above.
        if (feet.y + 400 > at.y && fits(w, feet) && clear(w, from + lift(400), feet + lift(400)) &&
            clear(w, feet + lift(400), at + n * 8 + lift(8))) return d;
    }
    return 0;
}
// For a pole the last foot of ladder may stand off the wall. Find the first real landing.
bool landing(const Space& w, const Grip& g, Point& exit, bool high) {
    if (!(g.h.flags & Top) || (g.h.flags & Hands)) return false;
    // A generated moving rim may coincide with an authored fingertip hold.
    if (g.row<0 && g.h.kind==Ledge && w.table.first) {
        bool hands=false;
        near_by(w.table,g.at,[&](const Hold& h,int row) {
            if (row>=0 && h.kind==Ledge && (h.flags&Hands) && len(nearest(g.at,h)-g.at)<24) hands=true;
        });
        if (hands) return false;
    }
    const float ht = high ? 975.f : 762.f;
    if (g.h.kind == Ledge && g.h.room < ht) return false;
    for (float d : {192.f, 128.f, 70.f, 270.f, 350.f}) {
        Point p = g.at - g.n * d;
        if (w.floor && !w.floor(p)) {
            // A pitch rises immediately behind its gutter. Find the
            // actual place for the boots, without looking through a wall.
            Contact roof;
            if (!w.probe || !w.probe(p+lift(390),p-lift(95),roof) || roof.n.y<.58f ||
                roof.at.y-p.y > d*1.25f+180 || !w.floor(roof.at)) continue;
            p = roof.at;
        }
        const Point above = g.at+g.n*front+lift((std::max)(0.f,p.y-g.at.y));
        if (!fits(w, p, ht) || !fits(w, g.at + g.n * front + lift(3), ht) ||
            !clear(w, above + lift(12), p + lift(12))) continue;
        exit = p;
        return true;
    }
    return false;
}
}

bool Table::bind(const void* holds, size_t bytes, const void* cells, size_t size) {
    *this = {};
    if (!holds || !cells || !bytes || size < 16385 * sizeof(uint32_t)) return false;
    const auto* index = static_cast<const uint32_t*>(cells);
    if (index[0]) return false;
    // Some writers leave the 129th column empty. Accept packed rows (44 bytes) too.
    const int width=size>=65537*sizeof(uint32_t) ? 256 : 128;
    for (int pitch : {width, width+1}) {
        const int end = (width-1)*pitch+width;
        if (size < (end + 1) * sizeof(uint32_t)) continue;
        const size_t n = index[end];
        if (!n || (bytes != n * 48 && bytes != n * 44) || n > 0x3ffffff) continue;
        if (!std::is_sorted(index, index + end + 1)) continue;
        // With vacant northern rows both offsets can equal n. Check against
        // a populated middle cell before choosing the shorter pitch.
        if (pitch == width && size >= size_t(width)*(width+1)*sizeof(uint32_t) && index[width*(width+1)-1] == n) {
            const size_t middle = n / 2;
            const int c = int(std::upper_bound(index,index+end+1,uint32_t(middle)) - index) - 1;
            Hold sample;
            std::memcpy(&sample,static_cast<const uint8_t*>(holds)+middle*(bytes/n),sizeof(Hold)-4);
            if (std::fabs(sample.a.x + sample.b.x) < 2e6f && std::fabs(sample.a.z + sample.b.z) < 2e6f) {
                const int x = int((sample.a.x+sample.b.x)/8192), z = int((sample.a.z+sample.b.z)/8192);
                if (z && z * (width+1) + x == c) continue;
            }
        }
        rows = holds; first = index; count = int(n); stride = int(bytes / n); side = pitch;
        return true;
    }
    return false;
}
bool Table::read(int i, Hold& h) const {
    if (i < 0 || i >= count) return false;
    h.pad=0;
    std::memcpy(&h, static_cast<const uint8_t*>(rows) + size_t(i) * stride,
        stride==sizeof(Hold) ? sizeof(Hold) : sizeof(Hold)-4);
    if (h.a.y<-1900 && ((tide::raft(h.a.x,h.a.z) && tide::raft(h.b.x,h.b.z)) ||
        (fabsf(h.a.x-370*1024)<5 && fabsf(h.a.z-40.2f*1024)<150))) {
        const float rise=tide::rise(tide::raft(h.a.x,h.a.z) ? 0 : 3);
        h.a.y+=rise; h.b.y+=rise;
    }
    const float d = dot(h.a, h.a) + dot(h.b, h.b) + h.room * h.room;
    return h.kind <= Rope && d < 5e12f && h.nx * h.nx + h.nz * h.nz <= 1.02f && len(h.b - h.a) > 1;
}
float distance(Point p, const Hold& h) { return len(p - nearest(p, h)); }

bool surface(const Table& table, Point p, float above, float below, Grip& g, bool beams) {
    bool found = false;
    near_by(table, p, [&](const Hold& h, int row) {
        if (h.kind != (beams ? Beam : Awning)) return;
        Point q = nearest(p, h, true), n{h.nx, 0, h.nz};
        if (beams) {
            if (len(flat(p - q)) > h.room * .5f + 82) return;
        } else {
            float depth = dot(q - p, n);
            if (depth < -42 || depth > h.room + 42 || len(flat(p - q) + n * depth) > 50) return;
        }
        if (q.y > p.y + above || q.y < p.y - below || (found && g.at.y >= q.y)) return;
        g = {h, q, n, row}; found = true;
    });
    return found;
}

namespace {
bool is_broken(const Motion& m, int row) {
    return row >= 0 && std::find(m.broken, m.broken + (std::min)(16, m.lost), row) != m.broken + (std::min)(16, m.lost);
}
bool find(const Space& w, const Motion& m, const Tick& t, Sample s, Grip& out, Point& exit) {
    float best = 1e9f;
    const Point hands = s.p + lift(reach);
    near_by(w.table, s.p, [&](const Hold& h, int i) {
        const bool wall = pole(h.kind), free = h.kind == Bar || h.kind == Line;
        if (h.kind == Awning || h.kind == Beam || h.kind == Ladder || (!t.air && free) || (wall && !t.wall_moves)) return;
        if ((m.ignore && same(m.grip.h, h)) || is_broken(m, i)) return;
        Point n = unit({h.nx, 0, h.nz});
        if (h.kind == Line) n = unit(flat(h.a - h.b));
        if (h.kind == Bar) {
            n = unit(right(h.b - h.a));
            if (dot(n, s.face) > 0) n = n * -1;
            // JOY mend: falling alongside a branch, take it from this side.
            // A shallow diagonal must not put the hanging pose across the wood.
            if (h.owner != ~0u && dot(n,s.face) > -.5f && dot(n,s.p-h.a) < -155) n = n * -1;
        }
        if (len(n) < .5f) n = s.face * -1;
        const float aim = -dot(n, s.face);
        if (!free && aim < .4999f) return;
        const float sill = i < 0 && h.kind == Ledge && h.room >= 1e5f ? 110.f : 340.f;
        if (!wall && (hands.y + (t.air ? vertical : 282.f) < (std::min)(h.a.y,h.b.y) ||
            hands.y - (t.air ? vertical : reach - sill) > (std::max)(h.a.y,h.b.y))) return;
        Point q = nearest(hands - n * front, h, !wall);
        if (!t.air && wall) q = nearest(s.p + lift((std::max)(reach,t.hand)), h);
        const float y = q.y - hands.y;
        if (t.air || wall) {
            if (std::fabs(y) > vertical) return;
        } else if (q.y - s.p.y < sill || q.y - s.p.y > 1152) return;
        const float d = dot(s.p - q, n), off = std::fabs(dot(s.p - q, right(n)));
        // JOY mend: a gallery can end a boot short of the first iron.
        const float forward = t.air ? 275.f : 215.f;
        if (off > lateral || d < (free ? -155.f : -8.f) || d > forward) return;
        const float score = off + std::fabs(d - front) + (t.air ? std::fabs(y) : 0) + 60 * (1 - aim);
        if (score >= best) return;
        Point feet = q + n * front - lift(t.air || wall ? t.hand : q.y - s.p.y);
        if (t.air || wall ? !possible(w, t.p, feet, q, n) : off_edge(w, t.p, q, n) <= 0) return;
        Grip g{h, q, n, i};
        if (!t.air && !wall && !landing(w, g, exit, false)) return;
        best = score; out = g;
    });
    return best < 1e9f;
}

// Hold ends are ordered as she sees them. Stop short in a re-entrant corner where
// her shoulder meets the return wall before her fingers reach the end.
bool traverse(Motion& m, const Space& w, int side, float hand) {
    Grip& g = m.grip;
    const bool vertical_ = pole(g.h.kind);
    const Point want = g.at + right(m.face) * (side * 9.f);
    const Point end = vertical_ ? g.at : (side > 0 ? g.h.b : g.h.a);
    const auto try_at = [&](Point at, Point n) {
        return possible(w, m.p, at + n * front - lift(hand), at, n);
    };
    if (!vertical_ && len(end - g.at) > 9) {
        const Point q = nearest(want, g.h);
        if (try_at(q, g.n)) { g.at = q; return true; }
        if (len(end - g.at) > 210) return false;
    }
    Grip next;
    float best = 1e9f;
    near_by(w.table, end, [&](const Hold& h, int i) {
        if (h.kind != Ledge || same(g.h, h) || is_broken(m, i)) return;
        const Point n{h.nx, 0, h.nz};
        if (dot(n, g.n) < -.65f) return;
        Point at = side > 0 ? h.a : h.b;
        if (vertical_) {
            at = nearest(end + right(m.face) * (side * 170.f), h);
            if (dot(at - end, right(m.face)) * side < 30) return;
        }
        const float gap = len(end - at);
        if (gap > (vertical_ ? 300.f : join) || gap >= best) return;
        for (float inset : {4.f, 118.f, 190.f}) {
            const Point q = nearest(at + right(n) * (-side * inset), h);
            if (!try_at(q, n)) continue;
            best = gap; next = {h, q, n, i}; break;
        }
    });
    if (best == 1e9f) return false;
    if (vertical_ || dot(next.n, g.n) < .985f) {
        m.corner = g;
        m.cross = vertical_ ? side : 0;
        m.turning = vertical_ ? 14 : 8;
    }
    g = next; m.move = Hang; m.age = 0; m.face = g.n * -1; m.ring = (g.h.flags & Sound) != 0;
    return true;
}
}

constexpr float push_out = 64, rise_back = 76, rise_up = 99; // JOY climb
#include "city_climb_ladder.inl"
#include "city_climb_wall.inl"
#include "city_climb_stance.inl" // JOY climb
#include "city_climb_body.inl" // JOY climb

void Motion::control(const Space& w, const Tick& t) { // JOY climb
    auto k = t.key;
    if (move != Hang) caught = 0; // JOY over
    if (caught > 0) {
        --caught;
        if (!k.roll && k.up >= 0) k.action = true;
        if (age >= 3 && jump) k.jump = true;
    }
    launch = stand = ring = tug = false; up = side = 0;
    struct PlantOnExit {
        Motion& actor;
        const Space& space;
        ~PlantOnExit() { actor.measure(space); actor.targets(); }
    } plants{*this,w};
    effort.sound = false;
    if (t.hook) { move = Free; turning = grace = 0; return; }
    if (move == Wall) { climb_wall(w,t); return; }
    if (move != Free || !t.air) {
        effort.strength = limit(effort.strength + 1.f/30,0,1);
        effort.spent = false;
    }
    if (ignore) --ignore;
    if (bounce) --bounce;
    if (jump) --jump;
    if (k.jump) jump = 5;
    const auto leave = [&](float v, float dy) {
        launch = true; speed = v; fall = dy; move = Free; angle = tilt = 0;
        ignore = 12; grace = 0; jump = 0; age = turning = 0;
    };
    const auto finish = [&](Point at) {
        stand = true; move = Free; p = at; age = 0; speed = fall = angle = tilt = 0; grace = 0;
    };
    if (move == Free) {
        p = t.p; face = t.face;
        lowering = stepping = walking = false;
        if (take_ladder(*this,w,t) || t.swim) return;
        Grip g;
        if (t.air && t.fall > 0 && surface(w.table, p, 64, t.fall + 7, g, false) && fits(w, {p.x, g.at.y, p.z}) &&
            clear(w, p + lift(20), {p.x, g.at.y + 20, p.z})) {
            if (bounce && same(grip.h,g.h) && !jump) {
                finish({p.x,g.at.y,p.z});
                return;
            }
            grip = g; move = Spring; p.y = g.at.y; speed = t.speed; age = 0; high = jump != 0; grace = 0;
            return;
        }
        if (!t.air) {
            grace = 0;
            if (surface(w.table, p, 24, 24, g, true)) {
                const Point axis = unit(flat(g.h.b - g.h.a));
                const Point delta = flat(p - g.at) - axis * dot(p - g.at,axis);
                const float r = len(delta);
                // Over a broad beam she may walk straight across, as long as there is somewhere to put her foot on the far side.
                const Point beyond = g.at + delta * (r > 0 ? (g.h.room * .5f + 60) / r : 0);
                // JOY mend: the ray sees masonry, but a belt or an open gangway
                // can be the next footfall too. Never centre across that join.
                // JOY try: holding forward and Action through a vault means keep going.
                // Without that deliberate push the rail still catches a drifting boot.
                bool across = t.towards && k.action && !k.slow && std::fabs(dot(t.face,axis)) < .5f;
                if (r > g.h.room * .5f && g.h.room >= .4f * 434 && t.towards && std::fabs(dot(t.face,axis)) < .5f) {
                    across = across || dot(t.face,delta) <= 0 || !clear(w, beyond + lift(20), beyond - lift(520));
#if defined(WITH_RIDES) || defined(TOYS_OFFLINE)
                    if (!across) {
                        float y = -1e9f;
                        toys::floor(beyond.x,beyond.y,beyond.z,false,y);
                        across = y >= beyond.y - 195;
                    }
#endif
                }
                // The first tread off a narrow beam may be an ordinary stair.
                if (!across && w.floor_y && t.towards && r > g.h.room*.5f &&
                    std::fabs(dot(t.face,axis)) < .5f && dot(t.face,delta)>0) {
                    const Point tread = p+t.face*146;
                    across = std::fabs(w.floor_y(tread,100)-p.y)<166;
                }
                if (!across && r > g.h.room * .5f && r > 0 && fits(w, g.at)) {
                    Point next = p + delta * (g.h.room * .45f / r - 1);
                    if (fits(w,next) && clear(w,p + lift(380),next + lift(380))) { p = next; stand = true; }
                }
            }
        }
        bool got = false;
        if (k.action && (t.air || t.towards)) {
            got = find(w, *this, t, {p, face}, g, exit);
            for (int j = 0; !got && j < grace; ++j) got = find(w, *this, t, trail[j], g, exit);
        }
        if (!got) {
            if (!ignore && take_wall(w,t)) return;
            if (t.air) {
                for (int i = 3; i > 0; --i) trail[i] = trail[i - 1];
                trail[0] = {p, face}; grace = (std::min)(grace + 1, 4);
            }
            return;
        }
        grip = g; age = grace = jump = 0; high = slid = false; face = g.n * -1;
        ring = (g.h.flags & Sound) != 0;
        move = pole(g.h.kind) ? Clinging : g.h.kind == Line ? Riding : g.h.kind == Bar ? Swing : Hang;
        if (move == Hang && !t.air) {
            clicks = (std::max)(2, int(std::round((g.at.y - p.y) / 256)));
            const float off = off_edge(w, t.p, g.at, g.n);
            p = g.at + g.n * (off > 0 ? off : front) - lift(g.at.y - p.y);
            move = Vault;
            return;
        }
        p = g.at + g.n * front - lift(t.hand);
        speed = limit(t.speed, 10, 75);
        spin = limit(dot(t.face, face) * t.speed / t.hand, -.09f, .09f);
        angle = tilt = 0;
        progress = len(g.at - g.h.a);
        return;
    }
    ++age;
    Grip& g = grip;
    if (move == Spring) {
        high |= jump != 0;
        if (age >= 4) { bounce = 60; leave(speed, -toys::throw_speed(high ? 3.45f : .84f)); } // JOY toys
        return;
    }
    if (move == Pull || move == Vault) {
        if (age >= 180 && !t.done) { leave(0,1); return; }
        if (t.done) {
            // Where the clip has set her down, if there is ground; the place looked up beforehand lies a step further in.
            const Point here{t.p.x, exit.y, t.p.z};
            const auto good = [&](Point q) { return fits(w, q) && (!w.floor || w.floor(q)); };
            if (dot(g.at - t.p, g.n) > 8 && dot(g.at - t.p, g.n) < 192 && std::fabs(t.p.y - exit.y) < 200 && good(here)) finish(here);
            else if (good(exit)) finish(exit);
            else leave(0, 1);
        }
        return;
    }
    const bool slide = move == Clinging && k.roll && k.action && k.up < 0;
    if (k.action) walking=false;
    const bool drop = (k.modern || (walking && g.h.kind==Ladder)) ? k.roll && !slide : !k.action;
    if (stepping) {
        const float f=lower_phase(*this);
        const float rise=limit(f*1.8f,0,1), across=limit((f-.48f)/.52f,0,1);
        p=descent+lift((exit.y-descent.y)*rise*rise*(3-2*rise))+
            flat(exit-descent)*(across*across*(3-2*across));
        if (f>=1) {
            stepping=false;
            if (fits(w,exit) && w.floor && w.floor(exit)) finish(exit);
            else leave(0,1);
        }
        return;
    }
    if (lowering) {
        if (drop) { lowering=false; leave(0,1); return; }
        // Move over the lip before taking weight on the first rung.
        const float f=lower_phase(*this);
        const float rise=limit(f*6,0,1), over=limit((f-.14f)*3,0,1), down=limit((f-.48f)/.52f,0,1);
        p=descent+flat(exit-descent)*(over*over*(3-2*over));
        p.y+=(sill_y-descent.y)*rise*rise*(3-2*rise)+(exit.y-sill_y)*down*down*(3-2*down);
        if (f<1) return;
        lowering=false; age=0;
    }
    if ((g.h.flags & Loose) && age >= 18) {
        if (g.row >= 0) { broken[lost % 16] = g.row; ++lost; }
        ring = true; leave(0, 1); return;
    }
    if (move == Riding || move == Swing) {
        Point next;
        if (move == Riding) {
            const Point line = g.h.b - g.h.a;
            const float length = len(line);
            speed = limit(speed - 6 * line.y / length - .12f, 18, 96);
            if (drop || k.jump || progress + speed >= length) {
                leave(speed * len(flat(line)) / length, k.jump ? -83.f : -speed * line.y / length); return;
            }
            progress += speed;
            g.at = along(g.h, progress / length);
            tilt = .078f * std::sin(age * .12f);
            next = g.at + g.n * front - lift(t.hand * std::cos(tilt)) - right(face) * (t.hand * std::sin(tilt));
        } else {
            spin = limit(.995f * spin - 6.f / t.hand * std::sin(angle) + k.up * .002f * std::cos(angle), -.115f, .115f);
            if (drop || k.jump) {
                const float v = spin * t.hand * std::cos(angle);
                if (v < 0) face = face * -1;
                leave(std::fabs(v), -spin * t.hand * std::sin(angle)); return;
            }
            angle += spin;
            if (std::fabs(angle) > 1.25f) { angle = limit(angle, -1.25f, 1.25f); spin *= -.65f; }
            next = g.at + face * (t.hand * std::sin(angle) - front * std::cos(angle))
                - lift(t.hand * std::cos(angle) + front * std::sin(angle));
        }
        if (!fits(w, next) || !clear(w, p + lift(380), next + lift(380))) { leave(0, 1); return; }
        p = next;
        return;
    }
    if (drop || (k.jump && age > 3)) {
        const bool back = !drop && k.up <= 0;
        if (back) face = g.n;
        leave(back ? push_out : 0.f, drop ? 1.f : back ? -rise_back : -rise_up); return; // JOY climb
    }
    if (!turning && k.side && traverse(*this, w, k.side, t.hand)) side = k.side;
    if (!turning && age > 3 && ((move == Clinging && k.side) ||
        (move == Hang && ((k.side && !side) || (k.up > 0 && !(g.h.flags & Top))))) &&
        take_wall(w,t)) return;
    if (turning) {
        const int ticks = cross ? 14 : 8;
        const float f = float(ticks + 1 - turning) / ticks;
        const Point n = unit(corner.n * (1 - f) + g.n * f);
        const Point mid = corner.at * (1 - f) + g.at * f;
        Point next = mid + n * front - lift(t.hand);
        // In a recess the two offset faces meet before the corner.
        if (dot(g.at - corner.at, corner.n) > 40 || !fits(w, next))
            next = mid + (corner.n * (1 - f) + g.n * f) * front - lift(t.hand);
        if (!fits(w, next) || !clear(w, p + lift(380), next + lift(380))) {
            g = corner; face = g.n * -1; turning = 0;
            if (cross) move = Clinging;
            p = g.at + g.n * front - lift(t.hand);
            return;
        }
        p = next; face = n * -1; --turning;
        return;
    }
    if (move == Hang && pole(g.h.kind) && k.up < 0) move = Clinging;
    if (move == Clinging) {
        if (g.h.kind == Rope && k.up < 0 && !slid) tug = true;
        slid = k.up < 0;
        const float slip = (g.h.flags & Wet) && k.wet ? .84f : 0.f;
        // JOY mend: hand over hand on a long ladder, ease onto the last two rungs.
        const bool hurry = g.h.kind == Ladder && k.dash && k.up > 0 && !slip &&
            (!(g.h.flags & Top) || g.h.b.y - g.at.y > 300);
        const bool ladder = g.h.kind == Ladder;
        // The alternating contacts already span two rungs per hand. On a
        // long ascent drive that cycle from the rung pitch, not a pipe's
        // fixed speed. Shorten the last reach before the pull over the lip.
        const float topGap=g.h.b.y-g.at.y;
        const float stride=ladder && k.up>0 && !k.slow && !slip ?
            1.f+limit((topGap-100.f)/230.f,0.f,1.f)*
                (limit((column.pitch>0 ? column.pitch : 128.f)/7.5f,13.f,18.f)*59.f/512.f-1.f) : 1.f;
        const float dy = (slide ? -47.f : k.up * (512.f / 59) * (hurry ? 2.12f : stride)) - slip;
        const float hand = ladder && ladder_hand ? ladder_hand : t.hand;
        if (ladder && k.up < 0 && w.floor_y) {
            Point ground = p;
            ground.y = w.floor_y(p,6);
            // Keep descending alongside a gallery if the ladder continues
            // past it. At the bottom, settle onto the actual floor.
            if (p.y-ground.y <= 1-dy && ground.y <= g.h.a.y+hand*.5f && fits(w,ground)) {
                finish(ground); ignore=8; return;
            }
            const float sea_level=tide::sea(p.x,p.z); // JOY tide
            if (ground.y < sea_level-60 && p.y >= sea_level-10 && p.y+dy <= sea_level) { leave(0,1); return; }
        }
        Point dst = ladder ? rung_at(g.h,g.at.y+dy) : nearest(g.at + lift(dy), g.h);
        Point feet = dst + g.n * front - lift(t.hand);
        if (ladder ? ladder_space(w,p,dst,g.n,hand,feet,g.h) :
            fits(w, feet) && clear(w, p + lift(380), feet + lift(380))) {
            speed = dst.y - g.at.y; // JOY mend
            g.at = dst; up = k.up;
            if (ladder) p=feet;
        } else if (k.up < 0) {
            if (ladder && w.floor && w.floor(p)) { finish(p); ignore=8; return; }
            if (ladder && ladder_floor(w,p,g.n,feet)) { finish(feet); ignore=8; return; }
            if (ladder && w.floor_y) { speed=0; return; } // A blocked boot should not drop her.
            leave(0, 1); return;
        }
        if (k.up < 0 && g.at.y <= g.h.a.y + 1) {
            Grip below;
            near_by(w.table,g.at,[&](const Hold& h,int row) {
                if (h.kind != g.h.kind || len(h.b-g.at) > join || h.a.y > g.at.y-130 || is_broken(*this,row)) return;
                if (ladder ? ladder_space(w,p,h.b,g.n,hand,feet,h) :
                    possible(w,p,h.b+g.n*front-lift(t.hand),h.b,g.n)) below = {h,h.b,g.n,row};
            });
            if (below.h.kind == g.h.kind) { g = below; age = 0; }
            else if (ladder && w.floor_y) {
                if (ladder_floor(w,p,g.n,feet)) { finish(feet); ignore=8; }
                else speed=0;
                return;
            }
            else if (!take_wall(w,t)) { leave(0, 1); return; }
            else return;
        }
        if (g.at.y >= g.h.b.y - 1 && k.up > 0 && !(g.h.flags & Top)) {
            // Long pipes are cut into rows. Continue up any matching joint.
            Grip next;
            near_by(w.table,g.at,[&](const Hold& h,int row) {
                if (h.kind != g.h.kind || len(h.a - g.at) > join || h.b.y < g.at.y + 130 || is_broken(*this,row)) return;
                if (ladder ? ladder_space(w,p,h.a,g.n,hand,feet,h) :
                    possible(w,p,h.a + g.n * front - lift(t.hand),h.a,g.n)) next = {h,h.a,g.n,row};
            });
            if (next.h.kind == g.h.kind) { g = next; age = 0; }
            else {
                // JOY mend: a route ladder can end at a later fitted landing.
                // Only turn over a real floor with a clear pull, never a joint.
                if (g.h.kind == Ladder && (g.h.flags & Route) && !(g.h.flags & Hands) && w.floor) {
                    Grip lip = g;
                    lip.h.flags |= Top;
                    if (ladder_exit(w,lip,exit) || landing(w,lip,exit,k.slow)) { move = Pull; high = k.slow; age = 0; return; }
                }
                move = Hang; age = 0;
            }
        }
    }
    if (g.h.kind!=Ladder) p = g.at + g.n * front - lift(t.hand);
    if (k.up > 0 && !side && age > 3 && (move == Hang || g.at.y >= g.h.b.y - 1) &&
        ((g.h.kind==Ladder && ladder_exit(w,g,exit)) || landing(w, g, exit, k.slow))) {
        if (g.h.kind==Ladder && dot(exit-g.at,g.n)>0) {
            stepping=true; descent=p; age=0;
        } else { move = Pull; high = k.slow; age = 0; }
    } else if (move == Hang && k.up > 0 && !side && age > 3 && (g.h.flags & Top)) take_wall(w,t);
}
} } }

#ifndef CITY_CLIMB_TEST
#include "action_key.h"
#include "over.h" // JOY over
#include "city_bench.h" // JOY bench
#include "city_gl.h"
#include "city_people.h"
#include "city_physics.h"
#include "city_sound.h"
#include "feelsound.h" // JOY sound
#include "city_tops.h"
#include "common.h"
#include "keys.h" // JOY mend2
#include "game_tr1.h"
#include "home_daylight.h"
#include "machine_gl.h"
#include "weather.h"
#if __has_include("lara_moves.h")
#include "lara_moves.h"
#endif
#include <cstdio>
#include <cstdlib>

namespace trmod { namespace city { namespace climb {
namespace {
constexpr float x0 = kX * 1024.f, z0 = kZ * 1024.f, y0 = 2560, turn = 65536.f / 6.283185307f;
constexpr uint32_t roll = 0x68;
std::atomic<bool> on{true};
std::atomic<int> lens{0}, bearing{0};
std::atomic<int> arc{-1}, zoom{0};
bool dust = false, running = false, cliff = false;
Motion m;
Now note;
Table mapped;
Hold local[64];
// GetHeight may probe several times within a tick. Keep just the beams
// and canvas in reach of those probes until she has gone a quarter block.
Table decks;
bool ladder_close;
Hold deck[64];
Point centre;
uint8_t* her = nullptr;
Point last, prior;
bool active = false, air = false, jump_was = false, saved = false;
int falling = 0, assist = 0, age = 0, hush = 0, leaning = 0;
float hang = 870;
Remark speak = nullptr;
template<class T> T& field(uint8_t* it, uint32_t off) { return *reinterpret_cast<T*>(it + off); }
int16_t& small(uint8_t* it, uint32_t off) { return field<int16_t>(it, off); }
int16_t& info(uint32_t off) { return small(tr1::lara_info(), off); }
bool in_air(uint8_t* it) { return (field<uint16_t>(it, tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) != 0; }
Point position(uint8_t* it) {
    return {field<int32_t>(it,tr1::ITEM_POS_X) - x0, y0 - field<int32_t>(it,tr1::ITEM_POS_Y), field<int32_t>(it,tr1::ITEM_POS_Z) - z0};
}
void place(uint8_t* it, Point p) {
    field<int32_t>(it,tr1::ITEM_POS_X) = std::lround(p.x + x0);
    field<int32_t>(it,tr1::ITEM_POS_Y) = std::lround(y0 - p.y);
    field<int32_t>(it,tr1::ITEM_POS_Z) = std::lround(p.z + z0);
}
int16_t yaw(Point f) { return int16_t(std::lround(std::atan2(f.x, f.z) * turn)); }
Point direction(int16_t a) { return {std::sin(a / turn),0,std::cos(a / turn)}; }
uint8_t* anim(int number) { return field<uint8_t*>(g_base,tr1::RVA_ANIMS_PTR) + tr1::ANIM_STRIDE * number; }
void pose(uint8_t* it, int number, int offset = 0) {
    auto* rec = anim(number);
    small(it,tr1::ITEM_ANIM) = int16_t(number);
    small(it,tr1::ITEM_FRAME) = int16_t((std::min)(small(rec,tr1::ANIM_FIRST_FRAME) + offset, int(small(rec,tr1::ANIM_FRAME_END))));
    small(it,tr1::ITEM_STATE) = small(it,tr1::ITEM_GOAL) = small(rec,tr1::ANIM_STATE);
}
const int16_t* bounds(uint8_t* it) {
    return reinterpret_cast<int16_t*(__fastcall*)(uint8_t*)>(g_base + 0x553E0)(it);
}
float measured(uint8_t* it) {
    const int16_t a = small(it,tr1::ITEM_ANIM), f = small(it,tr1::ITEM_FRAME);
    small(it,tr1::ITEM_ANIM) = 96;
    small(it,tr1::ITEM_FRAME) = int16_t(small(anim(96),tr1::ANIM_FIRST_FRAME) + 21);
    const int16_t* b = bounds(it);
    const float d = float(-b[2]);
    if (cfg_testing()) log("climb: 96+21 hands %.0f, width %d, fore %d..%d", d, b[1]-b[0], b[4], b[5]);
    small(it,tr1::ITEM_ANIM) = a; small(it,tr1::ITEM_FRAME) = f;
    return limit(d, 600, 1050);
}
void release(uint8_t* it, bool flight, float speed, float fall) {
    pose(it, flight ? tr1::ANIM_FALL_FORWARD : tr1::ANIM_STOP);
    auto& flags = field<uint16_t>(it,tr1::ITEM_FLAGS);
    flags = uint16_t((flags & ~tr1::ITEM_AIRBORNE) | (flight ? tr1::ITEM_AIRBORNE : 0));
    small(it,tr1::ITEM_SPEED) = int16_t(std::lround(speed));
    small(it,tr1::ITEM_FALL_SPEED) = int16_t(std::lround(fall));
    small(it,tr1::ITEM_ROT_X) = small(it,roll) = 0;
    info(tr1::INFO_GUN_STATUS) = 0;
    field<uint16_t>(tr1::lara_info(),tr1::INFO_FLAGS_3C) &= 0x7fff;
}
bool rock_height(Point p,float& h,bool rock = false) {
    const auto& f = country::field();
    if (!country::height(f,p.x+x0,p.z+z0,h)) return false;
    const int i = int(((p.x+x0)/1024-f.x0)*f.sub+.5f);
    const int j = int(((p.z+z0)/1024-f.z0)*f.sub+.5f);
    return !rock || f.kind[size_t(i)*f.nz+j] == country::Rock;
}
bool probe(Point a,Point b,Contact& c) {
    c = {};
    if (cliff) {
        float h = 0;
        if (!rock_height(a,h) || h > a.y || !rock_height(b,h) || h < b.y) return false;
        for (int j = 0; j < 12; ++j) {
            const Point mid = (a+b)*.5f;
            if (!rock_height(mid,h)) return false;
            if (h > mid.y) b = mid; else a = mid;
        }
        float x = 0, z = 0;
        if (!rock_height(a,h,true) || !rock_height(a+Point{12,0,0},x) || !rock_height(a+Point{0,0,12},z)) return false;
        c.at = a; c.n = unit({h-x,12,h-z}); c.matter = cityphys::STONE; c.quality = 1;
        return true;
    }
    const float start[] = {a.x,a.y,a.z}, end[] = {b.x,b.y,b.z};
    const auto r = cityphys::ray(start,end,cityphys::SEE_FIXED);
    if (!r.hit) return false;
    c.at = {r.at[0],r.at[1],r.at[2]};
    c.n = {r.normal[0],r.normal[1],r.normal[2]};
    c.matter = r.matter;
    if (wild::limited()) c.quality = wild::rough({c.at.x,c.at.y,c.at.z}) ? 1.f : 0.f;
    else if (wild::here()) c.quality = hold(c);
    else if (r.kind == cityphys::BUILDING || r.kind == cityphys::WALL) finish_surface(c);
    else c.quality = hold(c);
    if (!wild::here() && !c.quality && (r.kind == cityphys::PROP || r.kind == cityphys::WALL) &&
        c.at.y > cityphys::ground(c.at.x,c.at.y-1200,c.at.z)+1050) c.quality = 1;
    return true;
}
bool visible(Point a, Point b) {
    if (cliff) { Contact c; return !probe(a,b,c); }
    const float from[] = {a.x,a.y,a.z}, to[] = {b.x,b.y,b.z};
    return !cityphys::ray(from,to,cityphys::SEE_FIXED).hit;
}
bool room(Point p, float h) {
    if (cliff) { float y = 0; return rock_height(p,y) && y <= p.y+4; }
    return cityphys::space(p.x,p.y,p.z,h,94);
}
bool support(Point p) {
    if (cliff) { float y = 0; return rock_height(p,y) && std::fabs(p.y-y) < 12; }
    const auto s = cityphys::under(p.x,p.y,p.z,4,12);
#ifdef WITH_RIDES
    if (std::fabs(s.y - p.y) > 24 && toys::carries(p.x,p.y,p.z)) return true; // JOY rope
#endif
    return std::fabs(s.y - p.y) <= 24;
}
Space around(Point p, bool search) {
    Space w{mapped, visible, room, support,probe};
    if (cliff) { w.table = {}; return w; }
    w.floor_y=[](Point q,float rise) { return cityphys::under(q.x,q.y,q.z,rise,12).y; };
    if (search) {
        cityphys::Rim r[64];
        const int n = cityphys::rims(p.x,p.y,p.z,r,64);
        int count = 0;
        for (int i = 0; i < n; ++i) {
            const auto& e = r[i];
            if (mapped.count && wild::here() && e.index >= -1) continue;
#ifdef WITH_RIDES
            if (e.kind == cityphys::BUILDING && toys::edges(e.index)) continue; // JOY rope
#endif
            const unsigned owner = e.kind == cityphys::WALL ? ~0u : unsigned(e.index) | (e.kind == cityphys::PROP ? 0x80000000u : 0u);
            local[count++] = {{e.ax,e.y,e.az},{e.bx,e.y,e.bz},e.nx,e.nz,Ledge,Top,1e5f,owner};
        }
        w.table.moving = local;
        w.table.extra = count;
    }
    if (search && !wild::here()) {
        w.table.extra += rides::holds(p, local+w.table.extra, 64-w.table.extra);
#ifdef WITH_RIDES
        w.table.extra += toys::holds(p,local+w.table.extra,64-w.table.extra); // JOY toys
#endif
        w.table.moving = local;
    }
    return w;
}
void read_table() {
    size_t n = 0, c = 0;
    const void* h = section("HOLD", n);
    fronts(section);
    if (mapped.rows == h) return;
    const void* cells = section("HCEL", c);
    if (mapped.bind(h,n,cells,c)) log("climb: %d grips, %d bytes, %d across", mapped.count, mapped.stride, mapped.side);
}
Keys keys(uint8_t* it) {
    Keys k;
    uint8_t* iface = field<uint8_t*>(g_base,tr1::RVA_IFACE_PTR);
    k.modern = iface && (iface[tr1::IFACE_FLAGS] & 2) && field<int32_t>(iface,tr1::IFACE_SCHEME) != 3;
    const bool pad = iface && field<int32_t>(iface,tr1::IFACE_PAD_SCHEME) == 6;
    const unsigned in = raw_input_flags();
    k.action = (in & (k.modern || pad ? tr1::IN_ACTION_MODERN : tr1::IN_ACTION_CLASSIC)) != 0;
    k.roll = (in & 0x1000) != 0;
    k.jump = (in & tr1::IN_JUMP) && !jump_was;
    jump_was = (in & tr1::IN_JUMP) != 0;
    k.slow = (in & tr1::IN_SLOW) != 0;
    if ((m.move == Wall || (m.move == Clinging && m.grip.h.kind == Ladder)) && dash_mod.on) { // JOY mend
        static const UINT sprint = cfg_vk(L"dash",L"key",L"Shift");
        k.dash = (game_focused() && (GetAsyncKeyState(int(sprint)) & 0x8000) != 0) ||
            trmod::keys::down(trmod::keys::Dash) || trmod::keys::down(trmod::keys::Sprint); // JOY mend2
    }
    k.side = int((in & 0x808) != 0) - int((in & 0x404) != 0);
    k.up = int(in & 1) - int((in & 2) != 0);
    if (k.modern && !k.up && !k.side) {
        const int x = raw_input_axis(0), y = raw_input_axis(1);
        if (std::abs(x) > std::abs(y)) k.side = (x > 72) - (x < -72);
        else k.up = (y > 72) - (y < -72);
    }
    if (m.held() && k.modern) {
        // Match wall_relative_input, but on a wall up is up from wherever one looks at her: only left and right change over
        // when the lens is on the wall's side of her.
        const int off = small(it,tr1::ITEM_ROT_Y) - small(g_base,tr1::RVA_MOVE_REF_YAW);
        if (lens.load() == 1) { if (std::abs(int(int16_t(off))) > 0x4000) k.side = -k.side; }
        else for (int j = uint16_t(off + 8191) >> 14; j > 0; --j) { const int s = k.side; k.side = -k.up; k.up = s; }
    }
    if (m.held() && (m.grip.h.flags & Wet)) {
        const auto water = weather::effective(daylight::clock_ticks().load());
        k.wet = water.rate > .05f || water.wet > .25f;
    }
    return k;
}
bool eligible(uint8_t* it) {
    return it && enabled() && installed() && field<uint8_t*>(g_base,tr1::RVA_ANIMS_PTR) &&
        zone(field<int32_t>(g_base,tr1::RVA_LEVEL_NUMBER),small(it,tr1::ITEM_ROOM),coast(it)) &&
        small(it,tr1::ITEM_HITPOINTS) > 0 && (info(tr1::INFO_WATER_STATUS) == 0 ||
            (info(tr1::INFO_WATER_STATUS) == 2 && (small(it,tr1::ITEM_ROOM) == 253 || small(it,tr1::ITEM_ROOM) == 179) && !wild::here()));
}
void reset() {
    arc = -1; zoom = 0; cliff = false; leaning = 0;
    wall_base = nullptr; wall_grips = {};
    her = nullptr; m = {}; note = {}; mapped = {}; decks = {}; lens = 0; active = jump_was = false; assist = 0;
}
void soften(uint8_t* it) {
    if (falling < 65) return;
    const Point p = prior + direction(small(g_base,tr1::RVA_MOVE_ANGLE)) * float(small(it,tr1::ITEM_SPEED));
    const auto u = cityphys::under(p.x,p.y,p.z,0,38);
    const bool soft = u.matter == cityphys::LEAVES || u.matter == cityphys::CLOTH ||
        (u.matter == cityphys::WATER && p.y < tide::sea(p.x,p.z) + falling + 96);
    Grip g;
    const bool wet=(wild::here() && wild::wet({p.x,p.y-falling-96,p.z}) && wild::wet({p.x,u.y,p.z})) ||
                   (soft && u.matter==cityphys::WATER);
    if (wet || (falling<=154 && ((soft && p.y-u.y<falling+100) ||
        surface(decks,p,0,falling+96.f,g,false)))) small(it,tr1::ITEM_FALL_SPEED) = 58;
}
#if __has_include("lara_moves.h")
#include "city_climb_pose.inl" // JOY climb
// The motion layer can refine the contacts without changing the engine's
// collision state. Keep the authored vault, pull-up and handstand intact.
void contacts() {
    if (!m.held() || m.move == Pull || m.move == Vault || m.move == Spring) return;
    moves::Want w;
    const Grip& g = m.grip;
    const Point n = m.face * -1;
    const auto world = [](float* out, Point p) { out[0] = p.x + x0; out[1] = y0 - p.y; out[2] = p.z + z0; };
    if (m.lowering || m.stepping) {
        w.move=moves::Mantle; w.phase=m.lowering ? 1-lower_phase(m) : lower_phase(m);
        w.yaw=std::atan2(m.face.x,m.face.z);
        world(w.body,m.p+lift(390));
        moves::want(w);
        return;
    }
    w.move = m.side ? moves::LedgeMove : moves::LedgeIdle;
    const Effort& e = m.effort;
    if (m.move == Wall) {
        w.move = e.round ? (e.round < 0 ? moves::TurnIn : moves::TurnOut) :
            e.edge ? moves::OverEave : e.lunge ? moves::WallLunge :
            e.slide || e.spent ? moves::WallSlip : e.easing ? moves::WallRest :
            m.age < 3 ? moves::Catch : m.speed > 0 ? moves::WallMove : moves::WallIdle;
        if (e.round) w.phase = 1-std::abs(e.round)*.1f;
        else if (e.lunge) w.phase = 1-float(e.lunge)/flight_ticks;
        else if (w.move == moves::WallMove) w.phase = (float(1-(e.beat&1))+e.progress)*.5f;
        w.stride = w.move == moves::WallMove || w.move == moves::WallRest || w.move == moves::WallIdle;
        w.guided = uint8_t(e.plants.moving);
    } else if (m.turning) {
        const int ticks = m.cross ? 14 : 8;
        w.move = m.cross ? moves::WallMove : dot(g.at-m.corner.at,m.corner.n) > 40 ? moves::TurnIn : moves::TurnOut;
        w.phase = 1 - float(m.turning)/ticks;
    } else if (m.move == Clinging) {
        w.move = m.up ? moves::WallMove : moves::WallIdle;
        if (m.up > 0 && m.speed > 10) w.speed = 1.75f; // JOY mend
    } else if (m.move == Riding) {
        w.move = moves::SlideLine;
        if (m.age < 16 && moves::available(moves::CableStart)) { w.move = moves::CableStart; w.phase = .45f+.034f*m.age; } // JOY pause: her weight comes onto the wire
    }
    else if (m.move == Swing) { w.move = moves::RopeSwing; w.phase = .5f + .4f*m.angle; }
    else if (m.age < 4) w.move = moves::Catch;
    w.grip = m.move == Wall ? moves::Seam : g.h.kind == Pipe ? moves::Thick : g.h.kind == Rope ? moves::Pole :
        g.h.kind == Ladder || g.h.kind == Bar ? moves::Rung : g.h.kind == Line ? moves::Own : moves::Edge;
    w.dir[0] = float(m.cross && m.turning ? m.cross : m.side); w.dir[1] = float(m.up);
    w.normal[0] = n.x; w.normal[2] = n.z;
    w.yaw = std::atan2(m.face.x,m.face.z); w.pitch = m.angle; w.roll = m.tilt;
    w.tired = 1-e.strength;
    if (m.move == Wall) {
        w.pitch = e.lean;
        w.normal[1] = std::sin(e.lean);
        w.normal[0] *= std::cos(e.lean); w.normal[2] *= std::cos(e.lean);
    }
    world(w.body,e.plants.hips);
    for (int j = 0; j < 2; ++j) {
        world(w.hand[j],e.plants.point[j]);
        world(w.foot[j],e.plants.point[j+2]);
    }
    w.held = uint8_t(e.plants.fixed|e.plants.support);
    if (m.move == Clinging || m.move == Hang || m.move == Swing) w.guided = uint8_t(e.plants.moving);
    w.tread = m.move == Clinging && g.h.kind == Ladder;
    dress(m,w,world); // JOY climb
    moves::want(w);
}
#endif
// The engine's own vaults rise by whole clicks. Over a lower edge she would end in the air above it, and fall: what is too much
// is taken off while her feet leave the ground, frames 0 to 8 of the clip for two clicks, 8 to 18 of that for three.
float over = 0;
void settle(uint8_t* it) {
    if (over <= 0) return;
    const auto part = [](int n) {
        const float k = limit(m.clicks == 2 ? n / 8.f : (n - 8) / 10.f, 0, 1);
        return k * k * (3 - 2 * k);
    };
    field<int32_t>(it,tr1::ITEM_POS_Y) += int(std::lround(over * part(m.age))) - int(std::lround(over * part(m.age - 1)));
}
void show(uint8_t* it, Move was) {
    if (!m.held() && !m.launch && !m.stand) return;
    if (m.stand && was == Free && !in_air(it)) { place(it,m.p); return; }
    const bool start = was != m.move;
    auto& state = small(it,tr1::ITEM_STATE);
    auto& goal = small(it,tr1::ITEM_GOAL);
    auto& rot = small(it,tr1::ITEM_ROT_Y);
    rot = small(g_base,tr1::RVA_MOVE_ANGLE) = yaw(m.face);
    if (m.launch || m.stand) {
        place(it,m.p); release(it,m.launch,m.speed,m.fall);
        if (m.launch && m.fall < 0 && was != Spring) assist = 30;
        return;
    }
    if (m.move == Vault || m.move == Pull) {
        // The original root and the animation commands carry her across the lip.
        if (!start) {
            // A vault that has become an up-jump is a flight: without this no floor of the town would hold her.
            if (m.move == Vault && (in_air(it) || state == tr1::ST_UP_JUMP)) { m.move = Free; assist = 24; }
            if (m.move == Vault) settle(it);
            return;
        }
        place(it,m.p);
        over = 0;
        if (m.move == Vault) {
            const float much = m.clicks * 256.f - (m.grip.at.y - m.p.y);
            if (m.clicks < 4 && much > 24) over = much;
            if (vault(it,m.clicks)) {
                // At four clicks the vault routine itself requests an up-jump.
                // Leave the sector controls in charge of that take-off.
                if (m.clicks == 4 && (state == tr1::ST_STOP || state == tr1::ST_UP_JUMP ||
                    state == tr1::ST_COMPRESS || in_air(it))) { m.move = Free; assist = 24; }
                return;
            }
            // A declined high vault can still be reached by jumping straight up.
            if (m.clicks < 4) { m.move = Free; return; }
            release(it,true,0,-56); m.move = Free; assist = 14;
            return;
        }
        pose(it,96,21); goal = m.high ? 54 : tr1::ST_HANG_UP;
        return;
    }
    field<uint16_t>(it,tr1::ITEM_FLAGS) &= uint16_t(~tr1::ITEM_AIRBORNE);
    small(it,tr1::ITEM_SPEED) = small(it,tr1::ITEM_FALL_SPEED) = 0;
    info(tr1::INFO_GUN_STATUS) = 1;
    std::memset(tr1::lara_info() + 0x100,0,12);
    small(it,tr1::ITEM_ROT_X) = int16_t(std::lround(m.angle * turn));
    small(it,roll) = int16_t(std::lround(m.tilt * turn));
    Point foot = m.p;
    if (m.move == Spring) {
        if (start) pose(it,tr1::ANIM_STOP);
        // The normal jump compression, held for the give of the cloth.
        goal = tr1::ST_COMPRESS;
    } else if (m.move == Wall) {
        if (start || state != 10) pose(it,96,21);
        goal = 10;
    } else if (m.turning && m.cross && animations() >= 0) {
        const int a = animations() + (m.cross > 0 ? 10 : 11);
        if (small(it,tr1::ITEM_ANIM) != a) pose(it,a);
        goal = 59;
    } else if (m.move == Clinging) {
        const int base = animations();
        if (base < 0) { release(it,true,0,1); m.move = Free; return; }
        const int a = base + (m.up > 0 ? 1 : m.up < 0 ? 8 : 4);
        const bool easing = !m.up && (state == 60 || state == 64 || state == 62);
        if (start || (!easing && small(it,tr1::ITEM_ANIM) != a)) pose(it,a);
        goal = easing ? 59 : state;
        // TR3 moves the model within the frame by two clicks before moving
        // the item. Subtract the pose's rise so we don't climb them twice.
        const int playing = small(it,tr1::ITEM_ANIM);
        if (playing == base + 1 || playing == base + 8) {
            const int f = small(it,tr1::ITEM_FRAME) - small(anim(playing),tr1::ANIM_FIRST_FRAME);
            const float origin = foot.y - (playing == base + 1 ? f : -f) * (512.f / 59);
            if (room({foot.x,origin,foot.z},762)) foot.y = origin;
        }
    } else {
        if (start || (state != 10 && state != 30 && state != 31)) pose(it,96,21);
        goal = int16_t(m.side < 0 ? 30 : m.side > 0 ? 31 : 10);
        if (m.move == Hang && !m.turning) {
            // LaraHangTest uses the top of this frame, even during the shimmy.
            const float y = m.grip.at.y + bounds(it)[2];
            if (std::fabs(y - foot.y) < 180 && room({foot.x,y,foot.z},762)) foot.y = y;
        }
    }
    place(it,foot);
}
}

Now now() { return note; }
bool near_ladder(Point p) {
    if(!mapped.first) return false;
    bool found=false;
    near_by(mapped,p,[&](const Hold& h,int) {
        if(h.kind!=Ladder) return;
        const Point at=nearest(p,h);
        if(std::hypot(p.x-at.x,p.z-at.z)<4*434 && std::abs(p.y-at.y)<3*434) found=true;
    });
    return found;
}
bool enabled() { return on.load(); }
void enable(bool yes) { on = yes; }
bool owns(uint8_t* it) {
#ifdef WITH_RIDES
    if (toys::busy() && it==tr1::lara_item()) return true; // JOY toys
#endif
    return (active && it == her && m.held()) || city::over::owns(it) || city::bench::owns(it); // JOY over, bench
}
bool busy() { return (active && m.held()) || city::over::busy() || city::bench::busy(); } // JOY over, bench
void dry_land(uint8_t* it) {
    if (owns(it)) release(it,false,0,0);
    city::over::reset(); // JOY over
    reset();
}
int work() {
    if (!busy() || m.grip.h.owner == ~0u || m.grip.h.owner < 0xffff0000u) return -1;
    return int(m.grip.h.owner);
}
void carry(Point from, Point to, float turn_) {
    if (!active) return;
    const float c = cosf(turn_), s = sinf(turn_);
    const auto vec = [&](Point p) { return Point{c*p.x+s*p.z,p.y,c*p.z-s*p.x}; };
    const auto shift = [&](Point p) { return to+vec(p-from); };
    last = shift(last); prior = shift(prior); decks = {};
    m.grace = 0;
    if (!m.held()) return;
    m.p = shift(m.p); m.face = vec(m.face); m.exit = shift(m.exit);
    for (Grip* g : {&m.grip,&m.corner}) {
        g->at = shift(g->at); g->n = vec(g->n);
        g->h.a = shift(g->h.a); g->h.b = shift(g->h.b);
        Point n = vec({g->h.nx,0,g->h.nz});
        g->h.nx = n.x; g->h.nz = n.z;
    }
}
void chalk(bool have) { dust = have; }
bool coast(uint8_t* it) {
    if (!it || !enabled() || field<int32_t>(g_base,tr1::RVA_LEVEL_NUMBER) != 0) return false;
    const int number = small(it,tr1::ITEM_ROOM);
    if (number == 253 || !country::field().has(number)) return false;
    float h = 0;
    const Point p = position(it);
    if (cliff && owns(it)) return rock_height(p,h);
    const Point towards = direction(small(it,tr1::ITEM_ROT_Y));
    return rock_height(p,h,true) || rock_height(p+towards*256,h,true) || rock_height(p+towards*480,h,true);
}
float projection() {
    const int widen = zoom.load();
    return widen ? .6293f/std::tan(std::atan(.6293f)+widen*.000698132f) : 1.f;
}
void overlay(int width,int height) {
    const int left = arc.load();
    if (left < 0 || !machgl::ready()) return;
    static std::vector<machgl::Sprite> list(1);
    static unsigned generation = 0;
    static int previous = -1;
    auto& sprite = list.front();
    if (generation != grain::map.generation) { generation = grain::map.generation; sprite.picture = -1; }
    if (left != previous || sprite.picture < 0) {
        uint32_t rgba[32*96] = {};
        for (int y = 0; y < 96; ++y) for (int x = 0; x < 32; ++x) {
            const float r = std::hypot(x+44.f,y-47.5f);
            const float d = std::fabs(r-68);
            if (d >= 2.8f || y < 3 || y > 92) continue;
            const bool lit = y >= 93-left;
            const uint32_t rgb = lit ? (left < 24 ? 0x5488ffu : 0xbde9ffu) : 0x252017u;
            const float alpha = limit(2.8f-d,0,1)*110+limit(1.7f-d,0,1)*120;
            rgba[y*32+x] = (uint32_t(alpha)<<24) | (d < 1.6f ? rgb : 0x13100eu);
        }
        if (sprite.picture < 0) sprite.picture = machgl::picture(32,96,rgba,false);
        else machgl::repaint(sprite.picture,rgba);
        previous = left;
    }
    sprite.h = limit(.105f*height,64,164); sprite.w = sprite.h/3;
    sprite.x = width*.5f+sprite.h*1.15f; sprite.y = height*.48f-sprite.h*.5f;
    if (sprite.picture >= 0) machgl::overlay(list,width,height);
}
void before(uint8_t* it, bool allowed) {
    const auto& link = hook::wall_link();
    if (link.attached && link.attached()) {
        active = false; m.move = Free; m.load = {}; lens = zoom = 0; arc = -1; // JOY climb
        return;
    }
    if (!allowed || !eligible(it) || (it == her && len(position(it) - last) > 700)) {
        if (owns(it) && it && field<int32_t>(g_base,tr1::RVA_LEVEL_NUMBER) == 0 &&
            small(it,tr1::ITEM_HITPOINTS) > 0 && !info(tr1::INFO_WATER_STATUS) &&
            (small(it,tr1::ITEM_ROOM) == 253 || cliff) && info(tr1::INFO_GUN_STATUS) == 1) release(it,true,0,1);
        if (her) reset();
        return;
    }
    if (it != her) {
        reset(); her = it; hang = measured(it); last = position(it);
        read_table();
    }
    active = true; saved = false;
    cliff = small(it,tr1::ITEM_ROOM) != 253;
    running = small(it,tr1::ITEM_STATE) == tr1::ST_RUN || small(it,tr1::ITEM_SPEED) >= 34;
    prior = position(it); air = in_air(it); falling = air ? small(it,tr1::ITEM_FALL_SPEED) : 0;
    wild::limits(mapped.low,mapped.high);
    if (mapped.count && (!decks.rows || len(flat(prior - centre)) > 256)) {
        centre = prior;
        decks = {deck,nullptr,0}; ladder_close = false;
        near_by(mapped,prior,[&](const Hold& h,int) {
            if (h.kind == Ladder) ladder_close = true;
            if (h.kind != Beam && h.kind != Awning) return;
            if (len(flat(nearest(prior,h,true) - prior)) > 1220 + h.room) return;
            if (decks.count < 64) deck[decks.count++] = h;
            else decks = mapped;
        });
    }
    if (air && !cliff) soften(it);
}
// Last chance between AnimateLara and the engine's landing damage. Do not
// consume an extra tick of history on a miss. Normal catches follow slide().
bool last_chance(uint8_t* it) {
    if (!active || it != her || !air || falling < 65 || info(tr1::INFO_GUN_STATUS) || !in_air(it)) return false;
    Tick t;
    t.p = position(it); t.face = direction(small(it,tr1::ITEM_ROT_Y)); t.air = true;
    t.fall = float(small(it,tr1::ITEM_FALL_SPEED)); t.speed = float(small(it,tr1::ITEM_SPEED));
    t.hand = hang; t.wall_moves = animations() >= 0;
    const bool pressed = jump_was;
    t.key = keys(it); jump_was = pressed;
    if (!t.key.action && !mapped.count) return false;
    Motion attempt = m;
    attempt.step(around(t.p,t.key.action),t);
    if (!attempt.held() || !visible(prior + lift(380),attempt.p + lift(380))) return false;
    m = attempt;
    saved = true;
    show(it,Free);
    return true;
}
void floor(float x, float y, float z, bool flying, float& best) {
    if (!active || !decks.count || m.held() || (flying && falling < 0)) return;
    Grip g;
    if (surface(decks,{x,y,z},flying ? 120.f : 75.f,320,g,true)) best = (std::max)(best,g.at.y);
    if (!flying && surface(decks,{x,y,z},50,90,g,false)) best = (std::max)(best,g.at.y);
}
void after(uint8_t* it, bool allowed) {
    if (city::over::after(it,active && allowed && it == her ? &m : nullptr)) { // JOY over
        if (active && it == her) {
            last = position(it); m.grace = 0; jump_was = (raw_input_flags() & tr1::IN_JUMP) != 0;
            if (m.move == Hang) {
                if (body_enabled()) { // JOY climb: the run up to a lip hands over here
                    m.load = {};
                    soles(m,around(m.p,false));
                    absorb(m,Tick{},len(m.p-prior));
                    m.fit(around(m.p,false)); // JOY climb
                }
                show(it,Free); contacts();
            }
        }
        return;
    }
    if (!active || !allowed || it != her || !eligible(it)) {
        if (her) reset();
        return;
    }
    const int state = small(it,tr1::ITEM_STATE);
    const Move was = m.move;
    if (m.held()) rides::follow(m.grip,m.p);
#ifdef WITH_RIDES
    if (m.held()) {
        const Point old = m.grip.at;
        toys::follow(m.grip,m.p); // JOY toys
        const Point gone = m.grip.at - old; // JOY rope
        m.exit = m.exit + gone;
        if ((m.move == Pull || m.move == Vault) && len(gone) > .5f) {      // the clip moves her, and what she climbs onto goes on
            field<int>(it,tr1::ITEM_POS_X) += int(std::lround(gone.x));
            field<int>(it,tr1::ITEM_POS_Y) -= int(std::lround(gone.y));
            field<int>(it,tr1::ITEM_POS_Z) += int(std::lround(gone.z));
        }
    }
#endif
    if (m.move==Hang) wild::weight({m.grip.at.x,m.grip.at.y,m.grip.at.z});
    if (m.held() && m.grip.h.kind==Ledge && wild::gone({m.grip.at.x,m.grip.at.y,m.grip.at.z})) {
        release(it,true,0,1);
        reset();
        return;
    }
    Tick t;
    t.p = position(it); t.air = in_air(it); t.face = direction(small(it,tr1::ITEM_ROT_Y));
    t.fall = float(small(it,tr1::ITEM_FALL_SPEED)); t.speed = float(small(it,tr1::ITEM_SPEED));
    t.hand = hang; t.wall_moves = animations() >= 0; t.key = keys(it);
    t.swim = info(tr1::INFO_WATER_STATUS)==2;
#ifdef WITH_RIDES
    if (m.move==Clinging && m.grip.h.kind==Ladder) { // JOY wonder
        if (int across=wonders::board(m.p.x,m.p.y,m.p.z,t.key.side)) {
            place(it,last=m.p);
            if (across==2) { release(it,false,0,0); reset(); }
            return;
        }
    }
#endif
    auto& link = hook::wall_link();
    t.hook = link.attached && link.attached();
    t.from_rope = link.returning;
    link.returning = false;
    t.chalk = dust || (link.chalk && link.chalk());
    t.done = state == tr1::ST_STOP && m.age > 1;
    t.towards = !assist && (state == tr1::ST_RUN || state == tr1::ST_WALK || state == tr1::ST_STOP) &&
        t.key.up > 0 && !t.key.jump && actkey::holder().who == actkey::Nobody && !tops::on_something();
    if (assist > 0) {
        --assist;
        if (t.air && !t.key.roll && t.key.modern) t.key.action = true;
        else if (t.key.roll || (!t.air && air)) assist = 0;
    }
    // At a wall already there is no run-up: pushing against it with the hand out is meant for it, after a moment.
    leaning = t.towards && t.key.action && !t.key.slow && !m.held() ? leaning + 1 : 0;
    t.run = t.towards && !t.key.slow && (running || state == tr1::ST_RUN || leaning >= 6);
    const bool free = t.from_rope || (!info(tr1::INFO_GUN_STATUS) && (t.swim || t.air || t.towards || state <= tr1::ST_STOP));
    if (m.held() || free) {
        const bool search = m.held() ? t.key.side != 0 || (m.move == Wall && t.key.up > 0) :
            t.key.action && (t.air || t.towards);
        Space w = around(t.p, search || (body_enabled() && m.held() && t.key.up && // JOY climb
            (m.move == Hang || m.move == Clinging)));
        if (!search && !m.held() && !t.air && !ladder_close) w.table = decks;
        if (!saved) m.step(w,t);
        if (t.swim && m.move==Clinging && m.grip.h.kind==Ladder) info(tr1::INFO_WATER_STATUS)=0;
        const bool contact=m.effort.sound || m.ring || (was==Free && m.held()); // JOY sound
        if (!feelsound::climb(m,saved?Free:was,m.effort.matter,saved || contact) && contact) { // JOY sound
            const Point q = m.grip.at;
            const float at[] = {q.x,q.y,q.z};
            const int material = m.ring ? int(cityphys::STEEL) : m.move == Wall || was == Wall ?
                m.effort.matter : m.grip.h.kind == Awning ? int(cityphys::CLOTH) : int(cityphys::STONE);
            const float impulse = m.effort.slide ? 275.f : m.launch || m.effort.lunge ? 430.f :
                m.move == Wall && m.age > 0 ? 145.f : 380.f;
            citysound::hit(at,uint8_t(material),impulse,50,m.launch && m.ring);
        }
        if (m.tug) { ++note.pulls; note.rope = m.grip.row; }
        if (!saved) show(it,was);
#if __has_include("lara_moves.h")
        contacts();
#endif
    } else m.grace = 0;

    const Point p = position(it);
    note.slipping = m.move == Wall && (m.effort.slide > 0 || m.effort.spent);
    note.strength = m.effort.strength;
    arc = m.move == Wall && note.strength < 1.f/3 && !m.effort.easing ? int(note.strength*270) : -1;
    const int faster = m.move == Wall || m.move == Swing || m.move == Riding ? int(limit(len(p-last)*2,0,100)) : 0;
    zoom = body_enabled() ? 0 : (zoom.load()*4+faster)/5; // JOY climb
    float ground = 0;
    if (cliff) rock_height(p,ground); else ground = cityphys::ground(p.x,p.y,p.z);
    note.height = (std::max)(0.f,p.y-ground);
    note.kind = note.row = note.roof = -1;
    if (m.held()) { note.kind = m.grip.h.kind; note.row = m.grip.row; }
    else if (!cliff && !in_air(it) && note.height > 100) {
        const auto roof = cityphys::under(p.x,p.y,p.z,18,38);
        if (roof.kind == cityphys::BUILDING && std::fabs(roof.y - p.y) < 40) note.roof = roof.index;
        Grip beam;
        if (decks.count && surface(mapped,p,25,25,beam,true)) { note.kind = Beam; note.row = beam.row; }
    }
    if (air && falling > 0 && ((!in_air(it) && !m.held()) || m.move == Spring)) {
        ++note.landings; note.landing = falling / cityphys::kPerStep;
        // Fitted roofs can finish a fall outside LaraLandedBad. Preserve
        // its lethal threshold even if a recovery animation was selected.
        if (falling>154 && !cliff && !wild::here() && m.move!=Spring &&
            !god_mod.on && !featherfall_mod.on && !info(tr1::INFO_WATER_STATUS) &&
            small(it,tr1::ITEM_HITPOINTS)>0 && len(flat(p-prior))<700 &&
            std::fabs(p.y-prior.y)<900 && p.y>tide::sea(p.x,p.z)+32) {
            const auto landed=cityphys::under(p.x,p.y,p.z,46,18);
            if (landed.matter!=cityphys::WATER && std::fabs(p.y-landed.y)<96)
                small(it,tr1::ITEM_HITPOINTS)=-1;
        }
    }
    if (!m.held() && !in_air(it) && note.height < 80) { note.seconds = note.metres = 0; }
    else {
        note.seconds += 1.f / 30;
        const float rise = m.move == Clinging ? (m.up > 0 ? m.speed : 0.f) : p.y - last.y; // JOY mend
        note.metres += limit(rise,0,1024) / 434;
    }
    ++age;
    if (hush) --hush;
    last = p;
    bearing = small(it,tr1::ITEM_ROT_Y);
    lens = m.held() ? (m.move == Riding || m.move == Swing ? 2 : 1) : note.roof >= 0 ? 3 : 0;
}
// On a wall, a line, a roof the lens stands farther off, for the way on to be seen. Where it looks stays with the mouse.
bool camera(int tx, int ty, int tz, int& x, int& y, int& z) {
    static float off = 1;
    const int mode = lens.load();
    const Point d = {float(x-tx),float(ty-y),float(z-tz)};
    const float l = len(d);
    if (field<int32_t>(g_base,tr1::RVA_CAMERA_TYPE) != 0 || field<int32_t>(g_base,tr1::RVA_CAMERA_FIXED) || l < 60 || l > 9000) { off = 1; return false; }
    if (body_enabled()) { off = 1; return mode != 0; } // JOY climb: keep roof occlusion only
    const float want = mode == 1 ? 1620.f/l : mode == 2 ? 2460.f/l : mode == 3 ? 1.23f : 1.f;
    off += ((std::max)(1.f,want) - off) * .09f;
    if (!mode && off < 1.01f) { off = 1; return false; }
    x = tx + int(std::lround(d.x*off)); y = ty - int(std::lround(d.y*off)); z = tz + int(std::lround(d.z*off));
    return mode != 0;
}
void remarks(Remark say) { speak = say; }
void notice(uint32_t who, float x, float y, float z, PersonState& wants) {
    if (!busy() || last.y < y + 410 || (wants.flags & PersonLooks)) return;
    const float dx = last.x - x, dz = last.z - z;
    if (dx*dx + dz*dz > 3900*3900 || last.y - y > 6500 || (age + who) % 165 > 108) return;
    // Stagger the sight lines. A crowd doesn't need to test every pair
    // of eyes on the same frame.
    struct Look { uint32_t id = ~0u; int until = 0; bool sees = false; };
    static Look seen[128];
    Look& look = seen[who % 128];
    if (look.id != who || age >= look.until) {
        look = {who,age + 6 + int(who % 7),visible({x,y+630,z},last + lift(510))};
    }
    if (!look.sees) return;
    wants.flags |= PersonLooks;
    wants.look[0] = last.x; wants.look[1] = last.y + 510; wants.look[2] = last.z;
    if (wants.act == ActStand || wants.act == ActWait) wants.act = ActLookUp;
    if (!hush && who % 5 == 0) {
        hush = 165;
        if (speak) speak(who,"climb");
        else if (cfg_testing()) log("climb: remark %u climb",who);
    }
}

namespace {
const char* const names[] = {"ledge","pipe","ladder","bar","line","awning","beam","rope"};
void report(uint8_t* it) {
    const auto joint = reinterpret_cast<void(__fastcall*)(uint8_t*,int32_t*,int)>(g_base + tr1::RVA_JOINT_ABS_POS);
    float hand[2] = {-1,-1};
    Point palm[2] = {};
    if (busy()) for (int j = 0; j < 2; ++j) {
        int32_t q[3] = {0,50,0};
        joint(it,q,j ? 13 : 10);
        palm[j] = {q[0]-x0, y0-q[1], q[2]-z0};
        hand[j] = m.move == Wall ? len(palm[j]-m.effort.plants.point[j]) : distance(palm[j],m.grip.h);
    }
    const Point p = position(it);
    const auto* b = bounds(it);
    log("climb: state %d anim %d frame %d move %d row %d hands %.1f %.1f span %.1f bounds %d %d %d %d %d %d feet %.0f %.0f %.0f height %.0f roof %d metres %.2f landing %.1f pulls %u grip %.3f pins %x quality %.2f",
        small(it,tr1::ITEM_STATE),small(it,tr1::ITEM_ANIM),small(it,tr1::ITEM_FRAME),int(m.move),note.row,
        hand[0],hand[1],len(palm[0]-palm[1]),b[0],b[1],b[2],b[3],b[4],b[5],
        p.x,p.y,p.z,note.height,note.roof,note.metres,note.landing,note.pulls,note.strength,m.effort.plants.fixed,m.effort.rough);
}
bool target(const Hold& h, Point& p, Point& f, bool demo, const char* name, int& fall) {
    Point at = along(h,.5f);
    Point n{h.nx,0,h.nz};
    if (h.kind == Line) { n = unit(flat(h.a - h.b)); at = along(h,.03f); }
    if (h.kind == Bar) n = unit(right(h.b - h.a));
    if (pole(h.kind)) at = h.a + lift((std::min)(1100.f,h.b.y-h.a.y));
    if (len(n) < .5f) n = {0,0,-1};
    f = n * -1;
    const bool corner = !std::strcmp(name,"outer") || !std::strcmp(name,"inner");
    const bool up = !std::strcmp(name,"above"), down = !std::strcmp(name,"below"), back = !std::strcmp(name,"behind");
    if (corner || up || down || back) {
        if (h.flags & Loose || len(h.b-h.a) < 680) return false;
        if (corner) at = h.b - right(f)*260;
        bool pair = false;
        near_by(mapped,at,[&](const Hold& other,int) {
            if (pair || other.kind != Ledge || same(other,h)) return;
            Point next = nearest(back ? at+n*1600 : at,other,true);
            const Point normal{other.nx,0,other.nz};
            if (corner) {
                if (len(other.a-h.b) > join || dot(normal,right(f)) * (name[0]=='o' ? 1.f : -1.f) < .8f) return;
                next = nearest(other.a + right(normal)*-210,other);
            } else {
                if (back) {
                    if (dot(n,normal) > -.94f || len(next-at-n*1600) > 135) return;
                } else if (len(flat(next-at)) > 120 || (next.y-at.y)*(up ? 1.f : -1.f) < 350 ||
                           std::fabs(next.y-at.y) > 810 || dot(n,normal) < .9f) return;
            }
            pair = room(next + normal*front - lift(hang),762);
        });
        if (!pair) return false;
    }
    p = at + n * 150;
    if (h.kind == Beam) { p = at; f = unit(flat(h.b-h.a)); }
    if (h.kind == Awning) p = at - n * (h.room * .5f);
    p.y = cityphys::under(p.x,p.y-2,p.z,0,32).y;
    fall = 0;
    if (demo) {
        if (h.flags & Loose) return false;
        if (corner && at.y - p.y < 1300) return false;          // a yard wall: her feet would stand
        if (corner || up || down || back) { p.y = at.y - reach - 38; fall = -36; }
        else if (h.kind == Ledge) {
            Point end;
            if (!landing({{},visible,room,support},{h,at,n},end,true)) return false;
            const float dy = at.y - p.y;
            if (name[0] == 'v') {
                if (std::fabs(dy - 256.f * (name[1]-'0')) > 64) return false;
            } else if (!std::strcmp(name,"jump")) {
                if (dy < 1150 || dy > 1450) return false;
            } else {
                if (len(h.b-h.a) < 1024) return false;
                p.y = at.y - reach - 38; fall = -36;
            }
        } else if (h.kind == Beam) p.y = at.y;
        else if (h.kind == Awning) { p.y = at.y + 1200; fall = 115; }
        else {
            if (h.kind == Ladder && !(h.flags & Top)) return false;
            if (pole(h.kind) && (h.b.y - h.a.y < 1700 || h.b.y - h.a.y > 2900)) return false;
            if (h.kind == Line && len(h.a-h.b) < 2500) return false;
            p.y = at.y - reach - 38; fall = -36;
        }
    }
    return room(p,762) && (fall != -36 || room(at+n*front-lift(hang),762));
}
}
bool test(const char* command, int to[4]) {
    auto* it = tr1::lara_item();
    if (!it || !cityphys::ready() || field<int32_t>(g_base,tr1::RVA_LEVEL_NUMBER)) return false;
    read_table();
    if (!std::strcmp(command,"state")) { report(it); return false; }
    if (!std::strcmp(command,"chalk")) { chalk(!dust); log("climb: chalk %d",int(dust)); return false; }
    if (!std::strcmp(command,"tired")) { m.effort.strength = .07f; return false; }
    if (!std::strcmp(command,"demo wall") && enabled() && installed()) {
        cliff = false;
        for (size_t i = 0; i < facade_count; ++i) {
            const auto& a = facades[i];
            if (a.rows*a.cell[1] < 4300 || a.cols < 2) continue;
            const Point axis{a.along[0],0,a.along[1]}, n = right(axis);
            Point p = Point{a.o[0],a.o[1],a.o[2]}+axis*(a.cell[0]*.15f)+n*155;
            p.y = cityphys::under(p.x,p.y,p.z,50,32).y;
            Tick t;
            t.p = p; t.face = n*-1; t.key.action = t.run = t.towards = true; t.key.up = 1;
            Motion trial;
            const Space w = around(p,true);
            if (!room(p,762)) continue;
            for (int j = 0; j < 72; ++j) { trial.step(w,t); if (trial.move != Wall) break; }
            if (trial.move != Wall || trial.p.y < p.y+1120) continue;
            p = p+n*420;
            if (!room(p,762) || !visible(p+lift(380),t.p+lift(380))) continue;
            to[0] = std::lround(p.x+x0); to[1] = std::lround(y0-p.y); to[2] = std::lround(p.z+z0);
            to[3] = std::lround(std::atan2(t.face.x,t.face.z)*57.29578f);
            reset(); release(it,false,0,0);
            log("climb: wall front %zu",i);
            return true;
        }
        log("climb: no clear running start"); return false;
    }
    const Point here = position(it);
    if (!std::strcmp(command,"near")) {
        int n = 0;
        const Space w = around(here,true);
        near_by(w.table, here, [&](const Hold& h,int i) {
            const Point a = nearest(here + lift(reach),h);
            if (len(a-here) > 3500 || n >= 24) return;
            ++n;
            log("climb: row %d %s %.0f %.0f %.0f flags %u room %.0f owner %u", i,names[h.kind],a.x,a.y,a.z,unsigned(h.flags),h.room,h.owner);
        });
        log("climb: %d nearby, HOLD %d",n,mapped.count);
        return false;
    }
    int row = -1, kind = -1;
    char name[32] = {};
    const bool demo = sscanf_s(command,"demo %31s",name,unsigned(sizeof name)) == 1;
    if (demo) {
        for (int k = 0; k < 8; ++k) if (!std::strcmp(name,names[k])) kind = k;
        if (!std::strcmp(name,"jump") || (name[0] == 'v' && name[1] >= '2' && name[1] <= '4')) kind = Ledge;
        for (auto* tag : {"outer","inner","above","below","behind"}) if (!std::strcmp(name,tag)) kind = Ledge;
    } else if (sscanf_s(command,"go %d",&row) != 1 || row < 0) return false;
    if (!enabled() || !installed()) { log("climb: off"); return false; }
    // Before the refit there are no permanent row numbers. Start a ledge
    // demonstration on a real top edge, just as the fallback finds it.
    if (demo && !mapped.count && kind == Ledge && (name[0] == 'v' ||
        !std::strcmp(name,"jump") || !std::strcmp(name,"ledge"))) {
        struct House { uint32_t at,n; float low,high; };
        struct Solid { float x,z,bx,bz,half,low,high; uint32_t matter; };
        size_t np = 0, nr = 0, nw = 0;
        const auto* houses = static_cast<const House*>(section("PRSM",np));
        const auto* ring = static_cast<const float*>(section("RING",nr));
        const auto* walls = static_cast<const Solid*>(section("WALL",nw));
        const auto edge = [&](Point a,Point b,float half) {
            if (len(b-a) < 600) return false;
            for (float sign : {1.f,-1.f}) {
                Point n = unit(right(b-a))*sign, p, f;
                Hold h{a+n*half,b+n*half,n.x,n.z,Ledge,Top,1e5f};
                int v = 0;
                if (!target(h,p,f,true,name,v)) continue;
                Tick t;
                t.p = p; t.face = f; t.air = v != 0 || name[0] == 'j'; t.key.action = t.towards = true;
                if (name[0] == 'j') t.p.y = a.y - reach;
                Motion trial;
                trial.step(around(t.p,true),t);
                if (!trial.held()) continue;
                to[0] = std::lround(p.x+x0); to[1] = std::lround(y0-p.y); to[2] = std::lround(p.z+z0);
                to[3] = std::lround(std::atan2(f.x,f.z)*57.29578f);
                reset(); release(it,v != 0,0,float(v));
                log("climb: %s on a rim at %.0f %.0f %.0f",command,p.x,p.y,p.z);
                return true;
            }
            return false;
        };
        for (size_t i = 0; i < nw/sizeof(Solid); ++i) {
            const Solid& w = walls[i];
            if (w.half >= 63 && edge({w.x,w.high,w.z},{w.bx,w.high,w.bz},w.half)) return true;
        }
        for (size_t i = 0; i < np/sizeof(House); ++i) {
            const House& h = houses[i];
            if (size_t(h.at)+h.n > nr/8) continue;
            for (uint32_t j = 0; j < h.n; ++j) {
                const auto* a = ring+2*(h.at+j);
                const auto* b = ring+2*(h.at+(j+1)%h.n);
                if (edge({a[0],h.high,a[1]},{b[0],h.high,b[1]},0)) return true;
            }
        }
    }
    const int first = demo ? 0 : row, end = demo ? mapped.count : (std::min)(row,mapped.count-1)+1;
    for (int i = first; i < end; ++i) {
        Hold h;
        if (!mapped.read(i,h) || (demo && h.kind != kind)) continue;
        Point p,f;
        int v = 0;
        if (!target(h,p,f,demo,name,v)) continue;
        to[0] = std::lround(p.x+x0); to[1] = std::lround(y0-p.y); to[2] = std::lround(p.z+z0);
        to[3] = std::lround(std::atan2(f.x,f.z)*57.29578f);
        reset();
        release(it,v != 0,demo && kind == Bar ? 52.f : 0.f,float(v));
        log("climb: %s -> row %d %s at %.0f %.0f %.0f",command,i,names[h.kind],p.x,p.y,p.z);
        return true;
    }
    log("climb: no clear position for %s in %d rows",command,mapped.count);
    return false;
}
} } }
#endif
