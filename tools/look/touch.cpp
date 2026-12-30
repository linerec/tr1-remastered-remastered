// A quarter metre grid. Build in an empty report folder with touch.cmd.
// The walker plan, clipped treads and near meshes are immutable during the scan.
#include "../../src/city_physics.cpp"
#include "../../src/foot_search.h"
#include "../seen.h"
#include <array>
#include <map>
#include <chrono>
#include <atomic>
#include <thread>
using namespace trmod;
using namespace std;
namespace cp=cityphys;
namespace wall=cp::walls;
using seen::V;
namespace trmod { void log(const char*,...) {} }
city::File town;
namespace trmod::city {
const void* section(const char* tag,size_t& n) { return town.get<uint8_t>(tag,n); }
}
namespace {
seen::World mesh;
constexpr float m=434, pitch=m/4, reach=2.5f*m, width=.9f*m;
constexpr int span=16, threads=5;
constexpr int side=int(512*1024/pitch+.5f), tiles=(side+span-1)/span;
constexpr unsigned solid=seen::Firm|seen::Pane|seen::Wire;
const float levels[]={.4f*m,m,1.6f*m};
V dir[16];
struct Id { int mesh=-1,row=-1; };
Id surface(int kind,int row) {
    if(kind==cp::PROP) return {cp::g->thing[row].mesh,row};
    if(kind==cp::WALL && row>=cp::g->original_walls) return {-5,row-cp::g->original_walls};
    return {-1-kind,row};
}
string name(int key) {
    if(key<0) {
        const char* labels[]={"none","land","house","wall","climb","step"};
        return labels[-1-key];
    }
    if(key>=int(town.first_chunk)) return mesh.materials[key-town.first_chunk];
    return key<mesh.firstProp?"front_"+to_string(key):mesh.props[key-mesh.firstProp];
}
Id drawn(const seen::Instance& t,int mat) {
    return {t.source==seen::Chunk?int(town.first_chunk)+mat:t.mesh,t.row};
}
enum Fault { Float,Sink,Missing,Invisible,Through,Narrow,Trap,Count };
const char* faults[]={"float","sink","unsupported","invisible","through","narrow","trap"};
struct Hit { float distance=reach; Id id; };
struct Example { int count=0; float diff=-1; V p{}; Hit a,b; int d=-1,level=-1; };
struct Record {
    long long total[Count]={},stands=0;
    map<pair<int,int>,Example> local;
    FILE* csv;
    void flag(int k,V p,float size,Hit a={},Hit b={},int d=-1,int l=-1) {
        ++total[k];
        auto& r=local[{k,(k==Invisible || k==Float || k==Narrow)?a.id.mesh:b.id.mesh}];
        ++r.count;
        if(size>r.diff) r={r.count,size,p,a,b,d,l};
    }
    void flush() {
        for(auto& pair:local) {
            auto& e=pair.second;
            fprintf(csv,"%s,%d,%.5f,%.5f,%.4f,%d,%d,%.4f,%s,%d,%.4f,%s,%d,%.4f\n",
                faults[pair.first.first],e.count,e.p.x/1024,e.p.z/1024,e.p.y/m,e.d,e.level,e.diff/m,
                name(e.a.id.mesh).c_str(),e.a.id.row,e.a.distance/m,name(e.b.id.mesh).c_str(),e.b.id.row,e.b.distance/m);
        }
        local.clear();
    }
};
// One small tree for the whole fan, built once per 4 m square and storey band.
// Walls are the actual convex pieces (including round posts), not their bounds.
struct Item { seen::Bounds box; seen::Face f; Id id; int piece; };
struct Tree {
    vector<Item> items;
    vector<seen::Node> nodes;
    vector<wall::Outline> pieces;
    void split(int lo,int hi,int depth) {
        seen::Bounds b;
        for(int i=lo;i<hi;i++) { b.add(items[i].box.lo); b.add(items[i].box.hi); }
        int j=int(nodes.size());
        nodes.push_back({b,0,-1});
        if(hi-lo<=4) { nodes[j].first=lo; nodes[j].end=lo-hi; return; }
        V r=b.hi-b.lo;
        int k=r.x>r.z?0:2;
        if(r.y>r[k]) k=1;
        float x=b.lo[k]+b.hi[k];
        int mid=int(partition(items.begin()+lo,items.begin()+hi,[&](const Item& i){
            return i.box.lo[k]+i.box.hi[k]<x;
        })-items.begin());
        if(mid==lo || mid==hi || depth>30) mid=(lo+hi)/2;
        split(lo,mid,depth+1); split(mid,hi,depth+1);
        nodes[j].end=int(nodes.size());
    }
    void triangle(const seen::Face& f,Id id,int type,seen::Bounds b) {
        seen::Bounds a;
        a.add(f.a); a.add(f.b); a.add(f.c);
        if(a.overlaps(b)) items.push_back({a,f,id,type});
    }
    float terrain;
    void build(seen::Bounds b) {
        auto& w=*cp::g;
        items.clear(); nodes.clear(); pieces.clear();
        mesh.nearBox((b.lo+b.hi)*.5f,(b.hi-b.lo)*.5f,solid,[&](const seen::Instance& t,const seen::Face& f){
            if(mesh.materials[f.mat]!="grass" && mesh.materials[f.mat]!="wire" && t.type!=seen::Wire)
                triangle(f,drawn(t,f.mat),-1,b);
        });
        w.plan.look(b.lo.x,b.lo.z,b.hi.x,b.hi.z,b.lo.y-1,b.hi.y+1,[&](uint32_t i){
            auto& p=w.plan.piece[i];
            items.push_back({{{p.x0,p.low,p.z0},{p.x1,p.high,p.z1}},{},surface(p.kind,p.index),int(pieces.size())});
            pieces.emplace_back();
            w.plan.read(p,0,0,pieces.back());
        });
        auto& g=w.tread;
        if(g.side) for(int x=g.cell(b.lo.x);x<=g.cell(b.hi.x);x++) for(int z=g.cell(b.lo.z);z<=g.cell(b.hi.z);z++) {
            int c=x*g.side+z;
            for(auto j=g.first[c];j<g.first[c+1];j++) {
                int i=g.item[j]; auto p=g.faces[i].p;
                if(p[1]==p[4] && p[1]==p[7]) continue;
                triangle({{p[0],p[1],p[2]},{p[3],p[4],p[5]},{p[6],p[7],p[8]},0},{-6,i},-2,b);
            }
        }
        if(!items.empty()) split(0,int(items.size()),0);
        terrain=cp::kWater;
        for(int x=max(0,int(b.lo.x/512));x<=min(w.size*2,int(b.hi.x/512)+1);x++)
            for(int z=max(0,int(b.lo.z/512));z<=min(w.size*2,int(b.hi.z/512)+1);z++)
                terrain=max(terrain,float(w.high[x*(w.size*2+1)+z]));
        if(b.hi.z>0 && b.lo.z<110*1024 && b.hi.x>300*1024 && b.lo.x<460*1024) terrain=1e8f;
    }
    void cast(V a,V d,Hit& felt,Hit& seen) const {
        seen::Ray r(a,d);
        float from[]={a.x,a.y,a.z},v[]={d.x,0,d.z},normal[3];
        for(int j=0;j<int(nodes.size());) {
            auto& n=nodes[j];
            if(!r.reaches(n.box,max(felt.distance,seen.distance))) { j=n.end<0?j+1:n.end; continue; }
            ++j;
            if(n.first<0) continue;
            for(int k=n.first;k<n.first-n.end;k++) {
                auto& i=items[k];
                auto& hit=i.piece==-1?seen:felt;
                if(!r.reaches(i.box,hit.distance)) continue;
                if(i.piece>=0) {
                    if(wall::pierce(pieces[i.piece],from,v,hit.distance,normal)) hit.id=i.id;
                } else {
                    if(i.piece==-2) {
                        auto g=cp::g->tread.gradient[i.id.row];
                        if(g.dx*d.x+g.dz*d.z<=0) continue;
                    }
                    float t=r.meets(i.f);
                    if(t>=0 && t<hit.distance) hit={t,i.id};
                }
            }
        }
        // The ground includes cuts, quays and the beach. Use the engine ray
        // when a hill could reach this height or inside the pier district.
        if(a.y<=terrain+1) {
            float to[]={a.x+d.x*reach,a.y,a.z+d.z*reach};
            auto h=cp::ray(from,to);
            felt={h.t*reach,surface(h.kind,h.index)};
        }
    }
};
struct Stand { int index; float y; unsigned street; };
struct Level { float y; Id id; };
struct Column {
    vector<Level> floor,visible;
    vector<wall::Outline> body;
    bool blocked(float y) {
        float nx,nz;
        for(auto& o:body)
            if(o.low<y+760 && o.high>y+110 && wall::sunk(o,0,0,110,wall::kHidden,nx,nz)>0) return true;
        return false;
    }
    void read(int i,int j,Record& out,vector<Stand>& all) {
        auto& w=*cp::g;
        float x=(i+.5f)*pitch,z=(j+.5f)*pitch;
        floor.clear(); visible.clear(); body.clear();
        auto land=cp::floor_at(w,x,cp::deck(w,x,z,cp::surface(w,x,z))+110,z);
        if(!land.water) floor.push_back({land.y,{-2,land.plat}});
        w.plan.look(x-110,z-110,x+110,z+110,-10000,150000,[&](uint32_t k){
            auto& p=w.plan.piece[k];
            if(p.kind==cp::PROP) {
                auto& r=cp::row_of(w,p.index);
                if(r.kind==cp::LOOSE && r.mass<=cp::kLight) return;
            }
            body.emplace_back();
            auto& o=body.back();
            w.plan.read(p,x,z,o);
            float nx,nz;
            if(wall::sunk(o,0,0,1,wall::kHidden,nx,nz)<=0) return;
            if(o.kind==cp::GROUND) {
                auto h=cp::floor_at(w,x,o.high+1,z);
                if(!h.water) floor.push_back({h.y,{-2,h.plat}});
            } else if(!(o.kind==cp::WALL && o.index>=w.original_walls) &&
                !(o.kind==cp::PROP && cp::narrow(o)<cp::kFoothold))
                floor.push_back({o.high,surface(o.kind,o.index)});
        });
        auto& g=w.tread;
        if(g.side) {
            int c=g.cell(x)*g.side+g.cell(z);
            for(auto k=g.first[c];k<g.first[c+1];k++) {
                int n=g.item[k];
                if(g.faces[n].inside(x,z)) floor.push_back({g.height(n,x,z),{-6,n}});
            }
        }
        mesh.trace({x,150000,z},{x,-10000,z},solid|seen::Fabric,[&](const seen::Instance& t,const seen::Face& f,int mat,float u,float&){
            auto n=t.normal(seen::cross(f.b-f.a,f.c-f.a));
            if(abs(n.y)>=.5f && t.type!=seen::Wire) visible.push_back({150000-160000*u,drawn(t,mat)});
        });
        auto order=[](Level a,Level b){return a.y>b.y;};
        sort(floor.begin(),floor.end(),order);
        sort(visible.begin(),visible.end(),order);
        float last=1e9f;
        for(auto a:floor) {
            float y=a.y;
            if(last-y<1 || y<cp::kWater-60 || y<land.y-420 || blocked(y)) continue;
            if(a.id.mesh==-6 && abs(cp::floor_at(w,x,y+.5f,z).y-y)>1) continue;
            last=y;
            V p{x,y,z};
            Hit other{1e8f,{}};
            for(auto b:visible) if(abs(y-b.y)<abs(y-other.distance)) other={b.y,b.id};
            bool soil=a.id.mesh==-2 && land.plat<0 && (land.surface==cp::GRASS || land.surface==cp::SAND);
            float diff=y-other.distance;
            if(abs(diff)>(soil?.10f:.03f)*m)
                out.flag(diff>0 || other.distance>1e7?Float:Sink,p,min(abs(diff),1e8f),{y,a.id},other);
            all.push_back({j*side+i,y,unsigned(abs(y-land.y)<30 && !land.water && land.plat<0 && land.surface<=cp::GRAVEL)});
        }
        float high=1e9f;
        for(auto a:visible) {
            float y=a.y,room=high-y;
            high=y;
            if(room<760 || y<cp::kWater-60 || y<=land.y+43.4f || blocked(y)) continue;
            Hit best{-1e8f,{}};
            for(auto b:floor) if(abs(y-b.y)<abs(y-best.distance)) best={b.y,b.id};
            if(abs(y-best.distance)<=.03f*m) continue;
            // Reject slivers that could not support either shoe.
            int feet=0;
            for(int d=0;d<16;d+=4) {
                V q=V{x,y,z}+dir[d]*64;
                auto h=mesh.ray(q+V{0,57,0},q-V{0,57,0},solid|seen::Fabric);
                feet+=h && h.normal.y>.5f;
            }
            if(feet>=3) out.flag(Missing,{x,y,z},abs(y-best.distance),best,{y,a.id});
        }
    }
};
V point(Stand s) { return {(s.index%side+.5f)*pitch,s.y,(s.index/side+.5f)*pitch}; }
void compare(Record& out,V p,Hit a,Hit b,int d,int l) {
    float delta=b.distance-a.distance;
    if(abs(delta)>.05f*m) out.flag(delta>0?Invisible:Through,p,abs(delta),a,b,d,l);
}
void ways(Record& out,V p,Hit* a,int l) {
    for(int d=0;d<8;d++) {
        float w=a[d].distance+a[d+8].distance;
        if(w<width && a[(d+4)%16].distance>width && a[(d+12)%16].distance>width)
            out.flag(Narrow,p,width-w,a[d],a[d+8],d,l);
    }
}
struct Scan {
    Column col;
    Tree tree;
    vector<Stand> all;
    Record out;
    void tile(int x,int z,FILE* file) {
        all.clear();
        for(int i=x;i<min(side,x+span);++i) for(int j=z;j<min(side,z+span);++j) col.read(i,j,out,all);
        if(all.empty()) return;
        out.stands+=all.size();
        sort(all.begin(),all.end(),[](Stand a,Stand b){return a.y<b.y;});
        if(fwrite(all.data(),sizeof(Stand),all.size(),file)!=all.size()) throw runtime_error("stand output");
        for(size_t i=0;i<all.size();) {
            size_t end=i+1;
            while(end<all.size() && all[end].y<=all[i].y+650) ++end;
            tree.build({{x*pitch-reach,all[i].y+levels[0]-1,z*pitch-reach},
                {(x+span)*pitch+reach,all[end-1].y+levels[2]+1,(z+span)*pitch+reach}});
            for(;i<end;i++) {
                V p=point(all[i]);
                for(int l=0;l<3;l++) {
                    V q=p+V{0,levels[l],0};
                    if(tree.items.empty() && q.y>tree.terrain+1) continue;
                    Hit a[16],b[16];
                    for(int d=0;d<16;d++) {
                        tree.cast(q,dir[d],a[d],b[d]);
                        compare(out,p,a[d],b[d],d,l);
                    }
                    ways(out,p,a,l);
                    ways(out,p,b,l);
                }
            }
        }
        out.flush();
    }
};
#include "touch_exit.inl"
#include "touch_paths.inl"
#include "touch_trim.inl"
#include "touch_faults.inl"
void header(FILE* f) { fputs("kind,count,u,v,y_m,direction,level,error_m,A,rowA,a_m,B,rowB,b_m\n",f); }
bool grid(string prefix,int first,int last) {
    Scan s[threads];
    atomic<int> next(first*tiles);
    auto run=[&](int n){
        string path=prefix+"_"+to_string(n);
        auto f=fopen((path+".bin").c_str(),"wb");
        auto csv=fopen((path+".csv").c_str(),"wb");
        if(!f || !csv) throw runtime_error("output");
        s[n].out.csv=csv; header(csv);
        for(int k;(k=next++)<last*tiles;) s[n].tile(k%tiles*span,k/tiles*span,f);
        if(fclose(f) || fclose(csv)) throw runtime_error("disk full");
    };
    vector<thread> workers;
    for(int i=1;i<threads;i++) workers.emplace_back(run,i);
    run(0);
    for(auto& t:workers) t.join();
    Record sum{};
    for(auto& a:s) {
        sum.stands+=a.out.stands;
        for(int k=0;k<Count;k++) sum.total[k]+=a.out.total[k];
    }
    printf("bands %d %d stands %lld rays %lld",first,last,sum.stands,sum.stands*48);
    bool ok=sum.stands>0;
    for(int k=0;k<Trap;k++) { printf(" %s %lld",faults[k],sum.total[k]); if(sum.total[k]) ok=false; }
    puts("");
    return ok;
}
}
int main(int argc,char** argv) {
    auto start=chrono::steady_clock::now();
    for(int i=0;i<8;i++) {
        float a=i*3.14159265f/8;
        dir[i]={i==4?0:cosf(a),0,sinf(a)};
        dir[i+8]=dir[i]*-1;
    }
    string why,path=argc>1?argv[1]:"";
    bool exits=argc==5 && string(argv[3])=="exit";
    if(argc<5 || !town.load(wstring(path.begin(),path.end()).c_str(),why) || !cp::load(city::section,why) || (!exits && !mesh.load(town))) {
        printf("%s\nFAIL\n",why.c_str()); return 2;
    }
    bool ok=exits?ExitSearch{}.run(argv[2],atoi(argv[4])):string(argv[3])=="paths"?routes(argv[2]):
        string(argv[3])=="mounts"?trim(true):string(argv[3])=="trim"?trim():string(argv[3])=="plant"?inject():grid(argv[2],atoi(argv[3]),atoi(argv[4]));
    cp::close();
    printf("%.2f seconds\n%s\n",chrono::duration<double>(chrono::steady_clock::now()-start).count(),ok?"PASS":"FAIL");
    return !ok;
}
