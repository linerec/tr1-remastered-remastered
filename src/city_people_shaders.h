// GLSL of the people (city_people.cpp). Follows glsl::head of city_shaders.h: its Frame, its units, its light.
#pragma once
namespace trmod { namespace city { namespace glsl {
#include "city_people_marks.inl"

const char* const folk = R"GLSL(
const int BONES = 30, SLOTS = 42;
const uint HIT = 99u, LIE = 103u;        // ActHitBack, ActLieBack: four of each
const uint SWEEP = 145u, BUSK = 147u, SNOW = 148u, BEAR = 132u;         // ActBearAft, and ActHoldAft two further
const uint GUITAR = 219u;
const uint JOSTLED = 159u;                              // ActJostledLeft: that and four more come at once
const float METRE = 434.;
const uint COLD=1u<<22, PACK=1u<<23, PURSE=1u<<24, CAP=1u<<25, SHADES=1u<<26, SCHOOL=1u<<27, SUMMER=1u<<28;
// Place and turn; rows of three clips, look | flags << 16; between rows, second clip's share, third's; more.x: act,
// << 8 the face, << 11 the feet are free, << 12 the manner to add, << 16 speaks, looks, mug, << 19 how much of the
// face, << 26 how loud;
// more.yzw:
// what is looked at. Of the flags 512 says something, 1024 has no eyes for others, 2048 laughs, 4096 is with somebody,
// 8192 is uneasy.
// own: the place that remembers them, << 11 whose it is by now, by a number of five bits, and << 16 who stands in the list where the i-th place is; a number that changes
// with what they do and, << 16, the look whose clothes they wear; how the ground falls along x and along z (floats).
// bent.w: how much of them has made way for the lens, 1 all
struct Folk { vec4 p; uvec4 row; vec4 mix_; uvec4 more; uvec4 own; vec4 bent; vec4 motion; vec4 injury; vec4 ride; };
// how: class | layer << 8 | sizes it has << 16; more: gloss << 8 | when shown << 16; a to e: what is worn, in colours
struct Bit { uint mesh, how, a, b, c, more, d, e; };
// head: its scale up, forward, across, how much it smiles; shape: soles, height in metres, step; hat: scale, how high
struct Look { uint kind; float tall, build, legs; uint skin, hair; uint n; float r; vec4 head, shape, hat;
    Bit bit_[16]; };
struct Joint { vec4 off, inv0, inv1, inv2; };
layout(std430, binding=28) readonly buffer People { Folk person[]; };
layout(std430, binding=23) readonly buffer Looks { Look look[]; };
// figures of SLOTS, then how fat goes on each joint
layout(std430, binding=24) readonly buffer Joints { Joint joint[]; };
struct Own { vec4 p[30], q[30], wound[4], face, across[4], down[4], wet; };
layout(std430,binding=30) readonly buffer Poses { Own ownPose[]; };
)GLSL";

// Which of them the picture and the near shadow map see and how finely; their joints for this frame.
const char* const pose_cs = R"GLSL(
layout(local_size_x=16) in;
layout(std430, binding=22) writeonly buffer Palette { vec4 bone[]; };
layout(std430, binding=25) writeonly buffer Seen { uint seen[]; };
// STATE each: what the head and the eyes are turned by; who that was, whom they look at, until when; the face as it is
// now, ten moves; which manner is added and how much of it; two for each foot: where it stands or what it still has to
// go, which way it points, 0 free 1 stands 2 steps, then where the clip had it and since when; when that was, own.y of
// then, seconds since it changed, how far the hips are let down; the pose of the last picture; and what is still left
// of the one before when they went over into something else.
const uint STATE = 72u, FOOT = 5u, WHEN = 9u, LAST = 10u, LEFT_ = 41u;
layout(std430, binding=27) buffer Gazes { vec4 gaze[]; };
layout(binding=69) uniform sampler2D coatRoof;
layout(binding=57) uniform sampler2D tMotion;       // a row a frame: turns of the joints, then where the hips are
layout(location=0) uniform vec4 uPlane[6];
layout(location=6) uniform vec4 uCast;              // the near shadow map: centre, radius
layout(location=7) uniform vec4 uSize;              // least height in pixels of the three sizes and of anything at all
layout(location=8) uniform ivec4 uCount;            // people, figures
layout(location=9) uniform vec4 uStep;              // seconds since the last picture
layout(location=10) uniform ivec4 uBearing;         // the rows of the first manner's bearing and of what bends them
const int UP[BONES] = int[BONES](-1,0,1,2,3,4,3,6,7,8,9,10,9,12,3,14,15,16,17,18,17,20,0,22,23,24,0,26,27,28);
vec4 q[BONES];
vec3 at[BONES];
uint me;                                            // where the state of this one begins
bool fresh;                                         // nobody was here in the last picture
vec4 turn(vec4 a, vec4 b) { return vec4(a.w*b.xyz+b.w*a.xyz+cross(a.xyz,b.xyz),a.w*b.w-dot(a.xyz,b.xyz)); }
vec3 spin(vec4 a, vec3 v) { return v+2.*cross(a.xyz,cross(a.xyz,v)+a.w*v); }
vec4 lean(vec4 a, vec4 b, float w) { return normalize(mix(a,dot(a,b) < 0. ? -b : b,w)); }
ivec2 row(int j, uint r) { return ivec2(int(r>>12)*32+j,int(r & 4095u)); }     // 4096 rows, then beside them
vec4 key(int j, uint rows, float f) {
    uint first = rows & 0x1FFFFu, next = first+1u-(rows>>17);
    vec4 a = texelFetch(tMotion,row(j,first),0), b = texelFetch(tMotion,row(j,next),0);
    return j < BONES ? lean(a,b,f) : mix(a,b,f);
}
float pulse(float t, float every, float seed) {     // a lid falls and rises in a sixth of a second
    float p = mod(t+seed*every,every);
    return clamp(1.6-abs(p-.08)*20.,0.,1.);
}
float wave(float t, float seed) {                   // between 0 and 1, never the same
    float i = floor(t), f = t-i;
    uint s = uint(int(i)+4096)*7919u^floatBitsToUint(seed);
    return mix(rnd(s),rnd(uint(int(i)+4097)*7919u^floatBitsToUint(seed)),f*f*(3.-2.*f));
}
// Faces, by city_people.h's Mien: lids down, jaw, lips forward, corners up; brows down, their inner ends up, their
// outer
// ends, corners down; lids up, nose and lip up, how the head is held, how far the eyes keep away.
const vec4 FACE[18*3] = vec4[18*3](
    vec4(0.),vec4(0.),vec4(0.),
    vec4(.14,.10,0.,.95),vec4(0.,.05,.25,0.),vec4(0.,0.,.05,0.),
    vec4(.05,.02,0.,0.),vec4(1.,0.,0.,.35),vec4(.35,.45,-.04,0.),
    vec4(0.,.16,0.,0.),vec4(0.,1.,.55,.35),vec4(1.,0.,-.03,.10),
    vec4(.26,0.,0.,0.),vec4(.10,1.,0.,1.),vec4(0.,0.,-.20,.12),
    vec4(.34,0.,.10,0.),vec4(0.,.65,0.,.45),vec4(0.,0.,-.30,.35),
    vec4(.10,0.,0.,.32),vec4(0.,0.,.25,0.),vec4(0.,0.,.12,0.),
    vec4(.16,0.,0.,.55),vec4(0.,.40,0.,0.),vec4(0.,0.,-.04,0.),
    vec4(0.,.38,.15,0.),vec4(0.,.75,1.,0.),vec4(1.,0.,.05,0.),
    vec4(.50,.03,0.,0.),vec4(0.,.25,0.,.35),vec4(0.,0.,-.12,0.),
    vec4(.08,0.,.22,0.),vec4(.40,.10,0.,0.),vec4(0.,0.,.08,.30),
    vec4(.45,.10,0.,0.),vec4(.80,.60,0.,.35),vec4(0.,.55,-.12,0.),
    vec4(.20,.05,0.,0.),vec4(.55,0.,0.,.55),vec4(0.,1.,.03,.20),
    vec4(0.,.20,.05,.22),vec4(0.,.85,.65,0.),vec4(.80,0.,-.06,.06),
    vec4(.24,0.,0.,-.10),vec4(.80,0.,.15,.45),vec4(0.,.45,-.14,.04),
    vec4(.26,0.,0.,.58),vec4(.38,0.,.35,.10),vec4(0.,.38,.03,.26),
    vec4(0.,0.,0.,.60),vec4(0.,0.,.10,0.),vec4(.22,0.,.02,0.),
    vec4(.10,0.,0.,-.08),vec4(.18,0.,0.,.62),vec4(0.,.06,0.,.06));
// Whom this one looks at, and what is still missing to look there. Returns the turn of the head beyond the clip's.
// A foot that stands stays where it stands, however the body turns or what it does next, until it is too far from where
// it should be: then it makes a step there. want: where the clip has the ball of the foot, on the level; high: how far
// off the ground. Returns what to add to that, on the level and as a turn, and how much higher it is.
vec4 stands(uint f, uint other, vec2 want, float yaw, float high, float dt) {
    vec4 a = gaze[me+f], b = gaze[me+f+1u];
    float fast = length(want-b.xy)/(max(dt,1e-3)*METRE), up = 0.;
    bool low = high < .035;
    if (fresh || a.w < 0.) { a = low ? vec4(want,yaw,1.) : vec4(0.); b = vec4(want,0.,0.); fast = 9.; }
    float far = .15*METRE;
    vec3 off = vec3(0.);
    if (a.w == 1.) {
        off = vec3(a.xy-want,mod(a.z-yaw+9.42477796,6.28318531)-3.14159265);
        float gone = max(length(off.xy)/far,abs(off.z)/.55);
        if (!low) a = vec4(off,0.);
        else if (gone > (gaze[me+other].w == 2. ? 2.2 : 1.)) { a = vec4(off,2.); b.z = 0.; }
    } else if (a.w == 2.) {
        b.z += dt/.30;
        float w = 1.-smoothstep(0.,1.,b.z);
        off = a.xyz*w;
        up = sin(3.14159265*min(b.z,1.))*min(.045,.010+.12*length(a.xy)/METRE+.05*abs(a.z));
        if (b.z >= 1.) a = low ? vec4(want,yaw,1.) : vec4(0.);
    } else {
        a.xyz *= exp(-dt*8.);
        off = a.xyz;
        if (low && fast < .30) {
            if (length(off.xy) > .05*METRE || abs(off.z) > .25) { a = vec4(off,2.); b.z = 0.; }
            else a = vec4(want+off.xy,yaw+off.z,1.);
        }
    }
    b.xy = want;
    gaze[me+f] = a; gaze[me+f+1u] = b;
    return vec4(off,up);
}
vec4 arc(vec3 a, vec3 b) {                          // the shortest turn from one way to the other
    a = normalize(a); b = normalize(b);
    return normalize(vec4(cross(a,b),1.0001+dot(a,b)));
}
// A leg from the hip to an ankle somewhere else, its knee as it was; and how the foot turns.
void leg(int a, vec3 goal, vec4 foot) {
    vec3 H = at[a], K = at[a+1], A = at[a+2], ball = at[a+3]-A, toes = vec3(ball.x,0.,ball.z);
    float l1 = length(K-H), l2 = length(A-K), d = clamp(length(goal-H),abs(l1-l2)+.01,(l1+l2)*.9985);
    vec3 u = normalize(goal-H), v = normalize(A-H);
    goal = H+u*d;
    vec3 pole = (K-H)-v*dot(K-H,v)+normalize(toes+vec3(0.,1e-4,0.))*.015;
    pole = spin(arc(v,u),pole);
    pole = normalize(pole-u*dot(pole,u));
    float x = (l1*l1-l2*l2+d*d)/(2.*d);
    vec3 knee = H+u*x+pole*sqrt(max(l1*l1-x*x,0.));
    q[a] = turn(arc(K-H,knee-H),q[a]);
    q[a+1] = turn(arc(A-K,goal-knee),q[a+1]);
    q[a+2] = turn(foot,q[a+2]);
    q[a+3] = turn(foot,q[a+3]);
    at[a+1] = knee; at[a+2] = goal; at[a+3] = goal+spin(foot,ball);
}
float rests(int j) {                                // how high a joint is when the dummy stands
    Joint J = joint[j];
    return -(J.inv0.y*J.inv0.w+J.inv1.y*J.inv1.w+J.inv2.y*J.inv2.w);
}
// Both feet: on ground that falls, too. k: city units in one of the figure's metres.
void feet(int base, Folk e, float k, float dt) {
    float cy = cos(e.p.w), sy = sin(e.p.w), let_down = 0.;
    vec2 fall = vec2(uintBitsToFloat(e.own.z),uintBitsToFloat(e.own.w));
    vec3 ankle[2]; vec4 foot[2];
    for (int s=0;s<2;++s) {
        int a = s == 0 ? 22 : 26;
        vec3 B = at[a+3], A = at[a+2];
        vec2 want = e.p.xz-e.ride.xy+vec2(-cy*B.x+sy*B.z,sy*B.x+cy*B.z)*k;     // by the floor of what carries him
        float high = B.y-rests(base+a+3);
        vec4 o = stands(FOOT+2u*uint(s),FOOT+2u-2u*uint(s),want,e.p.w,high,dt);
        vec4 round_ = vec4(0.,sin(-o.z*.5),0.,cos(o.z*.5));
        vec3 to = B+vec3((-cy*o.x+sy*o.y)/k,o.w,(sy*o.x+cy*o.y)/k), from = spin(round_,A-B);
        vec2 w = vec2(-cy*to.x+sy*to.z,sy*to.x+cy*to.z);
        to.y += dot(fall,w);
        // and the sole lies on it, the more the nearer it is
        float near_ = 1.-smoothstep(.02,.16,high+o.w);
        vec3 n = vec3(cy*fall.x-sy*fall.y,1.,-sy*fall.x-cy*fall.y);
        vec4 tilt = arc(vec3(0.,1.,0.),mix(vec3(0.,1.,0.),n,near_));
        foot[s] = turn(tilt,round_);
        ankle[s] = to+spin(tilt,from);
        let_down = min(let_down,dot(fall,w)*.8);
    }
    // Nor is a leg ever much too short for where its foot stands. The hips go down for that and up again as knees do
    // it, never at once: what is still missing the foot gives.
    vec4 t = gaze[me+WHEN];
    // Plant the good foot while the other knee gives. Set both ankle targets
    // first so the lowering comes out of the knees, not a sliding foot.
    float give=.048*abs(e.injury.y)+.023*max(0.,e.injury.z)
              +.113*max(0.,-e.motion.z)+.015*e.motion.x*(1.+sin(2.*e.motion.y));
    float need = let_down-give;
    for (int s=0;s<2;++s) {
        int a = s == 0 ? 22 : 26;
        float r = (length(at[a+1]-at[a])+length(at[a+2]-at[a+1]))*.997;
        vec3 d = at[a]-ankle[s];
        float level2 = dot(d.xz,d.xz);
        need = min(need,max(-.07,sqrt(max(r*r-level2,.01))-d.y));
    }
    t.w = fresh ? let_down : t.w+(need-t.w)*(1.-exp(-dt*(give>.01?15.:9.)));
    gaze[me+WHEN] = t;
    for (int j=0;j<BONES;++j) at[j].y += t.w;
    leg(22,ankle[0],foot[0]);
    leg(26,ankle[1],foot[1]);
}
// What was done before goes over into what is done now, whatever it was: the difference between the two at the moment
// it changed is there at first and fades.
void go_over(uint act, uint beat, float dt) {
    vec4 t = gaze[me+WHEN];
    const float LONG = act-HIT < 4u || act == 16u || act-JOSTLED < 5u ? .14 : .42;
    if (fresh) t.yz = vec2(uintBitsToFloat(beat),9.);
    else if (floatBitsToUint(t.y) != beat) {
        for (uint j=0u;j<uint(BONES);++j) {
            vec4 was = gaze[me+LAST+j];
            if (dot(was,q[j]) < 0.) was = -was;
            gaze[me+LEFT_+j] = turn(was,vec4(-q[j].xyz,q[j].w));
        }
        gaze[me+LEFT_+uint(BONES)] = vec4(gaze[me+LAST+uint(BONES)].xyz-at[0],0.);
        t.yz = vec2(uintBitsToFloat(beat),0.);
    } else t.z += dt;
    float w = 1.-smoothstep(0.,1.,t.z/LONG);
    if (w > .002) {
        for (uint j=0u;j<uint(BONES);++j) q[j] = turn(normalize(mix(vec4(0.,0.,0.,1.),gaze[me+LEFT_+j],w)),q[j]);
        at[0] += gaze[me+LEFT_+uint(BONES)].xyz*w;
    }
    for (uint j=0u;j<uint(BONES);++j) gaze[me+LAST+j] = q[j];
    gaze[me+LAST+uint(BONES)] = vec4(at[0],0.);
    gaze[me+WHEN] = t;
}
vec4 look_at(uint i, uint id, vec3 rel, float yaw, vec3 ahead, float high, uint flags, uvec4 more, vec4 held) {
    vec4 now = gaze[me], who = gaze[me+1u];
    float t = F.cam.w, own = float(id)*.6180339;
    if (fresh || floatBitsToUint(who.x) != id+1u) {
        now = vec4(0.); who = vec4(uintBitsToFloat(id+1u),-1.,-1e9,who.w);
        for (uint k=2u;k<5u;++k) gaze[me+k] = vec4(0.);
    }
    bool uneasy = (flags & 8192u) != 0u;                // over the shoulder, too
    bool talk = (flags & 4096u) != 0u, busy = (flags & 1024u) != 0u, told = (more.x>>17 & 1u) != 0u;
    if (busy || told) who.yz = vec2(-1.,-1e9);
    else if (t > who.z) {
        uint dice = hash(id*31u+uint(t*7.));
        float best = 1e9;
        who.y = -1.;
        float want = rnd(dice);
        for (int k=0;k<uCount.x;++k) {
                if (k == int(i)) continue;
                vec3 d = (person[k].p.xyz-F.cam.xyz-rel)/METRE;
                float r = length(d.xz);
                if (r > 6. || abs(d.y) > 2. || r < .3) continue;
                float side = abs(mod(atan(d.x,d.z)-yaw+9.42477796,6.28318531)-3.14159265);
                if (side > (talk ? 1.2 : 1.25)) continue;
                float s = r*(talk ? 1. : .5+rnd(dice+uint(k)*97u))*(1.+side);
                uint his = person[k].own.x & 0x7FFu;
                // Who is looked at feels it, and mostly looks back.
                bool met = gaze[his*STATE+1u].y == float(person[i].own.x & 0x7FFu) && r < 4.5;
                if (met) s *= .3;
                else if (!talk && want >= .55) continue;
                if (s < best) { best = s; who.y = float(his); }
            }
        if (who.y < 0. && want >= .55 && want < .72 && length(rel) < 7.*METRE) who.y = -2.;
        who.z = t+(talk ? 2.+3.*rnd(dice+1u) : who.y == -1. ? 1.5+4.*rnd(dice+1u) : .8+1.8*rnd(dice+1u))*(uneasy ? .35
            : 1.);
    }
    vec2 goal = vec2(0.);
    int k = who.y < 0. ? -1 : int(person[int(who.y)].own.x>>16);
    bool at_ = told || who.y > -1.5 && k >= 0 && k < uCount.x || who.y == -2.;
    if (at_) {
        vec3 d = (told ? uintBitsToFloat(more.yzw)-F.cam.xyz : who.y == -2. ? vec3(0.,-60.,0.)
            : person[k].p.xyz-F.cam.xyz
            +vec3(0.,look[person[k].row.w & 0xFFFFu].shape.y*.93*METRE,0.))-rel-vec3(0.,high,0.);
        float a = mod(atan(d.x,d.z)-yaw+9.42477796,6.28318531)-3.14159265;
        float b = atan(d.y,max(length(d.xz),1.));
        // the figure's left is where its yaw turns away from
        goal = vec2(-a-atan(ahead.x,ahead.z),b-asin(clamp(ahead.y,-1.,1.)));
        if (abs(a) > (told ? 2.4 : 1.35)) goal = vec2(0.);
        if (told && (more.x>>8 & 1u) != 0u) {                       // looks past it, and there and back now and then
            float s = abs(a) < .15 ? ((id & 1u) == 0u ? 1. : -1.) : sign(a);
            if (wave(t*.45,own+13.) < .72) goal = vec2(s*(.52-.2*min(abs(a),1.)),-.13);
            else goal *= .55;
        }
    }
    if (uneasy && !at_ && !busy) goal = vec2(wave(floor(t*.8+own*3.),own+1.)*2.2-1.1,-.05);
    goal = clamp(goal,vec2(-1.15,-.55),vec2(1.15,.4));
    // Who is ashamed or low looks down and past others, but not all the time.
    float shy = held.y*(wave(t*.31,own+5.) > .3 ? 1. : .2);
    goal += vec2((id & 1u) == 0u ? shy : -shy,held.x*(told ? .6 : 1.));
    float slow = 1.-exp(-uStep.x*4.), quick = 1.-exp(-uStep.x*22.);
    now.xy += (goal*(at_ ? .82 : 1.)-now.xy)*(uneasy ? min(1.,slow*1.7) : slow);
    // the eyes are there first; between whiles they wander
    vec2 dart = (uneasy ? 1.8 : 1.)*vec2(wave(floor(t*1.1+own*7.),own)-.5,wave(floor(t*.9+own*5.)+77.,own)-.5)*vec2(.34,
        .12);
    now.zw += (clamp(goal-now.xy+dart*(told ? .2 : talk ? .35 : 1.),vec2(-.5,-.3),vec2(.5,.28))-now.zw)*quick;
    gaze[me] = now; gaze[me+1u] = who;
    return now;
}
vec4 about(vec3 axis, float a) { return vec4(axis*sin(a*.5),cos(a*.5)); }
)GLSL"
R"GLSL(
// World-space rotations of a contiguous subtree after FK. Keep all segment lengths
// and the foot solver's original landing points, including on stairs.
void pivotLimb(int first,int last,vec3 root,vec4 rotation){
    for(int j=first;j<=last;++j){
        at[j]=root+spin(rotation,at[j]-root);
        q[j]=turn(rotation,q[j]);
    }
}
void reachLimb(int j,int endJoint,vec3 aim,float w){
    vec4 r=arc(at[j+1]-at[j],aim);
    pivotLimb(j,endJoint,at[j],lean(vec4(0.,0.,0.,1.),r,clamp(w,0.,1.)));
}
// The arm comes from motion. Keep its elbow and wrist lengths when the
// borrowed clip runs across a different torso or a shoulder turns aside.
void carrying(int h, bool high, bool seat, float side, float wide){
    int elbow=h-1, shoulder=h-2;
    vec3 arm=at[h]-at[shoulder];
    vec3 to=at[h];
    to.x=side*max(side*to.x,wide);
    if(high){
        to.x=side*clamp(side*to.x,.24,.33);
        to.y=max(to.y,at[5].y-.37);
        to.z=max(to.z,.235);
    } else {
        to.y=min(to.y,at[shoulder].y-.40);
        to.z=clamp(to.z,-.10,seat?.28:.13);
    }
    pivotLimb(shoulder,h+4,at[shoulder],arc(arm,to-at[shoulder]));
    if(!high && side*at[h].x<wide-.015)
        reachLimb(elbow,h+4,vec3(side*wide,at[h].yz)-at[elbow],.8);
}
void fingers(int h, float side, bool grip){
    int f=h+1;
    vec3 along=at[f]-at[h], thumb=at[f+2]-at[h];
    vec3 palm=side*normalize(cross(along,thumb)+vec3(1e-7));
    vec3 axis=normalize(cross(along,palm));
    pivotLimb(f,f+1,at[f],about(axis,grip?.73:.24));
    pivotLimb(f+1,f+1,at[f+1],about(axis,grip?.77:.31));
}
bool sheltered(vec3 p){
    if(F.over.w<.5) return false;
    vec2 uv=(p.xz-F.over.xy)*F.over.z+.5;
    if(any(greaterThan(abs(uv-.5),vec2(.49)))) return false;
    for(int i=0;i<9;++i){
        vec2 d=vec2(i%3-1,i/3-1)*(.49*METRE*F.over.z);
        if((.5-textureLod(coatRoof,uv+d,0.).r)*80000.>p.y+METRE*1.40) return true;
    }
    return false;
}
void respond(vec4 m,vec4 hurt){
    float wave=sin(m.y), echo=sin(m.y-.91), strike=max(m.z,0.), coil=max(-m.z,0.);
    float stagger=hurt.z, tilt=hurt.w, drag=hurt.y;
    float list=.095*m.x*echo+.117*drag-tilt;
    float pitch=m.x*(.245+.042*wave)+stagger+.21*strike-.29*coil+.096*abs(drag);
    float twist=.125*m.x*wave+.32*tilt+m.w*(.61*coil-.42*strike);
    vec4 torso=turn(about(vec3(0,1,0),twist),turn(about(vec3(0,0,1),list),about(vec3(1,0,0),pitch)));
    pivotLimb(2,21,at[1],torso);
    pivotLimb(4,5,at[4],turn(about(vec3(0,0,1),m.x*(.132+.047*wave)-.7*tilt),
                              about(vec3(1,0,0),-.63*pitch+.07*m.x*echo+.52*stagger)));
    for(int k=0;k<2;++k){
        int j=7+8*k;
        float side=sign(at[j].x-at[3].x), bad=clamp(-side*hurt.x,0.,1.);
        float lead=1.-max(0.,side*m.w);
        float extend=strike*lead, wind=coil*lead;
        float dragArm=.24*echo*side;
        vec3 upper=vec3(side*(.24+.75*wind-.17*extend),-.79+1.01*extend+.15*wind,.41+dragArm+.57*extend-.98*wind);
        vec3 lower=vec3(side*(.13-.19*extend),-.26+dragArm+.44*extend+.75*wind,1.);
        // An injured shoulder hangs clear of the rib cage. Fold the elbow without
        // dragging the entire hand through the chest, including on the return.
        float w=max(m.x,bad);
        reachLimb(j,j+6,mix(upper,vec3(.19*side,-1.,.04),bad),w);
        reachLimb(j+1,j+6,mix(lower,vec3(-.11*side,-.71,.46),bad),w);
        pivotLimb(j+2,j+6,at[j+2],about(vec3(1,0,0),.32*m.x+.16*m.x*wave-.33*extend));
    }
}
)GLSL"      // no literal may be longer than 16 k
#include "cyclists_pose.inl"
#include "driver_seats.inl"
R"GLSL(
void main() {
    uint i = gl_GlobalInvocationID.x;
    if (i >= uint(uCount.x)) return;
    Folk e = person[i];
    int poseId=int(-100.-e.injury.w);
    if (poseId>=0) e.injury=vec4(0.);
    uint id = e.row.w & 0xFFFFu;
    Look l = look[id];
    vec3 rel = e.p.xyz-F.cam.xyz, mid = rel+vec3(0.,.5*l.shape.y*METRE,0.);
    bool hit = (e.more.x & 255u)-HIT < 8u;                          // they lie up to two metres from where they stood
    float far = max(length(mid),1.), r = l.r*METRE*(hit ? 2.2 : 1.);
    if (poseId>=0) r+=12.*METRE;
    float px = l.shape.y*METRE/far*abs(F.proj[1][1])*F.port.y*.5;
    // More lines show more, but not so much more that the finest meshes are worth it all the way down the street.
    vec3 step_ = uSize.xyz*sqrt(max(1.,F.port.y/720.));
    if (e.motion.w < -10.) step_.xy *= vec2(2.4,2.2);
    if (abs(e.motion.w+9.) < .01) step_ *= vec3(2.1,2.7,2.4);
    uint view = 1u+uint(px < step_.x)+uint(px < step_.y)+uint(px < step_.z);
    if (px < uSize.w) view = 0u;
    if (abs(e.motion.w+7.25)<.31) {
        if (far < 60.*METRE) view = clamp(view,1u,3u);
        else if (far < 210.*METRE) view = 4u;
    }
    for (int k=0;k<6;++k) if (dot(uPlane[k].xyz,mid)+uPlane[k].w < -r) view = 0u;
    uint near_ = 0u;
    if (uCast.w > 0.) {
        vec3 c = mid-uCast.xyz;
        if (max(abs(dot(c,F.light[0].xyz)),abs(dot(c,F.light[1].xyz))) < uCast.w+r) near_ = 1u+uint(px < step_.x*.8)
            +uint(px < step_.y*.7);
        near_ = near_ != 0u ? max(near_,2u) : 0u;
        if (abs(e.motion.w+9.) < .01 && px < 42.) near_ = 0u;
    }
    seen[i] = view | near_<<4;
    if ((view | near_) == 0u) return;

    int figure = int(l.kind & 255u), base = figure*SLOTS, fat = uCount.y*SLOTS;
    for (int j=0;j<BONES;++j) {
        vec4 a = key(j,e.row.x,e.mix_.x);
        if (e.mix_.z > 0.) a = lean(a,key(j,e.row.y,e.mix_.y),e.mix_.z);
        q[j] = a;
    }
    // The shoulders turned for somebody who passes: held like that instead of what the clip has. bents(), people_acts.py
    bool grown = (l.kind & 255u) < 4u;
    if (grown && e.bent.x != 0.) {
        uint r = uint(uBearing.y)+(e.bent.x > 0. ? 2u : 0u)+(l.kind & 1u);
        for (int j=1;j<=14;++j) if (j < 7 || j == 14) q[j] = lean(q[j],texelFetch(tMotion,row(j,r),0),min(abs(e.bent.x),1.));
    }
    // The bearing of a manner, on what the clip does; another one comes when the first has gone.
    uint manner = e.more.x>>12 & 15u;
    me = (e.own.x & 0x7FFu)*STATE;
    vec4 shown = gaze[me+4u];
    float dt = uStep.x, passed = F.cam.w-gaze[me+WHEN].x;
    float whose = float(e.own.x>>11 & 31u);              // a newcomer has nothing to do with who was here before
    fresh = passed < 0. || passed > dt+.25 || dt > .5 || gaze[me+1u].w != whose;
    gaze[me+1u].w = whose;
    if (fresh) shown.zw = vec2(float(manner),1.);
    else if (uint(shown.z) == manner) shown.w = min(1.,shown.w+uStep.x*2.5);
    else { shown.w -= uStep.x*2.5; if (shown.w <= 0.) shown.zw = vec2(float(manner),0.); }
    gaze[me+4u] = shown;
    if (shown.z > .5 && shown.w > 0. && grown) {
        uint r = uint(uBearing.x)+uint(shown.z)*2u+(l.kind & 1u);
        float w = smoothstep(0.,1.,shown.w)*float((uint(e.mix_.w)>>5)&127u)/127.;
        for (int j=1;j<=14;++j) if (j < 7 || j == 14)
            q[j] = turn(q[j],normalize(mix(vec4(0.,0.,0.,1.),texelFetch(tMotion,row(j,r),0),w)));
    }
    if (grown) for (int k=0;k<2;++k) {                  // knocked: to the right or left, ahead or back
        float much = e.bent[1+k];
        if (much == 0.) continue;
        uint r = uint(uBearing.y)+4u+uint(k)*4u+(much < 0. ? 2u : 0u)+(l.kind & 1u);
        for (int j=1;j<BONES;++j)
            q[j] = turn(q[j],normalize(mix(vec4(0.,0.,0.,1.),texelFetch(tMotion,row(j,r),0),min(abs(much),1.))));
    }
    vec4 hips = key(BONES,e.row.x,e.mix_.x);
    if (e.mix_.z > 0.) hips = mix(hips,key(BONES,e.row.y,e.mix_.y),e.mix_.z);
    // One arm or both from a third clip: an umbrella up, bags in the hands.
    uint arms = e.row.w>>30;
    bool umbrella=e.ride.w!=0.;
    bool spread=e.ride.w>0. && !sheltered(e.p.xyz);
    if (e.mix_.w>=4096.) for (int j=4;j<=5;++j) q[j]=lean(q[j],key(j,e.row.z,fract(e.mix_.w)),.80);
    if (arms != 0u) {
        float f = fract(e.mix_.w);
        if ((arms & 1u) != 0u) for (int j=14;j<22;++j) q[j] = lean(q[j],key(j,e.row.z,f),.94);
        if ((arms & 2u) != 0u) for (int j=6;j<14;++j) q[j] = lean(q[j],key(j,e.row.z,f),.94);
    }
    bool man = (l.kind & 255u) < 4u, near = view != 0u && view < 3u;
    at[0] = hips.xyz;
    if (view != 0u) go_over(e.more.x & 255u,e.own.y & 0xFFFFu,dt);
    hips.xyz = at[0];
    // hips' height of this figure against the neutral one, its ankle's height, the soles
    vec4 tail = joint[base+35].off;
    vec3 h = hips.xyz*2.;
    h.y = tail.y+(h.y-tail.y)*l.legs;
    at[0] = h*tail.x;
    for (int j=1;j<BONES;++j) {
        int u = UP[j];
        vec3 s = 1.+joint[fat+u].off.xyz*l.build;
        if (u == 22 || u == 23 || u == 26 || u == 27) s.x *= l.legs;            // a bone's own x runs along it
        at[j] = at[u]+spin(q[u],joint[base+j].off.xyz*s);
        q[j] = turn(q[u],q[j]);
    }
    uint does = e.more.x & 255u;                        // who falls or lies does not stand on his feet
    bool freely = (e.more.x>>11 & 1u) != 0u;            // climbs, hangs, lies: a film's
    bool cyclist = e.motion.w < -1.5 && e.motion.w > -6.5 && e.motion.z < -.5;
    bool driver = abs(e.motion.w+8.) < .01;
    uint pvar = uint(max(0., floor((e.ride.z < 0. ? -1. - e.ride.z : e.ride.z) + .5)));
    float hscale = 1. + (float((pvar >> 8) & 15u) - 8.) * .0075;
    // A deckchair's low point, in city units, and the hip pad over it.
    // Translate the whole recorded sitting pose before the foot solve.
    bool chair = abs(e.motion.w+7.5)<.04;
    bool grip = abs(e.motion.w+7.)<.04;
    vec3 contact = e.motion.xyz;
    if (chair || grip) e.motion = vec4(0.);
    if (chair) {
        vec3 centre = (at[22]+at[26])*.5;
        vec3 shift = vec3(0.,(contact.y+42.)/(l.tall*hscale*METRE)-l.shape.x,0.)-centre;
        for(int j=0;j<BONES;++j) at[j]+=shift;
    }
    if(cyclist) seatedRide(e,l.tall*hscale,l.shape.x);
    else if(man && !hit && !freely && (e.motion.x>0. || any(notEqual(e.injury,vec4(0.))))) respond(e.motion,e.injury);
    if (driver) {
        in_seat(e.motion.xyz,l.tall*hscale*METRE,l.shape.x);
        e.motion = vec4(0.);
    } else if (chair) {
        // Let the knees bend to the beach slope while the hips stay on the sling.
        for (int a=22;a<=26;a+=4) {
            vec3 ankle=at[a+2];
            vec3 toe=at[a+3];
            ankle.y+=.044+rests(base+a+3)-toe.y+dot(contact.xz,vec2(-toe.x,toe.z));
            leg(a,ankle,vec4(0.,0.,0.,1.));
        }
    } else if (!cyclist && man && near && !hit && !freely && does != 16u && does != 17u) feet(base,e,l.tall*hscale*METRE,dt);
    else if (view != 0u) gaze[me+FOOT].w = gaze[me+FOOT+2u].w = -1.;
    if (view != 0u) gaze[me+WHEN].x = F.cam.w;
)GLSL"
R"GLSL(
    // A hand on the bucket handle or both on the ends of a winding frame.
    // The recorded elbow supplies the pole, as on the steering wheel.
    if (grip && contact.y>0.) for (int side=0;side<2;++side) {
        if (side==0 && contact.x>0.) continue;
        int j = 7+8*side;
        vec3 target = vec3((side==0 ? 1. : -1.)*abs(contact.x),contact.y,contact.z)/(l.tall*hscale*METRE);
        target.y-=l.shape.x;
        // Let the clavicle follow a reach before the elbow straightens.
        float reach=length(at[j+2]-at[j+1])+length(at[j+1]-at[j]);
        float extra=max(0.,length(target-at[j])-reach*.988);
        if(extra>0.) reachLimb(j-1,j+6,at[j]-at[j-1]+normalize(target-at[j])*min(.074,1.12*extra),1.);
        vec3 a=at[j], b=at[j+1], c=at[j+2];
        float h=length(b-a), r=length(c-b), d=clamp(length(target-a),abs(h-r)+.01,(h+r)*.998);
        vec3 u=normalize(target-a), pole=b-a+vec3((side==0 ? .035 : -.035),-.07,-.05);
        float t=(h*h-r*r+d*d)/(2.*d);
        vec3 aim=u*t+normalize(pole-u*dot(pole,u))*sqrt(max(0.,h*h-t*t));
        reachLimb(j,j+6,aim,1.);
        reachLimb(j+1,j+6,a+u*d-at[j+1],1.);
    }
    vec4 mien = vec4(0.), eyes = vec4(0.), brow = vec4(0.);     // FACE's moves, the first two of eyes are their turn
    uint flags = e.row.w>>16 & 0x3FFFu;
    if (man && !hit && !freely) {
        bool bags=(flags & 2u)!=0u, case_=(flags & 256u)!=0u && arms==1u;
        bool seat=does==6u || does==25u;
        float width=.304+.045*l.build+(seat?.038:0.);
        if (bags || case_ || umbrella) carrying(17,spread,seat,-1.,width);
        if (bags) carrying(9,false,seat,1.,width);
        // A purse is against the small of the back. Redirect an idle
        // wrist only if its recorded gesture would go through that volume.
        bool loaded=(look[e.own.y>>16].bit_[0].how & (PACK|PURSE))!=0u;
        if(near && !bags && !case_ && !umbrella && (loaded || seat) && !hit){
            for(int h=9;h<=17;h+=8){
                float side=h==9?1.:-1.;
                vec3 r=at[h]-at[0];
                if(loaded && r.z<-.06 && abs(r.x)<.22 && r.y<.46)
                    carrying(h,false,seat,side,.255);
                else if(seat && r.z<.115 && side*r.x<.20)
                    reachLimb(h-1,h+4,vec3(side*.185,at[h].y,at[0].z+.22)-at[h-1],.82);
            }
        }
        if (near) {
            fingers(17,-1.,bags || case_ || umbrella);
            fingers(9,1.,bags);
        }
    }
    if (near && man) {
        uint face = min(uint(e.mix_.w) & 31u,17u)*3u;
        float felt = float(e.more.x>>19 & 127u)/127.;
        vec4 hold = FACE[face+2u]*felt;
        vec4 fore = joint[base+35].inv1;
        vec4 g = look_at(i,id,rel,e.p.w,spin(q[5],fore.xyz),(at[5].y+.09)*l.tall*METRE,flags,e.more,hold.zwzw);
        if (cyclist) g.xy = vec2(0.);   // follow the shoulder check
        // the neck does a third of it, and the head goes where the neck takes it
        vec4 a = turn(about(vec3(0.,1.,0.),g.x*.35),about(vec3(1.,0.,0.),-g.y*.3));
        vec3 lever = spin(vec4(-q[4].xyz,q[4].w),at[5]-at[4]);
        q[4] = turn(a,q[4]);
        at[5] = at[4]+spin(q[4],lever);
        vec4 b = turn(about(vec3(0.,1.,0.),g.x),vec4(0.,0.,0.,1.));
        vec3 across = spin(b,vec3(1.,0.,0.));
        q[5] = turn(about(across,-g.y),turn(b,q[5]));
        float t = F.cam.w, own = float(id)*.6180339, o1 = fract(own), o2 = fract(own*7.3);
        vec4 m0 = gaze[me+2u], m1 = gaze[me+3u], m2 = gaze[me+4u];
        // A face comes in .4 seconds and goes in one and a half.
        vec4 g0 = FACE[face]*felt, g1 = FACE[face+1u]*felt, k0 = step(abs(m0),abs(g0)), k1 = step(abs(m1),abs(g1));
        vec2 k2 = step(abs(m2.xy),abs(hold.xy));
        float quick = uStep.x > .5 ? 1. : 1.-exp(-uStep.x*5.8), late = uStep.x > .5 ? 1. : 1.-exp(-uStep.x*1.55);
        m0 += (g0-m0)*mix(vec4(late),vec4(quick),k0); m1 += (g1-m1)*mix(vec4(late),vec4(quick),k1);
        m2.xy += (hold.xy-m2.xy)*mix(vec2(late),vec2(quick),k2);
        gaze[me+2u] = m0; gaze[me+3u] = m1; gaze[me+4u] = m2;
        mien = m0; brow = m1;
        eyes = vec4(g.zw*.72,m2.xy);
        mien.x = max(mien.x,max(pulse(t,2.7+2.6*o1,o2),pulse(t,6.1+3.*o2,o1)));
        mien.w += l.head.w*(1.-.8*felt)+.12*(wave(t*.23,own)-.5)*(1.-felt);
        if ((flags & 512u) != 0u || (e.more.x>>16 & 1u) != 0u) {
            float loud = float(e.more.x>>26)/63.;
            float on = loud > 0. ? 1. : smoothstep(.34,.5,wave(t*.42,own+3.));
            float open_ = loud > 0. ? sqrt(loud)*(.35+.65*wave(t*7.,own+5.)) : pow(wave(t*8.5,own+5.),1.6);
            mien.y += on*(.04+.55*open_);
            mien.z += on*max(0.,wave(t*5.1,own+9.)*1.5-.75);
            mien.w += on*.25*(wave(t*2.3,own+11.)-.35);
            brow.yz += on*.35*max(0.,wave(t*1.3,own+17.)-.55);
        }
        if ((flags & 2048u) != 0u) {
            mien.y += .22+.25*wave(t*5.,own); mien.w = max(mien.w,.95); mien.x = max(mien.x,.35);
        }
        uint act = e.more.x & 255u;
        if (act == 8u) mien.y = .16*wave(t*3.2,own);
        if (act-LIE < 4u) { mien = vec4(1.,.10,0.,0.); brow = vec4(0.); eyes = vec4(0.); }
        if (act == 15u || act == 27u || act == 16u) { mien.y = .5; brow.yz = vec2(1.,.6); eyes.z = 1.; }
        mien.x = .11+.86*mien.x + e.motion.x*.095;
        brow.w=max(brow.w,.26*(1.-mien.y));
        mien.y += e.motion.x*(.15+.09*sin(e.motion.y))+.34*max(0.,e.motion.z);
        brow.x += .18*e.motion.x;
        mien = clamp(mien,vec4(0.,0.,0.,-.5),vec4(1.)); brow = clamp(brow,0.,1.);
    }
    float k = l.tall*hscale*METRE, cy = cos(e.p.w), sy = sin(e.p.w);
    mat3 world = mat3(vec3(-cy,0.,sy),vec3(0.,1.,0.),vec3(sy,0.,cy))*k;     // its left is -x when it looks north
    float lift = l.shape.x;                             // soles
    if (grown && poseId>=0) {
        float w=ownPose[poseId].face.w;
        vec4 un=about(vec3(0,1,0),e.p.w);
        for (int j=0;j<BONES;++j) {
            vec3 d=ownPose[poseId].p[j].xyz-e.p.xyz;
            vec3 v=vec3(-cy*d.x+sy*d.z,d.y,sy*d.x+cy*d.z)/k;
            at[j]=mix(at[j],v-vec3(0,lift,0),w);
            q[j]=lean(q[j],turn(un,normalize(ownPose[poseId].q[j])),w);
        }
    }
    uint o = i*uint(SLOTS)*3u;
    for (int j=0;j<SLOTS;++j) {
        Joint J = joint[base+j];
        mat3 m = mat3(1.);
        vec3 t = vec3(0.), s = vec3(1.);
        int from = j;
        if (j < BONES) { t = at[j]; s += joint[fat+j].off.xyz*l.build; if (j == 22 || j == 23 || j == 26
            || j == 27) s.x *= l.legs; if (j == 5) s *= l.head.xyz*(cyclist && e.motion.x < -.5 ? .48 : 1.); }
        else if (j == 30 || j == 31) {                   // hangs from the palm, a little with the arm
            from = -1;
            int hand = j == 30 ? 9 : 17;
            t = at[hand]+spin(q[hand],J.off.xyz);
            // The crook stays at the palm. Even the low rim clears the
            // crown. A closed canopy hangs by the same handle.
            if(j==31 && umbrella){
                if(spread){
                    float top=max(at[5].y+.68,2.24/l.tall);
                    vec3 stem=vec3(-.165,top,.106)-t;
                    vec3 side=normalize(cross(stem,vec3(0.,0.,1.)));
                    m=mat3(side,stem/.80,normalize(cross(side,stem)));
                } else {
                    float length_=clamp((t.y-.06)/.85,.24,.64);
                    m=mat3(vec3(1.,0.,0.),vec3(0.,-length_,0.),vec3(0.,0.,-1.));
                }
            }
        } else if (j == 32) {                           // a hat: modelled upright round the joint of the head
            from = -1;
            m = mat3(1.);
            vec4 h = turn(q[5],vec4(-joint[base+34].off.xyz,joint[base+34].off.w));
            float lift = e.motion.w == -14. ? .085*smoothstep(.23,.54,e.motion.y)*(1.-smoothstep(.74,1.2,e.motion.y)) : 0.;
            t = at[5]+spin(h,vec3(0.,l.hat.w+lift,0.));
            m = mat3(spin(h,vec3(l.hat.x,0.,0.)),spin(h,vec3(0.,l.hat.y,0.)),spin(h,vec3(0.,0.,l.hat.z)));
        }
        else if (j == 33) { from = 3; t = at[3]; s += joint[fat+3].off.xyz*l.build; }
        else if (j == 41 && (does == SWEEP || does == SNOW || does == BUSK || does == GUITAR
            || (e.more.x & 255u) == BEAR || (e.more.x & 255u) == BEAR+2u)) {
            // What both hands hold lies between them, however they move: a broom and a shovel along the way from the
            // lower hand to the upper one, a guitar from the belly to the hand at its neck, a stretcher straight ahead.
            from = -1;
            uint act = e.more.x & 255u;
            vec3 a = at[9]+spin(q[9],joint[base+40].off.xyz), b = at[17]+spin(q[17],J.off.xyz);
            vec3 way = vec3(0.,1.,0.), ahead_ = vec3(0.,0.,1.);
            float far_ = 1.;
            t = .5*(a+b);
            if (act == SWEEP || act == SNOW) {
                t = a.y < b.y ? a : b;
                way = normalize((a.y < b.y ? b-a : a-b)+vec3(0.,.02,0.));
                far_ = clamp(t.y/max(way.y,.35),.6,act == SWEEP ? 1.35 : .98);
            } else if (act == BUSK || act == GUITAR) {
                t = at[2]+vec3(0.,-.02,.150);
                way = normalize(a-t);
            }
            vec3 x = normalize(cross(way,ahead_)), z = cross(x,way);
            m = mat3(x,way*far_,z);
        }
        else if (j >= 40) {                             // turns with the hand that holds it
            from = -1;
            int hand = j == 40 ? 9 : 17;
            t = at[hand]+spin(q[hand],J.off.xyz);
            vec4 h = turn(q[hand],J.inv0);
            m = mat3(spin(h,vec3(1.,0.,0.)),spin(h,vec3(0.,1.,0.)),spin(h,vec3(0.,0.,1.)));
        }
        else if (j >= 36) {
            // Hanging cloth: before the legs it goes as far as the leg that is furthest forward, behind them as far
            // back.
            int leg = (j & 1) == 0 ? 22 : 26;
            // as if it had no axes of its own
            vec4 up = turn(q[0],vec4(-joint[base+35].inv0.xyz,joint[base+35].inv0.w));
            vec4 un = vec4(-up.xyz,up.w);
            vec3 d = spin(un,at[leg+1]-at[leg]), e = spin(un,mix(at[leg+1],at[leg+2],.35)-at[leg]);
            float a = atan(d.z,-d.y)-J.off.x, b = atan(e.z,-e.y)-J.off.y, c = asin(clamp(d.x/length(d),-1.,1.))-J.off.z;
            // Sitting, it lies round the thigh on both sides.
            float seat = smoothstep(.7,1.15,a);
            b=mix(a,b,.48);
            a = j < 38 ? min(max(max(a,b)+.03,-.06),1.65) : mix(max(min(min(a,b)-.03,.05),-1.2),a-.10,seat);
            vec4 w = turn(up,turn(vec4(0.,0.,sin(c*.35),cos(c*.35)),vec4(sin(-a*.5),0.,0.,cos(a*.5))));
            t = at[leg];
            s += joint[fat].off.xyz*l.build;
            s = vec3(s.z,l.legs,s.y);
            m = mat3(spin(w,vec3(s.x,0.,0.)),spin(w,vec3(0.,s.y,0.)),spin(w,vec3(0.,0.,s.z)));
            from = -1;
        }
        else { from = -1; t = vec3(0.,-lift,0.); }
        if (from >= 0) {
            vec4 a = q[from];
            m = mat3(spin(a,vec3(s.x,0.,0.)),spin(a,vec3(0.,s.y,0.)),spin(a,vec3(0.,0.,s.z)));
        }
        if (j == 35) { for (int c=0;c<3;++c) bone[o+105u+uint(c)] = c==0 ? mien : c==1 ? eyes : brow; continue; }
        t.y += lift;
        m = world*m;
        t = world*t+rel;
        // rows
        mat4 n = mat4(m[0].x,m[1].x,m[2].x,t.x, m[0].y,m[1].y,m[2].y,t.y, m[0].z,m[1].z,m[2].z,t.z, 0.,0.,0.,1.);
        for (int c=0;c<3;++c) bone[o+uint(j*3+c)] = j >= 40 ? n[c]
            : n[c].x*J.inv0+n[c].y*J.inv1+n[c].z*J.inv2+vec4(0.,0.,0.,n[c].w);
    }
}
)GLSL";

