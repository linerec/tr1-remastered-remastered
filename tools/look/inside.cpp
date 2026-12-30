// Offline only. Use the same room reader, instancing and city physics as the DLL.
#include "city_rooms_data.h"
#include "city_data.h"
#include "city_physics.h"
#include "city_deep.h"
#include "city_deep_folk.h"
#include "city_wild_detail.h"
namespace trmod { namespace city {
unsigned people_look(const char*, uint32_t k) { return k%32767; }
uint16_t people_wears(unsigned, uint32_t k) { return uint16_t(k); }
float people_pace(unsigned, Act, Manner, uint8_t) { return 1.35f; }
} }
#include "museum_contacts.h"
#include <filesystem>
#include <map>
#include <array>
#include <numeric>
#include <stdexcept>
#include <unordered_map>
using namespace trmod;
namespace rm = trmod::rooms;
namespace fs = std::filesystem;
namespace trmod { void log(const char*, ...) {} }
namespace trmod { namespace city {
File town;
const void* section(const char* tag,size_t& n) { return town.get<uint8_t>(tag,n); }
} }
namespace {
using namespace std;
struct P {
    float x=0,y=0,z=0;
    float operator[](int i) const { return i==0?x:i==1?y:z; }
    P operator+(P b) const { return {x+b.x,y+b.y,z+b.z}; }
    P operator-(P b) const { return {x-b.x,y-b.y,z-b.z}; }
    P operator*(float b) const { return {x*b,y*b,z*b}; }
};
P point(const float* a) { return {a[0],a[1],a[2]}; }
float dot(P a,P b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
P cross(P a,P b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
float len(P a) { return sqrtf(dot(a,a)); }
P unit(P a) { return a*(1/max(1.e-16f,len(a))); }
P least(P a,P b) { return {min(a.x,b.x),min(a.y,b.y),min(a.z,b.z)}; }
P most(P a,P b) { return {max(a.x,b.x),max(a.y,b.y),max(a.z,b.z)}; }
struct Box {
    P l{1e7f,1e7f,1e7f},h{-1e7f,-1e7f,-1e7f};
    void add(P p) { l=least(l,p); h=most(h,p); }
    bool near_box(const Box& b,float gap) const {
        auto d=most(l-b.h,b.l-h);
        return max({d.x,d.y,d.z})<=gap;
    }
    bool meets(P o,P inv,float t) const {
        float from=0;
        for(int i=0;i<3;++i) {
            float a=(l[i]-o[i])*inv[i],b=(h[i]-o[i])*inv[i];
            from=max(from,min(a,b)); t=min(t,max(a,b));
        }
        return from<=t+.00001f;
    }
};
struct Face {
    P p[3],n;
    float area;
    int obj,id,mat;
    bool glass,leaf,wire=false;
    Box bounds() const { Box b; for(P q:p)b.add(q); return b; }
    P mid() const { return (p[0]+p[1]+p[2])*(1.f/3); }
    void finish() { P v=cross(p[1]-p[0],p[2]-p[0]); n=unit(v); area=len(v)*.5f; }
};
struct Node { Box b; int next,first,end; };
struct Hit { float d; int id=-1; };
struct Tree {
    vector<Node> nodes;
    vector<int> order;
    vector<Face> f;
    void split(int a,int b) {
        Box box;
        for(int i=a;i<b;++i) for(P q:f[order[i]].p) box.add(q);
        size_t k=nodes.size();
        nodes.push_back({box,0,a,b});
        if(b-a>7) {
            P d=box.h-box.l;
            int axis=d.x>d.z?0:2;
            if(d.y>d[axis]) axis=1;
            int m=(a+b)/2;
            nth_element(order.begin()+a,order.begin()+m,order.begin()+b,[&](int i,int j){
                return f[i].mid()[axis]<f[j].mid()[axis];
            });
            nodes[k].end=a;
            split(a,m); split(m,b);
        }
        nodes[k].next=int(nodes.size());
    }
    void build() {
        order.resize(f.size()); iota(order.begin(),order.end(),0);
        nodes.clear(); split(0,int(f.size()));
    }
    Hit ray(P o,P dir,float end,int omit=-1,bool front=false,bool solid=false) const {
        auto inv=[](float d){return fabsf(d)<1.e-8f?1.e12f:1.f/d;};
        P v{inv(dir.x),inv(dir.y),inv(dir.z)};
        Hit h{end};
        for(int k=0;k<int(nodes.size());) {
            const Node& r=nodes[k];
            if(!r.b.meets(o,v,h.d)) { k=r.next; continue; }
            ++k;
            for(int i=r.first;i<r.end;++i) {
                int j=order[i];
                const auto& t=f[j];
                if((solid && (t.glass || t.leaf || t.wire)) || t.obj==omit || (front && dot(t.n,dir)>0 && !t.glass))continue;
                P e=t.p[1]-t.p[0],g=t.p[2]-t.p[0],p=cross(dir,g),s=o-t.p[0];
                float det=dot(e,p);
                if(fabsf(det)<1.e-10f)continue;
                float u=dot(s,p)/det;
                if(u<-.000001f || u>1.000001f)continue;
                P q=cross(s,e);
                float w=dot(dir,q)/det;
                if(w<-.000001f || w+u>1.000001f)continue;
                float at=dot(g,q)/det;
                if(at>.00005f && at<h.d) h={at,j};
            }
        }
        return h;
    }
};
struct Object { string name; Box box; int first,end; bool copy; };
rm::File pack[2];
vector<Object> objects;
map<string,int64_t> totals;
string place,prefix;
FILE *report,*inventory;
int64_t bad=0;
map<string,int> planted;
bool planting=false;
void note(const char* what,P p,float value,float area=0,int a=-1,int b=-1,const char* detail="") {
    if(planting){++planted[what];return;}
    ++bad; ++totals[what];
    fprintf(report,"%s,%s,%.4f,%.4f,%.4f,%.7g,%.6g,%s,%s,%s\n",place.c_str(),what,p.x,p.y,p.z,value,area,
        a<0?"":objects[a].name.c_str(),b<0?"":objects[b].name.c_str(),detail);
}
void require(bool ok,const char* why) { if(!ok)throw runtime_error(why); }
template<typename T> const T* get(const char* tag) {
    size_t n; auto v=pack[0].get<T>(tag,n); require(v!=nullptr,tag); return v;
}
float half(uint16_t h) {
    int e=(h>>10)&31;
    if(e==31)return NAN;
    return ldexpf(float((h&1023)+(e?1024:0))*(h&32768?-1.f:1.f),max(1,e)-25);
}
struct Texture { P p; float area,density; int key,obj; string room; };
vector<Texture> tex;
void texture(const Face& t,P u,P v,int key) {
    // Trace and determinant of the metric after mapping orthonormal world axes to pixels.
    const P a=t.p[1]-t.p[0],b=t.p[2]-t.p[0];
    const double area2=2.*t.area,det=fabs(double(u.x)*v.y-double(u.y)*v.x)/area2;
    if(!(det>0) || !isfinite(det)) { note("zeroUV",t.mid(),0,t.area,t.obj); return; }
    const double tr=(double(dot(u,u))*dot(b,b)+double(dot(v,v))*dot(a,a)-2.*dot(u,v)*dot(a,b))/(area2*area2);
    const double h=.5*tr/det;
    float ratio=float(h+sqrt(max(0.,h*h-1)));
    if(ratio>2.5f)note("stretch",t.mid(),ratio,t.area,t.obj);
    tex.push_back({t.mid(),t.area,float(sqrt(det)),key,t.obj,place});
    if(!planting)++totals["uv"];
}
void density() {
    map<int,vector<float>> groups;
    for(auto& t:tex)groups[t.key].push_back(t.density);
    for(auto& e:groups) {
        auto& g=e.second; nth_element(g.begin(),g.begin()+g.size()/2,g.end());
    }
    for(auto& t:tex) {
        auto& g=groups[t.key]; float f=t.density/g[g.size()/2];
        if(f>2 || f<.5f) {
            place=t.room;
            string info=to_string(t.key)+" object="+to_string(t.obj);
            note("density",t.p,f,t.area,-1,-1,info.c_str());
        }
    }
}
#include "inside_faces.inl"
#include "inside_touch.inl"

void mesh(Tree& tree,int room,const rm::Plan& plan,bool look) {
    size_t nd,nm,nc;
    auto d=pack[0].get<rm::Draw>("DRAW",nd);
    auto m=pack[0].get<rm::Model>("MODL",nm);
    auto c=pack[0].get<rm::Copy>("COPY",nc);
    auto add=[&](int deep,int first,int count,int base,bool glass,string name,const rm::Copy* copy,int leaf=-1) {
        if(!count)return;
        const auto& file=pack[deep];
        size_t nv,ni;
        auto v=file.get<rm::Vertex>("VERT",nv); auto ix=file.get<uint32_t>("INDX",ni);
        require(count%3==0 && size_t(first)+count<=ni,"index range");
        int obj=int(objects.size());
        objects.push_back({name,{},int(tree.f.size()),0,copy!=nullptr});
        auto& o=objects.back();
        for(int j=first;j<first+count;j+=3) {
            Face t{}; t.obj=obj; t.id=j; t.glass=glass; t.leaf=leaf>=0;
            const rm::Vertex* corner[3];
            for(int k=0;k<3;++k) {
                size_t id=size_t(base)+ix[j+k]; require(id<nv,"vertex range");
                corner[k]=v+id;
                auto a=v[id].p;
                P q{a[0]*.001f,a[1]*.001f,a[2]*.001f};
                if(copy) {
                    q=q*copy->scale;
                    P r=point(copy->q);
                    q=q+cross(r,cross(r,q)+q*copy->q[3])*2+point(copy->p);
                }
                if(!look && leaf>=0) {
                    auto& f=get<rm::Leaf>("LEAF")[plan.leaves[0]+leaf];
                    if(!strncmp(f.name,"street",6) || !strncmp(f.name,"shutter",7)) {
                        P axis=point(f.axis),p=point(f.pivot),l=q-p;
                        if(f.slide)q=q+axis*f.swing;
                        else q=p+l*cosf(f.swing)+cross(axis,l)*sinf(f.swing)+axis*(dot(axis,l)*(1-cosf(f.swing)));
                        t.leaf=false;
                    }
                }
                t.p[k]=q; o.box.add(q);
            }
            t.finish(); t.mat=corner[0]->m;
            if(t.area<1.e-10f) { ++totals["collapsed"]; continue; }
            if(!look) {
                if(t.glass)++totals["glassFaces"];
                // Test all three vertices against an authored cable, never
                // an entire shell or a material shared with a handrail.
                auto cable=[&](float z,float y,float r) {
                    for(auto v:t.p)if(fabsf(hypotf(v.y-y,v.z-z)-r)>.002f)return false;
                    return true;
                };
                if(place=="kd_high")
                    for(int k=0;k<4;++k)t.wire|=cable(-14.915f,-.466f+.099f*k,.037f);
                if(place=="kd_ocean" || place=="kd_dock") {
                    float c=place=="kd_ocean"?-22.35f:-25.35f;
                    float edge=place=="kd_ocean"?11.7f:9.3f;
                    if(t.p[0].y<-.33f && t.p[0].y>-.70f)
                        for(float s:{-1.f,1.f})for(float d:{-1.58f,1.58f})for(float y:{-.38f,-.51f,-.65f})
                            t.wire|=cable(c+s*edge+d,y,.032f);
                }
                if(t.wire)++totals["wireFaces"];
            }
            if(look) inspect(t,corner,deep,plan.light);
            tree.f.push_back(t);
        }
        o.end=int(tree.f.size());
    };
    for(size_t i=0;i<nd;++i)if(d[i].room==room) {
        auto& t=d[i];
        add(t.deep,t.first,t.count,t.base,t.what==rm::GLASS || t.what==rm::PANE,"draw"+to_string(i),nullptr,t.what==rm::LEAF || t.what==rm::PANE?t.leaf:-1);
    }
    for(unsigned i=plan.copies[0];i<plan.copies[0]+plan.copies[1];++i) {
        auto& t=m[c[i].model]; auto n=string(t.name,strnlen(t.name,16))+"@"+to_string(i);
        add((t.near_>>1)&1,t.first,t.count,t.base,false,n,c+i);
        add((t.near_>>1)&1,t.clear,t.nclear,t.clear_base,true,n+"-glass",c+i);
    }
    totals["triangles"]+=tree.f.size();
    tree.build();
}
#include "inside_gallery.inl"
}
int wmain(int argc,wchar_t** argv) try {
    require(argc==4 || argc==6,"arguments");
    bool look=wstring(argv[1])==L"faces";
    fs::path root=argv[2]; prefix=fs::path(argv[3]).string();
    report=fopen((prefix+".csv").c_str(),"w"); inventory=fopen((prefix+"_items.csv").c_str(),"w");
    require(report && inventory,"output");
    fprintf(report,"room,kind,x,y,z,value,area,object,other,detail\n");
    fprintf(inventory,"room,item,x,y,z,result\n");
    string why;
    for(int i=0;i<2;++i)if(!pack[i].load((root/(i?"deep.trr":"rooms.trr")).c_str(),why))throw runtime_error(why);
    auto plan=get<rm::Plan>("PLAN");
    if(!look) { openPatches(); load_town(root); }
    int start=argc==6?_wtoi(argv[4]):0,end=argc==6?_wtoi(argv[5]):int(pack[0].rooms);
    require(start<end && end<=int(pack[0].rooms),"room range");
    if(look) plant_faces(); else plant_touch();
    for(int i=start;i<end;++i) {
        const auto& p=plan[i]; place=string(p.name,strnlen(p.name,16));
        Tree t; objects.clear();
        auto before=bad;
        mesh(t,i,p,look);
        if(look) faces(t,p); else touch(t,p,i);
        printf("%d %s triangles %zu findings %lld\n",i,place.c_str(),t.f.size(),bad-before); fflush(stdout);
    }
    if(look)density();
    if(start==0) {
        gallery(root,look);
        if(!look) trains();
    }
    for(auto& e:totals) printf("%s %lld\n",e.first.c_str(),e.second);
    printf("findings %lld\n",bad);
    require(!ferror(report) && !ferror(inventory),"writing report");
    if(!look) require(!fclose(patchFile) && !fclose(targetFile) && !fclose(doorFile) && !fclose(exemption),"patch output");
    fclose(report); fclose(inventory);
    return bad?1:0;
} catch(const std::exception& e) { printf("ERROR %s\n",e.what()); return 2; }
