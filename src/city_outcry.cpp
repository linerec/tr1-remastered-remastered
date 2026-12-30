#include "city_outcry.h"
#include "city_hum.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <vector>

namespace trmod { namespace outcry {
const char *const voices[]={"w1","w2","w3","w4","w5","w6","ow1","ow2","m1","m2","m3","m4","m5","m6","om1","om2"};
const char *const kinds[]={"startle","yelp","scream","pant","sob","gag","hurt","agony","moan","last","rage","words"};
const Line lines[Lines]={
    {},
#include "city_outcry_words.inl"
    {"street", 'a', false, false, L"Get down!", L"\uc5ce\ub4dc\ub824\uc694!"},
    {"street", 'a', false, false, L"Run! Go on!", L"\ub6f0\uc5b4\uc694! \ube68\ub9ac!"},
    {"street", 'a', false, false, L"She's got a gun!", L"\uc800 \uc5ec\uc790 \ucd1d \ub4e4\uc5c8\uc5b4\uc694!"},
    {"street", 'a', false, false, L"Back! Get back!", L"\ub4a4\ub85c! \ubb3c\ub7ec\uc11c\uc694!"},
    {"street", 'a', false, false, L"Somebody ring an ambulance!", L"\ub204\uac00 \uad6c\uae09\ucc28 \uc880 \ubd88\ub7ec\uc694!"},
    {"street", 'a', false, true, L"Stay with me, love.", L"\uc815\uc2e0 \ucc28\ub824\uc694. \uc81c \ub9d0 \ub4e4\ub824\uc694?"},
    {"street", 'a', false, true, L"Give us some room.", L"\uc790\ub9ac \uc880 \ube44\ucf1c \uc8fc\uc138\uc694."},
    {"street", 'a', false, true, L"What's that smell?", L"\uc774\uac8c \ubb34\uc2a8 \ub0c4\uc0c8\uc57c?"},
    {"street", 'a', false, true, L"Been down the drains?", L"\ud558\uc218\uad6c\uc5d0\ub77c\ub3c4 \ube60\uc84c\uc5b4\uc694?"},
    {"street", 'a', false, true, L"Is that blood on you?", L"\uadf8\uac70 \ud53c\uc608\uc694?"},
    {"street", 'a', false, true, L"Leave it!", L"\uadf8\ub9cc\ud574\uc694!"},
    {"street", 'a', false, true, L"Shame on you.", L"\ubd80\ub044\ub7ec\uc6b4 \uc904 \uc544\uc138\uc694."},
};
namespace {
constexpr int room=512;
constexpr float M=434;
struct Actor {
    uint32_t id;
    Event event;
    State state;
    float distance,beat;
    double at,next;
    bool face,kin,hers,visible;
    int rank=-1,answers=0;
};
struct Cue { uint32_t id; Kind kind; int line,priority; double due; float gain; };
struct Used { int clip; double until; };
Actor cast[room];
Cue queue[256];
Used used[512];
int actors,pending,count;
unsigned head;
std::vector<int8_t> voice;
std::vector<int16_t> index;
Cry live[Limit];
Crowd bed;
Lookup locate;
Pick pick;
double now,said[Lines],lastWord,burst,lastGasp,lastScream;
uint32_t salt,serial;
float earX,earZ;
bool strong,gun;
uint32_t roll(uint32_t i) {
    i^=salt; i^=i>>16; i*=0x7feb352d; i^=i>>15; i*=0x846ca68b;
    return i^(i>>16);
}
float distance(const Person& p,float x,float z) { return std::hypot(p.x-x,p.z-z)/M; }
bool adult(uint32_t id,Person& p) { return id<voice.size() && locate && locate(id,p) && p.age>=18; }
int assign(uint32_t id,const Person& p) {
    if(voice[id]>=0) return voice[id];
    int first=(p.woman?0:8)+(p.age>=65?6:0), n=p.age>=65?2:6;
    float near_[6]={12,12,12,12,12,12};
    auto avoid=[&](uint32_t other) {
        int v=voice[other]-first;
        Person q;
        if(v>=0 && v<n && adult(other,q)) near_[v]=std::min(near_[v],distance(q,p.x,p.z));
    };
    for(int i=0;i<count;++i) avoid(live[i].id);
    for(int i=0;i<actors;++i) avoid(cast[i].id);
    int best=roll(id)%n;
    for(int i=0;i<n;++i) if(near_[i]>near_[best]) best=i;
    return voice[id]=int8_t(first+best);
}
void cue(uint32_t id,Kind k,int l,int weight,double delay,float gain=1) {
    if(pending<256) queue[pending++]={id,k,l,weight,now+delay,gain};
}
bool fits(int l,const Person& p) {
    const Line& w=lines[l];
    return w.ko && *w.ko && (strong || !w.strong) && now>=said[l] &&
        (w.who=='a' || (w.who=='y' && p.age<40) || (w.who=='o' && p.age>=65) ||
         (w.who=='c' && p.coarse) || (w.who=='p' && p.polite));
}
Take recording(int v,Kind k,int l,uint32_t seed) {
    static const float length[]={.36f,.62f,1.72f,2.8f,3.6f,1.3f,.61f,2.3f,1.4f,.92f,1.3f,1.55f};
    for(int j=0;j<32;++j) {
        Take t=pick && l<GetDown ? pick(v,k,l,seed,j) : Take{100000+(l>=GetDown ? (v/8*2+(v%8>=6)) : v)*100+l+int(k)*2000,length[k]};
        if(t.clip<0) break;
        bool recent=false;
        for(auto& u:used) if(u.clip==t.clip && now<u.until) {recent=true;break;}
        if(!recent) return t;
        if(!pick || l>=GetDown) break;
    }
    return {-1,0};
}
bool start(Cue q) {
    Person p;
    if(!adult(q.id,p)) return false;
    if(q.line && q.priority<9 && now-burst<1.65) return false;
    if(q.id<index.size() && index[q.id]>=0 && q.priority<9 && cast[index[q.id]].event==Brawl &&
       (q.kind==Scream || q.kind==Pant || q.kind==Sob)) return false;
    float d=distance(p,earX,earZ);
    if(d>=120 || (q.line && lines[q.line].quiet && d>10)) return false;
    int words=0,weak=-1;
    float least=1e9f;
    for(int i=0;i<count;++i) {
        auto& c=live[i];
        if(c.id==q.id) return false;
        words+=c.line!=0;
        float value=c.priority*15.f-c.metres;
        if(value<least) {weak=i;least=value;}
    }
    if(q.line>=GetDown) for(int i=0;i<count;++i) if(live[i].line>=GetDown) return false;
    if(q.line && (words>=3 || !fits(q.line,p) || (q.priority<9 && now-lastWord<.60))) return false;
    if(q.line && q.priority<9) for(int i=0;i<pending;++i) {
        const auto& victim=queue[i];
        if(victim.line && victim.priority>=9 && victim.due-now<.68) return false;
    }
    if(count==Limit && least>=q.priority*15.f-d) return false;
    int v=assign(q.id,p);
    Take t=recording(v,q.kind,q.line,roll(q.id+serial));
    if(t.clip<0 && q.line && q.line<GetDown) {
        // Keep the voice. A substitute must still be true of what he saw.
        for(int i=1;i<GetDown && t.clip<0;++i) {
            int l=1+int((roll(q.id+serial)+i)%(GetDown-1));
            if(l==q.line || std::strcmp(lines[l].group,lines[q.line].group) || !fits(l,p)) continue;
            if(l==9 || l==19 || l==20 || l==22 || l==25 || l==28 || l==32 || l==35 || l==36 ||
               l==42 || l==43 || l==44 || l==50 || l==57 || (lines[l].quiet && d>10)) continue;
            t=recording(v,q.kind,l,roll(q.id+serial));
            if(t.clip>=0) q.line=l;
        }
    }
    if(t.clip<0) return false;
    used[head++%512]={t.clip,now+25};
    if(q.line) {
        lastWord=now; said[q.line]=now+6;
        if(q.line==22 || q.line==HasGun) said[22]=said[HasGun]=now+6;
        if(lines[q.line].quiet) q.gain*=.43f;
    }
    // The takes are all equally loud in the pack: how loud a body is at it, is told here (Startle, Yelp, Scream, Pant, Sob, Gag, Hurt, Agony, Moan, Last, Rage, Words).
    static constexpr float loud[]={.62f,.92f,1.12f,.22f,.46f,.52f,.95f,1.06f,.42f,.30f,1.05f,.96f};
    q.gain*=loud[q.kind];
    Cry& c=live[count==Limit?weak:count++];
    c={q.id,++serial,v,t.clip,q.line,q.kind,{p.x,p.y,p.z},q.gain,.45f,d,now,now+t.duration,q.priority};
    return true;
}
void word(Actor& a,std::initializer_list<int> pool,int priority=4) {
    Person p;
    if(!adult(a.id,p)) return;
    size_t i=roll(a.id+31*a.answers)%pool.size();
    for(size_t j=0;j<pool.size();++j) {
        int l=pool.begin()[(i+j)%pool.size()];
        if(!strong && lines[l].strong) l=l==18?21:l==19?46:l==16?45:14;
        if(fits(l,p) && start({a.id,Words,l,priority,now,1})) return;
        if(lines[l].strong && start({a.id,Words,l==18?21:l==19?46:14,priority,now,1})) return;
    }
}
// Cast the first breath by distance. Seeing the face outranks merely hearing the shot.
void wave() {
    Actor* list[room];
    int n=0;
    for(int i=0;i<actors;++i) if(cast[i].rank<0) list[n++]=cast+i;
    if(!n) return;
    std::sort(list,list+n,[](Actor* a,Actor* b){return a->distance+a->beat < b->distance+b->beat;});
    bool fresh=now-burst>4;
    int first=0;
    for(int i=0;i<n;++i) {
        auto& a=*list[i];
        if((a.face && !list[first]->face) || (a.kin && !list[first]->kin && a.face)) first=i;
        a.rank=i;
        bool small=a.event==Pop || a.event==Brawl;
        if((fresh || a.event==Found) && i<(small?(a.event==Pop?1:3):5))
            cue(a.id,small || a.beat<.65f?Startle:Yelp,0,5,.025+.055*i+.022*a.beat+.001*a.distance,.74f);
        a.next=now+1.65+.092*i+1.8*a.beat;
        if(a.event==Pop && !i) cue(a.id,Words,58,3,.84);
    }
    if(!fresh) return;
    if(list[first]->event!=Pop && list[first]->event!=Brawl) burst=now;
    if(list[first]->event==Brawl || list[first]->event==Pop) return;
    if(n>=12 && now-lastGasp>=25) bed.gasp=lastGasp=now+.18;
    if(n>=18 && now-lastScream>=25) bed.scream=lastScream=now+1.42;
    for(int i=0;i<std::min(n,3);++i) {
        auto& a=*list[i==0?first:i==first?0:i];
        cue(a.id,Scream,0,8-i,1.06+.45*i+.18*a.beat);
        a.next=now+4.3+i*.53;
    }
}
void answer(Actor& a) {
    double t=now-a.at;
    if(a.event==Pop || a.event==Brawl || now<a.next || mouth(a.id) || t>22) return;
    a.next=now+4+5*a.beat;
    ++a.answers;
    if(a.state==Mourning) {
        if(a.answers==1) {word(a,{4,57},7);a.next=now+2.6;}
        else cue(a.id,Sob,0,6,0,.58f);
    } else if(a.state==Sick) cue(a.id,Gag,0,4,0,.65f);
    else if(a.state==Hiding) cue(a.id,a.beat<.4f?Sob:Pant,0,3,0,.55f);
    else if(a.state==Pulling) word(a,{56,24,21},6);
    else if(a.state==Angry && a.hers && !gun) {
        if(a.answers%2==0) cue(a.id,Rage,0,5,0);
        else word(a,{41,44,19,20,46},6);
    } else if(a.state==Shaken || t>11) {
        if(a.rank%5==0 && a.answers<=3) word(a,{47,48,49,51},2);
    } else if(a.answers==1 && a.rank<14) {
        if(a.event==Sea) word(a,{54,55,1});
        else if(a.event==Road) word(a,{28,27,30,33,14,Away});
        else if(a.event==Report) word(a,{10,11,12,13,14,18,21,23,25,26,7,Run});
        else if(a.event==Killing || a.event==Found || a.event==Torn) word(a,{1,2,3,4,5,6,9,10,12,29,30,31,34,53});
        else word(a,{1,8,10,12,14,17,27,29,33});
    } else if(a.state==Running && a.rank<24 && t<11) {
        if(a.rank%4==0) word(a,{15,18,21,24,26},3);
        else cue(a.id,a.beat<.24f && t<6?Scream:Pant,0,2,0,.72f);
    }
}
}
// The market drops trays on the drawing thread.
static std::atomic<uint64_t> tray;
void clatter(float x,float z) {tray=(uint64_t(uint32_t(int(x)))<<32)|uint32_t(int(z));}
bool dropped(float& x,float& z) {
    uint64_t a=tray.exchange(0);
    x=float(int32_t(a>>32));z=float(int32_t(a));
    return a!=0;
}
void recordings(Pick p) {pick=p;}
void legacy_length(uint32_t key,int ms) {
    for(int i=0;i<count;++i) if(live[i].key==key && ms>0) live[i].end=live[i].start+.001*ms+.08;
}
void reset(int citizens,uint32_t seed,Lookup lookup) {
    if(voice.size()!=size_t(citizens) || seed!=salt || locate!=lookup) voice.assign(citizens,-1);
    index.assign(citizens,-1);
    salt=seed; locate=lookup; count=pending=actors=head=0;
    std::fill_n(used,512,Used{-1,-100});
    std::fill_n(said,Lines,-100.);
    now=0; lastWord=burst=lastGasp=lastScream=-100;
    bed={0,0,0,-100,-100,0};
}
void clock(double seconds,float x,float z,bool armed,bool coarse) {
    bed.seconds=now=seconds; earX=x; earZ=z; gun=armed; strong=coarse;
}
void heard(Event e,float x,float z,uint32_t id,bool face,bool kin,bool hers) {
    Person p;
    if(!adult(id,p)) return;
    if(e!=Pop && e!=Brawl && e!=Found) hum::cut(x,z);
    auto& i=index[id];
    if(i>=0) {
        auto& a=cast[i];
        if(now-a.at<4 && (e==Report || a.event==e || e==Found || e==Brawl ||
            (a.event==Road && (e==Fall || e==Killing)) || a.event==Torn)) {
            if(e==a.event || e==Killing) a.face|=face;
            a.kin|=kin; a.hers|=hers; return;
        }
        if(a.event==e && (e==Found || now-a.at<9)) return;
    } else {
        if(actors==room) return;
        i=int16_t(actors++);
    }
    cast[i]={id,e,Still,distance(p,x,z),float(roll(id+uint32_t(now))%997)/997,now,now,face,kin,hers,true};
}
void react(uint32_t id,State s,bool visible) {
    if(id>=index.size() || index[id]<0) return;
    auto& a=cast[index[id]];
    if(a.state!=s && (s==Mourning || s==Pulling || s==Angry || s==Sick)) {
        a.next=std::max(a.at+1.85,now+.3+a.beat); a.answers=0;
    }
    a.state=s; a.visible=visible;
}
void speak(uint32_t id,Old line) {cue(id,Words,line,5,0);}
void cut(uint32_t id) {
    for(int i=count;i--;) if(live[i].id==id) live[i]=live[--count];
    for(int i=pending;i--;) if(queue[i].id==id) queue[i]=queue[--pending];
    if(id<index.size() && index[id]>=0) {
        int i=index[id]; cast[i]=cast[--actors]; index[cast[i].id]=int16_t(i); index[id]=-1;
    }
}
void hurt(uint32_t id,fight::Part part,fight::How how,float power,fight::Phase phase) {
    cut(id);
    bool shot=how==fight::Bullet || how==fight::Pellet;
    if((shot && part==fight::Head) || phase==fight::OutCold) return;
    if(phase==fight::Dead) {start({id,Last,0,14,now,.48f});return;}
    float gain=how<=fight::Slapped?.42f:std::min(1.f,.52f+power*.008f);
    if(!start({id,Hurt,0,14,now,gain})) start({id,Yelp,0,13,now,gain});
    if(phase==fight::Wounded) wound(id,part,how);
}
void wound(uint32_t id,fight::Part part,fight::How how) {
    bool shot=how==fight::Bullet || how==fight::Pellet;
    cue(id,Agony,0,12,.94);
    cue(id,Words,part==fight::LegL || part==fight::LegR?35:shot?36:37,11,3.85);
    cue(id,Moan,0,10,7,.53f);
    cue(id,Words,roll(id)%2?38:40,9,12);
}
void step() {
    Person p;
    for(int i=count;i--;) {
        auto& c=live[i];
        if(now>=c.end || !adult(c.id,p) || (gun && (c.kind==Rage || (c.line>=41 && c.line<=46) || c.line==19 || c.line==20))) {
            c=live[--count];continue;
        }
        c.p[0]=p.x;c.p[1]=p.y;c.p[2]=p.z;c.metres=distance(p,earX,earZ);
        float t=float(now-c.start), edge=std::min(1.f,18*std::min(t,float(c.end-now)));
        c.mouth=edge*((c.kind==Scream?.91f:.49f)+std::sin(28*t+c.voice)*(c.kind==Scream?.08f:.34f));
    }
    wave();
    int near_=0,far_=0,shaken=0,visible=0;
    for(int i=actors;i--;) {
        auto& a=cast[i];
        if(now-a.at>32 || !adult(a.id,p)) {
            index[a.id]=-1; a=cast[--actors]; if(i<actors) index[a.id]=int16_t(i); continue;
        }
        float d=distance(p,earX,earZ);
        if(a.visible && d<120 && a.event!=Brawl && a.event!=Pop && now-a.at<22) {
            ++visible;
            if(a.state==Running) ++(d<45?near_:far_);
            if(a.state==Shaken || a.state==Mourning) ++shaken;
        }
        answer(a);
    }
    auto level=[&](float& v,int n) {
        float goal=std::min(1.f,n/18.f);
        v=!visible?0:std::clamp(goal,v-1.f/240,v+1.f/42);
    };
    level(bed.near_,now-burst<1?0:near_);level(bed.far_,now-burst<1?0:far_);level(bed.shaken,shaken);
    if(!visible) bed.gasp=bed.scream=-100;
    for(int i=pending;i--;) if(now>=queue[i].due) {
        Cue q=queue[i];
        if(!start(q) && ((q.priority>=9 && now-q.due<1.35) ||
           (q.priority>=6 && now-q.due<.32 && mouth(q.id)))) continue;
        queue[i]=queue[--pending];
    }
}
int sounding(const Cry*& list) {list=live;return count;}
const Cry* mouth(uint32_t id) {
    for(int i=0;i<count;++i) if(live[i].id==id) return live+i;
    return nullptr;
}
const Cry* caption() {
    const Cry* best=nullptr;
    for(int i=0;i<count;++i) {
        auto& c=live[i];
        if(c.line && c.metres<(lines[c.line].quiet?7:24) && (!best || c.metres-c.priority*2<best->metres-best->priority*2)) best=&c;
    }
    return best;
}
const Crowd& crowd() {return bed;}
} }
