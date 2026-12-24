// A cassette of Victory Video that Lara has taken home (city_rooms_trade_video.inl lends it), for whoever owns a television.
// Any thread. It holds as long as the game runs: no save knows of it.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace trmod { namespace city { namespace tapes {
struct Lent { int film = -1, day = 0; bool seen = false; };       // film: -1 none; day: of 1997, when it went over the counter
Lent lent();
void lend(int film, int day);
void saw();                                         // it has run to its end somewhere
void back();                                        // it lies on Kelvin's counter again
std::wstring name(int film, bool ko);
// What such a cassette shows, seconds after the key: first "The Last Chip", which Kelvin puts at the head of every tape, then the card
// of the film itself. 320 x 240, red in the low byte; false when it is over. Takes a few milliseconds: not on the control thread.
double length();
bool picture(int film, double seconds, std::vector<uint32_t>& rgba);
// A line to lay under it, and from which second; empty: none. verdict(): what she makes of the film.
std::wstring caption(double seconds, bool ko);
std::wstring verdict(int film, bool ko);
} } }
