// cl /std:c++17 /EHsc test/city_beach_test.cpp src/city_beach.cpp
#include "../src/city_beach.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>
using namespace trmod::beach;
int main() {
    Plan p{};
    for (int date : {16,90,130,167,203,212,220,221,222,235,245,267,339}) {
        p.make(date);
        Day d{date,13,25,0,.25f,true};
        int peak=capacity(d);
        printf("%d pitches %d beds %d capacity %d\n",date,p.n,p.people,peak);
        for (int i=0;i<p.n+24;i++) {
            Group g=i<p.n ? p.group[i] : excursion(p,i-p.n,date);
            assert(g.purpose && g.way.n<=18);
            if(i<p.n) for (int j=0;j<i;j++) assert(distance(g.pitch,p.group[j].pitch)>1.82f);
            for (auto path:{&g.way,&g.dip,&g.ice,&g.loo}) {
                if (i>=p.n && path!=&g.way) continue;
                for (float m=0;m<=path->length;m+=.28f) {
                    float yaw;
                    UV a=path->walk(m,yaw);
                    if (a.u<wall(a.v)-.55f) continue;
                    if (clearance(a)<=.42f) {
                        printf("groyne at %.2f %.2f, visitor %d\n",a.u,a.v,i);
                        return 1;
                    }
                    for (int j=0;j<p.n;j++) if (j!=i && distance(a,p.group[j].pitch)<.83f) {
                        printf("visitor %d at %.2f %.2f near %d %.2f %.2f\n",i,a.u,a.v,j,p.group[j].pitch.u,p.group[j].pitch.v);
                        return 2;
                    }
                }
            }
            for (int m=0;m<g.count;++m) {
                d.hour=23;
                assert(visit(g,m,d,peak).phase==Away);
            }
        }
        d.rain=.6f; assert(capacity(d)==0);
        d.rain=0; d.wind=.9f; assert(capacity(d)==0);
        if (date==130) assert(peak==60);
        if (date==220) assert(peak==220);
        if (date==16) assert(!peak);
    }
    puts("OK");
}
