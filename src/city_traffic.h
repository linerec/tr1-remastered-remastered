// Kingsmere's traffic: cars, vans, cabs, buses and the odd ambulance on the lanes of city_net.h. The game steps it at
// 30 Hz and draws what it says; nothing here knows the game or the renderer. British: on the left, 1997.
//
// Every driver keeps his distance (the intelligent driver model), asks for leave at a junction before he crosses the
// line, and gets it when the lights, the gap, the room beyond and whoever crossed before him allow it. Leave once given
// is kept until the tail is out, so nobody blocks a crossroads for longer than people walk over it.
#pragma once
#include "city_net.h"

namespace trmod { namespace traffic {

enum Kind : uint8_t {
    Hatch, Saloon, EstateCar, Cab, Van, Lorry, BusK, Police, Ambulance, FireEngine, MilkFloat, Coach, Tractor, Wrecker, Kinds
};
struct Shape {                          // city units; the front axle is what follows the lane
    float front, base, rear;            // bumper to front axle, axle to axle, axle to bumper
    float half, wheel;                  // half the width; the wheel's radius
    float pull, top;                    // units/s2, units/s
};
const Shape& shape(int kind);
void set_shape(int kind, const Shape&); // the models the game really has; before start()

enum Lamp : uint8_t {
    LeftLamp = 1,
    RightLamp = 2,
    BrakeLamp = 4,
    ReverseLamp = 8,
    HeadLamp = 16,
    BlueLamp = 32,
    CabinLamp = 64
};
// Serving: at a stop or in a loading bay
enum Doing : uint8_t { Nothing, Driving, Parked, Arriving, Departing, Serving };

enum Why : uint8_t {
    Nobody,
    Follows,
    AtLights,
    NoRoom,
    People,
    InJunction,
    NoGap,
    Politeness,
    WrongLane,
    InTheWay,
    ForSirens
};

struct Pose { float x, y, z, yaw, pitch, wheel, steer; float lean = 0, dive = 0, shutter = 0; };       // the middle between the axles at the ground
struct Vehicle {
    Pose was, now;                      // the last two steps, for drawing between them
    float speed;                        // units/s, negative in reverse
    uint32_t id, seed, tint;            // 0xBBGGRR like the city's things
    uint8_t kind, doing, lamps;
    uint8_t blink;                      // on in the lit half of the flasher's second
    uint8_t why;                        // Why he goes no faster than a walk, and
    int16_t whom;                       // for whom: a slot, or a crossing if it is People, or -1
    uint16_t lane;
    uint16_t route;                     // a bus's number
};
float before_side(int kind, const Pose& at, const float a[3], const float b[3]);   // the share of the way from a to b (y up) before that car's box; 1: it is not in the way, or a is in it

// Whatever the cars must see and the net does not know. The first one is the player: on foot or his car.
struct Obstacle {
    float x, z, yaw, vx, vz;
    float half, front, rear;            // the box round x z; a person is about 100 each way
    uint8_t person;
    uint32_t id;
};
struct Foot {                           // a town pedestrian on or beside the carriageway
    float x, z, vx, vz, r;
    bool crossing;
};
struct Scene {
    float x = 0, z = 0;                 // what traffic gathers round
    bool watched = false;               // there is an eye, and nothing may come or go in its sight
    float ex = 0, ez = 0, lx = 0, lz = 1;       // the eye and where it looks (unit)
    float cone = .5f;                   // cosine of half the picture's width, with some to spare
    float far_ = 170 * kBlock;          // beyond this nothing is seen
    float hour = 12;
    float minute = -1;                  // of the day, as the timetables have it; below 0: hour's
    float rain = 0, snow = 0;           // 0..1
    int day = 3, month = 5;             // 0 Sunday (a holiday is one); 0 January
    const Obstacle* things = nullptr;
    int count = 0;
    const Foot* feet = nullptr;
    int nfeet = 0;
    bool dim = false;                   // the town lamps, or poor visibility
};
enum Happening : uint8_t { Horn, Rammed, Struck, Braked, DoorsOpen, DoorsShut, Siren, Startled, Bell, Cranks };
// Struck, Rammed: much is the closing speed. Horn: below .35 a polite toot, up to .7 a horn, above that somebody is
// cross. Cranks: a breakdown that will not start; much 1: it does.
struct Event { uint8_t what; int16_t slot; float x, z, much; };
struct Handover {                       // what physics takes over
    Pose pose;
    float vx, vz, spin;
    uint32_t id, seed, tint;
    uint8_t kind, driver;               // somebody is in it
};
struct Sign { float x, y, z, yaw; int16_t slot; };      // the warning triangle behind a car that has broken down
// A bus as its passengers see it. route: which of Net::routes; stop: the one it stands at with open doors; next: the one
// ahead on this leg, last: its terminus; dwell: seconds until the doors shut.
struct Bus {
    bool there = false, stands = false, rang = false, last = false, end = false;
    int route = -1, leg = 0, number = 0, stop = -1, next = -1;
    float dwell = 0;
};
struct Settings {
    int most = 300;                     // vehicles at once, parked ones included
    float standing = .42f;              // how much of that parked ones may take
    float reach = 150 * kBlock;         // how far from the middle they live
    float flow = 1;                     // on top of the hour's and the district's own density
    uint32_t seed = 1997;
};
struct Stats {
    // elsewhere: what the rest of the city would hold
    int driving = 0, parked = 0, queued = 0, wanted = 0, elsewhere = 0;
    int born = 0, left = 0, dissolved = 0;                      // dissolved: stuck for minutes, taken away unseen
    int country = 0;                                            // of the driving ones, out on the A37
    float speed = 0, longest = 0;                               // mean of the driving ones; the longest standstill now
    float travelled = 0;                                        // all of them together, since the start
};

class Traffic {
public:
    bool start(Net& net, const Settings& = Settings());
    void step(const Scene&);

