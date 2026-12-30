// JOY swash. City coordinates in and out, depths in metres, flow in m/s.
#pragma once
#include <vector>
#include <cstdint>

namespace trmod::swash {
struct Grid;
struct Sea { float tide, storm, wind; };
struct Water {
    float depth=0, surface=0, vx=0, vz=0, foam=0, film=0, damp=0, bore=0;
    bool valid=false;
};
Water at(float x,float z);
constexpr int width=288, rows=832, pixels=width*rows;
constexpr int slotBytes=pixels*12;
constexpr int broad=720;                         // cells across all that the ebb lays bare (surf.h)
void start(Grid&& grid,void* mapped);
void stop();
void release(int slot);
// Returns the next completed upload slot or -1. mix goes from layer 0 to 1.
int frame(double now,Sea sea,bool visible,float& mix);
void push(float x,float z,float vx,float vz,float strength);
// The card works it out (surf.h): what it hands back, twelve bytes a cell (depth, surface, flow; foam, film, damp, bore), or nothing.
// west: where the grid's corner stood when they were made: it goes out with the tide.
void mirror(const void* cells, float west);
struct Kicked { float x,z,vx,vz,power; };
int kicked(Kicked* to,int most);                 // the pushes since last asked

constexpr float metre=434, low=-2560, cell=128, west=329*1024, dx=cell/metre, hz=90, dt=1.f/hz;
struct Field {
    std::vector<float> h,u,v,foam;
    explicit Field(int n);
};
struct Grid {
    // One halo row either side. Each row can have its own offshore end.
    int nx,nz,stride;
    std::vector<int> end;
    std::vector<float> bed,film,damp,bore,bottom;
    Field a,b;
    explicit Grid(int x=width,int z=rows);
    int index(int x,int z) const { return (z+1)*stride+4+x; }
    void fill(float level); // only basins connected to the open boundary
    void step(const Sea* sea=nullptr,bool sand=true);
    void stir(int x,int z,float vx,float vz,float strength);
    double seconds=0;
private:
    std::vector<float> flux;
    void inlet(const Sea& sea);
};
}
