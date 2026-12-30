// A visual overlay only. No writes to her item position, animation, bounds or clock.
#ifndef MOVES_OFFLINE
#include "posture_play.h"
#include "charge_arm.h" // railway signals
#include "hand_contact.h"
#endif
#include "lara_moves.inl"
#include "joint_limits.h"
#include <algorithm>
#include <cstring>

namespace trmod { namespace moves {
namespace detail {
using namespace street::blend_detail;

Bank& bank() { static Bank b; return b; }

bool Bank::read(FILE* f) {
    uint32_t h[3];
    if (!f || fread(h, sizeof h, 1, f)!=1 || h[0]!=0x31564d4c || !h[1] || h[1]>160) return false;
    Bank next;
    unsigned a=1, b=0;
    const auto get = [&](void* p, size_t n) {
        if (fread(p,1,n,f)!=n) return false;
        const auto bytes = static_cast<uint8_t*>(p);
        for (size_t k=0;k<n;++k) { a=(a+bytes[k])%65521; b=(b+a)%65521; }
        return true;
    };
    next.clips.reserve(h[1]);
    for (unsigned k=0;k<h[1];++k) {
        Clip c{};
        Header& r=c.h;
        if (!get(&r,sizeof r) || !r.move || r.flags>3 || r.count<2 || r.count>600 ||
            !r.name[0] || r.name[23] || std::abs(r.x)>1 || std::abs(r.y)>1) return false;
        for (const Clip& other:next.clips)
            if (r.move==other.h.move && r.x==other.h.x && r.y==other.h.y) return false;
        c.first=unsigned(next.frames.size());
        if ((c.first+r.count)*sizeof(Frame)+h[1]*sizeof(Header)+12>=3000000) return false;
        next.frames.resize(c.first+r.count);
        if (!get(&next.frames[c.first],r.count*sizeof(Frame))) return false;
        for (unsigned i=c.first;i<next.frames.size();++i) {
            if (next.frames[i].plant>15) return false;
            for (const auto& q:next.frames[i].q) {
                float d=0;
                for (auto v:q) d+=float(v)*v;
                if (std::fabs(d-32767.f*32767.f)>200000) return false;
            }
        }
        // A bank newer than this program: what it does not know it leaves lying. One such clip used to cost her all the others.
        if (r.move>LastMove) { next.frames.resize(c.first); continue; }
        next.clips.push_back(c);
    }
    if (next.clips.empty() || ((b<<16)|a)!=h[2] || fgetc(f)!=EOF || ferror(f)) return false;
    clips.swap(next.clips);
    frames.swap(next.frames);
    return true;
}

static V vec(const float p[3]) { return {p[0],p[1],p[2]}; }
static float clamp(float v, float lo, float hi) { return (std::max)(lo,(std::min)(v,hi)); }
static V limit(V v,float d) { const float n=norm(v); return n>d ? v*(d/n) : v; }
static V mix(V a,V b,float w) { return a+(b-a)*w; }
static Mat mix(Mat a,Mat b,float w) {
    return w>=1 ? b : w<=0 ? a : quatToMat(slerpQuat(matToQuat(a),matToQuat(b),w));
}
static Mat approach(Mat a, Mat b, float t) {
    const Quat p=matToQuat(a), q=matToQuat(b);
    const float d=std::fabs(p.x*q.x+p.y*q.y+p.z*q.z+p.w*q.w);
    // Even a cut between opposite poses has at least six samples.
    if (d<.9659258f) t=(std::min)(t,street::pi/(12*std::acos(d)));
    return t>=1 ? b : quatToMat(slerpQuat(p,q,t));
}
static Mat body(const Want& w) {
    return posture::spin({0,1,0},w.yaw)*posture::spin({1,0,0},w.pitch)*posture::spin({0,0,1},w.roll);
}
static V mark(const Want& w,int i) { return vec(i<2 ? w.hand[i] : w.foot[i-2]); }
static V pad(Mat r,int i,Grip grip=Own) {
    // Grip centre and ball of boot as measured for the board (score.py).
    if (i>1) return r.y*8+r.z*32;
    // What the closed hands of her own models touch, from the wrist, the palm first: the bend under the fingers
    // of the one for a ledge, the middle of the fist for the round things. The town's pipes are 27 units from the middle to
    // the outside: such a one lies in the bend of the hand for a ledge.
    const V at=grip==Edge || grip==Seam ? V{4,58,1} : grip==Thick ? V{31,43,1} : grip==Rung || grip==Pole ? V{20,42,2} : V{0,33.8f,0};
    return r.x*(i ? -at.x : at.x)+r.y*at.y+r.z*at.z;
}
V contact(const Pose& p,int i,Grip grip) {
    const Joint& end=p.j[limb[i]+2];
    return end.p+pad(end.r,i,grip);
}
// A hand that carries her weight goes on in the line of the forearm; only the fingers bend. From photographs of people on
// ledges, cracks, bars, ladders and poles. `along` is the forearm, `pole` the way up a pipe or a rope.
static Mat gripping_hand(Grip grip,int i,const Mat& wall,V along,V pole,float closed) {
    constexpr float degree=joint_limits::degree;
    // How far the back of the hand leans in over the thing, and how far a wrist gives.
    constexpr float lean[]={0,32,18,14,0,0}, give[]={0,20,20,25,35,35};
    const V up=wall.y*(-1);
    Mat want;
    if (grip>=Pole) {   // palm from the side, thumb up, the pipe slanting across the palm
        const V in=joint_limits::side(wall.z,pole);
        const V across=cross(pole*(-1),in);
        want=joint_limits::axes(across,pole*std::cos(62*degree)+in*std::sin(62*degree));
    } else {
        const float a=lean[grip]*degree;
        want=joint_limits::axes(wall.z*(i ? -1.f : 1.f),up*std::cos(a)+wall.z*std::sin(a));
    }
    const float bent=std::acos(clamp(dot(along,want.y),-1,1)), most=give[grip]*degree*(.4f+.6f*closed);
    if (bent<=most) return want;
    const V k=unit(cross(along,want.y),wall.x);
    return street::swing(want.y,posture::spin(k,most)*along)*want;
}

struct Pair {
    const Clip* a=nullptr;
    const Clip* b=nullptr;
    float weight=0;
};
#include "stride_pose.inl" // JOY stride
static Pair choose(const Want& w) {
    Pair p;
    float x=w.dir[0], y=w.dir[1];
    if (x*x+y*y<1e-6f) y=1;
    float best=-3, next=-3;
    for (const Clip& c:bank().clips) {
        const Header& r=c.h;
        if (r.move!=w.move) continue;
        if (!r.x && !r.y) return {&c};
        const float score=(x*r.x+y*r.y)*(r.x && r.y ? .70710678f : 1.f);
        if (score>best) { next=best; p.b=p.a; best=score; p.a=&c; }
        else if (score>next) { next=score; p.b=&c; }
    }
    if (p.b && w.move==WallMove && next>0) {
        const auto distance=[&](const Header& c) {
            return std::fabs(std::atan2(y*c.x-x*c.y,x*c.x+y*c.y));
        };
        const float u=distance(p.a->h), v=distance(p.b->h);
        p.weight=u/(u+v);
    }
    return p;
}
static Quat unpack(const int16_t* v) {
    return normQuat({float(v[0]),float(v[1]),float(v[2]),float(v[3])});
}
static uint8_t sample(const Clip& c,float phase,Turns& r) {
    const float f=phase*(c.h.count-1);
    const unsigned k=(std::min)(unsigned(f),unsigned(c.h.count-2));
    const Frame* s=&bank().frames[c.first+k];
    const float t=f-float(k);
    for (int i=0;i<15;++i)
        r.r[i]=quatToMat(slerpQuat(unpack(s->q[i]),unpack(s[1].q[i]),t));
    return s[t>.5f].plant;
}
// GRACE. Where the clip has the hips over the floor under the item, in her own axes, y down.
static V root_at(const Clip& c,float phase) {
    const float f=phase*(c.h.count-1);
    const unsigned k=(std::min)(unsigned(f),unsigned(c.h.count-2));
    const Frame* s=&bank().frames[c.first+k];
    const float t=f-float(k);
    const auto at=[&](int i) { return s->root[i]+(s[1].root[i]-s->root[i])*t; };
    return {at(0),at(1),at(2)};
}
// The lowest of her boot: the sole lies 55 under the ankle, the heel behind it and the ball before it.
static float sole(const Pose& p,int i) {
    const Joint& end=p.j[limb[i]+2];
    return end.p.y+(std::max)((end.r.y*55+end.r.z*56).y,(end.r.y*55-end.r.z*22).y);
}
static bool cycle(Move m) {
    switch (m) {
    case WallIdle: case WallMove: case WallRest: case LedgeIdle: case LedgeMove:
    case AimHook: case RopeHang: case RopeClimb: case RopeDown: case RopeSwing:
    case WallRunL: case WallRunR: case WallStand: case SlideLine: return true;
    default: return false;
    }
}

// The rope supplies the line of tension, not a walking cycle. Integrate
// directions in world space so the shins trail the thighs through a reversal.
struct Link {
    V down{}, speed{};
    V follow(V goal,float k) {
        if (norm(down)<.5f) down=goal;
        speed=limit(speed*.69f+(goal-down)*k,.32f);
        down=unit(down+speed,goal);
        speed=speed-down*dot(speed,down);
        return down;
    }
};
struct Suspension {
    Link hips, thigh[2], shin[2];
    V position{}, velocity{};
    bool tracking=false;
};
static bool suspended(Move m) {
    return m==RopeSwing || m==RopeHang || m==RopeLeap || m==WallRunL || m==WallRunR || m==WallStand || m==WallPush;
}
static void put(float* p,V v) { p[0]=v.x; p[1]=v.y; p[2]=v.z; }

// On a line, from photographs of people on ropes: it passes before the face, both hands hold it above the forehead, one
// close over the other, the elbows before the chest; the back leans away from it and the knees come up to it.
static bool on_line(Move m) { return m==RopeHang || m==RopeSwing || m==RopeClimb || m==RopeDown; }
constexpr float kBehindLine=56, kLeanBack=.27f;
static void pendulum(Suspension& s,Want& w,Pose& p,const Rig& rig,Mat facing,float phase) {
    const V centre=vec(w.body);
    const bool run=w.move==WallRunL || w.move==WallRunR;
    const bool push=w.move==WallPush;
    const bool flight=w.move==RopeLeap;
    const V gravity{0,1,0};
    const V dv=s.tracking ? limit(centre-s.position,160) : V{};
    const V accel=s.tracking ? limit(dv-s.velocity,12) : V{};
    s.tracking=true;
    s.position=centre;
    s.velocity=dv;
    V force=unit(gravity-accel*(900.f/(434*9.81f)),facing.y);
    V rope=facing.y;
    if (w.held&3) {
        const V grip=(w.held&3)==3 ? mix(mark(w,0),mark(w,1),.5f) : mark(w,(w.held&1) ? 0 : 1);
        rope=unit(centre-grip,rope);
    }
    const V normal=unit(vec(w.normal),facing.z*(-1));
    if (run) force=unit(force-normal,force);
    V load=flight ? unit(gravity+dv*.016f,gravity) : unit(rope+force*.24f,rope);
    if (run) load=unit(load+normal*.42f,load);
    if (on_line(w.move) && norm(vec(w.normal))<.5f) load=unit(load+facing.z*kLeanBack,load);
    const V down=s.hips.follow(load,.32f);
    const Mat torso=street::swing(facing.y,down)*facing;
    // Keep the small breathing and head motion of the take.
    p.j[0].r=torso;
    p.j[7].r=mix(torso,p.j[7].r,.11f);
    p.j[14].r=mix(torso,p.j[14].r,.22f);
    const float width=norm(rig.bone[8]-rig.bone[11]);
    const float stride=std::sin(2*street::pi*phase);
    const V across=unit(cross(normal,gravity),facing.x)*(w.move==WallRunL ? -1.f : 1.f);
    for (int i=0;i<2;++i) {
        const float sign=i ? 1.f : -1.f;
        const int a=limb[i], k=limb[i+2];
        const float length=norm(rig.bone[k+1])+norm(rig.bone[k+2]);
        const float arm=norm(rig.bone[a+1])+norm(rig.bone[a+2]);
        // Fall back to a double grip on the supplied line when the controller
        // gives only the rope's rotation. On release, carry speed into the arms.
        if (!flight && !(w.held&3)) {
            const float h=norm(rig.bone[7]+rig.bone[a])+arm-width*(.35f+sign*.18f);
            put(w.hand[i],centre-rope*h+torso.z*(width*.59f));
        }
        const V armWay=flight || ((w.held&3) && !(w.held&(1<<i))) ? unit(dv+torso.x*(sign*width*.26f)-down*(width*.21f),torso.z)
                              : unit(mark(w,i)-centre,rope*(-1));
        // In suspension the up-grip and the torso's down axis are
        // almost antiparallel. A shortest swing has no stable twist here.
        const Mat raised=joint_limits::axes(torso.x,armWay);
        for (int b=0;b<3;++b) p.j[a+b].r=raised;

        V leg=unit(down+force*.26f,down);
        if (push) {
            const float drive=posture::soft(phase*3);
            leg=unit(mix(normal*(-1)+down*.44f,leg,posture::soft(phase*1.6f)),leg);
            leg=unit(leg+torso.z*(drive*(1-phase)),leg);
        } else if (run || w.move==WallStand)
            leg=unit(normal*(-1)+across*(stride*sign*.18f)+down*.72f,leg);
        else if (w.move==RopeHang) leg=unit(leg-torso.x*(sign*.05f),leg);
        else leg=unit(leg+torso.z*(dot(dv,torso.z)/125.f)+torso.x*(sign*(on_line(w.move) ? -.03f : .08f)),leg);
        const V upper=s.thigh[i].follow(leg,.19f);
        const V lower=s.shin[i].follow(unit(upper+force*.30f,upper),.14f);
        const V front=run || push ? unit(torso.x*(sign*.15f)-down,torso.z) : torso.z;
        const float fold=dot(limit(s.thigh[i].speed-s.shin[i].speed,.32f),torso.z);
        const float tuck=push ? (width/length)*(1-posture::soft(phase*3)) :
                         run ? .25f*(1+sign*std::cos(2*street::pi*phase)) :
                         (w.move==RopeHang ? (i ? .80f : .52f) : std::fabs(fold)+norm(s.hips.speed)+
                          (w.move==RopeSwing ? (i ? .46f : .30f) : 0.f));
        const V u=unit(upper+front*tuck,upper), v=unit(lower-front*(w.move==RopeHang ? (i ? .74f : .66f) : w.move==RopeSwing ? tuck*1.25f : tuck),lower);
        p.j[k].r=street::swing(torso.y,u)*torso;
        p.j[k+1].r=street::swing(torso.y,v)*torso;
        // Feet that carry nothing hang with the toes down.
        p.j[k+2].r=run ? street::swing(torso.z,normal*(-1))*torso :
                   on_line(w.move) ? street::swing(torso.z,unit(torso.z+torso.y*.42f))*p.j[k+1].r : p.j[k+1].r;
    }
    if (!flight && !(w.held&3)) w.held|=3;
}

struct Back { V way[4]{}; int ticks[4]{}, loose=0; };      // how each limb goes back to the engine
struct State {
    Suspension chain{};
    Want pending{};
    Tells report{};
    Pose last{};
    Move move=None;
    Pose from{};                    // where she let go, and for how many ticks she has been on the way back
    Back home{};
    int gone=0, enter=0;
    float phase=0, clock=0;
    uint8_t held=0, landed=0;
    Mat fixed[4];
    float yaw=0;                        // GRACE: the way she faced a tick ago
    float weight[4]{}, bend[2]{};
    Palms palms{};
    V hips{}, velocity{}, spine{}, twist{};
    bool live=false;
};
static State state;
void reset() { state=State{}; }
// A hand that lets go opens in four ticks, but not flat: it goes to the next hold.
static void close_hands(Palms& p,Grip grip,uint8_t held) {
    if (grip) p.grip=grip;
    for (int i=0;i<2;++i) p.closed[i]+=clamp((held&(1<<i) ? 1.f : grip ? .3f : 0.f)-p.closed[i],-.22f,.3f);
    if (!grip && p.closed[0]+p.closed[1]<.01f) p={};
}

static void spring(V& x,V& speed,V goal) {
    speed=speed*.32f+(goal-x)*.48f;
    x=x+speed;
}
static void fk(Pose& p,const Rig& rig,int k) {
    const Joint& on=p.j[parent[k]];
    p.j[k].p=on.p+on.r*rig.bone[k];
}
static V shoulder(const Pose& p,int i,V direction) {
    const Mat chest=p.j[7].r;
    V u=chest.inv()*unit(direction);
    const float sign=i ? 1.f : -1.f;
    u.x*=sign;
    const V by=posture::collar(u);
    const float skin=float(posture::sewn());
    return chest*V{sign*posture::held(by.x,-4,5),posture::held(by.y,-posture::kUp-10*skin,4),
                   posture::held(by.z,-8,posture::kAhead_+5*skin)};
}

static Mat gripping_hand(Grip,int,const Mat&,V,V,float);
// She hangs from a bar on straight elbows, as everybody does who is not pulling up: how far the body has to go for that.
// On a line only the upper arm is long; the other hand holds close below it.
static V straight_arms(const Pose& p,const Rig& rig,const Want& w,V origin,const Mat& facade,const V* poles,const float* bend) {
    V by{};
    const bool line=on_line(w.move);
    const int upper=line ? (mark(w,0).y<mark(w,1).y ? 0 : 1) : -1;
    for (int step=0;step<16;++step) for (int i=0;i<2;++i) {
        if (line && i!=upper) continue;
        const int k=limb[i];
        const V root=p.j[k].p+by, to=mark(w,i)-origin;
        const Mat hand=gripping_hand(line ? Pole : Rung,i,facade,unit(to-root,facade.y*(-1)),poles[i],bend[i]);
        const V arm=to-pad(hand,i,line ? Pole : Rung)-root;
        const float far_=norm(arm)-(line ? .985f : .998f)*(norm(rig.bone[k+1])+norm(rig.bone[k+2]));
        by=limit(by+unit(arm)*(far_*.5f),line ? 64.f : 130.f);
    }
    return by;
}

// Solve to the wrist/ankle, not the end of an imaginary stretched arm.
// Transport the last bend plane through a singularity, favour the free side
// of the wall, and use the clip itself for the twist of both bones.
static void solve(Joint* j,const Joint* old,V goal,V pole,V away) {
    const V upper=j[1].p-j[0].p, lower=j[2].p-j[1].p;
    const float a=norm(upper), b=norm(lower);
    const V line=goal-j[0].p, dir=unit(line,unit(upper+lower));
    const auto flat=[&](V v){return v-dir*dot(dir,v);};
    V plane=flat(pole);
    if (norm(plane)<.1f) plane=flat(old[1].p-old[0].p);
    if (norm(plane)<.01f) plane=flat(std::fabs(dir.x)<.7f ? V{1,0,0} : V{0,0,1});
    if (dot(plane,away)<0) plane=plane-flat(away)*(dot(plane,away)/(dot(flat(away),flat(away))+.00001f));
    if (norm(plane)<.001f) plane=cross(dir,std::fabs(dir.x)<.7f ? V{1,0,0} : V{0,0,1});
    const float d=clamp(norm(line),std::fabs(a-b)+.1f,a+b-.05f);
    const float x=(d*d+(a-b)*(a+b))/(2*d);
    const V mid=dir*x+unit(plane)*std::sqrt((std::max)(0.f,a*a-x*x));
    const V second=unit(dir*d-mid), first=unit(mid);
    const V hinge=unit(cross(first,second),j[0].r.x);
    j[0].r=joint_limits::orient(j[0].r,unit(upper),first,hinge);
    j[1].r=joint_limits::orient(j[1].r,unit(lower),second,hinge);
    j[1].p=j[0].p+mid;
    j[2].p=j[0].p+dir*d;
}

#include "climb_joints.inl" // JOY climb
// Align the sole and the knee in the same plane. Starting with the
// toes uphill, turn out only as much as the knee needs to clear the wall.
// The ankle is offset from the contact, so each trial refits the triangle.
static Mat foothold(const Joint* leg,V surface,Mat wall,float sign,const Want& w) { // JOY climb
    const float opening=w.climb_body ? .34f+.35f*w.knee_room+.26f*w.compression : 0.f;
    const V line=surface-leg->p-wall.z*8;
    const float a=norm(leg[1].p-leg->p), b=norm(leg[2].p-leg[1].p);
    const auto toe=[&](float t){return unit(wall.x*(sign*t)-wall.y);};
    const auto clear=[&](float t) {
        const V up=toe(t), delta=line-up*32;
        const V axis=unit(delta,wall.z);
        const float d=clamp(norm(delta),std::fabs(a-b)+.1f,a+b-.05f);
        const float along=(d*d+(a-b)*(a+b))/(2*d);
        const float rise=std::sqrt((std::max)(0.f,a*a-along*along));
        const V knee=axis*along+joint_limits::side(up,axis)*rise;
        // JOY climb. Measure the thigh itself, not the boot's rotation.
        if (opening>0) {
            // Leave ankle room too. A nearly vertical shin can make the
            // ankle cone turn the whole boot over on the next iteration.
            const float tangent=dot(line-knee,wall.z)>24 ? opening : .78f+.47f*w.compression;
            return sign*dot(knee,wall.x)>=tangent*dot(knee,wall.z);
        }
        return dot(line-knee,wall.z)>b*.095f;
    };
    float lo=0, hi=0;
    if (!clear(0)) {
        hi=1.8f;
        for (int j=0;j<9;++j) {
            const float t=(lo+hi)*.5f;
            if (clear(t)) hi=t; else lo=t;
        }
    }
    const V z=toe(opening>0 ? lo : hi); // JOY climb
    return {cross(wall.z,z),wall.z,z};
}

// On a bare wall one stands on the front of the boot: the toe against the stone, the heel out and a little lower.
// A sole laid flat on it would ask for an ankle folded double, and the knee could only pay for that by going sideways.
// The knee goes to the wall, over the boot. `pole` is the way it bends.
static Mat toehold(const Joint* leg,V surface,Mat wall,float sign,const Want& w,V& pole) {
    const V up=wall.y*(-1), side=wall.x*sign;
    const float a=norm(leg[1].p-leg->p), b=norm(leg[2].p-leg[1].p);
    const float open=.12f+.30f*w.knee_room;             // only something in the way of the knee opens it further
    float tilt=.45f;
    Mat boot{};
    for (int j=0;j<6;++j) {
        const V z=unit(wall.z*std::cos(tilt)+up*std::sin(tilt)+side*(open*.6f));
        const V x=unit(cross(wall.y,z),wall.x);
        boot={x,cross(z,x),z};
        const V line=surface-pad(boot,2)-leg->p, axis=unit(line,wall.y);
        const float d=clamp(norm(line),std::fabs(a-b)+.1f,a+b-.05f), along=(d*d+(a-b)*(a+b))/(2*d);
        pole=joint_limits::side(wall.z+up*.8f+side*open,axis);
        const V knee=axis*along+pole*std::sqrt((std::max)(0.f,a*a-along*along));
        const V shin=axis*d-knee;
        // At a right angle to the shin, and bent up from there by what a boot allows.
        const float goal=clamp(std::atan2(dot(shin,wall.z),dot(shin,wall.y))+(w.tread ? .10f : .40f),-.15f,w.tread ? .22f : .80f);
        tilt+=(goal-tilt)*.7f;
    }
    return boot;
}

// The controller places a collision body below the line. Fit the visual
// pelvis to the two supports, leaving enough slack for a loaded knee.
// With both boots marked, the rhythm comes from weight transfer.
static void brace(Pose& p,const Rig& rig,const Want& w,V origin,Mat wall,float phase,bool line) {
    const bool both=(w.held&12)==12;
    const V left=mark(w,(w.held&4) ? 2 : 3)-origin;
    const V right=mark(w,(w.held&8) ? 3 : 2)-origin;
    const V centre=(left+right)*.5f;
    const float length=norm(rig.bone[2])+norm(rig.bone[3]);
    const float width=norm(rig.bone[1]-rig.bone[4]);
    const V rel=centre-p.j[0].p;
    if (norm(rel)>length*1.35f || dot(rel,wall.z)<0) return;
    const bool run=w.move==WallRunL || w.move==WallRunR;
    const bool climb=w.move==RopeClimb || w.move==RopeDown;
    const float cycleTime=2*street::pi*phase;
    const float shift=(run || climb) ? std::sin(cycleTime)*(w.move==WallRunL ? -1.f : 1.f) : 0.f;
    const float high=clamp(dot(right-left,wall.y)/width,-1,1);
    const V across=unit(wall.x+wall.y*(high*.42f+shift*.09f));
    const Mat hips={across,cross(wall.z,across),wall.z};
    const float load=both ? 1.f : .72f;
    const float depth=length*(.515f+(line ? .018f*shift : 0));
    float height=length*.70f+(run || climb ? width*.09f*std::cos(2*cycleTime) : 0.f);
    // Keep the lower ankle within the longer chain's reach.
    height=(std::min)(height,length*.814f-std::fabs(dot(right-left,wall.y))*.5f);
    const V offset=wall.z*(dot(rel,wall.z)-depth)+wall.y*(dot(rel,wall.y)-height);
    p.j[0].p=p.j[0].p+limit(offset,width*1.55f)*load+wall.x*(shift*width*.16f);
    p.j[0].r=mix(hips,p.j[0].r,line ? .04f : .16f);
    // On the line bring the high shoulder forward. This opens the
    // lower elbow instead of trapping it between chest and hand.
    const float stagger=line && (w.held&3)==3 ?
        clamp(dot(mark(w,0)-mark(w,1),wall.y)/width,-1,1) : 0.f;
    const V down=unit(wall.y+wall.z*(line ? .38f : -.12f)-wall.x*(shift*.075f));
    const Mat chest=joint_limits::axes(wall.x+wall.z*(shift*.11f+stagger*.29f),down);
    p.j[7].r=mix(chest,p.j[7].r,climb ? .21f : .13f);
    p.j[14].r=mix(chest,p.j[14].r,.45f);
}

// Seated as a lady is taught to sit, from photographs: the back upright, knees and ankles together, both legs slanted
// to one side with the soles flat, and the hands lying one on the other in her lap.
static float seated(Move move,float phase) {
    return move==SitIdle || move==DoorSeat ? 1.f : move==SitDown || move==SitTurn ? posture::soft((phase-.66f)/.30f) : move==SitUp ? posture::soft(1-phase/.24f) : 0.f;
}
static void sit_gracefully(Pose& p,const Pose& old,const Rig& rig,const Mat& facing,uint8_t busy,float weight) {
    if (weight<=0) return;
    constexpr float knees=29, ankles=27, slant=30, sweep=58, turned=-.20f;   // half the way between them; to her left; the toes with them
    const V middle=(p.j[limb[2]].p+p.j[limb[3]].p)*.5f;
    const float reach=dot((p.j[limb[2]+1].p+p.j[limb[3]+1].p)*.5f-middle,facing.z);
    const float under=(dot(p.j[limb[2]+1].p-middle,facing.y)+dot(p.j[limb[3]+1].p-middle,facing.y))*.5f;
    for (int i=2;i<4;++i) if (!(busy&(1<<i))) {
        Joint* j=p.j+limb[i];
        const float sign=i&1 ? 1.f : -1.f;
        // One foot follows the other.
        const float own=posture::soft(weight*1.5f-(i&1 ? .5f : 0.f));
        const V knee=middle+facing.x*(sign*knees-slant)+facing.y*under+facing.z*reach;
        const float floor=dot(j[2].p-middle,facing.y);
        V ankle=middle+facing.x*(sign*ankles-slant-sweep)+facing.y*floor+facing.z*(reach-14);
        ankle=mix(j[2].p,ankle,own)-facing.y*(std::sin(street::pi*own)*9);
        const V pole=mix(unit(j[1].p-j->p),unit(knee-j->p),own);
        const Mat flat=posture::spin(facing.y,turned)*facing;
        j[2].r=mix(j[2].r,flat,own);
        solve(j,old.j+limb[i],ankle,pole,V{});
        for (int step=0;step<2;++step) {
            const V u=unit(j[1].p-j[0].p), v=unit(j[2].p-j[1].p);
            j->r=joint_limits::orient(j->r,u,u,unit(cross(u,v),j->r.x)*(-1));      // a knee bends the other way than an elbow
            joint_limits::limb(j,i,p.j[0].r);
        }
        fk(p,rig,limb[i]+1);
        fk(p,rig,limb[i]+2);
    }
    const Joint* left=p.j+limb[2]; const Joint* right=p.j+limb[3];
    const V thigh=unit((left[1].p-left[0].p)+(right[1].p-right[0].p),facing.z);
    const V down=unit(facing.y-thigh*dot(thigh,facing.y),facing.y);
    const V lap=mix((left[0].p+right[0].p)*.5f,(left[1].p+right[1].p)*.5f,.50f)-down*47;
    for (int i=0;i<2;++i) if (!(busy&(1<<i))) {
        Joint* j=p.j+limb[i];
        const float sign=i ? 1.f : -1.f;
        const V side=facing.x*sign;
        // The left hand lies on her thighs, the right one over its fingers.
        const V fingers=unit(thigh*.42f-side*.90f+down*(i ? .02f : .10f));
        const Mat lying=joint_limits::axes(down*(i ? -1.f : 1.f),fingers);
        const V wrist=lap+side*(i ? 47.f : 40.f)-thigh*(i ? 14.f : 20.f)-down*(i ? 15.f : 0.f);
        const V pole=side*.60f-facing.z*.75f+facing.y*.45f;
        j[2].r=mix(j[2].r,lying,weight);
        const V before=unit(j[1].p-j->p);
        solve(j,old.j+limb[i],mix(j[2].p,wrist,weight),mix(before,pole,weight),V{});
        const V u=unit(j[1].p-j[0].p), v=unit(j[2].p-j[1].p);
        j->r=joint_limits::orient(j->r,u,u,unit(cross(u,v),j->r.x));
        joint_limits::limb(j,i,p.j[7].r);
        fk(p,rig,limb[i]+1);
        fk(p,rig,limb[i]+2);
    }
}

static void blend(Pose& out,const Pose& from,const Pose& to,float t) {
    for (int k=0;k<15;++k) {
        Joint& j=out.j[k];
        j.r=approach(from.j[k].r,to.j[k].r,t);
        if (!k) { j.p=mix(from.j[k].p,to.j[k].p,t); continue; }
        const auto offset=[&](const Pose& p) {
            const Joint& on=p.j[parent[k]];
            return on.r.inv()*(p.j[k].p-on.p);
        };
        const Joint& on=out.j[parent[k]];
        j.p=on.p+on.r*mix(offset(from),offset(to),t);
    }
}

// A late plane correction can be much larger than the blend that caused
// it. Approach in legal poses, testing the turn again after projection.
static bool small(const Joint* a,const Joint* b) {
    for (int i=0;i<3;++i) {
        const Mat d=a[i].r.inv()*b[i].r;
        if (d.x.x+d.y.y+d.z.z<2.73204f) return false;
    }
    return true;
}
static void finish(Pose& p,const Pose& old,const Rig& rig,int loose=0) {
    const Pose asked=p;
    joint_limits::mend(p.j);
    for (int i=0;i<4;++i) {
        const int k=limb[i];
        if (loose&(1<<i)) {
            for (int b=0;b<3;++b) { p.j[k+b].r=asked.j[k+b].r; if (b) fk(p,rig,k+b); }
            continue;
        }
        const Joint* before=old.j+k;
        Joint* now=p.j+k;
        if (small(before,now)) continue;
        Joint goal[3]={now[0],now[1],now[2]};
        float t=1;
        for (int b=0;b<3;++b) {
            const Mat d=before[b].r.inv()*goal[b].r;
            const float turn=std::acos(clamp((d.x.x+d.y.y+d.z.z-1)*.5f,-1,1));
            t=(std::min)(t,.51f/(turn+.0001f));
        }
        for (int n=0;n<7;++n) {
            for (int b=0;b<3;++b) {
                now[b].r=mix(before[b].r,goal[b].r,t);
                if (b) fk(p,rig,k+b);
            }
            joint_limits::limb(now,i,p.j[7].r);
            if (small(before,now)) break;
            t*=.65f;
        }
        if (!small(before,now)) {
            // At a cone boundary transport the old solution with the parent.
            const int a=parent[k];
            const Mat carry=p.j[a].r*old.j[a].r.inv();
            for (int b=0;b<3;++b) {
                now[b].r=carry*before[b].r;
                if (b) fk(p,rig,k+b);
            }
            joint_limits::limb(now,i,p.j[7].r);
        }
    }
}

// The way back to the engine. A limb goes about one axis at its root and unbends from there; both ends are legal.
constexpr int kLeave=6, kLongest=15;
static float between(const Mat& a,const Mat& b) {
    const Mat d=a.inv()*b;
    return std::acos(clamp((d.x.x+d.y.y+d.z.z-1)*.5f,-1,1));
}
static void along(const Joint* from,const Joint* to,V& way,float u,Joint* out) {
    Quat q=matToQuat(to[0].r*from[0].r.inv());
    if (q.w<0) { q.x=-q.x; q.y=-q.y; q.z=-q.z; q.w=-q.w; }
    V axis{q.x,q.y,q.z};
    const float n=norm(axis);
    float angle=2*std::atan2(n,q.w);
    axis=n>1e-5f ? axis*(1/n) : V{0,1,0};
    if (angle>1.6f && dot(way,axis)<0) { axis=axis*-1.f; angle=2*street::pi-angle; }
    way=axis;
    if (u>=1) { for (int b=0;b<3;++b) out[b].r=to[b].r; return; }
    out[0].r=posture::spin(axis,angle*u)*from[0].r;
    for (int b=1;b<3;++b) out[b].r=out[b-1].r*mix(from[b-1].r.inv()*from[b].r,to[b-1].r.inv()*to[b].r,u);
}
static bool gentle(const Joint* from,const Joint* to,V way,int ticks) {
    Joint was[3]={from[0],from[1],from[2]};
    for (int i=1;i<=ticks;++i) {
        Joint now[3]={to[0],to[1],to[2]};
        along(from,to,way,float(i)/ticks,now);
        for (int b=0;b<3;++b) if (between(was[b].r,now[b].r)>.47f) return false;
        for (int b=0;b<3;++b) was[b]=now[b];
    }
    return true;
}
static void back(Pose& out,const Pose& from,const Pose& last,const Pose& to,const Rig& rig,Back& s,int gone) {
    blend(out,last,to,gone<kLeave-1 ? 1.f/(kLeave-gone) : 1.f);
    for (int i=0;i<4;++i) {
        const int k=limb[i];
        along(from.j+k,to.j+k,s.way[i],(std::min)(1.f,float(gone)/s.ticks[i]),out.j+k);
        fk(out,rig,k+1);
        fk(out,rig,k+2);
    }
    finish(out,last,rig,s.loose);
}
// Which way round each limb goes: the short one, the other if the shoulder stops it there, and if both are
// barred the short one past the limit (a third of a second) rather than a jump at the end.
static Back leave(const Pose& from,const Pose& to,const Rig& rig) {
    Back s;
    for (int turn=0;turn<3;++turn) {
        for (int i=0;i<4;++i)
            for (s.ticks[i]=kLeave-1;s.ticks[i]<kLongest;++s.ticks[i])
                if (gentle(from.j+limb[i],to.j+limb[i],s.way[i],s.ticks[i])) break;
        Back t=s;
        Pose last=from;
        int bad=0;
        for (int n=1;n<=kLongest;++n) {
            Pose out;
            back(out,from,last,to,rig,t,n);
            for (int i=0;i<4;++i) for (int b=0;b<3;++b) if (between(last.j[limb[i]+b].r,out.j[limb[i]+b].r)>.5235f) bad|=1<<i;
            last=out;
        }
        bool all=true;
        for (int i=0;i<4;++i) {
            for (int b=0;b<3;++b) if (between(last.j[limb[i]+b].r,to.j[limb[i]+b].r)>.45f) bad|=1<<i;
            if (!(bad&(1<<i))) continue;
            all=false;
            if (turn==0) s.way[i]=t.way[i]*-1.f;
            else { s.way[i]={}; s.loose|=1<<i; }
        }
        if (all) break;
    }
    return s;
}
static bool reached(const Pose& a,const Pose& b) {
    for (int i=0;i<15;++i) if (between(a.j[i].r,b.j[i].r)>.5235f) return false;
    return true;
}

static bool valid(const Want& w,V origin) {
    if (!w.move || w.move>LastMove /* JOY stride */ || !std::isfinite(w.phase+w.speed+w.tired+w.dir[0]+w.dir[1]) ||
        !std::isfinite(w.yaw+w.pitch+w.roll) || !(norm(vec(w.body)-origin)<2800) ||
        !(norm(vec(w.normal))<10)) return false;
    for (int i=0;i<4;++i) if (((w.held|w.guided)&(1<<i)) && !(norm(mark(w,i)-origin)<1e6f)) return false;
    return true;
}

bool tick(const Rig& rig, Pose& engine, V origin,float yaw,Native native) {
    State& s=state;
    Want w=s.pending;
    s.pending=Want{};
    s.report={};
    if (!valid(w,origin) || (w.move>=RunStop && w.move<=LandRun && !choose(w).a)) { // JOY stride
        if (!s.live) { reset(); return false; }
        if (!s.gone) s.from=s.last;
        ++s.gone;
        close_hands(s.palms,Own,0);
        // The engine has her back when no joint of hers is more than one tick away from it.
        if (s.gone>=kLeave && (s.gone>kLongest || reached(s.last,engine))) { reset(); return false; }
        Pose out;
        Pose release=engine;
        joint_limits::mend(release.j);
        // The limbs go one fixed way from where they let go. Taken anew from
        // every last pose, the way of an arm that has half a turn to go
        // changes sides from tick to tick and it gets nowhere.
        if (s.gone==1) s.home=leave(s.from,release,rig);
        back(out,s.from,s.last,release,rig,s.home,s.gone);
        s.chain={};
        engine=s.last=out;
        s.move=None;
        s.landed=s.held=0;
        return true;
    }
    const bool change=w.move!=s.move;
    if (!s.live) { s.last=engine; s.live=true; s.yaw=w.yaw; }
    // GRACE: whoever stands and is turned about, by a warp or on the spot, takes her boots along: they are placed after her body, and a
    // boot that went on pointing the old way would wring the leg.
    if (w.hips!=Given) {
        const float turned=std::remainder(w.yaw-s.yaw,2*street::pi);
        if (std::fabs(turned)>.001f) {
            const Mat about=posture::spin({0,1,0},turned);
            for (int i=2;i<4;++i) s.fixed[i]=about*s.fixed[i];
            for (Joint& j:s.last.j) { j.p=about*j.p; j.r=about*j.r; }
        }
    }
    s.yaw=w.yaw;
    if (change) {
        s.phase=0;
        s.enter=6;
        if (!s.move) {
            s.hips=vec(w.body)-origin;
            s.velocity=s.twist=s.spine={};
            for (float& v:s.weight) v=0;
        }
        s.move=w.move;
    }
    Pair clips=choose(w);
    if (!clips.a && w.move>Land && w.move<Touch) { // JOY over
        Want spare=w;
        spare.move=w.move==WallTwo ? WallLunge : w.move==QuickPull ? Mantle :
            w.move==HipSlide ? SlideLine : w.move<=HurdleRight ? FlyUp : None;
        if (spare.move) clips=choose(spare);
    }
    const bool loop=clips.a ? (clips.a->h.flags&1)!=0 : cycle(w.move);
    const float ticks=clips.a ? float(clips.a->h.count-1) : loop ? 48.f : 30.f;
    if (w.phase>=0) s.phase=clamp(w.phase,0,1);
    else if (!change) {
        s.phase+=clamp(w.speed,0,8)/ticks;
        s.phase=loop ? s.phase-std::floor(s.phase) : (std::min)(s.phase,1.f);
    }
    // The hook's line and a wire: the wrists lie as the clip has them, but the hands are shut round it.
    const bool line_held=!w.grip && (w.held&3) && (suspended(w.move) || w.move==RopeClimb || w.move==RopeDown || w.move==SlideLine || w.move==CableStart);
    close_hands(s.palms,line_held ? Pole : w.grip,w.held);
    s.report.phase=s.phase;
    s.report.done=!loop && s.phase>=1;
    s.clock=std::fmod(s.clock+1,9000.f);
    const float tired=clamp(w.tired,0,1), effort=tired*tired;
    const float breath=std::sin(s.clock*.101f)*(1+2*tired)+std::sin(s.clock*.209f)*effort;
    const float shake=w.stride ? 0.f : effort*(std::sin(s.clock*1.39f)+.6f*std::sin(s.clock*2.13f));
    Turns r;
    uint8_t planted=0;
    if (clips.a) {
        planted=sample(*clips.a,s.phase,r);
        if (clips.weight>.001f) {
            Turns other;
            sample(*clips.b,s.phase,other);
            for (int k=0;k<15;++k) r.r[k]=mix(r.r[k],other.r[k],clips.weight);
        }
    } else if (!native || !native(w,s.phase,r)) {
        const Mat inv=posture::spin({0,1,0},-yaw);
        for (int k=0;k<15;++k) r.r[k]=inv*posture::square(engine.j[k].r);
    }

    if ((w.move==RunStop || w.move==RunTurn) && w.dir[0]>0) right_plant(r,planted); // JOY stride
    if (w.mirror) right_plant(r,planted); // GRACE
    // The takes of a still woman's hands were made on legs of their own, a little bent and wide. Hers stay as she stands: only what the
    // clip does with the hips from its beginning on goes into them, so that she can lean out over a drop.
    V hips_at=w.hips!=Given && w.hips!=Engines && clips.a ? root_at(*clips.a,s.phase) : V{};
    if (w.easy>=0 && clips.a) {
        for (const Clip& c:bank().clips) if (c.h.move==StandEasy) {
            Turns legs,first;
            sample(c,clamp(w.easy,0,1),legs);
            sample(*clips.a,0,first);
            const V moved=hips_at-root_at(*clips.a,0);
            hips_at=root_at(c,clamp(w.easy,0,1))+V{moved.x*.8f,clamp(moved.y*.35f,0,30),moved.z*.8f};
            r.r[0]=r.r[0]*first.r[0].inv()*legs.r[0];
            for (int k=1;k<7;++k) r.r[k]=legs.r[k];
            break;
        }
    }
    const Mat facing=body(w);
    V away=vec(w.normal);
    away=norm(away)>.01f ? unit(away) : V{};
    const bool line=suspended(w.move) || w.move==RopeClimb || w.move==RopeDown;
    // While both boots are on their way at once the hands still hold her to the same wall.
    const uint8_t standing=uint8_t(w.held|(w.climb_body && w.move!=WallLunge && (w.held&3) ? w.guided : 0));
    const bool support=norm(away)>.5f && (standing&12) &&
        (line || (w.move>=WallIdle && w.move<=WallRest) || w.move==LedgeIdle || w.climb_body); // JOY climb
    const Grip grip=w.grip!=Own ? w.grip : line ? Pole : support ? Edge : Own;
    const V forward=norm(away)>.5f ? away*(-1) : facing.z;
    const V tangent=unit(cross(V{0,1,0},forward),facing.x);
    const Mat facade={tangent,cross(forward,tangent),forward};
    const bool rope_only=on_line(w.move) && norm(away)<.5f;
    const V target=vec(w.body)-origin-(rope_only ? facing.z*kBehindLine : V{});
    spring(s.hips,s.velocity,target);
    s.hips=target+limit(s.hips-target,18);
    Pose goal;
    for (int k=0;k<15;++k) goal.j[k].r=facing*r.r[k];
    if (!clips.a && (line || support)) {
        // An engine hang is only an entry sample. Reconstruct the load
        // from the marks even on levels without a matching bank.
        for (Joint& j:goal.j) j.r=facing;
    }
    if (suspended(w.move)) {
        pendulum(s.chain,w,goal,rig,facing,s.phase);
        planted=0;
    } else s.chain={};
    goal.j[0].p=s.hips+facing.y*breath;
    if (w.hips!=Given) { // GRACE
        const V at=hips_at;
        goal.j[0].p=w.hips==Engines ? engine.j[0].p : vec(w.body)-origin+V{0,at.y,0};
        if (w.hips==Rooted) goal.j[0].p=goal.j[0].p+facing.x*(w.mirror ? -at.x : at.x)+facing.z*at.z;
        s.hips=goal.j[0].p;
        s.velocity=V{};
    }
    if (w.stand) { // JOY pause
        for (int k=1;k<7;++k) fk(goal,rig,k);
        goal.j[0].p.y+=w.ground-origin.y-(std::max)(sole(goal,2),sole(goal,3));
    }
    if (w.stride) {
        goal.j[0].p=target;
        goal.j[0].r=mix(facade,goal.j[0].r,.25f);
        goal.j[7].r=mix(facade,goal.j[7].r,.28f);
        goal.j[14].r=mix(facade,goal.j[14].r,.55f);
    } else if (support) brace(goal,rig,w,origin,facade,s.phase,line);
    if (w.climb_body) load_chest(goal,w,facing); // JOY climb
    fk(goal,rig,7);
    V pull{}, follow{}, poles[2]{};
    for (int i=0;i<4;++i) {
        const bool fixed=((w.held|w.guided)&(1<<i))!=0;
        s.weight[i]=w.stride && fixed ? 1.f : clamp(s.weight[i]+(fixed ? .25f : -.25f),0,1);
        if (!fixed) continue;
        const int k=limb[i];
        fk(goal,rig,k);
        const V reach=mark(w,i)-origin-goal.j[k].p;
        if (support && i>=2) {
            s.fixed[i]={facade.x,facade.z,facade.y*(-1)};
        } else if (i<2 && grip!=Own) {
            // A changing rope direction should never flip palm twist
            // when the grip passes vertically above the shoulder.
            const V dir=unit(reach,facing.y*(-1));
            const V palm=line && support ? unit(dir-facade.y*.64f,dir) : dir;
            s.bend[i]+=clamp((w.held&(1<<i) ? 1.f : 0.f)-s.bend[i],-.34f,.34f);
            poles[i]=line ? unit(mark(w,i)-origin-goal.j[0].p,facade.y*(-1)) : facade.y*(-1);
            s.fixed[i]=gripping_hand(grip,i,facade,palm,poles[i],s.bend[i]);
            if (support && line) {
                // Start the chain at the loaded shoulder. A line through
                // the pelvis gives two opposite arm rolls on a reversal.
                const Mat reachFrame=joint_limits::axes(facade.x,dir);
                goal.j[k].r=goal.j[k+1].r=reachFrame;
            }
        } else if (!(s.held&(1<<i))) {
            s.fixed[i]=goal.j[k+2].r;
            if (i<2) s.fixed[i]=street::swing(s.fixed[i].y,unit(reach))*s.fixed[i];
        }
        // Preserve a closed grip through a change of clips, including twist.
        goal.j[k+2].r=mix(goal.j[k+2].r,s.fixed[i],posture::soft(s.weight[i]));
        const V d=reach-pad(goal.j[k+2].r,i,grip);
        const float extra=norm(d)-norm(rig.bone[k+1])-norm(rig.bone[k+2]);
        if (extra>0) pull=pull+unit(d)*(extra*s.weight[i]);
        if (i<2) follow=follow+unit(d)*s.weight[i];
    }
    // Small compliant correction only. Large misses are returned to the caller.
    V correction=limit(pull,24);
    if (w.climb_body) // JOY climb. Keep the shoulder clear as the elbows load.
        correction=correction-facade.z*(std::max)(0.f,dot(correction,facade.z)-w.pull_room);
    goal.j[0].p=goal.j[0].p+correction;
    spring(s.spine,s.twist,follow+facing.y*(breath*.12f)+facing.x*(shake*.15f));
    const Mat lean=street::swing(facing.y*(-1.f),facing.y*(-1.f)+s.spine*.045f);
    goal.j[7].r=lean*goal.j[7].r;
    goal.j[14].r=mix(Mat{},lean,.5f)*goal.j[14].r;
    for (int k=1;k<15;++k) fk(goal,rig,k);
    for (int i=0;i<2;++i) {
        Joint* j=goal.j+limb[i];
        const V dir=((w.held|w.guided)&(1<<i)) ? mark(w,i)-origin-j->p : j[1].p-j->p;
        const V by=shoulder(goal,i,dir)+facing.y*(shake*(i ? 1.f : -1.f)-w.coil*22); // JOY climb
        for (int k=0;k<3;++k) j[k].p=j[k].p+by;
    }
    if (((grip==Rung && !w.tread) || rope_only) && !w.climb_body && ((w.held|w.guided)&3)==3) {
        const V by=straight_arms(goal,rig,w,origin,facade,poles,s.bend);
        for (Joint& joint:goal.j) joint.p=joint.p+by;
    }
    Pose out;
    const float t=s.enter>0 ? 1.f/s.enter-- : 1.f;
    blend(out,s.last,goal,t);
    if (w.climb_body) { // JOY climb
        const V shift=goal.j[0].p-out.j[0].p;
        for (Joint& joint:out.j) joint.p=joint.p+shift;
    }
    // Work after the blend: a continuing grip survives even a cut between clips.
    // Only infer a plane from contacts on a single facade. On an eave,
    // at a corner or between a rope and a wall there is no common plane.
    const bool plain=w.move>=WallIdle && w.move<=WallRest;
    const bool boots=line && support;
    V plane{};
    bool wall=false;
    if (norm(away)>.1f && (plain || boots)) {
        for (int i=boots ? 2 : 0;i<4;++i) if (w.held&(1<<i)) {
            plane=mark(w,i)-origin;
            wall=true;
            break;
        }
    }
    uint8_t landed=w.stride ? 0 : uint8_t(planted & ~w.held);
    for (int i=0;i<4;++i) {
        const int k=limb[i];
        const uint8_t bit=uint8_t(1<<i);
        Joint* j=out.j+k;
        const bool fixed=((w.held|w.guided)&bit)!=0;
        const float clearance=wall && !fixed && (!boots || i>=2) ?
            (std::min)(dot(j[2].p-plane,away),dot(contact(out,i)-plane,away)) : 100.f;
        if (fixed || clearance<6) {
            V surface=fixed ? mark(w,i)-origin : contact(out,i)+away*(6-clearance);
            const Grip by=fixed && i<2 ? grip : Own;
            // Approach the solved arm in finish(), not an intermediate
            // wrist on the far side of the shoulder. Otherwise the first
            // blend can put the elbow on the wrong side of its cone.
            const bool gripping=fixed && i<2 && line && support;
            const float hold=fixed && !gripping ? posture::soft(s.weight[i]) : 1.f;
            if (gripping) {
                // Solve in the final shoulder frame even during a cut.
                // The mark converges with the blended shoulder offset.
                surface=surface+(j->p-goal.j[k].p);
                j[0].r=goal.j[k].r;
                j[1].r=goal.j[k+1].r;
                j[2].r=s.fixed[i];
                fk(out,rig,k+1);
                fk(out,rig,k+2);
            }
            const float sign=(i&1) ? 1.f : -1.f;
            const V side=facing.x*sign;
            // JOY climb. A free shin folds behind the knee. Beside stone
            // the same sole fit as a planted boot gives the knee clearance.
            const bool freeLeg=w.climb_body && i>=2 && fixed && !(w.held&bit) &&
                (w.move==Catch || w.move==RopeSwing || w.coil>0);
            const bool sole=fixed && i>=2 && !freeLeg && (support || (w.climb_body &&
                (w.move==WallLunge || (w.guided&12)))); // JOY climb
            V bent{};
            const bool toe=sole && w.climb_body; // JOY climb
            if (sole) j[2].r=mix(j[2].r,toe ? toehold(j,surface,facade,sign,w,bent) : foothold(j,surface,facade,sign,w),hold);
            const V end=surface-pad(j[2].r,i,by);
            const bool lap=i>=2 && (w.move==BoatDrive || w.move==BoatBrace || w.move==DoorSeat);      // on a seat her knees stay together
            const V pole=lap ? facing.z-facing.y*.7f-side*.14f : freeLeg ? facing.z+side*.22f : toe ? bent : sole ? j[2].r.z :
                i<2 && support ? cross(unit(end-j->p),facade.x)+side*.20f :
                i<2 && rope_only ? side*.16f+facade.y+facing.z*.30f :
                i<2 && line ? side*.44f+facade.y+away*.34f :
                norm(away)>.1f ? side+away*.65f+facing.y*(i<2 ? .5f : -.35f)
                                : side*.45f+(i<2 ? facing.y : facing.z);
            // A sole's pole already accounts for clearance. Projecting it
            // away from the wall again would force the knee sideways.
            const V block=sole || freeLeg || (i<2 && (line || support)) ? V{} : away;
            const V before=j[1].p-j->p;
            solve(j,s.last.j+k,mix(j[2].p,end,hold),mix(unit(before),pole,hold),block*hold);
            // The IK pole specifies the anatomical bend. Fit local X to
            // that plane before checking the wrist and ankle cones.
            for (int step=0;step<12;++step) {
                const V u=unit(j[1].p-j[0].p), v=unit(j[2].p-j[1].p);
                const V x=unit(cross(u,v),j->r.x)*(i<2 ? 1.f : -1.f);
                j->r=joint_limits::orient(j->r,u,u,x);
                joint_limits::limb(j,i,out.j[7].r);
                // The forearm is known now: the hand goes on from it.
                if (by) j[2].r=mix(j[2].r,gripping_hand(by,i,facade,unit(j[2].p-j[1].p),poles[i],s.bend[i]),hold);
                if (!fixed || hold<1 || norm(contact(out,i,by)-surface)<.005f || step==(by ? 11 : 5)) break;
                solve(j,s.last.j+k,surface-pad(j[2].r,i,by),pole,block);
            }
        } else if (s.weight[i]>0) {
            // Carry the old contact out over four ticks.
            for (int b=0;b<3;++b) {
                j[b].r=mix(j[b].r,s.last.j[k+b].r,s.weight[i]);
                if (b) fk(out,rig,k+b);
            }
        }
    }
    sit_gracefully(out,s.last,rig,facing,uint8_t(w.held|w.guided),seated(w.move,s.phase));
    // Keep the brow gesture in front of the skull after retargeting. In
    // the resting clip leave room for the holsters and let the hands hang
    // at slightly different depths. Never move a grip or a gun hand.
    if (w.move==ShadeEyes || w.move==StandEasy) for (int i=0;i<2;++i) {
        if ((w.held|w.guided|w.arms)&(1<<i)) continue;
        Joint* arm=out.j+limb[i];
        const Mat& chest=out.j[7].r;
        const V side=chest.x*(dot(arm->p-out.j[7].p,chest.x)>0 ? 1.f : -1.f);
        const V palm=arm[2].p+pad(arm[2].r,i);
        V push{};
        if (w.move==ShadeEyes) {
            const V d=palm-(out.j[14].p-chest.y*54.f);
            const float forward=dot(d,chest.z);
            const float radius=norm(d-chest.z*forward);
            if (radius>=114.f || forward< -80.f) continue;
            const float clear=std::sqrt(114.f*114.f-radius*radius);
            push=chest.z*clamp(clear-forward,0.f,105.f);
        } else {
            const float gap=dot(palm-out.j[0].p,side);
            const float sway=std::sin(6.2831853f*w.phase);
            push=side*clamp(119.f-gap,0.f,42.f)+chest.z*(i ? 14.f+4.f*sway : 5.f-4.f*sway);
        }
        if (norm(push)>.2f)
            solve(arm,s.last.j+limb[i],arm[2].p+push,unit(arm[1].p-arm[0].p),V{});
    }
    // A second temporal blend after IK would drag a planted boot along the wall.
    if (w.arms) for (int i=0;i<2;++i) if (w.arms&(1<<i)) { // GRACE: what holds a gun stays as the game has it
        const int k=limb[i];
        for (int b=0;b<3;++b) {
            out.j[k+b].r=engine.j[k+b].r;
            if (b) fk(out,rig,k+b);
        }
    }
    if (w.stride) joint_limits::mend(out.j);
    else finish(out,s.last,rig);
    if (w.climb_body) check_climb(out,rig,w,origin,facade); // JOY climb
    for (int i=0;i<4;++i) if (w.held&(1<<i)) {
        s.report.reach[i]=norm(contact(out,i,i<2 ? grip : Own)-(mark(w,i)-origin));
        if (s.report.reach[i]<(i<2 ? 13.f : 21.f)) landed|=uint8_t(1<<i);
    }
    s.report.plant=uint8_t(landed & ~s.landed);
    s.landed=landed;
    s.held=w.held;
    s.gone=0;
    if (w.move==SnowThrow && w.dir[0]>0) { // JOY winter. Keep the running pose outside the throwing arm.
        for (int i=0;i<15;++i) if (i<8 || i>10) out.j[i]=engine.j[i];
        for (int i=8;i<=10;++i) fk(out,rig,i);
    }
    engine=s.last=out;
    return true;
}
} // detail

#ifndef MOVES_OFFLINE
static void ready();
#else
static void ready() {}
#endif
// Whoever asks before her first special move must not be told there are none: the bank is read by whoever comes first.
bool available(Move move) { ready(); Want w; w.move=move; return detail::choose(w).a!=nullptr; } // JOY winter
void want(const Want& w) {
    if (w.move>=IceGlide && w.move<=IceWobble && detail::state.pending.move) return; // JOY winter
    if (w.move>=RunStop && w.move<=LandRun && detail::state.pending.move) return; // JOY stride
    detail::state.pending=w;
}
Tells tells() { return detail::state.report; }
bool asked() { return detail::state.pending.move!=None; }

#ifndef MOVES_OFFLINE
} // moves
int climb_frames(); // climb.cpp, only a verified set for this level
namespace moves {
namespace {
using namespace detail;
void load() {
    wchar_t path[MAX_PATH];
    if (swprintf_s(path,L"%ls\\trr_city\\lara_moves.bin",module_dir())<0) return;
    FILE* f=nullptr;
    if (_wfopen_s(&f,path,L"rb") || !f) return;
    const bool ok=bank().read(f);
    fclose(f);
    log("moves: %s, %u clips",ok ? "LMV1" : "invalid file",unsigned(bank().clips.size()));
}

bool native_frame(const Want& w,float phase,Turns& r) {
    using namespace both;
    // TR2 has its own compressed frame format. Keep the actual DrawLara
    // sample there. Never treat its animation table as an array of TR1 frames.
    if (eng::two() || w.move==AimHook || w.move==FireHook || w.move==Land || w.move>=RunStop) return false; // JOY stride
    const int base=climb_frames();
    int index=96; // hang
    switch (w.move) {
    case Touch: return false; // JOY over
    case StepOn: case QuickPull: index=102; break;
    case BalanceWalk: case BalanceWobble: index=1; break;
    case BalanceRun: case BentRun: index=0; break;
    case Roll: index=151; break;
    case Mantle: case OverEave: index=102; break;
    case LeapOff: case WallPush: index=75; break;
    case ToyThrow: case ToyRelease: // JOY toys
    case FlyUp: case FlyDown: case RopeLeap: index=34; break;
    case ToySeat: case ToySoft: case ToyRail: case ToyHook: case ToyTilt: return false; // JOY toys
    case WallMove: case RopeClimb: case RopeDown: case WallRunL: case WallRunR:
        if (base>=0) {
            const bool across=w.move==WallRunL || w.move==WallRunR ||
                              (w.move==WallMove && std::fabs(w.dir[0])>std::fabs(w.dir[1]));
            const bool left=w.move==WallRunL || (w.move==WallMove && w.dir[0]<0);
            const bool down=w.move==RopeDown || (w.move==WallMove && w.dir[1]<0);
            index=base+(across ? (left ? 11 : 10) : down ? 8 : 1);
        }
        break;
    case WallIdle: case WallRest: case TurnOut: case TurnIn: case WallStand:
        if (base>=0) index=base+4;
        break;
    default: break;
    }
    const auto table=*reinterpret_cast<uint8_t**>(RVA_ANIMS_PTR.at());
    if (!table) return false;
    const auto rec=table+size_t(index)*ANIM_STRIDE;
    const auto data=*reinterpret_cast<uint8_t* const*>(rec);
    const int rate=rec[8], span=home_draw::field(rec,::tr1::ANIM_FRAME_END)-home_draw::field(rec,ANIM_FIRST_FRAME);
    if (!data || rate<1 || span<0 || span>600) return false;
    const int last=span/rate;
    const float at=phase*last;
    const int i=int(at), j=(std::min)(last,i+1);
    const auto key=[&](int n){return data+size_t(n)*street::bytes(15);};
    if (home_draw::field(key(i),18)!=15 || home_draw::field(key(j),18)!=15) return false;
    street::Frame a{}, b{};
    memcpy(&a,key(i),street::bytes(15));
    memcpy(&b,key(j),street::bytes(15));
    for (int k=0;k<15;++k) {
        const Mat local=mix(street::decode(a.rot[k]),street::decode(b.rot[k]),at-i);
        r.r[k]=k ? r.r[parent[k]]*local : local;
    }
    return true;
}

bool skeleton(Rig& r) {
    const auto object=both::RVA_OBJECTS.at();
    const auto tree=*reinterpret_cast<int32_t**>(both::RVA_BONES_PTR.at());
    const int first=*reinterpret_cast<int32_t*>(object+both::OBJECT_BONE_INDEX);
    if (!tree || first<0 || first>65536 || home_draw::field(object,both::OBJECT_NMESHES)!=15) return false;
    for (int i=1;i<15;++i) {
        const auto b=tree+first+4*(i-1);
        r.bone[i]={float(b[1]),float(b[2]),float(b[3])};
        const float len=norm(r.bone[i]);
        if (len<2 || len>320) return false;
    }
    return r.bone[1].x<0 && r.bone[4].x>0 && r.bone[8].x>0 && r.bone[11].x<0;
}
}

static void ready() {
    static bool loaded=false;
    if (!loaded) { loaded=true; load(); }
}

#include "charge_arm.inl"
// Which hands the game is to draw: the flat ones on a ledge, in a joint or round a thick pipe;
// round a bar, a rung or a rope the resting ones, which close as far as they hold (hand_contact.h).
static void close_on(const Palms& p) {
    const bool thin=p.grip==Rung || p.grip==Pole;
    for (int i=0;i<2;++i)
        contactpose::channel(i,contactpose::Climb).set(thin ? contactpose::Cue{contactpose::id("bat"),p.closed[i],false} : contactpose::Cue{});
    if (!eng::two() && !eng::three()) lara_hd_hands(!p.grip ? 0 : thin ? 1 : 3);
}
void draw(uint8_t* item) {
    using namespace detail;
    const int toss=city::charge::arm.load();
    if ((!state.pending.move && !state.live && !toss) || !item || item!=both::lara_item()) {
        if (item && item==both::lara_item()) close_on({});
        return;
    }
    static uint8_t* owner=nullptr;
    static int level=-1;
    static uint32_t when=0;
    ready();
    if (toss && !eng::two() && !state.pending.move && !state.live && signalArm(item,toss)) return;
    const auto now=*reinterpret_cast<uint32_t*>(both::RVA_LEVEL_TIMER.at());
    if (state.live && (level!=both::level() || owner!=item || now-when>6)) {
        const Want w=state.pending;
        reset();
        want(w);
    }
    if (!state.live || now!=when || state.pending.move) {
        Rig rig;
        Pose p;
        if (!skeleton(rig) || !posture::read(item,p.j)) { reset(); return; }
        const auto pos=reinterpret_cast<const int32_t*>(item+both::ITEM_POS_X);
        const V origin{float(pos[0]),float(pos[1]),float(pos[2])};
        const float yaw=home_draw::field(item,both::ITEM_ROT_Y)*(street::pi/32768);
        owner=item;
        level=both::level();
        when=now;
        const bool moved=tick(rig,p,origin,yaw,native_frame);
        close_on(state.palms);
        if (!moved) return;
    }
    // posture::write normally starts at the chest. Here the two legs and
    // pelvis belong to the very same sample. Do not touch the previous tick.
    int32_t* dst=reinterpret_cast<int32_t*>(item+both::ITEM_JOINT_MATRICES);
    for (int i=0;i<posture::Chest;++i,dst+=12) {
        const Joint& j=state.last.j[i];
        const Mat& m=j.r;
        const float row[]={m.x.x,m.y.x,m.z.x,j.p.x,m.x.y,m.y.y,m.z.y,j.p.y,m.x.z,m.y.z,m.z.z,j.p.z};
        for (int k=0;k<12;++k) dst[k]=int32_t(std::lround(row[k]*16384));
    }
    posture::write(item,state.last.j);
}
#else
void draw(uint8_t*) {}
#endif
} } // trmod::moves
