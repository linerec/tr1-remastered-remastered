// Draws the city (city_data.h) into whatever framebuffer is bound. Knows nothing of the game: rock.cpp calls it in the
// game, tools/cityview.cpp on its own.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace trmod { namespace city {

struct View {
    float sun[3] = {};                               // a film's own light comes from there (level axes, y down); nothing: as the date has it, sun_of()
    float rows[16] = {};        // the level's view matrix by rows: axis xyz, eye in w (level units, y down)
    float proj[16] = {};
    int width = 0, height = 0;
    double seconds = 0;
    float night = 0, amber = 0, lamps = 0, hour = 12;
    float mist[4] = {.55f, .66f, .78f, 1.f};     // the air's colour (linear), its strength
    float clear = 600000.f, reach = 1.0e6f;      // distance to 1/e, the end of the world
    float swell = 0; // JOY swash
    float rain = 0, wet = 0, snow = 0;
    int quality = 3;                             // 0 low .. 3 ultra
    bool bounce = true;                          // light goes from wall to wall (from High on), and the picture is developed for it
    float graded = 0;                            // how much contrast what comes after this gives the whole picture once more (the finish: pic_grade)
    int give = 0;                                // steps of the governor (governor.h): 1 and up, half the samples of a shadow; 2 to 4, coarser paint where the card can
    bool whole = false;                          // one program for all paint, no depth beforehand: slow, for a card that shows the other way wrong
    unsigned target = 0;                         // framebuffer the caller has bound
    bool under = false;           // the eye is under water
    int day = 200;                // of 1997: the trees, the number plates (year_air.h)
    float cloud = 0, fog = 0, wind = .2f, from[2] = {-.7f, -.7f};       // where the wind comes from: east, north
    float haze[4] = {.5f, .5f, .5f, 0}, fret = 1;                      // the colour of fog, mist on the water; how far the sea's has come in (year_air.h)
    float telly[5][4] = {}, dim = 0;                                   // the channels: light, share of the sets up to this one; the lamps turned down
    float skylight = 1;                                                // and so much of what the sky gives
    float blaze = 1;                                                   // of a film: so many times the sun's light
    float flat[2] = {};                                                // people in one colour: how much, 0xRRGGBB (sRGB) as a number
    struct Vapour { bool on = false; float thick = 0, top = 40, creep = 0; } vapour;      // fog as a body of air (city_fog.inl): of all the town, metres high, to the knees
    struct Visit { bool on = false; float t = 0, x = 0, z = 0, out = 100; int course = 0; } visit;     // the giant in the fog (sea_event.h): its second, where one looks from (town), the bearing of the sea
    bool only = false;            // nothing of the town, only what moves: a car of hers at the manor, 440 blocks from it
    void (*behind)() = nullptr;   // once all that is solid in the town stands, and before its people: what lies behind it (the sea)
};
// The coach house at the manor, which stands in the level and not in the town: level units, open to the south.
struct Shed {
    float x0 = 72 * 1024.f, x1 = 79 * 1024.f, z0 = 45.5f * 1024, z1 = 48.66f * 1024, roof = 256, floor = 2560;
    bool holds(const float* p) const { return p[0] > x0 && p[0] < x1 && p[2] > z0 && p[2] < z1 && p[1] > roof && p[1] < floor + 64; }
    // How much of the way from her at t to the lens at e is open: before the bench along the back wall, with all that stands on it and hangs over
    // it, and under the beam, or nothing of the yard is seen. Nearer to that wall only if she is.
    float open(const float* t, const float* e) const {
        if (t[0] < x0 || t[0] > x1 || t[2] < z0 - 3072 || t[2] > z1 || t[1] < roof || t[1] > floor + 64) return 1;
        const float bench = 48.08f * 1024, near_ = t[2] + 350, back = near_ < bench ? bench : near_ < z1 - 230 ? near_ : z1 - 230;
        float k = 1;
        const auto hold = [&](float from, float to, float at) { const float s = (at - from) / (to - from); if (s < k) k = s < 0 ? 0 : s; };
        if (e[2] > back) hold(t[2], e[2], back);
        if (t[2] > z0 && e[0] > x1 - 100) hold(t[0], e[0], x1 - 100);
        if (t[2] > z0 && e[0] < x0 + 100) hold(t[0], e[0], x0 + 100);
        if (e[2] > z0 && e[1] < floor - 1450 && e[1] < t[1]) hold(t[1], e[1], floor - 1450);
        return k;
    }
};
struct Shade { float p[3], q[4], half, front, rear; };                  // a car on ground that is the level's: the town's pass has to darken it there
struct Moving {                 // something the game moves: a car, a knocked-over lamp, a walker's case
    float p[3];                 // city units, y up
    float q[4];                 // turn, x y z w, in the same axes (0 0 0 1: as modelled, front to the south)
    uint32_t mesh;              // number of the prop in the file
    uint32_t tint, seed, flags;
    float scale;
};
// Something that moves has touched Lara. v: its way, units a second; ahead: it ran into her, not she into its flank.
struct Touch { float vx = 0, vz = 0, side = 0; bool ahead = false; };
struct Stats {
    double gpu_ms = 0;
    unsigned instances = 0, triangles = 0, chunks = 0;
};

