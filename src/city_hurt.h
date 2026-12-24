// What Kingsmere's vehicles have been through: dents, broken panes and lamps, doors that came off. It belongs to the
// thing (its row in THNG), so it stays with a car on its way from the traffic to the kerb, to Lara and back again.
// city_cars.cpp says what a blow does to which car; city_shaders.h shows it.
#pragma once
#include <cstdint>

namespace trmod { namespace city {
constexpr int kDents = 8, kHurtRows = 255;
enum Broken : uint32_t {                // two bits a pane: 1 crazed, 2 gone
    PaneFront = 1, PaneRear = 1 << 2, PaneLeftFront = 1 << 4, PaneLeftRear = 1 << 6, PaneRightFront = 1 << 8, PaneRightRear = 1 << 10,
    LampFrontLeft = 1 << 12, LampFrontRight = 1 << 13, LampRearLeft = 1 << 14, LampRearRight = 1 << 15,
    PartOff = 1 << 16                   // shifted left by the part's role in CARP, 1 to 6
};
// Level units in the car's own axes: x to the left, y up, z ahead, from the ground under its middle. way: unit, into the car.
struct Dent { float at[3] = {}, way[3] = {}, depth = 0, reach = 0; };
struct Hurt { Dent dent[kDents]; int dents = 0; uint32_t broken = 0; };

// Any thread; the changes come from the control thread.
void hurt_dent(int thing, const Dent& d);           // at the same place again: the deeper of the two
uint32_t hurt_break(int thing, uint32_t bits);      // what of it was whole until now
bool hurt(int thing, Hurt& out);                    // false: nothing has happened to it
void hurt_clear();
void hurt_forget(int thing);                        // mended, or another car by now

// For the shader, one frame's: a row for each part that shows damage. Render thread.
struct HurtRow { float at[3], split; uint32_t broken, dents, pad[2]; float dent[kDents][4], way[kDents][4]; };
static_assert(sizeof(HurtRow) == 288, "Hurt in city_shaders.h");
void hurt_rows_begin();
unsigned hurt_row(const Hurt& h, const float at[3], float split);   // its number, for bits 24 to 31 of Moving::flags; 0 none left
const HurtRow* hurt_rows(unsigned& n);
} }
