// The three rides at Kingsmere. City units, y up. Only draw and passengers
// read the published picture. All other calls except organ are on control.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "city_walls.h"

namespace trmod {
namespace city { struct Moving; struct Person; namespace climb { struct Hold; struct Grip; struct Point; } }
namespace rides {
struct Tick {
    float x, y, z, yaw, hour;
    int day;
    bool free, air, jump;
    bool carried = false, lock = false, flourish = false;
};
void step(Tick& tick);
void control(uint8_t* item, bool free);
bool offer(bool use, bool korean, std::wstring& words);
bool aboard();
float dark();
struct Pose { const char* clip; float frame; int hips; bool astride; };
Pose pose();
const uint32_t* motion();
void passengers(std::vector<city::Person>& out);
using Solid = cityphys::walls::Outline;
using Visit = void (*)(void*, const Solid&);
#if defined(WITH_RIDES) || defined(RIDES_VIEW)
bool draw(std::vector<city::Moving>& out, float hour, double seconds, float ex, float ez);
float organ(const float* p);    // negative outside the roundabout
void near_by(float x0,float z0,float x1,float z1,float low,float high,void* state,Visit visit);
#else
// Offline sound and physics tests, and viewers built without the rides.
inline float organ(const float*) { return -1; }
inline bool draw(std::vector<city::Moving>&,float,double,float,float) { return false; }
inline void near_by(float,float,float,float,float,float,void*,Visit) {}
#endif
template<class F>
void visit(float x0,float z0,float x1,float z1,float low,float high,F fn) {
    near_by(x0,z0,x1,z1,low,high,&fn,[](void* p,const Solid& o){ (*static_cast<F*>(p))(o); });
}
int holds(city::climb::Point p, city::climb::Hold* h, int room);
void follow(city::climb::Grip& g, city::climb::Point& p);
} }
