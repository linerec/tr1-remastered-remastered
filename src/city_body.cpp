// A blow lives in the same pose as the clothes. Jolt takes that pose only when the feet give way.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef NDEBUG
#define NDEBUG
#endif
#ifndef JPH_USE_SSE4_2
#define JPH_USE_SSE4_1
#define JPH_USE_SSE4_2
#endif
#pragma warning(push,0)
#include "tide_bay.h" // JOY tide
#include <Jolt/Jolt.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/GroupFilterTable.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/SwingTwistConstraint.h>
#pragma warning(pop)
#include "city_body.h"
#include "city_outcry.h"
#include "city_brawl_fit.h" // BRAWL
#include "city_feel.h" // FEEL
#include "city_gunplay.h"
#include "city_marks.h"
#include "city_people_pose.h"
#include "city_people.h"
#include "city_mind.h"
#include "city_citizens.h"
#include "city_walkers.h"
#include "city_physics.h"
#include "city_watch.h"
#include "city_cars.h"
#include "city_life.h"
#include "city_focus.h"
#include "mind_hooks.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace trmod {
namespace city { unsigned life_look(const walkers::Walker&); }
namespace cityphys { JPH::PhysicsSystem* fallen(std::unique_lock<std::mutex>&, float&, void (*)(JPH::PhysicsSystem*)); }
namespace mindplay { bool lay_down(int, uint32_t, uint8_t, bool); }
namespace fight {
namespace {
namespace J = JPH;
using V = J::Vec3;
using Q = J::Quat;
using city::Four;
using city::Person;
constexpr float M = 434;
constexpr uint32_t none = ~0u;
const minds::World* town = nullptr;
const minds::Now* now = nullptr;
float unit(float f) { return std::clamp(f,0.f,1.f); }
float ease(float f) { f = unit(f); return f*f*(3-2*f); }
V vec(const float* v) { return V(v[0],v[1],v[2]); }
V xyz(Four a) { return V(a.x,a.y,a.z); }
Four pack(V v,float w) { return {v.GetX(),v.GetY(),v.GetZ(),w}; }
void put(float* p,V a) { p[0]=a.GetX(); p[1]=a.GetY(); p[2]=a.GetZ(); }
V along(V v,V fallback = V::sAxisY()) { return v.NormalizedOr(fallback); }
V reflected(V v) { return V(-v.GetX(),v.GetY(),v.GetZ()); }
V position(const walkers::Pose& p) { return V(p.x,p.y,p.z); }
struct Pose { V p[30]; Q q[30]; };
constexpr int parent[] = {-1,0,1,2,3,4,3,6,7,8,9,10,9,12,3,14,15,16,17,18,17,20,0,22,23,24,0,26,27,28};
struct StandIn { const char* name; city::Act act; };
using namespace city;
constexpr StandIn bank[] = {
    {"head_hands",ActAghast},{"point_shout",ActPoint},{"knees_weep",ActWeep},{"fall_back",ActStaggered},
    {"hide_eyes",ActGrief},{"look_back",ActHurry},{"wave_off",ActMoveOn},{"grieve",ActKneel},
    {"rage_fist",ActTalkAngry},{"double_over",ActWinded},{"cover_ears",ActCower},{"wall_slide",ActLeanWall},
    {"head_l",ActJostledLeft},{"head_r",ActJostledRight},{"belly",ActWinded},{"shoulder_l",ActJostledLeft},
    {"shoulder_r",ActJostledRight},{"leg_l",ActAsideLeft},{"leg_r",ActAsideRight},{"shoved",ActStaggered},{"reel",ActJostledFront},
    {"ko_back",ActHitBack},{"ko_side",ActHitSide},{"up_back",ActGetUp},{"up_front",ActGetUp},{"crawl",ActLieFront},
    {"writhe",ActLieBack},{"limp",ActWalk},{"clutch",ActWalk},{"guard",ActCalm},{"jab",ActReach},{"cross",ActKnock},
    {"swing",ActNudge},{"kick",ActStepBack},{"shove",ActHandsOn},{"slap",ActMoveOn},{"block",ActGrief},{"duck",ActCower},
    {"taunt",ActTalkAngry},{"handbag",ActMoveOn},{"surrender",ActKneelDown},{"plead",ActCalm},{"cheek",ActHug},
    {"embrace",ActHug},{"hand_kiss",ActShakeHands},{"blow_kiss",ActShyWave},{"arm_in_arm",ActLed},{"hand_in_hand",ActLeads},
    {"bashful",ActShyWave},{"fear_step",ActBackAway},{"fear_run",ActFlee},{"fear_look",ActHurry},{"cower",ActCower},
    {"frozen",ActFrozen},{"scream",ActAghast},{"stumble",ActStaggered},{"shake",ActGrief},{"wall_lean",ActLean},
    {"weep",ActWeep},{"clutch_bag",ActHoldsBag},{"nose",ActAghast},{"nose_walk",ActWalk},{"recoil",ActStepBack},
    {"shudder",ActFright},{"gag",ActWinded},{"contempt",ActNo},{"spit",ActCough},{"wipe",ActBrushSleeve},
    {"sling",ActWalk},{"crutch",ActWalk},{"press",ActWinded},{"slide",ActHitWall},{"faint",ActHitFront},
    {"arm_hang",ActWalk},{"dizzy",ActWalk},{"press_other",ActTend},{"help_walk",ActLeads},
    {"hands_up",ActHalt},{"aim",ActHandsOn},{"aim_walk",ActWalk},{"fire",ActHandsOn},{"reload",ActHandOver},
    {"crouch_aim",ActKneel},{"in_face",ActPoint},{"baton",ActMoveOn},{"clutch_walk",ActWalk},
    {"ko_front",ActHitFront},{"die_slow",ActHitFront},{"die_stagger",ActHitBack},
    {"apart",ActHalt},{"circle",ActCalm},{"flower",ActFlowers},{"cheek_a",ActHug},{"cheek_b",ActHug}
};
struct Track {
    const StandIn* clip = nullptr;
    float time = 0, speed = 1, end = 0;
    bool round = false;
    float ahead = 0, right = 0, pace = 0;
};
struct Wound { V offset,x,y; int j,cell; float age, size; };
struct Man {
    Part part=Chest;
    How how=Fist;
    uint32_t id = none;
    Body b = {100,1,0,Up,0,0,none};
    Person base = {};
    Pose was, pose, start;
    V stump;
    Track act;
    V kick[Parts], speed[Parts];
    float hold = 0, age = 0, blend = 0, fade = 1, trail = 0;
    int rig = -1, cut = 0, bruises = 0, holes = 0;
    bool taken = false, pool = false, front = false;
    float hands[2]={};
    bool wall=false;
    bool touch = false; // BRAWL
    float fist = .2f, fist_was = .2f;                  // how far his fingers are closed
    Wound wound[4];
};
Man men[kOwnPoses];
struct Slot { uint32_t id = none; Person p = {}; } seen[kPeople];
struct Record { int day = 0; uint8_t index = 0, sign = 0; };
std::vector<Record> book;
Man* find(uint32_t id) { return id < book.size() && book[id].index ? men+book[id].index-1 : nullptr; }
bool adult(const walkers::Walker& w) {
    return w.doing != walkers::Away && !w.hid && !(w.extra & walkers::Child) && w.id < book.size() && town->book->age(w.id) >= 18;
}
bool actor(int i, Person& p) {
    if (!town || i < 0 || i >= minds::bodies()) return false;
    const auto& w = minds::body(i);
    if (!adult(w)) return false;
    if (unsigned(i) < kPeople && seen[i].id == w.id) p = seen[i].p;
    else { p = {}; p.look = uint16_t(city::life_look(w)); }
    put(p.now.p,position(w.now)); p.now.yaw = w.now.yaw;
    return true;
}
bool sample_pose(Pose& out, Person p, Track* t = nullptr) {
    Take k;
    float length = 0;
    auto& s = p.now;
    const char* name = t && t->clip ? t->clip->name : nullptr;
    if (name) {
        s.act = t->clip->act; s.beach = 0; s.since = t->time; s.manner = MannerPlain;
        if (s.act == ActWalk) s.manner = MannerLimping;
    }
    if (!sample(p,now->seconds,name,s.since,k,length)) return false;
    if (name) {
        float duration = people_lasts(p.look,Act(s.act));
        t->end = length > 0 ? length : duration > 0 ? duration : 3.f;
        t->ahead = k.ahead; t->right = k.right; t->pace = k.pace;
        if (swing_of(name)!=Other) { // BRAWL: keep the recorded step inside a palm's breadth.
            const float f=52.f/std::max(52.f,std::hypot(k.ahead,k.right));
            t->ahead*=f; t->right*=f;
        }
        if (!length && s.act >= ActAsideLeft && s.act <= ActStaggered) {
            Went d = people_went(p.look,Act(s.act),s.since);
            t->ahead = d.ahead*M; t->right = d.right*M;
        }
    }
    // FEEL: the bank's fear_run retreats facing the shot. Keep the upper take at
    // recorded speed, riding the forward pelvis and feet driven by metres walked.
    if (name && t->round && (!strcmp(name,"fear_run") || !strcmp(name,"fear_look") || !strcmp(name,"look_back") || !strcmp(name,"hand_in_hand") || !strcmp(name,"arm_in_arm"))) {
        Take feet;
        s.act=ActRun;
        if (sample(p,now->seconds,nullptr,0,feet,length)) {
            k.hips=feet.hips;
            k.turn[0]=feet.turn[0];
            for (int j=22;j<30;++j) k.turn[j]=feet.turn[j];
        }
    }
    Q yaw = Q::sRotation(V::sAxisY(),s.yaw);
    for (int j=0;j<30;++j) {
        Four a = k.turn[j];
        Q r = j ? out.q[parent[j]] : yaw;
        out.q[j] = r*Q(a.x,-a.y,-a.z,a.w);
        out.p[j] = j ? out.p[parent[j]]+r*reflected(xyz(k.off[j]))*k.scale
                     : vec(s.p)+(yaw*reflected(xyz(k.hips))+V(0,k.lift,0))*k.scale;
    }
    return true;
}
void blend(Pose& p,const Pose& from,float f) {
    if (f >= 1) return;
    // Interpolate turns about each joint. A rising torso must not shorten halfway round.
    const Pose target=p;
    p.p[0]=from.p[0]+(target.p[0]-from.p[0])*f;
    p.q[0]=from.q[0].SLERP(target.q[0],f);
    for (int j=1;j<30;++j) {
        int a=parent[j];
        Q u=from.q[a].Conjugated(), v=target.q[a].Conjugated();
        V off=u*(from.p[j]-from.p[a]);
        p.p[j]=p.p[a]+p.q[a]*(off+(v*(target.p[j]-target.p[a])-off)*f);
        p.q[j]=p.q[a]*((u*from.q[j]).SLERP(v*target.q[j],f));
    }
}
constexpr int first[] = {4,1,1,7,15,22,26}, last[] = {5,21,21,13,21,25,29};
void pivot(Pose& p,int a,int b,Q q) {
    for (int j=a;j<=b;++j) {
        p.p[j] = p.p[a]+q*(p.p[j]-p.p[a]);
        p.q[j] = q*p.q[j];
    }
}
Man* acquire(int i) {
    Person p;
    if (!actor(i,p)) return nullptr;
    uint32_t id = minds::body(i).id;
    if (auto m = find(id)) return m;
    for (auto& m:men) if (m.id == none) {
        if (!sample_pose(m.pose,p)) return nullptr;
        m.id = id; book[id].index = uint8_t(&m-men+1);
        m.was = m.start = m.pose; m.base = p;
        for (int j=0;j<Parts;++j) m.speed[j] = m.kick[j] = V::sZero();
        return &m;
    }
    return nullptr;
}
bool play(Man& m,const char* name,float speed = 1,bool round = false) {
    if (!name || !*name) { m.start=m.pose; m.blend=0; m.act={}; return true; }
    if (!strcmp(name,"circle")) name="guard";
    for (const auto& a:bank) if (!strcmp(name,a.name)) {
        if (round && m.act.clip == &a && m.act.round) { m.act.speed = speed; return true; }
        m.fade=1; m.act = {&a,0,speed,0,round}; m.start = m.pose; m.blend = 0;
        return true;
    }
    return false;
}
struct Segment { int j, end; Part part; float radius, mass; };
constexpr Segment segments[] = {
    {0,2,Belly,.137f,17},{2,4,Chest,.155f,24},{5,5,Head,.112f,5},
    {7,8,ArmL,.068f,2.6f},{8,9,ArmL,.055f,1.9f},{15,16,ArmR,.068f,2.6f},{16,17,ArmR,.055f,1.9f},
    {22,23,LegL,.093f,8},{23,24,LegL,.071f,5},{26,27,LegR,.093f,8},{27,28,LegR,.071f,5}
};
V end_of(const Pose& p,Segment s) {
    V a = p.p[s.j], b = p.p[s.end];
    if (s.j == 5) return a+along(a-p.p[4])*65;
    if (s.end == 9 || s.end == 17) return b+along(b-a)*57;
    if (s.end == 24 || s.end == 28) return b+along(b-a)*19;
    return b;
}
// Sweep the point against a capsule enlarged by the fist. Include the round ends and starts inside.
float enter(V origin,V way,V a,V b,float r) {
    V u = along(b-a), d = origin-a;
    float h = (b-a).Length(), x = d.Dot(u), y = way.Dot(u);
    if ((d-u*std::clamp(x,0.f,h)).LengthSq() <= r*r) return 0;
    const auto root = [r](V p,V v) {
        float c = v.LengthSq(), f = p.Dot(v), det = f*f-c*(p.LengthSq()-r*r);
        return det >= 0 && c > 1e-7f && f < 0 ? (-f-std::sqrt(det))/c : 1e20f;
    };
    float t = root(d-u*x,way-u*y);
    if (t >= 0 && x+y*t >= 0 && x+y*t <= h) return t;
    return std::min(root(d,way),root(origin-b,way));
}
bool trace(V o,V v,float reach,float radius,uint32_t except,Hit& hit) {
    if (!town || reach < 0) return false;
    bool any = false;
    for (int i=0,n=minds::bodies();i<n;++i) {
        const auto& w = minds::body(i);
        if (w.doing == walkers::Away || w.id == except) continue;
        V rel = position(w.now)+V(0,370,0)-o;
        if ((rel-v*std::clamp(rel.Dot(v),0.f,reach)).LengthSq() > (1150+radius)*(1150+radius)) continue;
        if (!adult(w) || minds::indoors(i) != (now->room >= 0)) continue;
        Person p;
        Pose temp;
        Man* m = find(w.id);
        if (m && (m->taken || m->b.points <= 0)) continue;
        if (!m && (!actor(i,p) || !sample_pose(temp,p))) continue;
        const Pose& pose = m ? m->pose : temp;
        for (Segment s:segments) {
            V a = pose.p[s.j], b = end_of(pose,s);
            float r = s.radius*M, t = enter(o,v,a,b,r+radius);
            if (t < 0 || t > reach) continue;
            V pt = o+v*t, u = along(b-a), normal = along(pt-a-u*std::clamp((pt-a).Dot(u),0.f,(b-a).Length()),-v);
            hit = {w.id,s.part,t,{},{}};
            put(hit.at,pt-normal*radius); put(hit.out,normal);
            reach = t; any = true;
        }
    }
    return any;
}
#include "city_body_fall.inl"
#include "city_body_blood.inl"
} // namespace

bool ray(const float* from,const float* dir,float reach,uint32_t except,Hit& h) {
    return vec(dir).LengthSq() > 0 && trace(vec(from),along(vec(dir)),reach,0,except,h);
}
bool sweep(const float* a,const float* b,float r,uint32_t except,Hit& h) {
    V v = vec(b)-vec(a);
    return trace(vec(a),along(v),v.Length(),std::max(0.f,r),except,h);
}
void mark(Mark kind,const float* at,const float* normal,float radius) { surface(kind,vec(at),vec(normal),radius); }
const Body* body(uint32_t id) { auto m = find(id); return m ? &m->b : nullptr; }
bool still(uint32_t id) {
    const auto m = find(id);
    return m && !m->taken && (m->hold>0 || m->b.phase==Reels || m->b.points<=0 || m->b.phase==GetsUp
        || (m->b.phase==Wounded && m->age<6));
}
float lame(uint32_t id) {
    const auto m = find(id);
    return m && m->b.phase==Wounded && (m->b.hurt & ((1<<LegL)|(1<<LegR))) ? 1.f : 0;
}
float pace(uint32_t id) { return 1.f-.49f*lame(id); }
uint8_t worn(uint32_t id) {
    return blood && id<book.size() && now && int(now->minute/1440)!=book[id].day ? book[id].sign : 0;
}
bool does(uint32_t id,const char* name,float speed,bool round) {
    if (!town || !(speed>0)) return false;
    auto m = acquire(minds::slot_of(id));
    return m && !m->taken && !still(id) && play(*m,name,speed,round);
}
float clip_time(uint32_t id,const char** clip) {
    auto m = find(id);
    const auto a = m ? m->act.clip : nullptr;
    if (clip) *clip = a ? a->name : nullptr;
    return a ? m->act.time : -1;
}
bool hand(uint32_t id,bool right,float* at) {
    if (!town) return false;
    Pose temp;
    Person p;
    auto m = find(id);
    if (!m && (!actor(minds::slot_of(id),p) || !sample_pose(temp,p))) return false;
    const Pose& k = m ? m->pose : temp;
    int j = right ? 17 : 9;
    put(at,k.p[j]+along(k.p[j+1]-k.p[j])*39);
    return true;
}
bool chest(uint32_t id,float* at) {
    const auto m = find(id);
    if (m) put(at,m->pose.p[3]);
    return m;
}
#include "city_brawl_pose.inl" // BRAWL
void freeze(uint32_t id,float ms) {
    if (auto m=find(id)) m->hold = std::max(m->hold,std::min(.15f,ms*.001f));
}
void mend(uint32_t id,float points) {
    auto m = find(id);
    if (!m || m->taken || !(points>0) || m->b.phase==Dead) return;
    if (m->b.points<=0) { if (m->b.phase==OutCold) m->age=7; return; }
    m->b.points = std::min(100.f,m->b.points+points);
    if (m->b.points > 35 && m->b.phase==Wounded) { outcry::cut(id); m->b.phase=Up; m->act={}; m->b.since=now->seconds; }
    if (m->b.points==100) m->b.hurt=0;
}
bool strike(uint32_t id,const Blow& hit) {
    if (!town || hit.part>=Parts || !(hit.power>=0) || id>=book.size()) return false;
    int slot = minds::slot_of(id);
    auto who = acquire(slot);
    if (!who || who->id!=id || who->taken || who->b.points<=0) return false;
    Man& m = *who;
    auto& b = m.b;
    const auto w = minds::body(slot);
    if(hit.how==ByCar || hit.how==ByFall) shock(hit.how==ByCar?outcry::Road:outcry::Fall,w.now.x,w.now.z,id);
    m.part=hit.part; m.how=hit.how;
    const Part part = hit.part;
    const bool shot = hit.how==Bullet || hit.how==Pellet;
    const bool fatal = shot && part==Head;
    const float power = hit.how==Shoved ? std::min(12.f,hit.power) : hit.power;
    b.points = fatal ? 0.f : std::max(0.f,b.points-power);
    b.hurt |= uint8_t(1<<part); b.since = now->seconds; b.by = hit.from;
    m.age = 0; m.fade = 1; m.pool=m.wall=false;
    V dir = along(vec(hit.dir),V::sAxisZ());
    bool left = dir.Dot(Q::sRotation(V::sAxisY(),w.now.yaw)*V::sAxisX())>=0;
    if (shot) freeze(id,40);
    bleed(m,hit,dir);
    if (!book[id].sign && (b.points<=45 || shot || m.bruises>=2)) {
        book[id].day = int(now->minute/1440);
        book[id].sign = part==ArmL || part==ArmR ? Sling : part==Head && !shot ? BlackEye : HeadDressed;
    }
    bool ambulance = b.points>0 && ((hit.how==ByCar && power>=65) ||
        (shot && b.points<=21 && (part==Chest || part==Belly)));
    if (!b.points || ambulance) {
        bool kill = !b.points && mindplay::hooks().killing.load() && (shot || hit.how==ByCar || hit.how==ByFall || hit.how==Blunt);
        if (kill || ambulance) m.taken = mindplay::lay_down(slot,hit.from,hit.how==ByCar ? 2 : 1,!kill);
        if (m.taken && kill && blood>=3 && ((hit.how==Pellet && power>=90) || (hit.how==ByCar && power>=180))) {
            const int joint_of[] = {5,0,0,8,16,23,27};
            m.cut = joint_of[part];
            if (m.cut) {
                int j = parent[m.cut];
                m.stump = m.pose.q[j].Conjugated()*(m.pose.p[m.cut]-m.pose.p[j]);
            }
        }
        b.points = 0;
        b.phase = m.taken ? kill ? Dead : Wounded : Falls;
        V vel = (position(w.now)-position(w.was))*(30/M);
        if (vel.LengthSq()>49) vel = along(vel)*7;
        m.act = {}; m.start = m.pose; m.blend = 0;
        outcry::hurt(id,part,hit.how,power,b.phase);
        if (!fall(m,vel,dir,hit)) { m.cut=0; play(m,"ko_back"); }
        if(m.cut) shock(outcry::Torn,w.now.x,w.now.z,id);
        return true;
    }
    b.phase = Reels;
    outcry::hurt(id,part,hit.how,power,b.phase);
    const char* names[] = {left ? "head_l":"head_r","reel","belly","shoulder_l","shoulder_r","leg_l","leg_r"};
    play(m,hit.how==Shoved ? "shoved" : names[part],1.24f);
    // A short angular impulse on top of the take. Keep the velocity on a second contact.
    V axis = V::sAxisY().Cross(dir);
    if (part==Belly || part>=ArmL) axis = -axis;
    if (part==Head) axis += V(0,left ? .68f : -.68f,0);
    m.speed[part] += along(axis,V::sAxisX())*(8+unit(power/55)*13);
    V pulse=along(axis,V::sAxisX())*.115f;
    m.kick[part] += pulse;
    // Even the first held frame has the contact in it.
    pivot(m.pose,first[part],last[part],Q::sRotation(along(pulse),pulse.Length()));
    return true;
}
void fetched(uint32_t id) {
    if (auto m = find(id)) {
        if(m->taken || m->b.hurt || minds::slot_of(id)<0) outcry::cut(id);
        release(*m); *m = {}; book[id].index = 0; }
}
bool resting(uint32_t id,float& x,float& y,float& z,float& yaw) {
    auto m = find(id);
    if (!m || m->rig>=0 || m->age<.35f || !m->pool) return false;
    const V a = m->pose.p[0], d = a-m->pose.p[5];
    yaw = std::atan2(d.GetX(),d.GetZ());
    x = a.GetX()+std::sin(yaw)*.9f*M; z = a.GetZ()+std::cos(yaw)*.9f*M;
    y = a.GetY()-.14f*M;
    return true;
}
void clear_bodies() {
    for (auto& m:men) if (m.id!=none) fetched(m.id);
    for (auto& s:marks) s.at.w=0;
    for (auto& d:spray) d.life=0;
    for (auto& a:mist) a.age=1;
    pools_n=0;
    for (auto& sole:shoes) sole={};
    on_her = 0;
    for (auto& s:seen) s.id=none;
    publish();
}
// Optional tail of the town's memory. Keep only a citizen, a day and a dressing.
constexpr uint32_t signs_tag=0x4e474953;
void keep_signs(std::vector<uint8_t>& out) {
    size_t begin=out.size();
    auto pair=[&](uint32_t a,uint32_t b) {
        uint32_t row[]={a,b};
        auto p=reinterpret_cast<const uint8_t*>(row);
        out.insert(out.end(),p,p+sizeof row);
    };
    for (uint32_t i=0;i<book.size();++i) if (book[i].sign)
        pair(i,(uint32_t(book[i].day)<<8)|book[i].sign);
    if (out.size()>begin) pair(uint32_t(out.size()-begin),signs_tag);
}
size_t read_signs(const uint8_t* data,size_t size) {
    for (auto& r:book) r.sign=0;
    uint32_t row[2];
    if (size<sizeof row) return size;
    memcpy(row,data+size-sizeof row,sizeof row);
    if (row[1]!=signs_tag || row[0]%sizeof row || row[0]>size-sizeof row) return size;
    size-=sizeof row;
    size_t start=size-row[0];
    for (size_t i=start;i<size;i+=sizeof row) {
        memcpy(row,data+i,sizeof row);
        if (row[0]>=book.size() || town->book->age(row[0])<18) continue;
        auto& r=book[row[0]];
        r.day=int(row[1]>>8); r.sign=uint8_t(row[1]);
    }
    return start;
}
void street(const minds::World* w,const minds::Now* n) {
    clear_bodies();
    town = w; now = n;
    book.assign(w ? w->book->citizens() : 0,{});
}
namespace {
// Set the next take on the patch of ground on which Jolt actually left the hips.
bool ground(Man& m) {
    const V a = m.pose.p[0], d = m.pose.p[5]-a;
    V right = m.pose.p[15]-m.pose.p[7];
    m.front = right.Cross(d).GetY()<0;
    auto floor=cityphys::under(a.GetX(),a.GetY(),a.GetZ(),0);
    if (floor.matter==cityphys::WATER || std::abs(floor.y-a.GetY())>420) return false;
    put(m.base.now.p,V(a.GetX(),floor.y,a.GetZ()));
    m.base.now.yaw=std::atan2(d.GetX(),d.GetZ())+(m.front ? 0 : 3.14159265f);
    return true;
}
void aid(Man& m,float dt) {
    if (!m.act.clip) {
        if (!ground(m)) return;
        play(m,m.front ? "crawl":"writhe");
    }
    auto& t=m.act;
    if (t.end>0 && t.time>=t.end) return;
    t.time+=dt;
    sample_pose(m.pose,m.base,&t);
    if (m.front && t.time<4 && m.fade==1) {
        cityphys::Walk step;
        step.height=240; step.who=-1;
        V a=vec(m.base.now.p);
        put(step.from,a);
        put(step.to,a+Q::sRotation(V::sAxisY(),m.base.now.yaw)*V(0,0,dt*std::clamp(t.pace,62.f,119.f)));
        V next=vec(cityphys::slide(step).pos);
        auto h=cityphys::under(next.GetX(),a.GetY(),next.GetZ(),45);
        if (h.matter!=cityphys::WATER && std::abs(h.y-a.GetY())<40) {
            next.SetY(h.y); put(m.base.now.p,next);
            if (blood>=2 && (m.trail-=dt)<=0 && (next-a).LengthSq()>.1f) {
                m.trail=.54f;
                stain(Smear,a+V(0,80,0),a-V(0,120,0),87);
            }
        }
    }
    blend(m.pose,m.start,ease(t.time/.87f));
}
void rise(Man& m,int i) {
    if (!ground(m)) return;
    if (i<minds::first_indoor()) {
        auto w = minds::body(i);
        w.now.x=m.base.now.p[0]; w.now.y=m.base.now.p[1]; w.now.z=m.base.now.p[2];
        w.now.yaw=m.base.now.yaw; w.was=w.now;
        const_cast<walkers::Walkers*>(town->folk)->divert(i,w);
    }
    m.age = 0; m.b.phase=GetsUp; m.b.since=now->seconds;
    play(m,m.front ? "up_front" : "up_back");
}
void recoil(Man& m,float dt) {
    for (int j=0;j<Parts;++j) {
        V& a = m.kick[j]; V& v = m.speed[j];
        if (a.LengthSq()+v.LengthSq()<1e-6f) continue;
        V u = v+a*18;
        float f = std::exp(-15*dt);
        a = (a+u*dt)*f; v = (v-u*(18*dt))*f;
        float angle = std::min(a.Length(),j==Head ? .39f : .28f);
        Q q = Q::sRotation(along(a),angle);
        pivot(m.pose,first[j],last[j],q);
        if (j==Head || j>=ArmL) pivot(m.pose,2,21,Q::sRotation(along(a),angle*.38f));
    }
    if (const float lift=pistol_lift(m.id)) {      // GUNS: the pistol kicks both wrists up
        const V across=along(m.pose.p[15]-m.pose.p[7],V::sAxisX());
        const Q wrist=Q::sRotation(across,-lift);
        pivot(m.pose,9,13,wrist);
        pivot(m.pose,17,21,wrist);
    }
    if(float f=glance_back(m.id)) {
        pivot(m.pose,1,21,Q::sRotation(V::sAxisY(),.50f*f));
        pivot(m.pose,4,5,Q::sRotation(V::sAxisY(),1.28f*f));
    }
    if (float f=duck(m.id)) { // FEEL: keep the running feet on the second report
        V across=Q::sRotation(V::sAxisY(),m.base.now.yaw)*V::sAxisX();
        pivot(m.pose,1,21,Q::sRotation(across,.34f*f));
    }
}
// FEEL: keep the pressure take on the moving chest. The elbow in the take supplies the bend.
void press(Man& m) {
    int i;
    const auto c=focus::town().member(m.id,i);
    if (!c || !c->down || c->m[i].role!=focus::Helper) return;
    auto patient=find(c->event.subject);
    if (!patient || patient->b.phase!=Wounded) return;
    auto& p=m.pose;
    const V chest=patient->pose.p[3];
    const float weight=ease(m.blend/.32f);
    for (int shoulder : {7,15}) {
        const int elbow=shoulder+1, wrist=shoulder+2;
        V palm=along(p.p[wrist+1]-p.p[wrist])*39;
        V target=chest+V(0,M*(shoulder==7?.175f:.198f),0)-palm;
        V root=p.p[shoulder], arm=p.p[elbow]-root, fore=p.p[wrist]-p.p[elbow];
        V reach=p.p[wrist]+(target-p.p[wrist])*weight-root;
        const float a=arm.Length(), b=fore.Length(), d=std::clamp(reach.Length(),std::abs(a-b)+1,a+b-1);
        V axis=along(reach), bend=along(arm-axis*arm.Dot(axis),V::sAxisX());
        float u=(a*a-b*b+d*d)/(2*d);
        V upper=axis*u+bend*std::sqrt(std::max(0.f,a*a-u*u));
        Q q=Q::sFromTo(along(arm),along(upper));
        pivot(p,shoulder,shoulder+6,q);
        Q r=Q::sFromTo(along(q*fore),along(axis*d-upper));
        pivot(p,elbow,shoulder+6,r);
        pivot(p,wrist,shoulder+6,(r*q).Conjugated());
    }
}
// After the solve only. A body caught on folded knees against a shop settles
// into the bank's seated finish, anchored to the actual plane of the front.
void at_wall(Man& m) {
    const V hip=m.pose.p[0], head=m.pose.p[5];
    if (m.cut || (head-hip).GetY()<.34f*M) return;
    auto floor=cityphys::under(hip.GetX(),hip.GetY(),hip.GetZ(),0);
    if (floor.matter==cityphys::WATER || std::abs(hip.GetY()-floor.y)>M*.7f) return;
    V back=along(V((head-hip).GetX(),0,(head-hip).GetZ()),V::sAxisZ());
    float a[3],b[3];
    put(a,hip); put(b,hip+back*345);
    auto wall=cityphys::ray(a,b,(1u<<cityphys::WALL)|(1u<<cityphys::BUILDING));
    if (!wall.hit || std::abs(wall.normal[1])>.2f) return;
    Person base=m.base;
    V n=vec(wall.normal), p=vec(wall.at)+n*(.36f*M);
    p.SetY(floor.y); put(base.now.p,p);
    base.now.yaw=std::atan2(n.GetX(),n.GetZ());
    base.now.act=ActLieWall; base.now.beach=0; base.now.manner=MannerPlain; base.now.since=1;
    if (sample_pose(m.start,base)) { m.wall=true; m.blend=0; }
}
void advance(Man& m,float dt) {
    int i = m.taken ? -1 : minds::slot_of(m.id);
    if (!m.taken && i<0) { fetched(m.id); return; }
    auto& b = m.b;
    m.was=m.pose; m.age+=dt; m.fist_was=m.fist;
    m.fist+=std::clamp(closed(m)-m.fist,-dt*4.5f,dt*7.f);
    for (auto& w:m.wound) if (w.size) {
        w.age+=dt;
        V spot=m.pose.p[w.j]+m.pose.q[w.j]*w.offset;
        for (int side=0;side<2;++side) {
            int j=side ? 17 : 9;
            V palm=m.pose.p[j]+along(m.pose.p[j+1]-m.pose.p[j])*37;
            if ((spot-palm).LengthSq()<85*85) m.hands[side]=unit(m.hands[side]+dt*6);
        }
    }
    float move = std::max(0.f,dt-m.hold);
    m.hold=std::max(0.f,m.hold-dt);
    if (!b.points && b.phase!=GetsUp) {
        if (m.rig>=0) {
            if (!read_back(m,dt)) return;
            at_wall(m);
        }
        if (m.wall && m.blend<.68f) {
            m.pose=m.start;
            blend(m.pose,m.was,unit(dt/(.68f-m.blend)));
            m.blend+=dt;
            if (m.blend<.68f) return;
        }
        if (m.act.clip && !m.pool) {
            m.act.time+=move;
            sample_pose(m.pose,m.base,&m.act);
            blend(m.pose,m.start,ease(m.age/.16f));
            if (m.act.time<m.act.end) return;
            m.act={};
        }
        if (b.phase==Falls) { outcry::cut(m.id); b.phase=OutCold; b.since=now->seconds; }
        if (!m.pool) {
            m.pool=true;
            if (blood>=2 && (m.holes || m.bruises>=2)) {
                V p=m.pose.p[m.bruises ? 5 : 2];
                if (m.holes) {
                    auto& w=m.wound[(m.holes-1)%4];
                    p=m.pose.p[w.j]+m.pose.q[w.j]*w.offset;
                }
                stain(Pool,p+V(0,142,0),p-V(0,710,0),158+dice()*19);
            }
        }
        if (!m.wall && m.taken && b.phase==Wounded) aid(m,move);
        if (m.taken || m.age<7) return;
        rise(m,i);
    }
    if (move<=0) return;
    auto& t=m.act;
    if (t.clip) {
        t.time+=move*t.speed;
        if (t.end>0 && t.time>=t.end) {
            if (t.round) t.time=std::fmod(t.time,t.end);
            else {
                m.start=m.pose; m.blend=0; t={};
                if (b.phase==GetsUp) b.points=45;
                b.phase=b.points<=35 ? Wounded : Up; b.since=now->seconds;
                if (b.phase==Wounded) {
                    play(m,lame(m.id) ? "limp":"clutch_walk",1,true);
                    outcry::wound(m.id,m.part,m.how);
                }
            }
        }
    }
    if (b.phase==Wounded && blood>=2 && m.holes && (m.trail-=move)<=0) {
        m.trail=.42f+dice()*.23f;
        V p=m.pose.p[0];
        stain(Drop,p,p-V(0,620,0),19+dice()*12);
    }
    if (!t.clip && b.phase==Up && !b.hurt && !worn(m.id)) {
        m.fade=unit(m.fade-move*4);
        if (!m.fade) { fetched(m.id); return; }
    }
    m.blend+=move;
    float ahead=t.ahead, right=t.right;
    sample_pose(m.pose,m.base,&t);
    if (!t.clip && worn(m.id)==Sling) {
        Track arm;
        for (const auto& a:bank) if (a.act==ActWalk && !strcmp(a.name,"sling")) arm.clip=&a;
        arm.time=std::fmod(m.age,5.f);
        Pose raised;
        if (sample_pose(raised,m.base,&arm)) {
            V offset=m.pose.p[7]-raised.p[7];
            for (int j=7;j<=13;++j) { m.pose.q[j]=raised.q[j]; m.pose.p[j]=raised.p[j]+offset; }
        }
    }
    const float walk=b.phase==Wounded && m.age<6 ? move*(t.pace>0 ? t.pace : 265.f) : 0;
    pair_pose(m); // BRAWL
    if (stance(t)) { t.ahead=ahead; t.right=right; } // BRAWL
    // FEEL already moved this runner by his stride, including the turn and the stumble.
    if (i < minds::first_indoor() && (walk>0 || t.ahead!=ahead || t.right!=right) && !fleeing(m.id)) {
        auto w=minds::body(i);
        V start=position(w.now);
        cityphys::Walk step;
        put(step.from,start);
        put(step.to,start+Q::sRotation(V::sAxisY(),w.now.yaw)*V(t.right-right,0,t.ahead-ahead+walk));
        step.who=-1;
        auto landed=cityphys::slide(step);
        V delta=vec(landed.pos)-start;
        auto under=cityphys::under(landed.pos[0],w.now.y,landed.pos[2],85);
        if (under.matter==cityphys::WATER || std::abs(under.y-w.now.y)>98) delta=V::sZero();
        else delta.SetY(under.y-w.now.y);
        for (auto& p:m.pose.p) p+=delta;
        w.now.x+=delta.GetX(); w.now.y+=delta.GetY(); w.now.z+=delta.GetZ();
        put(m.base.now.p,position(w.now));
        const_cast<walkers::Walkers*>(town->folk)->divert(i,w);
    }
    blend(m.pose,m.start,ease(m.blend/(b.phase==Reels ? .058f : b.phase==GetsUp ? .52f : .22f)));
    recoil(m,move);
    const auto swing=t.clip?swing_of(t.clip->name):Other; // BRAWL
    m.touch=swing!=Other && b.phase==Up && contact(m,swing);
    if (t.clip && t.clip->act==ActTend) press(m); // FEEL
}
}
void body_step(float dt) {
    if (!town || !(dt>0)) return;
    settle(dt);
    for (auto& m:men) if (m.id!=none) advance(m,dt);
}
void dress(int slot,uint32_t id,Person& p) {
    if (id>=book.size()) return;
    prints(slot,id,p);
    if (unsigned(slot)<kPeople) seen[slot]={id,p};
    auto m=find(id);
    if (!m && worn(id) && slot>=0) m=acquire(slot);
    if (!m || m->taken!=(slot<0)) return;
    if (slot>=0) {
        V delta=vec(p.now.p)-vec(m->base.now.p);
        m->base=p;
        if (m->b.points>0 && !still(id)) for (auto& v:m->pose.p) v+=delta;
        step_guard(*m); // BRAWL
    } else {
        float x,z,yaw,up,f;
        if (watch::carried(id,x,z,yaw,up,f)) m->fade=1-f;
    }
    if (m->b.hurt) { p.now.mien=MienPain; p.now.felt=m->b.points ? 225 : 90; }
    // Negative values outside the episode's range carry the identity through the copied list.
    p.was.injury[3]=p.now.injury[3]=-100.f-float(id);
}
void publish() {
    std::lock_guard<std::mutex> lock(hurt_gate);
    poses_out.n=0;
    spots(poses_out);
    for (auto& m:men) if (m.id!=none) {
        unsigned n=poses_out.n++;
        poses_out.id[n]=m.id;
        paint(poses_out.was[n],handed(m.was,m.fist_was),m,m.fade); paint(poses_out.now[n],handed(m.pose,m.fist),m,m.fade);
    }
}
} }
