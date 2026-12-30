// JOY climb. Extra street-facing surfaces that have no module texel.
// Bake them while the renderer still owns the high-detail index buffer.
// Coordinates are along and above a facade, in level units.
struct Relief {
    float left, right, low, high, depth;
    int source; // THNG, or -(chunk triangle + 1)
};
inline std::vector<std::vector<Relief>> fittings;
// Wider than the material lookup. A lip or a sign can straddle a block
// boundary. Keep the original lookup (and its grip choices) unchanged.
inline int reliefFirst[across*across]; // JOY grid
inline std::vector<Link> reliefLinks;

inline void details(const File& file,const Facade* faces,size_t nf,const Mesh* meshes,
                    const Vertex* v,const uint32_t* ix) {
    fittings.clear();
    fittings.resize(nf);
    std::fill_n(reliefFirst,across*across,-1);
    reliefLinks.clear();
    for (uint32_t i=0;i<nf;++i) {
        const auto& f=faces[i];
        const float w=f.cols*f.cell[0], x=f.o[0]+w*f.along[0], z=f.o[2]+w*f.along[1];
        for (int j=block((std::min)(f.o[2],z)-760);j<=block((std::max)(f.o[2],z)+760);++j)
            for (int k=block((std::min)(f.o[0],x)-760);k<=block((std::max)(f.o[0],x)+760);++k) {
                int& head=reliefFirst[j*across+k];
                reliefLinks.push_back({i,head});
                head=int(reliefLinks.size())-1;
            }
    }
    struct P { float x,y,z; };
    // Small faces are assigned by their centre. Ignore paving, the roof
    // and unrelated walls crossing the street in front of this house.
    const auto keep = [&](const P* pts,int count,P centre,int source) {
        int link = reliefFirst[block(centre.z)*across+block(centre.x)];
        while (link>=0) {
            const auto l=reliefLinks[link];
            link=l.next;
            const Facade& f=faces[l.index];
            const float w=f.cols*f.cell[0], h=f.rows*f.cell[1];
            if (centre.y<f.o[1]-550 || centre.y>f.o[1]+h+550) continue;
            const float a=f.along[0], b=f.along[1];
            const float x=centre.x-f.o[0], z=centre.z-f.o[2];
            if (b*x-a*z < -60 || b*x-a*z>520 || a*x+b*z < -550 || a*x+b*z>w+550) continue;
            Relief r{1e9f,-1e9f,1e9f,-1e9f,-1e9f,source};
            float back=1e9f;
            for (int k=0;k<count;++k) {
                const float dx=pts[k].x-f.o[0], dz=pts[k].z-f.o[2];
                const float u=a*dx+b*dz, y=pts[k].y-f.o[1], d=b*dx-a*dz;
                r.left=(std::min)(r.left,u); r.right=(std::max)(r.right,u);
                r.low=(std::min)(r.low,y); r.high=(std::max)(r.high,y);
                r.depth=(std::max)(r.depth,d); back=(std::min)(back,d);
            }
            if (r.high<0 || r.low>h || r.right<0 || r.left>w || r.depth<8 || r.depth>600 ||
                back < -80 || (source<0 && r.depth-back>80) || r.high-r.low<2 || r.right-r.left<2) continue;
            auto& list=fittings[l.index];
            if (!list.empty() && source<0) {
                auto& last=list.back();
                if (std::fabs(last.left-r.left)<2 && std::fabs(last.right-r.right)<2 &&
                    std::fabs(last.low-r.low)<2 && std::fabs(last.high-r.high)<2) {
                    if (r.depth>last.depth) last=r;
                    continue;
                }
            }
            list.push_back(r);
        }
    };
    const unsigned side=file.size/file.chunk;
    size_t nc,nt;
    const auto* chunks=file.get<Chunk>("CHNK",nc);
    const auto* things=file.get<Thing>("THNG",nt);
    for (unsigned i=0;i<nc;++i) {
        const Mesh& m=meshes[chunks[i].mesh];
        const float x=(i/side+.5f)*file.chunk*1024, z=(i%side+.5f)*file.chunk*1024;
        for (unsigned j=m.first[0];j+2<m.first[0]+m.count[0];j+=3) {
            P p[3];
            if (std::abs(int(v[m.base+ix[j]].n[1]))>118) continue;
            for (int k=0;k<3;++k) {
                const auto& q=v[m.base+ix[j+k]].p;
                p[k]={x+2*q[0],float(file.middle)+2*q[1],z+2*q[2]};
            }
            keep(p,3,{(p[0].x+p[1].x+p[2].x)/3,(p[0].y+p[1].y+p[2].y)/3,
                      (p[0].z+p[1].z+p[2].z)/3},-int(j+1));
        }
    }
    // Use only referenced vertices. A prop can share its buffer with an
    // entire chunk. The transformed box covers brackets as well as panels.
    struct Box { float lo[3],hi[3]; };
    std::vector<Box> bounds(file.first_chunk);
    for (unsigned i=file.first_prop;i<file.first_chunk;++i) {
        const Mesh& m=meshes[i];
        auto& box=bounds[i];
        for (unsigned j=0;j<m.count[0];++j) for (int k=0;k<3;++k) {
            const float value=v[m.base+ix[m.first[0]+j]].p[k]*m.scale;
            if (!j || box.lo[k]>value) box.lo[k]=value;
            if (!j || box.hi[k]<value) box.hi[k]=value;
        }
    }
    for (unsigned i=0;i<nt;++i) {
        const auto& t=things[i];
        const auto& box=bounds[t.mesh];
        const float s=t.scale/4096.f;
        if ((meshes[t.mesh].flags&0x10000u) || (box.hi[0]-box.lo[0])*s>1800 ||
            (box.hi[2]-box.lo[2])*s>1800) continue;
        const float angle=t.yaw*(6.28318531f/65536);
        const float a=std::cos(angle)*s,b=std::sin(angle)*s;
        P p[8];
        for (int j=0;j<8;++j) {
            const float x=(j&1 ? box.hi : box.lo)[0], z=(j&2 ? box.hi : box.lo)[2];
            p[j]={t.p[0]+a*x+b*z,t.p[1]+s*(j&4 ? box.hi : box.lo)[1],t.p[2]+b*x-a*z};
        }
        keep(p,8,{(p[0].x+p[7].x)/2,(p[0].y+p[7].y)/2,(p[0].z+p[7].z)/2},int(i));
    }
}
