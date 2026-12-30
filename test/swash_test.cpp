#include "../src/swash.h"
#include <cassert>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstdio>
using namespace trmod::swash;

double mass(const Grid& g) {
    double m=0;
    for (float h:g.a.h) m+=h;
    return m*dx*dx;
}
void lake() {
    Grid g(81,64);
    for (int z=0;z<g.nz;z++) for (int x=0;x<g.nx;x++) {
        int k=g.index(x,z);
        g.bed[k]=.42f*sinf(.33f*z+.11f*x)-.23f*cosf(.29f*x);
        g.a.h[k]=std::max(0.f,.124f-g.bed[k]);
    }
    auto h=g.a.h;
    for (int i=0;i<1200;i++) g.step(nullptr,false);
    float err=0;
    for (size_t k=0;k<h.size();k++) err=std::max(err,fabsf(g.a.h[k]-h[k]));
    printf("lake max %.7g mm\n",err*1000);
    assert(err<.0001f);
}
void dam() {
    Grid g(256,8);
    for (int z=0;z<g.nz;z++) for (int x=0;x<128;x++) g.a.h[g.index(x,z)]=1;
    double start=mass(g);
    for (int i=0;i<int(4*hz);i++) g.step(nullptr,false);
    float error=0;
    for (int i=0;i<256;i++) {
        float s=std::clamp((2-(i-127.5f)*dx/(4*sqrtf(9.81f)))/3,0.f,1.f);
        error+=fabsf(g.a.h[g.index(i,4)]-s*s);
    }
    printf("Ritter mean absolute %.3f mm, mass %.7f -> %.7f m3\n",1000*error/256,start,mass(g));
    assert(error/256<.02 && fabs(mass(g)/start-1)<.00001);
}
void beach(Grid& g) {
    for (int z=0;z<g.nz;z++) {
        int last=g.end[z]=g.nx>=240 ? 204+z/11 : g.nx;
        for (int x=0;x<g.nx;x++) {
            float d=(last-x)*dx;
            g.bed[g.index(x,z)]=x>=last || (z%25==7 && x+32<last) ? 10.f :
                .023f*d+.08f*sinf(.4f*d+.7f*z)-.19f-.9f*std::max(0.f,1-d/14);
        }
    }
    g.fill(.11f);
}
void channel() {
    Grid g(40,13);
    for (int j=0;j<g.nz;j++) g.bed[g.index(21,j)]=10;
    g.fill(.34f);
    int pool=g.index(12,6),gap=g.index(21,6);
    assert(g.a.h[pool]==0);
    double before=mass(g);
    g.stir(12,6,2,0,1);
    for (int i=0;i<90;i++) g.step(nullptr,false);
    assert(!g.a.h[pool] && fabs(mass(g)-before)<.00001);
    g.bed[gap]=0;
    for (int i=0;i<900;i++) g.step(nullptr,false);
    assert(g.a.h[pool]>.01f && g.film[pool]>0);
    assert(fabs(mass(g)-before)<.0001);
}
void storm() {
    Grid g(104,23);
    beach(g);
    int front=0;
    for (int z=0;z<4;z++) for (int x=0;x<g.nx;x++) {
        int k=g.index(x,z);
        g.bed[k]=-3.9f; g.a.h[k]=4.01f;
    }
    for (int i=0;i<int(600*hz);i++) {
        Sea sea{.08f+.07f*sinf(.0008f*i), i%7200<3600 ? 1.f : 0.f,.75f};
        if (i%123==0) g.stir(76,10,2,-1,.7f);
        g.step(&sea);
        for (int z=0;z<g.nz;z++) for (int x=0;x<g.nx;x++) {
            int k=g.index(x,z);
            if (!(g.a.h[k]>=0 && g.a.h[k]<10)) { printf("bad %d,%d step %d h%g u%g\n",x,z,i,g.a.h[k],g.a.u[k]); fflush(stdout); }
            assert(g.a.h[k]>=0 && g.a.h[k]<10 && fabsf(g.a.u[k])<=6.01f && fabsf(g.a.v[k])<=6.01f);
            assert(g.a.foam[k]>=0 && g.a.foam[k]<=1 && g.film[k]>=0 && g.film[k]<=1 && g.damp[k]>=0 && g.damp[k]<=1);
            auto& old=g.b.h;
            if (old[k]<=.005f && g.a.h[k]>.005f) {
                assert(old[k-1]>0 || old[k+1]>0 || old[k-g.stride]>0 || old[k+g.stride]>0);
                front++;
            }
            if (g.bed[k]>8) assert(!g.a.h[k]);
        }
    }
    printf("600 s storm/calm, %d wettings\n",front);
    assert(front>500);
}
int main() {
    lake(); dam(); channel(); storm();
    Grid g;
    beach(g);
    Sea sea{.11f,.4f,.4f};
    auto start=std::chrono::steady_clock::now();
    for (int i=0;i<int(3*hz);i++) g.step(&sea);
    printf("%dx%d, %.4f s per simulated second\n",width,rows,
        std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()/3);
}
