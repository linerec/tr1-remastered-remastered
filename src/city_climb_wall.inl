// Pure control and contact work. Y points up. See job_climb/NUMBERS.md.
namespace {
const Facade* facades = nullptr;
const uint16_t* modules = nullptr;
size_t facade_count = 0, module_count = 0;
constexpr float pace = 434*1.4f/30, lunge_length = 434*1.6f, eave = 434*.6f;
constexpr int flight_ticks = 14;
Point spine(Point face,float tilt) { return face*std::sin(tilt)+lift(std::cos(tilt)); }
Point cross3(Point a,Point b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
}

void fronts(Sections get) {
    // Bind the shore and quay grips in the offline body as well as in town.
    wall_base = nullptr;
    if (get) {
        size_t n = 0, c = 0;
        const void* more = get("WGRP",n);
        const void* index = get("WGCL",c);
        if (wall_grips.bind(more,n,index,c)) wall_base = get("HOLD",n);
    }
    facades = get ? static_cast<const Facade*>(get("FACD",facade_count)) : nullptr;
    modules = get ? static_cast<const uint16_t*>(get("GRID",module_count)) : nullptr;
    facade_count /= sizeof(Facade);
    module_count /= sizeof(uint16_t);
}

float hold(const Contact& c) {
    // Material numbers are the shader's. Physics matter fills in bare solids.
    switch (c.material) {
    case 4: case 5: case 6: case 18: case 19: case 20: case 21: case 22:
    case 26: case 28: case 45: case 48: case 53: case 57: case 60: case 64:
    case 69: return 0;
    case 11: case 13: case 15: case 17: case 25: return .76f;
    case 14: case 16: return .58f;
    case 24: case 61: return .72f;
    case 7: case 8: case 9: case 10: case 12: case 23: case 37: case 63: case 67: return 1;
    default: break;
    }
    switch (c.matter) {
    case cityphys::STONE: case cityphys::BRICK: case cityphys::WOOD:
    case cityphys::EARTH: case cityphys::LEAVES: return 1;
    default: return 0;
    }
}

bool finish_surface(Contact& c) {
    float gap = 140;
    bool found = false;
    const auto& map = grain::map;
    if (facades && modules && !map.links.empty()) {
        int link = map.first[grain::block(c.at.z)*grain::across+grain::block(c.at.x)]; // JOY grid
        while (link >= 0) {
            const auto item = map.links[link];
            link = item.next;
            if (item.index >= facade_count) continue;
            const Facade& f = facades[item.index];
            const Point axis{f.along[0],0,f.along[1]}, n = right(axis);
            if (dot(n,c.n) < .78f || f.cell[0] <= 0 || f.cell[1] <= 0) continue;
            const Point d = c.at-Point{f.o[0],f.o[1],f.o[2]};
            const float plane = dot(n,d), u = dot(axis,d)/f.cell[0], v = d.y/f.cell[1];
            if (std::fabs(plane) >= gap || u < 0 || u >= f.cols || v < 0 || v >= f.rows) continue;
            const size_t cell = size_t(f.grid)+size_t(v)*f.cols+size_t(u);
            if (cell >= module_count) continue;
            constexpr int dim = grain::pixels;
            const size_t index = (size_t(modules[cell])*dim+int((v-int(v))*dim))*dim+int((u-int(u))*dim);
            if (index >= map.tiles.size()) continue;
            const auto& tex = map.tiles[index];
            gap = std::fabs(plane);
            c.material = tex.slot < 4 ? f.mats[(std::min)(2,int(tex.slot))] : tex.slot;
            c.relief = (tex.z < -1e4f ? 0.f : tex.z)-plane;
            found = true;
        }
    }
    c.ivy = c.material == 67 || (c.material < 0 && c.matter == cityphys::LEAVES);
    c.quality = hold(c);
    return found;
}

// Solve with the actual packed skeleton offsets, before the animation layer
// can accept a pin. The signed pole selects exactly one half of the hinge.
bool bend(Point hips, Point face, Point goal, int limb, Bend& out) {
    if (limb < 0 || limb >= 4) return false;
    const bool hand = limb < 2, r = (limb&1) != 0;
    const float side = r ? 1.f : -1.f;
    const Point across = unit(right(face)), vertical_axis = cross3(face,across);
    const Point root = hips + across*(hand ? side*58 : r ? 43.f : -42.f)
        + vertical_axis*(hand ? (r ? 191.f : 192.f) : -20.f) + face*(hand ? -1.f : 2.f);
    const float a = hand ? (r ? std::sqrt(9129.f) : std::sqrt(9689.f)) :
        (r ? std::sqrt(34329.f) : std::sqrt(34315.f));
    const float b = hand ? (r ? std::sqrt(10203.f) : std::sqrt(9803.f)) :
        (r ? std::sqrt(37253.f) : std::sqrt(36929.f));
    const Point delta = goal-root;
    const float d = len(delta);
    if (!(d > (hand ? 55 : 110) && d < a+b-3)) return false;
    const Point axis = unit(delta);
    const Point pole = face*(hand ? -1.f : 1.f) + across*(side*(hand ? .48f : .35f));
    const Point normal = cross3(axis,pole);
    if (len(normal) < .06f) return false;
    const Point plane = unit(normal), flex = cross3(plane,axis);
    if (dot(flex,face)*(hand ? -1.f : 1.f) < -.08f) return false;
    const float x = (d*d+a*a-b*b)/(2*d);
    const Point joint = root+axis*x+flex*std::sqrt((std::max)(0.f,a*a-x*x));
    const Point fore = unit(goal-joint);
    // Ease the palm toward the wall, never force a right angle at the wrist.
    const Point tip = hand ? unit(fore+unit(face+lift(.45f))*.88f) : unit(flat(joint-root));
    if ((!hand && dot(tip,face) < .65f) || (hand && dot(tip,fore) < .18f)) return false;
    out = {root,joint,goal,plane,tip,a,b};
    return true;
}

namespace {
// `palm`: a hand closed round something reaches so much further than the wrist.
bool pin(Plants& plants,Point face,int i,Point point,float palm = 0) {
    Point wrist = point;
    if (palm > 0) {
        const Point across = unit(right(face));
        wrist = point-unit(point-(plants.hips+across*(i ? 58.f : -58.f)+cross3(face,across)*192.f))*palm;
    }
    if (!bend(plants.hips,face,wrist,i,plants.limb[i])) return false;
    plants.point[i] = point;
    plants.fixed |= 1u<<i;
    return true;
}
}
float Column::rung(float y) const {
    if (pitch <= 0) return y;
    const float last = std::floor((b.y-8-first)/pitch);
    return first+pitch*limit(std::floor((y-first)/pitch+.5f),0,last);
}

// The rows of one pipe or ladder joined, and where the rungs are (holds_routes.py, vertical, and holds_things.py: the town's
// ladders are models of up to ten metres one above the other, each stretched to fit).
void Motion::measure(const Space& w) {
    auto& c = column;
    c.busy = move == Clinging ? c.busy+limit((up ? 1.f : 0.f)-c.busy,-.15f,.25f) : 0;
    if (move != Clinging) { c.live = false; return; }
    const Hold& h = grip.h;
    if (c.live && grip.at.y >= c.a.y-1 && grip.at.y <= c.b.y+1 &&
        len(flat(nearest({c.a.x,(std::min)(h.a.y,h.b.y),c.a.z},h)-c.a)) < 60) return;
    const bool rises = h.b.y >= h.a.y;
    c.a = rises ? h.a : h.b; c.b = rises ? h.b : h.a; c.live = true;
    for (int upper = 0; upper < 2; ++upper) for (int n = 0; n < 24; ++n) {
        Point& end = upper ? c.b : c.a;
        bool on = false;
        near_by(w.table,end,[&](const Hold& q,int) {
            const Point from = upper == (q.b.y >= q.a.y) ? q.a : q.b, to = upper == (q.b.y >= q.a.y) ? q.b : q.a;
            if (on || q.kind != h.kind || len(from-end) > 24 || (upper ? to.y <= end.y : to.y >= end.y)) return;
            end = to; on = true;
        });
        if (!on) break;
    }
    c.first = c.pitch = 0;
    if (h.kind != Ladder) return;
    const float height = c.b.y-c.a.y;
    if (height < 64) return;
    // Fitted ladders give the pitch in city units. The first rung is
    // three quarters of a pitch up unless a legacy model specifies its
    // own height in sixteenths of a unit plus one in the spare word.
    if (h.room>=96 && h.room<=140) {
        c.pitch=h.room;
        c.first=c.a.y+(h.pad && h.pad<4096 ? float(h.pad-1)/16 : .75f*c.pitch);
        return;
    }
    const float sections = (std::max)(1.f,std::nearbyint(height/4530)), run = height/sections;
    const float unit = 434*run/(std::max)(640.f,std::nearbyint(run/512)*512);
    c.pitch = .295f*unit;
    c.first = c.a.y+.25f*unit+run*std::floor((grip.at.y-c.a.y)/run);
    // The section she is on counts; its rungs go on evenly to the ends of what she can reach from there.
    while (c.first > c.a.y+c.pitch) c.first -= c.pitch;
}

// Which hand holds where, from the height alone: up and down are the same way walked in two directions, and nothing can run
// out of step. A hand stays on its place for a little over half the time, then lets go, passes the other and takes hold.
struct Grasp { float y = 0, off = 0; bool moving = false; };
static Grasp grasp(const Column& c,float at,float turn) {
    const float cycle = c.pitch > 0 ? 2*c.pitch : 180.f, stays = .56f;
    const float u = (at-c.first)/cycle+turn, n = std::floor(u), f = u-n;
    float e = limit((f-stays)/(1-stays),0,1);
    e = e*e*(3-2*e);
    const float shut = e < .42f ? 0.f : 1.f;
    e = shut+(e-shut)*c.busy;
    Grasp g;
    g.y = c.first+cycle*(n+e-turn);
    g.off = 4*e*(1-e);
    g.moving = e > .004f && e < .996f;
    return g;
}

// `rest` is where this hand would lie if she stood still.
Point Motion::reach_along(int i,Point rest,Point across) {
    auto& s = shuffle;
    if (!s.live || len(s.mark[i]-rest) > 260) {
        if (!s.live) s = {};
        s.mark[i] = rest; s.step[i] = 0;
        if (i) s.live = true;
        return rest;
    }
    const float gap = dot(rest-s.mark[i],across);
    const bool late = side ? gap*float(side) > 38 : std::fabs(gap) > 12 || len(rest-s.mark[i]) > 40;
    if (!s.step[i] && !s.step[1-i] && late) { s.from[i] = s.mark[i]; s.step[i] = s.ticks[i] = side ? 5 : 6; }
    if (!s.step[i]) return s.mark[i];
    float e = 1-float(s.step[i]-1)/s.ticks[i];
    e = e*e*(3-2*e);
    const Point to = nearest(rest+across*(float(side)*38),grip.h);
    const float off = 4*e*(1-e);
    if (!--s.step[i]) { s.mark[i] = to; return to; }
    return s.from[i]+(to-s.from[i])*e+lift(off*20)-face*(off*22);
}

void Motion::targets() {
    if (move == Wall) return;
    auto& pins = effort.plants;
    pins.fixed = pins.moving = 0;
    if ((move != Hang && move != Swing) || turning) shuffle.live = false;
    if (move != Hang && move != Clinging && move != Riding && move != Swing) return;
    const auto& h = grip.h;
    const Point at = grip.at, across = right(face);
    // Raise the pelvis under a short reach instead of lengthening both arms.
    // Round a pipe or a rope the arms are long and she leans back from it, as people climb a pole.
    pins.hips = at-face*front-lift(h.kind == Pipe || h.kind == Rope ? 322.f : 310.f);
    // Under a bar the elbows are straight, always: her weight below her hands and her head between her arms.
    if (move == Swing) pins.hips = at + face*(424*std::sin(angle)-36*std::cos(angle))
        - lift(424*std::cos(angle)+36*std::sin(angle));
    if (turning) pins.hips = p+lift(grip.at.y-p.y-310);
    for (int i = 0; i < 2; ++i) {
        const float sign = i ? 1.f : -1.f;
        Point q = at+across*(sign*95);
        if (turning && (i == 0) == (dot(at-corner.at,across) > 0)) q = corner.at;
        else if (h.kind == Line) q = nearest(at+face*(sign*36),h);
        else if (move == Clinging && column.live) {
            const auto on = [&](float y) { const float rise = h.b.y-h.a.y; return along(h,(y-h.a.y)/(std::fabs(rise) < 1 ? 1.f : rise)); };
            const Grasp hand = grasp(column,at.y+(h.kind == Rope ? 48.f : h.kind == Pipe ? -55.f : -46.f),i*.5f), boot = grasp(column,at.y-575,(column.pitch > 0 ? .5f : .62f)-i*.5f);
            const float foot0 = column.pitch > 0 ? column.first : column.a.y;
            const float top = column.pitch > 0 ? column.rung(column.b.y) : column.b.y-14;
            q = on(limit(hand.y,foot0,top))-face*(hand.off*34);
            Point foot = on(boot.y)-face*(boot.off*40);
            if (h.kind == Ladder) { q = q+across*(sign*76); foot = foot+across*(sign*62); }
            else { q = q+across*(sign*hand.off*22); foot = foot+across*(sign*boot.off*26); }
            pin(pins,face,i,q,42);
            if (hand.moving) { pins.fixed &= ~(1u<<i); pins.moving |= 1u<<i; }
            // Below its foot there is only air: the leg hangs.
            if (boot.y > foot0-1 && pin(pins,face,i+2,foot) && boot.moving) { pins.fixed &= ~(4u<<i); pins.moving |= 4u<<i; }
            continue;
        }
        else if (h.kind == Pipe || h.kind == Rope) q = nearest(at+lift(sign*45),h);
        else if (h.kind != Ladder) {
            q = nearest(q,h);
            if (!turning) q = reach_along(i,q,across);
        }
        const Point facing = move == Swing ? face*std::cos(angle)+lift(std::sin(angle)) : face;
        pin(pins,facing,i,q,move == Swing ? 52.f : 0.f);
        if (shuffle.live && shuffle.step[i] && (pins.fixed&(1<<i))) { pins.fixed &= ~(1u<<i); pins.moving |= 1u<<i; }
    }
}

namespace {
bool wall_hit(const Space& w,Point from,Point to,Contact& hit) {
    if (!w.probe || !w.probe(from,to,hit) || len(flat(hit.n)) < .78f) return false;
    hit.slope = std::asin(limit(hit.n.y,-.62f,.62f));
    hit.n = unit(flat(hit.n));
    return true;
}

// First contact after flight, slip, or a change of wall.
Plants place_limbs(const Space& w,Point hips,Point f,float lean) {
    const Point facing = f*std::cos(lean)-lift(std::sin(lean));
    Plants best;
    float most = -1;
    for (float shift : {0.f,18.f,-18.f,36.f}) {
        Plants pins;
        pins.hips = hips+f*shift;
        float score = 0;
        for (int i = 0; i < 4; ++i) {
            const float sign = i%2 ? 1.f : -1.f;
            const Point ideal = pins.hips+right(f)*(sign*(i < 2 ? 86 : 64))+
                spine(f,lean)*(i < 2 ? 250+sign*18 : -204+sign*22);
            float high = -10;
            Point target;
            for (Point off : {Point{},lift(34),lift(-36),right(f)*42,right(f)*-42,lift(-78),lift(78)}) {
                Contact q;
                const Point a = ideal+off;
                if (!wall_hit(w,a-f*58,a+f*315,q) || q.quality <= 0 || dot(f,q.n) > -.32f) continue;
                const Point mark = q.at+q.n*q.relief;
                Bend test;
                if (!bend(pins.hips,facing,mark,i,test)) continue;
                const float joint = std::fabs(std::remainder(mark.y,34.f));
                const float rank = q.quality + limit(q.relief/190,0,.32f) - len(off)*.002f +
                    (q.matter == cityphys::BRICK && joint < 5 ? .09f : 0.f);
                if (rank > high) { high = rank; target = mark; }
                if (high >= 1.085f) break;
            }
            if (high > -1 && pin(pins,facing,i,target)) score += 1;
        }
        if (score > most) { most = score; best = pins; }
        if (pins.fixed == 15) break;
    }
    return best;
}
// A hand and the opposite boot travel together. Pick the destination once,
// half a support span ahead of the next hip position. A planted pair then
// carries the entire stroke without another search or a change of mark.
constexpr float stroke = pace*12;
Plants advance(const Space& w,Effort& e,Point hips,Point f,Point stride,float lean,float delta) {
    const Point across = right(f), rise = spine(f,lean);
    const Point facing = f*std::cos(lean)-lift(std::sin(lean));
    const bool first = dot(stride,e.travel) < .96f;
    if (first) {
        e.progress = 0;
        e.travel = stride;
        // Lift the trailing hand first, also when reversing halfway through.
        e.beat = dot(e.plants.point[1]-e.plants.point[0],stride) > 0 ? 0 : 1;
    }
    const int hand = e.beat&1;
    const float u = (std::min)(1.f,e.progress+delta/stroke);
    const float wave = std::sin(3.14159265f*u);
    Plants pins;
    pins.hips = hips+across*((hand ? 1.f : -1.f)*wave*28*(1-std::fabs(dot(stride,across))*.75f))
        +f*(23+wave*6);
    // The preliminary hinge test uses a fixed pole and no collar or boot
    // offset. Near the shoulder it can lose its plane for one frame. Keep
    // the same support for the full solver in lara_moves in that case.
    const auto load = [&](int i,Point mark) {
        if (!pin(pins,facing,i,mark)) {
            pins.point[i] = mark;
            pins.support |= 1u<<i;
        }
    };
    for (int i = 0; i < 4; ++i) {
        const unsigned bit = 1u<<i;
        const bool step = i == hand || i == 3-hand;
        const float sign = i%2 ? 1.f : -1.f;
        // Two lanes across the pitch. On a traverse put one hand above
        // the other, so that the following hand can pass without collision.
        const float sideways = dot(stride,across);
        const float width = i < 2 ? 96.f : 76.f;
        const Point lane = across*(width*(1-sideways*sideways)+16*sideways*sideways)
            -rise*(width*sideways*stride.y+50*sideways*std::fabs(sideways));
        const Point rest = hips+lane*sign+rise*(i < 2 ? 212.f : -202.f);
        if (!step && first) {
            const Point at = rest+stride*(stroke*.5f-delta);
            Contact q;
            if (wall_hit(w,at-f*80,at+f*300,q) && q.quality && dot(q.n,f)<-.72f) {
                load(i,q.at+q.n*q.relief);
                continue;
            }
        }
        if (!step && ((e.plants.fixed|e.plants.support) & bit)) {
            load(i,e.plants.point[i]);
            continue;
        }
        if (step && e.progress == 0) {
            e.start[i] = e.plants.point[i];
            if (!((e.plants.fixed|e.plants.support|e.plants.moving)&bit)) e.start[i] = rest;
            const Point aim = rest+stride*(stroke*(1.5f-u));
            e.goal[i] = {};
            for (Point off : {Point{},across*(sign*32),across*(-sign*36),rise*36,rise*-36}) {
                Contact q;
                const Point at = aim+off;
                if (!wall_hit(w,at-f*80,at+f*300,q) || !q.quality || dot(q.n,f) > -.72f) continue;
                e.goal[i] = q.at+q.n*q.relief;
                break;
            }
        }
        if (step && len(e.goal[i]) > 0) {
            const float t = u*u*(3-2*u);
            const Point mark = e.start[i]*(1-t)+e.goal[i]*t+
                (across*(sign*34)-f*(i < 2 ? 40.f : 32.f))*wave;
            if (u >= .9999f) { load(i,e.goal[i]); continue; }
            pins.point[i] = mark;
            pins.moving |= bit;
            continue;
        }
        // Out of span on a turn or first stroke. Do not creep a loaded
        // contact across the wall. Release it until the next swing.
        pins.point[i] = rest+f*78;
        pins.moving |= bit;
    }
    e.progress = u;
    if (u >= .9999f) { e.progress = 0; ++e.beat; e.sound = true; }
    return pins;
}
bool anchored(const Plants& pins) {
    const unsigned mask = pins.fixed|pins.support;
    return (mask & 3) && (mask & (mask-1));
}
void set_wall(Motion& m,const Contact& hit,Point feet,const Plants& pins) {
    auto& e = m.effort;
    e.plants = pins;
    e.rough = hit.quality;
    e.ivy = hit.ivy;
    e.matter = hit.matter;
    e.lean = hit.slope;
    m.p = feet;
    m.face = hit.n*-1;
    m.grip = {{hit.at-lift(400),hit.at+lift(400),hit.n.x,hit.n.z,Masonry,Wet},hit.at,hit.n};
    m.move = Wall;
}
}

bool Motion::take_wall(const Space& w,const Tick& t) {
    const bool transfer = move != Free;
    if (!w.probe || (!transfer && !t.from_rope && (!t.key.action ||
        !(t.run || (t.air && (t.key.up > 0 || t.speed > 12 || t.fall < 0)))))) return false;
    const Point middle = p+lift(390);
    Contact hit;
    if (!wall_hit(w,middle,middle+face*550,hit) || !hit.quality || dot(face,hit.n) > -.78f) return false;
    Point hip = hit.at+hit.n*125, feet = hip-spine(hit.n*-1,hit.slope)*390;
    if (len(feet-p) > (transfer ? 220.f : 125.f)) return false;
    // Paving falls towards a kerb and rises towards a wall: squared up to the wall her boots may come to stand a finger deep in it. From the ground
    // she begins that much higher.
    float rise = 0;
    for (float by : {0.f,10.f,24.f,44.f,70.f}) {
        rise = by;
        if (fits(w,feet+lift(by))) break;
        if (transfer || t.air || by == 70.f) return false;
    }
    hip = hip+lift(rise); feet = feet+lift(rise);
    if (!clear(w,middle,hip)) return false;
    const Plants pins = place_limbs(w,hip,hit.n*-1,hit.slope);
    if (!anchored(pins)) return false;
    const float left = effort.strength;
    effort = {};
    effort.strength = left;
    effort.running = t.run;
    effort.sound = true;
    effort.rest = transfer ? 20 : 4;
    set_wall(*this,hit,feet,pins);
    age = turning = jump = grace = 0;
    angle = speed = tilt = 0;
    return true;
}

namespace {
bool transfer_grip(Motion& m,const Space& w,const Tick& t,int dy) {
    const Point want = m.p+lift(t.hand);
    Grip best;
    float score = 155;
    near_by(w.table,want,[&](const Hold& h,int i) {
        if (is_broken(m,i) || (h.kind != Ledge && h.kind != Pipe && h.kind != Ladder)) return;
        if (pole(h.kind) && !t.wall_moves) return;
        const Point n = unit({h.nx,0,h.nz});
        if (dot(n,m.face) > -.64f) return;
        const Point at = nearest(want+m.face*front,h);
        const Point feet = at+n*front-lift(t.hand);
        float d = len(feet-m.p);
        if (d >= score || (at.y-want.y)*dy < -35 || !possible(w,m.p,feet,at,n)) return;
        best = {h,at,n,i}; score = d;
    });
    if (score == 155) return false;
    m.grip = best; m.face = best.n*-1;
    m.p = best.at+best.n*front-lift(t.hand);
    m.move = pole(best.h.kind) ? Clinging : Hang;
    m.age = m.turning = m.jump = 0;
    m.ring = best.h.kind != Ledge || (best.h.flags & Sound);
    m.effort.sound = true;
    return true;
}

bool lip(Motion& m,const Space& w,const Tick& t,Point origin) {
    Contact top;
    if (!w.probe(origin+lift(585),origin+lift(230),top) || top.n.y < .58f) return false;
    const Point edge = top.at-m.face*85;
    Grip g{{edge-right(m.face)*100,edge+right(m.face)*100,-m.face.x,-m.face.z,Ledge,Top,1200},edge,m.face*-1};
    const Point feet = edge+g.n*front-lift(t.hand);
    if (!fits(w,feet) || !landing(w,g,m.exit,t.key.slow)) return false;
    m.grip = g; m.high = t.key.slow; m.move = Pull; m.p = feet; m.age = 0;
    m.effort.sound = true;
    return true;
}
}

void Motion::climb_wall(const Space& w,const Tick& t,bool preview) { // JOY climb
    auto& e = effort;
    const auto& key = t.key;
    ++age;
    if ((key.modern ? key.roll : !key.action) || (key.jump && key.up < 0) || !w.probe) {
        const bool back = key.jump && key.up < 0;
        if (back) face = face*-1;
        speed = back ? push_out : 0.f; fall = back ? -rise_back : 1.f; // JOY climb
        move = Free; launch = e.sound = true; ignore = 12; grace = 0;
        return;
    }
    if (e.rest > 0) --e.rest;
    if (e.strength <= .00001f) e.spent = true;
    const bool rain = key.wet && !e.ivy;
    if (rain && ++e.wet >= (t.chalk ? 360 : 146) && !e.lunge && !e.round) {
        e.slide = 4; e.wet = 0; e.sound = true;
    } else if (!rain) e.wet = 0;
    if (e.recover) --e.recover;
    const bool dash = key.dash && !e.recover && (key.up > 0 || key.side);
    if (!e.spent && !e.round && !e.lunge && !e.slide && !e.edge && (key.jump || dash) && e.strength >= .15f) {
        e.lunge = flight_ticks;
        e.recover = flight_ticks+12;
        e.direction = unit(right(face)*float(key.side)+lift(float(key.up || !key.side)));
        e.strength -= .15f; e.sound = true;
    }
    side = e.spent || e.slide ? 0 : key.side;
    up = e.spent || e.slide ? -1 : key.up;
    const Point across = right(face);
    Point stride = unit(across*float(side)+lift(float(up)));
    const bool leap = e.lunge > 0;
    // Keep the momentum of a running entry. A catch, a transfer from a
    // ledge, or the walk modifier uses the full 36 tick climbing cycle.
    float delta = pace*e.rough*((e.running && !key.slow) || key.dash ? 1.f : 2.f/3);
    if (leap) {
        stride = e.direction;
        const float u = float(flight_ticks-e.lunge)/flight_ticks, v = float(flight_ticks-e.lunge+1)/flight_ticks;
        delta = lunge_length*((v*v*(3-2*v))-(u*u*(3-2*u)));
        --e.lunge;
    } else if (e.slide) { delta = 11; --e.slide; }
    else if (e.spent) delta = 27;
    else {
        const float cost = std::fabs(stride.x*across.x+stride.z*across.z)*.5f+
            std::fabs(stride.y)*(up < 0 ? .25f : 1.f);
        const float drain = (rain ? (t.chalk ? 1.25f : 2.f) : 1.f)/(600*(std::max)(.4f,e.rough));
        e.strength = (std::max)(0.f,e.strength-drain*(cost > 0 ? cost : .09f));
    }
    e.easing = !leap && !up && !side && !e.round && !e.edge;
    if (e.easing) {
        speed = 0;
        return;
    }
    if (!e.round && !e.edge && (!e.rest || e.spent) && !e.lunge && transfer_grip(*this,w,t,up)) return;
    const Point body = p+spine(face,e.lean)*390;
    if (up < 0 && !leap && w.floor) {
        for (float down = 0; down <= delta+6; down += 6) {
            if (!w.floor(p-lift(down)) || !fits(w,p-lift(down))) continue;
            p = p-lift(down); stand = true; move = Free; speed = 0; ignore = 6; return;
        }
    }
    Point aim = body+stride*delta;
    Point f = face;
    Contact hit;
    bool contact = wall_hit(w,aim-face*108,aim+face*275,hit);
    // The return in a recess stops her shoulder first. Outside, feel back
    // towards the old wall just beyond the arris to find the adjoining face.
    if (!e.round && side && !leap && !e.edge) {
        const Point travel = across*float(side);
        Contact next;
        const bool inner = wall_hit(w,body,body+travel*139,next) && dot(next.n,travel) < -.5f;
        const Point around = aim+face*155+travel*96;
        if (inner || (!contact && wall_hit(w,around,around-travel*185,next) && dot(next.n,travel) > .5f)) {
            if (!next.quality) return;
            corner = grip;
            e.round = inner ? -10 : 10;
            e.direction = next.n;
            e.centre = inner ? next.at+next.n*125 : next.at-face*30;
        }
    }
    if (e.round) {
        const float u = (11-std::abs(e.round))*.1f;
        const Point n = unit(corner.n*(1-u)+e.direction*u);
        f = n*-1;
        aim = e.round < 0 ? e.centre : e.centre+n*125;
        e.round += e.round < 0 ? 1 : -1;
        contact = wall_hit(w,aim,aim+f*240,hit);
        if (!contact) {
            hit.at = e.centre; hit.quality = e.rough; hit.matter = e.matter; hit.ivy = e.ivy;
        }
        hit.n = n;
    } else {
        const Point wall = grip.at;
        if (up > 0 && !e.edge && lip(*this,w,t,wall+face*85)) return;
        // Find the outer face of an eave before her head reaches the soffit.
        // Move out first, then lift alongside it. No diagonal cut through stone.
        if (stride.y > 0 && !e.edge) {
            Contact fascia;
            const Point overhead = wall+lift(395);
            if (wall_hit(w,overhead-face*410,overhead+face*20,fascia) && std::fabs(fascia.slope) < .06f) {
                const float over = dot(overhead-fascia.at,face);
                if (over > eave+.01f) return;
                if (over > 28) { e.edge = 1; e.centre = fascia.at; e.direction = fascia.n; }
            }
        }
        if (e.edge) {
            const Point goal = e.centre+e.direction*125;
            const Point out = flat(goal-body);
            aim = len(out) > 1 ? body+unit(out)*(std::min)(len(out),26.f) : body+lift(up < 0 ? -pace : pace);
            if (up < 0 || aim.y >= goal.y) e.edge = 0;
            hit.at = e.centre; hit.n = e.direction; hit.matter = e.matter; hit.quality = e.rough;
            contact = true;
        } else if (contact) {
            if (dot(face,hit.n) > -.45f) return;
            f = hit.n*-1;
            aim = hit.at+hit.n*125;
        }
        if ((!contact || !hit.quality) && !e.spent && !e.lunge) {
            if (up > 0 && lip(*this,w,t,wall+face*85)) return;
            if (!leap) return;
            e.spent = true;
        }
    }
    const Point next = aim-spine(f,hit.slope)*390;
    if (!fits(w,next) || !clear(w,body,aim)) {
        e.lunge = e.round = e.edge = 0;
        if (up < 0 && w.floor && w.floor(p)) { stand = true; move = Free; }
        return;
    }
    Plants pins;
    if (leap || e.spent || e.edge || e.round || e.slide || len(stride)<.5f || std::fabs(hit.slope)>.08f) {
        e.travel = {};
        if (!preview || !e.lunge) pins = place_limbs(w,aim,f,hit.slope); // JOY climb
    } else {
        pins = advance(w,e,aim,f,stride,hit.slope,delta);
        if (!anchored(pins)) {
            pins = place_limbs(w,aim,f,hit.slope);
            if (!anchored(pins)) { e.travel = {}; return; }
            e.travel = {};
        }
    }
    if (leap && !e.lunge && !anchored(pins)) e.spent = true;
    if (leap && e.lunge) pins.fixed = 0;
    if (!contact) { hit.at = aim+face*125; hit.n = face*-1; hit.matter = e.matter; }
    if (!hit.quality) hit.quality = e.rough;
    speed = len(next-p);
    if (leap && !e.lunge) e.sound = true;
    set_wall(*this,hit,next,pins);
}
