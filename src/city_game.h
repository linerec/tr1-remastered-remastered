// Kingsmere in play: what is solid stops Lara, cars and the camera, and what is loose flies (city_physics.h behind it).
// Level coordinates, y down. Control thread unless said otherwise.
#pragma once
#include <cstddef>
#include <cstdint>

namespace trmod { namespace city {
void before_lara();                     // ahead of the game's own Lara tick: where she stood
void after_lara();                      // after it and all mods: walls, then the physics' step
void shut_off(bool on);                 // Kingsmere cannot be drawn on this PC: its ground is a wall, the road ends before it
// What carries her feet above the street, while the engine asks for the floor under her: a car, a bench, a garden wall.
// Level coordinates; `floor` is what the ground says, the answer that or something higher. Control thread.
int her_floor(int x, int z, int floor);
// A car, a bike: its own simulation has moved it from (x0, y0, z0, yaw0). Corrected in place.
struct Ride {
    float x0, y0, z0, yaw0;
    float *x, *y, *z, *yaw, *vx, *vz, *speed, *yaw_rate;
    float half_width, front, rear, height, mass;
    int who;
};
struct Knock { float dv = 0, nx = 0, nz = 0, lx = 0, lz = 0; bool solid = false; };   // speed lost; normal towards the thing; where on the car
Knock ride(const Ride& r);
bool open_spot(float x, float y, float z);       // one could stand there upright and touch nothing (free_spot: one would not be stuck)
bool free_spot(float x, float y, float z);   // room for somebody to stand
void eye(int tx, int ty, int tz, int& x, int& y, int& z);   // the camera, kept out of walls
void seen_from(int x, int y, int z);    // the camera of somebody who keeps out of them himself (city_bus.cpp)
struct View;
// The light on Lara for the game's own shaders, once she is in the city: r g b, then 1; the last 0 elsewhere. Render thread.
void light_her(const View& v);
const float* her_light();
// Rooms inside the houses know their own: false when the point is in none.
using RoomLight = bool (*)(const float at[3], float* rgb);
void room_light(RoomLight f);
float shelter();                        // 0 the camera is under the open sky .. 1 a roof is over it; any thread
void draw_hers();                           // render thread: her cars alone (View.only)
bool cars_near(float x, float z, float blocks);     // does one of them stand or drive within so many blocks of there (city_cars.cpp)
void draw_loose(const View& v);         // render thread, before draw()
void shut();                            // before close()
// city_ears.cpp: what it sounds like
void ears_install();                    // Lara's steps become the ground's
void her_install();                     // she is not in the picture while she sits in the bus or a room's thing has her eyes
unsigned ears_soles();                  // how many steps of hers the engine has let us hear; control thread
void listen();                          // control thread, once a step, after after_lara()
void ears_tape(int seconds);            // test channel: what the loudspeakers get, to a file beside the DLL
bool ears_own();                        // any thread: Home has a sound of its own now, and the stand-ins of home.sound may rest
void mix(int16_t* stereo, size_t frames, bool on);          // the audio thread: adds the city to a buffer
void taped(const int16_t* stereo, size_t frames);       // the audio thread, last of all: for ears_tape()
} }
