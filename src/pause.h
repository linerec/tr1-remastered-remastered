// What she does of her own accord when she is left standing: the dust off her hands after a climb, the water off her arms, a look over the edge.
#pragma once
#include <cstdint>
namespace trmod { namespace pause {
void step(uint8_t* item, bool allowed);     // once a tick, after everything else that may want her
bool busy();
// Who has news for her calls these; without the game (the offline viewers) nobody listens.
struct Ears { void (*glad)() = nullptr; void (*hailed)(float x, float y, float z, float yaw) = nullptr; };
inline Ears& ears() { static Ears e; return e; }
inline void glad() { if (ears().glad) ears().glad(); }                              // a long way or a feat is done
inline void hailed(float x, float y, float z, float yaw) { if (ears().hailed) ears().hailed(x, y, z, yaw); }     // somebody of the town waves (city units)
} }
