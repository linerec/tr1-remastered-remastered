// The recorder under the lodging's television: there while Lara has a cassette of Victory Video at home (city_rooms_trade.h has
// the film and its words). Without that file, or without a cassette, there is none, and the set has its five channels.
#pragma once
#include <cstdint>
#include <string>

namespace trmod { namespace videotape {
int lent();                                                 // which film she has at home, -1 none; any thread
double length();
// Render thread: the picture of that moment, 320 x 240, red in the low byte, made on a worker of its own and at most a
// twelfth of a second late; null: the film is over, or not a single picture is ready yet (over says which).
const uint32_t* frame(int film, double seconds, bool& over);
std::wstring words(int film, double seconds, bool ko);      // what lies under it; after the end what she makes of it
void saw();
} }
