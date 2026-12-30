// Link city_focus.cpp and city_odd.cpp. External actions below stand in for the player's inputs.
// The miniature pavement only integrates Move. It does not cast the parts or choose the lines.
#define _SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING
#include "city_focus.h"
#include "city_world.h"
#include "city_people.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <codecvt>
#include <locale>
using namespace trmod;
using namespace focus;
namespace {
const char* phases[]={"start","gather","talk","turn","disperse","after"};
bool ground(int,Point p) {return p.z>=0 && p.z<23 && p.x>-18 && p.x<18;}
bool wall(const float a[3],const float b[3]) {return a[0]>16*434 && b[0]<16*434;}
float d(Point a,Point b) {return std::hypot(a.x-b.x,a.z-b.z);}
void advance(Point& p,Point q,float by) {
    float l=d(p,q);if(l<.01f) return;
    float t=(std::min)(1.f,by/l);
    p.x+=(q.x-p.x)*t;p.z+=(q.z-p.z)*t;
}
std::string utf(const wchar_t* s) {return std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>>().to_bytes(s);}
int letter(uint32_t id) {return int('A'+id+(id>=11?1:0));} // L is always Lara
void plan(const Crowd& c,const Frame& f) {
    std::printf("%2ds %-8s  *%d,%d L%d,%d |",int(f.now),phases[c.phase],int(std::round(c.event.p.x)),int(std::round(c.event.p.z)),
        int(std::round(f.her.x)),int(std::round(f.her.z)));
    for(int k=0;k<f.count;++k) {
        auto p=f.people[k];int i=c.index(p.id);
        std::printf(" %c%d,%d%s",letter(uint32_t(k)),int(std::round(p.p.x)),int(std::round(p.p.z)),i<0 || c.m[i].gone?"-":"");
    }
    std::puts("");
}
void scene(int number,const char* key,int duration) {
    std::printf("\n== %d %s\n",number,key);
    Stage stage;Frame f;Person people[14]; minds::World town_;town_.wall=wall;
    f.world=&town_;f.ground=ground;f.people=people;f.eye={0,-6};
    f.phone=[](int,Point& at){at={-12,11};return 5;};
    f.ring=[](uint32_t){std::puts("  [the call gets through]");};
    f.learn=[](uint32_t,uint32_t id,uint32_t from,int twist,int answer){
        std::printf("    trace %c from %c%s%d\n",letter(id),from==none?'L':letter(from),answer?" Lara claim ":" twist ",answer?answer:twist);
    };
    auto add=[&](float x,float z,int age,int cou,int kind,int talk,bool saw)->Person& {
        int k=f.count++;Person& p=people[k];p.slot=k;p.id=uint32_t(k);p.p={x,z};p.age=age;p.courage=cou;p.warmth=kind;p.talk=talk;
        p.dz=saw?-1.f:1.f;p.worry=48;return p;
    };
    auto pair=[&](int j,int k){people[j].with=uint32_t(k);people[k].with=uint32_t(j);};
    Event e={key,{0,0},32};
    switch(number) {
    case 3: case 12:
        add(-3.5f,4,41,84,88,47,true).trained=number==3;
        add(1,3,40,57,65,63,true).trade="docker";
        add(2,5,27,46,50,36,false);
        add(3,6,31,35,37,89,false);
        add(-3,6,40,51,45,61,true).woman=true;
        add(-4,6,9,25,70,40,true);pair(4,5);
        add(5,4,65,44,48,67,true);
        add(-3,8,18,38,55,62,true);
        add(-16,10,32,28,40,15,true).hurry=true;
        add(11,17,47,30,55,11,true).hurry=true;
        add(17,6,38,23,57,42,false);
        if(number==3) {people[4].p={-1,2};people[5].p={-1,.8f};f.submerged=true;e.facts=odd::Ran;}
        else {f.high=true;e.y=6;e.facts=odd::Pipe|odd::High;}
        break;
    case 7:
        add(-4,3,19,31,56,51,true).admire=87;
        add(-5,3,19,66,60,84,true);pair(0,1);e.subject=0;break;
    case 8:
        f.gun=true;f.killing=true;f.her={-11,0};e.subject=99;
        stage.report=31;stage.fired(0);
        add(0,12,37,77,81,40,true).trained=true;
        add(-2,6,45,29,60,35,true).worry=85;
        add(-4,6,36,55,64,60,true);add(-5,6,8,12,31,54,true);pair(2,3);
        add(5,5,38,60,34,42,true);add(6,6,24,73,46,76,true);
        add(6,8,31,38,34,74,false);add(8,7,21,39,41,55,false);
        add(-2,4,26,19,20,31,true);
        break;
    case 9:
        add(0,1,36,39,40,40,true).woman=true;e.subject=0;e.p={0,1};f.her={-6,1};
        add(4,3,60,42,89,34,true);
        add(7,4,34,46,30,30,true).hurry=true;break;
    case 10:
        add(-5,1,43,47,48,55,true);e.owner=0;
        add(3,2,38,25,42,64,true);break;
    }

    Crowd& c=*stage.open(e,f);
    int printed=0;
    double asked=-1;
    bool replied=false;
    for(int step=0;step<=duration*5;++step) {
        f.now=step*.2;
        if(number==3 && step==60) {add(2,6,40,53,43,62,false);std::puts("  [a newcomer at the rail]");}
        if(number==3 && step==120) {f.her={-8,1};f.submerged=false;std::puts("  [she climbs out further down]");}
        if(number==8 && step==115) {c.tended=true;c.turn(f.now);std::puts("  [paramedics take over]");}
        if(number==12 && step==70) {c.slipped=true;c.turn(f.now);c.pause=f.now+2;std::puts("  [a hand slips]");}
        if(number==12 && step==80) {add(-2,11,41,78,66,70,true).police=true;std::puts("  [constable arrives]");}
        if(number==12 && step==110) {f.high=false;std::puts("  [over the ridge]");}
        if(number==10 && replied && !c.out && f.now-asked>=5) {c.out=true;c.turn(f.now);std::puts("  [she gets off the car]");}
        stage.step(f);
        for(;printed<c.n;++printed) {
            auto& m=c.m[printed];auto& p=m.human;
            std::printf("  %c %s %d%s%s%s\n",letter(p.id),name(m.role),p.age,p.trained?" trained":"",m.saw?" saw":"",m.later?" late":"");
        }
        if(step%10==0) plan(c,f);
        if(!c.type) break;
        auto& v=c.voice;
        if(v.line && !v.shown) {
            auto& a=c.m[v.speaker];
            std::printf("%4.1f %c %s -> %c | %s || %s\n    because %s %s > %s > %s > %s\n",f.now,
               letter(a.human.id),name(a.role),v.to==-2?'L':v.to<0?'*':letter(c.m[v.to].human.id),
               utf(v.line->en).c_str(),utf(v.line->ko).c_str(),a.saw?"saw":a.told?"told":"present",key,c.type->raises,v.cause,v.line->key);
            v.shown=true;
        }
        if(number==10 && c.waiting && replied && c.out) {
            std::puts(utf(L"  L | Looking for somebody. || \ub204\uad74 \ucc3e\uace0 \uc788\uc5c8\uc5b4\uc694.").c_str());
            std::puts("    because player chose looking after why_did_you");
            stage.settle(c.m[c.lead].human.id,key,"looking");
        }
        if(c.waiting && asked<0) {asked=f.now;std::printf("  [panel stub %s]\n",c.purpose());}
        if(c.waiting && f.now-asked>=1 && !replied) {
            const char* answer=number==3?"hot":number==10?"sorry":"fine";
            const wchar_t* row=number==3?L"I'm fine. I was hot. || \uad1c\ucc2e\uc544\uc694. \ub354\uc6cc\uc11c\uc694.":
                number==10?L"Sorry. || \uc8c4\uc1a1\ud574\uc694.":L"Yes. [signs] || \ub124. [\uc0ac\uc778\ud55c\ub2e4]";
            std::printf("  L | %s\n    because player chose %s after %s\n",utf(row).c_str(),answer,c.purpose());
            stage.settle(c.m[c.lead].human.id,key,answer); replied=true;
        }
        for(int j=0;j<f.count;++j) {
            Person& p=people[j];minds::Move m;
            if(!stage.move(p.id,m) || m.act!=city::ActWalk) continue;
            float x=0,z=0;Point dest;
            if(minds::at_slot(m.at)) dest=people[minds::at_number(m.at)].p;
            else if(minds::at_place(m.at)) dest={-12,11};
            else {
                if(!stage.point(m.at&~minds::kOffAt,x,z)) continue;
                dest={x/434,z/434};
                if(m.at&minds::kOffAt) {
                    float l=(std::max)(d(p.p,dest),.1f);
                    if(l>=m.off) continue;
                    dest={dest.x+m.off*(p.p.x-dest.x)/l,dest.z+m.off*(p.p.z-dest.z)/l};
                }
            }
            advance(p.p,dest,m.pace/5);
        }
        if(number==8 || (number==3 && step>=3) || (number==12 && c.phase==Disperse)) for(int k=0;k<c.n;++k) if(c.m[k].role==Child && c.m[k].pair>=0) {
            auto mate=people[c.m[c.m[k].pair].human.id].p;
            advance(people[c.m[k].human.id].p,{mate.x-.75f,mate.z},.75f);
        }
    }
}
}
int main() {
    std::puts("Pavement plan in metres, x east and z north, rounded. * incident, L Lara, - passing or gone.\n"
              "The street is live. The panel, phone, kerb and player inputs are stand-ins. No recorded sound.");
    scene(3,"into_the_water",49);scene(7,"famous_face",26);scene(8,"man_down",29);
    scene(9,"in_tears",33);scene(10,"stands_on_it",23);scene(12,"up_a_front",34);
}
