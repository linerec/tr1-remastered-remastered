// What Winston lays on the hall table of the manor: letters, bills, cards, parcels, one or two a morning, by the season and by what she has
// done (laras_home/city/post.txt), and the cards she has posted in Kingsmere herself. Beside the front door, on a small table of its own.
#pragma once
#include <cstdint>
#include <string>

namespace trmod { namespace post {
// Level units: the middle of the table on its floor. It stands with its back to the wall towards +x.
// In the hall, against the panelling left of the front door: the free end of the stories' table (house_doors.h); she stands on its low side of x.
constexpr float kTable[3] = {58268, 2560, 42830}, kHigh = 348;
// ---- control thread, in Home
void tick(float x, float y, float z);                      // once a tick; where she is
bool offered(float x, float y, float z, float yaw, std::wstring& prompt, bool ko);    // she stands before it, and there is something on it
void open();
void count(int& at, int& of);                               // which of them she has before her
bool reading();
void step(int side, bool action, bool back, bool ko);      // while she reads: the next one, or down with it
struct Lying { uint8_t kind = 0; bool read = false; };      // for the pile: post.py's KINDS, 7 her own card
int lying(Lying* out, int room);                            // the topmost first
bool test(const char* cmd);                                 // post morning N | open | next | back | sees
// ---- render thread
void overlay(int width, int height);
} }
