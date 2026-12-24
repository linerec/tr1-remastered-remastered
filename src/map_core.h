// The explored-area map's data, sight rays, file format and drawing (map.cpp runs it in the game; test/map_test.cpp
// runs it on hand-made rooms). Nothing here touches the game.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace trmap {

constexpr int kSector = 1024;      // world units a sector (a "block")
constexpr int kClick = 256;        // floor / ceiling heights come in clicks
constexpr int8_t kWall = -127;     // a sector's floor value for a solid wall
constexpr uint8_t kNoRoom = 255;

struct Room {
    int x = 0, z = 0;                     // world position of the grid's corner
    int nx = 0, nz = 0;                   // sectors along x / z; sector (xi, zi) is index zi + xi * nz
    bool water = false;
    bool twin = false;                    // the unused half of a flip-map pair: nothing leads there, it is not drawn
    bool open = false;                    // under the sky
    std::vector<int8_t> floor, ceil;      // clicks; floor kWall = a wall
    std::vector<int8_t> tilt_x, tilt_z;   // floor slope (the game's tilt bytes), 0 = flat
    std::vector<uint8_t> pit, sky;        // room below / above through the sector, kNoRoom = none
    std::vector<int16_t> door;            // room seen through a wall sector (an opening in the wall), -1 = none
    std::vector<uint8_t> seen;            // 1 = explored
    std::vector<uint8_t> lanes;           // Home: 1 = a road or a track (GYM.SRF)
    bool lane(int k) const { return !lanes.empty() && lanes[k]!=0; }
    int sectors() const { return nx * nz; }
};

// Markers: the things she works with to get on (keyholes, puzzle slots, levers) and the doors they open, shown once she
// has seen where they are, with how they stand now.
enum MarkKind : uint8_t { kMarkKeyhole = 1, kMarkPuzzle = 2, kMarkLever = 3, kMarkDoor = 4, kMarkHatch = 5 };
// What opens a door or a hatch, from the level's triggers: the strongest of those that work on it. kLockNone: nothing
// does (scenery, or open from the start); kLockWalk: walking up to it (or past a spot); kLockOther: something else
// (a pushed block, a pickup, an enemy killed...).
enum MarkLock : uint8_t { kLockNone = 0, kLockWalk = 1, kLockOther = 2, kLockLever = 3, kLockPuzzle = 4, kLockKey = 5 };

struct Mark {
    int item = -1;
    int16_t object = -1;        // as read with the level (a puzzle hole becomes another object once it is filled)
    uint8_t kind = 0;
    uint8_t sub = 0;            // keyholes / puzzle slots: which key / puzzle item (0..3); levers: 1 = under water
    int x = 0, y = 0, z = 0;    // world; y grows downward
    int room = -1;
    int yaw = 0;                // 65536 = 360 degrees, 0 = facing +z
    uint8_t lock = kLockNone;   // doors and hatches
    int16_t start_state = -1;   // levers: the state they start the level in (their object's first animation)
    // Kept up to date by the game thread:
    bool found = false;         // she has seen where it is (kept in the map file)
    bool used = false;          // levers: she has moved it at least once (kept in the file)
    bool done = false;          // keyhole / slot filled, door / hatch open, lever away from where it started
    bool have = false;          // keyholes / puzzle slots: she carries what fits
    bool hidden = false;        // not shown (gone from the level, or an NPC stands in the object's slot)
    uint32_t found_ms = 0;      // the clock (ms) when she found it while playing, for the ping; 0 = before
};

// The marker kind of a TR1 object id (0 = not one), and for keyholes / puzzle slots which key / puzzle (0..3).
int mark_kind(int object, int* sub);
// Shown on the map: found, not hidden, and (doors, hatches) something opens it.
bool mark_shown(const Mark& m);
// Wants her attention: a keyhole / slot she carries the key / piece for, a lever she has not moved yet.
bool mark_urgent(const Mark& m);
// A door or hatch she cannot just walk through: shut, and a key, a puzzle piece, a lever or something else opens it.
bool mark_locked(const Mark& m);

