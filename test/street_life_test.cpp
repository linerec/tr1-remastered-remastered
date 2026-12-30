// No GL, clock, game or sound device. With a city.trc argument check every actual walking line too.
#include "../src/street_hours.h"
#include "../src/street_life.h"
#include "../src/city_net.h"
#include <cstdio>
#include <cstdlib>
#include <new>
#include <fstream>
#include <sstream>

using namespace trmod;
using namespace trmod::highstreet;
static unsigned allocations;
void* operator new(size_t n) {
    ++allocations;
    if (void* p=std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }

static int bad;
static city::File data;
static void check(bool ok, const char* what) {
    if (!ok && ++bad<10) std::printf("FAILED %s\n",what);
}
namespace trmod { namespace city {
void origin(double* o) { o[0]=o[1]=o[2]=0; }
int prop(const char*) { return 0; }
const File* file() { return &data; }
float height(float, float) { return 0; }
int lies(float, float) { return 0; }
unsigned people_look(const char*, uint32_t seed) { return ((seed-71849)/7919); }
uint16_t people_wears(unsigned, uint32_t) { return 0; }
float people_height(unsigned) { return 1.7f; }
} namespace yeargl {
bool ready() { return true; }
int add(const kit::Mesh& m) {
    static int id;
    for (auto i : m.i) check(i<m.v.size(),"mesh index");
    for (const auto& v : m.v) for (float x : v.p) check(std::isfinite(x),"mesh");
    return id++;
}
} }

struct Edge { V3 a,b; };
static std::vector<Edge> zones, paths, lines;
static void streets() {
    std::ifstream q("laras_home/quests/highstreet.quest");
    std::string row;
    while (std::getline(q,row)) {
        std::istringstream s(row);
        std::string key,eq;
        float x,z,u,v;
        if (!(s>>key>>eq>>x>>z)) continue;
        if (key=="area" && s>>u>>v) zones.push_back({uv(x+180,z-488),uv(u+180,v-488)});
        if (key=="way") while (s>>u>>v) {
            paths.push_back({uv(x+180,z-488),uv(u+180,v-488)});
            x=u; z=v;
        }
    }
    check(zones.size()>=18 && paths.size()>25,"mission file");
    size_t n=0,m=0;
    const auto* steps=data.get<traffic::Step>("WPNT",n);
    const auto* ways=data.get<traffic::Way>("WWAY",m);
    for (size_t i=0;i<m;++i) {
        const auto& w=ways[i];
        for (unsigned k=1;k<w.count && w.first+k<n;++k) {
            const auto* a=steps+w.first+k;
            const V3 p=uv(a->x/128.f,a->z/128.f);
            if (flat(p-uv(201,265))<sq(20*B)) lines.push_back({p,uv(a[-1].x/128.f,a[-1].z/128.f)});
        }
    }
    if (data.raw.empty()) {
        // The nearest sections of pavement on a checkout without the town packed.
        lines={{uv(205.3f,271.1f),uv(205.49f,270.12f)},{uv(197.41f,264.26f),uv(198.4f,264.55f)},
               {uv(198.98f,269.34f),uv(197.59f,274.11f)},{uv(199.12f,258.88f),uv(198.78f,255.41f)}};
    } else check(lines.size()>120,"pavements");
}
static float distance(V3 p, const std::vector<Edge>& edges) {
    float best=1e12f;
    for (const auto& e : edges) {
        const V3 d=e.b-e.a;
        best=std::min(best,flat(p-lerp(e.a,e.b,clip(dot(p-e.a,d)/std::max(1.f,flat(d))))));
    }
    return std::sqrt(best);
}
static void free_at(int id,V3 p) {
    static bool told[64] = {};
    if (told[id]) return;
    float d=distance(p,paths), w=distance(p,lines);
    for (auto e : zones) {
        V3 a=e.a,b=e.b;
        d=std::min(d,std::sqrt(sq(std::clamp(p.x,a.x,b.x)-p.x)+sq(std::clamp(p.z,a.z,b.z)-p.z)));
    }
    const V3 mirror{p.x,0,536*B-p.z};
    float other=distance(mirror,paths);
    for (auto e : zones) {
        const V3 a=e.a,b=e.b;
        other=std::min(other,std::sqrt(sq(std::clamp(mirror.x,a.x,b.x)-mirror.x)+sq(std::clamp(mirror.z,a.z,b.z)-mirror.z)));
    }
    size_t n=0;
    const auto* surface=data.get<uint8_t>("SURF",n);
    const int index=int(p.x/256)*2048+int(p.z/256);
    const int at=size_t(index)<n ? surface[index] : 0;
    if ((at&16) || w<165 || d<155 || other<125) {
        std::printf("actor %d at %.3f %.3f: quest %.1f, walker %.1f, reflected %.1f, surface %d\n",id,p.x/B,p.z/B,d,w,other,at);
        told[id]=true;
        check(false,"clearance");
    }
}
int wmain(int argc, wchar_t** argv) {
    std::string why;
    if (argc>1 && !data.load(argv[1],why)) return 2;
    streets();
    for (int day=0;day<365;++day) {
        const bool trades=almanac::date(day).weekday!=6 && !year::holiday(day);
        check(Hours(day,7.5f,0,0).on[Milk]==trades,"milk");
        check(Hours(day,8.5f,0,0).on[Open]==trades,"opening");
        check(Hours(day,17.25f,0,0).on[Post]==trades,"collection");
        check(Hours(day,17.5f,0,0).on[Shut]==trades,"closing");
        check(Hours(day,9,0,0).on[Van]==trades && !Hours(day,12,0,0).on[Van],"delivery");
        check(!Hours(day,12,.6f,.8f).on[Tables],"rain");
    }
    for (const auto& a : patches) {
        Flight f;
        check(f.startle(4,true) && !f.startle(6,true),"flush");
        check(flat(f.perch(a)-a.b)<1,"settle");
        for (int i=0;i<=600;++i) {
            const V3 p=circuit(a.a,a.b,i/600.f,7);
            check(std::isfinite(dot(p,p)) && p.y>-.01f,"circuit");
            if (i==0 || i==600) check(flat(p-(i ? a.b : a.a))<1,"land");
        }
        check(f.startle(68,true) && flat(f.perch(a)-a.a)<1,"return");
    }
    static bool occupied=false;
    highstreet::open([](V3,float) { return occupied; });
    city::View v;
    v.rows[3]=201*B; v.rows[11]=268*B;
    v.rows[0]=v.rows[10]=1; v.rows[5]=-1;
    std::vector<city::Moving> cars;
    std::vector<city::Person> folk;
    cars.reserve(16); folk.reserve(100);
    const auto frame=[&] {
        folk.clear(); cars.clear();
        highstreet::draw(v,{patches[0].a,true},2,nullptr,folk,cars);
        highstreet::join(folk);
    };
    v.day=160;
    frame();
    int queued=0;
    for (const auto& q : folk) if (q.look>=14 && q.look<=18) ++queued;
    check(queued==5,"lunch queue");
    const unsigned before=allocations;
    size_t most=0;
    for (float h : {7.5f,8.45f,8.5f,8.55f,10.f,12.f,16.f,17.25f,17.5f,17.65f,19.f,23.f}) {
        v.hour=h;
        for (int k=0;k<460;++k) {
            v.seconds=h*600+k*.05;
            v.wind=k/460.f;
            v.rain=k>370 ? .55f : 0;
            frame();
            most=std::max(most,highstreet::items().size());
            for (const auto& item : highstreet::items()) {
                for (const auto& r : item.m) for (float x : r) check(std::isfinite(x),"pose");
                for (float x : item.tint) check(std::isfinite(x),"tint");
            }
            for (const auto& p : folk) {
                check(p.now.act<city::kActs && std::isfinite(p.now.yaw+p.now.walked+p.now.since),"act");
                for (const auto& q : folk) if (q.look<p.look) {
                    static bool warned[64][64] = {};
                    if (sq(p.now.p[0]-q.now.p[0])+sq(p.now.p[2]-q.now.p[2])<sq(171) && !warned[p.look][q.look]) {
                        std::printf("overlap %d %d at %.3f %.3f\n",p.look,q.look,p.now.p[0]/B,p.now.p[2]/B);
                        warned[p.look][q.look]=true;
                        check(false,"actors");
                    }
                }
                free_at(p.look,{p.now.p[0],p.now.p[1],p.now.p[2]});
            }
        }
    }
    // A gunshot reaches farther than running. At equal time no second sound is sent.
    static int wings=0;
    const auto listen=[](const char* name, const float*, float gain) {
        if (std::strcmp(name,"wings")==0 && gain>0) ++wings;
    };
    v.seconds=10; v.hour=12; v.rain=0;
    folk.clear();
    const Visitor still{patches[0].a+V3{2500,0,0},false};
    highstreet::draw(v,still,12,listen,folk,cars);
    check(wings==0,"standing");
    highstreet::shot();
    highstreet::draw(v,still,12,listen,folk,cars);
    const int heard=wings;
    highstreet::draw(v,still,12,listen,folk,cars);
    check(heard>0 && heard==wings,"wings once");
    v.seconds+=60;
    highstreet::draw(v,still,12,listen,folk,cars);
    const auto size=highstreet::items().size();
    double sum=0;
    for (const auto& q : highstreet::items()) sum+=q.m[1][3];
    v.rows[3]=100*B; frame();
    v.rows[3]=201*B;
    highstreet::draw(v,still,12,listen,folk,cars);
    double again=0;
    for (const auto& q : highstreet::items()) again+=q.m[1][3];
    check(sum==again && size==highstreet::items().size(),"same moment after leaving");
    v.rows[3]=100*B; frame();
    check(highstreet::items().empty() && folk.empty() && cars.empty(),"away");
    occupied=true;
    v.rows[3]=201*B; v.seconds+=60;
    frame();
    check(folk.empty() && cars.empty(),"yield to yearly events");
    check(allocations==before,"frame allocation");
    std::printf("RESULT %s, %zu walker edges, %zu zones, %zu legs, %zu peak items, %u allocations\n",
        bad ? "FAIL" : "ALL PASS",lines.size(),zones.size(),paths.size(),most,allocations-before);
    return bad ? 1 : 0;
}
