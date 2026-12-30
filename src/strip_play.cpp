#define NOMINMAX
#include "strip.h"
#include "plane.h"
#include "common.h"
#include "city_sound.h"
#include "game_tr1.h"
#include "lara_moves.h"
#include "torch.h"
#include "hud.h"
#include "speech.h"
#include "year.h"
#include "weather.h"
#include "venice.h"
#include <cstdio>

namespace trmod { namespace strip {
namespace {
Night s;
plane::Machine craft;
std::atomic<bool> parked{false};
int floor(int x,int z,int plain) {
    if(!parked) return plain;
    V3 a=here(float(x),float(plain),float(z));
    return int(lroundf(2560-m*plane::read().floor(a,a.y)));
}
bool testing=false, endRequested=false;
void line(const char* who,const char* words,const wchar_t* en,const wchar_t* ko) {
    hud::tell(quest_in_korean()?ko:en);
    speech::say(speech::key(who,words),nullptr,*who=='l'?speech::Herself:speech::Telephone);
}
void publish() {
    std::lock_guard<std::mutex> lock(guard);
    const int32_t clock=g_base ? *reinterpret_cast<const int32_t*>(g_base+tr1::RVA_LEVEL_TIMER) : -1;
    if(clock!=written) { earlier=picture; plane::before=plane::image; written=clock; }
    picture=s;
    plane::image=craft;
    parked=craft.phase==plane::Parked;
    hands=s.active && (flying || s.pushing || s.held || s.stroke>0 || s.setting>0);
}
void sound(const char* name,V3 p,const char* fallback) {
    V3 q=world(p)*m;
    float pos[]={q.x+180*1024,q.y,q.z-488*1024};
    if(!citysound::play(name,pos) && fallback) citysound::play(fallback,pos,.72f,.8f);
}
struct Ear {
    citymix::Scene& scene;
    const citymix::Bank& bank;
    const float *ear,*look;
    void loop(int id,const char* name,V3 p,float gain,float reach,float pitch=1) {
        V3 q=world(p)*m;
        float x=q.x+180*1024-ear[0],z=q.z-488*1024-ear[2],d=hypotf(x,z);
        gain*=std::max(0.f,1-d/(reach*m));
        if(gain<.001f || scene.count>=citymix::kPlays) return;
        int n=bank.find(name);
        if(n<0) return;
        const auto& a=bank.groups()[n];
        if(!a.count) return;
        auto& v=scene.play[scene.count++]; v={};
        v.key=0x56e10000u+id; v.clip=uint16_t(a.first); v.flags=citymix::Loop;
        v.gain=gain*a.level; v.send=.14f; v.pitch=pitch;
        v.side=(x*look[1]-z*look[0])/std::max(1.f,d);
        v.ahead=(z*look[1]+x*look[0])/std::max(1.f,d);
        v.cut=18000/(1+d/(100*m));
    }
};
void mix(citymix::Scene& scene,const citymix::Bank& bank,const float* ear,const float* look) {
    if(!s.active) return;
    Ear e{scene,bank,ear,look};
    if(s.turns==3) e.loop(1,"strip_gen",crank,.56f,55);
    if(s.travel>0) e.loop(2,"strip_cart",s.trolley,.41f,17);
    if(craft.phase!=plane::Absent && craft.phase!=plane::Parked) {
        float d=gap(s.her,craft.p),distant=std::clamp((d-45)/120,0.f,1.f);
        e.loop(3,"strip_far",craft.p,distant*.54f,1400);
        e.loop(4,"strip_roar",craft.p,craft.rpm*(1-distant),220,1.05f+.07f*cosf(craft.t));
        if(craft.braking()) e.loop(5,"strip_rev",craft.p,.89f,195);
        if(craft.phase>=plane::Pivot && craft.phase<=plane::Cooling) e.loop(6,"strip_idle",craft.p,craft.rpm*1.3f,115);
    } else if(!s.ready && mist>0) e.loop(3,"strip_far",s.her+V3{sinf(s.bearing),0,cosf(s.bearing)}*100,
        .43f+.12f*sinf(s.time*.31f),280,1+.04f*cosf(s.time*.42f));
}
enum Motion { Carry, Place, Turn, Push, Seat };
static moves::Move ours(Motion motion) {
    // A lamp in the hand leaves her own walk, run and turn alone: only the arm is ours.
    static constexpr moves::Move takes[]={moves::Touch,moves::LampSet,moves::CrankTurn,moves::CartPush,moves::DoorSeat};
    return takes[motion];
}
void pose() {
    if(!s.held && !s.pushing && !s.stroke && !s.setting) return;
    moves::Want w;
    static V3 stood={};
    const float pace=hypotf(s.her.x-stood.x,s.her.z-stood.z)*30;
    stood=s.her;
    w.move=ours(s.stroke?Turn:s.pushing && pace>.16f?Push:s.setting && !s.pushing?Place:Carry);
    if(w.move==moves::CartPush) w.speed=std::min(pace/1.17f,2.4f);       // (the trolley's take walks 1.17 m/s: her feet keep the ground)
    w.yaw=s.face+yaw;
    if(s.stroke) w.phase=1-s.stroke/.63f;
    else if(s.setting && !s.pushing) {
        w.phase=1-s.setting/.90f;
        w.stand=true; w.ground=level(s.her).y;
    }
    const V3 body=level(s.her+V3{0,.91f,0});
    w.body[0]=body.x; w.body[1]=body.y; w.body[2]=body.z;
    w.grip=moves::Rung;
    for(int i=0;i<2;++i) {
        float side=i?1.f:-1.f;
        V3 p=s.her+kit::ry(s.face)(V3{side*.33f,.78f,.04f});
        if(s.pushing) p=s.trolley+kit::ry(s.aim)(V3{side*.26f,.97f,-.50f});
        else if(s.stroke) {
            const float t=w.phase*2*pi;
            p=crank+(i?V3{-.55f,.87f+cosf(t)*.18f,sinf(t)*.18f}:V3{-.4f,1.12f,.3f});
        } else if(s.setting && s.lit && i==s.held) {
            if(w.phase<.26f || w.phase>.76f) continue;
            p=s.lamp[s.lit-1].at; p.y=ground(country::field(),p)+.447f;
        } else if(i>=s.held) break;
        if(s.pushing || s.stroke) p.y+=s.her.y;
        p=level(p); w.held|=uint8_t(1<<i);
        w.hand[i][0]=p.x; w.hand[i][1]=p.y; w.hand[i][2]=p.z;
    }
    moves::want(w);
}
#include "plane_ride.inl"
// Where the list of places sends her. The engine gives her another room only when its tick is over: moved before her own
// turn she would look for the floor of the new place in the room she came from, and find none.
struct { V3 p; float heading=0; bool on=false; } want;
void settle(uint8_t* lara,V3 p,float heading) {
    auto* rooms=tr1::rooms();
    if(!lara || !rooms || *reinterpret_cast<int32_t*>(g_base+tr1::RVA_LEVEL_NUMBER)!=0) return;
    const auto& f=country::field();
    p.y=ground(f,p); V3 a=level(p);
    for(int i=0;i<tr1::HOME_ROOMS;++i) if(f.has(i)) {
        auto* r=rooms+i*tr1::ROOM_STRIDE;
        float x=a.x-*reinterpret_cast<int32_t*>(r+tr1::ROOM_X),z=a.z-*reinterpret_cast<int32_t*>(r+tr1::ROOM_Z);
        if(x<1024 || z<1024 || x>=1024*(*reinterpret_cast<int16_t*>(r+tr1::ROOM_NX)-1) ||
            z>=1024*(*reinterpret_cast<int16_t*>(r+tr1::ROOM_NZ)-1)) continue;
        auto* items=*reinterpret_cast<uint8_t**>(g_base+tr1::RVA_ITEMS_PTR);
        if(*reinterpret_cast<int16_t*>(lara+tr1::ITEM_ROOM)!=i && items)
            reinterpret_cast<void(*)(int16_t,int16_t)>(g_base+tr1::RVA_ITEM_NEW_ROOM)(int16_t((lara-items)/tr1::ITEM_STRIDE),int16_t(i));
        int32_t* q=reinterpret_cast<int32_t*>(lara+tr1::ITEM_POS_X);
        q[0]=int(a.x); q[1]=int(a.y); q[2]=int(a.z);
        for(const uint32_t at:{uint32_t(tr1::ITEM_SPEED),uint32_t(tr1::ITEM_FALL_SPEED)}) *reinterpret_cast<int16_t*>(lara+at)=0;
        *reinterpret_cast<uint16_t*>(lara+tr1::ITEM_FLAGS)&=uint16_t(~tr1::ITEM_AIRBORNE);
        const auto turn=int16_t((heading+yaw)*10430.378f);
        auto* const view=reinterpret_cast<int16_t*>(g_base+tr1::RVA_MOVE_REF_YAW);         // the first look goes where she looks, as with every warp
        for(auto* t:{view,view+1,reinterpret_cast<int16_t*>(lara+tr1::ITEM_ROT_Y),reinterpret_cast<int16_t*>(g_base+tr1::RVA_MOVE_ANGLE)}) *t=turn;
        int up=700;
        for(const uint32_t rva:{uint32_t(tr1::RVA_CAMERA_POS_X),uint32_t(tr1::RVA_CAMERA_TARGET_X)}) {
            auto* const e=reinterpret_cast<int32_t*>(g_base+rva);
            e[0]=q[0]; e[1]=q[1]-up; e[2]=q[2];
            *reinterpret_cast<int16_t*>(g_base+rva+12)=int16_t(i);
            up=500;
        }
        log("strip: %d %d %d room %d",q[0],q[1],q[2],i);
        return;
    }
}
bool tick(uint8_t* lara,bool act,bool free,bool reset) {
    if(reset) { want.on=false; ride={}; flying=false; skip=false; plane::departed=false; craft={}; s={}; testing=endRequested=false; mist=0; publish(); return false; }
    // Night ends as soon as Peg lands. She waits here through her talk and on a reload.
    const bool tale=venice::is(venice::Night) ||
        ((venice::has(venice::Landed) || venice::is(venice::Aboard)) && !quest_flag("venice_home"));
    const auto& f=country::field();
    if(f.h.empty()) return false;
    if(plane::returning.exchange(false)) {
        if(!s.active) s.begin();
        s.lit_path();
        s.story=false;
        begin_trip(plane::Back);
        return passenger(lara,f,false);
    }
    if(flying) return passenger(lara,f,act);
    if(want.on) { want.on=false; settle(lara,want.p,want.heading); }
    auto* xyz=reinterpret_cast<int32_t*>(lara+tr1::ITEM_POS_X);
    V3 p=here(float(xyz[0]),float(xyz[1]),float(xyz[2]));
    bool nearField=p.z>-24 && p.z<244 && fabsf(p.x)<42;
    if(testing && venice::visiting(venice::Aboard) && !nearField) {         // the guest of the list has left the field
        testing=false; craft={}; s={}; mist=0; publish();
        venice::guest.fetch_and(~unsigned(venice::Aboard));
        return false;
    }
    if(!testing && !tale && s.story) { craft={}; s={}; mist=0; publish(); }
    if(!testing && !s.active && (tale || (nearField && venice::has(venice::Landed) && act && gap(p,crates)<2))) {
        s.begin(tale);
        if(tale && (venice::has(venice::Strip) || venice::has(venice::Landed) || venice::is(venice::Aboard))) s.lit_path();
    }
    if(!testing && !nearField && !s.story && craft.phase==plane::Parked) { craft={}; s={}; mist=0; publish(); }
    if(!s.active && !nearField) return false;
    bool foot=free && nearField && fabsf(p.y-ground(f,p))<2.5f &&
        *reinterpret_cast<int16_t*>(lara+tr1::ITEM_HITPOINTS)>0;
    if(foot && walls(p)) {
        V3 a=level(p); xyz[0]=int(lroundf(a.x)); xyz[2]=int(lroundf(a.z));
    }
    if(!s.active) return false;
    if(foot && act && craft.phase==plane::Parked && venice::is(venice::Aboard) &&
       gap(p,craft.doorstep()+V3{.72f,0,0})<1.68f) {
        if(venice::may_leave && !venice::may_leave()) return true;
        begin_trip(plane::Out);
        return passenger(lara,f,false);
    }
    if(!testing && !mist && !s.ready && year::light(weather::light_ticks(daylight::clock_ticks().load())).night<.64f) {
        s.her=p;
        publish();
        if(foot && act && (gap(p,crates)<2.4f || gap(p,hut)<5)) {
            if(s.story) line("lara","Not until it's dark.",L"Not until it's dark.",L"\uc5b4\ub450\uc6cc\uc838\uc57c \ud574.");
            else hud::tell(quest_in_korean()?L"\uc5b4\ub450\uc6cc\uc838\uc57c \ud574.":L"Not until it's dark.");
            return true;
        }
        return false;
    }
    Input in;
    in.feet=p;
    in.facing=*reinterpret_cast<int16_t*>(lara+tr1::ITEM_ROT_Y)*.00009587379924f-yaw;
    in.act=foot && act;
    in.walk=(raw_input_flags()&128)!=0;
    in.torch=foot && torch::burning;
    if(in.torch) {
        auto b=torch::read();
        in.bulb=here(b.source[0],b.source[1],b.source[2]);
        in.ray=kit::ry(-yaw)(V3{b.way[0],-b.way[1],b.way[2]});
    }
    if(!foot) { s.pushing=false; if(!nearField) s.held=0; }
    const bool before=s.ready;
    const bool lies=s.sheep[4].doing==country::Lies;
    const Sound cue=s.step(in);
    if(s.story && lies && s.sheep[4].doing!=country::Lies)
        line("lara","You're quite sure that's your bed?",L"You're quite sure that's your bed?",L"\uac70\uae30\uac00 \uaf2d \ub124 \uc7a0\uc790\ub9ac\uc5ec\uc57c\uaca0\ub2c8?");
    if(foot && cue!=Quiet) {
        static const char* clips[]={"","strip_iron","strip_set","strip_crank","strip_cough"};
        sound(clips[cue],p,"hit_steel");
    }
    if(!before && s.ready && s.story) {
        venice::happened(venice::Strip);
        if(s.crooked()) line("venice_peg","One of those lights is in the wrong field.",L"One of those lights is in the wrong field.",L"\uc800 \ubd88\ube5b \ud558\ub098\ub294 \uc5c9\ub6b1\ud55c \ub370 \uc788\ub124.");
        else if(s.lit<16) line("venice_peg","A little thin on this side. I can manage.",L"A little thin on this side. I can manage.",L"\uc774\ucabd \ubd88\ube5b\uc774 \uc880 \ubaa8\uc790\ub77c\ub124. \uadf8\ub798\ub3c4 \ub0b4\ub9b4 \uc218 \uc788\uc5b4.");
        else line("venice_peg","Green. There you are.",L"Green. There you are.",L"\ucd08\ub85d\ubd88. \uac70\uae30 \uc788\uc5c8\ub124.");
    }
    if(s.ready) {
        if(craft.phase==plane::Absent) {
            const bool arrived=s.story && (venice::has(venice::Landed) || venice::is(venice::Aboard));
            craft.come(16-s.lit,s.crooked(),arrived?plane::stand:-21.f);
        }
        const auto prior=craft.phase;
        craft.landing(f,1/30.f,foot?&p:nullptr);
        if(prior!=craft.phase) {
            if(craft.phase==plane::Roll) sound("strip_tyre",craft.p,"hit_cloth");
            if(craft.phase==plane::Cooling) sound("strip_stop",craft.p,nullptr);
            if(craft.phase==plane::Parked && s.story) venice::happened(venice::Landed);
        }
        if(foot) {
            V3 a=level(p);
            xyz[0]=int(lroundf(a.x)); xyz[2]=int(lroundf(a.z));
        }
    }
    mist=nearField?.74f:0.f;
    if(foot) pose();
    publish();
    return in.act && (cue!=Quiet || (!before && (s.pushing || s.ready || gap(p,s.trolley)<2)));
}
void place(V3 p,float heading) { want={p,heading,true}; }
void test(const char* cmd) {
    int n=0;
    if(!strcmp(cmd,"plane state")) {
        log("plane: phase %d t %.2f x %.2f y %.2f z %.2f rpm %.2f",int(craft.phase),craft.t,craft.p.x,craft.p.y,craft.p.z,craft.rpm);
        return;
    }
    if(flying && !strcmp(cmd,"strip end")) { endRequested=true; skip=true; return; }
    if(!strcmp(cmd,"strip end")) { testing=false; s={}; craft={}; mist=0; }
    else {
        if(!s.active || !strcmp(cmd,"strip begin")) { craft={}; s.begin(); }
        testing=true; s.story=false;
        if(!strcmp(cmd,"strip begin")) place(crates+V3{0,0,1.5f},-pi);
        else if(sscanf_s(cmd,"strip box %d",&n)==1) place(box(std::clamp(n,0,15)),0);
        else if(sscanf_s(cmd,"strip lamps %d",&n)==1) s.light(n);
        else if(!strcmp(cmd,"strip light")) { craft={}; s.lit_path(); }
        else if(!strncmp(cmd,"plane ",6)) {
            s.lit_path();
            const bool go=!strcmp(cmd,"plane go"),back=!strcmp(cmd,"plane home");
            const bool down=go || back || !strcmp(cmd,"plane stand");
            craft.come(16-s.lit,s.crooked(),down?plane::stand:!strcmp(cmd,"plane land")?-.5f:-21.f);
            craft.landing(country::field(),0,nullptr);
            if(go || back) begin_trip(go?plane::Out:plane::Back);
            else if(down) place(craft.doorstep()+V3{-.6f,0,0},pi/2);
            else place({-8,0,162},0);
        }
    }
    publish();
    log("strip: %d lit, %d crooked, %d carried, %d turns, clear %d, ready %d",s.lit,s.crooked(),s.held,s.turns,s.cleared(),s.ready);
}
struct Register { Register() { hooks={floor,tick,test,mix}; } } registration;
}
} }
