// A visual layer at the 30 Hz control rate. Coordinates are level units, +Y down.
// Feet are held in world space while bearing weight. Never move the item to fix a pose.
#pragma once
#include "foot_plant.h"
namespace trmod { namespace motion {
using street::Frame;
using street::Pose;
using street::Rig;
using street::V;
inline float limit(float x,float cap) { return std::fmax(-cap,std::fmin(cap,x)); }
inline V local(Pose p,V world) {
    auto q=street::relative(p,world.x,world.z);
    return {q.u,world.y-p.y,q.v};
}
inline V world(Pose p,V leg) {
    const float c=std::cos(p.yaw),s=std::sin(p.yaw);
    return {p.x+c*leg.x+s*leg.z,p.y+leg.y,p.z-s*leg.x+c*leg.z};
}
// Speed in level units per tick. Brake early enough to land on the
// waypoint. Blocked steps discard momentum before the next attempt.
struct Pace {
    float speed=0;
    float advance(float cruise,float remaining) {
        if (remaining<=0 || cruise<=0) return speed=0;
        const float accel=std::fmax(3.f,cruise*.21f);
        float cap=std::fmin(cruise,std::sqrt(2.f*accel*remaining));
        speed=std::fmin(remaining,std::fmin(cap,speed+accel));
        return speed;
    }
};
struct JointSpring {
    float value=0,velocity=0;
    float step(float target) {
        velocity=.51f*velocity+.245f*(target-value);
        value+=velocity;
        return value;
    }
};
struct Foot {
    V pin{},shift{};
    bool down=false;
    float weight=0;
    void update(Pose root,V raw,float rest,float floor,bool moving,bool valid) {
        const float lift=rest-raw.y;
        V target=local(root,pin)-raw;
        const bool release=down && (!valid || lift>32 || std::fabs(target.y)>106 ||
                                      std::hypot(target.x,target.z)>86);
        if (release) down=false;
        if (!release && !down && valid && lift<=(moving?16.f:8.f) && lift>=-48) {
            pin=world(root,raw);
            pin.y=root.y+floor+rest;
            target=local(root,pin)-raw;
            down=true;
        }
        if (down) {
            weight=std::fmin(1.f,weight+.5f);
            const float horizontal=std::hypot(target.x,target.z);
            const float scale=weight*std::fmin(1.f,58.f/std::fmax(1.f,horizontal));
            V desired{target.x*scale,limit(target.y,84)*weight,target.z*scale};
            float step=std::hypot(desired.x-shift.x,desired.z-shift.z);
            float t=std::fmin(1.f,29.f/std::fmax(1.f,step));
            shift={shift.x+(desired.x-shift.x)*t,desired.y,shift.z+(desired.z-shift.z)*t};
        } else {
            weight=0;
            shift={shift.x*.5f,shift.y*.47f,shift.z*.5f};
        }
    }
};
struct Actor {
    bool live=false, velocityValid=false;
    int anim=-1,remaining=0,duration=0;
    float phase=0;
    int sampled=-1;
    Frame previous{},from{};
    Pose last{};
    V velocity{};
    JointSpring pitch,bank,height;
    Foot feet[2];
    void reset() { *this=Actor{}; }
    // A train or a moving stair took her along: her feet stand on it, not on the ground under it.
    void carry(V d) {
        if (!live) return;
        last.x+=d.x; last.y+=d.y; last.z+=d.z;
        for (auto& f:feet) { f.pin.x+=d.x; f.pin.y+=d.y; f.pin.z+=d.z; }
    }
    float distance(Pose p) const { return std::hypot(p.x-last.x,p.z-last.z); }
    bool continuous(Pose p) const {
        return live && distance(p)<190 && std::fabs(p.y-last.y)<180 &&
               std::cos(p.yaw-last.yaw)>.35f;
    }
    // A patrol's original cycle may have been authored at a different speed.
    // Derive the sample from the distance actually covered, including blocked steps.
    float stride(Pose p,int id,int key,float pace,int period) {
        sampled=id;
        if (!continuous(p) || anim!=id || period<2 || pace<4 || pace>95)
            phase=float(key);
        else phase=std::fmod(phase+std::fmin(2.f,distance(p)/pace),float(period));
        return phase;
    }
    // Contact frames may not be delayed by another clip's exit or by hit stop.
    void transition(Frame& frame,int id,int ticks) {
        if (anim!=id) {
            from=previous;
            duration=remaining=live && previous.n==frame.n ? ticks : 0;
            anim=id;
        }
        if (remaining>0) {
            float t=1.f-float(--remaining)/duration;
            street::blend(frame,from,frame,t*t*(3-2*t));
        }
    }
    template<class Floor>
    void pose(const Rig& rig,Frame& frame,Pose p,int id,int ticks,int spine,
              const float rest[2],bool legs,float landing,Floor floor) {
        const bool keep=continuous(p);
        if (!keep) {
            const float start=sampled==id?phase:0.f;
            reset();
            phase=start;
        }
        sampled=-1;
        transition(frame,id,ticks);
        previous=frame;
        V v=keep ? V{p.x-last.x,0,p.z-last.z} : V{};
        V accel=velocityValid?v-velocity:V{};
        velocityValid=keep;
        const float c=std::cos(p.yaw),s=std::sin(p.yaw);
        const float forward=accel.x*s+accel.z*c, side=accel.x*c-accel.z*s;
        const float speed=std::hypot(v.x,v.z);
        if (landing>0) height.velocity+=std::fmin(21.f,landing*.24f);
        float fall=0;
        V raw[2];
        if (legs) for (int leg=0;leg<2;++leg) {
            raw[leg]=street::ankle(rig,frame,leg);
            float h=floor(world(p,raw[leg]));
            feet[leg].update(p,raw[leg],rest[leg],h,speed>3,std::fabs(h)<=100);
            if (feet[leg].down) fall=std::fmax(fall,feet[leg].shift.y*.57f);
        }
        const float settle=height.step(legs?std::fmin(42.f,fall):0.f);
        const float dip=legs?limit(settle,48):0.f;
        frame.root[1]+=int16_t(std::lround(dip));
        if (legs) {
            for (int leg=0;leg<2;++leg) {
                auto& f=feet[leg];
                if (street::norm(f.shift)>1 || std::fabs(dip)>1)
                    if (!street::plant(rig,frame,leg,raw[leg]+f.shift)) f=Foot{};
            }
        } else feet[0]=feet[1]=Foot{};
        // Transfer acceleration to the spine without rotating the planted legs.
        const float lean=pitch.step(legs?limit(forward*.0055f+.0024f*dip,.18f):0);
        const float roll=bank.step(legs?limit(side*.016f,.18f):0);
        if (legs && spine>0 && spine<rig.n && (std::fabs(lean)+std::fabs(roll)>.004f)) {
            const uint32_t rx=uint32_t(std::lround(-lean*512/street::pi))&1023u;
            const uint32_t rz=uint32_t(std::lround(roll*512/street::pi))&1023u;
            frame.rot[spine]=street::encode(street::decode((rx<<20)|rz)*street::decode(frame.rot[spine]));
        }
        last=p;
        velocity=v;
        live=true;
    }
};
} }
