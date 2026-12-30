// JOY leaves. City units throughout, y up. No per-leaf state.
#pragma once
#include <atomic>
#include <cstdio>
#include <iosfwd>
#include <vector>

namespace trmod::litter {
constexpr int width=512, places=12, events=24, tile=1024;
constexpr float pitch=54.25f; // eight cells a metre
struct Heap { float x,y,z,height; };
struct Kick {
    float x,z,age,life;
    float dx,dz,reach,radius;
    float lift,ring,amount,seed;
};
struct Frame {
    float ox,oz,many,pink;
    float old,flat,frost,time;
    Heap heap;
    Kick kicks[events];
    int count;
    bool upload;
};
struct Atlas {
    Heap heaps[places];
    std::vector<unsigned> cells, art;
    std::vector<float> ground;
    bool read(FILE* f);
};
struct Tracks {
    int x=0,z=0;
    float value[width][width]={};
    bool centre(float px,float pz);
    float at(float px,float pz) const;
    void press(float px,float pz,float radius,float amount);
};
struct Season { float many,old; bool pink; };
Season season(int day,float snow,float amount=-1);
void open(Atlas& a);
void close();
extern std::atomic<bool> active;
inline bool enabled=true,profile=false,buried=false;
bool begin(int day,float snow,float wet,float frost);
void frame(float x,float z,double seconds,float wind,float dx,float dz,Frame& out,float* upload);
void wheel(float x,float y,float z,float vx,float vz,float half);
void step(float x,float y,float z,float yaw,bool dog,bool run);
bool soft(float x,float y,float z);
void player(const float* p,float dx,float dz,float yaw,bool foot,bool air,bool slide,float wheels,
            bool (*sound)(const char*,const float*,float,float));
bool sweep(float x,float z,Heap& heap);
bool found(Heap& heap);
void command(std::istream& in,char* answer,int size);
}
