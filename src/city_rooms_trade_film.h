// Moving pictures of Victory Video: the reel over the counter (three films nobody made) and "The Last Chip", a minute of cut
// paper by Kelvin Orr, which he has put before the film on every cassette he lends. Drawn by the processor, twelve pictures a second.
// Pure: no game, no graphics card, no Windows. Whoever has a television may show it: ask for frame(), hand the picture on.
#pragma once
#include <cstdint>
#include <vector>

namespace trmod { namespace city { namespace film {
enum Reel { Trailers, LastChip };
constexpr int kWide = 320, kHigh = 240;
constexpr double kRate = 12;
double length(int reel);                            // seconds; the trailers go round and round
// RGBA, red in the lowest byte. worn: the marks a cassette gets from being lent, 0 .. 1.
void frame(int reel, double t, float worn, std::vector<uint32_t>& rgba);
// The card that stands at the head of the film she has chosen: its title in capitals, two lines at most (| between them).
void card(const char* title, uint32_t back, double t, std::vector<uint32_t>& rgba);
void snow(double t, std::vector<uint32_t>& rgba);   // nothing in the machine
} } }
