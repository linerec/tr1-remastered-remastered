// The closed line. Control thread, names of k.work rows, unique across the line.
// set starts a stroke (0 to 1 takes the row's seconds). at is the present fraction.
// Call push once per tick while she leans: advances one tick towards 1 and stops.
// level is the water surface in room metres. Unknown names are harmless and read as zero.
#pragma once

namespace trmod { namespace city { namespace wild {
void set(const char* name, float target);
float at(const char* name);
void roll(const char* name, float angle);   // about its own axle: the wheel she turns once it is on
void push(const char* name);
float level(const char* name);
bool here();                         // she is in a kc_ room
bool diving();                       // engine underwater state in a closed room
float breath();                      // remaining air, 0..1
void crumble(const char* name);      // start the warning shake
bool wet(float x, float y, float z); // room metres, in the current room
} } }
