// Contact constraints for cinematic poses. Body axes, 434 units/m, y down.
// The animation supplies the targets. Integrate free limbs once per control
// tick, then solve contact on the final pose, including the hand markers.
#pragma once
#include "joint_limits.h"
namespace trmod { namespace filmcontact {
using namespace posture;

// A hand closes before a load leaves the table, and opens only when the
// load has settled. A prop already in hand at a cut has no approach.
inline float fingerLoad(float ms, int at, bool taking, float travel) {
    if (at<=0) return taking ? 1.f : 0.f;
    const float t=ms-float(at);
    return taking ? soft((t+245.f)/245.f) : 1.f-soft((t-travel+48.f)/220.f);
}
struct Guard { V center; float radius; };
struct Body {
    Guard g[7];
    explicit Body(const Joint* j) {
        const Joint& h = j[Head];
        const Joint& c = j[Chest];
        const auto at = [](const Joint& a, V p) { return a.p + a.r * p; };
        g[0] = {at(h, kMiddle), 45};
        g[1] = {at(h, {0,-30,32}), 27};
        g[2] = {at(c, {0,-42,0}), 48};
        g[3] = {at(c, {0,-97,0}), 53};
        g[4] = {at(c, {0,-139,0}), 40};
        for (int i=0; i<2; ++i) g[i+5] = {at(c, {i ? 26.f : -26.f,-102,34}), 36};
    }
    // Report the deepest guard touched by a point on a limb.
    float push(V p, float radius, V safe, V& delta, int first=0) const {
        float depth=0;
        for (int i=first; i<7; ++i) {
            const V v=p-g[i].center;
            const float r=g[i].radius+radius, dd=dot(v,v);
            if (dd >= r*r) continue;
            const float d=std::sqrt(dd);
            if (r-d>depth) { depth=r-d; delta=unit(v,safe)*depth; }
        }
        return depth;
    }
};
inline void fit(Joint* a, V e, V w) {
    const V s=a[0].p, v=a[1].p-s, u=a[2].p-a[1].p;
    const float b=norm(v), c=norm(u);
    if (!(b>4 && c>4)) return;
    e=s+unit(e-s,unit(v))*b;
    w=e+unit(w-e,unit(u))*c;
    a[0].r=swing(v,e-s)*a[0].r;
    a[1].r=swing(u,w-e)*a[1].r;
    a[1].p=e; a[2].p=w;
}
// Project the forearm, palm and fingers, including the middle of each
// segment. Preserve wrist orientation and keep the elbow on its own side.
inline float clear(Joint* j) {
    const Body body(j);
    float maxDepth=0;
    for (int side=0; side<2; ++side) {
        Joint* a=j+(side ? ArmL : ArmR);
        const V outward=j[Chest].r.x*(side ? -1.f : 1.f);
        const Joint& c=j[Chest];
        const auto route=[&](V p,float arm) {
            const V v=c.r.inv()*(p-c.p);
            const float outside=held((side ? -v.x : v.x)/68.f,-.2f,1.f);
            // Avoid switching sides through the middle of a sleeve. A wrist
            // crossing the body stays in front. An elbow goes round the ribs.
            return unit(outward*(arm+.78f*outside)+c.r.z*(.98f-arm*.55f));
        };
        const V elbow=route(a[1].p,.9f), hand=route(a[2].p,.08f);
        for (int it=0; it<18; ++it) {
            const V e=a[1].p, w=a[2].p;
            V de{},dw{};
            float deepest=0,ws=0;
            const auto check=[&](V p,float r,float blend) {
                const V towards=elbow*(1-blend)+hand*blend;
                for(const Guard& g:body.g) {
                    const V v=p-g.center;
                    const float bound=r+g.radius,dd=dot(v,v);
                    if(dd>=bound*bound) continue;
                    const float depth=bound-std::sqrt(dd);
                    const V n=unit(v+towards*(depth*6.f),outward);
                    const float k=depth/(blend*blend+(1-blend)*(1-blend));
                    de=de+n*((1-blend)*k*depth); dw=dw+n*(blend*k*depth);
                    ws+=depth; deepest=(std::max)(deepest,depth);
                }
            };
            check(a[0].p*.4f+e*.6f,18,0);
            for (int t=0;t<=6;++t) { const float u=t/6.f; check(e*(1-u)+w*u,17-4*u,u); }
            check(w+a[2].r.y*20,15,1);
            check(w+a[2].r.y*38,12,1);
            maxDepth=(std::max)(deepest,maxDepth);
            if (deepest<.06f) break;
            fit(a,e+(de+dw*.22f)*(1.15f/ws),w+dw*(1.15f/ws));
        }
    }
    return maxDepth;
}
inline Mat blend_turn(Mat a, Mat b, float t) {
    using namespace street::blend_detail;
    return quatToMat(slerpQuat(matToQuat(a),matToQuat(b),t));
}
inline float degrees(Mat m) {
    return std::acos(joint_limits::bound((m.x.x+m.y.y+m.z.z-1)*.5f,-1,1))/joint_limits::degree;
}
// The fifteen-piece rig has no moving clavicle. Leave a little room
// before the arm meets the ear, and stop a backward reach at the shoulder.
inline float shoulder(V local) {
    const float back=soft((-local.z/std::fmax(.001f,std::hypot(local.x,local.z))-.45f)/.5f);
    return 172.f-105.f*back;
}
inline void limits(Joint* j) {
    const Mat chest=square(j[Chest].r);
    const float neck=degrees(chest.inv()*j[Head].r);
    if (neck>80) j[Head].r=blend_turn(chest,j[Head].r,80/neck);
    joint_limits::mend(j);
    for (int k : {ArmR,ArmL}) {
        Joint* a=j+k;
        const V u=unit(a[1].p-a->p);
        const float lift=std::acos(joint_limits::bound(dot(u,chest.y),-1,1))/joint_limits::degree;
        const float cap=shoulder(chest.inv()*u);
        if (lift<=cap) continue;
        const Mat r=spin(unit(cross(u,chest.y),chest.x),(lift-cap)*joint_limits::degree);
        for (int n=0;n<3;++n) {
            a[n].r=r*a[n].r;
            a[n].p=a->p+r*(a[n].p-a->p);
        }
    }
}
// Always write the result, even when the collision pass did nothing.
// Gravity, retargeting, collar and hand contact can all change the hinge.
inline void finish(Joint* j) {
    clear(j);
    limits(j);
}
struct Particle {
    V p{}, v{};
    void fall(V target,float spring,float dt) {
        const V acceleration=(target-p)*spring+V{0,4257.54f,0};
        v=(v+acceleration*dt)*std::exp(-14.f*dt);
        p=p+v*dt;
    }
};
struct Rest {
    Particle elbow[2]{},wrist[2]{};
    float last=-1;
    void settle(Joint* j, float time, float reaching) {
        const bool reset=last<0 || time<last || time-last>.25f;
        const int steps=reset ? 84 : (std::min)(30,int(std::lround((time-last)*120)));
        const float dt=reset ? 1.f/120 : steps>0 ? (time-last)/steps : 0;
        last=time;
        for (int k=0;k<2;++k) {
            Joint* a=j+(k ? ArmL : ArmR);
            const float free=k ? 1.f : 1.f-reaching;
            if (free<=0) continue;
            const V s=a[0].p, e=a[1].p, w=a[2].p;
            const float b=norm(e-s),c=norm(w-e);
            Particle &u=elbow[k], &v=wrist[k];
            if (reset) { u={e,{}}; v={w,{}}; }
            for (int t=0;t<steps;++t) {
                const V was=u.p, old=v.p;
                u.fall(e,145,dt); v.fall(w,105,dt);
                for (int n=0;n<6;++n) {
                    u.p=s+unit(u.p-s,unit(e-s))*b;
                    const V corr=(v.p-u.p-unit(v.p-u.p,unit(w-e))*c)*.5f;
                    u.p=u.p+corr; v.p=v.p-corr;
                    // A cushioned ledge ends 35 cm to her right. A wrist beyond it is free.
                    u.p.y=(std::min)(u.p.y,-19.f);
                    if (v.p.x<152) v.p.y=(std::min)(v.p.y,-16.f);
                    else if (v.p.y>-16) v.p.x=(std::max)(v.p.x,166.f);
                }
                if(dt>0) { u.v=(u.p-was)*(1.f/dt); v.v=(v.p-old)*(1.f/dt); }
            }
            fit(a,e+(u.p-e)*free,w+(v.p-w)*free);
        }
    }
};
// A two-leaf prop resting like a shallow roof. The spine sits high enough
// for BOTH leaves to clear the skull and nose, regardless of roll. Contact
// normals come from the two planes, not a fixed offset from the actor.
struct Book {
    V p{}, velocity{};
    float roll=0,rate=0,last=-1;
    Mat turn{};
    void follow(const Joint& head,float time) {
        const V center=head.p+head.r*kMiddle;
        const V nose=head.p+head.r*V{0,-36,52};
        const V up{0,-1,0};
        const V right=unit(V{head.r.x.x,0,head.r.x.z});
        const V target=center+right*2;
        const bool reset=last<0 || time<last || time-last>.25f;
        if (reset) { p=target+up*55; velocity={}; rate=roll=0; }
        const int steps=reset ? 48 : (std::min)(30,int(std::lround((time-last)*120)));
        const float dt=reset ? 1.f/120 : steps>0 ? (time-last)/steps : 0;
        last=time;
        for (int i=0;i<(std::max)(1,steps);++i) {
            const float lean=held(head.r.x.y*.52f,-.19f,.19f);
            rate=(rate+(lean-roll)*124*dt)*std::exp(-13*dt);
            roll+=rate*dt;
            const V x=right*std::cos(roll)-up*std::sin(roll), y=up*std::cos(roll)+right*std::sin(roll);
            turn={x,y,cross(y,x)};
            const V diff=target-p;
            velocity=velocity*std::exp(-11*dt)+(V{diff.x,0,diff.z}*155-up*4257.54f)*dt;
            p=p+velocity*dt;
            float contact=-1e4f;
            for (int s : {-1,1}) {
                const V n=y*.913545f+x*(float(s)*.406737f);
                const float surface=(std::max)(dot(center-p,n)+47.f,dot(nose-p,n)+12.f);
                contact=(std::max)(contact,(surface+1.8f)/dot(up,n)-5.208f);
            }
            if (contact>0) {
                p=p+up*contact;
                velocity.y=(std::min)(velocity.y,0.f);
            }
        }
    }
};
} }
