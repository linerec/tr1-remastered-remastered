// The lamp of the 23:47. All distances in level units, y down until the
// town renderer. Only the control thread examines rooms or items.
#define NOMINMAX
#include "engine.h"
#include "lamp.h"
#include "strip_link.h" // JOY strip
#include "city_last_train.h"
#include "year.h"
#include "lamp_core.h"
#include "lamp_picture.h"
#include "lamp_kept.h"
#include "torch.h" // JOY torch
#include "action_key.h"
#include "charge_arm.h"
#include "keys.h"
#include "hook.h"
#include "city_gl.h"
#include "city_physics.h"
#include "city_rooms.h"
#include "city_bus.h"
#include "vehicle_rt.h"
#include "posture_play.h"
#include "lamp_arm.h"
#include "lara_moves.h"
#include <cstdio>
namespace trmod {
bool quiet_underground(){return quiet_mod.on;}
namespace lamp {
namespace {
namespace game=both;
template<class T>T& read(uint8_t* p,size_t off){return *reinterpret_cast<T*>(p+off);}
template<class T>T& field(eng::Rva r){return read<T>(r.at(),0);}
constexpr float rad=.00009587379924f;
constexpr V3 down{0,1,0};
V3 position(uint8_t* it){
    auto p=reinterpret_cast<int32_t*>(it+game::ITEM_POS_X);
    return {float(p[0]),float(p[1]),float(p[2])};
}
V3 cityPoint(V3 p){return {p.x+180*1024,2560-p.y,p.z-488*1024};}
V3 levelPoint(V3 p){return {p.x-180*1024,2560-p.y,p.z+488*1024};}
V3 facing(float yaw){return {sinf(yaw),0,cosf(yaw)};}
bool overrideHave=false,loan=false;
struct Session {
    uint8_t* roomsAt=nullptr;
    int level=-1,clock=-1,tick=0,hold=0,collect=0,reach=0,next=5500,watch=0,from=0,span=0;
    int16_t room=-1;
    bool town=false,active=false,seen=false,visitor=false,hand=false,ready=false;
    street::V native{};
    Wick wick;
    Swing swing;
    V3 feet{},palm{},hip{},pivot{},velocity{},flame{},guest{};
    float yaw=0,blend=0,carry=0,rest=0,range=0;     // carry: how far it hangs from her hand and not from her belt
    Startle startled[1024];
    Picture pic;
} s;
// Two ways of picking something up are in her book: on dry ground, and swimming. Only one ends on her feet.
bool ends_standing(uint8_t* table,uint8_t* a){
    const int next=read<int16_t>(a,::tr1::ANIM_NEXT_ANIM);
    return next>=0 && next<200 && read<int16_t>(table+next*game::ANIM_STRIDE,game::ANIM_STATE)==::tr1::AS_STOP;
}
#include "lamp_sound.inl"
#include "lamp_world.inl"
constexpr float kSize=.76f;                      // of the one in the case: that is made to be looked at, this to be carried
Mat hang(V3 feet){
    auto face=kit::ry(s.yaw);
    V3 hip=length(s.hip)>10?s.hip:face.turn({-164,-447,-25});
    V3 hand=s.hand?s.palm:face.turn({-169,-711,211});
    V3 at=feet+kit::lerp(hip,hand,(std::max)(s.blend,s.carry));
    return kit::move(at)*face*kit::rx(s.swing.angle)*kit::ry(2.94f)*kit::scale(kSize,-kSize,kSize)*kit::move({0,-lamp_model::ring,0});
}
#include "lamp_arm.inl"
void publish(){
    auto& l=link();
    auto& p=s.pic;
    p.seconds=float(s.tick%54000)/30;
    p.lit=s.active && s.ready && s.range>0;
    p.power=s.wick.strength();
    p.rest=s.town?1:s.rest;
    p.dim=s.town?.42f:1;
    p.visitor=s.visitor;
    Light a;
    if(p.lit){
        V3 f=s.town?cityPoint(s.flame):s.flame;
        a={{f.x,f.y,f.z,s.range*(s.town?1.7f:1)},{p.power*(.97f+.03f*sinf(p.seconds*19)),p.rest,s.town?1.f:0.f,0}};
    }
    std::lock_guard<std::mutex> guard(l.lock);
    picture()=p;
    l.town=s.town?a:Light{};
    l.level=s.town?Light{}:a;
}
void test(const char* what){
    if(!strcmp(what,"give"))left_for_her();
    else if(!strcmp(what,"take")){
        // Before the case, as if she had been asked and had said yes.
        if(auto* it=game::lara_item())read<int32_t>(it,game::ITEM_POS_Z)=int32_t(45.74f*1024);
        link().take=true;
    }
    else if(!strcmp(what,"state"))log("lamp: left %d taken %d selected %d raised %d oil %d use %d range %.1f",
        int(lamp_kept::has(lamp_kept::Left)),int(lamp_kept::has()),int(s.active),int(s.wick.high),s.wick.oil,s.wick.used,s.range);
}
// The Home levels may have different animation numbers. Find the dry
// pickup by its state and let LaraControl run it, including the return.
void take(uint8_t* it){
    // The case stands at her chest: while the engine's stoop runs its time she takes the lamp out with both hands.
    if(s.span){
        const float f=float(read<int16_t>(it,game::ITEM_FRAME)-s.from)/s.span;
        if(read<int16_t>(it,game::ITEM_STATE)!=39 || f<0 || f>1)s.span=0;
        else{
            moves::Want w;
            const auto at=position(it);
            w.move=moves::TakeChest;w.phase=f;w.yaw=read<int16_t>(it,game::ITEM_ROT_Y)*rad;
            w.body[0]=at.x;w.body[1]=at.y-392;w.body[2]=at.z;
            moves::want(w);
        }
    }
    if(link().take.exchange(false))s.collect=90;
    if(!s.collect){s.reach=0;return;}
    --s.collect;
    if(!lamp_kept::has(lamp_kept::Left) || lamp_kept::has() || s.feet.x<43*1024 ||
       s.feet.x>44*1024 || fabsf(s.feet.z-45.74f*1024)>290 || fabsf(s.feet.y+1280)>300){s.collect=s.reach=0;return;}
    auto& state=read<int16_t>(it,game::ITEM_STATE);
    if(s.reach){
        if(state!=39){s.collect=s.reach=0;return;}
        if(read<int16_t>(it,game::ITEM_FRAME)>=s.reach){
            lamp_kept::give();s.collect=s.reach=0;s.active=true;
        }
        return;
    }
    if(quest_scene_on() || state!=::tr1::AS_STOP || !game::on_land())return;
    int gun=read<int16_t>(game::lara_info(),game::INFO_GUN_STATUS);
    if(gun==4)eng::guns_away(field<uint32_t>(game::RVA_INPUT_FLAGS));
    if(gun!=0)return;
    auto* anim=field<uint8_t*>(game::RVA_ANIMS_PTR);
    for(int i=0;anim && i<160;++i){
        auto* a=anim+i*game::ANIM_STRIDE;
        if(read<int16_t>(a,game::ANIM_STATE)!=39 || !ends_standing(anim,a))continue;
        int16_t first=read<int16_t>(a,game::ANIM_FIRST_FRAME);
        int n=read<int16_t>(a,::tr1::ANIM_FRAME_END)-first;
        if(n<10 || n>126)continue;
        read<int16_t>(it,game::ITEM_ROT_Y)=16384;
        read<int16_t>(it,game::ITEM_ANIM)=int16_t(i);
        read<int16_t>(it,game::ITEM_FRAME)=first;
        state=39;read<int16_t>(it,game::ITEM_GOAL)=::tr1::AS_STOP;
        s.reach=first+n/2;s.collect=n+2;s.from=first;s.span=n;
        return;
    }
}
void pre(){
    lamp_kept::tick();
    auto* it=game::lara_item();
    auto& l=link();
    if(!it || !game::rooms()){
        l.have=false;l.selected=false;s.active=s.ready=false;
        return;
    }
    int clock=field<int>(game::RVA_LEVEL_TIMER),level=game::level();
    if(s.level!=level || s.roomsAt!=game::rooms() || clock<s.clock){
        s=Session{};s.level=level;s.roomsAt=game::rooms();
        s.next=5401+int(GetTickCount64()%560);loan=false;forget();
    }
    s.clock=clock;++s.tick;
    bool home=!eng::two() && level==0;
    s.feet=position(it);
    s.town=home && s.feet.z>=488*1024 && cityphys::ready();
    static int ringing = 0;
    if(home && !s.town && !lamp_kept::has(lamp_kept::Left) &&
       lasttrain::tremble(year::count()*1440+int(year::hour()*60),
           fabsf(s.feet.y+1280)<460 && s.feet.x<44*1024 && s.feet.z<47*1024 &&
           hypotf(s.feet.x-44*1024,s.feet.z-45.74f*1024)<1850)){
        sound.pane=true;
        ringing=27;
    }
    s.pic.rattle=ringing ? .005f*ringing*sinf(float(ringing)*2.43f) : 0;
    if(ringing)--ringing;
    if(home)take(it);
    else l.take=false;
    bool available=(overrideHave || lamp_kept::has() || loan) && (home || lamp_mod.on);
    l.have=available;
    if(available && !s.town && rooms()>0 && rooms()<=game::MAX_ROOMS_SANITY && field<uint8_t*>(game::RVA_ITEMS_PTR))
        switches();
    if(l.equip.exchange(false) && available){
        s.active=!s.active;
        if(s.active && hook::link().selected)hook::link().equip=true;
    }
    if(l.stow.exchange(false) || !available)s.active=false;
    bool free=game::on_land() && !game::in_vehicle() && read<int16_t>(it,game::ITEM_HITPOINTS)>0 &&
        !capture_mode() && !demo_running() && (eng::two() || !(bike_riding() || quest_scene_on() ||
        quest_carrying() || quest_staged() || city::bus_aboard() || veh_rt::is_riding() || city::rooms_hides_her()));
    const unsigned use=game::IN_ACTION_CLASSIC|game::IN_ACTION_MODERN;
    bool press=s.active && free && (eng::two() || s.wick.high || actkey::holder().who==actkey::Nobody) &&
        !posture::holds(read<int16_t>(it,game::ITEM_STATE)) && !hook::busy() &&
        (keys::down(keys::Use) || (raw_input_flags()&use));
    s.hold=press?(std::min)(s.hold+1,6):0;
    int gun=read<int16_t>(game::lara_info(),game::INFO_GUN_STATUS);
    if(home && free && gun==4 && city::charge::holster.load())
        eng::guns_away(field<uint32_t>(game::RVA_INPUT_FLAGS)); // native holster for a signal throw
    if(press){
        auto& flags=field<uint32_t>(game::RVA_INPUT_FLAGS);
        if(gun>=2)flags&=~use;
        if(s.hold>=4)flags&=~32u;
        if(s.hold>=4 && gun==4)eng::guns_away(flags); // native holster, no light advantage until both hands are free
    }
    if(gun!=0 || posture::holds(read<int16_t>(it,game::ITEM_STATE)))s.blend=0;
    s.wick.step(s.hold>=4 && gun==0);
    l.oil=s.wick.oil;
    s.ready=free;
    l.selected=s.active;
}
void post(){
    auto* it=game::lara_item();
    bool lit=it && s.active && s.ready;
    if(lit && (read<int16_t>(game::lara_info(),game::INFO_GUN_STATUS)!=0 || hook::busy() ||
               posture::holds(read<int16_t>(it,game::ITEM_STATE)))){
        s.wick.high=false;s.blend=0;
    }
    if(lit && !s.town && s.wick.high)s.watch=36;
    else if(s.watch)--s.watch;
    link().flinch=s.watch?flinch:nullptr;
    if(!lit){
        sound.ring=sound.flutter=sound.sputter=0;
        s.visitor=false;s.hip={};s.blend=s.carry=0;s.hand=false;s.pivot={};s.velocity={};
        s.pic.count=s.pic.prints=0;s.range=0;
        publish();
        return;
    }
    s.feet=position(it);
    s.yaw=read<int16_t>(it,game::ITEM_ROT_Y)*rad;
    s.room=read<int16_t>(it,game::ITEM_ROOM);
    s.range=s.wick.range(s.town);
    s.blend=std::clamp(s.blend+(s.wick.high?.2f:-.2f),0.f,1.f);
    // Nothing else in her hands and both feet on the ground: she carries it as one carries a lamp.
    const bool free=read<int16_t>(game::lara_info(),game::INFO_GUN_STATUS)==0 && !hook::busy() &&
        !posture::holds(read<int16_t>(it,game::ITEM_STATE)) && !s.reach;
    s.carry=std::clamp(s.carry+(free?.12f:-.25f),0.f,1.f);
    if(!s.blend && !s.carry)s.hand=false;
    auto pivot=hang(s.feet)({0,lamp_model::ring,0});
    auto velocity=pivot-s.pivot;
    if(length(velocity)>500){velocity=s.velocity={};s.swing={};}
    float acc=dot(velocity-s.velocity,facing(s.yaw))*900/metre;
    s.swing.step(acc);
    s.pivot=pivot;s.velocity=velocity;
    s.rest+=((length(velocity)<5 && fabsf(s.swing.speed)<.28f?1.f:0.f)-s.rest)*.045f;
    s.pic.lamp=hang(s.feet);
    s.flame=s.pic.lamp({0,lamp_model::wick,0});
    sound.ring=std::clamp(fabsf(s.swing.speed)-.21f,0.f,1.f);
    sound.flutter=s.wick.high?s.wick.strength():0;
    sound.sputter=s.wick.high?1-s.wick.strength():0;
    if(!s.town)dynamic();
    hints();
    publish();
}
bool init(){
    overrideHave=cfg_int(L"lamp",L"have",0)!=0;
    lamp_mod.on=cfg_int(L"lamp",L"default_on",1)!=0;
    auto& l=link();l.test=test;l.pose=pose;l.audio=audio;
    return true;
}
bool initQuiet(){quiet_mod.on=cfg_int(L"quiet_underground",L"default_on",0)!=0;return true;}
}
void left_for_her(){
    lamp_kept::give(lamp_kept::Left);
    if(loan && !lamp_kept::has())s.active=false;
    loan=false;
}
void lend(bool on){loan=on;if(on)s.active=true;}
bool raised(){return s.active && s.ready && s.wick.high;}
bool covers(float x,float y,float z){return raised() && length(V3{x,y,z}-s.flame)<=s.range;}
}
Mod lamp_mod={"lamp","Lamp everywhere",lamp::init,lamp::pre,lamp::post,nullptr,true,false,BOTH_GAMES};
Mod quiet_mod={"quiet_underground","Quiet underground",lamp::initQuiet,nullptr,nullptr,nullptr,false,false,BOTH_GAMES};
}
