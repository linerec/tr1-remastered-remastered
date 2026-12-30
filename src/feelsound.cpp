// The player's contacts share one short queue. A catch or a moving deck
// owns the landing even if the native animation also says she touched down.
#include "feelsound.h"
#include "city_mix.h"
#include "city_physics.h"
#include "over_core.h"
#include "toys.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace trmod { namespace feelsound {
namespace {
using namespace cityphys;
enum Cue {
    palmBrick, palmWood, palmMetal, palmRail, bonnetPop, carRoof, boxStep,
    kickBrick, skidStone, skidGravel, skidWood, landSoft, landHard, landWood,
    landMetal, landRoof, rollGround, clothJump, hurdleAir, grabLedge, hairWind,
    slideZinc, slideCanvas, slideStone, coalRun, beltRun, hoistRun, hoistStart,
    hoistStop, winchRun, wireRun, wireHook, wireEnd, awningBoing, netBoing,
    plankBoing, ropeSwing, swingAir, seesawKnock, spinRun, crateBreak, paneBreak,
    softLeaves, softSheets, softSand, softHay, ventBlast, ventRun, leverClunk,
    buttonBig, birdsBurst, woodRun, cableSway, gapFound, gapBig, runStone,
    walkStone, runSteel, runGrass, grit, snow, creak, box,
    Count
};
struct Sound { const char* name; float gain; };
constexpr Sound sounds[]={
    {"palm_brick",0.21f},
    {"palm_wood",0.21f},
    {"palm_metal",0.22f},
    {"palm_rail",0.2f},
    {"bonnet_pop",0.36f},
    {"car_roof",0.25f},
    {"box_step",0.23f},
    {"kick_brick",0.29f},
    {"skid_stone",0.22f},
    {"skid_gravel",0.21f},
    {"skid_wood",0.21f},
    {"land_soft",0.25f},
    {"land_hard",0.52f},
    {"land_wood",0.42f},
    {"land_metal",0.46f},
    {"land_roof",0.41f},
    {"roll_ground",0.28f},
    {"cloth_jump",0.115f},
    {"hurdle_air",0.14f},
    {"grab_ledge",0.31f},
    {"hair_wind",0.15f},
    {"slide_zinc",0.31f},
    {"slide_canvas",0.24f},
    {"slide_stone",0.25f},
    {"coal_run",0.36f},
    {"belt_run",0.31f},
    {"hoist_run",0.39f},
    {"hoist_start",0.49f},
    {"hoist_stop",0.48f},
    {"winch_run",0.34f},
    {"wire_run",0.29f},
    {"wire_hook",0.28f},
    {"wire_end",0.34f},
    {"awning_boing",0.43f},
    {"net_boing",0.35f},
    {"plank_boing",0.4f},
    {"rope_swing",0.23f},
    {"swing_air",0.15f},
    {"seesaw_knock",0.39f},
    {"spin_run",0.26f},
    {"crate_break",0.63f},
    {"pane_break",0.63f},
    {"soft_leaves",0.29f},
    {"soft_sheets",0.32f},
    {"soft_sand",0.34f},
    {"soft_hay",0.33f},
    {"vent_blast",0.45f},
    {"vent_run",0.32f},
    {"lever_clunk",0.33f},
    {"button_big",0.22f},
    {"birds_burst",0.3f},
    {"wood_run",0.19f},
    {"cable_sway",0.23f},
    {"gap_found",0.13f},
    {"gap_big",0.17f},
    {"step_run_hard",.89f},
    {"step_stone",.79f},
    {"step_steel",.82f},
    {"step_run_grass",.82f},
    {"step_gravel",.66f},
    {"step_snow",.68f},
    {"creak",.65f},
    {"hit_box",.4f},
};
static_assert(sizeof sounds/sizeof *sounds==Count);
struct Strike {
    Cue cue=Count;
    float power=0;
    int priority=0;
    float at[3]={};
    bool placed=false;
};
struct Voice {
    citymix::Play play;
    float left=0;
    Strike strike;
};
struct Loop {
    Cue cue=Count, want=Count;
    citymix::Play play;
    float speed=0;
};
struct State {
    const citymix::Bank* bank=nullptr;
    int group[Count]={}, last[Count]={}, cooldown[Count]={};
    Strike hits[2];
    Voice tails[10];
    Loop machine, wind;
    int sole=0;
    bool caught=false, moved=false, vaulting=false;
    unsigned held=0;
    uint32_t seed=0x842879u;
} s;
uint32_t serial=0;
float unit(float x) { return (std::clamp)(x,0.f,1.f); }
uint32_t draw() {
    s.seed^=s.seed<<13; s.seed^=s.seed>>17; s.seed^=s.seed<<5;
    return s.seed;
}
float vary() { return float(draw()>>8)/8388608.f-1; }
void hit(Cue cue,float power,int priority=4,const float* at=nullptr) {
    if (!active() || cue==Count || s.group[cue]<0 || s.cooldown[cue]) return;
    Strike* next=s.hits;
    for (auto& h:s.hits) {
        if (h.cue==cue) { h.power=(std::max)(h.power,power); return; }
        if (h.priority<next->priority) next=&h;
    }
    if (priority<=next->priority) return;
    *next={cue,unit(power),priority};
    if (at) { next->placed=true; std::copy_n(at,3,next->at); }
}
void own() {
    s.sole=3; s.caught=true;
    // A platform or car can claim a step already offered by a vault.
    for (auto& h:s.hits) if (h.priority==3) h={};
}
void loop(Cue cue,float speed) {
    if (!active() || s.group[cue]<0 || speed<=.05f) return;
    auto& q=cue==hairWind?s.wind:s.machine;
    q.want=cue;
    q.speed=(std::max)(speed,q.speed);
}
citymix::Play start(Cue cue,float power) {
    const auto& g=s.bank->groups()[s.group[cue]];
    int& last=s.last[cue];
    unsigned take=draw()%(g.count>1 && last>=0?g.count-1:g.count);
    if (g.count>1 && last>=0 && int(take)>=last) ++take;
    last=int(take);
    citymix::Play p;
    p.key=0xd6000000u | (++serial&0xffffffu);
    p.clip=uint16_t(g.first+take);
    p.flags=citymix::Contact;
    if (cue>=runStone) {
        // The town's boots keep a little room before the heel. Skip that
        // only on her contacts. Other players still get the complete take.
        const auto& c=s.bank->clip(p.clip);
        const auto* pcm=s.bank->pcm(c);
        const int n=int((std::min)(c.frames,c.rate*60/1000));
        int peak=0, i=0;
        for (int j=0;j<n;++j) peak=(std::max)(peak,std::abs(int(pcm[j])));
        while (i<n && std::abs(int(pcm[i]))<peak*.16f) ++i;
        p.skip=uint16_t((std::max)(0,i-int(c.rate/800)));
    }
    p.bus=citymix::Feet;
    p.pitch=1+.03f*vary();
    p.gain=g.level*sounds[cue].gain*(.42f+.58f*power)*std::exp(.172694f*vary());
    p.cut=3200+15100*power;
    p.send=.45f+.25f*power;
    return p;
}
void add(citymix::Scene& scene,citymix::Play p) {
    if (setting.load()==1) p.gain*=.5f;
    if (scene.count<citymix::kPlays) { scene.play[scene.count++]=p; return; }
    // Preserve speech and existing impacts on a crowded street.
    citymix::Play* quiet=nullptr;
    for (auto& v:scene.play) if (v.bus!=citymix::Feet && (v.flags&citymix::Loop) &&
        (!quiet || v.gain<quiet->gain)) quiet=&v;
    if (quiet) *quiet=p;
}
void follow(citymix::Scene& scene,Loop& q) {
    if (q.want==Count) { q={}; return; }
    if (q.cue!=q.want) {
        q.cue=q.want;
        q.play=start(q.cue,1);
        q.play.flags|=citymix::Loop|citymix::Tone;
    }
    auto p=q.play;
    const bool wind=q.cue==hairWind;
    const float a=unit((q.speed-(wind?4.f:1.f))/(wind?9.f:11.f));
    p.pitch*=.74f+.61f*a;
    p.cut=1700+14900*a;
    p.gain*=wind?a*a:.19f+.81f*a;
    p.send=wind?.08f:.5f;
    add(scene,p);
    q.want=Count; q.speed=0;
}
Cue sole(int m) {
    switch (m) {
    case WOOD: return woodRun;
    case STEEL: return runSteel;
    case Rail: return cableSway;
    case Car: return carRoof;
    case GRAVEL: case SAND: case EARTH: return grit;
    case GRASS: case LEAVES: return runGrass;
    case SNOW: return snow;
    default: return runStone;
    }
}
}
void bind(const citymix::Bank* bank) {
    if (s.bank==bank) return;
    s={};
    s.bank=bank;
    if (!bank) return;
    for (int i=0;i<Count;++i) {
        s.group[i]=bank->find(sounds[i].name);
        s.last[i]=-1;
    }
    for (int i=0;i<runStone;++i) {
        const bool looping=i==hairWind || (i>=slideZinc && i<=hoistRun) || i==winchRun ||
            i==wireRun || i==spinRun || i==ventRun;
        if (s.group[i]<0 || bool(bank->groups()[s.group[i]].flags&citymix::Loop)!=looping) {
            s.group[palmBrick]=-1;
            return;
        }
    }
    if (s.group[runStone]<0) s.group[runStone]=bank->find("step_stone");
    if (s.group[runGrass]<0) s.group[runGrass]=bank->find("step_grass");
}
bool active() { return s.bank && s.group[palmBrick]>=0 && setting.load()>0; }
void mix(citymix::Scene& scene,const float* ear,const float* look) {
    if (!active()) return;
    for (int& c:s.cooldown) if (c) --c;
    for (auto& h:s.hits) if (h.cue!=Count) {
        Voice* v=s.tails;
        for (auto& a:s.tails) if (a.left<v->left) v=&a;
        v->strike=h;
        v->play=start(h.cue,h.power);
        const auto& clip=s.bank->clip(v->play.clip);
        v->left=float(clip.frames-v->play.skip)/clip.rate/v->play.pitch;
        s.cooldown[h.cue]=h.cue==gapFound || h.cue==gapBig?24:3;
        h={};
    }
    for (auto& v:s.tails) if (v.left>0) {
        auto p=v.play;
        if (v.strike.placed && ear && look) {
            const float* at=v.strike.at;
            const float x=at[0]-ear[0],y=at[1]-ear[1],z=at[2]-ear[2];
            const float d=std::sqrt(x*x+y*y+z*z)/434;
            p.side=(x*look[1]-z*look[0])/(434*(std::max)(1.6f,d));
            p.ahead=(x*look[0]+z*look[1])/(434*(std::max)(1.6f,d));
            p.gain*=5/(std::max)(5.f,d)*unit((65-d)/20);
            p.cut/=1+d/70;
        }
        if (p.gain>.0001f) add(scene,p);
        v.left-=1.f/30;
    }
    follow(scene,s.machine);
    follow(scene,s.wind);
    if (s.sole) --s.sole;
    if (!s.vaulting) s.held=0;
    s.vaulting=s.caught=s.moved=false;
}

