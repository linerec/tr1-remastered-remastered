// The lock between the sea and the long dock: two pairs of gates that turn on their posts, the current, the signals.
// Level units, y down (x, z of the town's things + 180 and - 488 blocks: the tp axes).
#pragma once
#include <string>
#include <vector>

namespace trmod { namespace city { struct Moving; } }
namespace trmod { namespace lock {
struct Leaf {
    float ax, az, bx, bz;      // from the post to the free end, on the middle line
    float half;                // half its thickness
    float top, low;            // y of its upper edge and its foot
    float va[2], vb[2];        // how fast the two ends move, units a tick (x, z)
};
constexpr int kLeaves = 4;     // sea side north, south; dock side north, south
int leaves(Leaf out[kLeaves]);                 // as they stand now; the control thread's
bool current(float x, float z, float v[2]);    // the stream through an open lock, units a tick; false outside it
void tick(unsigned char* lara);                // once a control step
void boat_at(float x, float z, float vx, float vz, bool aboard);       // from the boat, once a control step
bool begin_bet();                              // she crosses the line of the yellow buoys (boat): the horn, the sea gates begin to shut
bool shut();                                   // the sea pair is shut
bool inside();                                 // the boat lies between the pairs or in the dock behind them
void ask(bool open);                           // a test: stand open, or shut
void draw(std::vector<city::Moving>& items, float x, float z, double seconds);      // render thread, town axes
std::string state();
} }
