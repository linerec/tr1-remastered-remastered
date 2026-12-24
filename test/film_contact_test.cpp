#include "../src/film_contact.h"
#include <cstdio>
using namespace trmod;
int main() {
    using namespace filmcontact;
    Joint j[15]{};
    j[7].p={0,-490,0}; j[14].p={0,-690,0};
    j[8].p={62,-632,0}; j[9].p={116,-615,73}; j[10].p={30,-603,30};
    j[11].p={-62,-632,0}; j[12].p={-110,-689,38}; j[13].p={-26,-734,8};
    const auto check = [](bool ok,const char* name) { std::printf("[%s] %s\n",ok?"PASS":"FAIL",name); return !ok; };
    int failed=0;
    failed+=check(fingerLoad(500,1000,true,1030)==0 && fingerLoad(940,1000,true,1030)>.8f,"close before lift");
    failed+=check(fingerLoad(1000,1000,true,1030)==1 && fingerLoad(0,0,true,1030)==1,"hold through cut");
    failed+=check(fingerLoad(1900,1000,false,1030)==1 && fingerLoad(2250,1000,false,1030)==0,"release after return");
    const float len=norm(j[10].p-j[9].p);
    failed+=check(filmcontact::clear(j)>10 && norm(j[10].p-j[9].p)>0,"both arms corrected");
    failed+=check(std::fabs(norm(j[10].p-j[9].p)-len)<.01f,"bone length");
    failed+=check(norm(j[13].p-(j[14].p+kMiddle))>57,"hand out of skull");
    j[14].r={{1,0,0},{0,0,1},{0,-1,0}}; j[14].p={0,-64,-250};
    Book b;
    b.follow(j[14],0); const V first=b.p;
    b.follow(j[14],0);
    failed+=check(norm(first-b.p)<.001f && first.y<-108 && first.y>-143,"book resting, identical render at same time");
    j[14].p.y+=16;
    b.follow(j[14],1.f/30);
    failed+=check(b.p.y>first.y && b.p.y<first.y+16,"gravity after support drops");
    for (int i=2;i<=100;++i) b.follow(j[14],i/30.f);
    failed+=check(std::fabs(b.p.y-first.y-16)<.1f,"book comes to rest");
    j[14].p.y-=16;
    b.follow(j[14],0);
    failed+=check(norm(b.p-first)<.01f,"seek clears inertia");
    // Passing either side of the centre of a chest guard must not flip
    // the wrist through the torso. Use adjacent samples in chest space.
    V prev{};
    float jump=0;
    for(int i=-10;i<=10;++i) {
        j[8].p={62,-632,0};
        j[9].p={93,-579,44};
        j[10].p={26+i*.1f,-592,34};
        filmcontact::clear(j);
        if(i>-10) jump=std::max(jump,norm(j[10].p-prev));
        prev=j[10].p;
    }
    failed+=check(jump<3.f,"wrist stays on the same side through a deep contact");
    Rest seat;
    j[8].p={55,-75,-190}; j[9].p={131,-17,-195}; j[10].p={171,74,-212};
    j[11].p={-60,-61,-194}; j[12].p={-120,-37,-120}; j[13].p={-161,-41,-30};
    seat.settle(j,0,0);
    failed+=check(j[12].p.y>-37 && j[12].p.y<-16 && j[10].p.y>0 && j[10].p.x>152,"elbow on support and free hand over edge");
    std::puts(failed?"RESULT: FAIL":"RESULT: ALL PASS");
    return failed ? 1 : 0;
}