void glide(float speed) { // JOY winter
    if (!active()) return;
    if (speed>.6f) loop(slideStone,.72f*speed);
    s.sole=3;
}
void brake(int m,float speed) {
    if (!active() || speed<1.85f) return;
    const Cue on=sole(m);
    hit(m==WOOD?skidWood:on==grit || on==runGrass || on==snow?skidGravel:skidStone,speed/5.2f);
    s.sole=3;
}
void jump() { hit(clothJump,.64f,2); }
void air(float speed) { if (speed>4 && !s.caught) loop(hairWind,speed); }
void roll() { hit(rollGround,.9f,6); }
bool foot(int m,float weight,bool natural) {
    if (!active()) return false;
    if (s.sole || s.moved) return true;
    if (natural || m==WATER || m==CLOTH || m==SAND || m==EARTH || m==LEAVES) return false;
    const Cue on=sole(m);
    hit(on==runStone && weight<.90f?walkStone:on,weight,3);
    s.sole=3;
    return true;
}
bool land(int m,float height) {
    if (!active()) return false;
    if (s.caught) return true;
    if (m==WATER) return false;
    own();
    const float hard=unit(.16f+height*.25f);
    Cue c=height<1?landSoft:landHard;
    switch (m) {
    case WOOD: c=landWood; break;
    case STEEL: case Rail: c=landMetal; break;
    case Slate: c=landRoof; break;
    case Car: c=carRoof; break;
    case GRASS: case LEAVES: c=softLeaves; break;
    case CLOTH: c=softSheets; break;
    case SAND: c=softSand; break;
    case GRAVEL: case EARTH: case SNOW: hit(sole(m),hard,3); break;
    case BRICK: hit(kickBrick,hard*.55f,2); break;
    }
    hit(c,hard,7);
    return true;
}
bool palm(int m,float force) {
    if (!active()) return false;
    hit(m==WOOD?palmWood:m==Rail?palmRail:m==STEEL || m==Car?palmMetal:palmBrick,force);
    return true;
}
bool vault(const city::over::Motion& m,unsigned held) {
    using namespace city::over;
    if (!active()) return false;
    const auto& a=m.plan;
    const unsigned fresh=held&~(m.age==1 && a.move!=Balance?0:s.held);
    s.held=held; s.vaulting=s.moved=true;
    if (a.move==Balance) {
        if (m.speed>0 && (fresh&12)) hit(a.matter==STEEL?cableSway:sole(a.matter),m.speed/48);
        return true;
    }
    if (m.age==1 && (a.move==Hurdle || a.move==Hip || a.move==Link)) hit(hurdleAir,.7f,2);
    if (fresh&3) {
        if (a.move==Pull || a.move==Two) hit(grabLedge,.83f);
        else palm(a.matter,.74f);
    }
    if (fresh&12) {
        if (a.move==Two) hit(a.matter==WOOD?boxStep:a.matter==STEEL?runSteel:kickBrick,(fresh&8)?.93f:.71f);
        else if (a.move==Step || a.move==Pull || a.seat) hit(a.matter==WOOD?boxStep:sole(a.matter),.83f);
        else if (a.move==Hip && a.matter==STEEL) hit(bonnetPop,.66f);
    }
    return true;
}
bool climb(const city::climb::Motion& m,int previous,int matter,bool contact) {
    using namespace city::climb;
    if (!active()) return false;
    if (m.held()) own();
    if (m.move==Pull && previous!=Pull) hit(clothJump,.45f,2);
    if (previous==Wall && m.launch) { jump(); return true; }
    if (m.move==Riding) {
        if (previous!=Riding) hit(wireHook,.78f);
        const float speed=m.speed/kPerStep;
        loop(wireRun,speed);
        if (speed>5) loop(hairWind,speed);
    } else if (previous==Riding) hit(wireEnd,.8f);
    else if (m.move==Spring && previous!=Spring) hit(awningBoing,.9f,7);
    else if (previous==Spring && m.launch) jump();
    else if (m.move==Swing && previous!=Swing) hit(palmRail,.78f);
    else if (previous==Swing && m.launch) hit(swingAir,.84f);
    else if (contact) {
        if (m.move==Wall) {
            if (m.effort.slide) hit(skidStone,.36f);
            else palm(matter,m.effort.lunge?.9f:.4f);
        }
        else if (m.ring || m.grip.h.kind==Pipe || m.grip.h.kind==Ladder) hit(palmRail,.55f);
        else if (m.grip.h.kind==Rope) hit(ropeSwing,.65f);
        else hit(grabLedge,.82f);
    }
    return true;
}

