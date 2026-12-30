#pragma once
#include <cstdint>

namespace trmod::city::beasts {
enum Kind : uint8_t { Rat, Coat, Brolly, Fish, Inspector, kKinds };
struct World { int room; float her[3], yaw; bool light; float lamp[3], lampReach; float water; float dt;
               bool (*wall)(const float a[3], const float b[3]); float (*floor)(float x, float y, float z); };   // room metres
void enter(int room, const char* name); void leave(); void wake(Kind, int n, const float at[3], float yaw,int group=0); void calm(Kind);
struct Body { Kind kind; int n; float p[3], radius, height; bool solid; }; // base, room metres
void step(const World&); int bodies(Body* out, int most);
bool hit(const float from[3], const float dir[3], float reach, int damage);
void draw();    // render thread, beside people_draw()
int alive(); bool facing();

// Optional control thread hooks. Radians from +z towards +x. light = room lit,
// lampReach = 0 when lowered. A shot (even a miss) is a noise.
struct Hooks {
    void (*hurt)(int points, const char* by, const float at[3], const float push[3]) = nullptr;
    void (*event)(const char* cue, const float at[3]) = nullptr;
    bool (*lit)(const float at[3]) = nullptr;       // local live lamps
    bool (*seen)(const float at[3]) = nullptr;      // in the view, before occlusion
    bool (*rail)(const float at[3]) = nullptr;      // on powered rail
    bool (*deep)(const float at[3]) = nullptr;      // water here, in addition to level
    bool quiet = false, five = false;
};
void hooks(const Hooks&);
void noise(const float at[3]);
void signal(const float at[3]);   // flash in this room only
int rounds(); bool finished();
bool held(float jaw[3]);                       // while the fish has her
}
