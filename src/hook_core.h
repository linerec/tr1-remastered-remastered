// A fixed length of line, paid out from the hand. Level axes (down is positive),
// level units per 30 Hz tick. All queries are on the caller's world.
#pragma once
#include <cmath>
#include <cstdint>

namespace trmod { namespace hook {
constexpr float metre = 434, gravity = 6, reach = 680, radius = 110;
inline float lo(float a, float b) { return a < b ? a : b; }
inline float hi(float a, float b) { return a > b ? a : b; }
inline float clamp(float a, float b, float c) { return lo(hi(a,b),c); }
struct V {
    float x = 0, y = 0, z = 0;
    V operator+(V v) const { return {x+v.x,y+v.y,z+v.z}; }
    V operator-(V v) const { return {x-v.x,y-v.y,z-v.z}; }
    V operator*(float f) const { return {x*f,y*f,z*f}; }
    void put(float* p) const { p[0]=x; p[1]=y; p[2]=z; }
};
constexpr V down{0,1,0};
inline float dot(V a, V b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline V cross(V a, V b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
inline float len(V a) { return sqrtf(dot(a,a)); }
inline V unit(V a) { float d=len(a); return d>.001f ? a*(1/d) : V{}; }
inline V reject(V a, V n) { return a-n*dot(a,n); }
inline V mix(V a, V b, float t) { return a+(b-a)*t; }
inline V flat(V a) { return {a.x,0,a.z}; }
inline V capped(V a, float d) { return dot(a,a)>d*d ? unit(a)*d : a; }
struct Hit { bool hit=false; V p{}, n{}; int matter=0, work=-1; };
struct Edge {
    V a{}, b{}, normal{};              // just in free air
    int matter=0, id=-1, pull=0;
    bool top=true;
};
struct Target {
    Edge edge{};
    V p{};
    float cost=1e9f;
    explicit operator bool() const { return cost<1e9f; }
};

// Minimise angle to the entire segment (even an edge end-on), then break
// near ties by range. Test visibility only for contenders, in score order.
struct Search {
    V from, dir;
    float range;
    bool quick;
    Target list[32]{};
    int count=0;
    // A downward facing vault is itself a purchase. Keep the tip just in
    // free air so that the flight and the taut line use the same visibility test.
    void vault(Hit h) {
        if (!h.hit || h.n.y<.9f) return;
        V p=h.p+h.n*9;
        (*this)({p,p,h.n,h.matter,h.work,0,false});
    }
    void operator()(Edge e) {
        if (dot(e.normal,from-e.a)<-4) return;
        V u=e.a-from, v=e.b-e.a;
        float a=dot(dir,u), b=dot(dir,v), c=dot(u,u), d=dot(u,v), f=dot(v,v);
        if (hi(a,a+b)<=0) return;
        float disc=d*d+f*(range*range-c);
        if (disc<0 || (f<.001f && c>range*range)) return;
        float s=f>.001f ? hi(0,(-d-sqrtf(disc))/f) : 0;
        float t=f>.001f ? lo(1,(-d+sqrtf(disc))/f) : 0;
        if (t<s) return;
        float det=a*f-b*d;
        float k=det>0 ? clamp((b*c-a*d)/det,s,t) :
            (dot(unit(u+v*s),dir)>dot(unit(u+v*t),dir) ? s:t);
        V p=e.a+v*k, r=p-from;
        float distance=len(r), score=dot(dir,r)/hi(1,distance);
        if (distance<96 || score<(quick?.68f:.99756405f) || (quick && r.y>120)) return;
        float cost=1-score+(quick?.055f:.00016f)*distance/range;
        int i=count;
        while (i && cost<list[i-1].cost) {
            if (i<32) list[i]=list[i-1];
            --i;
        }
        if (i<32) {
            list[i]={e,p,cost};
            if (count<32) ++count;
        }
    }
    template<class World> Target best(World& w) {
        w.edges(from,*this);
        for (int i=0;i<count;++i)
            if (!w.ray(from,list[i].p).hit) return list[i];
        return {};
    }
};

enum class Flight { Idle, Out, Bite, Fall, Return };
struct Shot {
    V head{}, end{}, speed{};
    Target target{};
    Flight state=Flight::Idle;
    int age=0, matter=0;
    void fire(V hand, V dir, float range, Target aim) {
        head=hand; end=aim ? aim.p : hand+dir*range; target=aim;
        state=Flight::Out; age=matter=0;
    }
    template<class World> Flight step(World& w, V hand, float range) {
        if (state==Flight::Idle || state==Flight::Bite) return state;
        ++age;
        if (state==Flight::Return) {
            V p=head+capped(hand-head,1600);
            if (len(p-hand)<2 || w.ray(head,p).hit) state=Flight::Idle;
            head=p;
            return state;
        }
        bool flying=state==Flight::Out;
        V delta=flying ? capped(end-head,90*metre/30) : speed+down*gravity;
        Hit h=w.ray(head,head+delta);
        head=h.hit ? h.p-unit(delta)*4 : head+delta;
        if (h.hit) matter=h.matter;
        if (!flying) {
            speed=h.hit ? V{} : delta;
            if (age>=6 || h.hit) state=Flight::Return;
        } else if (h.hit || len(head-end)<2 || len(head-hand)>range+1) {
            if (target && !h.hit && len(head-end)<2 && len(hand-end)<=range+1 && !w.ray(hand,end).hit)
                state=Flight::Bite;
            else { state=Flight::Fall; speed={}; age=0; }
        }
        return state;
    }
};

struct Keys {
    V drive{};
    float reel=0;                     // positive winds in
    bool push=false;
};
struct Rope {
    V point[12]{}, hand{}, v{}, wall{}, motor{};
    int n=0, ticks=0;
    float length=0, limit=0, load=0, impact=0;
    bool grounded=false;
    V pivot() const { return point[n-1]; }
    float used() const {
        float d=0;
        for (int i=1;i<n;++i) d+=len(point[i]-point[i-1]);
        return d;
    }
    float span() const { return used()+len(hand-pivot()); }
    float energy() const { return dot(v,v)*.5f-gravity*hand.y; }
    void attach(V p, V start, V velocity, float range) {
        *this=Rope{}; n=1; point[0]=p; hand=start; v=velocity;
        limit=range; length=len(hand-p);
        V r=unit(hand-p);
        v=v-r*hi(0,dot(v,r));
    }
    V speed() const { return v+motor; }
    V release() {
        n=0;
        V out=speed();
        return out*(out.y<0 ? 1.1f:1.f);
    }

    // Follow the last clear ray up to the silhouette. A new corner must
    // see BOTH neighbours. Refuse the step if the chain would overflow.
    template<class World> bool wind(World& w, V p) {
        while (n>1 && !w.ray(point[n-2],p).hit) --n;
        Hit h=w.ray(pivot(),p);
        if (!h.hit) return true;
        if (n==12) return false;
        V a=pivot(), good=hand, bad=p;
        for (int i=0;i<10;++i) {
            V mid=mix(good,bad,.5f);
            Hit b=w.ray(a,mid);
            if (b.hit) { bad=mid; h=b; } else good=mid;
        }
        V bend=h.p+h.n*3;
        if (w.ray(a,bend).hit || w.ray(bend,p).hit) {
            bend=a+unit(good-a)*len(h.p-a);
            if (w.ray(a,bend).hit || w.ray(bend,p).hit) return false;
        }
        if (len(bend-a)<1) return false;
        point[n++]=bend;
        return true;
    }

    // The only energy supplied by the stick. Feet can push earlier than
    // the hips. In free air pumping against the motion mostly brakes it.
    void assist(Keys k) {
        V r=unit(hand-pivot());
        V push=reject(capped(k.drive,1),r);
        bool feet=dot(wall,wall)>.5f;
        if (feet) push=reject(push,wall);
        float help=feet ? 6.f : dot(v,push)>=0 ? 2.8f : 1.6f;
        v=v+push*(help*clamp(1-len(v)/240,0,1));
        if (feet && k.push) v=v+wall*86-down*24;
    }

    template<class World> bool step(World& w, Keys k) {
        if (!n) return false;
        for (int i=1;i<n;++i) if (w.ray(point[i-1],point[i]).hit) return false;
        if (w.ray(pivot(),hand).hit) return false;
        V start=hand;
        motor={};
        assist(k);
        grounded=false; impact=load=0; wall={}; ++ticks;
        constexpr float dt=.25f;
        for (int j=0;j<4;++j) {
            Rope before=*this;
            float maxV2=dot(v,v);
            V prev=hand, vel=v+down*(gravity*dt*.5f);
            // Boots close over the ground take a kerb or a step as the line drags them along; in the air the ground may only
            // rise before her as fast as a bank does. Higher ones stay walls, and nothing lifts her through a ledge.
            const float under=w.floor(prev+down*reach)-prev.y-reach;
            const bool stood=under>=-2 && under<=96;
            V p=prev+vel*dt;
            length=clamp(length-k.reel*dt,lo(limit,used()+96),limit);
            bool ok=wind(w,p);
            bool contact=false;
            for (int it=0;ok && it<4;++it) {
                float l=length-used();
                V r=p-pivot();
                float excess=len(r)-l;
                if (excess>0) {
                    load=hi(load,excess/dt);
                    p=p-unit(r)*excess;
                }
                V feet=p+down*reach;
                float floor=w.floor(feet);
                const float rise=stood ? 96 : 1+1.3f*len(flat(p-prev));
                V from=prev;
                if (feet.y>=floor-.01f && prev.y+reach<=floor+rise) {
                    impact=hi(impact,vel.y);
                    p.y=floor-reach;
                    from.y=lo(from.y,p.y);
                    vel.y=lo(0,vel.y);
                    grounded=true; contact=true;
                }
                V normal{};
                V safe=w.solid(from+down*reach,p+down*reach,radius,normal)-down*reach;
                if (dot(normal,normal)>.1f) {
                    if (fabsf(normal.y)<.5f) wall=normal;
                    vel=vel-normal*lo(0,dot(vel,normal));
                    contact=true;
                }
                p=safe;
                if (len(p-pivot())<=l+.15f) break;
                if (it==3) ok=false;
            }
            if (!ok || w.ray(pivot(),p).hit || w.ray(prev,p).hit) {
                V normal=wall;
                *this=before;
                if (dot(normal,normal)>.1f) wall=normal;
                v={}; break;
            }
            hand=p;
            v=vel+down*(gravity*dt*.5f);
            if (grounded && p.y>=prev.y && v.y>0) v.y=0;
            float d=len(hand-pivot());
            bool taut=d>=length-used()-.2f;
            V radial=unit(hand-pivot());
            float outward=dot(v,radial);
            if (taut && outward>0) v=v-radial*outward;
            // Restore only the integrator's loss on an unobstructed arc.
            // A new bend, impact or a slack line coming tight may dissipate.
            float budget=maxV2+2*gravity*(p.y-prev.y);
            // Pulling her up is work by the winch. It does not get
            // converted a second time into free pendulum speed.
            if (k.reel>0) budget+=2*hi(0,radial.y)*gravity*k.reel*dt;
            if (budget<0 && !k.reel) { *this=before; v={}; break; }
            float cap=sqrtf(hi(0,budget));
            if (taut && !contact && !k.reel && n==before.n && ticks<=450 &&
                before.length-before.span()<.25f && len(v)>.02f) v=unit(v)*cap;
            else v=capped(v,cap);
        }
        if (k.reel>0 && length-span()<1) {
            V inward=unit(pivot()-hand);
            motor=inward*clamp(dot(hand-start-v,inward),0,k.reel);
        }
        return true;
    }
};

// A parabolic bight, relaxed only to the last depth that clears the scenery.
template<class World> float sag(World& w, V a, V b, float slack) {
    float d=lo(600,sqrtf(hi(0,.375f*slack*len(b-a))));
    for (;d>1;d*=.5f) {
        V p=a;
        int i=1;
        for (;i<=12;++i) {
            float t=float(i)/12;
            V q=mix(a,b,t)+down*(4*d*t*(1-t));
            if (w.ray(p,q).hit) break;
            p=q;
        }
        if (i>12) return d;
    }
    return 0;
}
} }
