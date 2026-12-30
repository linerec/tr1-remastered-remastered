#include "city_hum.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace trmod { namespace hum {
const char *const voices[]={"w1","w2","w3","w4","w5","w6","w7","w8","ow1","ow2",
    "m1","m2","m3","m4","m5","m6","m7","m8","om1","om2","x1","x2","x3","x4"};
const char *const sounds[]={"cough","sneeze","sniff","laugh","giggle","sigh","yawn","hum","whistle","throat","kiss","oof","huh","tut","ring"};
#include "city_hum_words.inl"
const int stories=int(sizeof pieces/sizeof *pieces), words=int(sizeof lines/sizeof *lines);
namespace {
constexpr float M=434;
struct Memory {
    float next=0,seen=-10,hit=-301,aside=0;
    int8_t voice=-1;
    uint8_t strikes=0;
    bool spoke=false;
};
struct Part {
    uint32_t a=None,b=None;
    Kind kind=Solo;
    int piece=-1,line=-1,last=0;
    double start=0,due=0;
    uint32_t reading=0;
    Speech s{};
    Take take;
    bool playing=false,ring=false;
    float x=0,z=0;
};
struct Alarm { float x,z; double until; };
std::vector<Memory> people;
std::vector<int> byKind[Noise];
float told[stories],said[words];
Part cast[Limit];
Group beds[Groups];
Alarm alarms[16];
Lookup lookup;
Pick pick;
Context town;
double now,scan,nextStart,reply;
uint32_t salt,serial,rounds;
bool busy;
float volume;
int level;
uint32_t roll(uint32_t x) {
    x^=salt; x^=x>>16; x*=0x7feb352d; x^=x>>15; x*=0x846ca68b; return x^(x>>16);
}
float dist(float x,float z) { return (x*x+z*z)/(M*M); }
float range(const Person& p) { return dist(p.x-town.x,p.z-town.z); }
bool adult(uint32_t id,Person& p) { return id<people.size() && lookup && lookup(id,p) && p.age>=18; }
bool night() { return town.hour<5 || town.hour>=24; }
float calm(float x,float z) {
    float strength=1;
    for(auto& a:alarms) if(a.until>now && dist(x-a.x,z-a.z)<3600)
        strength=std::min(strength,std::max(0.f,float(now+20-a.until)*.05f));
    return strength;
}
// Only a complete cast can claim a voice. The order of first appearances is the bank's.
struct Casting { int8_t a[Voices],b[Voices]; uint32_t numbers[Voices]; int n; };
Casting roles[words];
int available(uint32_t id,const Person& p,bool contact=false) {
    auto& m=people[id];
    if(now-m.seen>600) m.voice=-1;
    m.seen=float(now);
    int mask=p.woman?0xff:0xff<<10;
    if(p.age>=62) mask=p.woman?3<<8:3<<18;
    else mask|=(1<<(p.woman?22:23)) | (p.age<30?1<<(p.woman?20:21):0);
    if(m.voice>=0) {
        mask&=1<<m.voice;
        if(contact) return mask;
    }
    for(auto& t:cast) if(t.a!=None && t.a!=id && t.b!=id && dist(t.x-p.x,t.z-p.z)<625) {
        if(people[t.a].voice>=0) mask&=~(1<<people[t.a].voice);
        if(t.b!=None && people[t.b].voice>=0) mask&=~(1<<people[t.b].voice);
    }
    return mask;
}
void casts() {
    for(int i=0;i<words;++i) roles[i]={};
    for(int i=0;i<stories;++i) {
        auto& w=pieces[i];
        bool all=w.kind==Pair || w.kind==Greet || w.kind==Phone || w.kind==Box;
        for(int l=w.first;l<w.first+(all?1:w.count);++l) {
            auto& r=roles[l];
            int n[2]={};
            uint32_t numbers[Voices][2]={},roundMask[Voices][2]={};
            for(int k=0;k<2;++k) {
                int8_t* order=k?r.b:r.a;
                int clips[Voices];
                for(int v=0;v<Voices;++v) {
                    int first=-1;
                    numbers[v][k]=~0u;
                    roundMask[v][k]=~0u;
                    for(int j=l;j<(all?w.first+w.count:l+1);++j) if(lines[j].b==bool(k)) {
                        auto rec=pick(v,j,0);
                        int clip=rec.clip;
                        numbers[v][k]&=rec.numbers;
                        roundMask[v][k]&=rec.rounds;
                        if(clip<0) {first=-1;break;}
                        if(first<0) first=clip;
                    }
                    if(first<0) continue;
                    int j=n[k]++;
                    while(j && clips[j-1]>first) {order[j]=order[j-1];clips[j]=clips[j-1];--j;}
                    order[j]=int8_t(v);clips[j]=first;
                }
            }
            Casting result{};
            for(int u=0;u<n[0];++u) {
                int8_t a=r.a[u];
                if(w.kind!=Pair && w.kind!=Greet) {
                    result.a[u]=a;result.numbers[u]=numbers[a][0];++result.n;
                    continue;
                }
                for(int z=0;z<n[1] && result.n<Voices;++z) {
                    int8_t b=r.b[z];
                    uint32_t x=roundMask[a][0],y=roundMask[b][1];
                    if(a==b || (x || y?!(x&y):u!=z)) continue;
                    int h=result.n++;
                    result.a[h]=a;result.b[h]=b;result.numbers[h]=numbers[a][0]&numbers[b][1];
                }
            }
            r=result;
        }
    }
}
bool noise(Part& t,const Person& p) {
    int mask=available(t.a,p,t.kind>=Bump && t.kind<Noise);
    for(int i=0;i<Voices;++i) {
        int v=int((roll(t.a)+i)%Voices);
        if((mask&(1<<v)) && pick(v,t.line,0).clip>=0) {
            people[t.a].voice=int8_t(v);return true;
        }
    }
    return false;
}
Mask conditions(const Person& p,const Person* q) {
    Mask f=town.weather|town.place|p.place|bit(p.woman?Woman:Man)|bit(p.seated?Sit:p.walking?Walk:Stand);
    if(p.age<30) f|=bit(Young);
    if(p.age>=62) f|=bit(Old);
    if(q) f|=p.relation|bit(p.woman!=q->woman?Mixed:p.woman?Women:Men);
    if(town.day==0 || town.day==6) f|=bit(town.day?Sat:Sun);
    if(!(f&bit(Rain))) f|=bit(Dry);
    return f|bit(town.hour<6 || town.hour>=22?Night:town.hour<12?Am:town.hour<18?Pm:Eve);
}
bool choose(Part& t,Kind k,const Person& p,const Person* q) {
    auto& pool=byKind[k];
    if(pool.empty()) return false;
    bool contact=k==Bump || k==Hard || k==Again || k==Enough || k==Spill;
    int a=available(t.a,p,contact),b=q?available(t.b,*q):0;
    if(!a && contact) a=p.age>=62?(p.woman?3<<8:3<<18):(p.woman?0xff:0xff<<10);
    if(!a || (q && !b)) return false;
    Mask f=conditions(p,q);
    uint32_t r=roll(t.a+serial+rounds);
    int best=-1;
    int8_t va=-1,vb=-1;
    for(size_t i=0;i<pool.size() && best!=1;++i) {
        int idx=pool[(r+i)%pool.size()];
        auto& w=pieces[idx];
        if((w.yes&f)!=w.yes || (w.no&f) || (k<Bump && told[idx]>now)) continue;
        if(night() && k<Bump && (!(w.yes&bit(Night)) || (k!=Pair && k!=Solo && k!=Call))) continue;
        int rank=((w.yes|w.no)!=0)==((r&3)!=0)?1:0;
        if(rank<=best) continue;
        bool all=q || k==Phone || k==Box;
        for(int j=0;j<(all?1:w.count) && rank>best;++j) {
            int l=w.first+(all?0:int((r+j)%w.count));
            if(k>=Bump && said[l]>now) continue;
            auto& order=roles[l];
            for(int h=0;h<order.n;++h) {
                int z=int((r+h)%order.n);
                if(!(a&(1<<order.a[z])) || (q && (!(b&(1<<order.b[z])) || order.a[z]==order.b[z]))) continue;
                uint32_t mask=order.numbers[z];
                if(!mask) continue;
                unsigned count=0,number=0;
                for(uint32_t left=mask;left;left&=left-1) ++count;
                unsigned nth=roll(r+73)%count;
                while(nth) {mask&=mask-1;--nth;}
                while(!(mask&1)) {++number;mask>>=1;}
                t.reading=0x80000000u|number;
                va=order.a[z];vb=order.b[z];
                t.kind=k;t.piece=idx;t.line=l;t.last=all?w.first+w.count:l+1;best=rank;break;
            }
        }
    }
    if(best<0) return false;
    people[t.a].voice=va;
    if(q) people[t.b].voice=vb;
    return true;
}
double pause(const Part& t) {
    int line=t.line;
    Kind kind=t.kind;
    if(line<0 || kind>=Bump) return 0;
    float sec=pick(people[lines[line].b?t.b:t.a].voice,line,t.reading).pause;
    if(sec>=0) return sec;
    sec=lines[line].pause;
    if(sec>=0) return sec;
    uint32_t r=roll(serial+line);
    return kind==Phone || kind==Box?.8+.01*(r%321):.08+.01*(r%28);
}
bool begin(Part& t) {
    uint32_t id=t.line>=0 && lines[t.line].b?t.b:t.a;
    Person p;
    if(!adult(id,p)) return false;
    int v=people[id].voice;
    t.take=pick(v,t.line,t.reading?t.reading:roll(serial+id));
    if(t.take.clip<0) return false;
    if(t.kind==Box && !p.box) return false;
    float amp=t.kind==Call || t.kind==Vendor?2.512f:t.kind==Noise?.68f:1.f;
    t.s={id,++serial,v,t.take.clip,t.piece,t.line,t.kind,{p.x,p.y,p.z},0,amp,now,now+t.take.duration};
    t.playing=true;
    if(t.line>=0 && t.kind>=Bump) said[t.line]=float(now+301);
    return true;
}
void advance(Part& t) {
    Person a,b;
    if(!adult(t.a,a) || range(a)>484 || (t.kind<Bump && (a.busy || a.indoors!=town.indoors)) || (t.kind==Box && !a.box) ||
        (t.b!=None && (!adult(t.b,b) || b.busy || range(b)>484 ||
         dist(a.x-b.x,a.z-b.z)>(t.kind==Greet?49:10)))) {t={};return;}
    t.x=a.x;t.z=a.z;
    bool protest=false;
    if(t.playing && t.kind==Pair && t.line+1<t.last && lines[t.line+1].b!=lines[t.line].b) {
        const auto* en=lines[t.line+1].en;
        bool natural=pick(people[lines[t.line+1].b?t.b:t.a].voice,t.line+1,t.reading).pause>=0;
        protest=!natural && ((en[0]=='N' && en[1]=='o') || (en[0]=='B' && en[1]=='u' && en[2]=='t'));
    }
    if(t.ring && now>=t.s.end) {
        t.ring=t.playing=false;
        t.due=now+.24+pause(t);
    }
    if(t.playing && now>=t.s.end-(protest?.1:0)) {
        t.playing=false;
        if(++t.line>=t.last || t.s.line<0) {t={};return;}
        t.due=now+(protest?0:pause(t));
    }
    if(!t.playing && now>=t.due) {
        if(!begin(t)) {t={};return;}
    }
    if(!t.playing) return;
    auto& s=t.s;
    const Person& p=s.id==t.a?a:b;
    s.p[0]=p.x;s.p[1]=p.y;s.p[2]=p.z;
    if(t.kind==Box) {
        float dx=town.x-p.x,dz=town.z-p.z;
        s.open=dist(dx,dz)<4 && dx*std::sin(p.yaw)+dz*std::cos(p.yaw)<-.55f*std::hypot(dx,dz);
    }
    int j=int((now-s.start)*50);
    s.mouth=!t.ring && t.take.curve && j<t.take.samples?t.take.curve[j]/255.f:0;
}
bool ready(uint32_t id,const Person& p) {
    return !p.busy && p.indoors==town.indoors && !engaged(id) && (!busy || range(p)>=25) &&
        !(p.place&bit(Church)) && calm(p.x,p.z)*1000>roll(rounds+id)%1000;
}
bool invite(Part& slot,uint32_t id,const Person& p,const uint32_t* ids,int n) {
    if (reply_busy()) return false;
    Part t;
    t.a=id;t.x=p.x;t.z=p.z;t.start=now;
    auto& m=people[id];
    Person b;
    bool found=false;
    if(now>=m.next) {
        if(p.box) found=choose(t,Box,p,nullptr);
        else if(p.vendor) found=choose(t,Vendor,p,nullptr);
        else if(!p.hurry) {
            if(p.company!=None && p.company!=id && adult(p.company,b) && ready(p.company,b) &&
               people[p.company].next<=now && range(b)<=484 && dist(p.x-b.x,p.z-b.z)<8) {
                for(auto& u:cast) if(u.b!=None && dist(u.x-p.x,u.z-p.z)<9) return false;
                t.b=p.company;
                found=choose(t,Pair,p,&b);
                if(!found) t.b=None;
            }
            if(!found && p.age<62 && !p.seated && (p.telephone || (p.company==None &&
               roll(id+711)%16<1u+unsigned(p.business)+unsigned(p.age<30 && (p.place&bit(High))))))
                found=choose(t,Phone,p,nullptr);
            if(!found && p.company==None && p.walking && !(roll(id+rounds)%6)) {
                for(int j=0;j<std::min(n,32);++j) {
                    int i=int((j+roll(id+rounds))%n);
                    if(ids[i]==id || !adult(ids[i],b) || b.company!=None || !b.walking ||
                       dist(b.x-p.x,b.z-p.z)>9 || std::cos(b.yaw-p.yaw)>-.3f ||
                       people[ids[i]].next>now || !ready(ids[i],b)) continue;
                    t.b=ids[i];found=choose(t,Greet,p,&b);
                    if(!found) t.b=None;
                    break;
                }
            }
            if(!found && p.company==None && roll(id+rounds)%4==0)
                found=choose(t,roll(id)%5?Solo:Call,p,nullptr);
        }
    }
    if(found) {
        told[t.piece]=float(now+1500);
        m.next=float(now+360);
        if(t.b!=None) people[t.b].next=m.next;
        t.due=now+pause(t);
        if(t.kind==Phone && roll(id+rounds)%4==0) {
            int first=t.line;
            t.line=-1-Ring;
            t.ring=begin(t);
            t.line=first;
        }
    } else {
        if(night() || p.box || p.vendor || m.aside>now || roll(id+rounds)%73) return false;
        static const Sound small[]={Cough,Sneeze,Laugh,Giggle,Sigh,Yawn,Hum,Huh,Throat,Tut};
        t.kind=Noise;t.line=-1-small[roll(id+rounds*7)%10];
        if(!noise(t,p)) return false;
    }
    m.aside=float(now+15+roll(id+rounds)%26);
    slot=t;return true;
}
void gather(const uint32_t* ids,int n) {
    struct Sum { float x,y,z,companions; int n; } sums[Groups]{};
    int total=0;
    Part* slot=nullptr;
    int active=0;
    for(auto& t:cast) {
        if(t.a==None) slot=&t;
        else ++active;
    }
    bool offer=slot && active<(night()?1:2*level+1) && now>=nextStart;
    int first=n?int(roll(++rounds)%n):0;
    for(int i=0;i<n;++i) {
        uint32_t id=ids[(first+i)%n];
        Person p;
        if(!adult(id,p) || p.busy || p.indoors!=town.indoors || (p.place&bit(Church))) continue;
        float d=range(p);
        if(d>3600 || !calm(p.x,p.z)) continue;
        auto& m=people[id];
        bool arrived=now-m.seen>1;
        if(now-m.seen>600) m.voice=-1;
        m.seen=float(now);
        if(offer && d<=484 && (d>=196 || arrived || now<2) && ready(id,p) && invite(*slot,id,p,ids,n)) {
            offer=false;nextStart=now+(night()?24:.29+.001*(roll(rounds)%570));
        }
        if(d<49 || night()) continue;
        ++total;
        int best=-1,freeSlot=-1;
        float least=1e10f;
        for(int j=0;j<Groups;++j) {
            auto& g=beds[j];
            if(!g.people && !sums[j].n && !g.gain) {freeSlot=j;continue;}
            float r=dist(g.p[0]-p.x,g.p[2]-p.z);
            if(r<least) {best=j;least=r;}
        }
        if(least>16*16 && freeSlot>=0) {
            best=freeSlot;
            beds[best]={{p.x,p.y,p.z},0,0,p.indoors};
        }
        auto& s=sums[best];
        ++s.n;s.x+=p.x;s.y+=p.y;s.z+=p.z;
        if(p.company!=None || !p.walking) ++s.companions;
    }
    for(int j=0;j<Groups;++j) {
        auto& g=beds[j];
        auto& s=sums[j];
        float goal=0;
        if(s.n) {
            float a[]={s.x/s.n,s.y/s.n,s.z/s.n};
            float step=std::min(.18f,.75f/std::sqrt(.01f+dist(a[0]-g.p[0],a[2]-g.p[2])));
            for(int k=0;k<3;++k) g.p[k]+=step*(a[k]-g.p[k]);
            if(total>3 && s.n>=3) goal=std::min(1.f,std::sqrt(s.n/30.f))*(.55f+.45f*s.companions/s.n)
                *calm(g.p[0],g.p[2]);
        }
        g.gain=std::clamp(goal,g.gain-.09f,g.gain+.055f);
        if(goal>0) g.people=s.n;
        if(!g.gain) g={};
    }
}
}
void reset(int citizens,uint32_t seed,Lookup fn) {
    people.assign(citizens,Memory{});
    for(auto& v:byKind) v.clear();
    for(int i=0;i<stories;++i) byKind[pieces[i].kind].push_back(i);
    std::fill_n(told,stories,0.f);std::fill_n(said,words,0.f);
    for(auto& t:cast) t={};
    for(auto& g:beds) g={};
    for(auto& a:alarms) a={};
    salt=seed;lookup=fn;now=scan=nextStart=reply=0;rounds=serial=0;busy=false;volume=1;level=setting.load();
}
void recordings(Pick fn) { if(fn!=pick) {pick=fn;if(pick) casts();} }
void duck(bool b) { busy=b; }
void cut(float x,float z) {
    Alarm* slot=alarms;
    for(auto& a:alarms) {
        if(a.until>now && dist(x-a.x,z-a.z)<4) {slot=&a;break;}
        if(a.until<slot->until) slot=&a;
    }
    *slot={x,z,now+60};
    for(auto& t:cast) if(t.a!=None && (dist(t.x-x,t.z-z)<3600 ||
        (t.playing && dist(t.s.p[0]-x,t.s.p[2]-z)<3600))) t={};
    for(auto& g:beds) if(dist(g.p[0]-x,g.p[2]-z)<3600) g={};
}
void step(float dt,const Context& c,const uint32_t* ids,int n) {
    town=c;now+=dt;level=std::clamp(setting.load(),0,3);
    volume=std::clamp(volume+(busy?-1.10663f:.27666f)*dt,.446684f,1.f);
    if(!pick || !level) {
        for(auto& t:cast) t={};
        for(auto& g:beds) g={};
        return;
    }
    for(auto& t:cast) if(t.a!=None) advance(t);
    // Walkers can bring two independent casts into the same doorway.
    for(int i=0;i<Limit;++i) for(int j=0;j<i;++j) {
        auto& a=cast[i];auto& b=cast[j];
        if(a.a==None || b.a==None) continue;
        float d=dist(a.x-b.x,a.z-b.z);
        if(d>=625) continue;
        auto same=[&](uint32_t id) {
            int v=people[id].voice;
            return v>=0 && (v==people[b.a].voice || (b.b!=None && v==people[b.b].voice));
        };
        if(!same(a.a) && !(a.b!=None && same(a.b)) && !(a.b!=None && b.b!=None && d<9)) continue;
        int priorityA=(a.kind>=Bump && a.kind<Noise)?2:a.kind==Noise?0:1;
        int priorityB=(b.kind>=Bump && b.kind<Noise)?2:b.kind==Noise?0:1;
        if(priorityA>priorityB || (priorityA==priorityB && a.start<b.start)) b={};else a={};
    }
    if(c.quiet || (c.place&bit(Church))) {
        for(auto& t:cast) if(t.kind<Bump || t.kind==Noise) t={};
        for(auto& g:beds) g={};
    } else if(now>=scan) {scan=now+.22;gather(ids,n);}
}
// JOY q_folk. A simultaneous second bump still counts, but it cannot
// speak over the first or take a second route through the subtitles.
bool reply_busy(bool reserve) {
    if (now<reply) return true;
    for (const auto& t:cast) if (t.a!=None && t.kind>=Bump && t.kind<Noise && t.playing) return true;
    if (reserve) reply=now+12;
    return false;
}
bool answer(uint32_t id,Kind k,int* strikes) {
    Person p;
    if(!pick || !level || k<Bump || k>=Noise || !adult(id,p) || !calm(p.x,p.z)) return false;
    auto& m=people[id];
    bool touch=k==Bump || k==Hard || k==Spill;
    Kind original=k;
    if(touch) {
        if(now-m.hit>=300) m.strikes=0;
        m.hit=float(now);
        if(m.strikes<3) ++m.strikes;
        if(strikes) *strikes=m.strikes;
        if(m.strikes>1) k=m.strikes==2?Again:Enough;
    } else if(now<reply || m.spoke || busy || town.quiet || night() || engaged(id) || p.busy) return false;
    if (reply_busy()) return false;
    Part t;
    t.a=id;t.x=p.x;t.z=p.z;t.start=now;
    if(!choose(t,k,p,nullptr) && !(touch && original!=k && choose(t,original,p,nullptr)) &&
        !(touch && original!=Bump && choose(t,Bump,p,nullptr))) {
        if(!touch) return false;
        t.line=-1-Oof;t.kind=k;
        if(!noise(t,p)) return false;
    }
    if(!begin(t)) return false;
    // A direct reply owns its voice even if a second cast walked into range.
    for(auto& u:cast) if(u.a!=None && dist(p.x-u.x,p.z-u.z)<625 &&
        (people[u.a].voice==m.voice || (u.b!=None && people[u.b].voice==m.voice))) u={};
    Part* slot=cast;
    float farthest=-1;
    for(auto& u:cast) {
        if(u.a==id || u.b==id) {slot=&u;break;}
        float d=u.a==None?1e9f:dist(u.x-town.x,u.z-town.z)+(u.kind<Bump || u.kind==Noise?500.f:0.f);
        if(d>farthest) {slot=&u;farthest=d;}
    }
    *slot=t;
    reply=now+12;
    if(!touch) m.spoke=true;
    return true;
}
bool enough(uint32_t id) {
    return id<people.size() && people[id].strikes>=3 && now-people[id].hit<.2;
}
bool engaged(uint32_t id) {
    if(id!=None) for(auto& t:cast) if(t.a==id || t.b==id) return true;
    return false;
}
bool role(uint32_t id,Role& r) {
    for(auto& t:cast) if(t.a!=None && (id==t.a || id==t.b)) {
        r={};r.other=t.a==id?t.b:t.a;
        r.reply=t.kind>=Bump && t.kind<Noise;
        r.phone=t.kind==Phone || t.kind==Box;
        r.box=t.kind==Box;
        r.elapsed=float(now-t.start);
        r.stop=t.kind==Phone && r.elapsed>4 && std::fmod(r.elapsed,11.f)>8.8f;
        r.talks=t.playing && !t.ring && t.s.id==id;
        if(r.talks) r.mouth=t.s.mouth;
        else if(t.b!=None && t.s.key) {
            r.laughs=t.s.line>=0 && lines[t.s.line].laugh && now>t.s.end-.45;
            r.elapsed=float(now-t.s.start);
            r.nods=r.elapsed>.45f && r.elapsed<1.42f;
        }
        return true;
    }
    return false;
}
int sounding(const Speech*& list) {
    static Speech out[Limit];
    int n=0;
    for(auto& t:cast) if(t.playing) out[n++]=t.s;
    list=out;return n;
}
const Group* groups() { return beds; }
float master() { return volume*(level==3?1.f:level==2?.8f:level==1?.6f:0.f); }
} }
