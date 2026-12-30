#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "tide_bay.h" // JOY tide
#include "boat.h"
#include "swash_contacts.h" // JOY swash
#include "seaplane.h" // JOY seaplane
#include "year.h"
#include "weather.h"
#include "boat_course.h"
#include "hud.h"
#include "venice.h"
#include "boat_kept.h"
#include "boat_frame.h"
#include "boat_water.h"
#include "boat_near.h"
#include "game_tr1.h"
#include "engine.h"
#include "city_physics.h"
#include "city_sound.h"
#include "lara_moves.h"
#include "sound.h"
#include "speech.h"
#include "vehicle_rt.h"
#include <algorithm>
#include <cstdio>

namespace trmod::city::gaps { void boat_jump(const char*,float,float,float); }
namespace trmod::boat {
void note(const wchar_t*);
namespace {
Hull hull;
Harbour sea;
Logbook book;
std::wstring path;
bool loaded=false,ready=false,driver=false,dirty=false,warned=false;
bool motorBank=false;
int driveFor=0;
float gas=0,wheel=0;
int ticks=0,retry=0,cool=0,lastBell=0;
uint8_t* rider=nullptr;
template<class T> T& field(uint8_t* p,int offset) { return *reinterpret_cast<T*>(p+offset); }
void warn() {
    if(warned) return;
    warned=true;
    note(quest_in_korean()?L"\ubcf4\ud2b8 \uae30\ub85d\uc744 \uc800\uc7a5\ud560 \uc218 \uc5c6\uc2b5\ub2c8\ub2e4.":L"Boat log unavailable. Changes won't be saved.");
}
void read() {
    if(loaded) return;
    loaded=true;
    if(cfg_testing()) return;
    wchar_t root[MAX_PATH];
    DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH);
    if(!n || n>=MAX_PATH-24 || kept::second()) { warn(); return; }
    std::wstring dir=std::wstring(root)+L"\\TRR";
    if(!CreateDirectoryW(dir.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS) { warn(); return; }
    path=dir+L"\\Boat.bin";
    std::vector<uint8_t> data;
    int was=0;
    auto found=kept::read(path,data,4096,Logbook::inspect,&was);
    if(found==kept::NotOurs || was==2) { path.clear(); warn(); }
    if(found==kept::Good) {
        std::memcpy(&book,data.data(),sizeof book);
        if(was) note(quest_in_korean()?L"\uc774\uc804 \ubcf4\ud2b8 \uae30\ub85d\uc744 \ubcf5\uad6c\ud588\uc2b5\ub2c8\ub2e4.":L"Recovered the previous boat log.");
    }
}
bool save() {
    if(ready && !seaplane::borrowed) { book.x=hull.x; book.z=hull.z; book.yaw=hull.yaw; } // JOY seaplane
    book.check=book.sum();
    if(cfg_testing()) return true;
    if(path.empty()) return false;
    dirty=!kept::write(path,&book,sizeof book);
    if(dirty) { warn(); retry=150; }
    return !dirty;
}
Trial trial;
Jump jump;
bool testBet=false,record=false;
int result=-1,show=0;
std::wstring timer;
void cancel() {
    if(trial.run>=0 || show) hud::clock(L"",-1);
    trial={}; jump={}; show=0;
}
void races(float x,float z,bool air) {
    if((testBet || venice::is(venice::Bet)) && yellow.crossed(x,z,hull)) lock::begin_bet();
    int j=jump.update(x,z,air,hull);
    if(j>=0) city::gaps::boat_jump(slips[j].name,hull.x*unit,hull.y*unit-2560,hull.z*unit);
    int finish=trial.update(x,z,hull);
    bool ko=quest_in_korean();
    if(finish>=0) {
        result=finish; show=105;
        auto& best=book.best[finish];
        record=!best || unsigned(trial.elapsed)<best;
        if(record) {
            best=trial.elapsed;
            record=save();
            if(record) {
                note(ko?L"\ub300\ub2c8  \ub354 \ube60\ub978 \uc2dc\uacc4\uac00 \ud544\uc694\ud558\uaca0\ub124\uc694.":L"Danny  I'll need a faster watch.");
                auto key=speech::key("venice_danny","I'll need a faster watch.");
                if(!quest_scene_on() && speech::length_ms(key)) speech::say(key,nullptr,speech::Face);
            }
        }
    }
    if(trial.run>=0) show=0;
    if(!show && trial.run<0) return;
    const wchar_t* names[][3]={{L"HARBOUR",L"BRIDGES",L"COAST"},
        {L"\ud56d\uad6c",L"\ub2e4\ub9ac",L"\ud574\uc548"}};
    int id=show?result:trial.run,t=trial.elapsed;
    wchar_t text[96];
    swprintf_s(text,L"%ls    %d:%02d.%02d",names[ko][id],t/1800,t/30%60,t%30*100/30);
    timer=text;
    if(show && record) timer+=ko?L"   \uc2e0\uae30\ub85d":L"   RECORD";
    else if(!show) {
        swprintf_s(text,L"    %d/%d",trial.next,courses[id].count);
        timer+=text;
    }
    hud::clock(timer,-1);
    if(show) --show;
}
void berth() { place(hull,sea,berthX,berthZ,berthYaw); }
void start() {
    read(); sea.update(); timer.reserve(96);
    place(hull,sea,book.x,book.z,book.yaw);
    auto w=sea.at(hull.x,hull.z);
    if(!book.loan || !fits(hull,sea) || (!w.sand && w.depth<.2f)) berth();
    ready=true;
}
bool mine() { return book.loan || venice::visiting(venice::Lent) || seaplane::offered(); } // JOY seaplane
void publish() {
    if (ready && !hull.flying) swash::bow(hull.x,hull.z,hull.vx,hull.vz,hull.yaw); // JOY swash
    nearBoat.publish(hull,ready && (driver || std::abs(hull.speed)>.1f));
    std::lock_guard<std::mutex> hold(pictures);
    if(!ready) trail.count=0;
    else if(ticks%2==0 && ticks!=picture.tick) trail.add(hull);
    picture={hull,ready,driver && !seaplane::aboardPlane,!mine(),book.lamps!=0,ticks}; // JOY seaplane
}
void level(Point p,float* q) {
    q[0]=(p.x-ox)*unit; q[1]=5120-p.y*unit; q[2]=(p.z+oz)*unit;
}
void move(uint8_t* it,Point p,bool drop) {
    float xyz[3];
    level(p,xyz);
    for(int i=0;i<3;++i) field<int32_t>(it,tr1::ITEM_POS_X+4*i)=int(std::lround(xyz[i]));
    if(field<int16_t>(it,tr1::ITEM_ROOM)!=253) {
        auto base=field<uint8_t*>(g_base,tr1::RVA_ITEMS_PTR);
        if(base && it>=base && (it-base)%tr1::ITEM_STRIDE==0)
            reinterpret_cast<void(__fastcall*)(int16_t,int16_t)>(g_base+tr1::RVA_ITEM_NEW_ROOM)(int16_t((it-base)/tr1::ITEM_STRIDE),253);
    }
    auto* info=tr1::lara_info();
    field<int16_t>(info,tr1::INFO_WATER_STATUS)=0;
    field<int16_t>(info,tr1::INFO_GUN_STATUS)=0;
    const int16_t anim=drop?tr1::ANIM_FALL_FORWARD:tr1::ANIM_STOP;
    auto rec=field<uint8_t*>(g_base,tr1::RVA_ANIMS_PTR)+anim*tr1::ANIM_STRIDE;
    field<int16_t>(it,tr1::ITEM_ANIM)=anim;
    field<int16_t>(it,tr1::ITEM_FRAME)=field<int16_t>(rec,tr1::ANIM_FIRST_FRAME);
    field<int16_t>(it,tr1::ITEM_STATE)=field<int16_t>(it,tr1::ITEM_GOAL)=field<int16_t>(rec,tr1::ANIM_STATE);
    field<int16_t>(it,tr1::ITEM_ROT_Y)=int16_t(hull.yaw*10430.378f);
    field<int16_t>(it,tr1::ITEM_ROT_X)=field<int16_t>(it,0x68)=0;
    field<int16_t>(it,tr1::ITEM_SPEED)=field<int16_t>(it,tr1::ITEM_FALL_SPEED)=0;
    auto& flags=field<uint16_t>(it,tr1::ITEM_FLAGS);
    flags=uint16_t((flags&~tr1::ITEM_AIRBORNE)|(drop?tr1::ITEM_AIRBORNE:0));
}
static moves::Move ours(bool brace) {
    return brace ? moves::BoatBrace : moves::BoatDrive;
}
void sit(uint8_t* it) {
    auto& s=hull;
    move(it,{s.x,s.y+.42f,s.z},false);
    moves::Want w;
    w.held=15; w.grip=moves::Pole;
    w.yaw=s.yaw; w.pitch=s.pitch; w.roll=s.roll;
    float brace=clamp(std::abs(s.vy)*.23f+s.slap);
    w.move=ours(brace>.45f || s.flying);
    level(aboard(s,.43f,.64f+.12f*brace,.31f),w.body);
    level(aboard(s,.26f,1,.70f),w.hand[0]);
    level(aboard(s,.75f,.80f,.58f),w.hand[1]);
    for(int j=0;j<2;++j) level(aboard(s,.36f+.14f*j,.18f,.87f),w.foot[j]);
    moves::want(w);
    // Keep the ordinary free orbit. Never write a mouse angle or FOV.
    field<int32_t>(g_base,0x420C7C)=3400;
}
void stop() {
    if(!driver) return;
    cancel(); driveFor=0; driver=false; rider=nullptr;
    sound::engine(EngineSound{},0,0,0);
    veh_rt::rest_boarding(); cool=12;
    save();
}
bool ashore(uint8_t* it) {
    Point wet={}; bool swim=false;
    for(float a:{0.f,-1.5f,1.5f,-3.f,-4.5f}) for(float b:{-1.7f,1.7f,-2.2f,2.2f,0.f}) {
        if(!b && a>-4) continue;
        Point p=aboard(hull,b,0,a);
        float x=p.x*unit,z=p.z*unit;
        const float line=tide::sea(x,z);
        auto f=cityphys::under(x,line,z,960,92);
        if(f.y>=line-tide::wade && f.y<=-2560+(hull.y+2.22f)*unit && cityphys::space(x,f.y+5,z,770,111)) {
            p.y=(2560+f.y)/unit;
            move(it,p,false); return true;
        }
        if(f.y<line-tide::wade && cityphys::space(x,line,z,850,115)) {
            wet=p; wet.y=(line+2560)/unit+.37f; swim=true;
        }
    }
    if(swim) move(it,wet,true);
    return swim;
}
void sounds() {
    auto& s=hull;
    if(driver && !motorBank) {
        EngineSound e;
        e.on=true; e.rpm=800+4650*s.rpm; e.load=s.load; e.car_model=182;
        e.gain=.84f; e.speed=s.speed*unit*dt; e.top_speed=25*unit*dt;
        sound::engine(e,s.x/block-180,(5120-s.y*unit)/1024,s.z/block+488);
    }
    float p[]={s.x*unit,s.y*unit-2560,s.z*unit};
    if(s.thud>2) citysound::play(motorBank?"boat_hit":"hit_wood",p,clamp(s.thud*.12f),.7f);
    else if(s.rub>3 && ticks%6==0) citysound::play(motorBank?"boat_rub":"scrape_wood",p,.48f);
    else if(s.slap>.3f || (!motorBank && s.plane>.7f && ticks%12==0)) citysound::play(motorBank?"boat_slap":"hit_water",p,.34f+s.slap*.65f,.75f+.28f*s.plane);
    static constexpr float buoys[][2]={{380,250},{404,216},{404,243},{436,224},{438,256},{452,96},{492,206},{492,346},{490,327},{505,330}};
    if(ticks-lastBell>65) cans([](float x,float z,int,int){
        if(ticks-lastBell<=65 || std::abs(nearBoat.wave(x*unit,z*unit))<.057f) return;
        float q[]={x*unit,tide::water(x/block,z/block)+250,z*unit};
        citysound::play("bell_buoy",q,.79f); lastBell=ticks;
    });
    if(ticks-lastBell>65) for(auto& b:buoys) {
        float x=b[0]*1024,z=b[1]*1024;
        if(std::abs(nearBoat.wave(x,z))<.057f) continue;
        float q[]={x,tide::sea(x,z)+250,z};
        citysound::play("bell_buoy",q,.79f); lastBell=ticks; break;
    }
}
}
}

