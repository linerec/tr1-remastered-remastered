#include "../src/grip.h"
#include <cstdio>
#include <limits>
using namespace trmod::grip;
int main() {
    int fails=0;
    if(read()!=0 || !handMesh(8436) || !handMesh(11016) ||
       handMesh(10560) || handMesh(-1))++fails;
    const float reject[]={-1.f,1.1f,std::numeric_limits<float>::quiet_NaN(),
                           std::numeric_limits<float>::infinity()};
    for(float v:reject){
        set(1.f);
        set(v);
        if(read()!=0)++fails;
    }
    Curl last{};
    for(int i=0;i<=100;++i){
        const float t=i*.01f;
        set(t);
        const Curl c=curl(read());
        if(read()!=t || c.index<last.index || c.little<last.little ||
           c.thumb<last.thumb || c.little<c.index || c.thumb>3.f)++fails;
        if(i==50 && !(c.little>.6f && c.thumb<1.f))++fails;
        last=c;
    }
    if(last.index!=.70f || last.little!=.83f || last.thumb!=3.f)++fails;
    set(0);
    auto rest=curl(read());
    if(rest.index || rest.little || rest.thumb)++fails;
    std::printf("%s (%d failed)\n",fails?"FAIL":"ALL PASS",fails);
    return fails;
}