// Home's floors as one picture, for a Home whose town plan (map_plan.h) is not there. Never kept in the file.
struct HomePlan {
    struct Run { int x, end, z, floor; uint32_t colour; };
    std::vector<Run> rows;
    int west = 0, east = 0, south = 0, north = 0;
    bool town = false;                    // there is a country beyond the gardens
    bool city = false;                    // and Kingsmere: a room no map of rooms can show
};

struct Level {
    HomePlan plan;
    int number = -1;
    uint32_t hash = 0;
    std::vector<Room> rooms;
    std::vector<Mark> marks;
};

void refresh_plan(Level& level);
struct View;
// A click on the overview or detail map, in world coordinates.
struct Destination { int x=0, z=0; };
bool destination_at(const View& view, int u,int v,Destination& point);

// One reverse shortest-path search per destination. As Lara moves we only
// trace the remaining links from her current sector, even after a wrong turn.
class Navigation {
    struct Cell {
        int x,z,y,room,below;
        bool road;
        int edge[4]={-1,-1,-1,-1};
        int cost=0, next=-1, distance=0, piece=-1;
    };
    std::vector<Cell> nodes;
    std::vector<int> heads, path;
    int west=0,south=0,width=0,height=0;
    int target=-1, origin=-1;
    int bucket(int x,int z) const;
    int nearest(int x,int z,int y,int radius,bool start,int piece=-1) const;
public:
    void build(const Level& level);
    // piece: only floors that hang together with that one (from()); a key at the bottom of a pool is looked for from its rim.
    bool set(Destination point,int y,int piece=-1);
    int from(int x,int y,int z) const;              // the piece of floor she stands on, -1 none
    void clear() { target=origin=-1; path.clear(); }
    void track(int x,int y,int z);
    bool active() const { return target>=0; }
    bool routed() const { return !path.empty(); }
    struct Pace { double x, z; bool road; };        // blocks
    void trace(std::vector<Pace>& out) const;       // the path, its corners taken off on open ground
    int steps() const { return int(path.size()); }
    Destination point(int index=-1) const;
    void draw(const View& view,uint32_t* pix,double thickness) const;
};

// Reads the game's rooms (`count` ROOM structs at `rooms`, floor data `fd`; layout in game_tr1.h) into `out`. The seen
// bits already in `out` are kept for every room whose grid is the same size (a rebuild after a flip map), the rest
// start unexplored. False when the data makes no sense; `out` is then unchanged.
bool read_rooms(const uint8_t* rooms, int count, const uint16_t* fd, Level* out);
// The same number for the same level, whichever halves of its flip-map pairs are in use.
uint32_t level_hash(const Level& L);
// A checksum of what the rooms look like now (floors, ceilings, openings, holes): changes when a door opens or shuts
// (the game turns a shut door's sectors into walls) or a block is pushed.
uint32_t geometry_sig(const Level& L);

// World y (grows downward) of the floor of sector `idx` at (fx, fz) inside it (0..1023), slope included.
int floor_y(const Room& r, int idx, int fx, int fz);
// The sector at world (x, y, z) starting from room *room, found the way the game's GetFloor does: through openings in
// the walls, then down through holes in the floor while y is below it, or up through the ceiling while above it.
bool locate(const Level& L, int x, int y, int z, int* room, int* idx);
// Marks what Lara sees around her feet at (x, y, z) in `room` as explored, out to `radius` units: 36 rays, each going
// on until a wall, a floor above her eyes or a ceiling below them. Returns how many sectors were new.
int reveal(Level& L, int x, int y, int z, int room, int radius, std::vector<int>* marked = nullptr);
// (marked: if given, gets room * 65536 + sector index of every sector newly marked.)

// Reads the level's markers into out->marks: the keyholes, puzzle slots, levers, doors and hatches in the rooms' item
// lists (`count` ROOM structs at `rooms`, the items `items`, game_tr1.h ITEM_STRIDE apart), and from every trigger in the
// floor data `fd` what opens each door and hatch. found / used of a marker for the same item already in out->marks are
// kept. The live state (done, have, hidden, start_state) is the caller's.
void read_marks(const uint8_t* rooms, int count, const uint16_t* fd, const uint8_t* items, Level* out);
// Marks every marker next to explored floor of about its height as found (`now_ms`: the clock, for the ping; 0 = no
// ping). Returns how many were new.
int find_marks(Level& L, uint32_t now_ms);

