// Kingsmere. Only the control thread writes shots. The overlay reads the spread, the renderer takes a copy of the chips.
#pragma once
#include "city_fight.h"

namespace trmod {
namespace cityphys { struct Ray; }
namespace minds { struct Now; struct World; struct Move; }
namespace fight {
float pistol_lift(uint32_t id); // BODY: current pitch impulse for both wrists, radians
void streets(const minds::World* world, const minds::Now* now);
bool in_town();
bool aim(float level[3]);                       // the point for the arms, level units, y down
void fired(int weapon, const float muzzle[3], const float dir[3], bool left);
int spread(int size);                           // extra pixels between the dot and each bar
int material(cityphys::Ray& surface);

minds::Move move(int slot,double minute);
bool where(int32_t at,float& x,float& z);
enum { Stucco=29, Crazed=30 };
void gun_sheet(bool loaded);
struct Fleck { float p[3], kind, axis[3], width, rgb[3], alpha, age, time, random, spin; };
int fragments(Fleck* list, int room, float shot[4], float panes[][4], int* dark);
}
namespace mindplay { bool outbreak_hit(const fight::Hit&, const float*); }
namespace city {
// BANG
void begin_shot(int weapon);
void end_shot(int weapon, bool fired, bool left);
void other_shot(fight::Gun gun, const float* p);
void gun_fronts(const struct File& file);
int traffic_ray(const float*, const float*, float&);
int puncture(int slot, const float*, const float*);
int car_round(int thing, const float*, const float*, const struct CarPose* moving = nullptr);
}
}
