// What the town may ask of the police station and of casualty (city_rooms_care.cpp; laras_home/city/places_care.py makes the
// two rooms: police_desk, casualty). Any thread. Nobody has to call any of it: both houses work by themselves as well.
// Marks for rooms_mark(): police_desk pd_cell (she stands in the open cell), pd_counter (before the counter), pd_step (the
// pavement); casualty cs_bed (the head of the visitors' bed, .72 m high, yaw towards the feet), cs_bedside, cs_step, cs_bay.
#pragma once
#include <cstdint>
#include <string>

namespace trmod { namespace city { namespace care {
bool ready();                                       // the station is there and its cell known: lock_up() will do something
// ---- a night in the cell
void lock_up();                                     // she has been put at pd_cell: the door shuts, her things lie in the sergeant's tray, the evening begins
bool asleep();                                      // she has lain down: time for the black and for the clock
void morning();                                     // keys, the door opens, she walks free
bool returned();                                    // true once: she has signed for her things, or gone without them and he came after her. Nothing here touches her guns
// ---- or a fine. It stays until she comes to the counter, however many days
void fine(int pounds, const std::wstring& what, const std::wstring& ko);
bool fine_paid();                                   // true once
// ---- somebody who was hurt in town lies in the visitors' bed: whoever calls draws him, the room does the rest. An empty name: he is home again
void patient(uint32_t citizen, const std::wstring& name, const std::wstring& what, const std::wstring& ko);
bool visited(uint32_t& citizen);                    // true once each time she has sat with him
// For a test, one word after another (testctl: care lock | morning | state | fine | hurt | home). What it says goes into the log. False: no such word.
bool test(const std::string& word, std::string& says);
} } }
