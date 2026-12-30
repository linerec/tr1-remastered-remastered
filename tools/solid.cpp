// Standalone, compile this translation unit alone with the Jolt library.
// solid CITY.trc [pictures.txt]   Outputs found.csv and causes.csv in cwd.
// Include the implementation here so that readers can share its immutable
// plan and floor_at without touching the control thread's gather buffer.
#include "../src/city_physics.cpp"
#include "../src/foot_search.h"
#include "seen.h"
#include <psapi.h>
#include <array>
#include <map>
#include <stdexcept>
#include <chrono>

namespace trmod { void log(const char*,...) {} }
using namespace trmod;
using namespace std;
using seen::V;
namespace cp=cityphys;
namespace walls=cityphys::walls;
namespace {
city::File town;
seen::World view;
const void* section(const char* tag,size_t& n) { return town.get<uint8_t>(tag,n); }
constexpr float cell=217, radius=108.5f, tall=759.5f, ankle=65.1f, step=195.3f, toe=110;
constexpr int side=2416, workers=5; // 512 blocks, plus the sleeping physics worker
constexpr int offset[4]={1,-1,side,-side};
constexpr V axis[4]={{1,0,0},{-1,0,0},{0,0,1},{0,0,-1}};
constexpr unsigned solid=seen::Firm, barrier=solid|seen::Pane|seen::Wire;
enum Kind { Ghost,Hollow,Gap,Step,Float,Sink,Ledge,Trap,Head,Edge };
const char* kinds[]={"GHOST","HOLLOW","GAP","STEP","FLOAT","SINK","LEDGE","TRAP","HEAD","EDGE"};
const char* districts[]={"old","docks","station","estate","sea"};
int district(V p) {
    float x=p.x/1024,z=p.z/1024;
    if(z<128 && x>=105 || x>296 && x<333 && z>378 && z<416) return 4;
    if(x<110) return 3;
    if(x>440 || x>288 && z<315) return 1;
    if(z>=335 || x>=325) return 2;
    return 0;
}
int house(const walls::Outline& o) { return o.kind==cp::BUILDING ? o.index : -1; }
struct Name { int mesh=-1, row=-1, mat=-1; };
Name id(const seen::Instance& t,int m) { return {t.mesh,t.row,m}; }
Name felt(const walls::Outline& o) {
    if(o.kind==cp::PROP) return {cp::g->thing[o.index].mesh,o.index,-1};
    if(house(o)>=0) return {-2,o.index,-1};
    if(o.kind==cp::GROUND) return {-3,o.index,-1};
    if(o.index>=cp::g->original_walls) return {-4,o.index-cp::g->original_walls,-1};
    return {-5,o.index,-1};
}
string cause(Name a) {
    if(a.mesh<0) {
        static const char* names[]={"terrain","house","platform","climb","wall"};
        return names[-1-a.mesh];
    }
    if(a.mesh<view.firstProp) return "module_"+to_string(a.mesh);
    if(a.mesh<int(town.first_chunk)) return view.props[a.mesh-view.firstProp];
    return view.materials[a.mat];
}
struct Finding { V p; float size; Name what; Kind kind; int dir; };
struct Stand { float y; int next; unsigned char clear,street; };
struct Strip {
    vector<Stand> places;
    vector<Finding> rows;
    long long wallsSeen=0;
    void issue(Kind kind,V p,float size,Name a={},int d=-1) {
        rows.push_back({p,size,a,kind,d});
    }
};
struct Surface { float y; Name what; float ny; };
struct Front {
    float dist=1e8f, y=0;
    Name what;
};
struct Stop { walls::Hit hit; float top=0; Name what; };
struct Body { walls::Outline o; bool soft; };
vector<int> first(side*side,-1);
array<Strip,workers> strips;
V point(int k,float y) { return {(k%side+.5f)*cell,y,(k/side+.5f)*cell}; }
bool mobile(const seen::Instance& t) {
    if(t.source!=seen::Prop) return false;
    auto& r=cp::row_of(*cp::g,t.row);
    return r.kind==cp::LOOSE && r.mass<=cp::kLight;
}
// Clip the visible triangle by a plane through the centre of a half-metre
// lane. Keep its full vertical extent, including small, low lintels.
void slice(Front* sides,V a,V b,V c,Name name) {
    if(min({a.z,b.z,c.z})>0 || max({a.z,b.z,c.z})<0) return;
    if((a.z<0)==(b.z<0)) swap(a,c);
    else if((a.z<0)==(c.z<0)) swap(a,b);
    if((a.z<0)==(b.z<0)) return;
    V p=a+(b-a)*(a.z/(a.z-b.z)),q=a+(c-a)*(a.z/(a.z-c.z));
    if(p.y>q.y) swap(p,q);
    if(q.y<ankle || p.y>738) return;
    if(p.y<ankle) p=p+(q-p)*((ankle-p.y)/(q.y-p.y));
    if(q.y>738) q=q+(p-q)*((q.y-738)/(q.y-p.y));
    for(V v:{p,q}) {
        auto& h=sides[int(v.x<0)];
        if(abs(v.x)<h.dist) h={abs(v.x),v.y,name};
    }
}
// Exact triangle vs axis-aligned rectangle in a vertical band, via clipping.
bool cuts(const seen::Face& f,V lo,V hi) {
    V a[12]={f.a,f.b,f.c},b[12];
    V* in=a; V* out=b;
    int n=3;
    for(int k=0;k<6;++k) {
        int s=k/2,m=0;
        float edge=k&1 ? hi[s] : lo[s];
        V q=in[n-1];
        for(int j=0;j<n;++j) {
            V p=in[j];
            bool u=k&1 ? p[s]<=edge : p[s]>=edge, v=k&1 ? q[s]<=edge : q[s]>=edge;
            if(u!=v) out[m++]=q+(p-q)*((edge-q[s])/(p[s]-q[s]));
            if(u) out[m++]=p;
            q=p;
        }
        if(!m) return false;
        n=m; swap(in,out);
    }
    return true;
}
bool occupied(V p,V r,unsigned filter) {
    bool any=false;
    view.nearBox(p,r,filter,[&](const seen::Instance&,const seen::Face& f) {
        if(!any && cuts(f,p-r,p+r)) any=true;
    });
    return any;
}
bool wide(V p,V dir,float at,float y) {
    V across{dir.z,0,-dir.x};
    auto same=[&](V delta) {
        V a=p+delta+V{0,y,0};
        auto h=view.ray(a,a+dir*(at+80));
        return h && abs(h.t*(at+80)-at)<78;
    };
    for(V v:{across,V{0,1,0}}) {
        if(same(v*65.1f) && same(v*(-65.1f))) continue;
        if(!same(v*130.2f) && !same(v*(-130.2f))) return false;
    }
    return true;
}
bool carries(V p) {
    // A shoe on either side of the sample, or one whole tread beside it.
    auto test=[&](V a) {
        auto h=view.ray(a+V{0,72,0},a-V{0,72,0});
        return h && h.normal.y>=.55f;
    };
    for(int i:{0,2}) {
        V dir=axis[i];
        if(test(p+dir*65.1f) && test(p-dir*65.1f)) continue;
        if(!test(p+dir*130.2f) && !test(p-dir*130.2f)) return false;
    }
    return true;
}
struct Column {
    vector<Surface> tops;
    vector<Body> bodies;
    vector<float> floors;
    void survey(int k,Strip& out) {
        const auto& w=*cp::g;
        V base=point(k,0);
        const float x=base.x,z=base.z;
        tops.clear(); bodies.clear(); floors.clear();
        auto land=cp::floor_at(w,x,cp::deck(w,x,z,cp::surface(w,x,z))+110,z);
        if(!land.water) floors.push_back(land.y);
        view.trace({x,95000,z},{x,-6900,z},solid|seen::Fabric,[&](const seen::Instance& t,const seen::Face& f,int m,float u,float&) {
            V normal=t.normal(seen::cross(f.b-f.a,f.c-f.a));
            if(abs(normal.y)<.28f || mobile(t)) return;
            float y=95000-u*101900;
            if(y<cp::kWater-200) return;
            tops.push_back({y,id(t,m),abs(normal.y)});
        });
        constexpr float reach=cell+radius+2;
        w.plan.look(x-reach,z-reach,x+reach,z+reach,-6900,95000,[&](uint32_t i) {
            auto& piece=w.plan.piece[i];
            bool soft=false;
            if(piece.kind==cp::PROP) {
                auto& r=cp::row_of(w,piece.index);
                soft=r.kind==cp::LOOSE && r.mass<=cp::kLight;
            }
            if(soft) return;
            bodies.emplace_back();
            auto& o=bodies.back().o;
            w.plan.read(piece,x,z,o);
            float nx,nz;
            if(o.kind==cp::GROUND || (o.kind==cp::WALL && o.index>=w.original_walls) ||
                (o.kind==cp::PROP && cp::narrow(o)<cp::kFoothold)) return;
            if(walls::sunk(o,0,0,1,walls::kHidden,nx,nz)>0) floors.push_back(o.high);
        });
        // Enumerate actual fitted treads, including more than one level per column.
        auto& g=w.tread;
        if(g.side) {
            int c=g.cell(x)*g.side+g.cell(z);
            for(uint32_t j=g.first[c];j<g.first[c+1];++j) {
                auto i=g.item[j];
                if(g.faces[i].inside(x,z)) floors.push_back(g.height(i,x,z));
            }
        }
        if(land.water && tops.empty() && floors.empty()) return;
        for(auto& a:tops) {
            if(a.ny<.5f || view.groups[a.what.mat]!=solid) continue;
            if(any_of(floors.begin(),floors.end(),[&](float y){return abs(y-a.y)<17.36f;})) continue;
            auto f=cp::floor_at(w,x,a.y,z,17.36f);
            if(!f.water && abs(f.y-a.y)<17.36f) floors.push_back(f.y);
        }
        sort(floors.begin(),floors.end(),greater<float>());
        float last=1e8f;
        for(float y:floors) {
            if(last-y<17.36f || y<cp::kWater-200 || y<land.y-420) continue;
            float nx,nz;
            bool blocked=false;
            for(auto& b:bodies) {
                auto& o=b.o;
                if(o.low<y+tall && o.high>y+toe && walls::sunk(o,0,0,radius,walls::kHidden,nx,nz)>0) {
                    blocked=true; break;
                }
            }
            if(blocked) continue;
            last=y;
            V p={x,y,z};
            auto nearest=[&](float h) {
                Surface n{-1e7f,{},0};
                for(auto& a:tops) if(view.groups[a.what.mat]==solid && abs(a.y-h)<abs(n.y-h)) n=a;
                return n;
            };
            auto n=nearest(y);
            Name material=n.what;
            float error=y-n.y;
            if(abs(error)>17.36f) {
                if(n.y<-1e6f || abs(error)>step) {
                    for(auto& b:bodies) if(abs(b.o.high-y)<2 && walls::sunk(b.o,0,0,1,walls::kHidden,nx,nz)>0) material=felt(b.o);
                    out.issue(Step,p,min(2170.f,abs(error)),material);
                } else out.issue(error>0 ? Float : Sink,p,abs(error),material);
            }
            for(auto& a:tops) if(a.y>y+550 && a.y<y+tall) {
                out.issue(Head,p,tall+y-a.y,a.what); break;
            }
            bool street=!land.water && abs(y-land.y)<100 && land.plat<0 && land.surface<=cp::GRAVEL;
            Stand place{y,first[k],15,(unsigned char)street};
            sides(p,out,place);
            if((k%side==0 || k%side==side-1 || k/side==0 || k/side==side-1) && !land.water) {
                int d=k%side==0 ? 1 : k%side==side-1 ? 0 : k/side==0 ? 3 : 2;
                if((place.clear>>d&1) && !occupied(p+axis[d]*110+V{0,370,0},{140,300,140},barrier|seen::Water))
                    out.issue(Edge,p,cell,material,d);
            }
            first[k]=int(out.places.size())*workers+(k/side%workers);
            out.places.push_back(place);
        }
        float high=1e8f;
        sort(tops.begin(),tops.end(),[](auto& a,auto& b){return a.y>b.y;});
        for(auto& a:tops) {
            float room=high-a.y;
            high=a.y;
            if(room<tall || a.ny<.62f || view.groups[a.what.mat]!=solid || a.y<land.y+step) continue;
            float miss=1e8f;
            for(float y:floors) miss=min(miss,abs(y-a.y));
            if(miss<=17.36f) continue;
            bool blocked=false;
            for(auto& b:bodies) {
                auto& o=b.o;
                float nx,nz;
                if(o.low<a.y+tall && o.high>a.y+toe && walls::sunk(o,0,0,radius,walls::kHidden,nx,nz)>0) { blocked=true; break; }
            }
            if(!blocked && carries({x,a.y,z})) out.issue(Ledge,{x,a.y,z},min(2170.f,miss),a.what);
        }
    }
    void sides(V p,Strip& out,Stand& place) {
        Stop stop[4];
        for(auto& b:bodies) {
            auto& o=b.o;
            if(o.high<=p.y+toe || o.low>=p.y+tall) continue;
            if(o.kind==cp::GROUND && unsigned(o.index)<unsigned(cp::g->plats) &&
                quay::onBrace(cp::g->plat[o.index],p.x,p.z,p.y+toe)) continue;
            for(int d=0;d<4;++d) {
                auto& h=stop[d];
                float before=h.hit.t;
                walls::sweep(o,0,0,axis[d].x*cell,axis[d].z*cell,radius,p.y+toe,0,h.hit);
                if(h.hit.t<before) {
                    h.what=felt(o); h.top=o.high; place.clear&=uint8_t(~(1<<d));
                }
            }
        }
        Front front[4];
        view.nearBox(p+V{0,401,0},{326,337,326},solid,[&](const seen::Instance& t,const seen::Face& f) {
            if(mobile(t)) return;
            V a=f.a-p,b=f.b-p,c=f.c-p;
            if(max({a.y,b.y,c.y})<=toe || min({a.y,b.y,c.y})>738) return;
            V n=seen::cross(b-a,c-a);
            if(n.y*n.y>.55f*seen::dot(n,n)) return;
            slice(front,a,b,c,id(t,f.mat));
            slice(front+2,{a.z,a.y,a.x},{b.z,b.y,b.x},{c.z,c.y,c.x},id(t,f.mat));
        });
        for(int d=0;d<4;++d) {
            auto& h=stop[d];
            auto& f=front[d];
            V dir=axis[d];
            float limit=cell*min(h.hit.t,1.f);
            float deep=limit+radius-f.dist;
            if(deep>21.7f && wide(p,dir,f.dist,f.y)) {
                // A reachable tread ahead is a step, not a hole in a wall.
                auto top=p+dir*(f.dist+40);
                auto tread=view.ray(top+V{0,step+1,0},top+V{0,ankle,0});
                if(f.y<=step && tread && tread.normal.y>.6f) {
                    if(h.hit.i>=0 && h.top<=p.y+step+2) out.issue(Step,p,h.top-p.y,h.what,d);
                } else out.issue(Hollow,p,deep,f.what,d);
            }
            if(h.hit.i<0) continue;
            ++out.wallsSeen;
            if(h.top<=p.y+step && f.dist<limit+radius+44) {
                if(deep<=21.7f) out.issue(Step,p,h.top-p.y,h.what,d);
                continue;
            }
            if(abs(deep)<=43.4f) continue;
            V contact=p+dir*limit-V{h.hit.nx,0,h.hit.nz}*radius;
            if(occupied(contact+V{0,401.5f,0},{43.4f,336.4f,43.4f},barrier|seen::Fabric)) continue;
            float gap=min(434.f,abs(deep));
            out.issue(Ghost,p,gap,h.what,d);
            // Full 55 cm by 1.80 m corridor through the stop. Check both
            // jambs or a lintel, and require a floor beyond the threshold.
            V half{119.35f,358.05f,119.35f};
            V mid=contact+V{0,423.15f,0};
            if(occupied(mid,half+seen::mag(dir)*151.f,barrier)) continue;
            V across{dir.z,0,-dir.x};
            bool frame=bool(view.ray(mid,mid+V{0,1200,0},barrier)) ||
                (view.ray(mid,mid+across*900,barrier) && view.ray(mid,mid-across*900,barrier));
            if(!frame) continue;
            V end=contact+dir*271;
            if(view.ray(end+V{0,step,0},end-V{0,step,0})) out.issue(Gap,p,238.7f,h.what,d);
        }
    }
};
Stand& node(int i) { return strips[i%workers].places[i/workers]; }
int neighbor(int k,int d) {
    int j=k+offset[d];
    if(j<0 || j>=side*side || (d<2 && j/side!=k/side)) return -1;
    return j;
}
// Walk the directed graph from pavements. In reverse, measure the shortest
// way to a walkable open patch. A drop is not a way back up.
void escape() {
    size_t total=0;
    for(auto& s:strips) total=max(total,s.places.size()*workers);
    vector<unsigned char> reached(total),distance(total,255);
    vector<pair<int,int>> q;
    for(int k=0;k<side*side;++k) for(int i=first[k];i>=0;i=node(i).next) {
        auto& a=node(i);
        if(a.street && a.clear==15) { reached[i]=1; q.push_back({k,i}); }
    }
    auto spread=[&](bool reverse) {
        for(size_t head=0;head<q.size();++head) {
            auto [k,i]=q[head];
            auto& a=node(i);
            for(int d=0;d<4;++d) {
                int j=neighbor(k,d);
                if(j<0) continue;
                for(int r=first[j];r>=0;r=node(r).next) {
                    if(reverse ? distance[r]<=distance[i]+1 : reached[r]!=0) continue;
                    auto& b=node(r);
                    float rise=reverse ? a.y-b.y : b.y-a.y;
                    bool clear=reverse ? (b.clear>>(d^1)&1)!=0 : (a.clear>>d&1)!=0;
                    if(rise>1300 || rise< -foot::kDeadly || (!clear && rise<=toe)) continue;
                    if(reverse) distance[r]=uint8_t(distance[i]+1);
                    else reached[r]=1;
                    q.push_back({j,r});
                }
            }
        }
    };
    size_t seeds=q.size();
    spread(false);
    printf("%zu street seeds, %zu reached ",seeds,q.size());
    q.clear();
    // A patch with room to run 3 m in both directions counts as open.
    for(int k=0;k<side*side;++k) for(int i=first[k];i>=0;i=node(i).next) {
        auto& a=node(i);
        if(!reached[i] || a.clear!=15) continue;
        bool open=a.street;
        if(!open) {
            open=true;
            for(int d=0;d<4 && open;++d) {
                int j=k;
                float height=a.y;
                for(int n=0;n<6;++n) {
                    j=neighbor(j,d);
                    int r=j<0 ? -1 : first[j];
                    while(r>=0 && abs(node(r).y-height)>step) r=node(r).next;
                    if(r<0 || !(node(r).clear>>d&1)) { open=false; break; }
                    height=node(r).y;
                }
            }
        }
        if(open) { distance[i]=0; q.push_back({k,i}); }
    }
    spread(true);
    size_t suspect=0,checked=0;
    foot::Search search;
    for(int k=0;k<side*side;++k) for(int i=first[k];i>=0;i=node(i).next) {
        if(!reached[i] || distance[i]<=97) continue;
        ++suspect;
        // Verify each connected pocket once with the game's actual eight
        // directions and leaps. Coalesce neighbours before the expensive part.
        q.clear(); q.push_back({k,i}); reached[i]=0;
        for(size_t n=0;n<q.size();++n) for(int d=0;d<4;++d) {
            auto [at,h]=q[n];
            int j=neighbor(at,d);
            if(j<0) continue;
            for(int r=first[j];r>=0;r=node(r).next) if(reached[r] && distance[r]>97 && abs(node(r).y-node(h).y)<step) {
                reached[r]=0; q.push_back({j,r});
            }
        }
        V p=point(k,node(i).y);
        search.begin({p.x,p.y,p.z,false},40,cell);
        ++checked;
        if(search.step(8*40)==foot::Search::ShutIn) strips[0].issue(Trap,p,15);
    }
    printf("%zu pockets %zu checked\n",suspect,checked);
}
void writeRows() {
    FILE* f=fopen("found.csv","wb");
    fprintf(f,"kind,u,v,height,size,what,bad,quarter,row,material,dir\n");
    map<pair<string,string>,pair<int,int>> tally;
    long long wallsSeen=0;
    size_t count=0;
    for(auto& s:strips) {
        count+=s.places.size(); wallsSeen+=s.wallsSeen;
        for(auto& r:s.rows) {
            string label=cause(r.what);
            auto& n=tally[{kinds[r.kind],label}];
            bool severe=r.kind==Trap || r.kind==Gap || r.kind==Edge || r.size>108.5f;
            n.first++; n.second+=severe;
            fprintf(f,"%s,%.5f,%.5f,%.3f,%.3f,%s,%d,%s,%d,%s,%d\n",kinds[r.kind],r.p.x/1024,r.p.z/1024,
                r.p.y/434,r.kind==Trap ? r.size : r.size/434,label.c_str(),1+int(severe),districts[district(r.p)],
                r.what.row,r.what.mat<0 ? "" : view.materials[r.what.mat].c_str(),r.dir);
        }
    }
    fclose(f);
    f=fopen("causes.csv","wb");
    fprintf(f,"kind,cause,count,severe\n");
    for(auto& t:tally) fprintf(f,"%s,%s,%d,%d\n",t.first.first.c_str(),t.first.second.c_str(),t.second.first,t.second.second);
    fclose(f);
    printf("%zu stands, %lld directional wall contacts\n",count,wallsSeen);
}
// The left view uses the near triangles. The right one uses identical
// sight lines and actual physics rays. Brighter red marks a nearer stop.
void pictures(const char* path) {
    FILE* f=fopen(path,"r");
    if(!f) throw runtime_error("missing views");
    V eye{},target{};
    char name[64];
    constexpr int width=560,height=336;
    struct Pixel { float grey,red,depth,felt; };
    vector<Pixel> pixel(width*height);
    while(fscanf(f,"%63s%f%f%f%f%f%f",name,&eye.x,&eye.y,&eye.z,&target.x,&target.y,&target.z)==7) {
        V forward=seen::unit(target-eye);
        V right=seen::unit(seen::cross({0,1,0},forward)), up=seen::cross(forward,right);
        for(int y=0;y<height;++y) for(int x=0;x<width;++x) {
            V dir=seen::unit(forward*356+right*(x+.5f-width/2)+up*(height/2-y-.5f));
            V to=eye+dir*14500;
            auto a=view.ray(eye,to,seen::All);
            float depth=a.t*14500;
            float reach=min(10600.f,depth+1120);
            V end=eye+dir*reach;
            float start[3]={eye.x,eye.y,eye.z},finish[3]={end.x,end.y,end.z};
            auto b=cp::ray(start,finish);
            float hit=b.hit ? b.t*reach : 20000;
            float fog=depth/14500;
            float light=.5f+.5f*seen::dot(a.normal,{.55f,.78f,-.29f});
            float grey=a ? (31+light*137+(a.mat*31%51))*(1-fog)+215*fog : 237;
            float red=b.hit ? (88+65*b.normal[1]+40*b.normal[0]-20*b.normal[2]) : 0;
            pixel[y*width+x]={grey,red,depth,hit};
        }
        for(int mode:{0,1}) {
            string file=string("pictures/")+name+(mode ? "_felt.ppm" : "_seen.ppm");
            FILE* image=fopen(file.c_str(),"wb");
            if(!image) throw runtime_error("missing pictures folder");
            fprintf(image,"P6\n%d %d\n255\n",width,height);
            for(int y=0;y<height;++y) for(int x=0;x<width;++x) {
                int i=y*width+x;
                auto p=pixel[i];
                float grey=p.grey;
                bool line=false;
                for(int j:{i-(x>0),i-width*(y>0)}) {
                    if(abs(p.depth-pixel[j].depth)>max(30.f,p.depth*.045f)) grey*=.62f;
                    if(abs(p.felt-pixel[j].felt)>max(30.f,p.felt*.045f)) line=true;
                }
                V rgb{grey,grey,grey};
                if(mode && p.felt<10599 && p.felt<p.depth+1100) {
                    float alpha=(p.felt<p.depth-43.4f ? .91f : p.felt>p.depth+43.4f ? .17f : .44f);
                    float red=clamp(118+p.red*.71f,132.f,245.f);
                    if(line) { alpha=.9f; red=151; }
                    rgb=rgb*(1-alpha)+V{red,23,34}*alpha;
                }
                for(int c=0;c<3;++c) fputc(int(clamp(rgb[c],0.f,255.f)),image);
            }
            fclose(image);
        }
        printf("%s\n",name); fflush(stdout);
    }
    fclose(f);
}
}
namespace trmod { namespace city {
const void* section(const char* tag,size_t& n) { return ::section(tag,n); }
} }
int main(int argc,char** argv) {
    if(argc<2) return 1;
    auto start=chrono::steady_clock::now();
    auto report=[&](const char* part) {
        PROCESS_MEMORY_COUNTERS pc{};
        GetProcessMemoryInfo(GetCurrentProcess(),&pc,sizeof pc);
        printf("%s %.3f s %zu MiB peak\n",part,chrono::duration<double>(chrono::steady_clock::now()-start).count(),pc.PeakWorkingSetSize>>20);
        fflush(stdout);
    };
    string path=argv[1],why;
    if(!town.load(wstring(path.begin(),path.end()).c_str(),why) || !view.load(town) || !cp::load(section,why)) {
        puts(why.c_str()); return 2;
    }
    report("load");
    if(argc>2) pictures(argv[2]);
    else {
        auto run=[](int n) {
            Column c;
            for(int j=n;j<side;j+=workers) for(int i=0;i<side;++i) c.survey(j*side+i,strips[n]);
        };
        vector<thread> threads;
        for(int n=1;n<workers;++n) threads.emplace_back(run,n);
        run(0);
        for(auto& t:threads) t.join();
        report("grid");
        escape();
        report("spread");
        writeRows();
    }
    cp::close();
    report("end");
    return 0;
}
