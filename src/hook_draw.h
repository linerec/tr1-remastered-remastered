#pragma once
#include "hook_core.h"
namespace trmod { namespace hook {
struct Strand { V a,b; float sag; };
struct Picture {
    Strand lines[36]{};
    int count=0,room=-1;
    V palm{},aim{},head{},way{},mark{},sun{-.45f,-.75f,-.48f};
    bool weapon=false,hook=false,open=false,aiming=false,locked=false;
    float light=1,spin=0;
    void line(V a,V b,float slack=0) {
        if (count<36 && len(a-b)>.5f) lines[count++]={a,b,slack};
    }
};
void picture(const Picture& p);
int pictureRoom();
void draw(void* (*load)(const char*),const float* rows,const float* proj,float night,const float* light=nullptr);
} }