// Every garment, head and bag of whoever is seen goes to the draw of its mesh.
const char* const dress_cs = R"GLSL(
layout(local_size_x=64) in;
struct Cmd { uint count, instances, first; int base; uint instance; };
layout(std430, binding=14) buffer Commands { Cmd cmd[]; };
layout(std430, binding=15) writeonly buffer Visible { uint visible[]; };
layout(std430, binding=25) readonly buffer Seen { uint seen[]; };
layout(location=8) uniform ivec4 uCount;            // people, meshes without hair, all, places for each draw
void put(uint view, uint mesh, uint size, uint what) {
    uint c = (view*uint(uCount.z)+mesh)*4u+size, at = atomicAdd(cmd[c].instances,1u);
    if (at < (view == 2u ? 8u : uint(uCount.w))) visible[cmd[c].instance+at] = what;
    else atomicAdd(cmd[c].instances,~0u);
}
void main() {
    uint i = gl_GlobalInvocationID.x;
    if (i >= uint(uCount.x) || seen[i] == 0u) return;
    uint id = person[i].row.w & 0xFFFFu, flags = (person[i].row.w>>16) & 0x3FFFu, view = seen[i] & 15u,
        near_ = seen[i]>>4;
    if (person[i].bent.w > .99) view = 0u;
    // Twice through: what goes with the head, and what they may carry, is their own; the clothes are of another look.
    uint own_ = id, worn = person[i].own.y>>16;
    uint pvar = uint(max(0., floor((person[i].ride.z < 0. ? -1. - person[i].ride.z : person[i].ride.z) + .5)));
    bool hide_hat = ((pvar >> 12) & 1u) != 0u && (look[own_].bit_[1].how & (1u << 21)) == 0u;
    uint vglass = (pvar >> 13) & 3u;
    for (uint both=0u;both<32u;++both) {
        uint k = both & 15u, from = both>>4;
        id = from == 0u ? own_ : worn;
        if (k >= look[id].n && k < 12u) continue;
        if (k >= 12u ? from != 0u : ((look[id].bit_[k].how>>20 & 1u) != 0u) != (from == 0u)) continue;
        uint when = look[id].bit_[k].more>>16, mesh = look[id].bit_[k].mesh, sizes = (look[id].bit_[k].how>>16) & 15u;
        if (mesh+1u >= uint(uCount.y)) ++mesh;
        if (mesh >= uint(uCount.y) && person[i].motion.z < -.5 && person[i].motion.x < -.5) continue;
        if (when == 16384u) {
            if (vglass != 1u || F.wet.x > .25) continue;
        } else if (when != 0u && (when & flags) == 0u) continue;
        if (vglass == 2u && k > 1u && k < 12u && when == 0u && (look[id].bit_[k].how & 255u) == 4u
            && (look[id].bit_[k].how & SHADES) == 0u && ((look[id].bit_[k].more >> 8) & 255u) >= 140u) continue;
        if ((look[id].bit_[k].how & SHADES)!=0u && (F.wet.x>.03 || F.hour.x>.05 || F.year.x>.55)) continue;
        if ((person[i].ride.z<0. || hide_hat) && (look[id].bit_[k].how & CAP)!=0u && k>1u) continue;
        if (k >= 12u && when == 0u) continue;
        // One hand's thing and one on wheels: which, the act says.
        if (k == 13u) {
            uint prop = (flags>>4 & 7u) | (person[i].more.x>>18 & 1u)<<3 | (person[i].more.x>>9 & 3u)<<4;
            mesh = prop == 63u ? uint(uCount.y)-1u : mesh+prop;
        }
        if (view != 0u && view <= sizes)
            put(person[i].bent.w > 0. && mesh < uint(uCount.y) ? 2u : 0u,mesh,view-1u,i | k<<12 | from<<16 | uint(mesh>=uint(uCount.y))<<17);
        if (near_ != 0u && near_ <= sizes) put(1u,mesh,near_-1u,i | k<<12 | from<<16);
    }
}
)GLSL";

