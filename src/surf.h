// The surf of the town's beach, worked out on the card: a strip of shallow water of 116 by 245 metres in cells of 15 centimetres, out to
// where it is three metres deep, so that waves come in, rise, break and run up; what breaks is followed; some 400,000 rafts of bubbles
// ride on the flow and are drawn into a plan of the foam round the eye; and what is torn off flies as spray.
// swash.h is the same water on the processor: for cards that cannot do this, and for whoever asks how deep it is (mirror).
#pragma once
#include <string>

namespace trmod::swash { struct Grid; }
namespace trmod::surf {
using Loader = void* (*)(const char*);
struct Sea { float tide = 0, storm = 0, along = 0, breeze = 0, from[2] = {}, glow = 0; };   // metres; 0..1; the wind along the shore, how hard, whence; how much sea sparkle
// shore: swash::broad cells across, all that the lowest ebb lays bare and what the waves need beyond it
bool open(Loader load, const swash::Grid& shore, const Sea& sea, std::string& why);
void close();
bool live();
// Where the grid's corner stands (metres in the town), and how far that is from its first place: for whoever reads its fields.
float corner();
void stand(float (&to)[4]);
// One picture further. eye: metres in the town, y up; ahead: where it looks (x, z). swash, spume: the town's own two fields, filled as well.
void step(double now, const Sea& sea, bool visible, const float eye[3], const float ahead[2], unsigned swash, unsigned spume);
void bind();                                   // units 128..131 for the sea's shaders
void facts(float (&to)[4][4]);                 // their uSurf
void mesh();                                   // the surf's own net of triangles; the program is the caller's
// what flies: into the bound picture, tested against its depth. rows, proj: the camera, level units; corner: the town's corner in the level.
void spray(const float* rows, const float* proj, const double corner[3], const float sun[4], const float sun_c[4], const float sky_c[4], const float haze[4], const float fog[4], bool encode);
// The sea sparkle: a boot set down on the wet sand (metres in the town); and its light on what stands near, laid over the picture before the water
// is drawn. back: the projection undone; deep, seen: the picture's depth and colour.
void touch(float x, float z, float power);
void shore(const float* rows, const float* back, const double corner[3], const float haze[4], unsigned deep, unsigned seen, bool encode);
void words(const std::string& folder, bool out);   // a test: its shaders written out, or read again
extern const char* const kRead;                // GLSL: how the sea reads all this
}
