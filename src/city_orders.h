// Last Orders. All time is measured on the 30 Hz Home control clock.
#pragma once
#include "city_outbreak.h"
namespace trmod { namespace outbreak {
struct Spec {
    int uses, wind, recovery, force, targets;
    float reach, halfWidth, push;
    const char* contact;
};
constexpr Spec rack[Tools]={
    {0,  6, 7,1,1, .96f,.29f,1.1f,"slap"},
    {8,  5, 9,1,2, .96f,.54f,3.4f,"hit_steel"},
    {5,  7,10,2,2,1.34f,.54f,2.0f,"hit_wood"},
    {3,  5, 9,3,1,1.01f,.30f,1.7f,"hit_stone"},
    {12, 7,10,2,3,1.44f,.83f,3.3f,"hit_post"},
    {9,  9,12,2,4,1.34f,.88f,4.2f,"bell_last"},
    {7, 12,15,4,2,1.36f,.45f,5.4f,"hit_stone"},
    {14, 6, 9,2,3, .98f,.58f,4.4f,"clank"}
};
inline bool shield(int id){return id==Lid || id==Buckler;}
inline int recipe(int a,int b){
    if(a>b)std::swap(a,b);
    if(a==Lid && b==Plank)return Gong;
    if(a==Plank && b==Brick)return Maul;
    if(a==Lid && b==Brick)return Buckler;
    return Hands;
}
// Catch an attack aimed at the player, not one aimed past the player.
// The contact tick still belongs to the defender, before the street update.
inline bool intercept(const Case& c,int now) {
    return c.striking() && c.prey==-1 && now>=c.until-5 && now<=c.until;
}
struct Bag {
    int type=Hands, wears=0, spare=Hands, left=0;
    bool swap(){
        if(!spare)return false;
        std::swap(type,spare); std::swap(wears,left); return true;
    }
    void take(int item){
        if(item<1 || item>=Tools)return;
        if(item==spare)swap();
        else if(item!=type){ spare=type; left=wears; type=item; wears=0; }
        wears=(std::max)(wears,rack[type].uses);
    }
    bool join(){
        const int build=recipe(type,spare);
        if(!build)return false;
        type=build; wears=rack[type].uses; spare=left=0; return true;
    }
    bool spend(){
        if(!type || --wears>0)return false;
        type=Hands; wears=0;
        swap(); return true;
    }
};
struct Swing {
    int at=-1000, wind=0, stop=0, duration=0, tool=Hands, link=0;
    int last=-1000, buffered=-1;
    bool heavy=false, done=false, landed=false, queueHeavy=false;
    bool moving(int tick) const {return tick-at<duration;}
    bool impact(int tick) const {return !done && tick-at>=wind && moving(tick);}
    bool finisher() const {return link==2;}
    int phase(int tick) const {
        const int age=tick-at;
        if(age<0 || !moving(tick))return -1;
        if(age<wind)return (7*age)/wind;
        return 7+7*(std::max)(0,age-wind-stop)/(duration-wind-stop);
    }
    void cancel() { *this=Swing{}; }
    bool press(int now,int item,bool input,bool power){
        if(moving(now)){
            if(input && now-at>=duration-5 && buffered<0){buffered=now;queueHeavy=power;}
            return false;
        }
        if(!input && (buffered<0 || now-buffered>5))return false;
        if(buffered>=0 && now-buffered<=5)power=queueHeavy;
        buffered=-1;
        const auto& s=rack[item];
        link=(landed && tool==item && now<=at+duration+8)?(link+1)%3:0;
        heavy=power || finisher(); tool=item; at=now;
        wind=s.wind+(power?5:finisher()?2:0);
        duration=wind+s.recovery+(heavy?4:0);
        done=landed=false; stop=0;
        return true;
    }
    void resolve(int tick,int count){
        done=true; landed=count>0;
        if(!landed){link=0; return;}
        last=tick;
        // Keep the impact pose only. The world, controls and countdown stay live.
        stop=heavy || tool==Maul?3:count>1 || tool==Bat?2:1;
        duration+=stop;
    }
    int power() const {return rack[tool].force+(heavy?1:0)+(finisher()?1:0);}
    int limit() const {return rack[tool].targets+(heavy && tool!=Brick?1:0);}
    bool covers(float x,float z) const {
        const auto& s=rack[tool];
        const float width=s.halfWidth+(heavy && tool!=Brick?.12f:0.f);
        return z>.12f && std::fabs(x-.04f)<=width && x*x+z*z<=s.reach*s.reach;
    }
};
struct Call {
    int end=0, progress=0, wave=0, next=0;
    enum State { Waiting, Open, Rescued, Missed } status=Waiting;
    void begin(int t,int seconds){
        status=Open; end=t+seconds*fps; progress=wave=0; next=t+fps;
    }
    // Call once per control. Returning to the doorway salvages partial progress.
    bool update(int t,bool present,bool threat){
        if(status!=Open)return false;
        if(t>=end){status=Missed;return true;}
        if(!present || threat)progress=(std::max)(0,progress-1);
        else if(wave>=2 && ++progress>=3*fps){status=Rescued;return true;}
        return false;
    }
};
inline int suppliesAt(int site) {
    constexpr int box[]={Plank,Brick,Plank,Lid};
    return site>=0 && site<4?box[site]:Hands;
}
struct RunSheet {
    bool campaign=false;
    Call door[2];
    int cleared=0, points=0, streak=0, best=0, comboUntil=-1;
    int supplies=0, finalWave=0, finalDown=0, finalSaved=0;
    void start(bool story){
        campaign=story;
        if(story) { door[0].begin(0,75); door[1].begin(0,300); }
    }
    void tally(int now,int count,int down,bool finish) {
        if(!count)return;
        streak=(now>comboUntil?0:streak)+count;
        best=(std::max)(best,streak);
        comboUntil=now+fps*3;
        points+=(count*25+down*75+(finish?100:0))*(1+(std::min)(3,(streak-1)/4));
    }
    bool stock(int site) const {return site>=0 && site<4 && !(supplies&(1<<site));}
    int crates(int site){
        if(!stock(site))return Hands;
        supplies|=1<<site; return suppliesAt(site);
    }
    int finaleCount() const {return 3-cleared;}
    int grade() const {
        if(cleared==2 && finalSaved>=1)return 3;
        return cleared;
    }
};
} }