const char* const folk_vary = R"GLSL(
layout(location=11) flat VARY uvec4 w_how;          // class | layer << 8; zone | thin << 8; look; which bit
layout(location=13) VARY vec2 w_fit;
layout(location=12) VARY vec3 w_bind;               // where on the tailor's dummy
layout(location=14) flat VARY int w_pose;
layout(location=15) VARY float w_piece;
)GLSL";
const char* const folk_vs = R"GLSL(
layout(location=0) in ivec4 aPos;       // twelfths of a millimetre; occlusion, zone
layout(location=1) in ivec4 aNor;
layout(location=2) in vec2 aUV;
layout(location=3) in uvec4 aBone;
layout(location=4) in vec4 aWeight;
layout(location=5) in uint aId;
layout(std430, binding=22) readonly buffer Palette { vec4 bone[]; };
layout(std430, binding=26) readonly buffer Miens { uvec4 mien[]; };     // of the first corners: ten moves of 3 bytes
layout(location=20) uniform ivec4 uMiens;
layout(std140,binding=11) uniform StationAir {
    ivec4 roomCount;
    layout(offset=8176) vec4 draft;
};
invariant gl_Position;                  // thin_fs draws the same corners before
#ifdef SHADOW
layout(location=21) uniform vec4 uCast;
#endif
void main() {
    uint who = aId & 0xFFFu, k = (aId>>12) & 15u, o = who*uint(SLOTS*3);
    vec4 p = vec4(vec3(aPos.xyz)/12000.,1.);
    uint u = uint(aPos.w) & 0xFFFFu, zone = u>>8;
    // Concertina the panels along the shaft. Leave the handle and
    // ferrule at their real thickness, including at the silhouette LOD.
    if(k==12u && person[who].ride.w!=0. && bone[o+94u].y<0.){
        float radius=length(p.xz);
        if(p.y>.37 && radius>.015){
            p.y=.80-radius*1.31;
            p.xz*=min(.037/radius,.19);
        }
    }
    uint original=person[who].row.w & 0xFFFFu;
    float code=person[who].motion.w;
    bool wading=abs(code+7.25)<.04;
    bool swim=abs(code+7.375)<.04;
    bool shorts=abs(code+7.25)<.31 && fract(-code*8.)>.12;
    bool covered=false, longShorts=false;
    vec3 normal=vec3(aNor.xyz)/127.;
    float smoothSkin=0.;
    if (k==0u && code<=-7. && code>=-7.54) {
        uint f=look[original].kind&3u;
        bool female=(f&1u)!=0u;
        uint body=(aId>>16 & 1u)==0u ? original : person[who].own.y>>16;
        // The striped polo has a separate overlapping knee panel on both rigs.
        longShorts=(wading || swim || shorts) && ((look[body].bit_[0].how>>8)&255u)==16u && !female;
        // Skirt panels span both thighs. Never gather these into a leg.
        covered=look[original].bit_[1].c!=0u || (look[body].bit_[0].how & (1u<<21))!=0u;
        if (!covered && (wading || swim || shorts)) {
            // BONE bind positions, brought back to the adult pattern first.
            float size=float[4](1.,1.,.790,.82)[f];
            float y=p.y/size, cuff=longShorts ? .423 : swim || shorts ? .614 : .387;
            if(y<.715) {
                vec2 ankle=female ? vec2(.118,-.063) : vec2(.117,-.015);
                vec2 knee=female ? vec2(.104,-.032) : vec2(.109,.016);
                vec2 axis=mix(ankle,knee,clamp((y-.1)/.397,0.,1.));
                axis=mix(axis,vec2(.088,0.),max(0.,(y-.497)/.41));
                axis.x*=sign(p.x);
                vec2 radial=p.xz/size-axis;
                vec2 dir=radial/max(length(radial),.00001);
                float calf=smoothstep(.127,.348,y)*(1.-smoothstep(.354,.492,y));
                float thigh=smoothstep(.473,.663,y);
                float width=.044+.017*smoothstep(.19,.46,y)+.024*calf+.043*thigh;
                float turn=smoothstep(cuff-.021,cuff+.004,y);
                float radius=(width*(female?.91:1.)+.014*turn);
                vec2 section=vec2(radius,radius*(1.09+.13*thigh));
                section.x=min(section.x,abs(axis.x)-.004);
                float weight=smoothstep(.089,.15,y)*(1.-smoothstep(cuff+.026,cuff+.09,y));
                p.xz=mix(p.xz,(axis+dir*section-vec2(0.,.011*calf))*size,weight);
                float slope=.21*smoothstep(.13,.24,y)-.44*smoothstep(.33,.44,y)+.49*thigh;
                normal=mix(normal,vec3(dir.x,-slope,dir.y),weight*(1.-turn));
                smoothSkin=weight*(1.-turn);
            }
        }
    }
    if(k==0u && look[original].bit_[1].c!=0u && (look[original].kind&255u)==1u){
        float crest=smoothstep(1.27,1.385,p.y)*smoothstep(.08,.17,abs(p.x))*(1.-smoothstep(.24,.34,abs(p.x)));
        p.y-=.047*crest;
        p.z=mix(p.z,-.06,.27*crest);
    }
    if(k==1u && (look[original].bit_[1].how & CAP)!=0u){
        uint pvar_v = uint(max(0., floor((person[who].ride.z < 0. ? -1. - person[who].ride.z : person[who].ride.z) + .5)));
        bool hide_hat_v = ((pvar_v >> 12) & 1u) != 0u && (look[original].bit_[1].how & (1u << 21)) == 0u;
        if(!hide_hat_v && (person[who].ride.z>=0. || (look[original].bit_[1].how & (1u<<21))!=0u)){
            int f=int(look[original].kind&3u);
            vec3 centre=vec3(0.,float[4](1.587,1.522,1.254,1.249)[f],float[4](.008,-.056,.006,-.046)[f]);
            vec3 d=p.xyz-centre;
            bool hood=(look[original].bit_[1].how & (1u<<21))!=0u;
            float w=hood ? max(smoothstep(.055,.135,d.y),1.-smoothstep(-.080,.005,d.z)) : smoothstep(.096,.163,d.y);
            // Tuck a knot behind the head under the turn-up. Lower tails
            // remain free below the bottom edge of the cap.
            d*=mix(vec3(1.),vec3(.84,.88,.83),w);
            float tuck=smoothstep(.004,.040,d.y)*(1.-smoothstep(-.064,-.025,d.z));
            d.z=mix(d.z,max(d.z,-.061),tuck);
            p.xyz=centre+d;
        }
    }
#ifndef SHADOW
    if (gl_VertexID < uMiens.x) {
        // Eyeballs know no lids: their first two moves are to the left and up.
        uvec4 d = mien[2*gl_VertexID];
        vec4 f = bone[o+105u], e = bone[o+106u];
        vec4 a = unpackSnorm4x8(d.x), b = unpackSnorm4x8(d.y), c = unpackSnorm4x8(d.z), g = unpackSnorm4x8(d.w);
        if (zone == 1u) p.xyz += (a.xyz*e.x+vec3(a.w,b.xy)*e.y)*.03;
        else {
            vec3 v = a.xyz*f.x+vec3(a.w,b.xy)*f.y+vec3(b.zw,c.x)*f.z+c.yzw*f.w;
            vec4 h = bone[o+107u];
            if (dot(h,vec4(1.))+e.z+e.w > .01) {
                uvec4 u = mien[2*gl_VertexID+1];
                vec4 i = unpackSnorm4x8(u.x), j = unpackSnorm4x8(u.y), k = unpackSnorm4x8(u.z), l = unpackSnorm4x8(u.w);
                v += g.xyz*h.x+vec3(g.w,i.xy)*h.y+vec3(i.zw,j.x)*h.z+j.yzw*h.w+k.xyz*e.z+vec3(k.w,l.xy)*e.w;
            }
            p.xyz += v*.03;
        }
    }
#endif
    uvec4 b = o+aBone*3u;
    vec4 wt=aWeight;
    w_piece=0.;
    w_pose=int(-100.-person[who].injury.w);
    if (w_pose>=0) {
        int cut=int(ownPose[w_pose].face.z);
        if (cut!=0) {
            vec4 off=vec4(0.);
            for(int j=0;j<4;++j) {
                int h=int(aBone[j]);
                if(cut==5 ? h==5 || h==32 : h>=cut && h<cut+(cut>=23 ? 3 : 6)) off[j]=1.;
            }
            w_piece=step(.5,dot(off,wt));
            wt*=mix(1.-off,off,w_piece);
            wt/=max(.001,dot(wt,vec4(1.)));
        }
    }
    vec4 r0 = bone[b.x]*wt.x, r1 = bone[b.x+1u]*wt.x, r2 = bone[b.x+2u]*wt.x;
    if (wt.y > 0.) { r0 += bone[b.y]*wt.y; r1 += bone[b.y+1u]*wt.y; r2 += bone[b.y+2u]*wt.y; }
    if (wt.z > 0.) { r0 += bone[b.z]*wt.z; r1 += bone[b.z+1u]*wt.z; r2 += bone[b.z+2u]*wt.z; }
    if (wt.w > 0.) { r0 += bone[b.w]*wt.w; r1 += bone[b.w+1u]*wt.w; r2 += bone[b.w+2u]*wt.w; }
    // The scarf fringe and the panels sewn to the head need to hang
    // from the chest when the elbows turn forward over the knees.
    if ((k==1u || k==2u) && code<=-7. && code>=-7.54 && (look[original].kind&255u)==1u &&
        look[original].bit_[1].c!=0u) {
        float fold=smoothstep(.09,.204,abs(p.x))*(1.-smoothstep(1.39,1.498,p.y));
        p.x-=sign(p.x)*max(0.,abs(p.x)-.128)*.51*fold;
        p.y-=.049*fold;
        p.z+=.022*fold;
        r0=mix(r0,bone[o+9u],fold);
        r1=mix(r1,bone[o+10u],fold);
        r2=mix(r2,bone[o+11u],fold);
    }
    vec3 rel = vec3(dot(r0,p),dot(r1,p),dot(r2,p)), n = normal;
    n = vec3(dot(r0.xyz,n),dot(r1.xyz,n),dot(r2.xyz,n));
    bool hem=any(bvec4(uvec4(greaterThanEqual(aBone,uvec4(36u)))*uvec4(lessThan(aBone,uvec4(40u)))));
    if (hem) {
        // A long coat or skirt goes over a raised knee and hangs down from there.
        vec3 up = vec3(r0.y,r1.y,r2.y);
        float s = length(up), bend = smoothstep(.62,.92,r1.z/max(length(vec3(r0.z,r1.z,r2.z)),1e-4));
        float past = mix(.55,.40,smoothstep(-.06,.06,p.z))-p.y;
        past = past < .06 ? pow(max(past+.06,0.),2.)/.24 : past;
        if (past*bend > 0.) {
            vec3 d1 = -up/s, d2 = normalize(mix(d1,vec3(0.,-1.,0.),bend)), h = d1+d2;
            rel += (d2-d1)*past*s;
            n += 2.*dot(n,d1)*d2-h*dot(n,h)/(1.+dot(d1,d2));
        }
    }
#ifdef SHADOW
    vec3 c = rel-uCast.xyz;
    gl_Position = vec4(dot(c,F.light[0].xyz)/uCast.w,dot(c,F.light[1].xyz)/uCast.w,
        max(-1.,-dot(c,F.light[2].xyz)/F.light[0].w),1.);
#else
    if (roomCount.y>0 && draft.w>0. && (hem || (aId & 131072u)!=0u)) {
        float free_=hem ? 1.-smoothstep(.39,.92,p.y) : 1.-smoothstep(1.38,1.72,p.y);
        float flutter=sin(F.cam.w*7.3+float(who)*4.+p.y*8.);
        rel.xz+=draft.xy*(free_*free_*(17.+7.*flutter)*(1.-smoothstep(1270.,3060.,abs(rel.y+F.cam.y-draft.z))));
    }
    v_n = n;
    v_rel = rel;
    v_uv = aUV;
    v_ao = mix(float(u & 255u)/255.,.95,smoothSkin);
    uint own_ = person[who].row.w & 0xFFFFu, id = (aId>>16 & 1u) == 0u ? own_ : person[who].own.y>>16;
    w_how = uvec4(look[id].bit_[k].how,zone | uint(clamp(person[who].bent.w,0.,1.)*255.)<<8,id | own_<<16,k);
    if (person[who].motion.w < -10.) w_how.y |= uint(-person[who].motion.w-10.) << 16;
    if(covered) w_how.y |= 4u<<24;
    else if(longShorts) w_how.y |= 5u<<24;
    else if(swim) w_how.y |= 2u<<24;
    else if(shorts) w_how.y |= 3u<<24;
    else if(wading) w_how.y |= 1u<<24;
    w_bind = p.xyz;
    float shade=person[who].ride.z;
    if(shade<0.) w_how.x &= ~COLD;
    w_fit = vec2(float(aNor.w)/127.,shade<0.?-1.-shade:shade);
    if(uMiens.y!=0) w_how.x |= 1u<<30;
    v_axis = vec4(1.,0.,0.,1.); v_tex = vec3(0.); v_mat = 0u; v_tint = 0u; v_seed = own_*7919u; v_kind = 5u;
    v_room = vec4(0.);
    gl_Position = clip_pos(rel);
#endif
}
)GLSL";
const char* const folk_shadow_fs = "layout(location=15) in float w_piece; void main() { if (w_piece>.0001 && w_piece<.9999) discard; }\n";
// Who makes way for the lens goes in grains. This draws the depth of those that stay, and then folk_fs only them: with
// a discard of its own folk_fs would cost more for everybody.
const char* const grain = R"GLSL(
bool gone(uint how) {
    return fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))))*255. < float((how>>8)&255u);
}
)GLSL";
const char* const thin_fs = "void main() { if (gone(w_how.y) || (w_piece>.0001 && w_piece<.9999)) discard; }\n";
const char* const folk_fs = R"GLSL(
layout(binding=58) uniform sampler2DArray tBody;     // cloth: root of half its light and dark; gloss
layout(binding=59) uniform sampler2DArray tFold;     // its normals
layout(binding=60) uniform sampler2DArray tPart;     // which of eight parts, by sevenths
// skin and hair, likewise; alpha: 1 skin 0 hair, or how much of a card is there
layout(binding=61) uniform sampler2DArray tHead;
layout(binding=63) uniform sampler2DArray tPore;     // its normals
vec3 bent(vec3 n, vec2 uv, vec2 t) {
    vec3 px = dFdx(v_rel), py = dFdy(v_rel);
    vec2 a = dFdx(uv), b = dFdy(uv);
    float d = a.x*b.y-b.x*a.y;
    if (abs(d) < 1e-12) return n;
    vec3 T = (px*b.y-py*a.y)/d, B = (py*a.x-px*b.x)/d;
    T = normalize(T-n*dot(T,n)); B = normalize(B-n*dot(B,n));
    return normalize(n*sqrt(max(.05,1.-dot(t,t)))+T*t.x+B*t.y);
}
)GLSL"
#include "city_skin.inl"
#include "folk_detail.inl"
R"GLSL(
// Lara gets a little light where the street leaves her dark (city_actor.h). Who stands beside her gets most of the same, and nobody far off.
vec3 beside_her(vec3 c, Surf s, vec3 rel) {
    float near_ = 1.-smoothstep(1700.,4200.,length(rel));
    if (F.field.w <= 0. || near_ <= 0.) return c;
    if (rooms_n.y > 0) return c;
    for (int i=0;i<rooms_n.x;++i) if (in_room(i,room_at(i,F.cam.xyz+rel))) return c;
    const vec3 lum = vec3(.2126,.7152,.0722);
    vec3 had = c/max(s.c,vec3(.012)), v = normalize(-rel);
    float much = dot(had,lum), want = max(mix(.52,.055,F.hour.x)-much,0.);
    float key = pow(max(dot(s.n,normalize(v+vec3(0.,.75,0.)+.55*vec3(v.z,0.,-v.x))),0.),1.4);
    return c+s.c*mix(vec3(1.),had/max(much,.004),.30)*(want*near_*s.ao*(.24+.90*key));
}
// What 1997 wore printed, woven and sewn together. p: where on the neutral body, in a man's metres; two: the other
// colour.
// The numbers are people_looks.py's PRINTS. far off a pattern goes over into its mean.
float band(float x, float duty) {
    float w = fwidth(x), f = abs(fract(x)-.5)*2.;
    return mix(clamp((duty-f)/max(w*4.,1e-4)+.5,0.,1.),duty,smoothstep(.30,.85,w));
}
// Narrow scales of metal laid like tiles, each over two below it: how light, and which way it leans across and up.
vec3 scales(vec3 p, float far) {
    vec2 g = vec2(atan(p.x,p.z+.03)*23.,p.y*34.);
    g.x += .5*mod(floor(g.y),2.);
    vec2 c = floor(g), q = fract(g)-vec2(.5,.0), w = fwidth(g);
    // Its lower end is round and lies on top; what is below that is the one beneath.
    float r = length(vec2(q.x,min(q.y-.42,0.)))-.42, on = 1.-smoothstep(-max(w.x,.02),max(w.x,.02),r);
    float d = rnd(uint(int(c.x)+512)*7919u^uint(int(c.y)+512)*104729u);
    float fine = 1.-smoothstep(.25,.75,max(w.x,w.y)), rim = smoothstep(-.10,-.02,r)*on;
    float light = mix(.74,mix(.36,.86+.28*d+.22*rim,on),fine);
    return vec3(light,mix(0.,(q.x*1.5+(d-.5)*.30)*on,fine),mix(0.,((.35-q.y)*.55-rim*.35)*on,fine));
}
vec3 print_(vec3 one, vec3 two, uint how, vec3 p, bool legs, inout float rough) {
    float ax = abs(p.x), sleeve = !legs && p.y > .95 ? smoothstep(.200,.204,ax-max(0.,p.y-1.30)*.10) : 0.;
    // down from the shoulder, on a sleeve along the arm, which hangs half out; and round the body, the arm or the leg
    float down = legs ? 1.-p.y : mix(1.47-p.y,dot(vec2(ax-.17,1.47-p.y),vec2(.72,.69)),sleeve);
    float round_ = legs ? atan(ax-.10,p.z)*.09 : mix(atan(p.x,p.z+.03)*.16,p.z*1.2,sleeve);
    vec3 pale = mix(vec3(.62,.60,.55),one,.12), deep = one*.35;
    if (how == 1u) return mix(one,two,band(down*23.,.42));                              // narrow stripes
    if (how == 2u) return mix(one,two,band(down*6.4+.2,.5));                            // hoops
    if (how == 3u) {                                                                    // a check
        float a = band(round_*17.,.5), b = band(down*17.,.5);
        vec3 c = mix(one,two,.45*(a+b));
        return mix(c,pale,.5*max(band(round_*17.+.25,.07),band(down*17.+.25,.07)));
    }
    if (how == 4u) return mix(one,pale,.27*band(mix(round_,p.z,smoothstep(.165,.225,ax))*62.,.12));                       // a pinstripe
    if (how == 5u || how == 6u) {                                                       // ditsy 1997 flowers; spots
        vec2 g = vec2(round_,down)*(how == 5u ? 32. : 26.);
        if (how == 6u) g.x += .5*mod(floor(g.y),2.);
        vec2 c = floor(g), q = fract(g)-.5;
        float d1 = rnd(uint(int(c.x)+512)*7919u^uint(int(c.y)+512)*104729u), d2 = fract(d1*57.3);
        if (how == 5u) q += (vec2(d1,d2)-.5)*.38;
        float r = length(q), w = max(fwidth(g.x)+fwidth(g.y),.02), a = atan(q.y,q.x)+d1*6.3;
        if (how == 6u) return mix(mix(one,two,.18),mix(one,two,1.-smoothstep(.24-w,.24+w,r)),1.-smoothstep(.4,1.,w));
        float petal = 1.-smoothstep(-w,w,r-.20-.06*cos(5.*a)), eye = 1.-smoothstep(-w,w,r-.06);
        float leaf = 1.-smoothstep(-w,w,abs(q.x+q.y*.5)+abs(q.y-.32)*.35-.07);
        vec3 bloom = mix(one, d2 > .55 ? pale : two, .58);
        vec3 c_ = mix(mix(mix(one,deep+vec3(.0,.025,.0),leaf*.55),bloom,petal*.72),mix(one,vec3(.28,.21,.08),.55),eye*.75);
        return mix(mix(one,two,.24),c_,1.-smoothstep(.45,1.1,w));
    }
    if (how == 7u) {                                                                    // a shell suit
        rough = min(rough,.42);
        vec3 third = mix(two.bgr,vec3(.55),.25);
        if (legs) return mix(one,mix(two,vec3(.62),band(p.y*2.6+.3,.10)),smoothstep(.150,.153,ax+abs(p.y-.5)*.02));
        float t = down+abs(round_)*.45*(1.-sleeve);
        vec3 c = t < .17 ? one : t < .185 ? vec3(.62) : t < .33 ? two : t < .345 ? vec3(.62) : sleeve > .5 ? one
            : third;
        return c;
    }
    if (how == 8u) {                                                                    // knitted zigzags
        float z = abs(fract(round_*11.)-.5)*.055, t = down+z;
        float in_ = step(.12,t)*step(t,.40)*(1.-sleeve*.0);
        vec3 c = mix(mix(two,pale,band(t*14.,.40)),deep,band(t*28.+.5,.22));
        return mix(one,c,in_);
    }
    if (how == 9u) {                                                                    // a donkey jacket's shoulders
        float yoke = down < .135 ? 1. : 0.;
        if (yoke > .5) rough = .34;
        return mix(one,two,yoke);
    }
    if (how == 10u) return mix(one,two,sleeve);                                         // other sleeves
    if (how == 11u) {                                                                   // a band across the chest
        float e = fwidth(down);
        float c = smoothstep(.170-e,.170+e,down)*(1.-smoothstep(.285-e,.285+e,down));
        float l = smoothstep(.160-e,.160+e,down)*(1.-smoothstep(.295-e,.295+e,down));
        return mix(mix(one,pale,l),two,c);
    }
    if (how == 12u) {                                                                   // stitched squares, quilted
        float a = band(round_*12.+down*12.,.06), b = band(round_*12.-down*12.,.06);
        return one*(1.-.35*max(a,b));
    }
    vec3 silver = vec3(.60,.61,.60);
    float soft = max(fwidth(p.y),fwidth(p.x))+1e-4;
    #define STRIPE(at,wide,t) (1.-smoothstep(wide-soft,wide+soft,abs((t)-(at))))
    if (how == 13u) {                                               // over the coat one that is seen from far away
        float on = smoothstep(-.23,-.08,w_fit.x)*smoothstep(.93,.935,p.y);
        float s = max(STRIPE(1.05,.024,p.y),STRIPE(1.17,.024,p.y));
        s = max(s,STRIPE(.105,.022,ax)*step(1.17,p.y));
        rough = mix(rough,.55,on);
        return mix(one,mix(two,silver,s),on);
    }
    if (how == 14u) {                                               // bands that shine: chest, sleeves and shins
        float t = legs ? p.y : mix(p.y,1.47-down,sleeve), a = legs ? .36 : sleeve > .5 ? 1.10 : 1.20;
        float s = STRIPE(a,.024,t), edge = STRIPE(a,.036,t);
        if (!legs && sleeve < .5) { s = max(s,STRIPE(1.02,.024,t)); edge = max(edge,STRIPE(1.02,.036,t)); }
        rough = mix(rough,.40,s);
        return mix(mix(one,vec3(.62,.66,.06),edge),silver,s);
    }
    if (how == 15u) {                                               // a waistcoat over a shirt, open to the breast
        float v_ = p.z > .02 ? smoothstep(-.004,.004,ax-max(0.,p.y-1.17)*.42) : 1.;
        float on = (1.-smoothstep(-.004,.004,sleeve-.5))*v_*smoothstep(.93,.935,p.y)
            *(1.-smoothstep(.150,.156,ax-max(0.,1.36-p.y)*.35));
        return mix(one,two,on);
    }
    return one;
}
)GLSL"      // no literal may be longer than 16 k
R"GLSL(
// people_dog.py's mongrel: p is where on it, in metres; its two colours, its collar, and which of its litter it is.
void dog(vec3 p, Bit t, uint seed, float far, vec3 n, inout Surf s) {
    uint kin = seed>>4;
    vec3 a = rgb8(t.a), b = rgb8(t.b);
    float legs = smoothstep(.40,.28,p.y), wob = noise(p.zy*38.)-.5, fine = clamp(1.4-far*.28,0.,1.);
    vec2 sway = vec2(noise(p.zy*23.),noise(p.yz*19.+7.))*9.;
    vec2 lie = mix(vec2(p.y*520.+p.x*430.,p.z*88.),vec2(p.z*520.+p.x*430.,p.y*88.),legs)+sway;
    float fur = noise(lie)*.5+noise(lie*vec2(.37,.5)+31.)*.5;
    // White or tan below, on the chest, the feet and round the mouth; some are patched all over.
    float low = max(smoothstep(.425,.395,p.y+wob*.03)*step(-.30,p.z)*(1.-legs),smoothstep(.085,.060,p.y+wob*.04));
    low = max(low,smoothstep(.17,.20,p.z+wob*.04)*smoothstep(.575,.545,p.y+wob*.03)*(1.-legs));
    low = max(low,smoothstep(.385,.405,p.z+wob*.03));
    low = max(low,step(p.z,-.40)*smoothstep(.62,.65,p.y+wob*.04));
    if ((kin & 3u) == 1u) low = max(low,smoothstep(.52,.56,noise(p.zy*7.+float(kin%61u))+wob*.12)*(1.-step(.24,p.z)));
    if ((kin & 3u) == 2u) low *= .35;
    s.c = mix(a*(1.-.25*smoothstep(.50,.58,p.y)),b,low)*(.76+.48*mix(.5,fur,fine));
    s.rough = .78;
    float bump = fur*.55*fine;
    vec3 px = dFdx(v_rel), py = dFdy(v_rel), r1 = cross(py,n), r2 = cross(n,px);
    float det = dot(px,r1);
    s.n = normalize(abs(det)*n-sign(det)*(dFdx(bump)*r1+dFdy(bump)*r2));
    vec3 q = vec3(abs(p.x),p.yz);
    float eye = distance(q,vec3(.0335,.6775,.3665)), nose = p.z-.4655-.35*abs(p.y-.632), lip = q.y
        -mix(.6215,.6165,(p.z-.36)*10.);
    if (p.z > .36) s.c *= 1.-.85*smoothstep(.0022,.0008,abs(lip))*step(p.z,.468);
    if (eye < .0092) { s.c = vec3(.012,.007,.004); s.rough = .06; s.n = n; } else if (eye < .0125) s.c *= .18;
    if (nose > 0. && p.z > .44) { s.c = vec3(.014); s.rough = .28; s.n = n; }
    s.c *= 1.-.45*smoothstep(.052,.064,q.x)*step(.62,p.y)*step(.26,p.z);          // ears are darker
    float ring = abs(dot(p-vec3(0.,.592,.218),vec3(0.,.58,.815)));
    if (ring < .010 && p.y > .48 && p.z > .10) { s.c = rgb8(t.c)*(.8+.2*step(ring,.0075)); s.rough = .45; s.n = n; }
}
void main() {
    vec3 rel = v_rel, n = normalize(v_n);
    if (w_piece>.0001 && w_piece<.9999) discard;
#ifndef HAIR
    if (!gl_FrontFacing) n = -n;
#endif
    uint kind = w_how.x & 255u, zone = w_how.y & 255u, id = w_how.z & 0xFFFFu, own_ = w_how.z>>16, seed = v_seed;
    float layer = float((w_how.x>>8) & 255u), ao = v_ao, far = length(rel)/METRE;
    Surf s = Surf(vec3(.5),n,.82,0.,ao,0.,vec3(0.),0.);
    // Street puddles and settled snow do not travel on a person's skin.
    thin=1.;
    snow_here=0.;
    bool falling=(w_how.x & (1u<<30))!=0u, cold=(w_how.x & COLD)!=0u;
    float nearCloth=1.-smoothstep(2.,6.,far);
#ifdef HAIR
    vec4 f = texture(tHead,vec3(v_uv,layer));
    bool cloth = look[id].bit_[w_how.w].c != 0u;                       // the fringe of a scarf
    uint fig_h = look[own_].kind & 3u;
    vec3 hp_h = vec3(0.); float sc_h = .5, sf_h = .5;
    if (!cloth && far < 9.5) {
        vec3 em_h; float hs_h, ex_h;
        folk_head_frame(fig_h, em_h, hs_h, ex_h);
        hp_h = (w_bind - em_h) / hs_h;
        folk_hair_coords(hp_h, own_, sc_h, sf_h);
    }
    float fine8_h = 1. - smoothstep(5.5, 9.0, far);
    float a_eff = (cloth || far >= 9.5) ? f.a : clamp(f.a + (sf_h - .50) * .22 * fine8_h * (1. - smoothstep(.56, .86, f.a)), 0., 1.);
#ifdef FRINGE
    if (cloth) {
        if (f.a >= .5 || f.a < .05 || gone(w_how.y)) discard;
    } else {
        // Covers the entire feathered & dithered tip range (< .58) with depth test ON -> zero interior holes!
        if (a_eff >= .58 || a_eff < .04 || gone(w_how.y)) discard;
    }
#else
    if (gone(w_how.y)) discard;
    if (cloth || far >= 9.5) {
        if (f.a < .48) discard;
    } else {
        float ign = folk_ign(gl_FragCoord.xy);
        float cut = mix(.40, .56, ign);
        if (a_eff < cut) discard;
    }
#endif
    vec3 hair_base = rgb8(look[own_].hair);
    if (!cloth) hair_base = folk_hair_hue(hair_base, (folk_var() >> 4) & 15u, folk_age(own_, uint(layer), fig_h));
    vec3 fwash_h = f.rgb * f.rgb * 4.;
    float hwy = dot(fwash_h, vec3(.2126, .7152, .0722));
    s.c = (cloth ? fwash_h : mix(vec3(hwy), fwash_h, .25)) * hair_base;
    s.n = bent(n,v_uv,(texture(tPore,vec3(v_uv,layer)).xy*2.-1.)*.9);
    s.rough = cloth ? .93 : .68;
    vec3 T_hair = vec3(0., -1., 0.);
    if (!cloth) {
        if (far < 9.5) {
            float r_scalp = length((hp_h - vec3(0., .015, -.055)) * vec3(1.15, .92, .98));
            float near_sc = 1. - smoothstep(.088, .124, r_scalp);
            float part_r = smoothstep(.045, .095, hp_h.y) * (1. - smoothstep(.012, .058, abs(hp_h.x)));
            float root_w = clamp(max((1. - smoothstep(.28, .90, ao)) * .88, max(near_sc * .72, part_r * .78)), 0., 1.);
            float h_hb = 0., bs_hb = 0.;
            folk_hair_surface(s, n, hp_h, sc_h, sf_h, fig_h, own_, uint(layer), far, root_w, 1.0, true, T_hair, h_hb, bs_hb);
            s.n = folk_bump(s.n, h_hb, bs_hb);
        } else {
            s.c = max(s.c * (1. - .12 * F.wet.y), vec3(.015, .013, .011));
            float hlum_f = dot(s.c, vec3(.2126, .7152, .0722));
            if (hlum_f > .54) s.c *= .54 / hlum_f;
            s.rough = mix(.68, .42, F.wet.y);
        }
    }
    snow_here = .22;
    vec3 c = light(s,rel,n);
    snow_here = 1.;
    if (!cloth) {
        c = folk_hair_neutral(c, s.c);
        if (far < 9.0) c += folk_hair_sheen(s.c, s.n, T_hair, rel, sc_h, sf_h, s.ao, far);
    }
    if (F.ship.z > 0.) c = mix(c,rgb8(((uint(F.ship.w)&255u)<<16)|(uint(F.ship.w)&65280u)|(uint(F.ship.w)>>16)),F.ship.z);
    c = beside_her(c,s,rel);
    oColour = finish(c,rel);
#ifdef FRINGE
    oColour.a = cloth ? f.a * 2. : clamp((a_eff - .04) / .52, 0., .78);
#endif
#else
    vec3 c;
    // Along the wall, wet wool takes the colour of the vault. No need for
    // fine face, weave and print work on these silhouettes, even up close.
    uint winter=(w_how.y>>16)&255u;
    if (winter!=0u && winter!=3u) {
        Bit cloth=look[id].bit_[w_how.w];
        vec3 col=rgb8(cloth.a);
        if (kind==0u) {
            vec3 nap=texture(tBody,vec3(v_uv,layer)).rgb;
            uint part=uint(texture(tPart,vec3(v_uv,layer)).r*7.+.5);
            col=4.*nap*nap*(part==1u?col:part==2u?rgb8(cloth.b):part==3u?rgb8(cloth.c):part==6u?rgb8(look[own_].skin):rgb8(cloth.d));
        }
        if (kind==1u && winter!=2u) {
            vec4 skin=texture(tHead,vec3(v_uv,layer));
            col=skin.rgb*skin.rgb*4.*mix(rgb8(look[own_].hair),rgb8(look[own_].skin),skin.a);
            if (zone!=0u) col=skin.rgb*skin.rgb;
        } else if (kind==1u) col=vec3(.009,.008,.007);
        vec3 at=F.cam.xyz+rel, ambient=vec3(.02);
        for (int i=0;i<rooms_n.x;++i) {
            vec3 q=room_at(i,at);
            if (!in_room(i,q)) continue;
            ambient=room_knee(room_air(i,q,room_way(i,n)));
            break;
        }
        ambient+=guard_light(at,n,F.guardAt,F.guardGlow)+shot_light(at,n);
        float rim=1.-abs(dot(n,normalize(rel)));
        vec3 dye=mix(col,vec3(dot(col,vec3(.3,.59,.11))),.8);
        if (winter!=2u) {
            ambient+=(winter==5u?vec3(.46,.323,.19):vec3(.15,.106,.063))*(.6+.4*n.y);
            dye=kind==1u?col:dye;
            c=ambient*(dye+.02+.045*rim*rim)*ao;
        } else c=ambient*(min(dye,vec3(.31))*.78+.015+.045*rim*rim)*ao;
        oColour=finish(c,rel);
        return;
    }
    bool do_skin = false, do_light = true, is_eye = false, do_hair_sheen = false, is_head_hair = false, is_umbrella = false;
    float skin_oil = .04, skin_mix = 1., snow_k = 0., thin_sss = 0., hair_sc = .5, hair_sf = .5;
    vec3 skin_c = vec3(0.), skin_n = n, hair_T = vec3(0., -1., 0.);
)GLSL"
R"GLSL(
    if (kind == 1u) {                                                   // head and neck
        if ((w_how.y>>16) == 3u) {
            s.c = vec3(.46,.34,.24); s.n = n; s.rough = .76;
        } else {
            uint fig = look[own_].kind & 3u;
            vec4 f = texture(tHead,vec3(v_uv,layer));
            s.n = bent(n,v_uv,texture(tPore,vec3(v_uv,layer)).xy*2.-1.);
            if (zone == 1u) {                                           // an eye: wet, in the shade of the lids
                s.n = n;
                folk_eye_prep(s, f.rgb, w_bind, fig, far);
                is_eye = true;
            } else if (zone == 2u) {                                    // teeth and tongue
                s.c = min(f.rgb*f.rgb*.50, vec3(.45,.43,.40)); s.rough = .28; s.ao = .22;
            } else {
                bool scarf = look[id].bit_[w_how.w].c != 0u;
                uint hlay = uint(layer);
                vec3 tone = rgb8(look[own_].skin);
                // A man under a woollen hat: the wool's colour is for what would come through it, not for his brows and whiskers.
                bool whiskers = false;
                if (scarf && fig == 0u) {
                    vec3 em; float hs, ex;
                    folk_head_frame(fig, em, hs, ex);
                    vec3 q = (w_bind - em) / hs;                         // the brim falls from the brow to behind the ear
                    whiskers = q.y < .036 + min(0., q.z + .010) * 1.05;
                    if (whiskers) scarf = false;
                }
                vec3 hbase = whiskers ? vec3(.034, .025, .018) : scarf ? rgb8(look[own_].hair) : folk_hair_hue(rgb8(look[own_].hair), (folk_var() >> 4) & 15u, folk_age(own_, hlay, fig));
                vec3 raw_w = f.rgb * f.rgb * 4.;
                float wy = dot(raw_w, vec3(.2126, .7152, .0722));
                // Even out baked Rocketbox texture blotches & chromatic patches while keeping natural features/lips.
                // Only what is as wide as a cheek is evened out; brows, lips, lids and folds are a face: they stay as they were painted.
                float lod_w = max(log2(float(textureSize(tHead,0).x)) - 4.4, textureQueryLod(tHead,v_uv).y);
                vec4 wide = textureLod(tHead,vec3(v_uv,layer),lod_w);
                vec3 low_w = mix(raw_w, wide.rgb * wide.rgb * 4., smoothstep(.55, .95, wide.a));
                float low_y = max(dot(low_w, vec3(.2126, .7152, .0722)), .02), fine_y = clamp(wy / low_y, .22, 1.5);
                float wy_even = mix(1., clamp(low_y, .55, 1.18), .55) * mix(1., fine_y, 1.12);
                vec3 tint_w = mix(vec3(1.), low_w / low_y, .18) * mix(vec3(1.), (raw_w / max(wy, .02)) / (low_w / low_y), .55);
                vec3 wash_sk = wy_even * clamp(tint_w, .6, 1.5);
                vec3 wash_hr = scarf ? raw_w : mix(vec3(wy), raw_w, .20);
                vec3 skin_base = tone * vec3(.97, .96, .95);
                vec3 skin = wash_sk * skin_base, hair = wash_hr * hbase;
                float collar = clamp(w_fit.x, 0., 1.);
                f.a = mix(f.a, 1., collar);
                vec3 hp_e = vec3(0.);
                bool has_hp = !scarf && !whiskers && far < 9.5;
                if (has_hp) {
                    vec3 em; float hs, ex;
                    folk_head_frame(fig, em, hs, ex);
                    hp_e = (w_bind - em) / hs;
                    float ax_e = abs(hp_e.x);
                    // Smoothly heal known people_face.py alpha-mask leaks on strictly bare skin (eyelids,
                    // throat, and non-bearded male ears/cheeks/neck), re-normalizing brightness so zero blotches form.
                    float de = length(vec2((ax_e - .033) / .018, hp_e.y / .011));
                    float heal_w = (1. - smoothstep(.65, 1.12, de)) * smoothstep(-.018, -.004, hp_e.z);
                    float throat = (1. - smoothstep(-.106, -.092, hp_e.y)) * smoothstep(-.052, -.028, hp_e.z)
                                 * (1. - smoothstep(.042, .056, ax_e));
                    heal_w = max(heal_w, throat);
                    bool is_bearded_hl = (hlay == 3u || hlay == 4u || hlay == 5u || hlay == 8u || hlay == 17u);
                    if (fig == 0u || fig == 2u) {
                        if (!is_bearded_hl) {
                            float ear_m = smoothstep(.060, .070, ax_e) * smoothstep(-.050, -.038, hp_e.y)
                                        * (1. - smoothstep(.014, .024, hp_e.y))
                                        * smoothstep(-.120, -.102, hp_e.z) * (1. - smoothstep(-.036, -.022, hp_e.z));
                            float jaw_m = (1. - smoothstep(-.038, -.024, hp_e.y)) * smoothstep(-.096, -.074, hp_e.z);
                            if (hlay == 2u) {
                                // Keep Male_Adult_03's grey moustache intact while cleaning his jaw & neck.
                                float stache = (1. - smoothstep(.024, .036, ax_e)) * smoothstep(-.058, -.050, hp_e.y)
                                             * (1. - smoothstep(-.036, -.028, hp_e.y)) * smoothstep(-.004, .008, hp_e.z);
                                jaw_m *= (1. - stache);
                            }
                            float cheek_m = (1. - smoothstep(-.004, .008, hp_e.y)) * smoothstep(-.048, -.032, hp_e.z)
                                          * (1. - smoothstep(.056, .068, ax_e));
                            heal_w = max(heal_w, max(ear_m, max(jaw_m, cheek_m)));
                        } else {
                            // Bearded heads: heal bare forehead between eyebrows and hairline (e.g. under beanies).
                            float hline = folk_hairline_y(hp_e.z);
                            float fh_m = smoothstep(.022, .030, hp_e.y) * (1. - smoothstep(hline - .014, hline - .002, hp_e.y))
                                       * smoothstep(-.005, .010, hp_e.z) * (1. - smoothstep(.048, .060, ax_e));
                            heal_w = max(heal_w, fh_m);
                        }
                    }
                    float orig_a = f.a;
                    if (heal_w > .001 && orig_a < .999) {
                        vec3 healed = skin_base * clamp(mix(.88, wy_even, orig_a), .72, 1.08);
                        skin = mix(skin, healed, heal_w * (1. - orig_a));
                        f.a = mix(orig_a, 1., heal_w);
                    }
                }
                skin = mix(clamp(skin, skin_base*.16, skin_base*1.36), skin_base, collar);
                s.n = normalize(mix(s.n, n, collar));
                skin_c = skin; skin_n = s.n; skin_oil = .032;
                do_skin = f.a > .01; do_light = f.a < .99;
                skin_mix = f.a;
                float skin_h = 0., skin_bs = 0., hair_h = 0., hair_bs = 0.;
                if (do_skin) {
                    float sk_ao = s.ao;
                    folk_skin_detail(skin_c, skin_oil, sk_ao, thin_sss, skin_h, skin_bs, w_bind, fig, own_, hlay, far, true, f.a);
                    s.ao = sk_ao;
                }
                s.c = skin_c;
                if (do_light) {
                    if (!scarf) {
                        s.c = hair;
                        is_head_hair = true;
                        if (has_hp) {
                            float ax_e = abs(hp_e.x);
                            float hline = folk_hairline_y(hp_e.z);
                            // Smooth scalp mask: scalp strands & root darkening apply above hairline only (zero sideburn/beard cutoff!).
                            float scalp_w = smoothstep(hline - .022, hline + .008, hp_e.y);
                            float brow_w = smoothstep(-.014, .000, hp_e.z) * smoothstep(.002, .008, hp_e.y)
                                         * (1. - smoothstep(.026, .034, hp_e.y)) * (1. - smoothstep(.050, .062, ax_e));
                            float hair_cov = 1. - smoothstep(.10, .62, f.a);
                            float sc_s, sf_s;
                            folk_hair_coords(hp_e, own_, sc_s, sf_s);
                            hair_sc = sc_s; hair_sf = sf_s;
                            float s_cov = hair_cov * scalp_w * (1. - brow_w);
                            if (s_cov > .02) {
                                float root_w = clamp(.58 * (1. - f.a) + .34 * smoothstep(.035, .090, hp_e.y), 0., 1.);
                                folk_hair_surface(s, n, hp_e, sc_s, sf_s, fig, own_, hlay, far, root_w, s_cov, false, hair_T, hair_h, hair_bs);
                                do_hair_sheen = far < 9.0 && s_cov > .14;
                            } else {
                                folk_facial_hair(s, hp_e, own_, folk_age(own_, hlay, fig), far, hair_cov, brow_w > .5);
                            }
                        } else {
                            float hair_cov = 1. - smoothstep(.10, .62, f.a);
                            s.c = max(hair * mix(1., .76, hair_cov) * mix(1., 1. - .12 * F.wet.y, hair_cov), vec3(.015, .013, .011));
                            float hlum_s = dot(s.c, vec3(.2126, .7152, .0722));
                            if (hlum_s > .54) s.c *= .54 / hlum_s;
                            s.rough = mix(.68, .42, F.wet.y);
                        }
                    } else {
                        s.c = clamp(hair, hbase*.65, hbase*1.38);
                        s.c = clamp(s.c, vec3(.02), vec3(.56));
                        s.rough = .92;
                        s.ao = max(s.ao, .75);
                        s.n = normalize(mix(s.n, n, .65));
                    }
                }
                // Apply bump in uniform control flow (far < 9.0; scales smoothly reach 0 well inside threshold).
                if (far < 9.0) {
                    skin_n = folk_bump(skin_n, skin_h, skin_bs);
                    s.n = folk_bump(s.n, hair_h, hair_bs);
                }
            }
        }
    } else if (kind == 0u) {                                            // body: up to five garments and bare skin
)GLSL"
R"GLSL(
        vec4 f = texture(tBody,vec3(v_uv,layer));
        vec2 g = texture(tFold,vec3(v_uv,layer)).xy*2.-1.;
        Bit t = look[id].bit_[w_how.w];
        vec3 ink[8] = vec3[8](vec3(.25),rgb8(t.a),rgb8(t.b),rgb8(t.c),rgb8(t.d),rgb8(t.e),rgb8(look[own_].skin),
            vec3(.25));
        if (w_how.w == 0u) ink[1] = folk_coat_hue(ink[1], folk_var() & 15u, (t.how & (1u << 29)) != 0u);
        if ((w_how.y>>24)>=2u && w_how.w==0u) {
            const vec3 lightDye[7]=vec3[7](vec3(.79,.74,.59),vec3(.15,.43,.58),vec3(.85,.33,.22),
                vec3(.82,.63,.23),vec3(.27,.56,.43),vec3(.85,.81,.76),vec3(.57,.40,.55));
            vec3 dye=lightDye[own_%7u];
            ink[1]=mix(ink[1],dye,.77);
            ink[2]=mix(ink[2],dye,.46);
            ink[3]=mix(ink[3],lightDye[(own_/7u)%7u],.35);
        }
        uint prints = t.more>>8 & 255u;
        float sheen = 1., bronze = 0.;
        vec3 tile = vec3(1.,0.,0.);
        if (prints==8u && (t.how & COLD)!=0u && (seed%4u)!=0u) prints=(seed%2u)*12u;
        if (prints != 0u) {
            const float SIZE[4] = float[4](1.,1.0465,1.2245,1.2245);
            vec3 p = w_bind*SIZE[look[id].kind & 3u];
            if ((prints & 15u) == 9u) {
                bronze = 1.;
                tile = scales(p,far);
                ink[1] *= tile.x;
            } else if ((prints & 15u) != 0u) ink[1] = print_(ink[1],ink[5],prints & 15u,p,false,sheen);
            if ((prints>>4) != 0u) ink[3] = print_(ink[3],ink[5],prints>>4,p,true,sheen);
        }
)GLSL"
R"GLSL(
        ivec2 size = textureSize(tPart,0).xy;
        float level = textureQueryLod(tPart,v_uv).x, bare = 0.;
        int L = clamp(int(level+.5),0,7);
        size = max(size>>L,ivec2(1));
        vec2 x = v_uv*vec2(size)-.5;
        ivec2 i = ivec2(floor(x));
        vec2 w = x-vec2(i);
        vec3 dye = vec3(0.);
        float leather = 0., plate = 0., smooth_ = 0., legs_w = 0., inner_w = 0.;
        bool fine = far < 7.;                                           // edges between them matter near by only
        for (int k=fine?0:3;k<4;++k) {
            ivec2 e = fine ? ivec2(k&1,k>>1) : ivec2(step(vec2(.5),w));
            float a = fine ? (e.x==1?w.x:1.-w.x)*(e.y==1?w.y:1.-w.y) : 1.;
            int id_ = int(texelFetch(tPart,ivec3(clamp(i+e,ivec2(0),size-1),layer),L).r*7.+.5);
            dye += ink[id_]*a;
            if (id_ == 6) bare += a;
            if (id_ == 1) plate += a;
            if (id_ == 2) inner_w += a;
            if (id_ == 3) legs_w += a;
            if (id_ == 5) smooth_ += a;
            if (id_ == 4 || id_ == 7) leather += a;
        }
        s.c = f.rgb*f.rgb*4.*dye;
        s.n = bent(n,v_uv,g);
        float collar=max(0.,w_fit.x);
        if (bare>.5) {
            vec3 skin=ink[6]*vec3(.97,.96,.95);
            s.c=mix(clamp(s.c*vec3(.97,.96,.95),skin*.50,skin*1.32),skin,collar);
            s.n=normalize(mix(s.n,n,collar));
        }
        uint figure=look[id].kind&3u;
        vec3 p=w_bind*float[4](1.,1.0465,1.2245,1.2245)[figure];
        int dom_part = leather > .4 ? 4 : legs_w > .4 ? 3 : inner_w > .4 ? 2 : plate > .4 ? 1 : 5;
        if (w_how.w==0u) {
            if (cold && (w_fit.x<-.51 || (bare>.2 && w_fit.x<-.18))) {
                bare=0.; dom_part=5; s.c=vec3(.024,.022,.021)*(.56+1.5*f.r); s.rough=.82;
            }
            if (cold && p.y<.165) {
                bare=0.; dom_part=4; s.c=vec3(.028,.023,.020)*(.5+1.8*f.g); s.rough=.48;
            }
            uint wash=w_how.y>>24;
            if (wash==4u) {
                // Keep sleeves to the wrist, with the hand free of the cuff.
                float wrist=float[4](.58,.54,.56,.52)[figure];
                if (figure==1u && look[own_].bit_[1].c!=0u && p.y>.845 && p.y<1.45 && abs(p.x)<wrist) {
                    // The cloth runs to the waist even when she leans back.
                    vec3 blouse=mix(ink[1],vec3(.06,.27,.32),.73);
                    s.c=blouse*(.38+1.1*f.r);
                    bare=0.;
                }
                if (p.y>.83 && p.y<1.43 && abs(p.x)<wrist && bare>.1) {
                    bare=0.; s.c=ink[1]*.84; s.n=n;
                }
                if (p.y<.875 && p.y>.129) {
                    bare=0.; s.c=mix(ink[3],vec3(.68,.63,.53),.66)*(.63+.72*f.r);
                    if (p.y<.164) s.c*=.8;
                }
            } else if (wash>0u) {
                float y=w_bind.y/float[4](1.,1.,.79,.82)[figure];
                float hem=wash==5u ? .423 : wash>=2u ? .614 : .387;
                if(wash==5u && y>=hem && y<.578) {
                    s.c=ink[3]*.96; bare=0.; s.n=n;
                } else if (y<hem && y>.122) {
                    bare=1.; s.c=ink[6]; s.n=n;
                } else if (y<hem+.043 && y>=hem) {
                    bare=0.; s.c=ink[3]*1.26+vec3(.03,.031,.032);
                    if(y<hem+.006) s.c*=.62;
                } else if (y<=.122 && bare>.3) {
                    bare=0.; s.c=vec3(.147,.093,.048);
                }
                if (wash==2u && bare<.5) s.c*=.55;
            }
            // The webbing follows the coat exactly across every joint.
            if ((t.how & (PACK|PURSE))!=0u && p.y>1.01 && p.y<1.59 && abs(p.x)<.255) {
                bool sling=(t.how & PURSE)!=0u;
                float back=p.z+(figure%2u==0u?.018:.065);
                float down=clamp((1.46-p.y)*3.1,0.,1.);
                float x=sling ? p.x+.116-.275*down : abs(p.x)-.111-.092*down*down*sign(back);
                float dist=abs(x);
                if (!sling && back<0.) dist=abs(abs(p.x)-.111);
                float edge=sling?.011:.014;
                float seam=1.-smoothstep(edge-.002,edge+.001,dist);
                seam*=smoothstep(sling?1.02:1.122,sling?1.055:1.155,p.y);
                vec3 web=vec3(.022,.021,.023)*(1.+.75*smoothstep(edge-.005,edge-.002,dist));
                s.c=mix(s.c,web,seam); bare*=1.-seam;
            }
        }
        if (bare <= .5 && bronze*(plate+smooth_) <= .5) {
            folk_cloth_detail(s, n, p, uint(layer), dom_part, prints, t.how, own_, far, collar);
        }
        if (bronze*(plate+smooth_) > .5) {
            vec3 round_ = normalize(cross(vec3(0.,1.,0.),n)+vec3(1e-4,0.,0.)), up = cross(n,round_);
            s.n = normalize(n+(round_*tile.y+up*tile.z)*plate);
            s.metal = .85;
            s.rough = mix(.30,.38+.16*(1.-tile.x),plate);
        }
        if (!gl_FrontFacing) { s.c *= .5; s.ao *= .45; }
        // Subtle fabric rim nap on matte wool/knit/corduroy only.
        float rim = pow(max(0.,1.-abs(dot(normalize(-rel),n))),3.);
        s.c *= 1.+.28*rim*step(.75,s.rough)*(1.-bare);
        snow_k = falling && w_bind.y > .9 ? .60 : 0.;
        do_skin = bare > .5; do_light = !do_skin; skin_c = s.c; skin_n = s.n; skin_oil = .035;
        float bsk_h = 0., bsk_bs = 0.;
        if (do_skin) {
            float sk_ao = s.ao;
            folk_skin_detail(skin_c, skin_oil, sk_ao, thin_sss, bsk_h, bsk_bs, w_bind, figure, own_, ((look[own_].bit_[1].how >> 8) & 255u), far, false, 1.0);
            s.ao = sk_ao;
        }
        if (far < 4.5) skin_n = folk_bump(skin_n, bsk_h, bsk_bs);
    } else {
        Bit t = look[id].bit_[w_how.w];
        const vec3 fixed_[9] = vec3[9](vec3(.022),vec3(.52,.53,.55),vec3(.62,.60,.55),vec3(.018),vec3(.10,.045,.018),
            vec3(.024,.028,.028),vec3(.38,.035,.025),vec3(.56,.46,.26),vec3(.13));
        s.c = zone < 3u ? rgb8(zone==0u?t.a:(zone==1u?t.b:t.c))
            : (zone==6u ? rgb8(look[own_].skin) : fixed_[min(zone,11u)-3u]);
        s.rough = zone==4u ? .24 : zone==11u ? .85 : (zone==3u||zone==8u ? .26
            : mix(.85,.28,float((t.more>>8) & 255u)/255.));
        if (zone < 3u && dot(s.c,vec3(.3,.6,.1)) < .16) s.rough = max(s.rough,.76);
        s.metal = zone==4u ? .82 : 0.;
        float acc_h = 0., acc_bs = 0.;
        if ((w_how.x & (CAP|PACK))!=0u) {
            s.rough = .90;
            float rib_u = (w_bind.x + w_bind.z * .7) * 145.;
            float rib_v = folk_tvis(fwidth(rib_u)) * (1. - smoothstep(4.0, 7.5, far));
            float rib = rib_v > .005 ? sin(rib_u * 6.2831853) : 0.;
            s.c *= 1. + .10 * rib_v * rib;
            acc_h = rib * (rib_v * rib_v);
            acc_bs = .24 * rib_v;
        }
        // Thin, unprinted polythene. Leave dyed carriers, canvas totes and coats alone.
        uint carried = t.more >> 16;
        if (zone < 3u && (carried == 2u || carried == 256u) && ((t.more >> 8) & 255u) == 120u &&
            min(s.c.r,min(s.c.g,s.c.b)) > .42) {
            float crease = noise(w_bind.xy*vec2(61.,12.) + w_bind.z*32.);
            s.c = vec3(.342,.353,.341) * (.88 + .19*crease) * (1. - .18*F.hour.x);
            s.rough = .67;
            acc_h = crease;
            acc_bs = .14;
        }
        if (w_how.w == 12u && zone < 3u) {
            // 8-ribbed taut nylon umbrella canopy: rib ridge relief + wet sheen in rain.
            is_umbrella = true;
            s.rough = mix(.48, .20, F.wet.y);
            float ang = atan(w_bind.z, w_bind.x);
            float rib = abs(sin(ang * 4.));
            float fine8_u = 1. - smoothstep(5.5, 8.0, far);
            s.ao *= 1. - .12 * (1. - rib) * fine8_u;
            acc_h = rib;
            acc_bs = .18 * fine8_u;
        }
        if (far < 8.5) s.n = folk_bump(s.n, acc_h, acc_bs);
        if (zone == 5u && v_uv.y > 0.) {
            float col = step(.10,fract(v_uv.x*6.)), row = step(.42,fract(v_uv.y*24.+.31*floor(v_uv.x*6.)));
            float ink = col*row*.42*(.6+.8*noise(v_uv*vec2(90.,24.)));
            if (v_uv.y > .84 && v_uv.y < .95) ink = .8*step(.4,noise(vec2(v_uv.x*46.,3.)))*step(.04,fract(v_uv.x*2.));
            if (v_uv.y > .45 && v_uv.y < .78 && fract(v_uv.x*2.) > .52 && fract(v_uv.x*2.) < .92) ink =
                .35+.5*noise(v_uv*vec2(14.,9.));
            s.c *= 1.-ink;
        }
        s.c *= zone < 3u ? .92+.16*noise(w_bind.xy*43.+w_bind.zz*31.) : 1.;
        if (zone == 12u) dog(w_bind,t,id,far,n,s);
        else s.c = clamp(s.c, vec3(.018), vec3(.58));
        if (!gl_FrontFacing) s.c *= .5;
        snow_k = falling && w_bind.y > .9 ? .55 : 0.;
    }
    // Follow the bone through cloth and skin. The face is measured on the tailor's dummy.
    if (w_pose>=0) {
        vec4 state=ownPose[w_pose].face;
        vec4 wetness=ownPose[w_pose].wet;
        float grit=noise(w_bind.xy*173.+w_bind.z*39.);
        if(kind==1u && !is_eye) {
            vec3 eye; float sc,dx;
            folk_head_frame(look[own_].kind&3u,eye,sc,dx);
            vec3 d=(w_bind-eye)/sc;
            float brow=d.y+.22*d.x;
            if(state.y==1. && abs(brow-.057)<.029) {
                s.c=mix(vec3(.52,.465,.39),vec3(.77,.73,.64),grit);
                s.c*=.85+.15*smoothstep(.0,.08,fract(brow*87.));
                do_light=true; do_skin=false; s.rough=.89;
            }
            if (do_skin && d.z>-.07) {
                float bruise=length((d.xy-vec2(dx,-.01))*vec2(21.,34.))+.28*grit;
                skin_c=mix(skin_c,skin_c*vec3(.41,.18,.34),min(1.,state.x*.57)*(1.-smoothstep(.48,1.36,bruise)));
                if (printed() && state.x>0.) {
                    vec2 mark=printAt(27,(d.xy-vec2(dx,.016))*vec2(10.,-9.)+vec2(.5,.26));
                    if(state.x>1.) {
                        mark=max(mark,printAt(26,(d.xy+vec2(.019,.074))*vec2(15.,-15.)+vec2(.5,.26)));
                        mark=max(mark,printAt(28,(d.xy+vec2(.005,.044))*vec2(11.,-12.)+vec2(.5,.26))*.84);
                        mark=max(mark,printAt(29,(d.xy-vec2(dx+.013,-.036))*vec2(13.,-11.)+vec2(.5,.26))*.72);
                    }
                    float wet=mark.x*wetness.w;
                    skin_c=mix(skin_c,pigment(mark.y,wetness.z),wet);
                    skin_oil+=wet*(1.-wetness.z)*.07;
                } else if (state.x>1.) {
                    float drip=abs(d.x+.022-.13*(d.y+.074)+.0011*sin(d.y*513.));
                    float lip=length((d.xy+vec2(.022,.073))*vec2(52.,117.));
                    float split=1.-smoothstep(.32,1.,lip+.33*grit);
                    float streak=(1.-smoothstep(.0005,.0037,drip+.001*grit))*smoothstep(.073,.078,-d.y)
                        *(1.-smoothstep(.099,.114,-d.y));
                    float wet=max(split,streak);
                    skin_c=mix(skin_c,vec3(.092,.003,.002)*(.54+.75*grit),wet);
                    skin_oil+=wet*.09;
                }
                if (state.y==16. && abs(brow+.032)<.0026 && d.x>.012 && d.x<.067)
                    skin_c=mix(skin_c,vec3(.27,.094,.063),.78);
            }
        }
        vec3 worldAt=rel+F.cam.xyz;
        if (state.y==2.) {
            vec3 a=ownPose[w_pose].p[8].xyz,b=ownPose[w_pose].p[9].xyz;
            vec3 d=b-a;
            float t=clamp(dot(worldAt-a,d)/max(1.,dot(d,d)),0.,1.);
            vec3 strap=ownPose[w_pose].p[14].xyz-b;
            float u=clamp(dot(worldAt-b,strap)/max(1.,dot(strap,strap)),0.,1.);
            if ((distance(worldAt,a+t*d)<41. && t<.95) || distance(worldAt,b+strap*u)<17.) {
                s.c=vec3(.59,.57,.51)*(.82+.24*grit); do_light=true; do_skin=false;
            }
        }
        if(printed() && do_skin && kind!=1u && wetness.x+wetness.y>0.) {
            vec3 left=ownPose[w_pose].p[9].xyz, right=ownPose[w_pose].p[17].xyz;
            float a=distance(worldAt,left+.315*(left-ownPose[w_pose].p[8].xyz));
            float b=distance(worldAt,right+.315*(right-ownPose[w_pose].p[16].xyz));
            float wet=(a<b ? wetness.x : wetness.y)*(.47+.26*grit+.22*noise(w_bind.xy*39.))
                       *(1.-smoothstep(18.,56.,min(a,b)+grit*9.));
            skin_c=mix(skin_c,pigment(.65,wetness.z),wet);
            skin_oil+=wet*(1.-wetness.z)*.063;
        }
        for(int j=0;j<4;++j) {
            vec4 hole=ownPose[w_pose].wound[j];
            if(hole.w<=0.) continue;
            vec3 d=worldAt-hole.xyz;
            if (printed()) {
                vec4 x=ownPose[w_pose].across[j], y=ownPose[w_pose].down[j];
                float through=dot(d,cross(x.xyz,y.xyz));
                int cell=int(x.w+.5);
                float span=mix(34.,92.,smoothstep(28.,60.,hole.w));
                vec2 xy=vec2(dot(d,x.xyz),dot(d,y.xyz));
                vec2 uv=xy/(2.*span)+vec2(.5,.401);
                vec2 stain=printAt(cell,uv);
                float dry=smoothstep(18.,135.,y.w);
                float w=stain.x*wetness.w*(1.-smoothstep(140.,182.,through))*smoothstep(-59.,-24.,through);
                if(w>.003) {
                    vec3 dye=pigment(stain.y,dry)*(.64+.46*grit);
                    if(cell<6) dye*=.08+.92*smoothstep(2.,5.,length(xy));
                    s.c=mix(s.c,dye,w);
                    skin_c=mix(skin_c,dye,w);
                    s.rough=mix(s.rough,mix(.24-.11*stain.y,.8,dry),w);
                    skin_oil+=w*.065*(1.-dry);
                }
                continue;
            }
            float r=length(d)/hole.w+.21*grit+.22*noise(w_bind.xy*48.+w_bind.z*33.);
            float down=clamp(-d.y/hole.w,0.,1.7);
            float run=length(d.xz+vec2(2.4*sin(d.y*.16),0.));
            float w=1.-smoothstep(.76,1.23,r);
            w=max(w,smoothstep(26.,49.,hole.w)*smoothstep(.26,.7,down)*(1.-smoothstep(1.28,1.7,down))
                *(1.-smoothstep(4.,13.,run+grit*3.)));
            if(w>0.) {
                vec3 dye=vec3(.14,.003,.002)*(.53+.56*grit)*mix(1.,.38,smoothstep(28.,68.,hole.w));
                if(length(d)<7.) dye*=.15;
                s.c=mix(s.c,dye,w*.94); skin_c=mix(skin_c,dye,w);
                s.rough=mix(s.rough,.24,w); skin_oil+=w*.073;
            }
        }
    }
    c = vec3(0.);
    if (do_skin) {
        Surf sk = s; sk.c = skin_c; sk.n = skin_n;
        c = light_skin_v2(sk, rel, n, skin_oil, thin_sss);
    }
    if (do_light) {
        snow_here = snow_k;
        vec3 cl = light(s,rel,n);
        snow_here = 0.;
        if (is_head_hair) cl = folk_hair_neutral(cl, s.c);
        if (do_hair_sheen) cl += folk_hair_sheen(s.c, s.n, hair_T, rel, hair_sc, hair_sf, s.ao, far);
        else if (!is_eye) cl += folk_rain_glint(s.n, rel, s.rough, s.ao, far, is_umbrella);
        c = do_skin ? mix(cl,c,skin_mix) : cl;
    }
    if (do_skin) s.c = do_light ? mix(s.c, skin_c, skin_mix) : skin_c;
    if (is_eye) c = folk_eye_glint(c, s.c, n, rel);
    c = beside_her(c,s,rel);
    if (F.ship.z > 0.) c = mix(c,rgb8(((uint(F.ship.w)&255u)<<16)|(uint(F.ship.w)&65280u)|(uint(F.ship.w)>>16)),F.ship.z);
    oColour = finish(c,rel);
