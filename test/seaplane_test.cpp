#include "../src/seaplane_sim.h"
#include <cstdio>
#include <cassert>
using namespace trmod::seaplane;
namespace boat=trmod::boat;
struct Lake:boat::Lake {
    float wave=0;
    boat::Water at(float,float z) override {
        boat::Water w;
        w.height=wave*sinf(z*.39f); w.dz=.39f*wave*cosf(z*.39f);
        return w;
    }
    bool wall(float,float,float,float&,float&) override { return false; }
} sea;
static void drive(Run& r,Hull& h,float gas,float wheel,bool key=false) {
    Channel water(r,sea);
    r.advance(h,true,gas,sea.at(r.plane.x,r.plane.z).height);
    r.controls(h,gas,wheel);
    boat::step(h,water,gas,wheel);
    r.jump(h,key);
}
static bool attempt(Run r,Hull h) {
    for(int i=0;i<50;++i) {
        drive(r,h,1,0,i==0);
        if(r.hold==Hanging) {
            assert(fabsf(r.along)<=1.8f);
            return true;
        }
    }
    return false;
}
static float window(float wind,int skill,bool seen) {
    Run r; r.wind=wind; r.seen=seen;
    Hull h;
    boat::place(h,sea,lane+(skill?1:-1)*(4.8f+skill*1.25f),start-6-skill*8.f,0);
    h.speed=9; r.plane.x=lane; r.plane.z=start; r.plane.yaw=0; r.plane.speed=9;
    r.change(Displacement);
    sea.wave=.045f*skill;
    int longest=0,count=0;
    for(int i=0;i<1000;++i) {
        float e=fabsf(h.x-lane)-5;
        float steer=(h.x>lane?1:-1)*boat::clamp(-.086f*e-3*h.yaw-.32f*h.turn,-1,1);
        if(!skill) steer=0;
        if(skill==2 && i>155 && i<168) steer=.6f;
        drive(r,h,i<skill*13?0.f:1.f,steer);
        if(r.phase==Break) break;
        if(r.phase==Step && i%3==0) {
            if(attempt(r,h)) { ++count; if(count>longest) longest=count; }
            else count=0;
        }
    }
    assert(r.phase==Break && r.horn>0);
    printf("wind %.1f driver %d spotted %d longest %.1f s\n",wind,skill,int(seen),longest*.1f);
    return longest*.1f;
}
static void journey() {
    Run r;
    Hull h;
    sea.wave=0;
    boat::place(h,sea,pier+35,gap,0);
    for(int i=0;i<989;++i) r.advance(h,true,0,0);
    assert(r.phase==Load && r.quiet(h) && !r.seen);
    for(int i=0;i<1200 && r.phase!=Turn;++i) r.advance(h,true,0,0);
    assert(r.phase==Turn && r.boxes==4);
    int time=0;
    while(r.phase==Turn && time++<300) r.advance(h,true,0,0);
    assert(r.phase==Displacement && fabsf(r.plane.x-lane)<.01f);
    boat::place(h,sea,lane-5,start-8,0);
    h.speed=9;
    int air=0;
    float pitch=0;
    for(;time<1400 && r.phase!=Away;++time) {
        if(r.phase==Hump) pitch=fmaxf(pitch,r.plane.pitch);
        drive(r,h,1,0,r.phase==Step && r.plane.speed>=21);
        if(r.hold==Vault && r.move==13) assert(r.feet.y>h.y+.74f);
        if(r.hold==Leap && !r.move) {
            Point deck=boat::aboard(h,0,.915f,2.5f);
            assert(fabsf(deck.y-r.feet.y)<.001f);
        }
        if(r.phase==Climb) ++air;
    }
    assert(pitch>.14f && air==240 && r.phase==Away && r.hold==Hanging);
    assert(r.plane.y>39 && r.plane.z<453*block);
    printf("turn to handover %.2f s, off water %d ticks, altitude %.2f m, v %.2f\n",time/30.f,air,r.plane.y,r.plane.z/block);
}
static void missed() {
    Run r;
    Hull h;
    boat::place(h,sea,lane+9,start+67,0); h.speed=21;
    r.change(Step);
    r.plane.x=lane; r.plane.z=start+70; r.plane.yaw=0; r.plane.speed=22;
    for(int i=0;i<60 && r.hold!=Swimming;++i) drive(r,h,1,0,i==0);
    assert(r.hold==Swimming);
    int back=0;
    for(int i=0;i<600 && r.phase!=Displacement;++i) {
        r.advance(h,back!=0,0,0);
        if(!back) {
            r.recover(h,r.feet);
            boat::step(h,sea,0,0);
            Point stern=boat::aboard(h,0,0,-4);
            if(hypotf(stern.x-r.feet.x,stern.z-r.feet.z)<.75f && fabsf(h.speed)<2) back=i+1;
        }
    }
    assert(back && r.phase==Displacement && r.plane.yaw==0);
    printf("miss, ladder back in %.2f s, turned for another run\n",back/30.f);
}
static void clearances() {
    Run r;
    float dx,dz;
    for(float k:{-1.f,1.f}) {
        assert(r.wall(pier,gap-k*track,.2f,dx,dz));
        assert(!r.wall(pier+1.9f,gap-k*(track+1),.2f,dx,dz));
    }
    Hull h;
    boat::place(h,sea,pier+40,gap,0);
    r.advance(h,true,1,0);
    assert(r.seen && r.phase==Engines && r.boxes==0);
}
static void crossing() {
    Run r;
    r.plane.x=lane; r.plane.z=start; r.plane.yaw=0; r.plane.speed=14; r.spray=1;
    Channel water(r,sea);
    assert(water.at(lane,start-15).streamZ>1);
    Hull h; boat::place(h,water,lane+15,start-15,-1.5707963f); h.speed=21;
    bool air=false;
    for(int i=0;i<25;++i) { boat::step(h,water,1,0); air|=h.flying; }
    assert(air);
}
int main() {
    clearances();
    journey();
    missed();
    crossing();
    float worst=100;
    for(float w:{0.f,1.5f,3.f}) for(bool seen:{false,true}) for(int i=0;i<3;++i)
        worst=fminf(worst,window(w,i,seen));
    fflush(stdout);
    assert(worst>=8);
    return 0;
}
