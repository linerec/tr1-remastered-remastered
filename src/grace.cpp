// The game's animation goes on underneath: movement, timing, collision and commands stay as they are. Only what is drawn is another clip of
// lara_moves.bin. Whoever has asked for a pose of his own in this tick goes first; with a gun or a flare in her hands the arms stay the game's.
#include "grace.h"
#include "common.h"
#include "engine.h"
#include "city_climb.h"
#include "film_play.h"
#include "hook.h"
#include "lara_moves.h"
#include "posture_play.h"
#include "grace_legs.h"
#include "vehicle_rt.h"
#include <cmath>
#include <cstring>

namespace trmod { namespace grace {
namespace {
using moves::Move;
constexpr float rad=3.14159265f/32768;
int16_t word(const uint8_t* p,uint32_t off) { int16_t v; std::memcpy(&v,p+off,sizeof v); return v; }
int32_t wide(const uint8_t* p,uint32_t off) { int32_t v; std::memcpy(&v,p+off,sizeof v); return v; }

enum How : uint8_t { Clock,             // by time from its beginning; goes on into her standing until it is done
                     Follow,            // with the game's animations, over the whole run of them
                     Flight,            // by how fast she rises and falls: -100 the leap, 0 the top, 100 the ground at the same height
                     Round };           // over and over
struct Row {
    int16_t first,last;                 // the game's animations
    Move move;
    How how;
    moves::Hips hips;
    float from,to;                      // of the clip
    int16_t ticks;                      // Clock and Round: how long the clip lasts; Follow: ticks of the whole run
    int8_t side;                        // 1: the clip's other side
};
// Both animations of one leap stand in one row's reach: she tucks nowhere.
constexpr Row rows[]={
    {82,82,moves::SoftLand,Clock,moves::Rooted,0,1,26,0},
    {31,31,moves::SoftLand,Clock,moves::Rooted,0,1,26,0},
    {24,24,moves::HardLand,Clock,moves::Rooted,0,1,42,0},
    {146,148,moves::RollTurn,Follow,moves::Travels,0,1,32,0},
    {151,151,moves::RollOn,Follow,moves::Travels,0,1,27,0},
    {17,17,moves::LeapRun,Flight,moves::Engines,0,1,0,1},
    {19,19,moves::LeapRun,Flight,moves::Engines,0,1,0,0},
    {77,77,moves::LeapStand,Flight,moves::Engines,0,1,0,0},
    {22,23,moves::FallOpen,Round,moves::Engines,0,1,60,0},
    {93,93,moves::FallOpen,Round,moves::Engines,0,1,60,0},
    {34,35,moves::FallOpen,Round,moves::Engines,0,1,60,0},
    {11,11,moves::StandEasy,Round,moves::Rooted,0,1,120,0},
    {103,103,moves::StandEasy,Round,moves::Rooted,0,1,120,0},
    {162,165,moves::StandEasy,Round,moves::Rooted,0,1,120,0},
    {86,86,moves::SwimKick,Round,moves::Engines,0,1,40,0},
    {87,87,moves::SwimGlide,Round,moves::Engines,0,1,90,0},
    {108,108,moves::TreadDeep,Round,moves::Engines,0,1,70,0},
    {110,110,moves::TreadTop,Round,moves::Engines,0,1,60,0},
    {116,116,moves::SwimTop,Round,moves::Engines,0,1,40,0},
    {97,97,moves::PullUp,Follow,moves::Engines,0,1,74,0},
    {42,42,moves::StepUp,Follow,moves::Engines,0,1,66,0},
    {50,50,moves::SwingUp,Follow,moves::Engines,0,1,28,0},
    {111,111,moves::WaterOut,Follow,moves::Engines,0,1,46,0},
    {95,96,moves::HangEasy,Round,moves::Engines,0,1,90,0},
};
struct State {
    const Row* row=nullptr;
    const uint8_t* item=nullptr;
    int level=-1,anim=-1,run=0;         // ticks since the row began
    float t=0;                          // 0..1 of from..to
    float base=0;                       // which way the clip faces: it does its own turning
    int16_t yaw=0;
    bool standing=false;
    street::V from[2];                  // her boots where she came to stand, in the item's own axes
    int first=0;                        // the one that steps first
    bool steps=false;
    float turned=0;                     // on the spot, since she set her boots down
} s;
int logging=-1;

// Coming to rest she does not slide into her stance: one boot after the other is lifted and set down in its place.
constexpr street::V kStance[2]={{-45.3f,-47.4f,75.3f},{30.7f,-47.f,37.f}};      // the balls of her boots in the clip
constexpr int kStep=8;
street::V turned(street::V v,float yaw) {
    const float c=std::cos(yaw),n=std::sin(yaw);
    return {v.x*c+v.z*n,v.y,v.z*c-v.x*n};
}
void settle(const uint8_t* it,float yaw,moves::Want& w) {
    if (!s.run) {
        posture::Joint j[posture::Pieces];
        s.steps=posture::read(it,j);
        float far_[2]={};
        for (int i=0;i<2 && s.steps;++i) {
            const posture::Joint& a=j[3+3*i];
            s.from[i]=turned(a.p+a.r.y*8+a.r.z*32,-yaw);
            s.from[i].y=(std::min)(s.from[i].y,kStance[i].y);
            far_[i]=norm(s.from[i]-kStance[i]);
            if (far_[i]>330) s.steps=false;                        // brought here from elsewhere
        }
        s.first=far_[1]>far_[0] ? 1 : 0;
    }
    if (!s.steps) return;
    for (int i=0;i<2;++i) {
        const float u=(std::max)(0.f,(std::min)(1.f,float(s.run-1-(i==s.first ? 0 : kStep-1))/kStep));
        const float k=u*u*(3-2*u),way=norm(s.from[i]-kStance[i]);
        street::V p=s.from[i]+(kStance[i]-s.from[i])*k;
        p.y-=std::sin(street::pi*u)*(std::min)(34.f,way*.4f);
        p=turned(p,yaw);
        w.foot[i][0]=w.body[0]+p.x; w.foot[i][1]=w.body[1]+p.y; w.foot[i][2]=w.body[2]+p.z;
    }
    w.held=12;
}
bool standing(int a) { return a==11 || a==103 || (a>=162 && a<=165); }
const Row* find(int a) {
    // The rest of a running leap is the same animation as a standing one's.
    if (a==77 && s.row && s.row->move==moves::LeapRun) return s.row;
    for (const Row& r:rows) if (a>=r.first && a<=r.last) return &r;
    return nullptr;
}
bool others(const uint8_t* it,const uint8_t* info) {
    if (word(it,both::ITEM_HITPOINTS)<=0 || filmplay::live()) return true;
    if (eng::two() || eng::three() ? both::in_vehicle() : bike_riding() || veh_rt::is_riding() || veh_rt::is_bailing()) return true;
    if ((*reinterpret_cast<const uint32_t*>(info+both::INFO_FLAGS_40)&0x200) && wide(reinterpret_cast<const uint8_t*>(both::RVA_PHOTO_POSE.at()),0)!=-1) return true;
    return !eng::two() && !eng::three() && (city::climb::busy() || hook::busy());
}
uint8_t arms(const uint8_t* info) {
    const int gun=word(info,both::INFO_GUN_STATUS),kind=word(info,both::INFO_GUN_TYPE);
    if ((eng::two() && kind==::tr2::GUN_FLARE) || (eng::three() && kind==::tr3::GUN_FLARE)) return gun ? 1 : 0;
    return gun>=2 ? 3 : 0;
}
}

bool stands() { return s.standing; }
float ease() { return s.standing ? s.t : 0; }

void tick() {
    s.standing=false;
    static const bool on=cfg_int(L"lara",L"grace",1)!=0;
    uint8_t* const it=both::lara_item();
    uint8_t* const info=both::lara_info();
    if (!on || !it || !info || moves::asked() || others(it,info)) { s=State{}; return; }
    const int a=word(it,both::ITEM_ANIM),level=both::level();
    const int16_t yaw=word(it,both::ITEM_ROT_Y);
    const Row* row=find(a);
    if (s.item!=it || s.level!=level) { s=State{}; s.item=it; s.level=level; }
    // What runs by the clock is brought to its end while she stands.
    if (s.row && s.row!=row && standing(a) && (s.row->how==Clock || s.row->how==Follow) && s.t<1) row=s.row;
    if (row && row->move==moves::StandEasy && word(info,both::INFO_GUN_STATUS)>=2) row=nullptr;     // with a gun up she stands braced
    if (!row || !moves::available(row->move)) { s.row=nullptr; s.anim=a; s.yaw=yaw; return; }
    if (row!=s.row) { s.row=row; s.run=0; s.t=0; s.turned=0; s.base=yaw*rad; }
    else {
        ++s.run;
        // The game turns her about in the middle of a roll. The clip has its own turn, so it goes on facing where it began.
        const int turned=int16_t(yaw-s.yaw);
        if (row->move!=moves::RollTurn || std::abs(turned)<0x5000) s.base+=turned*rad;
        // Turned a good way on the spot she sets her boots anew instead of sliding round on them.
        if (row->move==moves::StandEasy) {
            s.turned+=turned*rad;
            if (std::fabs(s.turned)>.45f && s.run>2*kStep) { s.run=0; s.turned=0; }
        }
    }
    s.anim=a; s.yaw=yaw;
    switch (row->how) {
    case Flight: {
        const float up=float(word(it,both::ITEM_FALL_SPEED));
        const float t=.5f+up/220.f;                 // the leap 0, the top .5, the ground 1; farther down the last of it is held
        s.t=(std::max)(s.t,(std::min)((std::max)(t,0.f),1.f));
        break;
    }
    case Round: s.t=std::fmod(float(s.run)/row->ticks,1.f); break;
    default: s.t=(std::min)(1.f,float(s.run)/row->ticks);
    }
    moves::Want w;
    w.move=row->move;
    w.phase=row->from+(row->to-row->from)*s.t;
    w.hips=row->hips;
    w.mirror=row->side!=0;
    w.arms=arms(info);
    w.yaw=s.base;
    if (row->move==moves::RollTurn) {                               // up on one knee she turns to where the game has her facing
        const float u=(std::max)(0.f,(std::min)(1.f,(s.t-.48f)/.44f));
        w.yaw+=street::pi*u*u*(3-2*u);
    }
    if (row->move>=moves::SwimKick && row->move<=moves::TreadDeep) { w.pitch=word(it,both::ITEM_ROT_X)*rad; w.roll=word(it,both::ITEM_ROT_X+4)*rad; }
    w.body[0]=float(wide(it,both::ITEM_POS_X));
    w.body[1]=float(wide(it,both::ITEM_POS_Y));
    w.body[2]=float(wide(it,both::ITEM_POS_Z));
    s.standing=row->move==moves::StandEasy;
    if (s.standing) settle(it,s.base,w);
    moves::want(w);
}

// A frog's kick is a dolphin's, and no two bent knees are thrown outwards, whoever has laid the pose. Not on a saddle, where they belong
// outside, not in the poses of photo mode, and not on a wall, where the climbing puts each boot and knee itself.
void finish(uint8_t* item) {
    static float kick=0;
    static uint32_t when=0;
    static const bool on=cfg_int(L"lara",L"grace",1)!=0;
    const uint8_t* const info=both::lara_info();
    if (!on || !item || item!=both::lara_item() || !info) return;
    const uint32_t now=*reinterpret_cast<const uint32_t*>(both::RVA_LEVEL_TIMER.at());
    const uint32_t ticks=(std::min)(now-when,8u);
    when=now;
    const int a=word(item,both::ITEM_ANIM);
    const bool frogs=!both::on_land() && (a==86 || a==87 || a==14 || a==15 || a==25 || a==129);
    kick=frogs ? (std::min)(1.f,kick+ticks/8.f) : (std::max)(0.f,kick-ticks/8.f);
    if (filmplay::live()) return;
    if (eng::two() || eng::three() ? both::in_vehicle() : bike_riding() || veh_rt::is_riding() || veh_rt::is_bailing()) return;
    if ((*reinterpret_cast<const uint32_t*>(info+both::INFO_FLAGS_40)&0x200) && wide(reinterpret_cast<const uint8_t*>(both::RVA_PHOTO_POSE.at()),0)!=-1) return;
    if (!eng::two() && !eng::three() && city::climb::busy()) return;
    posture::Joint j[posture::Pieces];
    if (!posture::read(item,j)) return;
    if (kick>0) swim(j,kick*kick*(3-2*kick));
    if (guard(j) || kick>0) posture::write(item,j,0);
}

// How silly a pose is, by the rule of GRACE.md, of what is really drawn.
void note(const char* where) {
    if (logging<0) logging=cfg_int(L"lara",L"grace_log",0);
    if (!logging) return;
    const uint8_t* it=both::lara_item();
    posture::Joint j[posture::Pieces];
    if (!it || !posture::read(it,j)) return;
    const Legs l=legs(j);
    static int last=-1;
    const int a=word(it,both::ITEM_ANIM);
    if (l.frog<.25f && logging<2 && a==last) return;
    last=a;
    log("grace: %s level %d state %d anim %d frame %d move %d t %.2f frog %.2f bend %.0f %.0f out %.0f %.0f hips %.0f ankles %.0f %.0f",where,both::level(),
        word(it,both::ITEM_STATE),a,word(it,both::ITEM_FRAME),s.row ? int(s.row->move) : 0,s.t,l.frog,l.bend[0],l.bend[1],l.out[0],l.out[1],
        j[0].p.y,j[3].p.y,j[6].p.y);
}
} }
