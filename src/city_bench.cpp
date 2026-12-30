#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "city_bench.h"
#include "dagger_shen.h" // DAGGER shen
#include "parlour.h" // VENICE parlour
#include "ropeway.h" // JOY rope
#include "common.h"
#include "game_tr1.h"
#include "city_life.h"
#include "city_physics.h"
#include "city_people_pose.h"
#include "city_sound.h"
#include "lara_moves.h"
#include <algorithm>
#include <cmath>

namespace trmod { namespace city { namespace bench {
namespace {
constexpr float M = 434, X = kX*1024.f, Z = kZ*1024.f, Y = 2560, turn = 65536/6.283185307f, small_ = .91f;     // her legs beside those of the recorded body
enum Part { Off, Down, Still, Up };
struct { uint8_t* item = nullptr; Part part = Off; bool round = false, ready = false; float t = 0, px = 0, pz = 0, py = 0, offX = 0, offZ = 0, off = 0, high = 208; Seat s{}; float cx = 0, cz = 0; int since = 0; } b;
template<class T> T& at(uint8_t* p, uint32_t k) { return *reinterpret_cast<T*>(p+k); }
float smooth(float x) { x = x < 0 ? 0 : x > 1 ? 1 : x; return x*x*(3-2*x); }
float wrap(float a) { return std::remainder(a,6.283185307f); }
struct Mark { float f, z, y; };
// Where her hips go: metres behind the front of the seat, metres over the ground, as the motions were made.
constexpr Mark down[] = {{0,.38f,.962f},{.45f,.20f,.8f},{.72f,.01f,.62f},{1,0,.61f}},
               round_[] = {{0,.70f,.962f},{.25f,.58f,.962f},{.45f,.46f,.952f},{.62f,.36f,.84f},{.82f,.02f,.62f},{1,0,.61f}},
               up[] = {{0,0,.61f},{.15f,.05f,.62f},{.30f,.18f,.655f},{.62f,.40f,.913f},{1,.78f,.962f}};
template<size_t N> Mark way(const Mark (&m)[N], float f) {
    size_t i = 1;
    while (i+1 < N && m[i].f < f) ++i;
    const float u = std::clamp((f-m[i-1].f)/(m[i].f-m[i-1].f),0.f,1.f);
    return {f, m[i-1].z+(m[i].z-m[i-1].z)*u, m[i-1].y+(m[i].y-m[i-1].y)*u};
}
void pose(uint8_t* it, int anim) {
    auto* rec = at<uint8_t*>(g_base,tr1::RVA_ANIMS_PTR)+tr1::ANIM_STRIDE*anim;
    at<int16_t>(it,tr1::ITEM_ANIM) = int16_t(anim);
    at<int16_t>(it,tr1::ITEM_FRAME) = at<int16_t>(rec,tr1::ANIM_FIRST_FRAME);
    at<int16_t>(it,tr1::ITEM_STATE) = at<int16_t>(it,tr1::ITEM_GOAL) = at<int16_t>(rec,tr1::ANIM_STATE);
}
int16_t& info(uint32_t k) { return at<int16_t>(tr1::lara_info(),k); }
bool wants_away() {
    const unsigned in = raw_input_flags();
    const float x = float(raw_input_axis(0)), z = float(raw_input_axis(1));
    return (in&15u) || (in&(tr1::IN_JUMP|tr1::IN_ACTION_MODERN|tr1::IN_ACTION_CLASSIC)) || x*x+z*z > 60*60;
}
// The third of the seat that is hers: the nearest one nobody sits on.
bool place(const Seat& s, const float her[3], float& cx, float& cz) {
    const float ax = s.outZ, az = -s.outX, most = s.full >= 0 ? rope::kSeatSide*M : s.half > 1.5f*M ? s.half*.6f : s.half > .7f*M ? s.half-.4f*M : 0;
    const float along = (her[0]-s.x)*ax+(her[2]-s.z)*az;
    float best = 1e9f;
    const std::lock_guard<std::mutex> lock(hurt_gate);
    for (float k : {0.f,-1.f,1.f}) {
        const float x = s.x+ax*most*k, z = s.z+az*most*k;
        bool taken = s.full >= 0 && (s.full >> (k == 0 ? 0 : k < 0 ? 1 : 2) & 1);
        for (unsigned i = 0; s.full < 0 && i < poses_out.n && !taken; ++i) {
            const auto& hips = poses_out.now[i].p[0];
            taken = std::hypot(hips.x-x,hips.z-z) < .52f*M && std::fabs(hips.y-s.y) < 1.4f*M;
        }
        const float d = std::fabs(along-most*k);
        if (!taken && d < best) { best = d; cx = x; cz = z; }
        if (!most) break;
    }
    return best < 1e8f;
}
// JOY rope. The cabin has gone on, and the bench and her place on it with it.
int cabin = -1, which = 0;
float along = 0;
bool rides() {
    if (cabin < 0) return true;
    const auto& line = rope::line();
    if (line.aboard != cabin) return false;
    rope::V edge, out;
    line.bench(cabin,which,edge,out);
    Seat& s = b.s;
    s.x = edge.x-out.x*s.front; s.y = edge.y; s.z = edge.z-out.z*s.front; s.outX = out.x; s.outZ = out.z;
    const float x = b.cx, z = b.cz;
    b.cx = s.x+s.outZ*along; b.cz = s.z-s.outX*along;
    b.px += b.cx-x; b.pz += b.cz-z;
    return true;
}
void leave() { cabin = -1; parlour::chair = parlour::sitting = false; /* VENICE parlour */ b.part = Off; b.item = nullptr; shen::chair = shen::sipping = false; } // DAGGER shen
}

bool offers(const Seat& s, const float her[3]) {
    if (b.part != Off) return false;
    const float dx = her[0]-s.x, dz = her[2]-s.z, out = dx*s.outX+dz*s.outZ;
    float x, z;
    return out > s.front*.35f && out < s.front+.95f*M && std::fabs(dx*s.outZ-dz*s.outX) < s.half+.55f*M && std::fabs(her[1]-s.y) < .45f*M && place(s,her,x,z);
}
void sit(const Seat& s, uint8_t* it, int in, int bench) {
    const float her[] = {float(at<int32_t>(it,tr1::ITEM_POS_X))-X,Y-float(at<int32_t>(it,tr1::ITEM_POS_Y)),float(at<int32_t>(it,tr1::ITEM_POS_Z))-Z};
    if (!place(s,her,b.cx,b.cz)) return;
    cabin = in; which = bench; along = (b.cx-s.x)*s.outZ-(b.cz-s.z)*s.outX; // JOY rope
    b.item = it; b.part = Down; b.t = 0; b.s = s; b.ready = false; b.since = 0;
    const float yaw = at<int16_t>(it,tr1::ITEM_ROT_Y)/turn, out = std::atan2(s.outX,s.outZ);
    b.round = std::cos(yaw-out) < .35f;
    // the seat itself, felt from above
    const float sx = b.cx+s.outX*(s.front-.2f*M), sz = b.cz+s.outZ*(s.front-.2f*M);
    const auto u = cityphys::under(sx,s.y+.75f*M,sz,0,20);
    b.high = u.y-s.y > .36f*M && u.y-s.y < .62f*M ? u.y-s.y : .48f*M;
    if (cabin >= 0) b.high = rope::kSeat*M;
    const float start = s.front-.28f*M*small_+(b.round ? .70f : .38f)*M*small_;
    b.offX = her[0]-(b.cx+s.outX*start); b.offZ = her[2]-(b.cz+s.outZ*start);
    b.off = wrap(yaw-(b.round ? out+3.14159265f : out));
    const float ear[] = {b.cx,s.y+b.high,b.cz};
    citysound::play("brush_wool",ear,.2f);
}
bool riding(int& in, int& bench, float& off) {
    if (b.part == Off || cabin < 0) return false;
    in = cabin; bench = which; off = along;
    return true;
}
bool busy() { return b.part != Off; }
bool owns(uint8_t* it) { return b.part != Off && it == b.item; }

void before(uint8_t* it, bool allowed) {
    if (b.part == Off) return;
    if (!it || it != b.item || !allowed || at<int16_t>(it,tr1::ITEM_HITPOINTS) <= 0 || info(tr1::INFO_WATER_STATUS) || info(tr1::INFO_GUN_STATUS)) { leave(); return; }
    pose(it,tr1::ANIM_STOP);
    at<int16_t>(it,tr1::ITEM_SPEED) = at<int16_t>(it,tr1::ITEM_FALL_SPEED) = 0;
}
void after(uint8_t* it) {
    if (b.part == Off || it != b.item) return;
    if (!rides()) { leave(); return; } // JOY rope
    ++b.since;
    const Seat& s = b.s;
    const float out = std::atan2(s.outX,s.outZ);
    const bool key = (shen::chair || parlour::chair) && game_focused() && !cfg_testing() && (GetAsyncKeyState('E') & 0x8000); // DAGGER shen
    const bool away = wants_away() || key;
    if (!away) b.ready = true;                              // the press that sat her down is over
    float yaw = out;
    Mark m{};
    moves::Want w;
    if (b.part == Down) {
        b.t += b.round ? 1/44.f : 1/32.f;
        const float f = (std::min)(b.t,1.f), k = 1-smooth(f/.55f);
        m = b.round ? way(round_,f) : way(down,f);
        w.move = b.round ? moves::SitTurn : moves::SitDown; w.phase = f;
        w.yaw = (b.round ? out+3.14159265f : out)+b.off*k;
        yaw = b.round ? w.yaw+3.14159265f*std::clamp((f-.08f)/.47f,0.f,1.f) : w.yaw;
        m.z = m.z*M*small_;
        w.body[0] = b.cx+s.outX*(s.front-.28f*M*small_+m.z)+b.offX*k; w.body[2] = b.cz+s.outZ*(s.front-.28f*M*small_+m.z)+b.offZ*k;
        if (b.t-(b.round ? 1/44.f : 1/32.f) < .78f && b.t >= .78f) {
            const float ear[] = {b.cx,s.y+b.high,b.cz};
            citysound::play("step_wood",ear,.12f,.82f);
        }
        if (b.t >= 1) { b.part = Still; b.t = 0; }
    } else if (b.part == Still) {
        m = down[3]; m.z = 0;
        w.move = moves::SitIdle; w.phase = -1;
        w.yaw = out;
        w.body[0] = b.cx+s.outX*(s.front-.28f*M*small_); w.body[2] = b.cz+s.outZ*(s.front-.28f*M*small_);
        if (shen::chair) { // DAGGER shen: her left hand targets the handle of the room model
            const bool action = key || (raw_input_flags() & (tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN));
            if (shen::drink(b.ready,action,quest_flag("shen_cup"))) b.ready = false;
            if (shen::sipping) {
                const auto c = shen::cup();
                w.held |= 1;
                w.hand[0][0] = X+b.cx+M*(s.outX*c.forward-s.outZ*(c.left+.055f));
                w.hand[0][1] = Y-s.y-M*(c.height+.046f);
                w.hand[0][2] = Z+b.cz+M*(s.outZ*c.forward+s.outX*(c.left+.055f));
            }
        }
        if (parlour::chair) { // VENICE parlour
            parlour::sitting=true;
            if (parlour::serving.lift) b.ready=false;
        }
        if (away && b.ready) {
            parlour::sitting=false;
            b.part = Up; b.t = 0;
            const float ear[] = {b.cx,s.y+b.high,b.cz};
            citysound::play("brush_wool",ear,.16f,1.1f);
        }
    } else {
        b.t += 1/26.f;
        // She gathers herself first: the clip begins in the middle of the lean.
        const float f = (std::min)(b.t < .4f ? b.t*b.t/.8f : b.t-.2f,1.f);
        m = way(up,f); m.z = m.z*M*small_;
        w.move = moves::SitUp; w.phase = f; w.yaw = out;
        w.body[0] = b.cx+s.outX*(s.front-.28f*M*small_+m.z); w.body[2] = b.cz+s.outZ*(s.front-.28f*M*small_+m.z);
    }
    // The legs of the recorded body are longer: the seat carries her at its own height.
    const float seated = smooth((.80f-m.y)/.18f);
    const float hips = m.y*M*small_+seated*(b.high+.062f*M-.61f*M*small_);
    w.body[1] = s.y+hips;
    // Her place in the world stays before the bench, where there is ground under her.
    const float stand = s.front+.24f*M;
    const float k = b.part == Down ? smooth(b.t/.5f) : 1;
    const float fx = b.cx+s.outX*stand, fz = b.cz+s.outZ*stand;
    if (b.part == Down && b.since == 1) { b.px = float(at<int32_t>(it,tr1::ITEM_POS_X))-X; b.pz = float(at<int32_t>(it,tr1::ITEM_POS_Z))-Z; b.py = float(at<int32_t>(it,tr1::ITEM_POS_Y)); }
    at<int32_t>(it,tr1::ITEM_POS_X) = int(std::lround(X+b.px+(fx-b.px)*k));
    at<int32_t>(it,tr1::ITEM_POS_Z) = int(std::lround(Z+b.pz+(fz-b.pz)*k));
    const float ground = cityphys::under(b.px+(fx-b.px)*k,Y-b.py+60,b.pz+(fz-b.pz)*k,60,20).y;
    if (cabin >= 0) { // JOY rope: with the floor, from the first step on
        const auto& c = rope::line().cabin[size_t(cabin)];
        const float x = b.px+(fx-b.px)*k, z = b.pz+(fz-b.pz)*k;
        at<int32_t>(it,tr1::ITEM_POS_Y) = int(std::lround(Y-rope::Line::level(rope::line().middle(cabin,rope::line().floor),c.hang,x,z)));
    }
    else if (std::fabs(ground-(Y-b.py)) < 130) at<int32_t>(it,tr1::ITEM_POS_Y) = int(std::lround(Y-ground));
    at<int16_t>(it,tr1::ITEM_ROT_Y) = at<int16_t>(g_base,tr1::RVA_MOVE_ANGLE) = int16_t(std::lround(wrap(yaw)*turn));
    at<uint16_t>(tr1::lara_info(),tr1::INFO_FLAGS_3C) &= 0x7fff;
    at<uint16_t>(it,tr1::ITEM_FLAGS) &= uint16_t(~tr1::ITEM_AIRBORNE);
    at<int16_t>(it,tr1::ITEM_SPEED) = at<int16_t>(it,tr1::ITEM_FALL_SPEED) = 0;
    pose(it,tr1::ANIM_STOP);
    w.body[0] += X; w.body[1] = Y-w.body[1]; w.body[2] += Z;
    moves::want(w);
    if (b.part == Up && b.t >= (away ? .84f : 1.2f)) leave();
}
} } }