    int size() const { return int(out_.size()); }               // slots; doing == Nothing is an empty one
    const Vehicle& operator[](int slot) const { return out_[slot]; }
    Pose pose(int slot, float t) const;                         // t 0..1 from the step before to this one
    const std::vector<Event>& events() const { return events_; }        // of the last step
    Stats stats() const;

    bool take(int slot, Handover& out);                         // shot out of control, rammed, stolen: gone from here
    void flat(int slot) { cars_[slot].flat = true; } // GUNS
    void shot(int slot);                                        // the driver flees or stops; the car stays ours
    void alarm(float x, float z, float reach);                  // gunfire: drivers near it want to be elsewhere
    int summon(int kind, float x, float z);                     // an emergency vehicle on its way there, or -1
    int make_room(float x, float z, float reach);               // whatever drives there is gone: only while the picture is dark; how many
    // For whoever sent for one with summon(): it stands there so many seconds more, 0: it leaves; until then nobody takes
    // it away. Has it come, and is it still the same one? Its blue lamps while it stands (no siren then) and on its way.
    void hold(int slot, float seconds);
    bool there(int slot, uint32_t id) const;
    void lamps(int slot, bool blue);
    bool send(int slot, float x, float z, bool blue);           // and on to another place from where it stands
    bool driver_near(float x, float z, float reach, int& slot) const;
    Bus bus(int slot) const;
    void ring(int slot);                                        // somebody wants to get off at the next stop
    void aboard(int slot, bool on);                             // she rides in it: it is never taken away
    // Minutes past midnight at which a bus with a timetable is due at a stop, trip by trip from 0; -1 no more.
    float due(int route, int leg, int stop, int trip) const;
    void signs(std::vector<Sign>& to) const;
    bool fail(int slot);                                        // its engine gives up here
    // One that will not go on, for the story: beside the lane nearest to that place, on the grass, its hazard lamps on and its triangle out. It stands
    // until restart() and nobody takes it away. -1: no lane there, somebody in the way, or it would appear before her eyes.
    int stall(int kind, uint32_t seed, uint32_t tint, float x, float z);
    bool troubled(int slot) const { const Car& c = cars_[size_t(slot)]; return c.doing == Serving && (c.trouble > 0 || c.staged); }        // stands there broken down, or for the story
    bool staged(int slot) const { return cars_[size_t(slot)].staged; }
    void linger(int slot, float seconds);                       // a broken down one does not go on before that
    void crank(int slot, bool starts);                          // the story's: the starter; true: it runs, lamps and triangle go
    bool restart(int slot);                                     // the story's: out into the lane when there is a gap, two hoots, traffic from now on
    void unstage(int slot);                                     // the story's: gone
    void explain(int slot, char* text, int size) const;         // in a line, for whoever looks into it
    // A blow that physics does not take over (there is none south of the city): it slides, turns and stands, and when its
    // driver has got over it he goes on. Units a second, radians a second.
    void strike(int slot, float vx, float vz, float spin);
    bool dazed(int slot) const { return cars_[size_t(slot)].knocked != 0; }
    void clear();

private:
    struct Claim { uint16_t lane; float at; uint32_t seq; };    // at: the front axle, from the lane's beginning
    struct Car {
        uint32_t id = 0, seed = 0, tint = 0, hint = 0;
        uint8_t kind = 0, doing = 0, lamps = 0, npath = 0, nclaim = 0, blue = 0, calm = 0, leads = 0;
        // what a turn in the road still has to take over; to and fro on the spot
        float skew = 0, shunt = 0, way_round = 0, change = 0;
        uint16_t lane = 0, path[14]{};          // the lanes after this one
        int16_t goal = -1, bay = -1, stop = -1, from = -1, next_stop = 0;
        int8_t route = -1, leg = 0;
        uint16_t chain = 0;
        float s = 0, v = 0, a = 0, side = 0, slide = 0, want = 0;       // side: left of the line, and its rate
        float rx = 0, rz = 0, rside = 0, yaw = 0, wheel = 0, steer = 0, x = 0, z = 0;
        float skill = 1, gap = 1.3f, temper = 0;
        float waited = 0, still = 0, dwell = 0, u = 0, held = 0, horn = 0, scared = 0, pass = 0, polite = 0, cool = 0,
              post = -1;
        uint8_t why = 0;
        int16_t whom = -1;
        bool holding = false, swap = false, blocked = false, bypass = false, seen = false, brake = false;
        int8_t flash = 0;
        uint8_t toots = 0;                                      // at whatever is in his way now
        bool flat = false; // GUNS
        float wink = 0, kept = -1;                              // flashes his headlamps; stands there for so long
        float tx = 0, tz = 0;                                   // the place he was sent to
        uint8_t out = 0;                                        // EndKind he is bound for in the country
        uint32_t over = 0;                                      // the one he is overtaking
        float tail = 0, trouble = 0, halt_at = 0;               // time behind a slow one; > 0: the car has broken down, and where it rolls to
        bool mended = false, rang = false, guest = false, staged = false;
        uint8_t hoot = 0;                                       // steps until he has hooted twice
        int16_t walked = -1;                                    // the crossing whose people have kept him from going
        uint8_t knocked = 0;                                    // 1 it slides, 2 it stands where it came to rest
        float kx = 0, kz = 0, kspin = 0;
        Claim claim[14]{};
        Pose was{}, now{};
    };
    // front axle at s in this lane, both axles this far to its left
    struct On { int16_t car; float s, lo, hi; };
    struct Coming { int16_t car; float d; };
    struct Goal { uint16_t lane; uint8_t exit; float weight; };

