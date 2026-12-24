// Per-line acting, in the dialogue mixer's time domain. No gameplay state lives here.
#pragma once
#include <atomic>
#include "lip_sync.h"
#include <cmath>
#include <cstring>
#include <mutex>
#include <vector>

namespace trmod { namespace acting {
struct Pose {
    float look=0, up=0, lift=0, lid=0, smile=0;  // gaze, asymmetric brow, lid and mouth corner
    float nod=0, turn=0, tilt=0, lean=0, shoulder=0;  // degrees, positive nod looks up
    float jaw=0, round=0, wide=0, bite=0;
    lip::Speaker npc{};
};
struct Beat { int line=0, at=0; Pose pose; };

inline bool direction(const char* id, Pose& out) {
    struct Mark { const char* id; Pose p; };
    static constexpr Mark marks[] = {
        {"rest",{}},
        {"distant", { .50f,-.32f,-.14f,.36f, .02f, -4, 7, 4,-3, 4}},
        {"dismiss", { .17f,-.30f, .12f,.26f, .21f, -4, 3, 3,-2, 2}},
        {"doubt",   {-.54f,-.19f, .42f,.18f, .22f, -3,-2, 4,-2, 3}},
        {"glance",  {-.62f,-.24f, .65f,.04f, .06f, -2,-2, 3,-2, 3}},
        {"attend",  {-.18f, .11f, .93f,-.31f,.00f,  0,-1, 1, 1, 1}},
        {"engage",  {-.14f,-.21f, .48f,-.15f,.08f,  2,-3,-2, 6,-3}},
        {"consider",{-.30f,-.16f, .32f,.07f, .28f,  1,-1,-1, 3,-1}},
        {"grin",   {-.07f,-.21f,.91f,.33f,2.32f, 4, 0, 6,-1,0}},
        {"read",   { .38f,-1.f,.62f,.20f,1.52f,-19, 5, 5, 1,1}},
        // The eyes check the decimal before the mouth gives the game away.
        {"verify",  {-.23f,-1.f,.71f,.05f,1.17f,-19, 5, 5, 1,1}},
        {"flat",    { .12f,-1.f,-.39f,.45f,-.51f,-16, 4, 1, 1,0}},
        {"accuse",  {-.64f,.23f,-.53f,.10f,-.74f,-15, 3, 1, 1,0}},
        // The name registers first. Don't tip the torso until she has decided to ask.
        {"drift",   { .47f,-.38f,-.16f,.43f,.04f,-4, 4, 3,-2,2}},
        {"register",{-.19f,-.04f,.33f,.01f,.02f,-4, 4, 3,-2,2}},
        {"intent",  {-.18f,-.09f,.48f,-.08f,0.f,-2, 1, 1,-1,1}},
        {"inquiry", {-.16f,-.12f,.31f,.02f,.04f, 1,-2,-1, 3.7f,-1}},
        {"stung",  { .24f,-1.f,.92f,-.43f,-.24f,-14, 3, 2, 2,0}},
        {"irked",  {-.64f, .09f,-.77f,.28f,-.91f,-2,-8,-5,1,-2}},
        // Uneven smile, self-satisfied squint, then the moment the pitch fails.
        {"smirk",   {-.16f,.03f,.68f,.36f,1.20f, 3,-4,-3,0,-2}},
        {"beam",    {-.12f,.10f,.86f,.26f,1.58f, 5,-3,-4,1,-3}},
        {"sell",    {-.16f,.04f,.47f,.18f,.77f, 2,-3,-2,0,-1}},
        {"caught",  { .12f,-.08f,.91f,-.24f,.08f,-2, 1, 1,0,1}},
        {"wince",   { .17f,-.24f,-.36f,.73f,-.37f,-3, 2, 2,-1,2}},
        {"puzzle",  {-.13f,-.08f,.65f,.04f,-.26f,-1,-2, 3,0,1}},
        {"amused",  {-.13f, .04f, .72f,.09f, .79f,  0, 0, 0, 1, 0}},
        // Eyes alone, for a lens that sees nothing else: the head stays as "engage" left it.
        {"eyes_up",   { .02f,1.35f,.34f,-.22f,.02f, 2,-3,-2, 6,-3}},
        {"eyes_shut", { .02f,-.20f,.16f,2.8f,.03f, 2,-3,-2, 6,-3}},        // quite: 6.5 units lie between the rims, the lids follow for three quarters
        {"eyes_level",{ .00f, .00f,.30f,-.04f,.06f, 2,-3,-2, 6,-3}}
    };
    for(const auto& m:marks) if(std::strcmp(id,m.id)==0){out=m.p;return true;}
    return false;
}
inline float unit(float x) {return x<0 ? 0 : x>1 ? 1 : x;}
inline float ease(float x) { x=unit(x);return x*x*(3-2*x); }
inline Pose sample(const std::vector<Beat>& beats,int line,int ms) {
    Pose a;
    int start=0;
    for(const auto& b:beats){
        if (b.line>line) break;
        if (b.line<line || b.at<=ms) {
            a=b.pose; start=b.line==line?b.at:0;
            continue;
        }
        // Eyes settle first, followed by the brow and finally the weight shift.
        const float x=float(ms-start)/float(b.at-start);
        const float glance=ease(2.6f*x), face=ease(1.35f*x), weight=ease(x);
        auto mix=[](float p,float q,float t){return p+(q-p)*t;};
        return {mix(a.look,b.pose.look,glance),mix(a.up,b.pose.up,glance),
            mix(a.lift,b.pose.lift,face),mix(a.lid,b.pose.lid,face),mix(a.smile,b.pose.smile,face),
            mix(a.nod,b.pose.nod,weight),mix(a.turn,b.pose.turn,weight),mix(a.tilt,b.pose.tilt,weight),
            mix(a.lean,b.pose.lean,weight),mix(a.shoulder,b.pose.shoulder,weight)};
    }
    return a;
}
// Short PCM window around the audible syllable. Open less on fricatives and breaths.
inline void speech(Pose& p,const short* pcm,size_t frames,int channels,int rate,int ms) {
    p.jaw=p.round=p.wide=p.bite=0;
    if(!pcm || (channels!=1 && channels!=2) || rate<1000 || ms<0) return;
    const size_t center=size_t(ms)*rate/1000;
    if(center>=frames)return;
    const size_t before=rate/50, last=center+rate/24;
    const size_t lo=center>before?center-before:0, hi=last>frames?frames:last;
    double a=0,d=0,prev=0;
    for(size_t i=lo;i<hi;++i) {
        const double x=pcm[channels*i]/32768.;
        a+=x*x;
        if(i>lo)d+=(x-prev)*(x-prev);
        prev=x;
    }
    const float level=float(std::sqrt(a/(hi-lo)));
    const float edge=float(std::sqrt(d/(a+1e-6)))*float(rate/44100.);
    const float vowel=1.f-ease((edge-.094f)*3.6f);
    p.jaw=unit((level-.010f)*5.2f)*(.22f+.78f*vowel);
    p.round=p.jaw*ease((.115f-edge)*14.f);
    p.wide=unit(level*11.f)*ease((edge-.065f)*6.f);
}

// The lens belongs to the camera, independent of the actor and gesture settings.
// Negative for an unobstructed lens, otherwise seconds since the glass insert began.
inline std::atomic<float>& pane() { static std::atomic<float> seconds{-1.f}; return seconds; }
inline std::atomic<float>& lens() { static std::atomic<float> zoom{1.f}; return zoom; }
struct Channel {
    std::atomic<bool> on{false};
    std::mutex guard;
    Pose value{};
    void publish(const Pose& p) {
        std::lock_guard<std::mutex> lock(guard);
        value=p;on.store(true,std::memory_order_release);
    }
    Pose read() {
        std::lock_guard<std::mutex> lock(guard);
        return value;
    }
    void clear(){on.store(false,std::memory_order_release);}
};
inline Channel& channel(){static Channel c;return c;}

// 30 head joints, affine matrices in row order. Work on a copy, in bind-space
// directions taken from the skull so turning the actor also turns the expression.
inline void offset(float* m, int joint, float x, float y, float z) {
    for(int row=0;row<3;++row) {
        const auto* r=m+2*12+row*4;
        m[joint*12+row*4+3]+=r[0]*x+r[1]*y+r[2]*z;
    }
}
inline void deform(float* m, const Pose& p) {
    // A silent grin shows a sliver of upper teeth, even between words.
    const float grin=ease((p.smile-1.f)*.85f);
    offset(m,15,0,6.7f*p.jaw+1.12f*grin,-1.6f*p.jaw);
    offset(m,4,0,2.4f*p.jaw,1.3f*p.round);
    for(int k=0;k<2;++k){
        const float side=k==0?1.f:-1.f;
        const float corner=p.smile*(k?.56f:1.f);
        const float outward=side*(1.25f*p.wide-1.45f*p.round+.81f*corner+1.75f*grin);
        offset(m,5+k,outward*.3f,-.5f*corner,0);
        offset(m,7+k,outward,-2.15f*corner-.55f*p.jaw,1.1f*p.round);
        offset(m,9+k,outward,2.5f*p.jaw-2.41f*corner,1.2f*p.round);
        offset(m,11+k,outward*.5f,-1.28f*p.jaw-.76f*p.bite-1.6f*grin,1.64f*p.round);
        offset(m,13+k,outward*.5f,5.85f*p.jaw-1.25f*p.bite+1.15f*grin,1.55f*p.round-2.3f*p.bite);
        offset(m,16+k,0,2.45f*p.lid-.42f*p.up,0);
        offset(m,18+k,0,-.56f*p.lid-.54f*corner,0);
        const float brow=p.lift*(k?1.0f:.68f);
        offset(m,20+k,0,-2.2f*brow,0);
        offset(m,22+k,0,-3.3f*brow,0);
        offset(m,24+k,0,-1.65f*brow,0);
        // Rotate each eyeball about its own centre, never slide it out of its socket.
        const float cx=k?-17.8f:15.9f, cy=-284.8f, cz=39.f;
        float yaw=.224f*p.look, pitch=.16f*p.up;
        float c=std::cos(yaw),s=std::sin(yaw),a=std::cos(pitch),b=std::sin(pitch);
        for(int row=0;row<3;++row){
            auto* r=m+(26+k)*12+row*4;
            const float x=r[0],y=r[1],z=r[2];
            r[0]=c*x-s*z;
            r[1]=s*b*x+a*y+c*b*z;
            r[2]=s*a*x-b*y+c*a*z;
            r[3]+=(x-r[0])*cx+(y-r[1])*cy+(z-r[2])*cz;
        }
        offset(m,28+k,0,-.78f*corner,.25f*corner);
    }
}
} }
