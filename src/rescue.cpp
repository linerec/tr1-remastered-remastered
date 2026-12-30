#define NOMINMAX
#include "common.h"
#include "rescue.h"
#include "rig.h"
#include "city_sound.h"
#include "sound.h"
#include "year.h"
#include "lara_moves.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
namespace trmod {
void quest_note(const std::wstring&);
std::string quest_flag_like(const char*);
namespace rescue {
namespace {
Scene scene;
Sim& s=scene.sim;
bool watching=false, trial=false, automatic=false, practice=false, noticed=false;
float after=0, strength=0;
double last=-1;
Point player;
const char* preview=nullptr;

void soundAt(const char* name,const char* fallback,Point p,float volume=1) {
    float d=hypotf(player.x-p.x,player.z-p.z);
    if (d>130) return;
    float gain=volume/(1+d*.023f);
    if (!sound::play(name,gain)) {
        Point q=town(p);
        float at[]={q.x,q.y,q.z};
        citysound::play(fallback,at,volume);
    }
}
void say(const char* name,const wchar_t* en,const wchar_t* ko) {
    if (quest_scene_on()) return;
    sound::play(name);
    quest_note(quest_in_korean()?ko:en);
}
void post() {
    const std::lock_guard<std::mutex> hold(guard);
    shown=scene;
    active=scene.on;
}
int record() {
    const auto f=quest_flag_like("rig_cast_");
    int n=0;
    if (sscanf_s(f.c_str(),"rig_cast_%d",&n)!=1 || n<0 || n>2000) return 0;
    return n;
}
void practiceMark() {
    int m=int(s.best*10+.5f);
    if (m>board.load() && !trial) {
        const auto old=quest_flag_like("rig_cast_");
        if (!old.empty()) quest_set_flag(old.c_str(),false);
        char mark[24];
        sprintf_s(mark,"rig_cast_%d",m);
        quest_set_flag(mark,true);
        board=m;
    }
    wchar_t text[80];
    swprintf_s(text,quest_in_korean()?L"\ud6c8\ub828 \ud22c\uc0ac \uac70\ub9ac  %.1f m":L"Practice cast  %.1f m",s.distance);
    quest_note(text);
}
void change(Stage was,bool up) {
    if (s.stage!=was) {
        switch (s.stage) {
        case Caught:
            if (s.drill) practiceMark();
            else say("rig_grab",L"Got it! Send the messenger!",L"\uc7a1\uc558\uc5b4\uc694! \uc911\uac04 \uc904 \ubcf4\ub0b4\uc694!");
            break;
        case Reeling:
            if (!s.drill || was==Flying) soundAt("rig_rasp","chain",s.start);
            break;
        case Hawser:
            say("rig_rope",L"Big rope now. All hands!",L"\uc774\uc81c \uad75\uc740 \uc904\uc774\uc57c. \ub2e4\ub4e4 \uc7a1\uc544!");
            break;
        case Haul:
            quest_note(quest_in_korean()?L"\ubc30\uac00 \uc624\ub97c \ub54c \ud589\ub3d9 \ud0a4\ub97c \ub204\ub974\uace0 \ub0b4\ub824\uac08 \ub54c \ub193\uc73c\uc138\uc694.":L"Hold Action as she rises. Release as she falls.");
            break;
        case Alongside: say("rig_arms",L"Mind his arms!",L"\ud314 \uc870\uc2ec\ud574\uc694!"); break;
        case Ashore:
            say("rig_will",L"Will?",L"\uc70c?");
            if (!trial) rig::happened(rig::Line); // Book keeps guest visits out of the story.
            break;
        default: break;
        }
    } else if (s.stage==Haul && up!=s.rising) {
        if (s.rising) say("rig_heave",L"Heave!",L"\ub2f9\uaca8!");
        else say("rig_hold",L"Hold!",L"\ubc84\ud168!");
    }
}
void voices(float a) {
    if (s.drill || s.stage!=Waiting) return;
    auto cue=[&](float t) { return a>=t && a-step<t; };
    if (cue(1)) say("rig_home",L"Home, Kit. Put the kettle on.",L"\ud0a4\ud2b8, \uc9d1\uc5d0 \uac00\uc11c \ubb3c \uc62c\ub824\ub194.");
    if (cue(3.6f)) say("rig_boy",L"I can pull.",L"\ub098\ub3c4 \ub2f9\uae38 \uc218 \uc788\ub294\ub370.");
    if (cue(6.8f)) say("rig_blame",L"You said the slip was clear!",L"\uacbd\uc0ac\ub85c \uad1c\ucc2e\ub2e4\uba70!");
    if (cue(9.4f)) say("rig_sea",L"It was. Then the sea came over it.",L"\uad1c\ucc2e\uc558\uc9c0. \ud30c\ub3c4\uac00 \ub36e\uce58\uae30 \uc804\uae4c\uc9c4.");
    if (cue(13)) say("rig_pray",L"Please. All of them.",L"\uc81c\ubc1c\uc694. \ud55c \uc0ac\ub78c\ub3c4 \ube60\uc9d0\uc5c6\uc774.");
}
void air(bool call) {
    const double clock=year::count()*24.+year::hour();
    if (call) after=1;
    else if (last>=0) after=(std::max)(0.f,after-float(fabs(clock-last)));
    last=clock;
    float target=call || after>0 ? 1.f:0.f;
    strength+=(std::clamp)(target-strength,-step/16,step/9);
    gale=ease(strength);
}
void stageTest() {
    if (!preview) return;
    const char* word=preview;
    preview=nullptr;
    scene.feet=player;
    scene.crowd=16;
    if (!strcmp(word,"rockets")) { scene.crowd=0; return; }
    if (!strcmp(word,"waiting") || !strcmp(word,"drill")) return;
    Point origin=player+Point{.65f,1.45f,0};
    for (int i=-32;i<=32;++i) {
        float z=i*.01f;
        Point dir{sqrtf(.91f-z*z),.3f,z};
        if (!s.covers(origin,dir)) continue;
        s.shoot(origin,dir);
        break;
    }
    if (!strcmp(word,"play")) { automatic=true; return; }
    Stage requested=Flying;
    if (!strcmp(word,"reel")) { s.leave(); s.shoot(origin,{.98f,.02f,.19f}); requested=Reeling; }
    if (!strcmp(word,"catch")) requested=Caught;
    if (!strcmp(word,"messenger")) requested=Messenger;
    if (!strcmp(word,"hawser")) requested=Hawser;
    if (!strcmp(word,"haul") || !strcmp(word,"smoke")) requested=Haul;
    if (!strcmp(word,"lift") || !strcmp(word,"hood")) requested=Alongside;
    if (!strcmp(word,"ashore")) requested=Ashore;
    for (int i=0;i<2000 && s.stage!=requested;++i) s.tick(fmodf(s.time+step,swell)<swell*.5f);
    if (!strcmp(word,"hood")) for (int i=0;i<153;++i) s.tick(false);
    if (!strcmp(word,"smoke")) for (int i=0;i<200 && !s.smoke;++i) s.tick(true);
}
}
void test(const char* word) {
    if (!cfg_testing()) return;
    if (!strcmp(word,"state")) {
        log("rescue: on %d stage %d t %.2f wind %.1f misses %d work %.2f best %.1f",scene.on,int(s.stage),s.time,s.wind,s.misses,s.work,s.best);
        return;
    }
    trial=automatic=practice=false;
    scene={};
    preview=nullptr;
    for (auto w:{"rockets","waiting","flight","reel","catch","messenger","hawser","haul","smoke","lift","hood","ashore","drill","play"})
        if (!strcmp(w,word)) { trial=true; preview=w; practice=!strcmp(w,"drill"); }
}
void world(bool home,Point feet,bool play,bool pull,bool leave) {
    player=feet;
    const bool saved=home && quest_flag("rig_line");
    if (saved && (!watching || board<0)) board=record();
    if (!saved) board=-1;
    watching=home;
    const bool call=home && (trial?!practice:(rig::visiting(rig::Storm) || rig::is(rig::Storm)) && !rig::has(rig::Line));
    if (!home) {
        loan=false;
        if (scene.on || active) { scene={}; post(); }
        noticed=false;
        gale=0;
        return;
    }
    const auto date=almanac::date(year::today());
    const float h=year::hour();
    const bool drill=!call && (trial?practice:saved && date.day<=7 && date.weekday==6 && h>=9.5f && h<11);
    if (call || strength>0 || after>0) air(call);
    else { strength=after=0; last=-1; gale=0; }
    if (!call && !drill) {
        loan=false;
        if (scene.on || active) { scene={}; post(); }
        noticed=false;
        return;
    }
    if (!scene.on || drill!=s.drill) {
        scene={};
        scene.on=true;
        s.drill=drill;
        s.wind=drill?0.f:18.f;
        s.best=(std::max)(0,board.load())*.1f;
    }
    stageTest();
    float range=hypotf(feet.x,feet.z);
    loan=(trial || rig::visiting(rig::Storm)) && range<4 && play;
    if (!drill && (s.time==0 || (s.time>=1.8f && s.time-step<1.8f))) {
        if (!sound::play("rig_rocket")) {
            Point ear=town(player);
            float at[]={ear.x,ear.y+1400,ear.z};
            citysound::play("banger",at,1.8f);
            citysound::play("firework",at,1.25f);
        }
    }
    if (range<130) {
        if (fmodf(s.time,4.8f)<step) soundAt("rig_motor","eng_diesel",s.boat().centre,2.5f);
        if (!drill && fmodf(s.time,swell)<step) soundAt("rig_break","wave",{34,sea(4),4},2);
    }
    if (range<38) {
        if (play && range>4) voices(scene.crowd+step);
        scene.crowd=(std::min)(scene.crowd+step,60.f);
    } else scene.crowd=0;
    if (range>7) noticed=false;
    if (play && !noticed && range<3.1f && s.stage==Waiting) {
        noticed=true;
        if (drill) quest_note(quest_in_korean()?L"\uad6c\uba85\uc815 \ud6c8\ub828. \uc904 \ubc1c\uc0ac\uae30\ub85c \ubc30 \ub108\uba38\ub97c \uc870\uc900\ud558\uc138\uc694.":L"Sunday practice. Aim the line thrower over the boat.");
        else say("rig_aim",L"Over her! Give it a bit of wind!",L"\ubc30 \ub108\uba38\ub85c! \ubc14\ub78c\uc774 \ubd88\uc5b4\uc624\ub294 \ucabd\uc73c\ub85c \ub354!");
    }
    if (!trial && s.stage!=Waiting && (!play || leave || hypotf(feet.x-scene.feet.x,feet.z-scene.feet.z)>.75f))
        s.leave();
    const Stage was=s.stage;
    bool up=s.rising;
    float smoke=s.smoke;
    s.tick(automatic?fmodf(s.time+step,swell)<swell*.5f:pull);
    if (!smoke && s.smoke>0) soundAt("rig_rasp","chain",s.start);
    change(was,up);
    post();
}
bool working() { return scene.on && s.stage!=Waiting && s.stage<Ashore; }
bool aim(Point origin,Point direction,bool fire,bool& hit) {
    if (!scene.on || s.stage!=Waiting || fabsf(player.y)>.36f ||
        player.x< -1.55f || player.x>2.2f || fabsf(player.z)>2.45f ||
        direction.x<.78f || fabsf(direction.z)>.47f || direction.y>.66f) return false;
    hit=s.covers(origin,direction);
    if (fire && s.shoot(origin,direction)) {
        scene.feet=player;
        soundAt("rig_cord","chain",origin);
        post();
    }
    return true;
}
void pose() {
    if (!working() || s.stage==Flying || s.stage==Alongside) return;
    moves::Want w;
    bool reel=s.stage==Reeling;
    w.move=reel?moves::HandOver:moves::ThreadPull;
    w.stand=true;
    Point foot=town(scene.feet);
    w.ground=2560-foot.y;
    w.body[0]=foot.x-180*1024; w.body[1]=w.ground-382; w.body[2]=foot.z+488*1024;
    w.yaw=1.5707963f;
    float phase=fmodf(s.age,reel?.88f:1.4f)/(reel?.88f:1.4f);
    w.phase=reel || s.pulling || s.stage<Haul?phase:.64f;
    w.grip=moves::Pole;
    for (int i=0;i<2;++i) {
        float cycle=fmodf(phase+i*.5f,1.f);
        float reach=reel?.36f+.19f*cosf(6.283185f*cycle):.55f-.20f*i-.18f*sinf(3.14159f*w.phase);
        w.hand[i][0]=w.body[0]+434*reach;
        w.hand[i][1]=w.ground-456;
        w.hand[i][2]=w.body[2];
    }
    w.held=3;
    moves::want(w);
}
} }
