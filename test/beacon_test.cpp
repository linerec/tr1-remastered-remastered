// Pure 30 Hz movement with the real Plan layout. ride.cpp in the tower job uses the fitted file.
#include "../src/beacon.h"
#include <cassert>
#include <cstdio>

using namespace trmod::beacon;
int main() {
    Plan p{};
    p.z=-2.83f; p.w=1.06f; p.d=1.05f;
    p.level[0]=.04f; p.level[1]=88; p.level[2]=95; p.level[3]=101.5f;
    p.start=7.15f; p.end=10.99f; p.track=12.7f; p.depth=.61f; p.half=1.28f;
    Ride r;
    r.y=p.level[0];
    P passenger{0,r.y,p.z};
    for (int i:{1,2,3,0,3,2,1,0}) {
        r.goal=i;
        int ticks=0;
        float old=r.y;
        while (r.y!=p.level[i]) {
            Ride s=r;
            s.tick(p,1,0);
            assert(r.carry(p,s,passenger) && passenger.y==s.y);
            assert(std::fabs(r.y-s.y)<=.16668f);
            assert(++ticks<620);
            r=s;
        }
        assert(std::fabs(ticks/6.f-std::fabs(old-r.y))<.168f);
    }
    r={};
    P edge{0,88,10.89f},inner{0,88,7.1f},sill{0,88,11.03f},car{0,88,p.track};
    r.running=true;
    for (int i=0;i<39600;++i) {
        Ride s=r;
        s.tick(p,1,i<30?.1f:0);
        assert(r.carry(p,s,edge));
        assert(!r.carry(p,s,inner) && !r.carry(p,s,sill));
        assert(r.carry(p,s,car) && s.basket(p,car));
        r=s;
    }
    float drift=std::hypot(edge.x,edge.z-10.89f);
    assert(drift<.03f && fabsf(r.door)>.01f);
    assert(forecast(0)==Violet && forecast(364)==Amber);
    for (int i=0;i<365;++i) assert(forecast(i)<Auto);
    printf("8 lift legs, 365 forecasts, floor drift %.5f m, cradle 39600 ticks\n",drift);
}
