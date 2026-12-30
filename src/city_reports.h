// BANG. A shot is an order, never a member of the street's changing shortlist.
#pragma once
#include "city_mix.h"
#include "city_fight.h"
#include "city_answers.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trmod { namespace citymix {
class Reports {
    static constexpr int attack = (8*kRate+999)/1000;
    struct Part {
        const int16_t* pcm = nullptr;
        int frames = 0, wait = 0, protect = 0, smear = 0;
        float at = 0, step = 1, l = 0, r = 0, cut = 1, low = 0;
        float held = 1, hold = 1;                           // a string of fire: how far the rounds after it have pushed this one down
        bool chain = false;
        float read() {
            const int k=int(at);
            if (k>=frames) { pcm=nullptr; return 0; }
            // four points: two would take the crack's edge off
            const float t=at-k, a=pcm[k?k-1:0], b=pcm[k], c=pcm[k+1], d=k+2<frames?pcm[k+2]:c;
            float x=b+.5f*t*(c-a+t*(2*a-5*b+4*c-d+t*(3*(b-c)+d-a)));
            if (smear) {
                x*=.6f;
                if (k>=smear/4) x+=.27f*pcm[k-smear/4];
                if (k>=smear/2) x+=.20f*pcm[k-smear/2];
                if (k>=smear) x+=.12f*pcm[k-smear];
            }
            at+=step;
            low+=cut*(x-low);
            held+=(hold-held)*.0011f;
            return low*held;
        }
    };
    struct Round { Part part[16]; int n=0; unsigned id=0; bool extra=false; bool close=false, enclosed=false; float volume=1; };
    Round queue[32];
    std::atomic<unsigned> put{0}, taken{0};
    Part voices[128];
    unsigned seed=19;
    int elapsed=kRate, burst=0, stunned=0;
    float duck=0, low[2]={}, phase=0, deaf=0, ring=0, press=1;
    static float smooth(float x) { return x*x*(3-2*x); }
    static float bend(float x,float room) {
        const float a=std::abs(x), knee=room*.84f;
        if (a<=knee) return x;
        return std::copysign(knee+(room-knee)*(a-knee)/(a+room-2*knee),x);
    }
    // One trim for the whole direct sound. The first 8 ms bypass both limiters.
    float post(Round& q,unsigned i,float top=1,int span=attack) {  // span: how far the loudest point is looked for
        float head[kRate/20][2]={}, peak=1;
        span=std::min(span,kRate/20);
        for (int j=0;j<q.n;++j) {
            Part v=q.part[j];
            for (int k=v.wait;v.pcm && k<span;++k) {
                float x=v.read();
                head[k][0]+=x*v.l; head[k][1]+=x*v.r;
            }
        }
        for (auto& f:head) for (float x:f) peak=std::max(peak,std::abs(x));
        const float gain=q.volume*std::min(q.close?1.55f*top:1.f,29100.f*top/peak);
        for (int j=0;j<q.n;++j) {
            auto& v=q.part[j];
            v.l*=gain; v.r*=gain; v.protect=attack-v.wait;
        }
        put.store(i+1,std::memory_order_release);
        return gain;
    }
    struct Throw {
        Walls w;
        Part slap;
        unsigned id=0;
        float least=0;                                      // its own echoes are in the take: only walls farther than this answer besides
    } pending[16];
    unsigned serial=0, tick=1, lastTail=~0u;
    int last[7]={};
    uint64_t clock=0, began[32]={};
    unsigned stamp[32]={};
    int space=0;
    using Clock=Walls::Clock;
    Clock::duration spent{};
    float random() { seed=1664525u*seed+1013904223u; return float(seed>>8)/16777216.f; }
    static Part layer(const Bank& bank,int id,unsigned take,float gain,float pan,float pitch,float delay=0,float cut=20000) {
        const Group& g=bank.groups()[id];
        const Clip& c=bank.clip(g.first+take%g.count);
        Part v;
        v.pcm=bank.pcm(c); v.frames=int(c.frames); v.step=pitch*c.rate/kRate;
        v.l=gain*c.gain*std::sqrt(1-.78f*pan); v.r=gain*c.gain*std::sqrt(1+.78f*pan);
        v.wait=int(delay*kRate+.5f); v.cut=cut>=19000?1:1-std::exp(-6.283185f*cut/kRate);
        return v;
    }
    void slap(Round& q,const Throw& t,int from) {
        for (int k=from;k<t.w.count;++k) {
            const Answer& a=t.w.echo[k];
            if (a.path<t.least) continue;
            Part v=t.slap;
            v.wait=int(a.path*(kRate/343.f)+.5f);
            v.l*=a.gain*std::sqrt(1-.90f*a.pan);
            v.r*=a.gain*std::sqrt(1+.90f*a.pan);
            v.cut=1-std::exp(-(v.smear?.39f:1.3f)/(1+a.path/35));
            v.step*=.97f+.05f*random();
            q.part[q.n++]=v;
            if (heard) heard(a);
        }
    }
public:
    void (*heard)(const Answer&)=nullptr;
    // Finish distant returns, with a time budget shared by all shooters.
    void step() {
        ++tick;
        auto limit=Clock::now()+std::chrono::microseconds(72)-spent;
        spent={};
        for (auto& t:pending) if (t.id) {
            if (Clock::now()>=limit) break;
            unsigned i=put.load(std::memory_order_relaxed);
            if (i-taken.load(std::memory_order_acquire)>=28) return;
            Round& q=queue[i%32];
            q.n=0; q.id=t.id; q.extra=true; q.close=false;
            int from=t.w.count;
            for (int k=0;k<4 && t.w.more() && Clock::now()<limit;++k) t.w.further();
            slap(q,t,from);
            if (q.n) put.store(i+1,std::memory_order_release);
            if (!t.w.more()) t.id=0;
            else break;
        }
    }
    bool fire(const Bank& bank,fight::Gun gun,bool left,float volume,bool hers,const Field& field,const float* p) {
        unsigned i=put.load(std::memory_order_relaxed);
        if (i-taken.load(std::memory_order_acquire)>=32) return false;
        Round& q=queue[i%32];
        q.n=0; q.volume=volume; q.id=++serial; q.extra=false;
        Throw& t=pending[serial%16];
        t.least=0;
        const auto start=Clock::now();
        t.w.begin(field,p,hers,start+std::chrono::microseconds(48)-spent);
        const auto& w=t.w;
        auto place=w.field.place;
        q.close=hers || (w.range<12 && !w.shut);
        q.enclosed=w.closed;
        static const char* const names[]={"","pistol","magnum","uzi","shotgun","rifle","service"};
        auto find=[&](const char* part) {
            char name[48];
            std::snprintf(name,sizeof name,"gun_%s_%s",names[gun],part);
            int id=bank.shot(name);
            if (id<0 && gun==fight::ServicePistol) {
                std::snprintf(name,sizeof name,"gun_service_pistol_%s",part);
                id=bank.shot(name);
            }
            return id;
        };
        int blow=find("blow");
        if (blow<0) blow=bank.shot("gun_pistol_blow");
        if (blow<0) { t.id=0; return false; }
        // A shot as it was recorded in such a place, with its own echoes, beats every pile of layers (heard blind, twice).
        static const char* const wholes[]={"street","street","open","tunnel","hall","open"};
        const int whole=find(wholes[place]);
        static constexpr float tops[]={1,.85f,1,.80f,1,.93f,.82f};
        const int n=int(bank.groups()[whole>=0?whole:blow].count);
        unsigned take=unsigned(last[gun]=(last[gun]+1+int(random()*(n-1)))%n);
        float pitch=.966f+.070f*random(), pan=hers?(gun<=fight::Uzis?(left?-.17f:.17f):0):w.side;
        float strength=hers?1:1/(1+w.range/14);
        const float lag=hers?0:w.range/343;
        auto add=[&](int id,float level,float delay=0,float cut=20000,float speed=1) {
            if (id>=0) q.part[q.n++]=layer(bank,id,take,strength*level,pan,pitch*speed,lag+delay,cut);
        };
        int far=bank.shot("echo_far");
        if (far<0) far=bank.shot("tail_street_canyon");
        if (!hers && (w.shut || w.range>33)) {
            const int pop=bank.shot("far_shot_pop"), thud=bank.shot("far_shot_thud");
            add(pop<0?blow:pop,w.shut?1.05f:1.45f,0,w.shut?6200.f:14000.f);
            add(thud<0?blow:thud,.45f,.012f,960,.94f);
            add(far<0?blow:far,.16f,.099f,3600);
        } else if (whole>=0) {
            const bool town=place==Field::Street || place==Field::Square;
            const float air=hers?20000.f:15000/(1+w.range/16);
            add(whole,1,0,air);
            q.part[q.n-1].chain=gun==fight::Uzis || gun==fight::Rifle;
            add(find("mech"),.09f,0,air);
            const int sub=find("sub");
            if (sub>=0) add(sub,gun==fight::Pistols || gun==fight::ServicePistol?.32f:.24f,.0005f,160);
            if (gun==fight::Shotgun) { const int pump=bank.find("reload_pump"); if (pump>=0) add(pump,.32f,.40f,12000,.95f); }
            const int slapId=bank.find("echo_slap");
            t.least=town || place==Field::Open?30.f:1000.f;
            t.slap=layer(bank,slapId<0?blow:slapId,take,strength*.10f,0,pitch,0,5200);
            slap(q,t,0);
        } else {
            bool heavy=gun==fight::Magnums || gun==fight::Shotgun;
            add(blow,heavy?1.12f:1.f);
            add(find("mech"),gun==fight::Uzis?.39f:.26f);
            add(find("crack"),gun==fight::Rifle?.58f:.42f);
            int sub=find("sub");
            add(sub<0?blow:sub,heavy?.69f:.36f,.003f,90);
            if (gun==fight::Shotgun) {
                int pump=bank.shot("reload_pump");
                if (pump<0) pump=find("pump");
                add(pump<0?bank.shot("reload_slide"):pump,.51f,.38f,12000,.9f);
            }
            add(find("near_room"),w.closed?.53f:.17f,.012f,13000);
            static const char* const tails[]={"tail_street_canyon","tail_square","tail_sea_front","tail_tunnel","tail_indoors","tail_square"};
            int tail=bank.shot(tails[place]);
            bool fresh=tick-lastTail>=5 || lastTail==~0u;
            if (fresh) {
                lastTail=tick;
                const float rate=field.decay>0?std::clamp((place==Field::Tunnel?4.3f:1.2f)/field.decay,.65f,1.55f):1;
                add(tail,w.closed?.54f:place==Field::Open?.16f:.37f,.026f,14000,rate);
                if (far!=tail && field.walls) add(far,place==Field::Beach?.32f:.19f,.155f,3600);
            }
            int slapId=bank.shot("echo_slap");
            t.slap=layer(bank,slapId<0?blow:slapId,take,strength,0,pitch);
            if (slapId<0) t.slap.smear=int(bank.clip(bank.groups()[blow].first).rate*.006f);
            slap(q,t,0);
        }
        t.id=w.more()?serial:0;
        const float gain=post(q,i,whole>=0?tops[gun]:1,whole>=0?kRate/20:attack);
        t.slap.l*=gain; t.slap.r*=gain;
        spent+=Clock::now()-start;
        return true;
    }


