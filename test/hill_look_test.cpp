#include "../src/hill_look.h"
#include <cassert>
#include <chrono>
#include <memory>

using namespace trmod::hill_look;

static void header() {
    Header h = {};
    memcpy(h.magic,"KMSLOOK2",8);
    h.width=side; h.size=pixels; h.trees=1; h.vertices=36; h.cards=51; h.foam=3;
    h.tile=1024; h.tiles=grounds; h.plant=512; h.plants=plants;
    for (auto& c:h.count) c=3;
    constexpr size_t bytes=120+side*side*20+32+36*36+size_t(51)*pixels*pixels*4+3*24+size_t(4)*1024*1024*grounds+size_t(4)*512*512*plants;
    assert(h.valid(bytes));
    assert(!h.valid(bytes+1) && !h.valid(bytes-1));
    h.magic[7]='1'; assert(!h.valid(bytes)); h.magic[7]='2';
    h.tiles=6; assert(!h.valid(bytes)); h.tiles=grounds;
    h.count[3]=6; assert(!h.valid(bytes)); h.count[3]=3;
    h.layer[3]=256; assert(!h.valid(bytes)); h.layer[3]=0;
    h.trees=~0u; assert(!h.valid(bytes));
}

static bool complete(const Ground& g) {
    // Every tile has integral width, down to one survey cell.
    std::vector<unsigned char> seen(1024*1024);
    for (int i=0;i<g.count;++i) {
        auto t=g.tiles[i];
        int x=int(t.x), z=int(t.z), w=int(16*t.step);
        if (w<1 || w>64 || (w&(w-1)) || x%w || z%w ||
            x<0 || z<0 || x+w>1024 || z+w>1024) return false;
        for (int a=x;a<x+w;++a)
            for (int b=z;b<z+w;++b)
                if (seen[a*1024+b]++) return false;
    }
    for (auto n:seen) if (n!=1) return false;
    return true;
}

static void woods() {
    // The canopy follows the game grid (z is contiguous), including
    // half-crowns at either edge. Trees in the wider country stay out.
    const float z=524288.f;
    const std::vector<Tree> oaks={
        {1024,200,z+2048,4340,1,0,0,.1f},
        {1024,200,z+2048,2604,0,1,2,.9f},
        {524288,0,1048576,4340,1,0,1,0},
        {-5000,0,z+2048,4340,1,0,1,0}};
    constexpr int n=side*side;
    std::vector<float> h(n,200.f);
    add_canopy(h,oaks);
    assert(h.size()==2*n && h[2*side+4]==200);
    assert(h[n+2*side+4]==4323.f && h[n+4*side+2]==200.f);
    assert(h[n+2*side+5]>200.f && h.back()==4123.f);
    const float eye[]={0,0,0}, axes[][4]={{1,0,0,0},{0,1,0,0},{0,0,1,0}};
    const float at[]={0,0,0,5000};
    const Grove w=bounds(oaks.data(),2);
    assert(w.r>=.849f*4340 && w.casts(eye,at,axes));
    assert(!w.visible(eye,axes,1,1,1.415f,1.415f)); // behind the eye, casts into view
    const float above[]={1024,4000,z+20000};
    assert(w.visible(above,axes,1,1,1.415f,1.415f));
    const float away[]={50000,4000,z+20000};
    assert(!w.visible(away,axes,1,1,1.415f,1.415f) && !w.casts(away,at,axes));
}

int main() {
    woods();
    header();
    auto g=std::make_unique<Ground>();
    for (unsigned held:{0u,255u}) {
        std::vector<unsigned> field(side*side,held<<24);
        g->prepare(field.data());
        for (float x:{-300000.f,0.f,511.5f,168204.25f,524288.f})
            for (float z:{524288.f,720000.f,1048576.f}) {
                g->select(x,z);
                assert(g->count<maxTiles && complete(*g));
                --g->count;
                assert(!complete(*g));
                ++g->count;
                g->tiles[0]=g->tiles[1];
                assert(!complete(*g));
            }
    }
    // A protected point at the far corner of a 32-cell tile can be
    // sqrt(2)*32 cells from its opposite corner. Delay the next morph
    // across that full diagonal. In the map, 64 cells span 255 levels.
    for (unsigned clearance:{15u,16u,197u,247u,248u}) {
        std::vector<unsigned> cover(side*side,clearance<<24);
        g->prepare(cover.data());
        g->select(-500000,-500000);
        const float expected=clearance<16 ? 1.f : clearance<248 ? 2.f : 4.f;
        for (int i=0;i<g->count;i++) assert(g->tiles[i].step==expected);
    }
    // The closest ring is always full pitch for 74/16 half blocks.
    g->select(262*1024,760*1024);
    for (int i=0;i<g->count;++i) {
        const auto& t=g->tiles[i];
        if (524>=t.x && 524<t.x+t.step*16 && 496>=t.z && 496<t.z+t.step*16)
            assert(t.step==1.f/16);
    }
    printf("hill.look sizes, planted bad rows, missing and duplicate patches detected\n");
}
