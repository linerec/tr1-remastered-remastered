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
