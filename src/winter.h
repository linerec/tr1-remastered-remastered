#pragma once
#include <cstdint>
namespace trmod {
namespace stride { struct State; }
namespace toys { bool frozen(float x,float y,float z); }
namespace winter {
constexpr int fair=2048, snow=4096, sled=8192, sheet=16384;
constexpr bool open(int day) { return day>=325 || day<=5; }
constexpr float rinkX=308.85f*1024, rinkZ=403.77f*1024, rinkY=231;
constexpr float plant[]={rinkX+5.5f*434,rinkY+370,rinkZ+5.65f*434};
bool ice(float x,float y,float z,int matter,bool exposed,bool wet);
struct Flake {
    float p[3],yaw;
    int kind,age;
};
struct View { Flake parts[64]; int count=0; };
View view();
void step(uint8_t* it);
bool strike(float ax,float ay,float az,float bx,float by,float bz);
void skate(float,float,float,const stride::State&);
} }
