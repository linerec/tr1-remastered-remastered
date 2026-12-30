// Kingsmere in play: what is solid stops Lara, cars and the camera, and what is loose flies (city_physics.h behind it).
// Level coordinates, y down. Control thread unless said otherwise.
#pragma once
#include <cstddef>
#include <cstdint>

namespace trmod { namespace city {
void hill_rooms(bool open);            // JOY grid
void before_lara();                     // ahead of the game's own Lara tick: where she stood
void after_lara();                      // after it and all mods: walls, then the physics' step
void native_lara(void (__fastcall* control)(uintptr_t), uintptr_t arg);
void shut_off(bool on);                 // Kingsmere cannot be drawn on this PC: its ground is a wall, the road ends before it
// What carries her feet above the street, while the engine asks for the floor under her: a car, a bench, a garden wall.
// Level coordinates; `floor` is what the ground says, the answer that or something higher. Control thread.
int her_floor(int x, int z, int floor);
bool her_move();                                    // is it her own turn to move? Then the rock between two rooms is a wall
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
// The camera, kept out of walls. her: the middle of her; the lens and the point it looks at move together, never one round the other.
void eye(const double her[3], int& x, int& y, int& z, int& tx, int& ty, int& tz);
bool she_is_in_the_way();               // no room behind her: the lens stands at her shoulder, and she is not drawn
void seen_from(int x, int y, int z);    // the camera of somebody who keeps out of them himself (city_bus.cpp)
struct View;
// The light on Lara for the game's own shaders, once she is in the city: r g b, then 1; the last 0 elsewhere. Render thread.
void light_her(const View& v);
const float* her_light();                            // [3]: 0 not in the city, 1 in its streets, 2 in one of its rooms
const float* her_lean();                             // in a room: where its light comes from, city axes
// Rooms inside the houses know their own: false when the point is in none.
using RoomLight = bool (*)(const float at[3], float* rgb, float* lean);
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
void gun_mix(int16_t* stereo, size_t frames, bool enabled); // BANG
void level_shot(uint8_t* item); // BANG
void ears_tape(int seconds);            // test channel: what the loudspeakers get, to a file beside the DLL
void ear(int seconds,const char* name); // BANG
bool ears_own();                        // any thread: Home has a sound of its own now, and the stand-ins of home.sound may rest
void mix(int16_t* stereo, size_t frames, bool on);          // the audio thread: adds the city to a buffer
void taped(const int16_t* stereo, size_t frames);       // the audio thread, last of all: for ears_tape()
} }
