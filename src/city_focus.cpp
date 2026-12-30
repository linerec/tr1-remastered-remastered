#include "city_focus.h"
#include "city_world.h"
#include "city_people.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cwchar>
#include <iterator>

namespace trmod { namespace focus {
using namespace minds;
using namespace city;
namespace {
float dist(Point a,Point b) { float x=a.x-b.x,z=a.z-b.z; return std::sqrt(x*x+z*z); }
bool eq(const char* a,const char* b) { return !std::strcmp(a,b); }
bool clear(const Frame& f,Point p,float y,Point q,float height) {
    if (!f.world || !f.world->wall) return true;
    float a[]={434*p.x,434*y+640,434*p.z}, b[]={434*q.x,434*height+480,434*q.z};
    return !f.world->wall(a,b);
}
bool safe(Point a,Point b,Point gun) {
    float x=b.x-a.x,z=b.z-a.z;
    float t=std::clamp(((gun.x-a.x)*x+(gun.z-a.z)*z)/(.001f+x*x+z*z),0.f,1.f);
    return dist({a.x+t*x,a.z+t*z},gun)>6;
}
const Person* who(const Frame& f,uint32_t id) {
    if (id!=none) for (int i=0;i<f.count;++i) if (f.people[i].id==id) return f.people+i;
    return nullptr;
}
bool aid(Role r) { return r==Helper || r==Second || r==Kin; }
bool runs(Role r) { return r==Fleer || r==Shepherd || r==Child; }
}
const char* name(Role r) {
    static const char* names[]={"passer","helper","second","caller","teller","asker","guesser","watcher",
        "scold","shepherd","frozen","fleer","kin","owner","child","subject","friend","fan"};
    return names[r];
}
int Crowd::find(Role r,int except) const {
    for(int i=0;i<n;++i) if(i!=except && !m[i].gone && m[i].role==r) return i;
    return -1;
}
int Crowd::index(uint32_t id) const {
    for(int i=0;i<n;++i) if(m[i].human.id==id) return i;
    return -1;
}
bool Crowd::is(const char* key) const { return type && eq(type->name,key); }
const char* Crowd::purpose() const {
    if(is("famous_face")) return "autograph";
    if(is("stands_on_it") && out) return "why_did_you";
    if(is("stands_on_it")) return event.owner!=none && find(Owner)>=0 ? "that_is_mine":"come_down";
    if(is("up_a_front")) return "come_down";
    return "are_you_ok";
}
void Crowd::turn(double now) {
    changed=now; phase=Turn; voice={}; pause=now+.85;
    for(int i=0;i<n;++i) if(!runs(m[i].role) && m[i].role!=Caller) m[i].set=false;
}
void Crowd::part(double now) {
    if(phase>=Disperse) return;
    phase=Disperse; changed=now;
    int pair=0;
    for(int i=0;i<n;++i) if(m[i].pair>=0 && i<m[i].pair)
        m[i].start=m[m[i].pair].start=now+1+pair++*1.2;
    for(int i=0;i<n;++i) {
        Member& a=m[i];
        if(a.gone || a.pair>=0 || (a.role==Subject && a.human.age<18)) continue;
        int j=-1; float best=8;
        for(int k=i+1;k<n;++k) if(!m[k].gone && m[k].pair<0 && !(m[k].role==Subject && m[k].human.age<18)) {
            float d=dist(a.human.p,m[k].human.p);
            if(m[k].human.id==a.human.with) d=-1;
            if(d<best) {best=d;j=k;}
        }
        a.pair=j; a.start=now+1+pair++*1.2;
        if(j>=0) {m[j].start=a.start; m[j].pair=i;}
    }
}
Street& street() { static Street view; return view; }
Stage& town() { static Stage s; return s; }
Crowd* Stage::about(const char* key) {
    for(auto& c:groups) if(c.is(key)) return &c;
    return nullptr;
}
bool Stage::active() const { for(auto& c:groups) if(c.type) return true; return false; }
Crowd* Stage::member(uint32_t id,int& i) {
    for(auto& c:groups) if(c.type && (i=c.index(id))>=0 && !c.m[i].gone) return &c;
    return nullptr;
}
void Stage::fired(double t) {
    shot=t;
    for(auto& c:groups) if(c.type && c.phase<Disperse) {
        if(c.down || c.is("shot_fired")) { ++c.shots; c.quiet=false; c.turn(t); }
        else { c.part(t); for(int i=0;i<c.n;++i) c.m[i].gone=true; }
    }
}
Crowd* Stage::open(const Event& e,const Frame& f) {
    auto type=world::event(e.key);
    bool down=eq(e.key,"man_down"), bang=eq(e.key,"shot_fired");
    if(!type || dist(e.p,f.her)>52 || f.busy && eq(e.key,"famous_face")) return nullptr;
    if(eq(e.key,"crash") && (e.facts&odd::CrashHit)) {
        if(e.subject==none) return nullptr;
        Event fallen=e;fallen.key="man_down";return open(fallen,f);
    }
    if(down) {
        auto v=who(f,e.subject);
        if(!f.killing || (v && v->age<18)) return nullptr;
        bad_day=f.day;
    }
    if(eq(e.key,"famous_face") && (f.day==bad_day || f.gun || active())) return nullptr;
    if(bang) {report=e.deed; fired(f.now);}
    if(eq(e.key,"gun_out") && (about("shot_fired") || about("man_down"))) return nullptr;
    Crowd* best=nullptr;
    for(auto& c:groups) {
        if(!c.type) {best=&c;continue;}
        float d=dist(c.event.p,e.p);
        if(bang && c.down && d<40) {c.report=e.deed; return &c;}
        if(c.is("into_the_water") && (eq(e.key,"swims") || eq(e.key,"dripping"))) return &c;
        if(c.is("crash") && eq(e.key,"crash") && d<30 && c.event.facts!=e.facts) {
            if(e.facts&odd::WildDriving) {c.type=nullptr;best=&c;continue;}
            if(c.event.facts&odd::WildDriving) return &c;
        }
        if(c.is(e.key) && c.event.subject==e.subject && d<30 && c.phase<Disperse) {
            if(c.event.glance && !e.glance) {best=&c;continue;}
            if(e.deed) c.event.deed=e.deed;
            if(e.y) c.event.y=e.y;
            if(e.owner!=none) c.event.owner=e.owner;
            c.event.facts|=e.facts;
            return &c;
        }
        if((down && d<40 && (c.is("shot_fired") || c.is("gun_out") || c.is("crash"))) ||
            (bang && c.is("gun_out")) || (eq(e.key,"good_turn") && c.event.subject==e.subject && e.subject!=none)) {
            if(eq(e.key,"good_turn")) {c.tended=true;c.turn(f.now);return &c;}
            c.type=nullptr;best=&c;
        }
        if(!best && (c.phase>=Disperse || c.event.glance)) best=&c;
    }
    if(!best && (down || bang)) for(auto& c:groups) if(!c.down && (!best || c.began<best->began)) best=&c;
    if(!best) return nullptr;
    if(down || bang || eq(e.key,"gun_out")) for(auto& c:groups)
        if(c.type && !c.danger && dist(c.event.p,e.p)<32) c.type=nullptr;
    Crowd& c=*best;
    c=Crowd(); c.number=++serial; c.event=e; c.type=type; c.down=down;
    c.danger=down || bang || c.is("gun_out") || c.is("burning") || c.is("crash");
    c.began=c.changed=c.last=f.now;
    c.shots=f.now-shot<6?1:0;
    if(c.shots) c.report=report;
    return &c;
}
namespace {
int limit(const Crowd& c,Role r) {
    for(int j=0;j<c.type->count;++j) {
        auto& b=world::kRoles[c.type->first+j];
        if(eq(name(r),b.name)) return b.most;
    }
    return 0;
}
int add(Crowd& c,const Person& p,Role r,bool saw,double now) {
    if(c.n==capacity) return -1;
    int i=c.n++;
    Member& a=c.m[i]; a.human=p; a.role=r; a.saw=saw;
    a.later=now-c.began>3; a.start=now;
    return i;
}
bool car(const Crowd& c,unsigned facts) {return (c.is("crash") || c.down) && (c.event.facts&facts)!=0;}
bool medical(const Crowd& c) { return c.down || c.is("collapsed"); }
void deal(Stage& s,Crowd& c,const Frame& f) {
    bool first=f.now-c.began<2 && !c.n;
    if(c.event.glance && !first) return;
    if(c.n==capacity) return;
    if(c.is("famous_face")) {
        if(!first) return;
        auto p=who(f,c.event.subject);
        if(!p || !clear(f,p->p,p->y,f.her,f.y) || p->age<18 || p->admire<75 || p->hurry || !p->available) return;
        auto q=who(f,p->with);
        if(q && q->age>=18 && q->available && dist(p->p,q->p)<4 && clear(f,q->p,q->y,f.her,f.y))
            add(c,*q,Friend,true,f.now);
        if(p->courage+(c.n?22:0)>=45) c.lead=add(c,*p,Fan,true,f.now);
        else {c.n=0;c.event.glance=true;add(c,*p,Passer,true,f.now);}
        return;
    }
    struct Choice {const Person* p; float d; bool saw,kin,escort; float score;};
    Choice pool[64];int count=0;
    const bool nearCar=car(c,odd::NearMissed), speeding=car(c,odd::WildDriving);
    const bool water=c.is("into_the_water"), front=c.is("up_a_front"), harm=medical(c);
    const bool private_=c.is("in_tears") || c.is("child_alone") || c.is("dropped_things") || c.is("behaves_oddly");
    for(int k=0;k<f.count && count<64;++k) {
        const Person& p=f.people[k];
        int ix;
        if((!p.available && p.id!=c.event.subject) || c.index(p.id)>=0 || s.member(p.id,ix)) continue;
        if(p.id==c.event.subject) {
            if(!harm && (!c.danger || (nearCar && p.age>=18)) && !c.event.glance) add(c,p,Subject,true,f.now);
            continue;
        }
        float d=dist(p.p,c.event.p);
        if(d>(c.event.glance?6:c.is("child_alone")?20:private_?13:speeding?13:c.danger?34:water || front?28:18)) continue;
        // From a high quay the water below is hidden, the place she jumped from is not.
        bool sees=clear(f,p.p,p.y,c.event.p,c.event.y) || (c.event.leapt && clear(f,p.p,p.y,c.event.rim,c.event.rim_y));
        if(!sees && !(c.shots && d<23)) continue;
        bool saw=first && sees && (d<2 || (c.event.p.x-p.p.x)*p.dx+(c.event.p.z-p.p.z)*p.dz>-.12f*d);
        bool kin=harm && f.kin && f.kin(p.id,c.event.subject);
        auto other=who(f,p.with);
        bool escort=other && other->age<18 && p.age>=18;
        float score=p.courage+.45f*p.warmth-2*d+(p.trained?110.f:0)+(kin?200.f:0);
        if(harm && d<=15 && (p.trained || p.courage>=67)) score+=80;
        if(harm && (eq(p.trade,"nurse") || eq(p.trade,"doctor"))) score+=260; // FEEL
        if(private_) score=p.warmth+.15f*p.courage-6*d;
        if(c.is("child_alone")) score+=(p.police?100.f:0)+(p.parent?50.f:0)+(p.warmth>=60?30.f:0);
        if(nearCar) score=p.warmth+.3f*p.courage-7*d;
        pool[count++]={&p,d,saw,kin,escort,score};
    }
    std::sort(pool,pool+count,[](const Choice& a,const Choice& b){return a.score>b.score;});
    if(c.event.glance) {
        for(int j=0;j<count;++j) if(pool[j].saw) {add(c,*pool[j].p,Passer,true,f.now);break;}
        return;
    }
    int seats=speeding?2:c.is("crash")?8:capacity;
    if(private_) {
        seats=c.is("behaves_oddly")?4:2;
        for(int i=0;i<c.n && seats<capacity;++i) if(c.m[i].gone || (c.is("child_alone") && c.m[i].role==Asker)) ++seats;
    }
    for(int j=0;j<count && c.n<seats;++j) {
        const auto& b=pool[j];const Person& p=*b.p;
        if(p.age<18 || (b.escort && !c.is("child_alone"))) continue;
        if(b.kin) {add(c,p,Kin,b.saw,f.now);continue;}
        if(c.event.owner==p.id) {c.lead=add(c,p,Owner,b.saw,f.now);continue;}
        if(nearCar && c.event.subject!=none && c.find(Helper)<0 && b.d<=8 && !p.hurry) {
            add(c,p,Helper,b.saw,f.now);continue;
        }
        if(!harm && !water && !private_ && !c.is("hard_fall") && !front) continue;
        if(c.find(Helper)>=0) continue;
        if(front && c.find(Scold)>=0) {
            auto& other=c.m[c.find(Scold)];
            if(!p.police || other.human.police) continue;
            other.role=Watcher;
        }
        if(front && !p.police) continue;
        if(private_) {
            if(!c.is("child_alone") && !c.is("dropped_things") && (p.warmth<60 || p.hurry || p.with!=none)) continue;
            if(c.is("dropped_things") && p.hurry) continue;
        } else if(!(p.trained || p.courage>=(harm?67:water?61:41) || (c.is("hard_fall") && p.warmth>60))) continue;
        if(private_ && f.ground && b.d>2) {
            const Point centre=c.event.p;
            float angle=std::atan2(p.p.z-centre.z,p.p.x-centre.x);
            bool path=false;
            for(float shift : {0.f,.55f,-.55f}) {
                Point q={centre.x+1.55f*std::cos(angle+shift),centre.z+1.55f*std::sin(angle+shift)};
                if(f.ground(p.slot,q)) {path=true;break;}
            }
            if(!path && !c.is("child_alone")) continue;
        }
        int i=add(c,p,front?Scold:Helper,b.saw,f.now);
        if(!harm && c.event.subject==none) c.lead=i;
    }
    // At the school gate the only people within earshot may be other pupils.
    // One can ask, but must not lead the child away or take the adult's place.
    if(c.is("child_alone") && c.find(Helper)<0 && c.find(Asker)<0 && c.n<seats) {
        int nearest=-1;
        for(int j=0;j<count;++j) if(pool[j].p->age>=12 && pool[j].p->age<18 && pool[j].d<3 &&
            (nearest<0 || pool[j].d<pool[nearest].d)) nearest=j;
        if(nearest>=0) add(c,*pool[nearest].p,Asker,pool[nearest].saw,f.now);
    }
    if((c.danger || (water && f.under && f.now-c.began>=6)) && c.caller<0 && !c.rang && f.phone && !c.is("crash")) {
        for(int j=count-1;j>=0;--j) {
            const auto& b=pool[j];const Person& p=*b.p;
            if(c.index(p.id)>=0 || p.age<18 || b.escort || b.d>16 || c.n>=seats) continue;
            Point q;int place=f.phone(p.slot,q);
            if(place<0 || (f.gun && !safe(p.p,q,f.her))) continue;
            c.caller=add(c,p,Caller,b.saw,f.now);
            auto& a=c.m[c.caller];a.place=place;a.goal=q;a.set=true;
            break;
        }
    }
    for(int j=0;j<count && c.n<seats;++j) {
        const auto& b=pool[j];const auto& p=*b.p;
        if(!b.escort || c.index(p.id)>=0 || private_ || !(c.danger || front || water)) continue;
        auto kid=who(f,p.with);
        int k_;
        if(c.n+2>seats || !kid || s.member(kid->id,k_) || c.index(kid->id)>=0 || dist(kid->p,p.p)>5) continue;
        int a=add(c,p,Shepherd,b.saw,f.now), k=add(c,*kid,Child,false,f.now);
        c.m[a].pair=k;c.m[k].pair=a;
    }
    for(int j=0;j<count && c.n<seats;++j) {
        const auto& b=pool[j];const auto& p=*b.p;
        if(c.index(p.id)>=0 || b.escort || (private_ && !c.is("behaves_oddly"))) continue;
        Role r=Passer;
        if(c.is("crash") && p.age>=18) {
            if(speeding && !b.saw) continue;
            if(c.find(Scold)<0 && (b.saw || p.police) && (speeding || !nearCar)) r=Scold;
            else if(b.saw && c.find(Teller)<0) r=Teller;
            else if(c.find(Asker)<0 && !speeding) r=Asker;
            else continue;
        } else if(c.danger) {
            if(p.age<18) r=Fleer;
            else if(p.worry>=68 && p.courage<45 && b.d>5 && c.find(Frozen)<0) r=Frozen;
            else r=Fleer;
        } else if(p.age<18 || p.hurry || (p.talk+p.worry<68 && b.d>6)) continue;
        else if(b.saw && c.find(Teller)<0 && limit(c,Teller)) r=Teller;
        else if(!b.saw && !first && c.find(Asker)>=0 && c.reply<0 && f.now-c.began>5 && limit(c,Asker)>1) r=Asker;
        else if(!b.saw && c.find(Asker)<0 && limit(c,Asker)) r=Asker;
        else if(!b.saw && p.talk>50 && c.find(Guesser)<0 && limit(c,Guesser)) r=Guesser;
        else if((p.age>55 || p.police || c.is("stands_on_it")) && c.find(Scold)<0 && limit(c,Scold)) r=Scold;
        else if(limit(c,Watcher) && b.d<14) r=Watcher;
        int already=0;
        for(int i=0;i<c.n;++i) if(c.m[i].role==r) ++already;
        if(!c.danger && (already>=limit(c,r) || (r==Passer && already))) continue;
        int i=add(c,p,r,b.saw,f.now);
        if(r==Asker && c.m[i].later && c.find(Asker,i)>=0) c.reply=i;
        if(c.lead<0 && c.event.subject==none && c.event.owner==none &&
           (c.is("stands_on_it") || c.is("down_beside") || c.is("dripping") || c.is("behaves_oddly")) &&
           (r==Scold || r==Watcher) && p.courage+p.warmth>102) c.lead=i;
    }
}

bool fit(const char* tags,const Member& a,const Crowd& c,const Frame& f) {
    const auto& p=a.human;
    while(*tags) {
        char w[40];int n=0;
        while(*tags && *tags!=' ' && n<39) w[n++]=*tags++;
        w[n]=0;while(*tags==' ') ++tags;
        const bool negative=w[0]=='!';
        if(negative) std::memmove(w,w+1,size_t(n));
        static const char* fact[]={"ran_in","fell_in","dived","rope","by_pipe","roof","high","near_ground",
            "clothed_winter","near_steps","near_ladder","by_car","wet","slipping","hers","his","she_fell",
            "he_fell","crash_hit","near_miss","wild_driving","on_pavement","again"};
        bool yes=false;
        for(size_t i=0;i<sizeof fact/sizeof *fact;++i) if(eq(w,fact[i])) yes=(c.event.facts&(1u<<i))!=0;
        if(eq(w,"saw")) yes=a.saw;
        if(eq(w,"told")) yes=a.told && !a.saw;
        if(eq(w,"one_shot")) yes=c.shots==1;
        if(eq(w,"many_shots")) yes=c.shots>1;
        if(eq(w,"rain")) yes=f.rain>.3f;
        if(eq(w,"dark")) yes=f.dark>.5f;
        if(eq(w,"woman")) yes=p.woman;
        if(eq(w,"man")) yes=!p.woman;
        if(eq(w,"worker")) yes=p.working;
        if(eq(w,"visitor")) yes=p.visitor;
        if(eq(w,"company")) yes=p.with!=none;
        if(eq(w,"hurry")) yes=p.hurry;
        if(eq(w,"war+")) yes=p.warmth>65;
        if(eq(w,"tal+")) yes=p.talk>65;
        if(eq(w,"young")) yes=p.age<26;
        if(eq(w,"she_is_up")) yes=c.out;
        if((w[0]=='a' || w[0]=='h') && (w[1]=='>' || w[1]=='<')) {
            int value=w[0]=='a'?p.age:f.hour;
            yes=w[1]=='>'?value>std::atoi(w+2):value<std::atoi(w+2);
        }
        if(eq(w,"wor+")) yes=p.worry>65;
        if(eq(w,"tal-")) yes=p.talk<35;
        if(eq(w,"hum+")) yes=p.humour>78 && !c.danger && !world::has(c.type->classes,"danger") && !world::has(c.type->classes,"harm");
        if(eq(w,p.trade)) yes=true;
        if(yes==negative) return false;
    }
    return true;
}
enum Beat { Ask, Tell, Check, Confirm, Guess, Doubt, Need, New, Relay, Warn, Urge, Answer, Reassure, Offer, Accept,
            Call, Order, Panic, Corner, Mistake, Correct, Whom, Command, Finish, Changed, Missing, More, ChildSays, AskHer, Attention, FollowUp };
bool did(const Crowd& c,Beat b) {return (c.done&(1ull<<b))!=0;}
// Only interchangeable openings. A response to "Are you all right?" doesn't answer
// "Have a tissue", even though the writer put both in the same group.
struct Greeting { const char* key; int choices[3]; };
constexpr Greeting questions[]={
    {"come are_you_ok ask",{0,3,5}},
    {"street man_down helper ask.how_is",{0,2,4}},
    {"street collapsed helper ask.how_is",{0,1,3}},
    {"street in_tears helper ask.how_is",{0,1,2}},
    {"street child_alone helper ask.who",{0,2,3}},
    {"street dropped_things helper offer.help",{0,1,2}},
    {"street any helper ask.how_is",{0,1,2}},
    {"street into_the_water helper ask.how_is",{0,3,4}},
};
void speak(Stage& stage,Crowd& c,const Frame& f) {
    auto& v=c.voice;
    double t=f.now,age=t-c.began;
    if(v.line && v.until<=t) v={};
    if(v.line || age<2 || t<c.pause || c.lines>=28 || f.busy || (f.riding && !c.is("crash") && !c.down) || c.event.glance || c.waiting) return;
    // Only an outstanding question, an observed change or a previous move can claim a turn.
    auto say=[&](Beat b,int i,int j,const char* key,const char* why,int variant=-1) {
        if(i<0 || i==j || did(c,b) || c.m[i].gone || (j>=0 && c.m[j].gone)) return false;
        auto& a=c.m[i];
        if(j==-2 && (dist(a.human.p,f.her)>(c.is("up_a_front")?16:3) ||
           !clear(f,a.human.p,a.human.y,f.her,f.y))) return false;
        if(j>=0 && (dist(a.human.p,c.m[j].human.p)> (c.danger?16:8) ||
            !clear(f,a.human.p,a.human.y,c.m[j].human.p,c.m[j].human.y))) return false;
        int n;auto list=world::lines(key,n);
        const world::Line* line=nullptr;
        int best=-1;
        Stage::Opening* history=nullptr;
        const int* choices=nullptr;
        static_assert(std::size(questions)<=std::extent_v<decltype(stage.greetings)>);
        for(size_t h=0;h<std::size(questions);++h) if(eq(key,questions[h].key)) {
            choices=questions[h].choices;
            history=stage.greetings+h;
            if(history->day!=f.day) *history={nullptr,nullptr,f.day};
            break;
        }
        for(int k=0;k<n;++k) {
            auto l=list+k;
            if(choices) {
                if(k!=choices[0] && k!=choices[1] && k!=choices[2]) continue;
                if(l==history->last || l==history->before) continue;
            } else if(variant>=0 && k!=variant) continue;
            if(!fit(l->cond,a,c,f)) continue;
            bool used=false;
            for(int h=0;h<c.lines;++h) if(!std::wcscmp(c.used[h]->en,l->en) || !std::wcscmp(c.used[h]->ko,l->ko)) used=true;
            if(used) continue;
            int score=int(std::strlen(l->cond))*32+int((a.human.id+17*k+c.number)%23);
            if(choices) {
                int prefer=eq(key,"come are_you_ok ask")?(c.is("dripping")?2:c.is("into_the_water")?1:0):0;
                if(k==choices[prefer]) score+=100;
            }
            if(score>best) {line=l;best=score;}
        }
        if(!line) return false;
        if(history) {history->before=history->last;history->last=line;}
        c.used[c.lines++]=line;c.done|=1ull<<b;
        v={line,i,j,t+1.3+.035*std::wcslen(line->en),false,why};
        c.pause=v.until+.14;c.last=t;
        if(b==Tell || b==Relay || b==Guess || b==Mistake || b==Correct) {
            int twist=b==Mistake || (b==Guess && c.is("into_the_water"))?2:0;
            if(twist) a.twist=twist;
        if(b==Guess && !twist) return true;
        uint32_t news=b==Mistake?c.report:c.event.deed;
            for(int k=0;k<c.n;++k) {
                auto& q=c.m[k];
                if(q.gone || q.saw || (k!=i && (dist(q.human.p,a.human.p)>8 ||
                   !clear(f,q.human.p,q.human.y,a.human.p,a.human.y)))) continue;
                if(!twist) q.told=true;
                if(twist && k!=i && q.role!=Guesser) continue;
                if(f.learn && news) f.learn(news,q.human.id,a.human.id,twist,0);
            }
        }
        return true;
    };
    int h=c.find(Helper),w=c.find(Watcher),a=c.find(Asker),g=c.find(Guesser),e=c.find(Teller),l=c.lead;
    // Choose a conversation the two can actually hear, including a nearer latecomer.
    auto neighbour=[&](int i,Role role) {
        int pick=-1;float best=8.01f;
        if(i>=0) for(int j=0;j<c.n;++j) {
            auto& b=c.m[j];auto& p=c.m[i].human;
            if(j==i || b.gone || b.role!=role) continue;
            float d=dist(p.p,b.human.p);
            if(d<best && clear(f,p.p,p.y,b.human.p,b.human.y)) {pick=j;best=d;}
        }
        return pick;
    };
    int u=c.find(Subject),r=c.find(Shepherd),kid=c.find(Child),owner=c.find(Owner);
    if(c.phase==Disperse) {
        if(!c.danger && !c.is("in_tears") && c.lines && !c.waiting && !c.asked && w>=0 && c.m[w].pair>=0)
            say(Finish,w,c.m[w].pair,"street any watcher close.leave","questions settled, going together",2);
        return;
    }
    if(c.tended) {
        if(medical(c)) say(Changed,h,-1,"street man_down helper order.help","help has arrived");
        return;
    }
    if(c.danger) {
        int man=-1,caller=c.caller;
        float nearest=1e6f;
        for(int j=0;j<c.n;++j) {
            auto& b=c.m[j];
            if(b.gone || b.role!=Fleer || b.human.age<18) continue;
            float d=dist(b.human.p,c.event.p)+(b.saw?0:18.f);
            if(d<nearest) {man=j;nearest=d;}
        }
        if(c.is("burning")) {
            if(!say(Panic,man,-1,"street danger any react.shocked","fire nearby",2) && !c.rang && age<8)
                say(Call,caller,-1,"street burning caller order.ring","going to the phone");
            return;
        }
        if(c.is("gun_out")) {
            if(say(Panic,man,-1,"street gun_out fleer react.shocked","weapon visible",0)) return;
            say(Ask,c.find(Frozen),-1,"street gun_out frozen ask.what","saw weapon",0);return;
        }
        if(c.is("crash")) {
            bool miss=car(c,odd::NearMissed), fast=car(c,odd::WildDriving);
            if(f.gun) return;
            if(miss && u>=0) {
                if(h>=0 && dist(c.m[h].human.p,c.m[u].human.p)<3.5f &&
                   say(Need,h,u,"street crash helper ask.how_is","close to the person who jumped clear")) return;
                if(did(c,Need) && say(Answer,u,h,"street crash any react.relieved","jumped clear, answering helper",0)) return;
                if(!did(c,Need) && h>=0 && age<5) return;
                if(say(Warn,u,-1,"street crash scold complain.why","nearly hit by the car")) return;
            } else if(fast || car(c,odd::OnPavement)) {
                if(fast && kid>=0 && r>=0 && c.m[kid].human.age>=4 && c.m[r].human.woman &&
                   say(ChildSays,kid,r,"street crash child react.shocked","child notices the speeding car")) return;
                if(say(Warn,c.find(Scold),-1,"street crash scold complain.why","calls after the driver")) return;
            }
            if(kid>=0 && r>=0 && say(Urge,r,kid,"street crash shepherd warn","adult draws child away")) return;
            if(fast) return;
            if(e>=0 && a>=0 && say(Ask,a,e,"street crash asker ask.how_is","checking for injuries",0)) return;
            if(did(c,Ask) && say(Tell,e,a,"street crash teller tell.how_is","witness saw the vehicle")) return;
            if(!did(c,Ask) && !miss) say(Tell,e,-1,"street crash teller tell.what","saw the car");
            return;
        }
        if(c.shots && age<6 && say(Panic,man,-1,"street shot_fired fleer react.shocked","shots, warn others",1)) return;
        if(h<0) h=c.find(Kin);
        bool here=h>=0 && dist(c.m[h].human.p,c.event.p)<2.3f;
        bool hit=car(c,odd::CrashHit);
        if(here && say(Need,h,-1,hit?"street crash helper ask.how_is":"street man_down helper ask.how_is",
                       "within reach of casualty",hit?-1:0)) return;
        if(here && caller>=0 && !c.sent && say(Order,h,caller,"street man_down helper order.ring","no ambulance called",0)) return;
        if(did(c,Order) && !c.sent && say(Call,caller,h,"street man_down caller accept","asked by helper")) {c.sent=v.until;return;}
        if(hit) {
            if(!did(c,Need)) return;
            if(say(Warn,man,-1,"street crash scold complain.why","helper is with the casualty")) return;
            int witness=-1;
            for(int k=0;k<c.n;++k) if(c.m[k].corner && c.m[k].saw && c.m[k].human.age>=18 && !c.m[k].gone) {witness=k;break;}
            int by=neighbour(witness,Fleer);
            if(by>=0 && c.m[by].human.age>=18) {
                if(say(Ask,by,witness,"street any asker ask.what","safely clear of the car",1)) return;
                if(did(c,Ask) && say(Tell,witness,by,"street crash teller tell.what","saw pedestrian struck")) return;
            }
        }
        int second=c.find(Second);
        if(here && second>=0 && dist(c.m[second].human.p,c.event.p)<4 && say(Offer,second,h,"street man_down watcher ask.how_is","second has joined")) return;
        if(did(c,Offer) && say(Command,h,second,"street man_down helper request.help","second offers a hand",3)) return;
        if(!c.shots || age<6) return;
        int witness=-1,query=-1,guess=-1;
        for(int j=0;j<c.n;++j) {
            auto& q=c.m[j]; if(!q.corner || q.human.age<18 || q.gone || (f.gun && dist(q.human.p,f.her)<9)) continue;
            if(q.saw) witness=j;
            else if(query<0) query=j;else guess=j;
        }
        if(query<0 || (guess<0 && witness<0)) return;
        if(say(Corner,query,guess>=0?guess:witness,"street shot_fired asker ask.what","out of danger, heard the shot",1)) return;
        if(!did(c,Corner)) return;
        if(say(Mistake,guess,query,"street shot_fired guesser guess.why","heard only")) return;
        if(!c.down && witness>=0 && say(Correct,witness,-1,"street shot_fired teller tell.where","saw where the shot came from",0)) return;
        if(c.down && say(Correct,witness,query,"street man_down teller doubt.what","saw the fall")) return;
        if(c.down && did(c,Correct) && say(Whom,query,witness,"street man_down asker ask.who","identity still open",0)) return;
        if(did(c,Whom) && witness>=0 && c.m[witness].role!=Kin)
            say(Answer,witness,query,"street man_down teller does_not_know","could not identify them from the corner");
        return;
    }
    if(f.gun) return;
    if(c.answer) {
        if(c.answer>=6) return;
        if(owner>=0 && c.answer==5) {
            if(!c.out) say(Command,owner,-2,"street stands_on_it owner order","apology, still on car");
            else if(did(c,Command) && !did(c,FollowUp) && say(FollowUp,owner,-2,"street stands_on_it owner ask.why","down now, reason unknown")) {
                c.answer=0;c.offered=false;c.close=0;
            } else say(Accept,owner,-2,"street stands_on_it owner forgive","apology and down");
        } else if(owner>=0 && c.out && did(c,Command)) say(Accept,owner,-2,"street stands_on_it owner forgive","she got down and explained");
        else if(c.is("famous_face")) say(Accept,c.find(Friend),l,"street famous_face any react.glad","friend got through");
        else say(Accept,l,-2,c.answer==1 && c.is("into_the_water")?"street into_the_water helper react.warm":"street any watcher react.warm","her own account");
        return;
    }
    if(c.is("famous_face")) {
        int mate=c.find(Friend);
        if(mate>=0 && (say(Tell,mate,l,"street famous_face teller tell.who","friend recognises her",0) ||
           say(Doubt,l,mate,"street famous_face any refuse","unsure of her face") ||
           say(Urge,mate,l,"pass nudges encourage","fan hanging back",0) ||
           (l>=0 && c.m[l].human.courage<45 && say(Answer,l,mate,"pass nudges refuse","too shy",3)) ||
           (did(c,Answer) && say(More,mate,l,"pass nudges encourage","second nudge",1)))) return;
    }
    if(c.is("into_the_water") && c.out && say(Changed,h,-1,"street into_the_water helper react.relieved","out of water")) return;
    if(l>=0 && !c.asked && !f.gun && !f.submerged && !f.high && !c.left && f.speed<1.5f && dist(c.m[l].human.p,f.her)<2.65f &&
       clear(f,c.m[l].human.p,c.m[l].human.y,f.her,f.y)) {
        if(c.is("famous_face") && say(Attention,l,-2,"come autograph attention",c.find(Friend)>=0?"friend's encouragement":"fan recognises her",1)) return;
        if(say(AskHer,l,-2,owner>=0?"street stands_on_it owner complain":c.is("famous_face")?"come autograph request":
           c.is("stands_on_it")?"street stands_on_it scold complain.why":"come are_you_ok ask",
           c.is("famous_face")?"fan close enough to ask":c.is("stands_on_it")?"still standing on it":"close enough to check on her",0)) {c.asked=true;return;}
    }
    if(c.is("in_tears") || (u>=0 && (c.is("child_alone") || c.is("dropped_things") || c.is("behaves_oddly")))) {
        if(c.is("child_alone") && h<0 && a>=0 && u>=0 && dist(c.m[a].human.p,c.m[u].human.p)<3) {
            say(Ask,a,u,"street child_alone asker ask.who","older child nearby, no adult with them");return;
        }
        if(h<0 || u<0 || dist(c.m[h].human.p,c.m[u].human.p)>2.8f || (c.is("in_tears") && age<8)) return;
        if(!c.is("in_tears")) {
            if(c.is("child_alone") && did(c,Need) && t-c.last>4)
                say(Reassure,h,u,"street child_alone helper close","no adult has claimed the child");
            else say(Need,h,u,c.is("child_alone")?"street child_alone helper ask.who":c.is("dropped_things")?"street dropped_things helper offer.help":"street any helper ask.how_is","neighbour needs a hand",0);
            return;
        }
        if(say(Need,h,u,"street in_tears helper ask.how_is","still crying, nobody else helping",0) ||
           say(Answer,u,h,"street in_tears any tell.how_is","asked kindly") ||
           say(Offer,h,u,"street in_tears helper offer.help","heard hesitation") ||
           say(Accept,u,h,"street in_tears any decline","offered help")) return;
        say(Reassure,h,u,"street in_tears helper close","declined, stay nearby");return;
    }
    if(medical(c)) {
        if(h>=0 && dist(c.m[h].human.p,c.event.p)<2.6f) say(Need,h,-1,"street collapsed helper ask.how_is","near enough to help",0);
        return;
    }
    bool water=c.is("into_the_water"),front=c.is("up_a_front");
    if(water && c.out) return;
    if(front && c.left) {
        if(!say(Missing,a,e,"street up_a_front asker ask.where","out of sight")) say(More,g,a,"street up_a_front guesser guess.where","no longer visible");
        return;
    }
    if(front && c.slipped && say(Changed,w,-1,"street up_a_front watcher react.shocked","slipped")) return;
    if(front && say(Warn,w,neighbour(w,Asker),"street up_a_front watcher ask.true","climbing a public building")) return;
    if(water || front) {
        if(e<0) e=h>=0 && c.m[h].saw?h:-1;
        if(e>=0 && say(Ask,a,e,water?"street into_the_water asker ask.what":"street up_a_front asker ask.what","turned too late, asks witness",0)) return;
        const char* key=water?"street into_the_water teller tell.how_known":"street up_a_front teller tell.how_known";
        const char* account=water?"street into_the_water teller tell.what":"street up_a_front teller tell.what";
        if(did(c,Ask) && say(Tell,e,a,account,"eyes on it",water && (c.event.facts&odd::Ran)?1:-1)) return;
        if(water && (c.event.facts&odd::Ran) && did(c,Tell) && (say(Check,a,e,"street into_the_water asker ask.true","a run up") ||
           (did(c,Check) && say(Confirm,e,a,"street into_the_water teller tell.true","what the witness saw")))) return;
        if((!water || (c.event.facts&(odd::Ran|odd::Dived))) && did(c,Tell) && (say(Guess,g,a,water?"street into_the_water guesser guess.true":"street up_a_front guesser guess.why","why still open") ||
           (did(c,Guess) && say(Doubt,e,g,"street any any doubt.what","claim without evidence",0)))) return;
        if(front) {
            if(f.high && c.find(Scold)>=0 && c.m[c.find(Scold)].human.police &&
               say(Command,c.find(Scold),-2,"come come_down warn","constable intervenes",0)) return;
            if(say(Urge,r,kid,"street up_a_front shepherd warn","child watching") ||
               (did(c,Urge) && say(ChildSays,kid,r,"street up_a_front child react.shocked","looking up"))) return;
            if(f.high && say(Command,c.find(Scold),-2,"come come_down warn","still climbing",0)) return;
            if(!did(c,Ask) && did(c,Warn) && age>7 && !did(c,New)) {
                int by=neighbour(w,Teller);
                if(by>=0 && say(Need,w,by,"street up_a_front watcher ask.what","still aloft")) return;
                if(did(c,Need) && say(Answer,by,w,"street up_a_front any does_not_know","no safe route obvious")) return;
            }
        } else if(w>=0 && h>=0) {
            if(say(Need,h,w,"street into_the_water helper ask.how_is","still in the water",0)) return;
            if(did(c,Need) && !f.under && clear(f,c.m[w].human.p,c.m[w].human.y,f.her,f.y) &&
               say(Answer,w,h,"street into_the_water watcher tell.how_is","can see her at the surface")) return;
        }
        int relay=a>=0 && c.m[a].told?a:e;
        if(c.reply>=0 && relay>=0 && !v.line && !say(New,c.reply,relay,"street any asker ask.what","arrived late",2) && did(c,New))
            say(Relay,relay,c.reply,key,"passes on the claim");
        return;
    }
    if(c.is("stands_on_it") && owner<0 && !c.asked && l<0) say(Warn,c.find(Scold),-2,"street stands_on_it scold complain.why","still up there",0);
    if(c.is("behaves_oddly")) say(Ask,a,w,"street behaves_oddly asker ask.what","odd behaviour",1);
    if(c.is("quarrel")) say(Warn,c.find(Scold),-1,"street quarrel scold complain.why","heard quarrel",0);
    if(c.is("down_beside") && !c.asked) say(Ask,w,-2,"street down_beside watcher react.shocked","landed beside them",1);
    if(c.is("dripping") && !c.asked && l<0) say(Ask,w,-2,"street dripping watcher ask.what","visibly wet",0);
    if(c.is("theft")) say(Tell,e,-1,"street theft teller tell.where","saw it happen",2);
    if(c.is("swims")) say(Ask,w,-1,"street swims watcher ask.why","watching a swimmer",2);
    if(c.is("performs") || c.is("taken_away")) {
        bool show=c.is("performs");
        if(!did(c,Ask)) {
            for(int i=0;i<c.n;++i) if(!c.m[i].gone && c.m[i].role==Asker) {
                int j=neighbour(i,show?Watcher:Teller);
                if(j<0) j=neighbour(i,Watcher);
                if(j>=0 && say(Ask,i,j,show?"street performs asker ask.who":"street taken_away asker ask.why",
                                show?"stopped to watch":"reason for arrest unknown",show?0:3)) {
                    c.questioner=i;c.listener=j;return;
                }
            }
        } else say(Answer,c.listener,c.questioner,show?"street performs watcher does_not_know":"street taken_away any does_not_know",
                   show?"does not know the performer":"reason not heard");
    }
    if(c.is("good_turn")) say(Tell,w>=0 && c.m[w].saw?w:e,-1,"street good_turn watcher react.relieved","saw kindness",1);
}

bool approach(const Crowd& c,const Frame& f,int i) {
    if(i!=c.lead || f.riding || f.gun || f.high || f.submerged || f.speed>=1.5f || c.left || c.answer || c.phase>=Disperse) return false;
    if(c.is("into_the_water") && !c.out) return false;
    if(c.is("famous_face") && c.find(Friend)>=0 && !(did(c,More) || (did(c,Urge) && c.m[i].human.courage>=45))) return false;
    return dist(c.event.p,f.her)<14 && dist(c.m[i].human.p,f.her)<22;
}
// Sample the arc on his own side first. A failed search leaves him on his own patch of pavement.
void stand(Crowd& c,int i,const Frame& f) {
    auto& a=c.m[i];auto& p=a.human;
    bool come=approach(c,f,i);
    bool close=aid(a.role) && !c.is("into_the_water");
    if(a.walking && dist(p.p,a.goal)<.55f) a.walking=a.set=false; // FEEL: round an obstruction
    if(a.set && (!come || std::abs(dist(a.goal,f.her)-2)<.6f)) return;
    if((c.is("child_alone") && a.role==Asker) || (a.role==Shepherd && a.pair>=0) || a.role==Subject || a.role==Caller || a.role==Passer || a.role==Frozen || a.role==Child || a.role==Friend ||
       (c.danger && !close) || (!come && (a.role==Fan || a.role==Owner))) return;
    const bool rim=c.event.leapt && !c.out && !come;      // they line the edge she went over and look down
    Point at=come?f.her:rim?c.event.rim:c.event.p;
    float d=dist(p.p,at);
    float inner=come?2.f:close?(a.role==Second?2.25f:medical(c)?1.15f:1.55f):c.is("into_the_water")?1.9f:float((std::max)(3,c.type->inner));
    if(c.down && a.role==Helper) inner=.65f; // FEEL: within arm's reach
    float outer=come || close?inner:c.is("up_a_front")?9.f:float((std::max)(4,c.type->outer));
    float eye=std::atan2(f.eye.z-at.z,f.eye.x-at.x);
    float dir=std::atan2(p.p.z-at.z,p.p.x-at.x);
    if(a.role==Asker || a.role==Guesser || a.role==Watcher) {
        int by=c.find(a.role==Asker?Teller:Asker);
        if(by>=0 && c.m[by].set) {
            Point q=c.m[by].goal;
            dir=std::atan2(q.z-at.z,q.x-at.x)+(a.role==Guesser?1.7f:-1.6f)/(inner+.4f);
        }
    }
    a.goal=p.p;a.set=true;
    for(int k=0;k<16;++k) {
        float angle=dir+(k%2?1.f:-1.f)*((k+1)/2)*(close || come?.48f:.33f);
        if(!close && !come && std::cos(angle-eye)>.84f) continue;
        float r=inner+(outer-inner)*((p.id+3*k)%7)/7.f;
        Point q={at.x+r*std::cos(angle),at.z+r*std::sin(angle)};
        if(c.out && c.is("into_the_water") && !come && r<3.25f) continue;
        if(dist(q,p.p)>d+2 || (f.gun && !safe(p.p,q,f.her))) continue;
        bool room=true;
        for(int j=0;j<c.n;++j) if(j!=i && !c.m[j].gone && dist(c.m[j].set?c.m[j].goal:c.m[j].human.p,q)<1.48f) room=false;
        if(!room || (f.ground && !f.ground(p.slot,q))) continue;
        if(!clear(f,q,p.y,at,come?f.y:rim?c.event.rim_y:c.event.y)) continue;
        a.goal=q;return;
    }
    if(!c.down || a.role!=Helper) return;
    // FEEL: a stall across the direct path. Try a short clear step, then look again.
    a.set=false;
    if(d>1.3f && f.ground && !f.gun) for(float side : {0.f,.85f,-.85f,1.35f,-1.35f}) {
        float step=(std::min)(1.8f,d-.65f);
        Point q={p.p.x-step*std::cos(dir+side),p.p.z-step*std::sin(dir+side)};
        if(f.ground(p.slot,q)) {a.goal=q;a.walking=a.set=true;break;}
    }
}
void advance(Stage& s,Crowd& c,const Frame& f) {
    double t=f.now,age=t-c.began;
    if(age<0 || age>c.type->most+15 || f.now<c.changed || dist(c.event.p,f.her)>64) {c.type=nullptr;return;}
    if(c.phase==Start && age>=2) c.phase=Gather;
    if((c.phase==Gather && age>=3) || (c.phase==Turn && t-c.changed>=1)) c.phase=Talk;
    for(int i=0;i<c.n;++i) {
        auto& a=c.m[i];
        if(auto p=who(f,a.human.id)) a.human=*p;
        else a.gone=true;
    }
    if(c.phase<Disperse) {
        if(c.is("into_the_water") && !c.out && !f.submerged && age>.25) {c.out=true;c.event.p=f.her;c.event.y=f.y;c.turn(t);}
        if(c.is("up_a_front") && !c.left && !f.high && age>.5) {c.left=true;c.turn(t);c.close=t+8;}

        if(!c.n || (int(age*5)%5==0 && !c.tended && !c.answer && !c.left)) deal(s,c,f);
        if(!c.n && age>2) {c.type=nullptr;return;}
        bool calm=t-s.shot>=6;
        if(c.down && calm && !c.quiet) {
            c.quiet=true;
            if(c.shots) c.turn(t);
            int extra=0;
            for(int j=0;j<c.n;++j) if(!c.m[j].gone && c.m[j].role==Second) ++extra;
            for(int i=0;i<c.n && extra<2;++i) {
                auto& a=c.m[i];
                if((a.role==Fleer || a.role==Frozen) && a.human.age>=18 && a.human.courage>61 && !a.gone) {
                    a.role=Second;a.start=t;a.set=a.corner=false;++extra;
                }
            }
        }
        if(c.lead>=0 && c.m[c.lead].gone && !c.asked) c.lead=-1;
        if(c.caller>=0 && !c.sent && age>(c.down && c.find(Helper)>=0?15:4) && !did(c,Order)) c.sent=t;
        for(int i=0;i<c.n;++i) {
            auto& a=c.m[i];
            if(a.gone) continue;
            if(c.is("in_tears") && a.role==Helper && !did(c,Need) && t-a.start>10 && dist(a.human.p,c.event.p)>3.4f) {
                a.gone=true;a.set=false;continue;
            }
            if(a.role==Passer && t-a.start>1.8) {a.gone=true;continue;}
            if(a.role==Caller && c.sent && t>=c.sent && dist(a.goal,a.human.p)<1.8f) {
                if(a.arrived<0) a.arrived=t;
                if(!c.rang && t-a.arrived>3) {c.rang=true;if(f.ring) f.ring(c.event.deed);}
            }
            if(a.role==Fleer && age>4 && dist(a.human.p,c.event.p)>12 && (!f.gun || dist(a.human.p,f.her)>8)) a.corner=true;
            if(age>=2) stand(c,i,f);
            if(c.down && a.role==Helper && dist(a.human.p,c.event.p)>1.04f) a.arrived=-1; // FEEL: a real fall rolls
            if(aid(a.role) && dist(a.human.p,c.event.p)<(c.down && a.role==Helper?.69f:1.9f) && a.arrived<0) a.arrived=t;
        }
        if(c.asked && !c.voice.line && !c.answer && c.lead>=0) c.waiting=true;
        if(c.waiting && !f.busy && (f.gun || c.lead<0 || c.m[c.lead].gone || dist(c.m[c.lead].human.p,f.her)>5 || t-c.last>20)) {c.waiting=false;c.answer=7;c.close=t+1;}
        if(!c.close && (c.tended || c.answer || (!c.waiting && t-c.last>12 && !medical(c) && !f.high && !f.submerged && !c.danger))) c.close=t+(c.answer || c.tended?12:0);
        if(car(c,odd::WildDriving) && age>=6 && !c.voice.line) {c.type=nullptr;return;}
        if(c.event.glance && age>=2) {c.type=nullptr;return;}
        if((c.close && t>=c.close) || (!c.waiting && !c.close && age>=c.type->lasts && t-c.last>12 &&
           !(c.caller>=0 && !c.rang && age<65)) || (age>=c.type->most && !c.waiting && !c.voice.line && !(c.answer && t-c.changed<2))) c.part(t);
    }
    speak(s,c,f);
    // Losing interest is individual. Keep the witness for a late question and the
    // helper for the reply. Companions still leave together in part().
    if(c.phase==Talk && (!c.danger || (c.is("burning") && age>7) || (c.down && age>22 && !f.gun)) &&
       !c.voice.line && !f.busy &&
       t>=c.drift && t>(std::max)(c.pause,c.began)+2.1 && age>6) {
        int leave=-1,interest=1000;
        for(int i=0;i<c.n;++i) {
            auto& a=c.m[i];
            if(a.gone || a.pair>=0 || i==c.lead || a.human.with!=none || t-a.start<5) continue;
            if(!(a.role==Fleer && a.corner && a.human.age>=18) && a.role!=Watcher && a.role!=Guesser && a.role!=Scold &&
               !((c.answer || c.waiting || age>10) && (a.role==Asker || a.role==Teller))) continue;
            if(a.role==Scold && a.human.police && f.high) continue;
            int keen=a.human.worry+a.human.talk+(a.role==Watcher?0:40);
            if(keen<interest) {leave=i;interest=keen;}
        }
        if(leave>=0) {
            auto& a=c.m[leave]; a.gone=true;
            if(f.wake) f.wake(a.human.slot);
        }
        c.drift=t+2.4;
    }
    if(c.phase==Disperse) {
        int left=0;
        for(int i=0;i<c.n;++i) {
            auto& a=c.m[i]; if(t>a.start+3) a.gone=true;
            if(!a.gone) ++left;
        }
        if(!left) {c.phase=After;c.type=nullptr;}
    }
}
}
void Stage::step(const Frame& f) {
    now=f;
    for(auto& c:groups) if(c.type) {
        int old=c.n,sp=c.voice.speaker;auto ph=c.phase;
        advance(*this,c,f);
        if(f.wake && (!c.type || old!=c.n || ph!=c.phase || sp!=c.voice.speaker))
            for(int i=0;i<c.n;++i) f.wake(c.m[i].human.slot);
    }
}
void Stage::settle(uint32_t id,const char* key,const char* what) {
    int i;
    Crowd* c=member(id,i);
    if(!c || !c->is(key) || c->lead!=i) return;
    static const char* answers[]={"hot","slipped","fine","looking","sorry","refused","left"};
    int b=7;for(int k=0;k<7;++k) if(eq(what,answers[k])) b=k+1;
    c->answer=b;c->waiting=false;c->turn(now.now);c->close=now.now+(b>=6?1:12);
    if(b>=6) return;
    for(int j=0;j<c->n;++j) {
        auto& a=c->m[j];
        if(a.gone || dist(a.human.p,now.her)>10 || !clear(now,a.human.p,a.human.y,now.her,now.y)) continue;
        a.answer=b;a.twist=0;
        if(now.learn && c->event.deed) now.learn(c->event.deed,a.human.id,none,0,b);
    }
}
bool Stage::point(int at,float& x,float& z) const {
    if(at<0 || (at&mark)!=mark) return false;
    int k=at&255;
    if(k>=(capacity+1)*places) return false;
    auto& c=groups[k/(capacity+1)];int i=k%(capacity+1);
    if(!c.type || i>c.n) return false;
    Point p=i?c.m[i-1].goal:c.event.p;x=p.x*434;z=p.z*434;return true;
}
bool Stage::move(uint32_t id,Move& m) {
    int i;auto ptr=member(id,i);if(!ptr) return false;
    Crowd& c=*ptr;auto& a=c.m[i];const Person& p=a.human;
    int target=mark+int(ptr-groups)*(capacity+1);
    double age=now.now-c.began;
    m={ActWatch,0,LookAt,target,.55f,0};
    auto off=[&](int from,float metres,float pace) {
        m.at=kOffAt|from;m.act=ActWalk;m.off=metres;m.pace=pace;m.look=LookAhead;m.up=p.with==none;
    };
    if(now.gun && dist(p.p,now.her)<6.5f) {off(kLaraAt,12,3.6f);return true;}
    if(car(c,odd::WildDriving) && !(c.voice.line && c.voice.speaker==i)) {
        m.act=kActNone;m.look=LookAhead;return true;
    }
    if(c.phase==Disperse && now.now>=a.start) {
        if((a.role==Child && p.with!=none) || (c.is("child_alone") && p.age<18)) {
            m.act=kActNone;return true;
        }
        if(a.pair>=0 && i>a.pair && !c.m[a.pair].gone && dist(p.p,c.m[a.pair].human.p)>1.9f &&
           !now.gun && p.age>=18 && !c.danger) {
            m.at=kSlotAt|c.m[a.pair].human.slot;m.act=ActWalk;m.pace=1.45f;m.reach=1.1f;return true;
        }
        off(target,dist(p.p,c.event.p)+4,1.3f);return true;
    }
    if(a.role==Passer) {m.act=kActNone;return true;}
    if(now.gun && !c.danger) {m.act=kActNone;return true;}
    if(c.is("into_the_water") && a.pair>=0 && (a.role==Shepherd || a.role==Child) && !c.out) {
        bool adult=a.role==Shepherd;
        if(now.now-a.start<.55) {
            m.act=adult?ActTurnsChild:ActTurned;
            m.at=kSlotAt|c.m[a.pair].human.slot;
        } else if(!adult && p.with!=none) {
            m.act=kActNone;m.as=ActChildAlong; // stay attached to the adult's route
        } else if(dist(p.p,c.event.p)<5) {
            off(target,5.5f,1.8f);
            m.as=adult?ActWithChild:ActChildAlong;
            m.up=false;
        }
        return true;
    }
    if(c.danger && !car(c,odd::WildDriving) && a.role==Child && a.pair>=0 && p.with==none && age>.65) {
        off(target,16,3.2f);m.as=ActChildAlong;return true;
    }
    if(c.danger && !car(c,odd::WildDriving) && (runs(a.role) || (aid(a.role) && !c.quiet && !p.trained && a.role!=Kin && p.courage<85))) {
        if(a.role==Child && a.pair>=0) {m.act=age<.6?ActTurned:kActNone;m.as=ActChildAlong;return true;}
        if(!a.corner && age>.65) {
            off(target,16,3.7f);
            if(a.role==Shepherd) {m.as=ActWithChild;m.up=false;}
            return true;
        }
        m.act=a.role==Shepherd?ActTurnsChild:age<1?ActFright:ActWinded;
    } else if(a.role==Frozen || (c.is("up_a_front") && c.slipped && now.now-c.changed<1)) m.act=ActFrozen;
    else if(c.phase==Start) m.act=p.worry>60?ActAghast:ActDoubleTake;
    else if(a.role==Caller && c.sent && now.now>=c.sent) {
        if(a.arrived<0) {
            if(now.gun && !safe(p.p,a.goal,now.her)) {m.act=ActCower;return true;}
            m.act=ActWalk;m.at=kPlaceAt|a.place;m.up=true;m.pace=3.6f;
        } else m.act=c.rang?ActWait:ActPhone;
        return true;
    } else if(c.down && a.role==Helper && !c.tended && !now.gun && a.arrived<0 &&
              dist(p.p,c.event.p)<7.f && clear(now,p.p,p.y-.88f,c.event.p,p.y-.7f) &&
              clear(now,p.p,p.y,c.event.p,p.y)) { // FEEL: a clear last few steps, even while calling for help
        m.act=ActWalk;m.reach=.62f;m.up=m.into=true;m.pace=3.1f;
        return true;
    } else if(a.role==Subject) m.act=c.is("in_tears")?ActGrief:ActWait;
    else if(a.set && a.role!=Caller && !(c.down && a.role==Helper && a.arrived>=0) && // FEEL: stay by the wound
            !(c.voice.line && (c.voice.speaker==i || c.voice.to==i)) && dist(p.p,a.goal)>.46f && (!now.gun || safe(p.p,a.goal,now.her)) &&
            !(c.is("in_tears") && age<5) && !c.tended && !c.answer) {
        m.act=ActWalk;m.at=target+i+1;m.reach=c.down && a.role==Helper?.12f:.3f;m.up=true; // FEEL
        m.pace=aid(a.role) && medical(c)?3.25f:1.45f;
        m.into=medical(c) && aid(a.role);
        if(c.down && !c.quiet) m.as=ActStoop;
        return true;
    } else if(aid(a.role) && medical(c) && a.arrived>=0) {
        m.act=c.tended?ActKneelUp:now.now-a.arrived<1.4?ActKneelDown:ActKneel;
        m.look=c.down && a.role==Helper?LookAt:LookDown; m.into=true; // FEEL
        if(!c.tended) {
            if(!c.down && c.voice.line && c.voice.speaker==i && c.voice.to>=0) { // FEEL: face the wound while calling
                m.look=LookAt;m.at=kSlotAt|c.m[c.voice.to].human.slot;
                if(std::strstr(c.voice.line->key,"order.ring")) m.act=ActPoint;
            }
            return true;
        }
        if(now.now-c.changed>1.5) {m.act=ActStand;m.into=false;}
    } else if(c.is("up_a_front") && !c.left) {m.act=ActLookUp;m.look=LookUp;}
    else if(c.is("into_the_water") && !c.out && a.role==Helper) {m.act=ActRail;m.look=LookDown;}
    else if(a.role==Fan && !approach(c,now,i)) {m.act=ActPretend;m.look=LookAway;}
    if(c.voice.line && c.voice.speaker==i) {
        const char* tone=c.voice.line->tone;
        m.act=eq(tone,"cross")?ActTalkAngry:eq(tone,"worried") || eq(tone,"shy")?ActTalkNervous:
              eq(tone,"shocked")?ActAghast:eq(tone,"short")?ActPoint:eq(tone,"excited")?ActTalkExcited:
              eq(tone,"hushed")?ActTalkSad:ActTalkRelaxed;
        if(a.role==Friend) m.act=ActNudge;
        if(std::strstr(c.voice.line->key," teller tell.where")) {m.act=ActPoint;m.look=LookAt;m.at=target;return true;}
        int to=c.voice.to;
        if(to>=0) {m.at=kSlotAt|c.m[to].human.slot;m.look=LookAt;}
        if(to==-2) {m.at=kLaraAt;m.look=LookLara;}
    } else if(c.voice.line && c.voice.to==i) {
        m.at=kSlotAt|c.m[c.voice.speaker].human.slot;m.look=LookAt;m.act=ActListen;
    } else if(c.waiting || c.asked) {m.at=kLaraAt;m.look=LookLara;m.act=ActListen;}
    return true;
}
} }
