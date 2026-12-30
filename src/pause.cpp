// Nothing here ever holds her: the first touch of a key ends it in the same tick, and the boots stay where they stand.
#include "pause.h"
#include "common.h"
#include "engine.h"
#include "grace.h"
#include "game_tr1.h"
#include "city_game.h"
#include "city_physics.h"
#include "city_climb.h"
#include "city_bench.h"
#include "lara_moves.h"
#include "over.h"
#include "posture_play.h"
#include "toys.h"
#include "hook.h"
#include "hud.h"
#include "year.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace trmod { namespace pause {
namespace {
constexpr float M=434, X=-180*1024.f, Y=2560, Z=-488*1024.f;       // city = level - these
template<class T> T get(const void* p,size_t o) { T v; std::memcpy(&v,static_cast<const uint8_t*>(p)+o,sizeof v); return v; }

struct Kind { moves::Move move; int ticks; };
constexpr Kind kinds[]={{moves::ShadeEyes,125},{moves::DustHands,77},{moves::FistPump,68},{moves::ShakeWater,83},
                        {moves::RubArms,113},{moves::CatchBreath,119},{moves::WaveBack,83}};
enum { Shade, Dust, Fist, Water, Rub, Breath, Wave, Kinds };

struct State {
    int stood=0, act=-1, t=0;               // ticks she stands; what she does; how far
    int wet=0, dusty=0, glad=0;             // ticks for which the reason still holds
    float hot=0, low=0;                     // how long she has run hard; where the climb began
    bool climbing=false;
    int rest[Kinds]={};                     // not again before
    int hail=0;                             // somebody has waved at her
    float at[3]={}, yaw=0;
    float boot[2][3]={}, easy=0;            // where her boots stand, and how far her easy stand was
    float seenX=0, seenZ=0;                 // the last place she looked from
} s;

bool hands_off() {                          // nobody asks anything of her
    const float x=float(raw_input_axis(0)), z=float(raw_input_axis(1));
    return !(raw_input_flags()&(15u|tr1::IN_JUMP|tr1::IN_ACTION_MODERN|tr1::IN_ACTION_CLASSIC|tr1::IN_LOOK|0x20u|0x1000u)) && x*x+z*z<=60*60;
}
float drop(const float p[3],float x,float z) { return p[1]-cityphys::ground(x,p[1]+40,z); }

int reason(const float p[3],float yaw,bool roof) {
    if (s.stood<24) return -1;                                  // both boots are down in her stance
    if (s.wet && s.stood>24 && !s.rest[Water]) return Water;
    if (s.hail && !s.rest[Wave]) return Wave;
    if (s.glad && !s.rest[Fist]) return Fist;
    if (s.dusty && !s.rest[Dust]) return Dust;
    if (s.hot>170 && !s.rest[Breath]) return Breath;            // some ten seconds at full tilt, or half a minute's run
    const float fx=std::sin(yaw), fz=std::cos(yaw);
    const bool elsewhere=std::hypot(p[0]-s.seenX,p[2]-s.seenZ)>9*M;
    if (s.stood>75 && !roof && elsewhere) {
        const float away=drop(p,p[0]+fx*6*M,p[2]+fz*6*M);
        // Only with a clear view: nothing within thirty metres before her eyes.
        const float eye[]={p[0],p[1]+1.55f*M,p[2]}, there[]={p[0]+fx*30*M,p[1]+.6f*M,p[2]+fz*30*M};
        const bool open=!cityphys::ray(eye,there,cityphys::SEE_FIXED).hit;
        if (away>6*M && open && !s.rest[Shade]) return Shade;
    }
    if (s.stood>210 && !roof && year::now().warm<4 && !s.rest[Rub]) return Rub;
    return -1;
}
void stop() { s.act=-1; s.t=0; }
}

static void pleased() { s.glad=300; }
static void waved(float x,float y,float z,float yaw) {
    const float dx=x-s.at[0], dz=z-s.at[2], d=std::hypot(dx,dz);
    // He means her, and she can see him.
    if (s.hail || d<1.2f*M || d>14*M || std::fabs(y-s.at[1])>4*M) return;
    if (dx*std::sin(s.yaw)+dz*std::cos(s.yaw)<.45f*d || dx*std::sin(yaw)+dz*std::cos(yaw)>-.8f*d) return;
    s.hail=75;
}
bool busy() { return s.act>=0; }

