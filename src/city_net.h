// The city's networks as traffic and walkers use them: the T... and W... sections of the city file, checked once, with
// what follows from them, and the board on which the two tell each other what they are about to do. No game, no
// renderer. Records and units: laras_home/city/traffic.py (1024 to a block, 434 to a metre, seconds, yaw 0 = +z, a
// quarter turn = +x). The file must outlive the net.
#pragma once
#include "hill.h" // JOY grid
#include "city_data.h"
#include "country_floor.h"
#include <cmath>

namespace trmod { namespace traffic {
constexpr float kBlock = 1024.f, kMetre = 434.f, kStep = 1.f / 30, kPi = 3.14159265f, kKerb = 48.f;

enum LaneKind : uint8_t { Road, Turn, Ring, About };
enum Control : uint8_t { Free, Give, Signal };
enum LaneFlag : uint8_t {
    TakesBuses = 1, Enters = 2, Leaves = 4, HasParking = 8, Broad = 16, OneWay = 32,
    Country = 64,                       // south of the city: country.py laid it
    Yard = 128                          // where one turns and stands: the gate, the sands, the farm
};
enum BayKind : uint8_t { Row, Goods, Stand };       // in a row at the kerb; to unload; as long as one likes
enum JointKind : uint8_t { Plain, Roundabout, DeadEnd, Edge, Lights };
enum CrossKind : uint8_t { Gap, ZebraX, LightsX };
enum WayKind : uint8_t { Pavement, Over, Square, Path, Doorway };
enum PlaceKind : uint8_t {
    Home,
    Shop,
    Office,
    Pub,
    Cafe,
    Works,
    School,
    Church,
    Station,
    Hall,
    Bench,
    BusStop,
    Stall,
    Quay,
    Monument,
    Phone,
    Post,
    News,
    Brink,
    Grass,
    PlaceKinds
};
enum Zone : uint8_t {
    Old,
    Village,
    Georgian,
    Terrace,
    Borough,
    City,
    StationQ,
    Wharf,
    Docklands,
    Port,
    WorksQ,
    Estate,
    Suburb,
    Zones
};

struct Lane {
    uint32_t first, next, conf, cross;
    float length, speed, hold;          // hold: where the front bumper may wait inside the junction for a gap
    float kerb, over;                   // room to the left kerb and to the right one, from the line
    uint16_t count, link;
    int16_t joint, left, right, facing; // facing: the lane next to the middle that comes the other way
    uint8_t nnext, nconf, ncross, kind, control;
    int8_t turn;
    uint8_t stage, flags, level, rank, zone, index;
    uint32_t pad;
};
struct Point { float x, z, yaw; };
struct Conflict { uint16_t other; uint8_t yields, how; float a0, a1, b0, b1; };
struct Joint { float x, z, r; uint8_t kind, stages; uint16_t pad; float green[5], walk, clear, shift; };
struct Crossing {
    float x, z, dx, dz, left, right;
    uint32_t first;
    int16_t joint, way;
    uint8_t kind, count, painted, pad;
};
struct Cover { uint16_t lane, pad; float s0, s1, c0, c1; };
struct Route {
    uint16_t number, pad;
    uint32_t lanes[2];
    uint16_t nlanes[2];
    uint32_t stops[2];
    uint16_t nstops[2];
    char name[48];
};
struct Stop { float x, z, s, off; uint16_t lane, place; };
struct Bay { float s, off, length; uint16_t lane; uint8_t kind, zone; };
constexpr uint16_t kNowhere = 65535;    // a stop without a place on the walks
enum EndKind : uint16_t { GateEnd = 1, SandsEnd, FarmEnd, BarnEnd, LightEnd, LaybyEnd, Ends };
struct End { uint16_t lane, kind; };    // where the country's roads lead
// A bus that keeps to a timetable: minutes of the town's day; runs: minutes under way on that leg.
struct Times { uint16_t route, leg; float first, every; uint16_t count, buses; float runs; uint32_t pad; };
struct Node { float x, z; uint32_t first; uint16_t count, pad; };
struct Way {
    uint16_t a, b;
    uint32_t first;
    float length;
    uint16_t count;
    int16_t crossing;
    uint8_t kind, zone;
    uint16_t pad;
};
struct Step { uint16_t x, z, left, right; };
struct Place { float x, z, s, d; uint16_t yaw, room, way; int16_t link; uint8_t kind, zone; uint16_t pad; };
static_assert(sizeof(End) == 4 && sizeof(Times) == 24 && sizeof(Lane) == 64 && sizeof(Point) == 12 && sizeof(Conflict) == 20 && sizeof(Joint) == 48 &&
                  sizeof(Crossing) == 36 && sizeof(Cover) == 20 && sizeof(Route) == 76 && sizeof(Stop) == 20 &&
                  sizeof(Bay) == 16 && sizeof(Node) == 16 && sizeof(Way) == 20 && sizeof(Step) == 8 &&
                  sizeof(Place) == 28,
              "traffic.py");

constexpr float kWest = -180 * 1024.f, kSouth = 488 * 1024.f;       // the city's corner in the level: kX, kZ of city_gl.h
struct Slope { float a[3], b[3], half, thick; uint32_t surface, pad[3]; };      // PLAT of kingsmere.py

template<class T> struct Span {
    const T* at = nullptr;
    uint32_t n = 0;
    const T& operator[](size_t i) const { return at[i]; }
    const T* begin() const { return at; }
    const T* end() const { return at + n; }
};
struct Spot { float x, z, yaw; };

// What passes between the two, written by one and read by the other a step later.
struct CrossBoard {
    // walkers: thirty-two strips from the left kerb to the right, now and within a second
    uint32_t on = 0;
    uint32_t next = 0;                  // the same being gathered
    uint8_t waiting = 0, gather = 0;    // walkers at the kerb who want to cross
    float held = 0;                     // traffic: how long a driver has been waiting for them
    // traffic: seconds until somebody arrives who will not stop, in the half at the left kerb and the other
    float come[2] = {99, 99};
    // walkers let the queue go while this is above nought; below, how long it has been their turn
    float relief = -20;
    float asks = 0, asking = 0;         // walkers: the longest anybody has stood there; the same being gathered
};
struct StopBoard {
    int32_t bus = -1;                   // traffic: the slot of the bus with open doors
    uint16_t number = 0;
    uint8_t queue = 0, gather = 0;      // walkers: people at the stop
    uint8_t boarding = 0;               // walkers: people at the doors right now
    uint8_t arrived = 0;                // traffic: passengers ready to alight from open doors
    float seats = 0;
    float dx = 0, dz = 0;               // world position of the serving bus's front-left door
};

inline float turn_to(float from, float to) {        // the shorter way round, -pi..pi
    float d = std::fmod(to - from + kPi, 2 * kPi);
    if (d < 0) d += 2 * kPi;
    return d - kPi;
}
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
inline float ease(float now, float want, float step) {
    return now < want ? (now + step < want ? now + step : want) : (now - step > want ? now - step : want);
}
inline uint32_t mix(uint32_t v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; return v ^ v >> 16; }
struct Dice {
    uint32_t s = 1;
    uint32_t next() { s += 0x9e3779b9u; return mix(s); }
    float unit() { return float(next() >> 8) * (1.f / 16777216.f); }
    float between(float a, float b) { return a + (b - a) * unit(); }
    int below(int n) { return n > 0 ? int((uint64_t(next()) * uint32_t(n)) >> 32) : 0; }
};

enum Aspect : uint8_t { Red, RedAmber, Green, Amber };
enum Part : uint8_t { Going, Closing, Clearing, Walking, Emptying };
struct Lamps {                          // one set of lights: they look who is waiting, as they do in England
    uint8_t stage = 0, next = 0, part = Going, calls = 0;       // calls: a bit for every stage somebody waits for
    bool people = false, walk = false;  // somebody has pressed the button; his turn is next
    // how long this part has lasted; since the last car went over the line
    float t = 0, quiet = 0, pressed = 0;
};

class Net {
public:
    bool bind(const city::File& file, std::string& why);

