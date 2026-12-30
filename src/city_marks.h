// The shared 200 surface marks. Control thread, city units. For GUNS:
// fight::mark(fight::BulletHole, hit.at, hit.out, 10.f);
// A fixed surface, outward normal. Moving vehicles keep their own damage.
#pragma once
#include <cstdint>

namespace trmod { namespace fight {
enum Mark : uint8_t { BulletHole, Scorch, Spatter, Drop, Pool, Smear };
void mark(Mark kind, const float at[3], const float normal[3], float radius = 10.f);
} }
