// JOY winter. No combat or damage channels. The only possible partners
// are known citizens on foot with an adult age in the town book.
#include "snowball.h"
#include "snow_marks.h"
#include "winter.h"
#include "common.h"
#include "game_tr1.h"
#include "posture_play.h"
#include "city_gl.h"
#include "city_game.h"
#include "city_physics.h"
#include "city_sound.h"
#include "city_people.h"
#include "city_life.h"
#include "city_folk_joy.h"
#include "feelsound.h"
#include "lara_moves.h"
#include "action_key.h"
#include "year.h"
#include "hook.h"
#include "toys.h"
#include <mutex>

namespace trmod { namespace snowball {
namespace {
using street::V;
constexpr float west=city::kX*1024.f,south=city::kZ*1024.f;
struct Partner { unsigned id=~0u; V p{}; bool cap=false; };
struct Reply { unsigned id=~0u; int age=0,kind=0; bool cap=false; };
struct Ball { V p{},v{}; int left=0; bool back=false; };
struct Splodge { V p{}; int age=0; bool mark=false,cap=false; };
struct Game {
    Partner people[256];
    Reply answer[8];
    Ball ball[10];
    Splodge spot[14];
    int count=0,hit=0,mark=0,oi=0,scoop=0,throwing=0;
    V feet{};
    bool holding=false,fast=false,was=false,on=false;
} game;
Picture picture;
std::mutex gate;
template<class T> T get(const uint8_t* p,unsigned offset) { return *reinterpret_cast<const T*>(p+offset); }
void show(Picture& v,V p,int kind,int age=0) {
    if (v.count<48) v.dot[v.count++]={p.x,p.y,p.z,kind,age};
}
void send(V p,V velocity,bool back) {
    for (auto& b:game.ball) if (!b.left) { b={p,velocity,75,back}; return; }
}
void splat(V p,bool mark=false,bool cap=false) {
    game.spot[game.mark++%14]={p,1,mark,cap};
    if (!mark || cityphys::ground(p.x,p.y+60,p.z)>p.y-50) snowmarks::add(snowmarks::Bowl,p.x,cityphys::ground(p.x,p.y+60,p.z),p.z,0,48,48,.62f);
    const float at[]={p.x,p.y,p.z};
    if (!feelsound::reply("hit_bags",.86f,at)) citysound::play("step_snow",at,.86f);
}
void answer(const Partner& q,V p) {
    auto& s=game;
    const int kind=(++s.hit)%3;
    Reply* chosen=&s.answer[s.hit%8];
    for (auto& r:s.answer) if (r.id==q.id || !r.age) { chosen=&r; if (r.id==q.id) break; }
    const bool cap=q.cap && p.y>q.p.y+590;
    *chosen={q.id,1,kind,cap};
    splat(p,false,cap);
    const float at[]={p.x,p.y,p.z};
    city::life_waits(q.id,s.feet.x+west,s.feet.z+south,2.6f);
    if (kind==1) citysound::play("laugh",at,.76f);
    if (kind==0) s.oi=47;
}
bool advance(Ball& b) {
    const V a=b.p;
    b.v.y-=4.73f;
    const V to=a+b.v;
    const float u[]={a.x,a.y,a.z},v[]={to.x,to.y,to.z};
    const auto wall=cityphys::ray(u,v);
    const V end=wall.hit?V{wall.at[0],wall.at[1],wall.at[2]}:to;
    const V d=end-a;
    const auto touches=[&](V p) {
        const float t=std::clamp(((p.x-a.x)*d.x+(p.z-a.z)*d.z)/std::fmax(1.f,d.x*d.x+d.z*d.z),0.f,1.f);
        const V r=a+d*t-p;
        return std::hypot(r.x,r.z)<143 && r.y>20 && r.y<789;
    };
    if (!b.back) {
        if (winter::strike(a.x,a.y,a.z,end.x,end.y,end.z) ||
            city::playground::snow(end.x,end.y,end.z)) { splat(end); return false; }
        for (int i=0;i<game.count;++i) {
            const auto& q=game.people[i];
            if (touches(q.p)) { answer(q,end); return false; }
        }
    } else if (touches(game.feet)) {
        splat(end);
        const float at[]={end.x,end.y,end.z};
        citysound::play("hit_water",at,.6f,1.28f);
        return false;
    }
    if (wall.hit) {
        splat(end+V{wall.normal[0],wall.normal[1],wall.normal[2]}*9,true);
        return false;
    }
    b.p=to;
    return --b.left>0;
}
V aim(float yaw) {
    const auto delta=[](unsigned k) {
        return float(get<int>(g_base,tr1::RVA_CAMERA_TARGET_X+k)-get<int>(g_base,tr1::RVA_CAMERA_POS_X+k));
    };
    const float x=delta(0),z=delta(8),r=std::hypot(x,z);
    if (r>1) yaw=std::atan2(x,z);
    const float pitch=std::clamp(.36f-std::atan2(delta(4),std::fmax(1.f,r)),-.94f,1.22f);
    return V{std::sin(yaw)*std::cos(pitch),std::sin(pitch),std::cos(yaw)*std::cos(pitch)};
}
void hands(uint8_t* it,bool free,Picture& v) {
    auto& s=game;
    const auto* iface=get<uint8_t*>(g_base,tr1::RVA_IFACE_PTR);
    const bool modern=iface && (((iface[tr1::IFACE_FLAGS]&2) && get<int>(iface,tr1::IFACE_SCHEME)!=3) ||
        get<int>(iface,tr1::IFACE_PAD_SCHEME)==6);
    const bool action=(raw_input_flags()&(modern?tr1::IN_ACTION_MODERN:tr1::IN_ACTION_CLASSIC))!=0;
    const bool press=action && !s.was && actkey::holder().who==actkey::Nobody;
    s.was=action;
    if (!free || toys::busy() || hook::busy() || get<int16_t>(tr1::lara_info(),tr1::INFO_GUN_STATUS) ||
        get<int16_t>(tr1::lara_info(),tr1::INFO_WATER_STATUS) || get<int16_t>(it,tr1::ITEM_HITPOINTS)<=0) {
        s.holding=false; s.throwing=s.scoop=0; return;
    }
    const bool air=(get<uint16_t>(it,tr1::ITEM_FLAGS)&tr1::ITEM_AIRBORNE)!=0;
    const bool still=!air && get<int16_t>(it,tr1::ITEM_STATE)==tr1::ST_STOP && !get<int16_t>(it,tr1::ITEM_SPEED);
    if (s.scoop && !still) s.scoop=0;
    if (press && !s.throwing && !s.scoop && !air) {
        if (s.holding) { s.fast=!still; s.throwing=s.fast?13:1; }
        else if (still && city::shelter()<.5f && moves::available(moves::SnowScoop) && moves::available(moves::SnowThrow))
            s.scoop=1;
    }
    if (!s.scoop && !s.holding && !s.throwing) return;
    const float yaw=get<int16_t>(it,tr1::ITEM_ROT_Y)*.0000958738f;
    posture::Joint j[15];
    const bool read=posture::read(it,j);
    const auto palm=[&](int k) {
        if (!read) return s.feet+V{130*sinf(yaw),490,130*cosf(yaw)};
        const auto p=j[k].p+j[k].r.y*24;
        return s.feet+V{p.x,-p.y,p.z};
    };
    V hand=palm(10);
    moves::Want w;
    w.body[0]=s.feet.x+west; w.body[1]=2560-s.feet.y-382; w.body[2]=s.feet.z+south;
    w.yaw=yaw;
    if (s.scoop) {
        w.move=moves::SnowScoop; w.phase=float(s.scoop)/51;
        if (s.scoop>=26) { s.holding=true; hand=(hand+palm(13))*.5f; }
        if (++s.scoop>51) s.scoop=0;
    } else if (s.throwing) {
        w.move=moves::SnowThrow; w.phase=float(s.throwing-1)/30;
        w.dir[0]=s.fast || !still?1.f:0.f;
        if (s.throwing==18) { s.holding=false; send(hand,aim(yaw)*188,false); }
        if (++s.throwing>31) s.throwing=0;
    }
    if (w.move!=moves::None) moves::want(w);
    if (s.holding) show(v,hand,0);
}
}
void step(uint8_t* it,bool free) {
    auto& s=game;
    if (!it || year::cover(year::today(),year::hour())<=.18f) {
        if (s.on) { s=Game{}; const std::lock_guard<std::mutex> held(gate); picture=Picture{}; }
        return;
    }
    const V p{float(get<int>(it,tr1::ITEM_POS_X))-west,2560.f-get<int>(it,tr1::ITEM_POS_Y),
              float(get<int>(it,tr1::ITEM_POS_Z))-south};
    if (norm(p-s.feet)>1600) s=Game{};
    s.on=true; s.feet=p;
    if (s.oi) --s.oi;
    Picture v{};
    for (auto& r:s.answer) if (r.age && ++r.age>(r.kind?80:900)) r={};
    for (auto& b:s.ball) if (b.left) {
        if (advance(b)) show(v,b.p,0);
        else b.left=0;
    }
    for (auto& q:s.spot) if (q.age) {
        if (q.age<15) show(v,q.p,1,q.age);
        if (q.mark) show(v,q.p,2,q.age);
        if (q.cap && q.age<32) show(v,q.p,3,q.age);
        if (++q.age>(q.mark?540:32)) q={};
    }
    hands(it,free,v);
    s.count=0;
    const std::lock_guard<std::mutex> held(gate);
    picture=v;
}
void walker(unsigned id,city::Person& q) {
    using namespace city;
    auto& s=game;
    if (!s.on || id==~0u) return;
    auto& a=q.now;
    const V p{a.p[0],a.p[1],a.p[2]};
    if (norm(p-s.feet)>11500 || !folk::adult(id)) return;
    if (s.count<256) s.people[s.count++]={id,p,loose_cap(q.look)};
    for (const auto& r:s.answer) if (r.age && r.id==id) {
        const int cycle=(r.age-1)%155;
        if (r.cap) q.outfit=4; // Winter coat, cap off.
        if (cycle>82) continue;
        a.act=r.kind==1?ActLaugh:r.kind==2?ActBrushSleeve:ActTalkExcited;
        a.since=cycle/30.f;
        a.flags|=PersonLooks;
        a.look[0]=s.feet.x; a.look[1]=s.feet.y+640; a.look[2]=s.feet.z;
        if (r.kind) break;
        if (cycle<17) a.flags|=PersonSpeaks;
        if (cycle>=17 && cycle<53) { a.act=ActStoop; a.since=(cycle-17)/30.f; }
        if (cycle>=53) { a.beach=BeachThrow; a.since=(cycle-53)/30.f; }
        if (cycle==68) {
            const V from=p+V{0,663,0};
            const V d=s.feet-from;
            const float ticks=std::clamp(norm(d)/142,9.f,42.f);
            const float off=std::sin(float(id%71)+r.age*1.61f);
            send(from,(d+V{off*289,478+143*cosf(off*4),off*175})*(1/ticks)+V{0,2.365f*(ticks+1),0},true);
        }
        break;
    }
}
const wchar_t* caption(bool ko) { return game.oi?(ko?L"\uc5b4\uc774!":L"Oi!"):nullptr; }
Picture view() { const std::lock_guard<std::mutex> held(gate); return picture; }
} }
