#undef NDEBUG
#include "../src/zip.h"
#include <cassert>
#include <cstdio>
#include "../src/city_data.h"
#include "../src/city_gl.h"
#include "../src/ropeway.h"
#include "../src/toys.h"
using namespace trmod::zip;
namespace trmod {
void log(const char*,...) {}
namespace city {
const File* file() { return nullptr; }
int prop(const char*) { return -1; }
}
}

static void controls(const Wire& w) {
    Pose p;
    const auto start=[&](double s, double h, bool act, bool let, int climb=0) {
        return step(float((w.x+s*w.dx)*434),float(h*434),float((w.z+s*w.dz)*434),act,let,false,climb,.5f,p);
    };
    double dest[4];
    load(&w,sizeof(w)-1);
    assert(!test("start",0,dest));
    load(&w,sizeof(w));
    assert(!start(-4,w.high,true,false));
    assert(start(-.48,w.high-reach-bar,true,false) && p.bar);
    for (int i=0;i<441;++i) assert(start(0,0,false,false) && !p.release);
    assert(speed()>20 && frame().at>200);
    assert(start(0,0,false,true) && p.release && p.speed>20);
    assert(!frame().aboard && frame().returning>200);
    for (int i=0;i<2100;++i) assert(!start(0,0,false,false));
    assert(frame().returning==0);
    assert(start(w.length-.85,w.low-2.6,true,false,-1) && !p.bar);
    const double caught=frame().at;
    for (int i=0;i<90;++i) assert(start(0,0,false,false,-1));
    assert(frame().at<caught-2.5);
    interrupt();
    assert(!frame().aboard);
    assert(test("at",23,dest));
    interrupt();
    assert(start(0,0,false,false) && p.bar && p.speed>20);
    test("let go",0,dest);
    assert(start(0,0,false,false) && p.release);
    assert(test("start",0,dest));
    for (int i=0;i<1400;++i) {
        assert(start(0,0,false,false));
        if (p.release) break;
    }
    assert(p.release && p.speed<3 && !frame().aboard);
}