    void clear() {
        taken.store(put.load());
        std::fill_n(stamp,32,0u);
        for (auto& v:voices) v.pcm=nullptr;
        elapsed=kRate; burst=stunned=space=0; duck=deaf=0; press=1;
    }
    void render(int16_t* out,size_t frames) {
        unsigned i=taken.load(std::memory_order_relaxed), end=put.load(std::memory_order_acquire);

        for (;i!=end;++i) {
            const Round& q=queue[i%32];
            unsigned key=q.id%32;
            if (q.extra && stamp[key]!=q.id) continue;
            if (!q.extra) {
                began[key]=clock+space; stamp[key]=q.id;
                space+=attack+80;
            }
            if (q.close && q.volume>0) {
                burst=elapsed<kRate/5?burst+1:1;
                elapsed=0;
                if (q.enclosed && burst>=3) { stunned=kRate; ring=q.volume; }
            }
            if (q.n && q.part[0].chain) for (Part& v:voices) if (v.pcm && v.chain) v.hold=std::max(.34f,v.hold*.62f);
            for (int j=0;j<q.n;++j) {
                Part* best=voices;
                for (Part& v:voices) {
                    if (!v.pcm) { best=&v; break; }
                    if (v.at>best->at) best=&v;
                }
                *best=q.part[j];
                const uint64_t start=began[key]+best->wait;
                best->wait=start>clock?int(start-clock):0;
            }
        }
        clock+=frames;
        space=std::max(0,space-int(frames));
        taken.store(end,std::memory_order_release);
        bool active=elapsed<kRate || stunned || deaf>.0001f;
        for (auto& v:voices) active|=v.pcm!=nullptr;
        if (!active) return;
        for (size_t pos=0;pos<frames;pos+=kPiece) {
            int n=int(std::min(size_t(kPiece),frames-pos));
            float dry[kPiece][2]={}, tail[kPiece][2]={};
            for (Part& v:voices) if (v.pcm) {
                int from=std::min(n,v.wait);
                v.wait-=from;
                for (int f=from;f<n && v.pcm;++f) {
                    float x=v.read();
                    float* bus=v.protect-- > 0?dry[f]:tail[f];
                    bus[0]+=x*v.l; bus[1]+=x*v.r;
                }
            }
            float peak=1;                                   // many shots at once: turned down together, never bent
            for (int f=0;f<n;++f) for (float x:tail[f]) peak=std::max(peak,std::abs(x));
            const float before=press, to=std::min(1.f,29500.f/peak);
            press=to<press?to:std::min(to,press+(1-press)*n/(.22f*kRate));
            for (int f=0;f<n;++f) {
                const float held=before+(press-before)*float(f+1)/n;
                tail[f][0]*=held; tail[f][1]*=held;
                if (elapsed<220) duck+=std::min(1.f-duck,1.f/220);
                else if (elapsed>4410) duck=1-smooth(std::min(1.f,(elapsed-4410)/39690.f));
                if (elapsed<kRate) ++elapsed;
                deaf+=((stunned>0?std::min(1.f,stunned/18000.f):0)-deaf)*.002f;
                float tone=0;
                if (stunned>0) {
                    --stunned;
                    phase+=.493f;
                    if (phase>6.283185f) phase-=6.283185f;
                    tone=std::sin(phase)*94*ring*deaf;
                }
                for (int h=0;h<2;++h) {
                    auto& s=out[2*(pos+f)+h];
                    low[h]+=.135f*(s-low[h]);
                    float world=(s+deaf*(low[h]-s))*(1-.5533164f*duck);
                    float room=32400-std::abs(dry[f][h]);
                    s=int16_t(dry[f][h]+bend(world+tail[f][h]+tone,room));
                }
            }
        }
    }
};
} }
