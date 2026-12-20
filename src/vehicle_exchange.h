// Two actors share one 30 Hz clock and a vehicle-local interaction frame.
// The wrist targets straddle the grip. Never constrain the hands through a car.
#pragma once
#include "balance_response.h"
#include "contact_ik.h"

namespace trmod { namespace motionkit {

struct ActorSpace {
    street::V origin;
    float yaw;
    street::V turn(street::V d,float a) const {
        const float c=std::cos(a),s=std::sin(a);
        return {c*d.x+s*d.z,d.y,c*d.z-s*d.x};
    }
    street::V local(street::V p) const { return turn(p-origin,-yaw); }
    street::V world(street::V p) const { return origin+turn(p,yaw); }
};

// The entrant inherits the chassis rotation, but a pedestrian item has
// yaw only. Sample the patch beside the door in yaw-only coordinates.
// Heights are relative to the car centre, in game units (+Y down).
struct RoadGrade {
    street::Mat car;
    float dx=0,dz=0,centre=0;
    bool valid=false;
    float height(street::V p) const {return centre+dx*(p.x-768)+dz*p.z;}
    street::V down() const {return street::unit({-dx,1,-dz});}
    // Correction along the car Y axis, preserving the ankle's authored
    // clearance above the road. A kerb must not pull a limb off its chain.
    float lift(street::V p) const {
        if(!valid)return 0;
        const auto q=car*p;
        const auto n=down();
        return contact_detail::limit(((height(q)-q.y)*n.y+p.y)/street::dot(n,car.y),96.f);
    }
};
template<class Probe> inline RoadGrade roadGrade(float pitch,float roll,Probe probe) {
    if(!(std::fabs(pitch)<=.45f && std::fabs(roll)<=.45f))return {};
    const float a=probe(512.f,-320.f), b=probe(1024.f,-320.f);
    const float c=probe(512.f,320.f),  d=probe(1024.f,320.f);
    for(float h:{a,b,c,d})if(!(std::fabs(h)<=400.f))return {};
    const float dx=((b-a)+(d-c))/1024.f,dz=((c-a)+(d-b))/1280.f;
    // Reject walls, steps and folded portal seams rather than projecting
    // a plausible-looking but unsafe slope through them.
    if(std::hypot(dx,dz)>.37f || std::fabs((a-b)-(c-d))>24)return {};
    const float cp=std::cos(pitch),sp=std::sin(pitch),cr=std::cos(roll),sr=std::sin(roll);
    const street::Mat car{{cr,cp*sr,sp*sr},{-sr,cp*cr,sp*cr},{0,-sp,cp}};
    return {car,dx,dz,(a+b+c+d)*.25f,true};
}

inline void gradeShift(street::Frame& f,street::V delta) {
    const float v[]={delta.x,delta.y,delta.z};
    const auto shift=[](int16_t x,int d){
        const int n=x+d;
        return int16_t(n<-32768?-32768:(n>32767?32767:n));
    };
    for(int i=0;i<3;++i) {
        const int d=int(std::lround(v[i]));
        f.root[i]=shift(f.root[i],d);
        for(int j=2*i;j<=2*i+1;++j)f.bounds[j]=shift(f.bounds[j],d);
    }
}
inline void gradeFoot(street::Frame& f,const street::Rig& rig,int jointIndex,
                      street::V from,street::V down,float weight) {
    using namespace street;
    if(weight<=0 || norm(from-down)<.003f)return;
    const int i=rig.joint[jointIndex];
    contact_detail::Skeleton s;
    s.read(f,rig,i);
    const auto local=s.w[rig.bones[i].parent].inv()*swing(from,down)*s.w[i];
    f.rot[i]=contact_detail::weighted(f.rot[i],local,weight);
}

struct ExchangeKey {
    ActorSpace driver;
    Balance balance;
    street::V grip;
    float hold, clear, rise, door, brace, reach, tick;
};
constexpr int exchangeEnd=46;
inline bool pairedModel(int model) {return model==137 || model==139;}
inline bool pairedEntry(int model,int side,int driver,bool hasDoorKeys) {
    return street::driver(driver) && side==1 && pairedModel(model) && hasDoorKeys;
}
inline ExchangeKey sampleExchange(float t,int model) {
    using street::ramp;
    const auto b=street::spec(model);
    const auto force=recover(t-17,model==137?.82f:1.f);
    const float turn=ramp(t,6,18)*(1-ramp(t,27,45));
    const float rise=ramp(t,19,33);
    const float out=ramp(t,9,34), step=ramp(t,23,41);
    const float pull=ramp(t,16,25);
    const float hold=ramp(t,10,16)*(1-ramp(t,21,30));
    const float clear=ramp(t,4,15)*(1-ramp(t,28,46));
    const street::V origin={156+632*out+(b.door-488)*step+force.x,0,
                            52+(b.seat+259)*ramp(t,30,45)+force.z-82*ramp(t,11,18)*(1-ramp(t,31,42))-48*ramp(t,21,26)*(1-ramp(t,31,40))};
    return {{origin,.72f*turn},force,{465+203*pull,-468-39*pull,5-24*pull},
            hold,clear,rise,ramp(t,4,12),
            ramp(t,10,17)*(1-ramp(t,35,46)),ramp(t,1,4)*(1-ramp(t,5,10)),t};
}

inline street::V supportOffset(const ExchangeKey& k){
    using street::ramp;
    const float pull=ramp(k.tick,16,26)*(1-ramp(k.tick,30,46));
    return {50*k.clear+145*pull,52*k.hold+20*pull,-187*k.clear-54*pull-76*ramp(k.tick,18,25)*(1-ramp(k.tick,27,44))};
}

// Corrections are on top of authored poses. Ease out before returning control
// to the locomotion clip. The left hand goes to the door, the right to the arm.
inline float reachDriver(street::Frame& f,const street::Rig& rig,const ExchangeKey& k,
                         const RoadGrade& road={}) {
    using namespace street;
    if(!contact_detail::valid(f,rig))return -1;
    const float t=k.tick;
    const float pull=ramp(t,16,26)*(1-ramp(t,30,46));
    const float look=ramp(t,1,11)*(1-ramp(t,30,45));
    const float support=ramp(t,0,10)*(1-ramp(t,31,43));
    gradeShift(f,{0,road.lift({float(f.root[0]),0,float(f.root[2])})*support,0});
    Goals g;
    g.gaze=k.driver.origin+V{0,-540,0};
    g.chest=k.grip;
    g.gazeWeight=look*.86f; g.chestWeight=look*.74f;
    const V root{float(f.root[0]),float(f.root[1]),float(f.root[2])};
    // The fingers curl toward the forearm. Route the palm along its
    // outside and separate the wrists before the passenger swings past.
    const float wrap=ramp(t,18,21);
    const V palm{46+5*wrap,16-6*wrap,12+18*wrap+21*ramp(t,21,23)};
    g.arm[0]={k.grip+palm,root+V{60,97,248},k.hold};
    // RHD saloon hinge at (326,345), 65 degrees of travel.
    const float angle=1.13446f*k.door;
    const V handle{375+335*std::sin(angle),-396,308-335*std::cos(angle)};
    // Retract the latch hand toward the rear hip before the driver passes.
    const float retract=ramp(t,6,14)*(1-ramp(t,23,32));
    const float weight=k.reach+retract;
    const V guard=root+V{-52,-62,-135};
    if(weight>0)g.arm[1]={(handle*k.reach+guard*retract)*(1.f/weight),
                          root+V{49,93,-135},std::fmin(1.f,weight)};
    // Brace one foot at a time rather than moving both ankles with the hips.
    const float brace=ramp(t,10,17)*(1-ramp(t,27,35));
    g.leg[0]={{741,-52,-287},root+V{-180,140,-110},ramp(t,11,18)*(1-ramp(t,31,38))};
    g.leg[1]={{505+60*pull,-52,-162},root+V{-230,140,-38},brace};
    for(auto& leg:g.leg)leg.target.y+=road.lift(leg.target);
    if(!solve(f,rig,g))return -1;
    if(road.valid)for(int i=0;i<2;++i)
        gradeFoot(f,rig,3+i*3,{0,1,0},road.car.inv()*road.down(),g.leg[i].weight);
    // Curl the palm onto the partner's forearm while the wrist stays out
    // of the sleeve. Limit correction because the hand is one rigid bone.
    if(k.hold>0){
        contact_detail::Skeleton s;
        const auto hand=rig.joint[9];
        s.read(f,rig,hand);
        const int parent=rig.bones[hand].parent;
        const V axis=s.w[hand].y;
        const V toward=unit(V{-.79f,.06f,.61f});
        const float dotAngle=std::fmax(-1.f,std::fmin(1.f,dot(axis,toward)));
        const float amount=std::fmin(1.f,.62f/std::fmax(.001f,std::acos(dotAngle)));
        const auto wanted=s.w[parent].inv()*swing(axis,toward)*s.w[hand];
        f.rot[hand]=contact_detail::weighted(f.rot[hand],wanted,k.hold*amount);
    }
    return norm(joint(f,rig,9)-g.arm[0].target);
}

// The window rotates around the front hinge. Keep the other hand on
// the cabin side of the glass until it can swing past the trailing edge.
inline street::V freeWrist(const ExchangeKey& k){
    using namespace street;
    const float fold=ramp(k.tick,18,26);
    const float open=ramp(k.tick,30,38);
    return k.driver.origin+V{-32,-321,122-32*fold}+V{44,-137,144}*open;
}

inline float leaveSeat(street::Frame& f,const street::Rig& rig,const ExchangeKey& k,
                       const RoadGrade& road={}) {
    using namespace street;
    if (!contact_detail::valid(f,rig))return -1;
    const float t=k.tick;
    const auto& a=k.driver;
    // Dip under the roof before straightening, with the spine aimed out of the door.
    const float duck=ramp(t,6,16)*(1-ramp(t,20,29));
    const V lean{k.balance.roll,-1,k.balance.pitch};
    const Mat pelvis=decode(f.rot[0]);
    const V dip=a.local(a.origin+V{.69f*duck,-1,.18f*duck});
    const int chest=rig.bones[rig.joint[7]].parent;
    if(chest<=0 || rig.bones[chest].parent!=0)return -1;
    f.rot[chest]=encode(pelvis.inv()*swing({0,-1,0},dip)*pelvis*decode(f.rot[chest]));
    f.rot[0]=encode(swing({0,-1,0},a.local(a.origin+lean))*decode(f.rot[0]));
    // Follow the tilted cabin through the pull. Return to gravity and the
    // pedestrian floor smoothly once both wrists have separated.
    const float cabin=1-ramp(t,22,41);
    const V anchor{a.origin.x,0,a.origin.z};
    if(road.valid && cabin>0){
        const V root{float(f.root[0]),float(f.root[1]),float(f.root[2])};
        const V carRoot=anchor+a.turn(root,a.yaw);
        const float off=road.lift(anchor)*ramp(t,17,32);
        gradeShift(f,(a.local(road.car*(carRoot+V{0,off,0}))-root)*cabin);
        const Mat yaw{a.turn({1,0,0},a.yaw),{0,1,0},a.turn({0,0,1},a.yaw)};
        const Mat tilt=yaw.inv()*road.car*yaw;
        if(norm(road.car.y-V{0,1,0})>.003f)
            f.rot[0]=contact_detail::weighted(f.rot[0],tilt*decode(f.rot[0]),cabin);
    }
    Goals g;
    const float aware=ramp(t,2,10)*(1-ramp(t,29,45));
    g.gaze=a.local(road.car*V{660,-602,-162});
    g.chest=a.local(road.car*V{875,-490,42});
    g.gazeWeight=aware*.87f; g.chestWeight=aware*.47f;
    const float release=ramp(t,21,29);
    const float clearHand=ramp(t,21,24)*(1-ramp(t,24,30));
    const V target=road.car*(k.grip+V{-14,4,14}+V{193,-90,41}*release+V{0,0,-80}*clearHand);
    const auto pole=[&](V offset){return a.turn(road.car*offset,-a.yaw);};
    g.arm[1]={a.local(target),pole({217,-56,-89}),k.hold};
    const V freeTarget=freeWrist(k)-V{0,road.valid?a.origin.y:0,0};
    g.arm[0]={a.local(road.car*freeTarget),pole({-240,-160,-120}),k.brace};
    const float lead=17+leadPlant, trail=17+trailPlant;
    const float reset=1-ramp(t,39,46);
    const float step=ramp(t,30,39);
    // Carry the ankles over the sill separately. The seated hips are
    // only 151 units above ground, so dangling shins would go below the road.
    const float first=ramp(t,7,lead);
    const float second=ramp(t,12,trail);
    const V nearFoot{223+634*first+214*step,-119+64*first-52*std::sin(first*pi)
                     -64*std::sin(step*pi),323-321*first+314*step-128*std::sin(first*pi)};
    const V farFoot{105+833*second,-119+64*second-50*std::sin(second*pi),
                    342-19*second-218*std::sin(second*pi)-65*ramp(t,20,26)*(1-ramp(t,28,35))};
    const auto foot=[&](V p,float plant){
        p.y+=road.lift(p)*plant;
        return a.local(road.car*p);
    };
    g.leg[1]={foot(nearFoot,first),pole({252,-322,-4}),reset};
    g.leg[0]={foot(farFoot,second),pole({280,-332,119}),reset};
    if(!solve(f,rig,g))return -1;
    if(road.valid){
        const V from=a.turn(unit(V{0,1,0}*(1-cabin)+road.car.y*cabin),-a.yaw);
        const V down=a.turn(road.down(),-a.yaw);
        gradeFoot(f,rig,6,from,down,first*reset);
        gradeFoot(f,rig,3,from,down,second*reset);
    }
    return norm(a.world(joint(f,rig,12))-target);
}
}} // namespace trmod::motionkit
