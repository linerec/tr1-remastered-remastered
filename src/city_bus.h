// What Lara rides in without driving it: the number 9, and the two trains at the station (tickets: city_rooms_rail.h).
// The number 9: she waits at a pole, reads the timetable, boards at the open door, pays, sits upstairs or
// down, looks out, rings the bell and gets off. city_traffic.h drives it, city_life.h draws it. Control thread, except
// bus_hides_her().
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace trmod { namespace city {
struct Person;
bool bus_aboard();
int bus_slot();                                         // which one of the traffic; -1 none, or it is a train
bool bus_hides_her();                                   // she sits in there: the bus shows, she does not
void bus_before();                                      // ahead of the game's own Lara tick: her keys are for the bus
void bus_after(uint8_t* lara);                          // she goes where it goes
// The action key: a prompt, or the deed. true: it is the bus's, nobody else need ask.
bool bus_key(uint8_t* lara, bool act, std::wstring& prompt);
bool bus_door(float& x, float& z);                      // where that open door is, level coordinates, after bus_key() has said so
bool bus_camera(int* x, int* y, int* z, int* tx, int* ty, int* tz);          // LookAt's, while she rides and a moment after
void bus_riders(std::vector<Person>& out, float ex, float ez);               // whoever else sits in the buses near the eye
std::wstring bus_stop_name(int stop, bool korean);
void bus_test(const char* what);                        // the test channel: who | board | seat 0..7 | outside 0|1 | ring | off | break
} }
