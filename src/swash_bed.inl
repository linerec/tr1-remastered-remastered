// JOY swash. Included by the city and the offline viewer. Read once at
// load. Coordinates and signs follow cityphys::lay_out.
#include "flat_grid.h"
#include "city_beach.h"
#include "city_data.h"
#include "swash.h"
#include <algorithm>
#include <cmath>

namespace trmod::swash {
// whole: g is as wide as it likes, and has everything that stands on the flats; end stays the old one, 57 metres from the wall.
inline bool shore(Grid& g,const city::File& f,bool whole=false) {
    sand::Shore map;
    size_t count;
    map.read(f);
    if (!map.y) return false;
    const auto last=[&](int j) { return whole ? g.nx : g.end[j]; };
    for (int j=0;j<rows;j++) {
        float z=(j+.5f)*cell, wall=1024*beach::wall(z/1024);
        g.end[j]=std::min(width,int((wall-west+57*metre)/cell));
        for (int i=0;i<g.nx;i++) {
            float x=west+(i+.5f)*cell;
            float height=x<376*1024 || map.outer.y ? (map.at(x,z)-low)/metre : -4.f;
            g.bottom[g.index(i,j)]=height;
            g.bed[g.index(i,j)]=i<last(j) && x>wall ? height : 10.f;
        }
    }
    // A narrow upright still closes a face even between two centres.
    auto solid=[&](const float* p,int n,float bottom,float top) {
        if (bottom>low+2.5f*metre || top<low-2*metre || n<3) return;
        float x0=p[0],x1=x0,z0=p[1],z1=z0;
        for (int i=1;i<n;i++) {
            x0=std::min(x0,p[2*i]); x1=std::max(x1,p[2*i]);
            z0=std::min(z0,p[2*i+1]); z1=std::max(z1,p[2*i+1]);
        }
        if (x1<west || x0>west+g.nx*cell || z0>rows*cell || z1<0) return;
        for (int j=std::max(0,int(z0/cell)-1);j<=std::min(rows-1,int(z1/cell)+1);j++)
            for (int i=std::max(0,int((x0-west)/cell)-1);i<=std::min(last(j)-1,int((x1-west)/cell)+1);i++) {
                float& h=g.bed[g.index(i,j)];
                if (h>8 || top<low+h*metre+12 || bottom>low+h*metre+335) continue;
                float x=west+(i+.5f)*cell,z=(j+.5f)*cell;
                bool inside=false;
                for (int a=0,b=n-1;a<n;b=a++) {
                    float u=p[2*b],v=p[2*b+1],du=p[2*a]-u,dv=p[2*a+1]-v;
                    if ((v>z)!=(p[2*a+1]>z) && x<u+du*(z-v)/dv) inside=!inside;
                    float t=std::clamp(((x-u)*du+(z-v)*dv)/std::max(1.f,du*du+dv*dv),0.f,1.f);
                    float ex=x-u-t*du,ez=z-v-t*dv;
                    if (ex*ex+ez*ez<42*42) { inside=true; break; }
                }
                if (inside) h=10;
            }
    };
    auto strip=[&](float x,float z,float X,float Z,float half,float lo,float hi) {
        float k=half/std::max(.001f,std::hypot(X-x,Z-z)),a=(Z-z)*k,b=(x-X)*k;
        float p[]={x+a,z+b,X+a,Z+b,X-a,Z-b,x-a,z-b};
        solid(p,4,lo,hi);
    };
    struct Wall { float x,z,X,Z,half,lo,hi; uint32_t matter; };
    struct Plat { float a[3],b[3],half,thick; uint32_t mat,pad[3]; };
    struct Hull { float p[16],lo,hi; uint32_t n,layer; };
    struct Prism { uint32_t first,n; float lo,hi; };
    auto w=f.get<Wall>("WALL",count);
    for (size_t i=0;i<count;i++,w++) strip(w->x,w->z,w->X,w->Z,w->half,w->lo,w->hi);
    auto q=f.get<Plat>("PLAT",count);
    for (size_t i=0;i<count;i++,q++) if (!(q->mat&1024))
        strip(q->a[0],q->a[2],q->b[0],q->b[2],q->half,std::min(q->a[1],q->b[1])-q->thick,std::max(q->a[1],q->b[1]));
    auto h=f.get<Hull>("CLMB",count);
    for (size_t i=0;i<count;i++,h++) if (h->n<=8) solid(h->p,int(h->n),h->lo,h->hi);
    size_t nr;
    auto ring=f.get<float>("RING",nr);
    auto r=f.get<Prism>("PRSM",count);
    for (size_t i=0;i<count;i++,r++) if (size_t(r->first)+r->n<=nr/2)
        solid(ring+2*r->first,int(r->n),r->lo,r->hi);
    struct Body { uint8_t kind,matter,flags,parts; uint32_t first; float data[10]; };
    struct Part { uint16_t shape,turn; float share,half[3],mid[3]; };
    size_t nb,np,ns;
    auto body=f.get<Body>("BODY",nb);
    auto part=f.get<Part>("PART",np);
    auto skip=f.get<uint32_t>("CFIT",ns);
    auto t=f.get<city::Thing>("THNG",count);
    std::vector<bool> fitted(count);
    for (size_t i=0;i<ns;i++) if (skip[i]<count) fitted[skip[i]]=true;
    for (size_t i=0;i<count;i++,t++) {
        if (fitted[i] || !t->scale || t->mesh-f.first_prop>=nb) continue;
        auto& b=body[t->mesh-f.first_prop];
        if (!b.parts || size_t(b.first)+b.parts>np) continue;
        constexpr float turn=6.28318531f/65536;
        float m=t->scale/4096.f,a=t->yaw*turn,c=cosf(a),s=sinf(a);
        for (int k=0;k<b.parts;k++) {
            auto& p=part[b.first+k];
            float x=t->p[0]+m*(p.mid[0]*c+p.mid[2]*s),z=t->p[2]+m*(p.mid[0]*s-p.mid[2]*c);
            float l=m*p.half[0],d=p.shape==1 ? l : m*p.half[2],angle=a+p.turn*turn;
            float u=l*cosf(angle),v=l*sinf(angle);
            strip(x-u,z-v,x+u,z+v,d,t->p[1]+m*(p.mid[1]-p.half[1]),t->p[1]+m*(p.mid[1]+p.half[1]));
        }
    }
    return true;
}
}
