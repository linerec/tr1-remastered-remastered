// JOY toys. One 30 Hz step. The drawing thread gets a copy of nearby transforms.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "toys.h"
#include "hill.h" // JOY grid
#if !defined(TOYS_OFFLINE) || defined(BEACON_TEST)
#define WITH_BEACON
#include "beacon.h" // JOY beacon
#endif
#include "wonders.h" // JOY wonder
#include "nights.h" // JOY night
#include "winter.h" // JOY winter
#include "year_air.h" // JOY winter
#include "lures.h" // JOY lure
#include "zip.h" // JOY hill
#include "ropeway.h" // JOY rope
#include "city_data.h"
#include "city_physics.h"
#include "city_walls.h"
#include "city_climb.h"
#include <algorithm>
#include <mutex>
#ifndef TOYS_OFFLINE
#include "city_folk_joy.h" // JOY folk
#include "city_gl.h"
#include "common.h"
#include "game_tr1.h"
#include "year.h"
#include "weather.h"
#include "action_key.h"
#include "lara_moves.h"
#include "lever_hand.h"
#include "kept_file.h"
#include "city_sound.h"
#include "feelsound.h" // JOY sound
#include "city_wild_slide.h"
#include "city_bench.h"
#endif

namespace trmod { namespace toys {
namespace {
constexpr float M=434, rate=M/30, rad=.01745329252f, pi=180*rad;
P operator+(P a,P b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
P operator-(P a,P b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
P operator*(P a,float s) { return {a.x*s,a.y*s,a.z*s}; }
float dot(P a,P b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
P cross(P a,P b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
P flat(P a) { return {a.x,0,a.z}; }
P up(float n) { return {0,n,0}; }
P right(P a) { return {a.z,0,-a.x}; }
P dir(float a) { return {sinf(a),0,cosf(a)}; }
float length(P a) { return sqrtf(dot(a,a)); }
float dist(P a) { return length(flat(a)); }
P unit(P a) { return a*(1/fmaxf(.001f,length(a))); }
P mix(P a,P b,float f) { return a+(b-a)*f; }
float clip(float f,float a=0,float b=1) { return fminf(b,fmaxf(a,f)); }
float smooth(float f) { f=clip(f); return f*f*(3-2*f); }
P vec(const float* p) { return {p[0],p[1],p[2]}; }
struct State {
    P centre, at, delta, axis;
    float radius=0, angle=0, press=0, turn=0, extra=0, omega=0, ground=0, stop=0, from=0;
    bool station=false;
    int winterDay=-1; // JOY winter. at and angle keep the parked runner.
    double start=0, event=-1e9, last=-1e9;
    bool called=false, open=false, gone=false, relay=false;
};
struct Rider {
    P p,axis,velocity;
    int id=-1, age=0, ignore=-1, cooldown=0, buffer=0, last=-1, under=-1;
    int cab=-1; P drift;        // JOY rope: the cabin's floor or roof she moves with, in the air too; how far it takes her a step
    uint32_t leg=0;
    float along=0, speed=0, lean=0, offset=0, angle=0, omega=0;
    bool high=false, departed=false;
} her;
Table book;
std::vector<State> states;
std::vector<int> active;
// What a citizen can walk into, in squares of eight blocks round her, made once a tick: a thousand people ask, each about the one
// or two things beside him instead of about every one of them.
struct Meets {
    enum { Side=20 };
    std::vector<int> cell[Side*Side];
    float x0=0, z0=0;
    bool stale=true;
} meets;
double now=0;
float wallHour=0;
const Tpt& pt(const Toy& t,uint32_t j=0) { return book.point[t.first+j]; }
P point(const Toy& t,uint32_t j=0) { return vec(pt(t,j).p); }
const Toy& toy(int i) { return book.row[i]; }
bool is(int i,int kind) { return unsigned(i)<book.count && toy(i).kind==kind; }
bool cable(const Toy& t) { return t.kind==LIFT && (t.flags&CABLE); } // JOY rope
rope::V metre(P p) { return {p.x/M,p.y/M,p.z/M}; }
static_assert(sizeof(rope::Point)==sizeof(Tpt),"one and the same rows");
bool dirty=false;
#ifndef TOYS_OFFLINE
void restore();
void publish();
void cue(int i,P p,int event);
#else
void cue(int,P,int) {}
#endif
#include "toys_mend2.inl" // JOY mend2
constexpr double openTime=.55;
void trigger(int i,double when,bool restoring=false) {
    for (size_t n=0;unsigned(i)<book.count && n<book.count;++n) {
        State& s=states[i];
        const Toy& t=toy(i);
        if (s.called && (t.kind==WAY || t.flags&KEPT || s.start==when)) break;
        s.called=true; s.start=when;
        if (t.kind==LIFT && (t.flags&BYDAY)) {
            const auto* v=t.v;
            s.stop=wallHour<v[6]?v[6]:wallHour<v[7]?v[7]:wallHour<v[8]?v[8]:24+v[6];
            s.from=wallHour<v[7]?clip((wallHour-v[6])/fmaxf(.01f,v[7]-v[6])):clip((v[8]-wallHour)/fmaxf(.01f,v[8]-v[7]));
        }
        if (t.kind==BREAK) s.event=when;
        if (t.flags&KEPT || t.kind==WAY) dirty=true;
        if (!restoring && t.kind==WAY && is(t.link,WAY)) {
            s.relay=true;
            break;
        }
        i=t.link;
    }
}
P platform(const Toy& t,State& s,double clock,float hour) {
    const float end=pt(t,t.count-1).w, wait=fmaxf(0,t.v[3]);
    float f=float(fmod(fmax(0.,clock),fmaxf(.01f,(end+wait)*(t.v[4]?1:2))));
    const bool reverse=f>end+wait;
    if (reverse) f=end+2*wait-(f-end-wait);
    f=clip(f-wait,0,end);
    if (t.flags&BYDAY) {
        const float* v=t.v;
        if (s.called && hour>=s.stop) s.called=false;
        const float progress=hour<v[7]?clip((hour-v[6])/fmaxf(.01f,v[7]-v[6])):clip((v[8]-hour)/fmaxf(.01f,v[8]-v[7]));
        f=s.called?clip(s.from*end+float(clock),0,end):progress*end;
    }
    s.station=f<=0 || (!t.v[4] && f>=end);
    // Ease at the stops, leave the timed intermediate marks alone.
    const float e=fminf(end*.22f,.4f);
    if (e>0 && f<e) f=f*f*(2-f/e)/e;
    if (e>0 && end-f<e) { const float r=end-f; f=end-r*r*(2-r/e)/e; }
    uint32_t j=1;
    while (j+1<t.count && pt(t,j).w<f) ++j;
    const float u=(f-pt(t,j-1).w)/(pt(t,j).w-pt(t,j-1).w);
    s.angle=t.v[2]*rad;
    if (t.v[2]==999) {
        const auto tangent=[&](uint32_t k) { return unit(flat(point(t,k)-point(t,k-1))); };
        P d=tangent(j);
        if (u<.5f && (j>1 || t.v[4]))
            d=mix(d,tangent(j>1?j-1:t.count-1),.5f*smooth(1-2*u));
        if (u>=.5f && (j+1<t.count || t.v[4]))
            d=mix(d,tangent(j+1<t.count?j+1:1),.5f*smooth(2*u-1));
        s.angle=atan2f(d.x,d.z)+(reverse && !t.v[4]?pi:0);
    }
    return mix(point(t,j-1),point(t,j),u);
}
P pivot(const Toy& t) {
    const int lift=int(t.v[3]);
    return point(t)+(is(lift,LIFT) ? states[lift].at-point(toy(lift)) : P{});
}
P grip(const Toy& t,const State& s) {
    const P rest=point(t,1)-point(t);
    const P axis=right(s.axis);
    return pivot(t)+rest*cosf(s.angle)-cross(axis,rest)*sinf(s.angle)+axis*(dot(axis,rest)*(1-cosf(s.angle)));
}
struct Deck {
    P p,axis;
    float half=0, f=0, side=0;
    uint32_t leg=0;
};
bool line(const Toy& t,P p,Deck& d,float extra) {
    float best=1e30f;
    for (uint32_t j=0;j+1<t.count;++j) {
        P a=point(t,j),b=point(t,j+1),v=flat(b-a);
        const float u=clip(dot(v,p-a)/fmaxf(1,dot(v,v)));
        const P q=mix(a,b,u);
        const float w=t.kind==TILT?t.v[0]*M:t.kind==WAY?(t.v[1]>0?t.v[1]:.64f)*M:pt(t,j).w*(1-u)+pt(t,j+1).w*u;
        const float gap=dist(p-q),score=gap+.1f*fabsf(q.y-p.y);
        if (score>=best || gap>w+extra || fabsf(dot(unit(v),p-q))>extra+18) continue;
        best=score; d={q,unit(b-a),w,u,dot(right(unit(v)),p-q),j};
    }
    return best<1e29f;
}
bool surface(int i,P p,Deck& d,float extra=0) {
    const auto& t=toy(i);
    const State& s=states[i];
    const P a=point(t),b=point(t,1);
    const float* v=t.v;
    d.p=a;
    switch (t.kind) {
    case WAY:
        if (!s.called || v[0]!=-1 || now-s.start<openTime) return false;
        return line(t,p,d,extra);
    case CHUTE: case BELT: return line(t,p,d,extra);
    case TILT:
        if (!line(t,p,d,extra)) return false;
        d.p.y+=(d.f-.5f)*dist(b-a)*sinf(s.angle);
        return true;
    case SPRING: case BREAK: {
        if (s.gone) return false;
        bool inside=false;
        for (uint32_t j=0,k=t.count-1;j<t.count;k=j++) {
            const P u=point(t,k),r=point(t,j);
            if ((u.z>p.z)!=(r.z>p.z) && p.x<(r.x-u.x)*(p.z-u.z)/(r.z-u.z)+u.x) inside=!inside;
        }
        if (!inside) return false;
        const P n=cross(b-a,point(t,2)-a);
        if (fabsf(n.y)>1) d.p.y-=(n.x*(p.x-a.x)+n.z*(p.z-a.z))/n.y;
        d.p.y-=s.press;
        return true;
    }
    case LIFT:
        d.p=s.at; d.axis=dir(s.angle);
        if (cable(t)) { // JOY rope. It hangs, so it leans.
            if (dist(p-s.at)>v[9]*M+extra) return false;
            d.p.y=rope::Line::level({s.at.x,s.at.y,s.at.z},rope::line().cabin[size_t(v[8])].hang,p.x,p.z);
            return true;
        }
        if (v[9]>0) return dist(p-s.at)<=v[9]*M+extra;
        return fabsf(dot(p-s.at,d.axis))<=v[0]*M+extra && fabsf(dot(p-s.at,right(d.axis)))<=v[1]*M+extra;
    case SPIN: return dist(p-a)<=dist(b-a)+extra;
    case SOFT:
        d.p.y=fmaxf(a.y,b.y)-s.press;
        return fabsf(2*p.x-a.x-b.x)<=fabsf(b.x-a.x)+2*extra && fabsf(2*p.z-a.z-b.z)<=fabsf(b.z-a.z)+2*extra;
    default: return false;
    }
}
P travel(int i,P p,const Deck& d) {
    const Toy& t=toy(i);
    const auto& s=states[i];
    if (!s.open) return {};
    if (t.kind==LIFT) {
        const P r=flat(p-s.at+s.delta);
        return s.delta+r*(cosf(s.turn)-1)+right(r)*sinf(s.turn);
    }
    if (t.kind==BELT) return d.axis*(t.v[0]*rate);
    if (t.kind==SPIN) {
        const P r=flat(p-point(t));
        return r*(cosf(s.turn)-1)+right(r)*sinf(s.turn);
    }
    return {};
}
}
void load(Sections get) {
#ifdef WITH_BEACON
    beacon::load(get); // JOY beacon
#endif
    her={}; active.clear(); states.clear(); now=0; dirty=false;
    rope::line().clear(); // JOY rope
    book.bind(get);
    pickup.bind(); // JOY mend2
    states.resize(book.count); active.reserve(book.count);
    size_t size=0;
    const auto* height=book.count?static_cast<const int16_t*>(get("HGHT",size)):nullptr;
    const int pitch=height ? int(sqrt(double(size/2))) : 0;
    Hill hill;
    size_t nh=0;
    const void* patch=height ? get("HILL",nh) : nullptr;
    hill.load(patch,nh,(pitch-1)/2);
    for (int i=0;i<int(book.count);++i) {
        const Toy& t=toy(i);
        State& s=states[i];
        s.at=point(t);
        if (cable(t)) { // JOY rope. All cabins go one way; each has its own time.
            auto& line=rope::line();
            line.add(unsigned(t.v[8]),t.v[6],t.v[7],reinterpret_cast<const rope::Point*>(&pt(t)),int(t.count)); // JOY hill
            s.centre=s.at; s.radius=t.v[1]*M; s.axis={0,0,1};
            continue;
        }
        for (uint32_t j=0;j<t.count;++j) s.centre=s.centre+point(t,j)*(1.f/t.count);
        for (uint32_t j=0;j<t.count;++j) s.radius=fmaxf(s.radius,dist(point(t,j)-s.centre));
        if (t.kind==LIFT) {
            s.radius+=M*fmaxf(t.v[9],t.v[0]+t.v[1]);
            if (hill.inside(s.at.x/512,s.at.z/512)) s.ground=hill.at(s.at.x,s.at.z);
        else if (height && pitch>1 && size==size_t(pitch)*pitch*2)
                s.ground=float(height[int(clip(s.at.x/512,0,float(pitch-1)))*pitch+int(clip(s.at.z/512,0,float(pitch-1)))]);
        }
        if (t.kind==CHUTE || t.kind==BELT)
            for (uint32_t j=0;j<t.count;++j) s.radius=fmaxf(s.radius,dist(point(t,j)-s.centre)+pt(t,j).w);
        if (t.kind==SPIN) { s.centre=s.at; s.radius=dist(point(t,1)-s.at); }
        s.axis={0,0,1};
    }
    for (int i=0;i<int(book.count);++i) if (is(i,SWING) && is(int(toy(i).v[3]),LIFT)) {
        const auto& lift=states[int(toy(i).v[3])];
        states[i].radius+=dist(lift.centre-lift.at)+lift.radius;
    }
#ifndef TOYS_OFFLINE
    const void* wire=get?get("ZIPW",size):nullptr; // JOY hill
    zip::load(wire,size);
    wonders::open(get,book); // JOY wonder
    nights::open(get,book); // JOY night
    lures::open(get,book); // JOY lure
    city::folk::open(book); // JOY folk
    restore();
    publish();
#endif
}
bool start(const char* name) {
    for (int i=0;i<int(book.count);++i) if (!strcmp(name,toy(i).name)) { trigger(i,now); return true; }
    return false;
}
void advance(P focus,double seconds,float hour,int day) {
#ifdef WITH_BEACON
    beacon::advance(focus,day); // JOY beacon
#endif
    now=seconds; meets.stale=true;
    const bool lying=year::cover(day,hour)>.18f; // JOY winter
    active.clear();
    auto& line=rope::line(); // JOY rope
    line.tick(now,{focus.x,focus.y,focus.z});
    for (int i=0;i<int(book.count);++i) {
        auto& s=states[i];
        const Toy& t=toy(i);
        const auto* v=t.v;
        if (cable(t)) { // JOY rope
            if (!line.route.row) continue;
            const int k=int(v[8]);
            const auto to=line.middle(k,v[7]), from=line.middle(k,v[7],true);
            const auto& c=line.cabin[size_t(k)];
            s.at=s.centre={to.x,to.y,to.z}; s.delta={to.x-from.x,to.y-from.y,to.z-from.z};
            s.angle=rope::Line::yaw(c.now); s.turn=remainderf(s.angle-rope::Line::yaw(c.was),2*pi);
            s.open=true; s.last=now;
            if (dist(focus-s.at)<120*M) active.push_back(i);
            continue;
        }
        // Finish a chain even if its first span is out of sight.
        if (s.relay && now>=s.start+openTime) {
            s.relay=false;
            trigger(t.link,s.start+openTime);
        }
        if (t.kind==LIFT && (t.flags&BYDAY) && s.called && hour<wallHour) s.stop-=24;
        if (dist(focus-s.centre)>120*M+s.radius && i!=her.id) continue;
        // JOY winter. One list for the picture, floor, walls, holds and contact.
        if (((t.flags&winter::fair) && !winter::open(day)) || ((t.flags&winter::snow) && !lying)) {
            if (i==her.id || i==her.under) her={};
            s.open=false;
            continue;
        }
        if ((t.flags&winter::sled) && s.winterDay!=day && her.id!=i) { // JOY winter
            s.at=point(t); s.winterDay=day; s.gone=false;
            const P d=point(t,1)-s.at;
            s.angle=atan2f(d.x,d.z); s.extra=atan2f(-d.y,dist(d));
        }
        active.push_back(i);
        const bool hours=t.hour[0]<=t.hour[1] ? hour>=t.hour[0] && hour<t.hour[1] : hour>=t.hour[0] || hour<t.hour[1];
        s.open=(hours || ((t.flags&NIGHT) && (hour>=20 || hour<6)) || her.id==i || her.under==i) &&
               (!(t.flags&CALLED) || (t.flags&BYDAY) || s.called);
        // JOY ups. A self-starting chair waits at its berth between round trips.
        if (t.kind==LIFT && (t.flags&SEAT) && v[6]<0) {
            if (!s.called || now-s.start>=2*(pt(t,t.count-1).w+v[3])) {
                s.called=her.id==i;
                s.start=now-(s.called ? v[3] : 0);
            }
        }
        const double clock=s.open ? now-s.start+((t.flags&DAILY)?day*11.37:0) : 0;
        const float dt=float(now-s.event);
        const bool continuous=now-s.last<.12 && now>=s.last;
        const float elapsed=continuous?float(now-s.last):0; // JOY mend2
        s.last=now;
        if (t.kind==LIFT) {
            const float before=s.angle;
            const double phase=i==pickup.block ? pickup.time(focus,clock,elapsed) : clock; // JOY mend2
            P pos=platform(t,s,phase,hour);
#if !defined(TOYS_OFFLINE) || defined(NIGHT_OFFLINE)
            nights::delivery(i,pos,s.open); // JOY night
#endif
            s.turn=continuous?remainderf(s.angle-before,2*pi):0;
            s.delta=continuous && length(pos-s.at)<350 ? pos-s.at : P{};
            s.at=pos;
        } else if (t.kind==SPIN) {
            s.extra*=.98f;
            s.turn=s.open ? (v[0]*rad/30+s.extra) : 0;
            s.omega+=s.extra;
            s.angle=float(fmod(clock*v[0]*rad+s.omega,2*pi));
        } else if (t.kind==BREAK) {
            const bool wasGone=s.gone;
            s.gone=dt>=v[0] && s.event>-1e8 && ((t.flags&KEPT) || v[1]<=0 || dt<v[0]+v[1]);
            if (s.gone && !wasGone && continuous) {
                cue(i,s.centre,2);
                if (t.flags&KEPT) { s.called=true; dirty=true; }
            }
            s.press=s.gone ? 0 : 46*smooth(dt/fmaxf(.04f,v[0]))*(dt<v[0]?1:0);
        } else if (t.kind==SWING && her.id!=i) {
            if (!continuous) s.angle=s.omega=0;
            s.omega=(s.omega-sinf(s.angle)*5/fmaxf(80,length(point(t,1)-point(t))))*.964f;
            s.angle+=s.omega;
        } else if (t.kind==TILT) {
            s.omega=(s.omega-.14f*(s.angle-s.extra))*.66f;
            s.angle+=s.omega; s.extra*=.84f;
        } else if (t.kind==SOFT || t.kind==SPRING) s.press*=.69f;
    }
    wallHour=hour;
#ifndef TOYS_OFFLINE
    lures::clock(now,pickup.block>=0?pickup.phase:now); // JOY lure // JOY mend2
#endif
}
bool busy() { return her.id>=0; }
// JOY rope. A cabin goes sixty units a step, and she is taken along only at its end: until then ask where she will be.
P rides(int i,P p) { return cable(toy(i)) && her.cab>=0 && toy(i).v[8]==toy(her.cab).v[8] && !rope::line().settled ? p+states[i].delta : p; }
void floor(float x,float y,float z,bool air,float& best) {
#ifdef WITH_BEACON
    beacon::floor(x,y,z,air,best); // JOY beacon
#endif
    P p{x,y,z};
    Deck d;
    for (int i:active) {
        const auto& s=states[i];
        if (dist(p-s.centre)>s.radius+500 || !surface(i,rides(i,p),d,32)) continue;
        if (d.p.y<=y+(air?170:110) && d.p.y>best) best=d.p.y;
    }
}
bool frozen(float x,float y,float z) { // JOY winter
    Deck d;
    for (int i:active) if ((toy(i).flags&winter::sheet) && surface(i,{x,y,z},d,4) && fabsf(d.p.y-y)<55) return true;
    return false;
}
bool carry(P& p) {
#ifdef WITH_BEACON
    if (beacon::carry(p)) return true; // JOY beacon
#endif
    for (int i:active) {
        if ((!is(i,BELT) && !is(i,LIFT)) || dist(p-states[i].centre)>states[i].radius+110) continue;
        Deck d;
        const auto& s=states[i];
        if (surface(i,p-s.delta,d) && fabsf(p.y+s.delta.y-d.p.y)<68) {
            p=p+travel(i,p,d);
            if (is(i,LIFT)) p.y=d.p.y;
            return true;
        }
    }
    return false;
}
#include "toys_contact.inl"
#include "toys_solids.inl"
#ifndef TOYS_OFFLINE
bool deck(int row,P& at,float& angle) { // JOY folk
    if (unsigned(row)>=states.size()) return false;
    const State& s=states[row];
    at=s.at; angle=s.angle;
    return s.open;
}
#include "toys_game.inl"
#endif
} }
