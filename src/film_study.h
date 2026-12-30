// Contact targets for the study. The take supplies her shoulders, the
// timing of the reach and the head motion. All lengths are level units.
#pragma once
#include "film_contact.h"
#include "film.h"

namespace trmod { namespace filmstudy {
using namespace posture;
using filmcontact::blend_turn;
using filmcontact::degrees;

// Seat and handset both need the wrist on its mark. Set the hinge in the
// solved plane as well, otherwise a later clearance pass can turn it over.
inline void reach(Joint* a,V target,V pole,Mat hand,float weight) {
    const V s=a->p, u=a[1].p-s, v=a[2].p-a[1].p;
    const float b=norm(u), c=norm(v);
    if (weight<=0 || b<1 || c<1) return;
    const V axis=unit(target-s,unit(u));
    const float d=joint_limits::bound(norm(target-s),apart(b,c,164*joint_limits::degree),apart(b,c,3*joint_limits::degree));
    const float along=(d*d+b*b-c*c)/(2*d);
    const V e=axis*along+joint_limits::side(pole,axis)*std::sqrt((std::max)(0.f,b*b-along*along));
    const V f=axis*d-e, hinge=unit(cross(e,f),a->r.x);
    a->r=blend_turn(a->r,joint_limits::orient(a->r,unit(u),unit(e),hinge),weight);
    a[1].r=blend_turn(a[1].r,joint_limits::orient(a[1].r,unit(v),unit(f),hinge),weight);
    a[2].r=blend_turn(a[2].r,hand,weight);
    a[1].p=s+unit(u*(1-weight)+e*weight)*b;
    a[2].p=a[1].p+unit(v*(1-weight)+f*weight)*c;
}
// Hold the forearm on the cushion, inside its edge at x=152. Release
// into the support arm of the existing rise only as the torso comes up.
inline void rest(Joint* j,float weight) {
    const V wrist{111,-27,-15}, down{0,1,0};
    const Mat palm=street::basis({.85f,-.5f,0},{.02f,0,1});
    reach(j+ArmR,wrist,down+V{.65f,0,0},palm,weight);
}
constexpr V pad{-16.29f,25.92f,6.75f};                // stage.phone, arch in the bare hand
struct Phone {
    Mat turn{};
    float weight=0, lift=0;
    bool held=false, travel=false;
};
// One frame for the palm, the handset and the cable. The props pass
// consumes this on the control thread in the very same tick.
inline Phone& current() { static thread_local Phone p; return p; }
inline Phone phone(const films::Shot& s,const std::string& who,float ms) {
    Phone p;
    for (const auto& h:s.holds) {
        if (h.who!=who || h.hand!="right") continue;
        const float t=ms-float(h.at);
        if (h.prop=="telephone") {
            p.weight=h.at<=0 ? 1.f : soft((t+680)/520);
            p.lift=h.at<=0 ? 1.f : soft(t/1030);
            p.held=t>=0; p.travel=h.at>0;
        } else if (p.held && h.prop=="none") {
            p.lift=1-soft((t+1100)/1100);
            p.weight=1-soft(t/480);
            p.held=t<0; p.travel=true;
        }
    }
    return p;
}
inline Mat room(float yaw) { return spin({0,1,0},yaw); }
inline void answer(Joint* j,Phone& p,V feet,float yaw) {
    if (p.weight<=0) return;
    const Mat local=room(yaw).inv();
    const Joint& head=j[Head];
    const V ear=head.p+head.r*V{40,-44,1};
    // x points to the earpiece, y out through the arch. Use a proper
    // rotation here; the prop file stores these axes in x,z,y order.
    const Mat cradle=local*Mat{{-1,0,0},{0,-1,0},{0,0,1}};
    Mat listen=head.r*street::basis({.52f,-.56f,-.65f},{.81f,-.10f,.61f});
    const float angle=degrees(cradle.inv()*listen);
    if (p.travel && angle>89) listen=blend_turn(cradle,listen,89/angle);
    p.turn=blend_turn(cradle,listen,p.lift);
    const V start=local*(V{38822,-1797,48749}-feet);
    const V end=ear-listen.x*43+listen.y*27;
    const V centre=start+(end-start)*p.lift;
    // Slide the fingers over the arch before it clears the forks. Let the
    // palm roll about the grip; the cups never inherit that roll.
    const V grip=centre+V{0,-1,0}*(38*(1-soft((p.weight-.60f)/.40f)));
    Joint* a=j+ArmR;
    const V pole{1,.85f,-.30f};
    const V along=unit(V{0,0,1}*(1-p.lift)+listen.z*p.lift);
    const Mat hand=street::basis(p.turn.y,along);
    reach(a,grip-hand*pad,pole,hand,p.weight);
}
inline void receiver(V feet,float yaw,V palm,V& grip,V& axis,V& y,V& z) {
    const Phone& p=current();
    if (!p.held) return;
    const Mat frame=room(yaw)*p.turn;
    axis=frame.x; y=frame.z; z=frame.y;
    grip=feet+palm-z*14;
}
} }
