// Beacon Hill. All positions, heights and trunk radii in city units.
#pragma once
#include "hill.h"
#include <vector>
#include <cstdio>

namespace trmod::hill_look {
constexpr int side=1025, models=12, pixels=512, grounds=8, plants=33;
// The slopes of a tile's relief, one texel to the next, round its edges: R and G about 128.
std::vector<unsigned> slopes(const std::vector<unsigned>& tiles,int size,int count);
struct Header {
    char magic[8];
    unsigned width, size, trees, vertices, cards, foam, tile, tiles, plant, plants, layer[6], count[models];
    bool valid(size_t bytes) const;
};
struct Tree {
    float x,y,z,height,cs,sn,model,seed;
};
// In town coordinates, y up. Bounds include the whole rotating canopy,
// even viewed from directly above it. The shadow camera is independent.
struct Grove {
    float x,y,z,r;
    bool visible(const float* eye,const float rows[][4],float px,float py,float rx,float ry) const {
        const float a=x-eye[0], b=eye[1]-y, c=z-eye[2];
        const auto dot=[&](int i){return a*rows[i][0]+b*rows[i][1]+c*rows[i][2];};
        const float depth=-dot(2);
        return depth>=-r && std::abs(dot(0))*px<=depth+r*rx && std::abs(dot(1))*py<=depth+r*ry;
    }
    bool casts(const float* eye,const float* at,const float axes[][4]) const {
        const float a=x-eye[0]-at[0], b=y-eye[1]-at[1], c=z-eye[2]-at[2];
        const auto dot=[&](int i){return a*axes[i][0]+b*axes[i][1]+c*axes[i][2];};
        return std::abs(dot(0))<=at[3]+r && std::abs(dot(1))<=at[3]+r;
    }
};
Grove bounds(const Tree* trees,unsigned count);
void add_canopy(std::vector<float>& heights,const std::vector<Tree>& trees);
struct Vertex { float p[3], n[3], uv[2], leaf; };
struct Crest { float p[3], flow[3]; };
struct Data {
    Header head = {};
    std::vector<float> heights;
    std::vector<unsigned> cover, pictures, ground, sprigs;      // ground: the tiles (alpha is their relief); sprigs: plants off their ground
    std::vector<Tree> trees;
    std::vector<Vertex> vertices;
    std::vector<Crest> foam;
    bool read(FILE* file, const Hill& hill);
};

// A patch of 16 x 16 squares. At the switch all odd samples have reached
// even neighbours, and the next larger pitch is still at full resolution.
struct Tile { float x,z,step; };
constexpr int maxTiles=8192;
struct Ground {
    unsigned char clear32[32][32], clear64[16][16];
    Tile tiles[maxTiles];
    int count=0;
    void prepare(const unsigned* cover);
    void select(float x, float z);
private:
    void visit(int x,int z,int width,float u,float v);
};
}