void step(uint8_t* it,bool allowed) {
    ears()={pleased,waved};
    for (int& r:s.rest) if (r) --r;
    const uint8_t* const info=tr1::lara_info();
    if (!it || !info) { s=State(); return; }
    const int16_t water=get<int16_t>(info,tr1::INFO_WATER_STATUS);
    const bool air=(get<uint16_t>(it,tr1::ITEM_FLAGS)&tr1::ITEM_AIRBORNE)!=0;
    const int speed=get<int16_t>(it,tr1::ITEM_SPEED);
    const float p[]={float(get<int32_t>(it,tr1::ITEM_POS_X))-X,Y-float(get<int32_t>(it,tr1::ITEM_POS_Y)),float(get<int32_t>(it,tr1::ITEM_POS_Z))-Z};
    s.wet=water ? 420 : s.wet ? s.wet-1 : 0;
    s.hot=speed>=40 && !air ? (std::min)(s.hot+(speed>=64 ? 1.f : .4f),600.f) : (std::max)(s.hot-(speed ? .7f : 2.f),0.f);
    if (s.glad) --s.glad;
    if (s.hail) --s.hail;
    // Set down elsewhere, or carried off by what she stands on: her boots are not where they were, and legs that kept to them were drawn out behind her.
    const bool carried=std::fabs(p[0]-s.at[0])+std::fabs(p[1]-s.at[1])+std::fabs(p[2]-s.at[2])>6;
    std::copy_n(p,3,s.at);
    s.yaw=get<int16_t>(it,tr1::ITEM_ROT_Y)*.0000958738f;
    if (s.dusty) --s.dusty;
    const bool climbs=city::climb::busy();
    if (climbs && !s.climbing) s.low=p[1];
    if (!climbs && s.climbing && p[1]-s.low>3.5f*M) s.dusty=210;
    s.climbing=climbs;
    const bool still=!air && !water && get<int16_t>(it,tr1::ITEM_STATE)==tr1::ST_STOP && !speed && get<int16_t>(it,tr1::ITEM_HITPOINTS)>0;
    const bool free=allowed && still && !climbs && !toys::busy() && !city::bench::busy() && !city::over::busy() && !hook::busy() &&
        !get<int16_t>(info,tr1::INFO_GUN_STATUS) && !hud::speaking() && hands_off();
    if (!free || carried) { s.stood=0; stop(); return; }
    ++s.stood;
    const float yaw=s.yaw;
    if (s.act<0) {
        // The rays only every eighth tick.
        if (s.stood&7) return;
        const int k=reason(p,yaw,city::shelter()>.5f);
        if (k<0 || !moves::available(kinds[k].move)) return;
        posture::Joint j[15];
        if (!posture::read(it,j)) return;
        for (int i=0;i<2;++i) {
            const auto b=j[3+3*i].p+j[3+3*i].r.y*8+j[3+3*i].r.z*32;
            s.boot[i][0]=p[0]+X+b.x; s.boot[i][1]=Y-p[1]+(std::min)(b.y,0.f); s.boot[i][2]=p[2]+Z+b.z;
        }
        s.act=k; s.t=0; s.easy=grace::ease();
        s.rest[k]=k==Rub ? 750 : k==Shade || k==Breath ? 900 : 300;
        if (k==Shade) { s.seenX=p[0]; s.seenZ=p[2]; }
        if (k==Water) s.wet=0;
        if (k==Wave) s.hail=0;
        if (k==Fist) s.glad=0;
        if (k==Dust) s.dusty=0;
        if (k==Breath) s.hot=0;
    }
    const Kind& k=kinds[s.act];
    moves::Want w;
    w.move=k.move; w.phase=float(s.t)/k.ticks; w.yaw=yaw;
    w.body[0]=p[0]+X; w.body[1]=Y-p[1]; w.body[2]=p[2]+Z;
    w.hips=moves::Rooted;
    w.easy=std::fmod(s.easy+s.t/120.f,1.f);
    w.held=12;
    std::memcpy(w.foot,s.boot,sizeof w.foot);
    moves::want(w);
    if (++s.t>k.ticks) { stop(); s.stood=30; }
}
} }