using Loader = void* (*)(const char* name);
bool open(const wchar_t* folder, Loader gl, std::string& why);      // on the render thread; the reading is quick
// Its programs are handed to the driver long before, so that open() finds them done: the first time after an update they take seconds. Once a
// picture at the title; how many are not done yet.
int ahead(Loader gl);
bool side_by_side();                                               // the driver makes several at a time meanwhile (made.h)
void side_by_side_already();                                       // somebody else has told it to
bool ready();
// While one of these lives, everything here speaks, on this thread alone, of the set of a film instead of the town: a second file in the
// same form, opened, placed, drawn and closed like the first (film_stage.cpp). The programs are the same.
// 1 and 3 to 6: a film's sets (film_stage.cpp). 2: what stands in the live level beside the town (home_gate.cpp). 0: the town.
class Backlot { int was; public: explicit Backlot(int which); ~Backlot(); Backlot(const Backlot&) = delete; Backlot& operator=(const Backlot&) = delete; };
// near_: how far the lens looks, units: a film lays its nearest map as close as that. 0: as in the town.
void look_at(float height, float near_ = 0);                      // where the shadow maps of a set are laid: the height before the lens, in its own units
void place(float x, float y, float z);           // the level position of the city's corner, pavement height
void draw(const View& v);
// The fog of View::vapour through all that stands in the bound picture, after everybody has drawn. lay: over it at once; else its light and its
// distances come back as two textures, for whoever finishes the picture (CITY_FOG_OVER). False: there is none.
bool fog_draw(const View& v, bool lay, unsigned out[2] = nullptr);
bool fog_able();                 // the card can do it
// below: she is under the town, and nothing that stands in it is drawn. both: it may be seen in a moment, or was just now. When neither has
// been so for a while the heavy half of its data goes; it comes back a few megabytes a picture, all at once only if it has to.
// Render thread, before draw(). on_card(): any thread; false while it is on its way.
constexpr size_t kPerPicture = size_t(4) << 20;
void rest(bool below, bool both, size_t most = kPerPicture);      // most: bytes a picture while both are asked for
bool on_card();
// Towards the sun in the streets, level axes. It goes with the date: 62 degrees at midsummer as in truth, but 52 in March and September and 38 at
// midwinter (truly 39 and 16), or hardly a street would see it for half the year. The hour does not turn it; any thread.
void sun_of(int day, float to[3]);
void origin(double* at);                         // the level position of its corner; any thread, once placed
using Also = void (*)(const float* centre);
Also also_cast(Also f);  // called while the near shadow map is drawn
// What lies over the streets round the camera, seen from straight above: rain and snow ask it whether they come through
// (home_rain.inl, rk_under). at: its middle x z in level units, one over its width, the level y that is height 0; the texture
// (also on unit 69) holds .5 - height / 80000. false: nothing falls or lies, or there is no city. Render thread, after draw().
bool overhead(unsigned& texture, float at[4]);
bool lamp_lists(unsigned& lamps, unsigned& lit);           // two buffers: the lamps, and which of them reach each square of eight blocks (128 x 128 x 24)
void look_down(double until);                              // somebody else wants overhead() up to this second of the game's clock
void lend(double* origin);                      // its corner's place, and its lights and pictures bound again for machine_gl.cpp
void move(const Moving* list, unsigned n);       // what moves this frame (copied); render thread
void hide(unsigned thing, bool on);              // a prop of the file that something else draws now
const struct File* file();                       // the open city file; null without a city
void dye(unsigned row, uint32_t tint, uint32_t seed);   // another colour for a prop, wherever it is drawn as something that moves
void ship(bool there, bool lit);                 // the liner of laras_home/city/ocean.py: in port, lit; render thread
bool ship_there();                               // any thread
// Lara for her shadow: 15 capsules of two rows, level x y z and the radius; null when there is nothing to see of her.
// followed: by the lens, so that whoever comes between the two makes way for it.
void figure(const float (*rows)[4], bool followed = false);
// The game draws its actors before or after the street. Bind the last picture and choose four lamps at a level point.
bool actor_maps(float origin[4]);
void actor_lamps(const float at[3], float rows[8][4]);
struct Soles {
    static constexpr int limit = 16;
    float end[limit][2][3] = {};       // heel and toe, level units
    int count = 0;
};
bool by_her_feet(const float at[3]);
void actor_feet(const View& v, const Soles* feet);   // null: the old shade
// What falls on a body at a level position, as a factor for the game's own shaders, which work on finished colours: 1 the
// open day. sunlit: 0..1, nothing between it and the sun.
void glow(const View& v, const float at[3], float sunlit, float* rgb);
float sky_over(float x, float y, float z);       // of a level position: 1 all of the sky .. 0 none; after shapes only (city_shaders.h openness)
// level x0 z0 x1 z1 where a hull keeps the sea out below its level; all: the whole berth dug out for it. false: nowhere
bool hold(float* box, bool all = false, float* scour = nullptr); // JOY dive
void swash_mode(int on,float hour,float storm,float wind); // JOY swash. 0 none, 1 on the card (surf.h), 2 on the processor
void shore(float (&at)[3][4]);    // bind the town's depth field, return time, tide and feet
void open_cell(unsigned cell, bool on);          // a cell of GRID whose near mesh somebody else draws (city_rooms_gl.cpp)
void air(const void* rooms, size_t bytes);       // Rooms of city_rooms_light.inl, for everybody's shaders
extern void (*among)(const View& v);             // called among the solid things of draw(), before what one looks through
extern bool under_town;                              // set by `among`: rooms under the town are what is drawn; their floors look into the last picture
bool thing(unsigned row, Moving& out);           // a prop of the file as something to move: mesh, tint, seed, flags, scale
unsigned first_prop();                           // number of the first prop's mesh
int prop(const char* name);                      // number of a prop by name, -1 none
// The corners of a prop's finest triangles, x y z after another in its own axes, y up. Read from the disk: once for a kind, not every tick.
bool shape(unsigned number, std::vector<float>& xyz);
struct ShapeFile;                                // city_data.h: what is needed for that, copied once, for a thread that outlives the city
bool shape_file(ShapeFile& out);
bool shape(const ShapeFile& from, unsigned number, std::vector<float>& xyz);
void shades(const Shade* list, unsigned n);                              // for the next picture; render thread
bool near_city(float x, float z, float blocks);  // level position within so many blocks of it
Stats stats();
constexpr float kFar = 1.15e6f;                  // how far it is drawn
constexpr int kX = -180, kZ = 488, kSide = 512;  // the city's blocks in Lara's Home (laras_home/city/growth.py)
struct Ground { float height; int surface; bool water, built; };   // height over the quays, y up
constexpr float kWater = -2560.f, kBed = 1700.f, kDeck = 420.f;     // low water, how deep, how thick a bridge is
bool ground(float x, float y, float z, Ground& out);               // level coordinates (y down): the floor under a point; false: outside
bool under_bed(float x, float y, float z);        // so far below the river that no water comes there: a railway, a cellar
float own_light(float x, float up, float z);      // 0..1: a place under the sea that has its own light and murk (dive_gl.inl); the town's units
bool sunk(float x, float y, float z);             // a level position under water, whatever lies on the bed there; not in a dry hold
struct Lamp;
// A lamp the town's file does not know, at a place of the level: one that somebody has put down, or the light on two who talk. Below 0 the
// power is a flame's, which shines all round. `fills`: only so much of it as `face` lacks where it is; by day no lamp burns.
struct GuestLamp { float at[3], reach, rgb[3], power; bool fills; float face[3]; };
void guest_lamps(const View& v, const GuestLamp* list, size_t n);          // two at most, from now on; render thread
void air_lamps(const View& v, const GuestLamp* list, size_t n);            // after guest_lamps, every frame: seen, but they light nothing
void story_lamps(std::vector<GuestLamp>& out);                       // the stories' (quest.cpp); render thread
void lamps(const Lamp* list, size_t n, bool beyond = false);        // of a film's set: these are all that burn, from now on; beyond: those outside the town's squares, too; render thread
void lamp_power(unsigned row, float power);     // of a lamp in the file (LAMP), from now on; render thread
float height(float x, float z);                  // the ground over the quays at a level position; 0 without a city
int lies(float x, float z);                   // SURF of kingsmere.py: vehicle surface, 8 sunk road, 16 under a house; -1 outside
const void* section(const char* tag, size_t& bytes);
bool under_sea(const uint8_t* item);              // city_world.cpp: far below the river's or the harbour's bed, and dry
void ground_install();                           // city_world.cpp: the engine's floor heights
void close();
} }
