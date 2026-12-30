// The flat things of 1996. The first game had no room for a fern of triangles: it had a picture that always faces the one who
// looks. A few of them stand about, in quiet corners, drawn as they were: whole to the screen, every dot a square.
// The pictures are read from the player's own levels, none is brought along. Whoever comes near one hears what a secret sounded like.
#pragma once
#include <iosfwd>

namespace trmod::flat {
void tick();                                               // control thread, once a tick
// Picture thread, with the world, after what is solid. rows: the view, proj: the projection; light: how bright it is here, linear.
void draw(void* (*load)(const char*), const float* rows, const float* proj, const float light[3]);
bool wanted();                                             // one of them is near enough to be seen
void test(std::istream& in);                               // flat state | flat try PICTURE X Y Z | flat clear | flat found N
}
