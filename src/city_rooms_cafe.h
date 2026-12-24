// The Copper Kettle, for whoever stages something in it (the commission): its corner with the family table can be kept free,
// the house can be made to hold its breath, and the ceiling leaks on a word. Marks: laras_home/city/places_cafe.py.
#pragma once

namespace trmod { namespace city { namespace cafe {
// ---- for the story; any thread, any time, also before she is there
// The left arm of the room (x < -1.4 m: family table, second table, window tables, the whole box for cameras) is spoken for.
// Who sits there takes another table on his own feet, nobody new is shown to one. at_once: they already sit elsewhere, or
// are gone: for a cut.
void reserve(bool on, bool at_once = false);
// Len stays at his place behind the counter and looks into the room, nobody comes, goes, or gets up, crockery and radio
// keep down, the key has no other business in here. It ends by itself when she is far from the house.
void hush(bool on);
// He waits up: the door is unlocked, the lamps are on and Len is behind his counter at any hour, for as long as this holds.
// For an errand that may be begun at midnight; without it the house keeps its hours (weekdays 7 to 20, Saturday 8, Sunday 9 to 18).
void wait_up(bool on);
// One drop, now. It falls for 0.86 s; then the bucket says plink. While the house is hushed there are no others.
void drip();
constexpr float kFall = .86f;

// ---- for the room itself
bool reserved();
bool hushed();
bool waiting();
bool cleared();                                     // reserved with at_once, asked for the first time since
inline bool corner(float x) { return x < -1.4f; }   // metres of the room
} } }
