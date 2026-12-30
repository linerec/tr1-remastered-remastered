// Control thread. Speeds in metres per second, heights in metres.
// Collect each tick's contacts before publishing the town's scene.
#pragma once
#include <atomic>
#include <cstdint>

namespace trmod {
namespace citymix { class Bank; struct Scene; }
namespace city { namespace over { struct Motion; } namespace climb { struct Motion; } }
namespace toys { struct Toy; }
namespace feelsound {
inline std::atomic<int> setting{2};
enum Surface { Car=100, Slate, Rail };
void bind(const citymix::Bank* bank);
bool active();
void mix(citymix::Scene& scene,const float* ear=nullptr,const float* look=nullptr);
void glide(float speed); // JOY winter
void brake(int matter,float speed);
void jump();
void air(float speed);
void roll();
bool foot(int matter,float weight,bool natural=false);
bool land(int matter,float height);
bool palm(int matter,float force);
bool vault(const city::over::Motion& motion,unsigned held);
bool climb(const city::climb::Motion& motion,int previous,int matter,bool contact);
const char* fallback(const toys::Toy& machine,int event);
bool toy(const toys::Toy& machine,int event,float force,const float* at=nullptr);
void ride(const toys::Toy& machine,float speed,bool release);
bool reply(const char* original,float force,const float* at=nullptr);
void found(bool big);
} }
