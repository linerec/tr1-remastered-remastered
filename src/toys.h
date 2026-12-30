// JOY toys. Positions, velocities and widths on disk in city units (y up).
// Tick velocities per 30 Hz step. Toy::v uses metres, seconds and degrees.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace trmod {
namespace city { struct Moving; namespace climb { struct Hold; struct Point; struct Grip; } }
namespace cityphys { namespace walls { struct Outline; } }
namespace toys {
enum Kind { CHUTE, SPRING, LIFT, SWING, TILT, SPIN, BELT, SOFT, WIND, BREAK, SWITCH, WAY };
enum Flag { COVERED=1, CALLED=2, WET=4, SOUND=8, KEPT=16, NIGHT=32, DAILY=64, BYDAY=256, SKIRT=512, SEAT=1024, CABLE=32768 }; // CABLE: a cabin's floor or roof (ropeway.h). v[6] seconds ahead, v[7] metres under the rope, v[8] which cabin
struct Toy {
    char name[20];
    uint16_t kind, flags;
    uint32_t first, count;
    int32_t prop, props, link;
    float hour[2], v[10];
    uint32_t pad;
};
struct Tpt { float p[3], w; };
struct Gap { char name[20]; uint32_t text; uint16_t zones, flags; float seconds; uint32_t first; };
static_assert(sizeof(Toy)==96 && sizeof(Tpt)==16 && sizeof(Gap)==36, "toykit.py");
using Sections = const void* (*)(const char*,size_t&);
struct Table {
    const Toy* row = nullptr;
    const Tpt* point = nullptr;
    size_t count = 0, points = 0;
    bool bind(Sections get) {
        *this = {};
        if (!get) return false;
        size_t a=0,b=0,c=0;
        const auto* r=static_cast<const Toy*>(get("TOYS",a));
        if (!r || !a || a%96) return false;
        const auto* p=static_cast<const Tpt*>(get("TPTS",b));
        get("THNG",c);
        if (!p || b%16) return false;
        for (size_t i=0;i<a/96;++i) {
            const Toy& t=r[i];
            if (!std::memchr(t.name,0,20) || t.kind>WAY || t.count<2 || size_t(t.first)+t.count>b/16 ||
                t.link < -1 || (t.link>=0 && size_t(t.link)>=a/96) ||
                (t.props>0 && (t.prop<0 || size_t(t.prop)+t.props>c/32))) return false;
            if ((t.kind==SPRING || t.kind==BREAK) && (t.count<3 || t.count>8)) return false;
            for (float v:t.v) if (!std::isfinite(v)) return false;
            for (float h:t.hour) if (!std::isfinite(h)) return false;
            for (uint32_t j=0;j<t.count;++j) {
                const auto& q=p[t.first+j];
                for (float x:q.p) if (!std::isfinite(x)) return false;
                if (!std::isfinite(q.w) || (t.kind==LIFT && j && q.w<=p[t.first+j-1].w)) return false;
            }
        }
        row=r; point=p; count=a/96; points=b/16;
        return true;
    }
};
struct P { float x=0,y=0,z=0; };
// Native airborne gravity is six units per tick. Account for the first gravity step.
inline float throw_speed(float metres) { return 3+sqrtf(5208*fmaxf(0,metres)); }
struct Tick {
    P p, v, face{0,0,1}, stick;
    float side=0;
    bool air=false, jump=false, action=false, wet=false, free=true;
    int row=-1;
    bool driven=false, launch=false;
};
void load(Sections get);
void advance(P focus,double seconds,float hour,int day);
void step(Tick& tick);
void floor(float x,float y,float z,bool air,float& best);
bool carry(P& feet);
float carried(); // up, in the last step, with the lift under Lara
bool walker(float& x,float& y,float& z,float wasY,unsigned citizen=~0u,float dx=0,float dz=0); // JOY folk // JOY mend2
bool look(float x,float y,float z,float* target);
struct Berth { float x,z,fx,fz,hw,hd; };
int berths(Berth* out,int room,float (*ground)(float,float));
bool start(const char* name);
bool busy();
void before(uint8_t* item,bool free);
void after(uint8_t* item,bool free);
void draw(std::vector<city::Moving>& out,float hour,double seconds,float x,float z);
int holds(city::climb::Point p,city::climb::Hold* out,int room);
bool carries(float x,float y,float z);       // a cabin's leaning floor or roof is right there
bool edges(int outline);     // the outline's rim is one of holds(), and goes where the thing goes: not to be taken for a fixed one
void follow(city::climb::Grip& g,city::climb::Point& p);
using Visit = void (*)(void*,const cityphys::walls::Outline&);
void nearby(float x0,float z0,float x1,float z1,float low,float high,void* ctx,Visit fn);
template<class F> void visit(float x0,float z0,float x1,float z1,float low,float high,F fn) {
    nearby(x0,z0,x1,z1,low,high,&fn,[](void* p,const cityphys::walls::Outline& o){ (*static_cast<F*>(p))(o); });
}
} }
