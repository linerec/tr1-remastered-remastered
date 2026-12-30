// The six old things, from the jar to the stone. Distances in level units.
#include "museum.h"

namespace trmod { namespace museum {
namespace {
using kit::Mesh;
using kit::Paint;
using kit::move;
using kit::scale;
using kit::rx;
using kit::ry;
using kit::rz;
using kit::unit;
using kit::cross;
using kit::lerp;
using std::sin;
using std::cos;
using std::abs;
using std::vector;
constexpr float pi = 3.14159265f, tau = 2 * pi;
const Paint gold{0xffce73,.26f,.86f}, bronze{0xc38339,.39f,.77f,CAST},
    soot{0x221815,.85f,0,kit::PLAIN,.42f}, iron{0x746c61,.46f,.81f,CAST},
    silk{0xfff8e6,.86f,0,kit::CLOTH}, ink{0xf8ecd0,.67f,0,kit::PRINT};

int detail(int l, int a, int b, int c) { return !l ? a : l == 1 ? b : c; }
float sat(float x) { return std::clamp(x,0.f,1.f); }
float sq(float f) { return f*f; }
float ease(float x) { x = sat(x); return x*x*(3-2*x); }
float bell(float x) { return std::exp(-x*x); }
float grain(int i) {
    uint32_t u = uint32_t(i)*747796405u+2891336453u;
    u = ((u >> ((u >> 28)+4)) ^ u)*277803737u;
    return float((u ^ (u >> 22)) & 65535)/65535;
}
uint32_t mix(uint32_t a, uint32_t b, float t) {
    uint32_t c = 0;
    t = sat(t);
    for (int k : {0,8,16}) c |= uint32_t((1-t)*float((a>>k)&255)+t*float((b>>k)&255)+.5f)<<k;
    return c;
}
Paint shade(Paint a, float o) { a.open *= o; return a; }
V3 polar(float a, float r, float y) { return {sin(a)*r,y,cos(a)*r}; }

// A patch sampled along two curves. Keep the slope through a seam.
template<class Shape, class Colour>
void patch(Mesh& m, int w, int h, Shape at, Colour colour, bool wrap = true) {
    const uint32_t start = uint32_t(m.v.size()), stride = uint32_t(w+1);
    for (int j=0; j<=h; ++j) for (int i=0; i<=w; ++i) {
        const float u = float(i)/w, v = float(j)/h, du = .25f/w, dv = .25f/h;
        const V3 p = at(u,v);
        const V3 a = at(wrap ? u+du : sat(u+du),v)-at(wrap ? u-du : sat(u-du),v);
        const V3 b = at(u,sat(v+dv))-at(u,sat(v-dv));
        const V3 normal=unit(cross(a,b));
        Paint paint=colour(u,v,p);
        if (paint.kind==kit::PRINT) {
            // Baked overhead window, including the cavities left by the gouge.
            const float bent=kit::dot(normal,at(u+du,v)+at(u-du,v)+at(u,sat(v+dv))+at(u,sat(v-dv))-p*4);
            paint.open*=std::clamp(.74f+.34f*normal.y-.23f*normal.x-.27f*bent,.16f,1.f);
        }
        m.with(paint).vertex(p,normal,u,1-v);
        if (i && j) {
            const uint32_t k = start+uint32_t(j-1)*stride+uint32_t(i-1);
            m.face(k,k+1,k+1+stride,k+stride);
        }
    }
}
template<class Shape>
void skin(Mesh& m, int w, int h, Shape at, Paint c, bool wrap=true) {
    patch(m,w,h,at,[&](float,float,V3){return c;},wrap);
}
void bead(Mesh& m, Paint c, V3 p, V3 r, int n=10, int rows=5) {
    skin(m,n,rows,[&](float u,float v){
        const float a = pi*(v-.5f);
        return p+V3{sin(tau*u)*cos(a)*r.x,sin(a)*r.y,cos(tau*u)*cos(a)*r.z};
    },c);
}
void strip(Mesh& m, Paint c, const vector<V3>& path, float radius, int sides=6) {
    m.with(c).tube(path,radius,sides);
}
void ring(Mesh& m, Paint c, float y, float r, float wire, int n, int sides=5) {
    skin(m,n,sides,[&](float u,float v){return polar(u*tau,r+wire*cos(v*tau),y+wire*sin(v*tau));},c);
}
void block(Mesh& m, Paint c, V3 a, V3 b, float r=0) {
    if (r>0) m.with(c).round(a,b,r,1);
    else m.with(c).box(a,b);
}
// A small memory per object, reset when the gallery clock starts over.
struct Visit {
    float last = -1;
    int visit = -1;
    bool start(const Look& l) {
        const bool fresh = last < 0 || l.time < last || visit != l.visits;
        last = l.time; visit = l.visits;
        return fresh;
    }
};
#include "museum_b_bow.inl"
#include "museum_b_freight.inl"
#include "museum_b_jar.inl"
#include "museum_b_watch.inl"
#include "museum_b_tracks.inl"
#include "museum_b_stone.inl"
}
const Thing things_b[6] = {
    {"jar", 196,196,321, 3, jar_make,jar_pose,nullptr},
    {"crate", 574,400,350, 6, crate_make,crate_pose,freight},
    {"amber", 88,84,106, 5, amber_make,amber_pose,nullptr},
    {"cast", 434,206,35, 2, cast_make,cast_pose,labels},
    {"figurehead", 396,350,552, 3, bow_make,bow_pose,oak_grain},
    {"stone", 264,236,55, 2, stone_make,stone_pose,nullptr},
};
} }  // namespace trmod::museum
