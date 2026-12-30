// cl /std:c++17 /O2 /MT /W4 /EHsc test/city_loose_test.cpp src/city_physics.cpp /external:Ilib/jolt /external:W0 build/jolt.lib
// Synthetic yard, real city floor queries, wall sweep, prop integrator and publication.
#include <chrono>
#include <cstdio>
#include "../src/city_loose.cpp"

namespace trmod {
namespace city {
static std::array<int16_t,129*129> groundHeights{};
static std::array<uint8_t,256*256> paving{};
static constexpr float centre = 16384, wall = centre+600;
static const float strip[] = {centre-1500,wall+10,centre+1500,wall+10,10,-100,1800,0};
static std::vector<Thing> sacks;
static const loose::Row kind = {0,0,105,0,3.2f,-1};
const void* section(const char* tag, size_t& n) {
    if (!strcmp(tag,"HGHT")) { n = sizeof(groundHeights); return groundHeights.data(); }
    if (!strcmp(tag,"SURF")) { n = sizeof(paving); return paving.data(); }
    if (!strcmp(tag,"WALL")) { n = sizeof(strip); return strip; }
    if (!strcmp(tag,"THNG")) { n = sacks.size()*sizeof(Thing); return sacks.data(); }
    if (!strcmp(tag,"LOOS")) { n = sizeof(kind); return &kind; }
    n = 0; return nullptr;
}
void add(float x,float y,float z) {
    Thing t{};
    t.p[0] = centre+x; t.p[1] = y; t.p[2] = centre+z;
    t.scale = 4096; t.reach = 30000;
    sacks.push_back(t);
}
unsigned first_prop() { return 0; }
void hide(unsigned,bool) {}
int lies(float,float) { return 0; }
namespace over { bool standing() { return false; } }
int life_round(float,float,float,float,CarPose*,int) { return 0; }
int life_bodies(float,float,float,float,crowd::Body*,int) { return 0; }
}
namespace citysound { bool play(const char*,const float[3],float,float) { return true; } }
namespace trifle { void clatter(float,float,float,bool) {} }
}

int main() {
    using namespace trmod;
    using namespace loose;
    using city::centre;
    std::string why;
    if (!cityphys::load(city::section,why)) { std::printf("%s\n",why.c_str()); return 2; }
    // Five below and four in their hollows. The back two are against a thin garden wall.
    for (int i : {-1,1}) for (int j : {-1,1}) city::add(i*150.f,0,j*150.f);
    city::add(0,0,0);
    for (int i : {-1,1}) {
        city::add(i*150.f,147.f,0);
        city::add(0,147.f,i*150.f);
    }
    float foot[] = {centre-102,0,centre-150-201-4*tick};
    step(foot,0,true,false);
    foot[2] += 4*tick;
    int last = 0;
    float low = 0, nearest = 1e6f, lost = 0, farthest = 0;
    for (int n = 0; n < 180; ++n) {
        step(foot,0,true,false);
        if (!g.awake.empty()) last = n+1;
        for (int k = 0; k < 9; ++k) {
            const auto& a = g.items[k];
            low = (std::min)(low,-a.b.p.y-a.m.radius);
            nearest = (std::min)(nearest,city::wall-a.b.p.z-a.m.radius);
            lost = (std::max)(lost,a.b.p.y-a.home.y);
            farthest = (std::max)(farthest,norm(a.b.p-a.home));
        }
    }
    bool ok = g.awake.empty() && last < 180 && low >= -.01f && nearest >= -.01f && lost > 60 && farthest > 100;
    std::printf("9 bags at 4 m/s: %zu moved, last active tick %d (%.3f s), awake %zu, floor min %.3f, wall gap min %.3f, top fell %.1f, travel %.1f units\n",
        g.changed.size(),last,last/30.,g.awake.size(),low,nearest,lost,farthest);
    shut();
    city::sacks.clear();
    for (int i = 0; i < 48; ++i) city::add((i%8-4)*245.f,0,(i/8-8)*245.f);
    step(foot,0,false,false);
    for (int i = 0; i < 48; ++i) kick(i,{float(i%4)*3-5,-22.f,float(40+i%5)},false);
    using Clock = std::chrono::steady_clock;
    double total = 0, peak = 0;
    int samples = 0;
    while (g.awake.size() == 48 && samples < 90) {
        const auto begin = Clock::now();
        step(foot,0,false,false);
        const double ms = std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
        total += ms; peak = (std::max)(peak,ms); ++samples;
    }
    std::printf("48 awake: %d control steps mean %.4f ms peak %.4f ms\n",samples,total/(std::max)(1,samples),peak);
    ok = ok && samples > 10 && total < .3*samples;
    shut();
    cityphys::close();
    return ok ? 0 : 1;
}
