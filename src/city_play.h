// Street play. The control step makes a small list for the year's pass. City units, y up.
#pragma once
#include <cstdint>
#include <vector>

namespace trmod {
namespace yearplace { struct Rope; }
namespace yeargl { struct Item; struct Glow; }
namespace city {
struct Moving;
struct Person;
struct View;
namespace playground {
struct Grip { int kind = -1, row = -1; float height = 0; bool pull = false, bounce = false; };
void clotheslines(const std::vector<yearplace::Rope>& runs);
void climbing(Grip grip);                          // for the next step only
void step(uint8_t* item, const float at[3], float yaw, bool busy);
bool occasion(const char* name);
bool camera(int& x, int& y, int& z, int& tx, int& ty, int& tz);
float clock_offset();
void calls(float x, float y, float z);
void leave();
void support(float x, float z, float feet, float& floor);
void shut();
void draw(const int* models, std::vector<yeargl::Item>& items, std::vector<yeargl::Glow>& lights,
          std::vector<Moving>& props, std::vector<Person>& people);
#ifdef CITY_PLAY_VIEW
void preview(const char* name, int tick, const View& v, int row);
#endif
}
}
}
