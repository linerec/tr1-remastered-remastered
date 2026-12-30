#pragma once
#include <cstdint>
namespace trmod::citymix { struct Scene; class Bank; }
namespace trmod::city { struct View; }
namespace trmod::boat {
// Positions in level units, y down. Velocity is per control tick. Yaw in radians.
struct Now { bool aboard; float p[3],v[3],yaw; };
bool now(Now&);
void lend();
bool lent();
void carry(bool lamps);
bool riding();
void tick(uint8_t* item,float throttle,float steer);
void leave();
const wchar_t* offer(uint8_t* item,bool act,bool korean);
void draw(const city::View&);
void close_gl();
void mix(citymix::Scene&,const citymix::Bank&);
int test(const char* command); // number of control ticks requested
}
