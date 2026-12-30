// Retain the frontmost material of each module before the renderer sheds VERT and INDX.
// The local grid is in module space, as in the cell vertex shader.
#pragma once
#include "city_data.h"
#include <algorithm>
#include <cmath>
namespace trmod::city::grain {
constexpr int pixels = 96, across = 256; // JOY grid
struct Texel { float z = -1e5f; uint16_t slot = 0; };
struct Link { uint32_t index; int next; };
struct Map {
    unsigned generation = 0;
    int first[across*across] = {};
    std::vector<Link> links;
    std::vector<Texel> tiles;
};
inline Map map;
inline int block(float x) { return (std::max)(0,(std::min)(across-1,int(x/4096))); }
#include "city_climb_detail.inl" // JOY climb
inline void load(const File& file) {
    auto& out = map;
    fittings.clear(); // JOY climb
    ++out.generation;
    std::fill_n(out.first,across*across,-1);
    out.links.clear();
    out.tiles.clear();
    size_t nf, nm, nv, ni, ns;
    const auto* fr = file.get<Facade>("FACD",nf);
    const auto* meshes = file.get<Mesh>("MESH",nm);
    const auto* v = file.get<Vertex>("VERT",nv);
    const auto* ix = file.get<uint32_t>("INDX",ni);
    const auto* sz = file.get<float>("MODS",ns);
    const size_t count = file.first_prop;
    if (!nv || !ni || !nf || count > 255 || nm < count || ns < count*2) return;
    out.tiles.resize(count*pixels*pixels);
    for (size_t i = 0; i < count; ++i) {
        const Mesh& m = meshes[i];
        if (size_t(m.first[0])+m.count[0] > ni || sz[i*2] <= 0 || sz[i*2+1] <= 0) continue;
        const float sx = pixels*m.scale/sz[i*2], sy = pixels*m.scale/sz[i*2+1];
        for (unsigned j = 0; j+2 < m.count[0]; j += 3) {
            const auto* tri = ix+m.first[0]+j;
            float x[3], y[3], z[3];
            uint16_t mat = 0;
            for (unsigned k = 0; k < 3; ++k) {
                const size_t index = size_t(m.base)+tri[k];
                if (index >= nv) return;
                const Vertex& p = v[index];
                x[k] = p.p[0]*sx + pixels*.5f;
                y[k] = p.p[1]*sy;
                z[k] = p.p[2]*m.scale;
                mat = p.mat;
            }
            const float a = x[1]-x[0], b = y[1]-y[0], c = x[2]-x[0], d = y[2]-y[0];
            const float det = a*d-b*c;
            if (std::fabs(det) < .00001f) continue;
            const int x1 = (std::max)(0,int((std::min)({x[0],x[1],x[2]})));
            const int y1 = (std::max)(0,int((std::min)({y[0],y[1],y[2]})));
            const int x2 = (std::min)(pixels-1,int((std::max)({x[0],x[1],x[2]})));
            const int y2 = (std::min)(pixels-1,int((std::max)({y[0],y[1],y[2]})));
            for (int row = y1; row <= y2; ++row) for (int col = x1; col <= x2; ++col) {
                const float u = col+.5f-x[0], w = row+.5f-y[0];
                const float r = (u*d-w*c)/det, s = (a*w-b*u)/det;
                if (r < -.0001f || s < -.0001f || r+s > 1.0001f) continue;
                const float depth = z[0]+r*(z[1]-z[0])+s*(z[2]-z[0]);
                auto& dst = out.tiles[(i*pixels+row)*pixels+col];
                if (depth >= dst.z) dst = {depth,mat};
            }
        }
    }
    for (uint32_t i = 0; i < nf; ++i) {
        const auto& f = fr[i];
        const float len = f.cols*f.cell[0], x = f.o[0]+len*f.along[0], z = f.o[2]+len*f.along[1];
        for (int j = block((std::min)(f.o[2],z)-140); j <= block((std::max)(f.o[2],z)+140); ++j)
            for (int k = block((std::min)(f.o[0],x)-140); k <= block((std::max)(f.o[0],x)+140); ++k) {
                int& head = out.first[j*across+k];
                out.links.push_back({i,head});
                head = int(out.links.size())-1;
            }
    }
    details(file,fr,nf,meshes,v,ix); // JOY climb
}
}