#endif
}
)GLSL";

// Per-sole contact shadows (left sole, right sole), soft body AO, and distant sun shadow beyond cascade 0.
const char* const blob_vs = R"GLSL(
layout(std430, binding=22) readonly buffer Palette { vec4 bone[]; };
layout(std430, binding=25) readonly buffer Seen { uint seen[]; };
layout(binding=62) uniform sampler2D tGround; // JOY grid
layout(binding=51) uniform sampler2DArrayShadow tShadow;
out vec2 q_;
flat out float dark;
flat out float tight;
float ground(vec2 p) {
    vec2 u = clamp(p/512.,vec2(0.),vec2(textureSize(tGround,0))-1.001);
    ivec2 i = ivec2(u);
    vec2 f = u-vec2(i);
    #define G(a,b) float(texelFetch(tGround,(i+ivec2(a,b)).yx,0).r)
    return mix(mix(G(0,0),G(1,0),f.x),mix(G(0,1),G(1,1),f.x),f.y);
}
vec3 joint_rel(uint who, int base, int j) {
    Joint J = joint[base + j];
    vec3 pr = -(J.inv0.xyz * J.inv0.w + J.inv1.xyz * J.inv1.w + J.inv2.xyz * J.inv2.w);
    uint b = who * uint(SLOTS * 3) + uint(j * 3);
    vec4 q4 = vec4(pr, 1.);
    return vec3(dot(bone[b], q4), dot(bone[b + 1u], q4), dot(bone[b + 2u], q4));
}
void main() {
    uint i = uint(gl_InstanceID) >> 2;
    uint slot = uint(gl_InstanceID) & 3u;
    Folk e = person[i];
    Look l = look[e.row.w & 0xFFFFu];
    vec3 rel = e.p.xyz - F.cam.xyz;
    float far = length(rel);
    int c = int[6](0,1,2,2,1,3)[gl_VertexID];
    vec2 k = vec2(c&1,c>>1)*2.-1.;
    q_ = k;
    tight = 0.;
    uint act = e.more.x & 255u;
    bool cyclist = e.motion.w < -1.5 && e.motion.w > -6.5 && e.motion.z < -.5;
    bool driver = abs(e.motion.w + 8.) < .01;
    bool seated = act == 6u || act == 24u || act == 25u || (act >= 66u && act <= 81u);
    if ((seen[i] & 15u) == 0u || act - LIE < 4u || (e.more.x >> 11 & 1u) != 0u || driver) {
        dark = 0.; gl_Position = vec4(2.,2.,2.,1.); return;
    }
    vec2 center = e.p.xz, a = vec2(sin(e.p.w), cos(e.p.w)), b = vec2(cos(e.p.w), -sin(e.p.w));
    float base_y = e.p.y;
    if (slot < 2u) {
        // Left (slot 0) and right (slot 1) tight contact shadows directly under each shoe sole.
        if (far > 18. * METRE || (l.kind & 255u) >= 4u || cyclist || seated) {
            dark = 0.; gl_Position = vec4(2.,2.,2.,1.); return;
        }
        int base = int(l.kind & 255u) * SLOTS;
        int j_ank = slot == 0u ? 24 : 28;
        int j_toe = slot == 0u ? 25 : 29;
        vec3 ank = joint_rel(i, base, j_ank);
        vec3 toe = joint_rel(i, base, j_toe);
        vec2 fwd = toe.xz - ank.xz;
        float fl = length(fwd);
        vec2 dir = fl > 1. ? fwd / fl : vec2(sin(e.p.w), cos(e.p.w));
        vec2 side = vec2(dir.y, -dir.x);
        // Sole center lies slightly behind the ball toward the heel.
        vec2 sole_rel = mix(ank.xz, toe.xz, .42);
        center = F.cam.xz + sole_rel;
        float gy = ground(center);
        if (abs(gy - base_y) > 260.) gy = base_y;
        float lift_m = max(0., (F.cam.y + min(toe.y, ank.y) - gy) / METRE - .025);
        float near_g = exp(-lift_m * 11.);
        float grow = 1. + lift_m * 3.2;
        float sc = l.tall * METRE;
        a = dir * (.165 * sc * grow);
        b = side * (.082 * sc * grow);
        // Crisp dark sole AO in sun, shade, and rain; fades cleanly with distance.
        dark = (.66 + .08 * F.wet.y) * near_g * (1. - smoothstep(12. * METRE, 18. * METRE, far));
        tight = 1.;
    } else if (slot == 2u) {
        // Soft overall stance AO shadow (subtle near camera where sole shadows dominate, stronger mid-range).
        float sc = l.tall * METRE;
        a *= .33 * sc; b *= .36 * sc;
        float far_w = smoothstep(4. * METRE, 14. * METRE, far);
        dark = mix(.22, .52 * (1. - .45 * F.sun.w), far_w) * (1. - smoothstep(60000., 90000., far));
    } else {
        // Distant sun shadow beyond the near shadow map cascade.
        float tall = l.shape.y * METRE;
        vec2 s = -F.sun.xz / max(F.sun.y, .12) * tall;
        a = s * .5; center += s * .5; b = normalize(vec2(-s.y, s.x)) * .24 * METRE;
        vec3 d = rel - F.casc[0].xyz;
        float in_ = max(abs(dot(d, F.light[0].xyz)), abs(dot(d, F.light[1].xyz))) / max(F.casc[0].w, 1.);
        dark = F.casc[0].w > 0. && in_ > .95 ? .62 * F.sun.w * (1. - grey()) : 0.;
        vec3 p = rel + vec3(0., 300., 0.) - F.casc[1].xyz;
        vec2 u = vec2(dot(p, F.light[0].xyz), dot(p, F.light[1].xyz)) / max(F.casc[1].w, 1.);
        if (dark > 0. && max(abs(u.x), abs(u.y)) < .97) dark *= texture(tShadow,
            vec4(u * .5 + .5, 1., .5 - (.5 * dot(p, F.light[2].xyz) + 12.) / F.light[0].w));
        dark *= 1. - smoothstep(60000., 90000., far);
    }
    if (dark < .01) { gl_Position = vec4(2.,2.,2.,1.); return; }
    vec2 g = center + a * k.y + b * k.x;
    float y = ground(g);
    if (abs(y - base_y) > 260.) y = base_y;
    vec3 p = vec3(g.x, max(y, base_y - 60.) + 4., g.y) - F.cam.xyz;
    gl_Position = clip_pos(p);
    gl_Position.z -= .000025 * gl_Position.w;
}
)GLSL";
const char* const blob_fs = R"GLSL(
in vec2 q_;
flat in float dark;
flat in float tight;
layout(location=0) out vec4 oColour;
float seg_dist(vec2 p, vec2 a, vec2 b) {
    vec2 pa = p-a, ba = b-a;
    float h = clamp(dot(pa,ba)/max(dot(ba,ba),1e-5),0.,1.);
    return length(pa-ba*h);
}
void main() {
    float r = length(q_);
    float k = tight > .5 ? (1. - smoothstep(.32, 1.0, r)) : (1. - smoothstep(.15, 1.0, r));
    if (k <= 0.) discard;
    oColour = vec4(vec3(1. - dark * k), 1.);
}
)GLSL";
} } }