    struct Book { bool there = false; int leg = 0, trip = 0; float share = 0, leaves = 0; };
    // city_traffic_out.inl: the country, the number 9
    void survey();
    float sight(const Car&) const;
    bool gate_taken(float from, float to) const;            // minutes of the day: does the number 9 stand in the turning place then?
    bool may_pass(const Car& c, const Car& u, float gap, float own, const Scene&) const;
    void passing(Car&, float own);
    float drivers(const Scene&) const;
    bool errand(int kind, const Scene&, int& end);
    int out_kind(const Scene&);
    bool put_out(const Scene&, uint16_t lane, float s, int kind, int end, bool anywhere);
    void country(const Scene&);
    void troubles(const Scene&);
    void her_way(const Scene&);
    void slide(Car&, int me);
    float share_of(int route, int leg, int stop, float share = 0) const;
    int first_stop(int route, int leg) const;
    bool closed(int route, int leg) const;
    int terminus(int route, int leg) const;
    void turn_back(Car&, int me);

    void lists();
    void plan(Car&, int me);
    uint16_t onward(const Car&, uint16_t lane, bool& swap) const;
    bool leads(uint16_t a, uint16_t b) const;
    void think(Car&, int me, const Scene&);
    bool may_go(Car&, int me, int k, float line, float& hold);
    float speed_from(const Scene& w, uint16_t lane, float s, int kind, float v) const;
    bool cuts_in(uint16_t lane, float s, int kind, float v) const;
    float room_beyond(int me, uint16_t lane, float need) const;
    void lane_change(Car&, int me);
    void move(Car&, int me, const Scene&);
    void manoeuvre(Car&, int me, const Scene&);
    void place_car(Car&);
    void publish(Car&, int me);
    void populate(const Scene&);
    bool hidden(const Scene&, float x, float z, float near_) const;
    bool unseen(const Scene&, uint32_t lane, float s, int kind, float near_) const;     // all of it, and a step further on
    int fresh();
    void remove(int me);
    bool give_goal(Car&);
    int aim(float x, float z, float& at);                       // a goal for whoever is called there
    int pick_kind(float hour, uint8_t zone);
    void dress(Car&, int kind);
    void letter(Car&, float hour, uint8_t zone, float x, float z);
    bool spawn_driving(const Scene&, bool anywhere);
    void spawn_parked(const Scene&, bool anywhere);
    void buses(const Scene&);
    void solve(int goal);
    float density(const Lane&, float hour) const;
    float brake_for(float v, float gap, float lead, const Car&) const;
    void say(uint8_t what, int me, float much) {
        if (events_.size() < 64) events_.push_back({what, int16_t(me), cars_[me].x, cars_[me].z, much});
    }
    bool facing_clear(const Car&, float need, float time) const;
    float obstacle_ahead(Car&, int me, const Scene&, float look, float side, float& lead, float& left, float& right,
                         uint8_t& person);

