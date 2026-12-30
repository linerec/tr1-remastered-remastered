#include "plane.h"

namespace trmod { namespace plane {
namespace {
using strip::pi;
float ease(float t) { t=std::clamp(t,0.f,1.f); return t*t*(3-2*t); }
}
void Machine::come(int missing,int crooked,float start) {
    *this={}; t=start; phase=Approach; rough=std::min(1.f,.085f*missing+.17f*crooked);
}
void Machine::landing(const country::Field& field,float dt,V3* person) {
    if(phase==Absent) return;
    t=std::min(stand,t+dt);
    phase=t<0?Approach:t<run?Roll:t<turn?Pivot:t<stop?Taxi:t<stand?Cooling:Parked;
    // 38 m/s on final. 4.235 m/s/s under reverse to a walking pace at 170 m.
    speed=t<0?38:t<run?38-36*t/run:t<turn?2:t<stop?2+2*sinf((t-turn)*pi/3):0;
    float arc=pi*std::clamp((t-run)/(turn-run),0.f,1.f);
    yaw=pi-arc;
    float taxi=std::clamp(t-turn,0.f,6.f);
    p.z=t<0?191-38*t:t<run?191-t*(38-18*t/run):21-wheel*sinf(arc)+2*taxi+6/pi*(1-cosf(taxi*pi/3));
    // Once committed pass on the same side until the tail is past. Differential braking swings the nose.
    if(person && phase<=Roll && !dodge && fabsf(person->x)<6 && p.z-person->z<95 && p.z-person->z>-10)
        dodge=person->x>0?-1.f:1.f;
    float want=dodge && person && p.z-person->z>-12?dodge*5.45f:0;
    if(t>=run) want=0;
    float step=std::clamp(want-lane,-dt*4,dt*4);
    if(phase<=Roll) lane+=step;
    else if(phase==Taxi) { step=std::clamp(-lane,-dt*1.15f,dt*1.15f); lane+=step; }
    float gust=(.23f+rough*1.37f)*sinf(t*1.86f)*ease((5-t)/5);
    p.x=lane+gust+wheel*(1-cosf(arc));
    if(t<run) yaw-=atan2f(step,speed*dt+.001f)*ease((run-t)/2);
    if(phase==Taxi) yaw+=atan2f(step,speed*dt+.001f);
    auto contact=[&](V3 a) { return strip::ground(field,flat()(a)); };
    const float left=contact(gear[0]),right=contact(gear[1]),mid=(left+right)*.5f;
    const float slope=atan2f(right-left,2*wheel),nose=atan2f(contact(gear[2])-mid,gear[2].z);
    // Tangent to a 5.5 degree glide, round out over 55 m. Set the first wheel down before rolling level.
    const float d=std::max(0.f,-38*t),rise=.096289f*(d<55?d*d/110:d-27.5f);
    const float flare=ease(1-d/55),bank=(.033f+rough*.032f)*ease(1-t/.28f);
    const float bounce=std::max(0.f,sinf(std::clamp((t-.13f)/.72f,0.f,1.f)*pi))*(.115f+.32f*rough);
    roll=flare*(slope+bank)+(1-flare)*(.012f+.05f*rough)*sinf(t*2.3f);
    pitch=(.018f+.072f*flare)*(1-ease(t/1.12f))+nose*ease(t/1.12f)-.024f*ease((t-.86f)/.35f)*ease((2-t)/.8f);
    V3 threshold{p.x,0,191};
    p.y=strip::ground(field,threshold)*(1-flare)+mid*flare+rise+bounce+wheel*bank*flare;
    rpm=(t<0?.91f:braking()?1.f:t<run?.76f:.41f)*(1-ease((t-stop)/5));
    spin=fmodf(spin+dt*rpm*125,2*pi);
    slide=ease((t-stop-2.7f)/2.25f);
    if(t>=0 && t<run && bounce<.065f && marked<96 && (!marked || strip::gap(p,tracks[0][marked-1])>2.65f)) {
        for(int i=0;i<2;++i) {
            auto a=flat()(gear[i]); a.y=strip::ground(field,a)+.04f;
            tracks[i][marked]=a;
        }
        ++marked;
    }
    if(phase==Parked) stepHeight=strip::ground(field,doorstep());
    if(!person) return;
    V3 rel=relative(*person);
    if(rpm>.1f && rel.z<4 && rel.z>-13 && fabsf(rel.x)<11 && rel.y>-4 && wind<.56f) {
        const float push=std::min(.56f-wind,dt*1.9f*rpm);
        wind+=push;
        *person=*person+kit::ry(yaw)(V3{copysignf(push,rel.x),0,-push*.36f});
    }
    keep_clear(*person);
}
float Machine::floor(V3 a,float plain) const {
    if(phase!=Parked) return plain;
    V3 b=relative(a);
    float y=p.y+sill+b.x*sinf(roll)+b.z*sinf(pitch);
    if(fabsf(b.x)<cabin && b.z>-4.52f && b.z<4.12f) return y;
    if(b.x>=-2.47f && b.x<=-cabin && fabsf(b.z-hatch)<.62f)
        return plain+(y-plain)*std::clamp((b.x+2.47f)/1.38f,0.f,1.f);
    return plain;
}
bool Machine::keep_clear(V3& a) const {
    if(phase==Absent || a.y<p.y-2.3f || a.y>p.y+3.25f) return false;
    V3 b=relative(a),was=b;
    if(phase!=Parked) {
        if(b.z>-8.9f && b.z<7.6f && fabsf(b.x)<5.12f) {
            if(b.z>5.95f && phase>=Pivot) b.z=7.6f;
            else b.x=copysignf(5.13f,b.x);
        }
    } else {
        const bool opening=fabsf(b.z-hatch)<.62f && b.x<0;
        if(a.y>p.y+.61f && fabsf(b.x)<cabin && b.z>-4.8f && b.z<4.4f) {
            b.x=std::clamp(b.x,opening?-cabin:-.73f,.51f);
            b.z=std::clamp(b.z,-3.26f,2.78f);
        } else if(!opening) {
            strip::repel(b,{0,0,.1f},1.39f,5.17f);
            strip::repel(b,{0,0,5.5f},.93f,1.06f);
            strip::repel(b,{0,0,-5.94f},.66f,1.06f);
        }
        for(float side:{-1.f,1.f}) {
            strip::repel(b,{side*wheel,0,0},.48f,.67f);
            strip::repel(b,{side*engine,0,3.42f},1.54f,.34f);
            strip::repel(b,{side*2.25f,0,.42f},.98f,.28f);
        }
    }
    if(strip::gap(was,b)<.0001f) return false;
    a=flat()(b); return true;
}
// She sits in the open doorway. Inwards the lens has the cabin as far as the seat backs, outwards it is free but for the wing.
float Machine::sight(V3 from,V3 to) const {
    const Mat back=kit::rz(-roll)*kit::rx(pitch)*kit::ry(-yaw);
    V3 a=back(from-p); const V3 b=back(to-p),d=b-a;
    constexpr float side=cabin-.02f,top=2.98f,rear=-3.32f,front=-1.58f;
    float open=1;
    if(a.x>-side) {
        // The nearest side of the cabin on the way out, unless that is the doorway.
        const float low[3]={-side,sill,-3.40f},high[3]={.82f,3.18f,2.8f},o[3]={a.x,a.y,a.z},w[3]={d.x,d.y,d.z};
        int through=-1;
        for(int i=0;i<3;++i) if(fabsf(w[i])>1e-5f) {
            const float t=((w[i]>0?high:low)[i]-o[i])/w[i];
            if(t<open) { open=std::max(0.f,t); through=i*2+(w[i]>0); }
        }
        if(through!=0) return open;
        const V3 q=a+d*open;
        if(q.y>=top || q.y<=sill || q.z<=rear || q.z>=front) return open;
        open=1;
    } else if(b.x>-side) {
        const V3 q=a+d*((-side-a.x)/d.x);
        if(q.y>=top || q.y<=sill || q.z<=rear || q.z>=front) return std::max(0.f,(-side-a.x)/d.x);
    }
    if(a.y<3.3f && b.y>3.3f) {
        const float t=(3.3f-a.y)/d.y;
        const V3 q=a+d*t;
        if(fabsf(q.x)<10 && q.z>-.3f && q.z<2.6f) open=t;
    }
    return open;
}
bool door(float pos[3],float& heading) {
    auto b=read();
    if(b.phase!=Parked) return false;
    V3 p=strip::level(b.doorstep());
    pos[0]=p.x; pos[1]=p.y; pos[2]=p.z;
    heading=strip::yaw+b.yaw-pi/2;
    return true;
}
} }