// Pass a fitted city.trc for the full survey. Bound every triangle in the
// frame of the runway. Bisect only ambiguous cases, including long eaves.
struct V { double s,h,r; };
static V mid(V a,V b) { return {(a.s+b.s)/2,(a.h+b.h)/2,(a.r+b.r)/2}; }
static bool hit(const Wire& w,V a,V b,V c,int depth=0) {
    const double lo=std::min({a.s,b.s,c.s}),hi=std::max({a.s,b.s,c.s});
    if (hi<0 || lo>w.length || std::min({a.r,b.r,c.r})>1.85 || std::max({a.r,b.r,c.r})< -1.85) return false;
    const double s=std::clamp((lo+hi)*.5,0.,double(w.length)), y=w.loaded(s);
    const double pad=.5*(hi-lo); // |grade| < .5 on this line
    if (std::max({a.h,b.h,c.h})<y-pad-bar-reach-1.3 || std::min({a.h,b.h,c.h})>y+pad+1.25) return false;
    if (depth>=10 || hi-lo<.04) return true;
    const V x=mid(a,b),u=mid(b,c),z=mid(a,c);
    return hit(w,a,x,z,depth+1) || hit(w,x,b,u,depth+1) || hit(w,z,u,c,depth+1) || hit(w,x,u,z,depth+1);
}
static void packed(const char* path) {
    namespace ct=trmod::city;
    namespace r=trmod::rope;
    using namespace trmod::toys;
    ct::File f;
    std::string why;
    assert(f.load(std::wstring(path,path+strlen(path)).c_str(),why));
    size_t n,nt,nc,nn;
    const Wire* wire=f.get<Wire>("ZIPW",n);
    assert(wire && n==1);
    const auto& w=*wire;
    controls(w);
    const auto* toy=f.get<Toy>("TOYS",nt);
    const auto* points=f.get<r::Point>("TPTS",n);
    r::Line l;
    for (size_t i=0;i<nt;++i) if (toy[i].flags&CABLE) {
        const auto& row=toy[i];
        assert(row.first+row.count<=n);
        l.add(unsigned(row.v[8]),row.v[6],row.v[7],points+row.first,int(row.count));
    }
    assert(l.lines()==2 && l.way(1).stops.size()==2 && l.cabin.size()>64);
    assert(l.way(1).round/(l.cabin.size()-36)<=16);
    const auto* thing=f.get<ct::Thing>("THNG",nt);
    const auto* chunk=f.get<ct::Chunk>("CHNK",nc);
    const auto* mesh=f.get<ct::Mesh>("MESH",n);
    const auto* vx=f.get<ct::Vertex>("VERT",n);
    const auto* ix=f.get<unsigned>("INDX",n);
    std::vector<const char*> names;
    const char* s=f.get<char>("PNAM",nn);
    for (size_t i=0;i<nn;i+=strlen(s+i)+1) names.push_back(s+i);
    int faults=0, faces=0;
    const auto local=[&](double x,double y,double z) {
        x=x/434-w.x; z=z/434-w.z;
        return ::V{x*w.dx+z*w.dz,y/434,x*w.dz-z*w.dx};
    };
    auto scan=[&](const char* name,const ct::Mesh& m,double x,double y,double z,double angle,double size,bool placed) {
        const double radius=(m.r+std::hypot(m.c[0],m.c[2]))*size/434;
        const auto o=local(x,y,z);
        if (o.s< -radius || o.s>w.length+radius || std::abs(o.r)>radius+2) return;
        const double c=cos(angle),b=sin(angle);
        const auto point=[&](unsigned k) {
            const auto* p=vx[m.base+ix[m.first[0]+k]].p;
            const double scale=m.scale*size;
            return local(x+scale*(c*p[0]+b*p[2]),y+scale*p[1],z+scale*(placed ? b*p[0]-c*p[2] : p[2]));
        };
        for (unsigned i=0;i<m.count[0];i+=3) {
            ++faces;
            if (!hit(w,point(i),point(i+1),point(i+2))) continue;
            if (++faults<8) printf("hit %s %.3f m\n",name,point(i).s);
        }
    };
    for (size_t i=0;i<nt;++i) {
        const auto& t=thing[i];
        const char* name=names.at(t.mesh-f.first_prop);
        if (!strcmp(name,"hill_launch") || !strcmp(name,"hill_lawn") || !strncmp(name,"hill_return_",12)) continue;
        scan(name,mesh[t.mesh],t.p[0],t.p[1],t.p[2],t.yaw*3.14159265/32768,t.scale/4096.,true);
    }
    for (size_t i=0;i<nc;++i) {
        const auto& q=chunk[i];
        scan("terrain",mesh[q.mesh],q.c[0],f.middle,q.c[2],0,1,false);
    }
    double gap=1e9;
    for (size_t i=0;i<l.lines();++i) {
        const auto& route=l.way(i);
        for (int j=0;j<route.n;++j) {
            const auto q=route.at(j);
            const auto v=local(q.x,q.y,q.z);
            if (v.s>=0 && v.s<=w.length)
                gap=std::min(gap,std::hypot(v.r,w.loaded(v.s)-v.h));
        }
    }
    printf("%d near triangles, %d contacts, %.2f m to nearest rope sample, %zu cabins, %.3f s round\n",
           faces,faults,gap,l.cabin.size(),l.way(1).round);
    fflush(stdout);
    assert(faces>100 && faults==0 && gap>10);
}

static Ride run(Wire w, int hz, bool brake) {
    Ride r;
    double peak=0;
    while (!r.stopped && r.time<70) {
        const double before=r.energy(w);
        r.advance(w,1./hz,brake, .5);
        assert(r.energy(w)<=before+1e-8);
        peak=(std::max)(peak,r.speed);
    }
    printf("%d Hz%s %.3f s %.3f m peak %.3f end %.3f m/s\n",hz,brake?" braking":"",r.time,r.at,peak,r.speed);
    fflush(stdout);
    assert(r.stopped && r.speed<3 && r.side>0);
    if (!brake) assert(r.time>35 && r.time<45 && peak>=25 && peak<=30 && r.at>w.length-2);
    return r;
}
int main(int argc,char** argv) {
    const Wire w{0,0,0,-1,817.6821f,247,8.1f,4,14,.085f};
    assert(std::abs(w.height(w.length)-w.low)<1e-5);
    controls(w);
    const double h=w.loaded(10);
    assert(hit(w,{10,h,-1},{10,h,1},{10,h+1,0}));
    assert(!hit(w,{10,h-10,-1},{10,h-10,1},{10,h-9,0}));
    if (argc>1) packed(argv[1]);
    const auto ref=run(w,240,false);
    for (int hz : {15,24,30,60,90,144,360}) {
        const auto r=run(w,hz,false);
        assert(r.time==ref.time && r.speed==ref.speed && r.at==ref.at && r.swing==ref.swing);
    }
    assert(run(w,30,true).time>ref.time);
}
