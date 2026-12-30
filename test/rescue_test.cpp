// Five crosswinds. Can a stranger read the miss, try again and get him in?
#include "../src/rescue_sim.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace trmod::rescue;
constexpr Point hand{0,1.45f,0};
static Point aim(float lateral,float elevation=.30f) {
    float a=atanf(lateral/70);
    return {cosf(a)*cosf(elevation),sinf(elevation),sinf(a)*cosf(elevation)};
}
static void leave(const Sim& s) {
    Sim back=s;
    back.leave();
    assert(back.stage==Waiting && back.work==0 && back.smoke==0);
    assert(back.best==s.best && back.drill==s.drill);
    assert(back.shoot(hand,aim(-7)));
}
static void crossing(int skill,float wind) {
    Sim s;
    s.wind=wind;
    s.time=skill*1.87f;
    float began=s.time;
    int tries=0, heaves=0;
    bool smoke=false;
    Stage last=Ashore;
    float error=skill==2?13.f:skill==1?-5.f:.1f;
    while (s.stage!=Ashore && s.time-began<240) {
        if (last!=s.stage) { leave(s); last=s.stage; }
        if (s.stage==Waiting) {
            // Look a boat's length beyond the quarter. Allow for the wind
            // and correct half the observed error on each return.
            float z=s.boat().centre.z-.33f*wind+error;
            Point dir=aim(z);
            bool prediction=s.covers(hand,dir);
            assert(s.shoot(hand,dir));
            ++tries;
            leave(s);
            while (s.stage==Flying) s.tick(false);
            assert(prediction==(s.stage==Caught));
            error*=-.45f;
        }
        bool up=fmodf(s.time+step,swell)<swell*.5f;
        bool action=skill==0?up:skill==1?fmodf(s.time+swell-.65f,swell)<2.52f:!up;
        float before=s.work;
        s.tick(action);
        if (s.work>before) ++heaves;
        smoke|=s.smoke>0;
    }
    printf("wind %3.0f hand %d shots %d heaves %d %.1f s\n",wind,skill,tries,heaves,s.time-began);
    assert(s.stage==Ashore && s.time-began<240 && s.brought==1);
    if (!skill) assert(heaves==3 && !smoke);
    if (skill==2) assert(heaves>3 && smoke && tries>1);
    leave(s);
}
int main() {
    for (int w=-20;w<=20;w+=10)
        for (int i=0;i<3;++i) crossing(i,float(w));
    Sim s;
    assert(!s.covers(hand,aim(-7,0)) && !s.covers(hand,aim(15)));
    float low=0, high=-10;
    for (int i=0;i<168;++i) {
        float h=s.boat().centre.y;
        low=h<low?h:low; high=h>high?h:high;
        s.tick(false);
    }
    assert(high-low>1.99f);
    s.stage=Haul;
    for (int i=0;i<600;++i) s.tick(false);
    assert(s.work==0 && s.brought==0);
    s.leave(); s.wind=0; s.drill=true;
    for (int i=0;i<3;++i) {
        float old=s.best;
        Point dir=aim(-8,.36f);
        for (int j=0;j<300 && !s.covers(hand,dir);++j) s.tick(false);
        assert(s.shoot(hand,dir));
        for (int j=0;j<400 && s.stage!=Waiting;++j) s.tick(false);
        assert(s.best>50 && s.best>=old && s.stage==Waiting);
        leave(s);
    }
}