#include "seaplane_play.inl" // JOY seaplane

namespace trmod::boat {
void mix(citymix::Scene& scene,const citymix::Bank& bank) {
    if(!driver || seaplane::silent) return; // JOY seaplane
    auto loop=[&](const char* name,uint32_t id,float volume,float pitch) {
        int index=bank.find(name);
        if(index<0) return false;
        if(volume>.004f && scene.count<citymix::kPlays) {
            auto& group=bank.groups()[index];
            auto& voice=scene.play[scene.count++];
            voice={}; voice.key=id; voice.clip=uint16_t(group.first);
            voice.flags=citymix::Loop; voice.gain=group.level*volume;
            voice.pitch=pitch; voice.send=.07f;
        }
        return true;
    };
    float pitch=.61f+.93f*hull.rpm;
    bool active=loop("boat_motor",0x42540001,.48f+.39f*hull.load,pitch);
    if(active && !motorBank) sound::engine(EngineSound{},0,0,0);
    motorBank=active;
    if(!active) return;
    loop("boat_push",0x42540002,.76f*clamp(1-std::abs(hull.speed-7)*.32f)*hull.load,pitch);
    loop("boat_wash",0x42540003,hull.flying?0:.36f*hull.plane,.82f+.33f*hull.rpm);
}
bool riding() { return driver; }
void lend() { read(); if(!book.loan) { book.loan=1; save(); } }
bool lent() { read(); return book.loan!=0; }
void carry(bool on) { read(); if(on!=bool(book.lamps)) { book.lamps=on; save(); } }
bool now(Now& out) {
    std::lock_guard<std::mutex> hold(pictures);
    const auto& s=picture.s;
    out={picture.rider,{(s.x-ox)*unit,5120-s.y*unit,(s.z+oz)*unit},{s.vx*unit*dt,s.vy*unit*dt,s.vz*unit*dt},s.yaw};
    return picture.visible;
}
void leave() {
    if(!ready) return;
    if(driver) stop(); else save();
    seaplane::reset(); // JOY seaplane
    ready=false; motorBank=false; publish();
}
const wchar_t* offer(uint8_t* it,bool act,bool ko) {
    if(!ready || !mine() || cool || !it || field<int16_t>(it,tr1::ITEM_HITPOINTS)<=0) return nullptr;
    if(driver) {
        if(auto line=seaplane::offer(act,ko)) return line; // JOY seaplane
        if(act && ashore(it)) { stop(); publish(); return L""; }
        return ko?L"\ubcf4\ud2b8\uc5d0\uc11c \ub0b4\ub9ac\uae30":L"Leave boat";
    }
    auto p=&field<int32_t>(it,tr1::ITEM_POS_X);
    if(bike_riding() || quest_staged() || quest_carrying() || veh_rt::boarding_rests() ||
       !reach(hull,p[0]/unit+ox,(5120-p[1])/unit,p[2]/unit-oz,field<int16_t>(tr1::lara_info(),tr1::INFO_WATER_STATUS)!=0)) return nullptr;
    if(act) { driver=true; rider=it; sit(it); publish(); return L""; }
    return ko?L"\ubcf4\ud2b8 \uc6b4\uc804\ud558\uae30":L"Drive Other Half";
}
void tick(uint8_t* it,float throttle,float steer) {
    if(!it || !cityphys::ready()) { leave(); return; }
    if(!ready) start();
    if(menu_is_open()) return;
    if(!book.loan && (quest_flag("venice_boat") || (venice::is(venice::Lent) && !venice::visiting(venice::Lent)))) lend();
    if(cool) --cool;
    if(dirty && --retry<=0) save();
    ++ticks; sea.update();
    auto p=&field<int32_t>(it,tr1::ITEM_POS_X);
    Point seat=seaplane::run.carries()?seaplane::run.feet:Point{hull.x,hull.y,hull.z}; // JOY seaplane
    if(driver && (it!=rider || field<int16_t>(it,tr1::ITEM_HITPOINTS)<=0 ||
        std::hypot(p[0]/unit+ox-seat.x,p[2]/unit-oz-seat.z)>6 || std::abs((5120-p[1])/unit-seat.y)>5)) stop();
    if(driver && driveFor>0) { throttle=gas; steer=wheel; --driveFor; }
    if(seaplane::tick(it,throttle,steer)) { // JOY seaplane
        if(driver && ticks%150==0) save();
        lock::boat_at((hull.x-ox)*unit,(hull.z+oz)*unit,hull.vx*unit*dt,hull.vz*unit*dt,driver);
        publish();
        if(driver && !seaplane::silent) sounds();
        return;
    }
    bool moving=driver || std::abs(hull.speed)>.001f;
    if(moving) {
        float x=hull.x,z=hull.z; bool air=hull.flying;
        step(hull,sea,driver?throttle:0,driver?steer:0);
        if(driver) races(x,z,air);
        if((!driver && hull.speed==0) || (driver && ticks%150==0)) save();
    } else if(std::hypot(p[0]/unit+ox-hull.x,p[2]/unit-oz-hull.z)<200) {
        auto w=sea.at(hull.x,hull.z);
        settle(hull,w);
    }
    static bool told=false;
    const bool aground=driver && hull.ground>=.99f;
    if (aground && !told) note(quest_in_korean() ? L"\ubaa8\ub798\uc5d0 \uc5b9\ud614\ub2e4. \ubc00\ubb3c\uc5d0 \ub2e4\uc2dc \ub72c\ub2e4." : L"Aground. She'll float on the flood.");
    told=aground;
    if(driver) sit(it);
    lock::boat_at((hull.x-ox)*unit,(hull.z+oz)*unit,hull.vx*unit*dt,hull.vz*unit*dt,driver);
    publish();
    if(moving) sounds();
}
int test(const char* command) {
    if(!cfg_testing() || !command || eng::index()!=0) return 0;
    char word[20]={};
    if(sscanf_s(command,"%19s",word,unsigned(sizeof word))!=1) return 0;
    auto is=[&](const char* name){return std::strcmp(word,name)==0;};
    auto* it=tr1::lara_item();
    if(is("lend")) lend();
    else if(is("bet")) testBet=std::strcmp(command,"bet off")!=0;
    else if(is("carry")) carry(std::strcmp(command,"carry 0")!=0);
    else if(is("state")) {
        log("boat: ready %d lent %d aboard %d lamps %d u %.4f v %.4f yaw %.2f m/s %.2f y %.2f trial %d next %d best %u %u %u bet %d",
            ready,book.loan,driver,book.lamps,hull.x/block,hull.z/block,hull.yaw*57.29578f,hull.speed,hull.y,
            trial.run,trial.next,book.best[0],book.best[1],book.best[2],testBet);
    } else if(!it || field<int32_t>(g_base,tr1::RVA_LEVEL_NUMBER)!=0 || !cityphys::ready()) {
        log("boat: wait for home"); return 0;
    } else {
        if(!ready) start();
        if(is("plane")) return seaplane::test(command,it); // JOY seaplane
        if(is("board")) {
            if(!driver && bike_riding()) return 0;
            lend(); rider=it; driver=true; cool=12;
        } else if(is("at") || is("berth")) {
            float u=339,v=251.35f,yaw=berthYaw*57.29578f;
            if(is("at") && (sscanf_s(command,"at %f %f %f",&u,&v,&yaw)!=3 ||
                !std::isfinite(u+v+yaw) || u<=0 || v<=0 || u>=1024 || v>=1024)) return 0; // JOY grid
            cancel(); driveFor=0;
            place(hull,sea,u*block,v*block,yaw*.0174532925f);
            { std::lock_guard<std::mutex> hold(pictures); trail.count=0; }
        } else if(is("go")) {
            float a,b; int n;
            if(driver && sscanf_s(command,"go %f %f %d",&a,&b,&n)==3 &&
               std::isfinite(a+b) && n>=0 && n<=30000) {
                gas=clamp(a,-1,1); wheel=clamp(b,-1,1); driveFor=n; return n;
            }
            log("boat: board first, then go THROTTLE STEER TICKS"); return 0;
        } else { log("boat: unknown word %s",word); return 0; }
        if(driver) sit(it);
    }
    publish(); return 0;
}
}
