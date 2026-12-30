// A boot finds the same patch on the way back. The heap takes one landing.
#include "../src/litter.h"
#include <cassert>
#include <cmath>
#include <sstream>
using namespace trmod::litter;

int main() {
    assert(season(265,0).many==0 && season(275,0).many>0);
    assert(season(297,0).many==1 && season(328,0).many==1);
    assert(season(350,0).old==1 && season(350,0).many<.6f);
    assert(season(31,0).many==0 && season(170,0).many==0);
    assert(season(120,0).pink && season(120,0).many==1 && season(150,0).pink);
    assert(!season(303,0).pink && season(303,.6f).many==0);
    static Tracks map;
    float x=170000,z=250000;
    map.centre(x,z);
    map.press(x,z,142,-.9f);
    float v=map.at(x,z);
    assert(v<-.8f);
    for (int d:{1,-1}) {
        map.centre(x+d*3000,z-d*4800);
        assert(map.at(x,z)==v);
    }
    map.centre(x+80000,z);
    assert(map.at(x,z)==0 && map.at(x+80000,z)==0);
    Atlas a={};
    assert(!a.read(nullptr));
    a.cells.assign(2048*2048+1024*1024,0xff);
    a.ground.assign(2*1025*1025,50);
    a.heaps[0]={x,50,z,330};
    a.heaps[1]={x+3000,50,z,320};
    open(a);
    assert(begin(304,0,0,0) && soft(x,50,z) && !soft(x,490,z));
    Frame f={};
    static float marks[width*width];
    frame(x,z,1,0,0,0,f,marks);
    assert(f.heap.height>300 && f.upload);
    const float p[]={x,50,z};
    player(p,0,0,0,true,true,false,-1,nullptr);
    player(p,0,0,0,true,false,false,-1,nullptr);
    assert(soft(x,50,z)); // stride may hear of the same landing a tick later
    for (int i=0;i<2;i++) player(p,0,0,0,true,false,false,-1,nullptr);
    assert(!soft(x,50,z));
    frame(x,z,1.25,0,0,0,f,marks);
    assert(f.count==1 && f.kicks[0].ring==1 && f.kicks[0].lift>600 && f.heap.x==x+3000);
    assert(marks[256*width+256]<-.8f);
    frame(x,z,3,0,0,0,f,marks);
    int taken=0,returned=0;
    for (float t:marks) { taken+=t<-.1f; returned+=t>.05f; }
    assert(!f.count && taken>80 && returned>80);
    Heap heap={};
    assert(sweep(x,z,heap) && heap.x==x && !found(heap));
    const float second[]={x+3000,50,z};
    player(second,0,0,0,true,true,false,-1,nullptr);
    player(second,0,0,0,true,false,false,-1,nullptr);
    assert(found(heap) && heap.x==second[0] && !found(heap));
    assert(begin(305,0,1,1));
    step(x,50,z,0,false,true);
    step(x,50,z,0,false,true);
    frame(x,z,3.1,0,0,0,f,marks);
    assert(f.count==1 && f.kicks[0].lift<120 && f.flat>.8f && f.frost==1);
    assert(begin(306,0,0,0));
    wheel(x,50,z,0,160,320);
    frame(x,z,3.2,0,0,0,f,marks);
    assert(f.count==4 && f.kicks[0].x<x && f.kicks[2].x>x);
    for (int i=0;i<50;i++) step(x+500+i*100,50,z,0,true,false);
    frame(x,z,3.25,0,0,0,f,marks);
    assert(f.count==events);
    assert(!begin(304,.6f,0,0) && buried);
    assert(begin(120,0,0,0) && !buried);
    step(x,50,z,0,false,true);
    frame(x,z,4,0,0,0,f,marks);
    assert(!f.count && !f.heap.height && f.pink);
    std::istringstream off("amount off");
    char s[256];
    command(off,s,sizeof s);
    assert(!begin(304,0,0,0));
    close();
}