// clear_seen forgets the markers that were found and the levers that were used too.
void clear_seen(Level& L);
int count_seen(const Level& L);
// The seen bits and the markers found / used as a file, and back. load_seen refuses a file of another level (number,
// hash, room count); a room whose grid size differs is skipped, a marker whose item is now another kind of thing too.
// Files of version 1 (no markers) still load.
std::vector<uint8_t> save_seen(const Level& L);
bool load_seen(Level& L, const uint8_t* data, size_t n);

struct View {
    double cx = 0.0, cz = 0.0;   // world x / z in the middle of the picture
    double ppu = 0.02;           // pixels per world unit
    int w = 0, h = 0;
    bool lara = false;           // she is known: shade heights from her feet (otherwise from y 0) and draw her marker
    bool marker = true;          // (the minimap draws its own marker after turning the picture)
    float bg_alpha = 0.90f;      // the background's opacity
    int lara_x = 0, lara_y = 0, lara_z = 0;
    int lara_yaw = 0;            // 65536 = 360 degrees; 0 = +z (up on the map), 0x4000 = +x (right)
    bool overview = false;
    int sheet = 0;               // Home's floors onto a finished picture of the plan: 1 by day, 2 by night
    int left = 0;                // columns that something else will cover
    bool marks = false;          // draw the markers (under her marker)
    uint32_t now_ms = 0;         // the clock, for the ping of a marker just found
};
// Fit the complete local level to a north-up viewport with a caller-supplied margin.
View overview(const HomePlan& plan, int w, int h, int margin);
// Draws the map into pix (w x h premultiplied BGRA, top-down), background included: north (+z) up, east (+x) right.
void paint(const Level& L, const View& v, uint32_t* pix);

// Where markers go on a picture: the world point (cx, cz) at pixel (ox, oy), `ppu` pixels a world unit, turned so that
// the world direction `rot` is up (radians, 0 = north, clockwise; the minimap's turn). clip > 0: only inside that
// radius round (ox, oy), and the urgent ones outside it as small pointers on that circle.
struct MarkView {
    double cx = 0.0, cz = 0.0, ox = 0.0, oy = 0.0, ppu = 0.02, rot = 0.0, clip = 0.0;
    int lara_y = 0;              // markers on other storeys are faded
    double icon = 9.0;           // icon radius, pixels
    uint32_t now_ms = 0;
};
void paint_marks(const Level& L, const MarkView& v, uint32_t* pix, int w, int h);
// One marker's icon at (cx, cy), radius s pixels (the big map's key uses it too).
void mark_icon(uint32_t* pix, int w, int h, double cx, double cy, double s, const Mark& m, float alpha = 1.f);
// True while some marker's ping is still going (`now_ms`): the minimap keeps drawing until it ends.
bool marks_pinging(const Level& L, uint32_t now_ms);
// Lara's arrow with its glow (the minimap draws it again over the markers).
void lara_arrow(uint32_t* pix, int w, int h, double cx, double cy, double yaw, double size);
// The minimap: `src`, a d x d picture from paint() (north up, her in the middle, d >= size), turned so that the world
// direction `rot` is up (radians, 0 = north, clockwise), into a round size x size picture `out` with a rim, a dark
// spot on the rim where north is (for an "N") and her arrow in the middle facing `yaw` (radians, 0 = north).
void minimap(const uint32_t* src, int d, double rot, double yaw, int size, uint32_t* out);
// Where the minimap's north spot is, from the middle of the picture (pixels, y down).
void minimap_north(double rot, int size, double* dx, double* dy);
// An arrowhead pointing `yaw` (radians, 0 = up, clockwise) centred at (cx, cy), `size` pixels long (the compass
// and Lara's marker).
void arrow(uint32_t* pix, int w, int h, double cx, double cy, double yaw, double size, float r, float g, float b);

}  // namespace trmap
