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
    std::vector<int8_t> floor, ceil;      // clicks; floor kWall = a wall
    std::vector<int8_t> tilt_x, tilt_z;   // floor slope (the game's tilt bytes), 0 = flat
    std::vector<uint8_t> pit, sky;        // room below / above through the sector, kNoRoom = none
    std::vector<int16_t> door;            // room seen through a wall sector (an opening in the wall), -1 = none
    std::vector<uint8_t> seen;            // 1 = explored
    int sectors() const { return nx * nz; }
};

struct Level {
    int number = -1;
    uint32_t hash = 0;
    std::vector<Room> rooms;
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

void clear_seen(Level& L);
int count_seen(const Level& L);
// The seen bits as a file, and back. load_seen refuses a file of another level (number, hash, room count); a room
// whose grid size differs is skipped.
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
};
// Draws the map into pix (w x h premultiplied BGRA, top-down), background included: north (+z) up, east (+x) right.
void paint(const Level& L, const View& v, uint32_t* pix);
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