    Net* net_ = nullptr;
    Settings set_;
    Dice dice_;
    std::vector<Car> cars_;
    std::vector<Vehicle> out_;
    std::vector<Event> events_;
    // Who is on a lane, front one first; who has leave for one; who is on his way to one.
    std::vector<On> on_;
    std::vector<uint32_t> on_first_, on_count_;
    std::vector<std::pair<uint16_t, uint16_t>> has_;            // lane -> (car, claim), chained
    std::vector<int32_t> has_head_, has_next_;
    std::vector<Coming> coming_;
    std::vector<int32_t> coming_head_, coming_next_;
    std::vector<uint16_t> touched_;
    std::vector<float> plead_;                                  // how long somebody has waited to be let into this turn
    // by junction: how long a roundabout is, how much of it is taken
    std::vector<float> ring_, load_;
    std::vector<Goal> goals_;
    float hour_was_ = -1;
    std::vector<uint8_t> edge_;                             // by goal, the map's edges only: somebody is looking at it
    int edges_ = 0;                                         // how many they are; they come first
    bool looked_at(uint16_t lane) const { for (int g = 0; g < edges_; ++g) if (goals_[size_t(g)].lane == lane) return edge_[size_t(g)] != 0; return false; }
    std::vector<uint16_t> cost_;                                // goal by lane: tenths of a second still to go
    std::vector<float> slow_;                                   // what a lane has lately cost beyond its due
    std::vector<int16_t> bay_car_;
    std::vector<uint16_t> near_lanes_;
    std::vector<float> near_weight_;
    std::vector<Obstacle> loose_;                               // cars where the lanes would not expect them
    struct Service { int8_t route, leg; int16_t car; float at, wait; int8_t turn = -1; bool astray = false; };      // a bus, wherever it is; turn: by a timetable; astray: the clock has leapt
    Book book(const Service&, float minute) const;
    std::vector<Service> service_;
    std::vector<float> leg_length_[2];
    std::vector<std::pair<float, uint16_t>> heap_;
    uint32_t seq_ = 1, ids_ = 1, tick_ = 0;
    int solving_ = 0;
    float at_x_ = 0, at_z_ = 0;                             // where she was a step ago
    float lead_x_ = 0, lead_z_ = 0;                         // how far the middle runs ahead of her
    Scene seen_;                                            // the eye of the last step
    std::vector<int> out_goal_, sight_first_;               // by EndKind; by lane, into sight_
    std::vector<std::pair<float, float>> out_at_;           // points along the country's roads
    std::vector<float> sight_;
    struct Hers { uint32_t crossing, bits; bool wait; };
    std::vector<Hers> hers_;                                // what she adds to the crossings' boards
    float out_x_ = 1e30f, out_z_ = 0, asks_ = 0, trouble_wait_ = 90;
    bool awake_ = false, milk_ = false;
    float near_x_ = 1e30f, near_z_ = 0, near_hour_ = -9, wanted_ = 0, everywhere_ = 0;
    Stats stats_;
};
} }