    Span<Lane> lanes;
    std::vector<Lane> brisk;                                // the file's lanes, a little faster: lanes points at these
    Span<Point> points;
    Span<uint16_t> links;
    Span<Conflict> conflicts;
    Span<Joint> joints;
    Span<Crossing> crossings;
    Span<Cover> covers;
    Span<uint16_t> cover_of;
    Span<Route> routes;
    Span<uint16_t> chains;
    Span<Stop> stops;
    Span<Bay> bays;
    Span<End> ends;                     // none in a file without the country
    Span<Times> times;
    Span<Node> nodes; Span<uint16_t> node_ways; Span<Way> ways; Span<Step> steps; Span<Place> places;
    Span<Slope> decks;
    Span<uint32_t> front_mesh;
    uint32_t booked() const { uint32_t n = places.n; while (n && (places[n-1].pad & 0xf000) == 0xa000) --n; return n; }

    // Derived: distance and safe speed at every point, who leads into a lane, bays by lane, half the way to the lane
    // that faces, the way to the one beside, the crossing a cover belongs to, and distances along every way's points.
    std::vector<float> along, pace, middle, apart, step_along;
    std::vector<uint32_t> from_first, bay_first, way_along_first;
    std::vector<uint16_t> from, bay_of, cover_cross;

    std::vector<CrossBoard> cross;
    std::vector<StopBoard> halt;
    double clock = 0;                                       // seconds

    Spot at(uint32_t lane, float s, uint32_t& hint) const;  // hint: the point before s, kept by the caller
    float pace_at(uint32_t lane, float s, uint32_t hint) const;
    // distance along; side: how far left of the line
    float nearest(uint32_t lane, float x, float z, float& side) const;
    Spot walk(uint32_t way, float s, float d, float& left, float& right) const;     // d to the left, seen from node a
    float height(float x, float z) const;
    float road(float x, float z) const { return z < 0 || (hill_.inside(x/512,z/512) && !(lies(x,z)&8)) ? height(x, z) : height(x, z) - kKerb; }
    const country::Field* land = nullptr;                   // the ground south of the city, if anybody has it
    int blocks() const { return cells_/4; }
    int lies(float x, float z) const;                       // SURF: 7 what, 8 sunk road, 16 under a house; -1 outside
    bool sees(float x, float z, float tx, float tz) const;  // no house and no hill between them

    Aspect aspect(int joint, int stage) const;
    bool walkers_go(int joint, float need) const;           // green for walkers with this many seconds left
    std::vector<Lamps> lamps;                               // by junction
    void run_lights(float dt);                              // Traffic does, once a step
private:
    Hill hill_;
    const int16_t* high_ = nullptr;
    const uint8_t* face_ = nullptr;
    int side_ = 0, cells_ = 0;
    std::vector<Slope> down_;                               // the last piece of Kingsway, down to the A37
};
} }