// The last word of the toy row records the surface where its model knows it.
// Older rows only have their kind, flags and local name.
const char* fallback(const toys::Toy& m,int event) {
    using namespace toys;
    static constexpr const char* names[]={
        "roll_steel","hit_cloth","chain","rope","creak","creak",
        "roll_steel","hit_box","hit_cloth","creak","chain","hit_wood",
        "hit_box","hit_cloth","hit_cloth","hit_cloth","hit_cloth","rope","hit_box"
    };
    if (m.kind==SOFT) return names[12+int((std::clamp)(m.v[1],0.f,6.f))];
    if (event==2 && (m.kind==BREAK || m.kind==TILT)) return "hit_wood";
    if (event==2 && m.kind==SPRING) return "rope";
    return names[m.kind];
}
bool toy(const toys::Toy& m,int event,float force,const float* at) {
    using namespace toys;
    if (!active()) return false;
    if (event==1) return true; // The slide now runs continuously.
    const bool end=event==2;
    const auto has=[&](const char* word){ return std::strstr(m.name,word)!=nullptr; };
    if (!end && m.kind!=SWITCH) own();
    switch (m.kind) {
    case CHUTE: hit(m.v[3]?skidStone:clothJump,.63f); break;
    case SPRING:
        if (end) jump();
        else hit(m.pad==4 || has("net")?netBoing:m.pad==5 || has("board") || has("dive")?plankBoing:awningBoing,force,7);
        break;
    case LIFT: hit(m.flags&SEAT?wireHook:landMetal,.48f); break;
    case SWING: hit(end?swingAir:m.v[2]==1?ropeSwing:palmRail,force); break;
    case TILT: hit(end?seesawKnock:boxStep,end?1.f:.69f); break;
    case SPIN: hit(end?swingAir:creak,.76f); break;
    case BELT: hit(end?clothJump:runSteel,.73f); break;
    case SOFT: {
        constexpr Cue stuff[]={box,softLeaves,softSheets,softSand,snow,netBoing,grit};
        const int i=int((std::clamp)(m.v[1],0.f,6.f));
        hit(has("hay") || has("straw")?softHay:stuff[i],force,7);
        if (!i || i==4 || i==6) hit(i==6?softSand:softSheets,force*.78f,3);
        break;
    }
    case WIND: hit(ventBlast,force); break;
    case BREAK: hit(!end?creak:m.pad==6 || has("glass") || has("ice") || has("pane")?paneBreak:crateBreak,end?1.f:.86f,7,at); break;
    case SWITCH: hit(m.v[0]==2?buttonBig:leverClunk,.92f); break;
    case WAY: hit(boxStep,.6f); break;
    }
    if ((m.flags&SOUND) && !end && m.kind!=SOFT) hit(cableSway,.31f,1);
    return true;
}
void ride(const toys::Toy& m,float speed,bool release) {
    using namespace toys;
    if (!active()) return;
    const auto has=[&](const char* word){ return std::strstr(m.name,word)!=nullptr; };
    Cue cue=Count;
    switch (m.kind) {
    case CHUTE:
        cue=m.pad==1 || has("coal")?coalRun:m.pad==2 || has("canvas") || has("laundry")?slideCanvas:
            m.pad==3 || has("roof") || has("slate") || has("stone")?slideStone:slideZinc;
        if (release) hit(skidStone,.85f);
        break;
    case BELT: cue=beltRun; break;
    case SPIN: cue=spinRun; break;
    case LIFT:
        if (m.flags&CABLE) return; // JOY rope: ropeway.cpp
        cue=has("winch") || has("crane") || has("cradle")?winchRun:hoistRun;
        if (speed>.05f && s.machine.cue!=cue) hit(hoistStart,.88f);
        if ((release || speed<=.05f) && s.machine.cue==cue) hit(hoistStop,.9f);
        break;
    case WIND:
        cue=ventRun;
        if (s.machine.cue!=cue) hit(ventBlast,.83f);
        speed=(std::max)(speed,4.f);
        break;
    default: break;
    }
    if (release && (m.kind==BELT || m.kind==SPIN)) toy(m,2,.8f);
    if (!release && cue!=Count) loop(cue,speed);
    if (speed>5 && (cue!=Count || m.kind==SWING) && m.kind!=WIND) loop(hairWind,speed);
}
bool reply(const char* name,float force,const float* at) {
    if (!active()) return false;
    const auto is=[&](const char* what){ return !std::strcmp(name,what); };
    const Cue q=is("hit_cloth")?clothJump:is("hit_wood")?palmWood:is("hit_steel")?palmMetal:
        is("hit_stone")?palmBrick:is("hit_leaves")?softLeaves:is("chain")?cableSway:
        is("clank")?palmRail:is("rope")?ropeSwing:is("swing")?swingAir:
        is("hit_bags")?softSheets:is("wings")?birdsBurst:Count;
    if (q==Count) return false;
    if ((!s.caught && !s.moved) || q==birdsBurst) hit(q,force*.7f,1,at);
    return true;
}
void found(bool big) {
    if (!active() || s.cooldown[gapFound] || s.cooldown[gapBig]) return;
    for (auto& h:s.hits) if (h.cue==gapBig || h.cue==gapFound) {
        if (big) h.cue=gapBig;
        return;
    }
    hit(big?gapBig:gapFound,.76f,5);
}
} }
