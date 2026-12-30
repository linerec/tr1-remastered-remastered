// Offline, link as city_mind_test with /DFOCUSROOM_TIME. Argument: town folder, optional seed.
// An incident is supplied. The diary, the company, the pavement and the responses are the town's.
#define _SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING
#include "city_data.h"
#include "city_mind_in.h"
#include "city_focus.h"
#include "city_world.h"
#include "city_traffic.h"
#include "year_air.h"
#include <chrono>
#include <cstdio>
#include <codecvt>
#include <locale>
#include <random>
using namespace trmod;
using namespace focus;
namespace {
constexpr float M=traffic::kMetre;
traffic::Net net;
city::File file;
citizens::Citizens book;
walkers::Walkers folk;
walkers::Scene day;
traffic::Traffic cars;
minds::Now n;
std::mt19937 dice;
const char* kinds[]={"home","shop","office","pub","cafe","works","school","church","station","hall","bench",
    "bus stop","stall","quay","monument","phone","post","news","brink","grass"};
std::string utf(const wchar_t* s) {return std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>>().to_bytes(s);}
double elapsed=0,total=0,peak=0,combined=0,most=0;
odd::Watch player;
unsigned decisions=0;
int samples=0;
void step() {
    elapsed=0;
    minds::step(n);
    // Charge a Lara observation and a movement request for every local walker
    // every frame, even when the walker would not ask for a fresh decision.
    auto before=std::chrono::steady_clock::now();
    odd::Sample b;b.time=n.seconds;b.x=n.x/M;b.z=n.z/M;b.gun=n.armed?1:0;
    b.water=street().submerged?1:0;b.riding=n.riding;b.climbing=street().high;
    decisions+=player.read(b).n;
    auto& s=town();
    for(int j=0;j<s.now.count;++j) {
        minds::Move m;if(s.move(s.now.people[j].id,m)) ++decisions;
    }
    double ms=elapsed+std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-before).count();
    combined+=ms;most=(std::max)(most,ms);
    folk.step(day,cars);
    ++samples;total+=elapsed;peak=(std::max)(peak,elapsed);
    n.seconds+=1./30;
}
float range(float x,float z,float u,float v) {return std::hypot(x-u,z-v)/M;}
void her(float x,float z) {
    day.x=day.px=n.x=n.ex=x;
    day.z=day.pz=n.z=z;
    n.ez=z-5*M;n.y=net.height(x,z);
}
uint32_t still=none;
bool draw(int number,const char* key) {
    auto is=[&](const char* s){return !std::strcmp(key,s);};
    bool harbour=is("into_the_water"), wet=is("dripping"), fan=is("famous_face"), child=is("child_alone");
    bool sit=is("stands_on_it"), injured=is("collapsed"), cry=is("in_tears");
    bool shoot=is("gun_out");
    bool human=child || injured || cry || is("behaves_oddly") || is("dropped_things") || is("quarrel");
    std::vector<uint32_t> sites;
    for(uint32_t i=0;i<net.places.n;++i) {
        auto k=net.places[i].kind;
        if((harbour || wet)?k==traffic::Quay:sit?k==traffic::Bench:
           (k!=traffic::Home && k!=traffic::Grass && k!=traffic::Brink)) sites.push_back(i);
    }
    if(sites.empty()) return false;
    for(int attempt=0;attempt<120;++attempt) {
        uint32_t place=sites[dice()%sites.size()];
        auto& base=net.places[place];
        int days=int(dice()%260),doy=citizens::day_of_year(days),minute=8*60+int(dice()%720);
        day={};n={};street()={};still=none;player={};
        day.plan=book.plan(days);day.day=(days+5)%7;day.hour=float(minute)/60;
        auto sky=year::air(doy,day.hour);
        day.rain=n.rain=sky.rain;n.fog=sky.fog;n.snow=sky.snow;
        auto sun=year::sun_hours(doy);n.dark=float(day.hour<sun.rise || day.hour>sun.set);
        day.minute=n.minute=days*1440.+minute;
        her(base.x,base.z);
        walkers::Settings settings;settings.most=240;settings.reach=70*M;settings.seed=dice();
        folk.think_with({});
        if(!folk.start(net,settings,&book)) return false;
        minds::forget();minds::in::act_open();
        for(int j=0;j<10;++j) folk.step(day,cars);
        std::vector<int> out;
        for(int i=0;i<folk.size();++i) {
            auto& a=folk[i];if(a.doing==walkers::Away || a.doing==walkers::Board || a.doing==walkers::Lie) continue;
            if(range(a.now.x,a.now.z,n.x,n.z)<(fan?65:25)) out.push_back(i);
        }
        if(out.size()<3) continue;
        std::shuffle(out.begin(),out.end(),dice);
        int slot=-1;
        for(int i:out) {
            auto& a=folk[i];int age=book.age(a.id);
            if(child?(age>=11 || a.with>=0):age<18) continue;
            if((cry || shoot || injured) && a.with>=0) continue;
            if(fan && (minds::bond(a.id).admiration<75 || minds::in::person(a.id).cou<45)) continue;
            if((harbour || sit || wet) && range(a.now.x,a.now.z,n.x,n.z)>12) continue;
            int near=0;
            for(int j:out) if(j!=i && range(a.now.x,a.now.z,folk[j].now.x,folk[j].now.z)<11 &&
                net.sees(a.now.x,a.now.z,folk[j].now.x,folk[j].now.z)) ++near;
            if(near<(fan?0:2)) continue;
            slot=i;break;
        }
        if(slot<0) continue;
        auto& at=folk[slot];auto id=at.id;
        float x=at.now.x,z=at.now.z;
        if(!(harbour || sit)) {
            float dx=std::sin(at.now.yaw),dz=std::cos(at.now.yaw);
            float d=shoot?11.f:human?4.f:2.5f;
            if(!net.sees(x,z,x+d*M*dx,z+d*M*dz)) continue;
            her(x+d*M*dx,z+d*M*dz);
        }
        day.person=true;
        folk.think_with({minds::move,minds::where_is,minds::called,minds::altered,minds::shunned,minds::duty});
        for(int j=0;j<12;++j) step();
        if(folk[slot].id!=id || folk[slot].doing==walkers::Away) continue;
        auto& stage=town();stage={};
        street().can=[](int i,float u,float v){return folk.can_stand(i,u,v,day);};
        street().high=is("up_a_front");street().submerged=harbour;street().killing=shoot;
        n.armed=shoot;
        Frame f;f.her={n.x/M,n.z/M};f.now=n.seconds;f.day=days;f.killing=shoot;
        Event e={key,f.her};e.y=n.y/M;
        if(human) {e.subject=id;e.p={at.now.x/M,at.now.z/M};e.y=at.now.y/M;}
        if(fan) e.subject=id;
        if(harbour) e.facts=odd::Ran;
        if(wet) e.facts=odd::Wet;
        if(is("up_a_front")) {e.facts=odd::High|odd::Pipe;e.y+=6;}
        if(is("crash")) {e.facts=odd::NearMissed;e.subject=id;e.p={at.now.x/M,at.now.z/M};e.y=at.now.y/M;n.riding=true;}
        auto c=stage.open(e,f);
        if(!c) continue;
        std::printf("\n%02d %s%s | day %d of 1997 %02d:%02d rain %.2f near %s #%u (%.1f,%.1f m) incident (%.1f,%.1f)\n",
            number,key,harbour?" + swims":shoot?" + shot_fired + man_down":"",doy+1,minute/60,minute%60,n.rain,
            kinds[base.kind],place,base.x/M,base.z/M,e.p.x,e.p.z);
        if(child) for(int j:out) {
            auto& p=folk[j];if(p.doing==walkers::Away || p.id==id) continue;
            std::printf("  nearby #%u age %u %.1fm %s\n",p.id,unsigned(book.age(p.id)),range(p.now.x,p.now.z,at.now.x,at.now.z),
                net.sees(p.now.x,p.now.z,at.now.x,at.now.z)?"visible":"hidden");
        }
        if(injured) still=id;
        int serial=c->number;
        int last=0;bool gone[capacity]={},asked=false,rang=false;
        for(int k=0;k<30*125;++k) {
            double t=k/30.;
            if(!c->type || c->number!=serial) break;
            if(shoot && k==120) {
                f.now=n.seconds;stage.open({"shot_fired",f.her},f);
                e={"man_down",{at.now.x/M,at.now.z/M},0,id};e.y=at.now.y/M;
                if(at.id!=id || at.doing==walkers::Away || !(c=stage.open(e,f))) return false;
                std::printf("  4s shot, adult #%u down at %.1f,%.1f\n",id,e.p.x,e.p.z);last=0;
                serial=c->number;still=id;
                std::fill_n(gone,capacity,false);
            }
            if(shoot && k==300) {n.armed=false;std::puts(" 10s gun away");}
            if(shoot && k==960) {c->tended=true;c->turn(n.seconds);std::puts(" 32s help arrives");}
            if(harbour && k==90) {f.now=n.seconds;stage.open({"swims",f.her},f);std::puts("  3s swimming");}
            if(harbour && k==600) {street().submerged=false;std::puts(" 20s out of the water");}
            if(street().high && k==510) {street().high=false;std::puts(" 17s over the ridge");}
            step();
            if(!c->type || c->number!=serial) {std::printf(" %.1fs over\n",t);break;}
            for(;last<c->n;++last) {
                auto& a=c->m[last];auto& p=a.human;
                std::printf(" %4.1f #%u %s (%d%s%s) %.1fm %s\n",t,p.id,name(a.role),p.age,p.trained?", trained":"",
                    p.with!=none?", company":"",std::hypot(p.p.x-c->event.p.x,p.p.z-c->event.p.z),a.saw?"saw":a.later?"late":"");
            }
            for(int j=0;j<c->n;++j) if(!gone[j] && c->m[j].gone) {
                gone[j]=true;std::printf(" %4.1f #%u leaves\n",t,c->m[j].human.id);
            }
            if(c->caller>=0 && !rang && k%300==0) {
                auto& b=c->m[c->caller];
                std::printf(" %4.1f #%u %.1fm from %s #%d%s\n",t,b.human.id,
                    std::hypot(b.human.p.x-b.goal.x,b.human.p.z-b.goal.z),kinds[net.places[b.place].kind],b.place,c->sent?" sent":"");
            }
            if(!rang && c->rang) {rang=true;std::printf(" %4.1f phone call made\n",t);}
            auto& v=c->voice;
            if(v.line && !v.shown) {
                auto& m=c->m[v.speaker];auto& p=m.human;
                std::printf(" %4.1f #%u %s -> %s | %s || %s\n    because %s %s > %s > %s > %s\n",t,p.id,name(m.role),
                    v.to==-2?"Lara":v.to<0?"*":("#"+std::to_string(c->m[v.to].human.id)).c_str(),
                    utf(v.line->en).c_str(),utf(v.line->ko).c_str(),m.saw?"saw":m.told?"told":"present",
                    c->type->name,c->type->raises,v.cause,v.line->key);
                v.shown=true;
            }
            if(c->waiting && !asked) {
                std::printf("    [Lara silent, panel stub %s]\n",c->purpose());asked=true;
            }
        }
        return true;
    }
    return false;
}
}
void focus_elapsed(double ms) {elapsed+=ms;}
int wmain(int argc,wchar_t** argv) {
    if(argc<2) return 2;
#ifndef FOCUSROOM_TIME
    std::fprintf(stderr,"Compile this tool and city_mind_act.cpp with FOCUSROOM_TIME.\n");
    return 2;
#endif
    unsigned seed=argc>2?unsigned(std::wcstoul(argv[2],nullptr,10)):19970423;
    dice.seed(seed);
    std::wstring dir=argv[1];std::string why;
    if(!book.load((dir+L"\\citizens.dat").c_str()) || !file.load((dir+L"\\city.trc").c_str(),why) ||
       !net.bind(file,why)) {std::fprintf(stderr,"%s\n",why.c_str());return 2;}
    folk.diverted=[](const walkers::Walker& a){return a.id==still;};
    minds::World w;w.book=w.told=&book;w.net=&net;w.folk=&folk;
    w.wall=[](const float a[3],const float b[3]){return !net.sees(a[0],a[2],b[0],b[2]);};
    if(!minds::open(dir.c_str(),w) || !minds::in::g.person) return 2;
    std::printf("Seed %u | %d citizens | %u places | town clock held at the drawn minute\n",seed,book.citizens(),net.places.n);
    std::puts("Shuffled event families. Random populated sites and diary hours. Water at quays, standing on benches.\n"
              "The incident and player actions are inputs. Minds and walkers run at 30 Hz. No panel, cars or renderer.");
    std::vector<const char*> keys;
    for(auto& e:world::kEvents) if(std::strcmp(e.name,"swims") && std::strcmp(e.name,"shot_fired") && std::strcmp(e.name,"man_down"))
        keys.push_back(e.name);
    std::shuffle(keys.begin(),keys.end(),dice);
    int count=0;
    for(auto key:keys) if(!draw(count+1,key)) std::fprintf(stderr,"No draw for %s\n",key);else ++count;
    std::printf("\n%d incidents, %d controls, street_step mean %.6f ms, max %.6f ms\n",count,samples,total/samples,peak);
    std::printf("Including Lara sample and move requests (%u decisions), mean %.6f ms/control, max %.6f ms\n",
        decisions,combined/samples,most);
    minds::close();
    return count==20?0:1;
}
