// The last word on her legs (grace_legs.h): over every bend of both hips and knees no pose stays a frog, no limb changes its length, hips and boots
// stay where they were, the knees answer without a jump, and the dolphin kick keeps both legs together.
#include "../src/lara_moves.h"
#include "../src/grace_legs.h"
#include <cstdio>
#include <cmath>
#include <cstdint>

using namespace trmod;
using street::V; using street::Mat;
static int failed=0;
static void check(bool ok,const char* what,double a=0,double b=0) { if (!ok && ++failed<=20) std::printf("FAILED %s (%.3f %.3f)\n",what,a,b); }
static Mat axes(V right,V down) { Mat m; m.x=right; m.y=down; m.z=cross(right,down); return m; }
constexpr float kUpper=182,kLower=199;
// One leg: how far the thigh is drawn up, how far it is thrown out, how deep the knee is bent (degrees).
static void leg(posture::Joint* j,int h,float up,float out,float bend) {
    const float d=grace::degree,sign=h ? 1.f : -1.f;
    posture::Joint* a=j+(h ? posture::ThighR : posture::ThighL);
    const Mat p=j[0].r;
    a->p=j[0].p+p.x*(sign*38)+p.y*12;
    const V t=p.x*(sign*std::sin(out*d))+p.y*(std::cos(out*d)*std::cos(up*d))+p.z*(std::cos(out*d)*std::sin(up*d));
    V fore=unit(joint_limits::flat(p.z*std::cos(up*d)-p.y*std::sin(up*d),t),p.z);
    const V s=t*std::cos(bend*d)-fore*std::sin(bend*d),right=unit(cross(t,fore),p.x);
    a->r=axes(right,t); a[1].p=a->p+t*kUpper; a[1].r=axes(right,s); a[2].p=a[1].p+s*kLower; a[2].r=joint_limits::axes(right,p.y);
}
static void body(posture::Joint* j,float yaw,float lean) {
    const float c=std::cos(yaw),s=std::sin(yaw);
    for (int i=0;i<posture::Pieces;++i) { j[i].p=V{100,-450,300}; j[i].r=axes(V{c,0,-s},V{0,1,0}); }
    const V down=unit(j[0].r.y*std::cos(lean)+j[0].r.z*std::sin(lean),j[0].r.y);
    j[0].r=axes(j[0].r.x,down);
}
static bool lengths(const posture::Joint* j,double& u,double& v) {
    for (int h=0;h<2;++h) {
        const posture::Joint* a=j+(h ? posture::ThighR : posture::ThighL);
        u=norm(a[1].p-a->p); v=norm(a[2].p-a[1].p);
        if (std::fabs(u-kUpper)>.6 || std::fabs(v-kLower)>.6) return false;
    }
    return true;
}
static bool upright(const Mat& m) {
    return std::fabs(norm(m.x)-1)<.01f && std::fabs(norm(m.y)-1)<.01f && std::fabs(norm(m.z)-1)<.01f &&
           std::fabs(dot(m.x,m.y))<.01f && std::fabs(dot(m.y,m.z))<.01f && dot(cross(m.x,m.y),m.z)>.98f;
}
int main() {
    int poses=0,moved=0,shifted=0; float far_=0,narrow=1e9f; float worst=0,before=0,jump=0; double u=0,v=0;
    for (int yaw=0;yaw<3;++yaw) for (int lean=-1;lean<=2;++lean)
    for (int up=-20;up<=120;up+=20) for (int up2=-20;up2<=120;up2+=20)
    for (int bend=0;bend<=150;bend+=15) for (int bend2=0;bend2<=150;bend2+=30) {
        V last[2]; bool have=false;
        for (float out=0;out<=66;out+=2) {
            posture::Joint j[posture::Pieces]; body(j,yaw*2.1f,lean*.35f);
            leg(j,0,float(up),out,float(bend)); leg(j,1,float(up2),out*.9f,float(bend2));
            posture::Joint was[posture::Pieces]; for (int i=0;i<posture::Pieces;++i) was[i]=j[i];
            const float f=grace::legs(j).frog; const bool did=grace::guard(j); const float g=grace::legs(j).frog;
            ++poses; moved+=did; before=(std::max)(before,f); worst=(std::max)(worst,g);
            check(did==(f>grace::kFrog),"the rule answers exactly where it is needed",f,did);
            check(g<=(std::max)(.25f,grace::kFrog),"no frog is left",f,g);
            check(lengths(j,u,v),"no limb changes its length",u,v);
            for (int h=0;h<2;++h) {
                const int a=h ? posture::ThighR : posture::ThighL;
                const float sign=h ? 1.f : -1.f,went=norm(j[a+2].p-was[a+2].p);
                check(norm(j[a].p-was[a].p)<.01f,"hips stay");
                if (went>.5f) {                                // only inwards, and only from a stance wider than a stride
                    ++shifted; far_=(std::max)(far_,went);
                    check(dot(j[a+2].p-was[a+2].p,j[0].r.x)*sign<.5f,"a boot comes inwards only",dot(j[a+2].p-was[a+2].p,j[0].r.x)*sign);
                    narrow=(std::min)(narrow,dot(was[a+2].p-was[a].p,j[0].r.x)*sign);
                }
                check(upright(j[a].r) && upright(j[a+1].r),"each piece keeps square axes");
                if (have) jump=(std::max)(jump,norm(j[a+1].p-last[h]));
                last[h]=j[a+1].p;
            }
            have=true;
        }
    }
    std::printf("guard: %d poses, %d mended, worst before %.2f after %.2f; a knee moves at most %.1f units for two degrees; %d boots brought in, at most %.0f units, none that stood less than %.0f outside its hip\n",poses,moved,before,worst,jump,shifted,far_,narrow);
    check(jump<24,"the knees answer without a jump",jump);

    // The kick: every beat a frog can make becomes one with the knees together, and it comes in without a jump.
    int beats=0; float apart=0,flick=0,open=0,kick=0;
    for (int lean=-1;lean<=1;++lean) for (int up=0;up<=100;up+=10) for (int out=0;out<=70;out+=10) for (int bend=0;bend<=140;bend+=10) {
        V knee{}; bool have=false;
        for (int b=0;b<=8;++b) {
            posture::Joint j[posture::Pieces]; body(j,.7f,1.3f+lean*.3f); leg(j,0,float(up),float(out),float(bend)); leg(j,1,float(up),float(out),float(bend));
            grace::swim(j,b/8.f); ++beats;
            check(lengths(j,u,v),"no limb changes its length in the kick",u,v);
            const int a=posture::ThighL;
            for (int k=0;k<3;++k) if (!upright(j[a+k].r)) {
                check(false,k==0 ? "square axes in the kick: thigh" : k==1 ? "square axes in the kick: shin" : "square axes in the kick: boot",b,up*10000+out*100+bend);
                static int told=0; const Mat& m=j[a+k].r;
                if (told++<3) std::printf("   |x| %.3f |y| %.3f |z| %.3f xy %.3f yz %.3f hand %.3f\n",norm(m.x),norm(m.y),norm(m.z),dot(m.x,m.y),dot(m.y,m.z),dot(cross(m.x,m.y),m.z));
            }
            if (have) flick=(std::max)(flick,norm(j[a+1].p-knee));
            knee=j[a+1].p; have=true;
            if (b==8) {
                const grace::Legs l=grace::legs(j);
                apart=(std::max)(apart,(std::max)(l.out[0],l.out[1])); open=(std::max)(open,(std::max)(l.bend[0],l.bend[1]));
                check(l.frog<=grace::kFrog,"the kick is no frog's",l.frog); kick=(std::max)(kick,l.frog);
            }
        }
    }
    std::printf("kick: %d beats, frog at most %.2f, knees at most %.1f degrees outwards and %.1f bent, a knee moves at most %.1f units in one tick of coming in\n",beats,kick,apart,open,flick);
    check(apart<=12,"legs together",apart); check(flick<=45,"it comes in without a jump",flick);
    std::printf(failed ? "FAILED: %d\n" : "ALL PASS\n",failed);
    return failed ? 1 : 0;
}
