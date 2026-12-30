// What the town's drawing asks of the parts that are not in the stage: no shots are fired here, and it is always the same day.
#include "../../src/city_gunplay.h"
#include "../../src/city_gl.h"
#include "../../src/year.h"
namespace trmod {
namespace fight { void gun_sheet(bool) {} int fragments(Fleck*, int, float*, float (*)[4], int*) { return 0; } }
namespace city { struct File; void gun_fronts(const File&) {} }
namespace year { int today() { return 171; } float hour() { return 13.f; } }
}
