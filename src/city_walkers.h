// The people of Kingsmere on foot. The town has a fixed number of citizens; each has a number, a home, an occupation
// and
// habits, and from those follows a day: when he leaves, where to, how long he stays. Nothing is stored of anybody who
// is out of sight. Ask the diary for any citizen at any hour and it answers; those who are out of doors near the middle
// of interest become walkers, and go on with the same day when they are followed. No game, no renderer.
#pragma once
#include "city_passing.h" // JOY q_folk
#include "city_mind.h"
#include "city_net.h"
#include "city_steps.h" // JOY folk

namespace trmod { namespace traffic { class Traffic; } }
namespace trmod { namespace walkers {
struct Person;
constexpr float kSeatFront = .54f * traffic::kMetre;          // from sitting hips to shoes

enum Doing : uint8_t {
    Away,
    Walk,
    Hurry,
    Run,
    Stand,
    WaitKerb,
    Queue,
    Sit,
    Lie,
    Lean,
    Talk,
    Browse,
    Call,
    Gape,
    Cower,
    Board
};
enum Mood : uint8_t { Calm, Cheerful, Tired, Wary, Angry, Scared };             // residents.h has the same
enum Extra : uint8_t { Umbrella = 1, Bag = 2, Child = 4, Old_ = 8, Tourist = 16, Uniform = 32 };
enum Purpose : uint8_t {
    AtHome,
    ToWork,
    ToSchool,
    ToShop,
    ToLunch,
    ToPub,
    ToHome,
    ToSee,
    ToMarket,
    ToRest,
    ToStation,
    Purposes
};

struct Pose { float x, y, z, yaw; };
struct Walker {
    Pose was, now;                      // the last two steps, for drawing between them
    float speed;                        // units/s
    // Walk, Hurry, Run: strides so far, a whole number at every left heel; else seconds
    float phase;
    uint32_t id, look;                  // the citizen, and the seed of his looks: the same all his life
    uint8_t doing, mood, extra, purpose;
    int16_t place;                      // where he is at, or on his way to
    int16_t with;                       // the slot of whoever he walks with, or -1
    // What he does of his own accord (city_mind.h, Move): act 0xFF nothing; hid: in a house for a minute, doing says Away
    uint8_t as = 0xFF;                  // Act he walks in, if it is not his own
    uint8_t act = 0xFF, manner = 0, eyes = 0;       // eyes: minds::Look
    bool arrived = false, hid = false;
    uint8_t visit = 0, work_clothes = 0;
    int16_t speaker = -1, facing = -1;
    bool leapt = false, struck = false; // out of the way of the player's car; it has touched him
    int32_t at = -1;
    uint16_t card = 0;
    int8_t off = 0;                     // on his way away from something, or up to it
    bool barred = false;                // he has stopped because there is no way through
    // Lara and he (city_crowd.h). touch: in the step it happens, crowd::How; turned: + the right shoulder ahead, sway: what
    // her hand does to him, right and ahead; both -127..127
    uint8_t touch = 0;
    int8_t turned = 0, sway[2] = {};
    int8_t kerb_look = 0;                 // JOY q_folk. Check traffic before stepping down.
    bool glances = false, smiles = false;       // at her, of his own accord
    bool gives = false;                 // he is making way for her, or her hand moves him
    uint8_t react = 0xFF;               // city::Act he does because of her, if he only stands there
};
// Somebody in a house with an inside, for whoever takes him as he takes a walker: the minds have him as a slot, numbers from Walkers::size()
// on (city_rooms.cpp). doing: Sit, Stand or Walk; Away: nobody. within: what he is there for; been: seconds since he came in.
enum Within : uint8_t { Afoot, AtTable, AtShelf, InLine, AtCounter, StandsThere };
struct Indoor { Walker w = {}; int16_t room = -1; uint8_t within = Afoot; float been = 0; };
// Who decides that: asked at decision points only, or when call()[slot] is set. Without it they only go their ways.
struct Line;
struct Will {
    minds::Move (*move)(int slot, double minute) = nullptr;
    bool (*where)(int32_t at, float& x, float& z) = nullptr;
    const uint8_t* (*call)() = nullptr;
    int (*alter)(uint32_t citizen, Line* lines, int n, int room) = nullptr;      // his day is no longer what his book says
    const minds::Shun* (*shun)(int& n) = nullptr;                               // what they keep clear of
    bool (*firm)(uint32_t citizen) = nullptr;                                   // Lara does not move him, he is on duty
};
struct Scene {
    float x = 0, z = 0;                 // what people gather round
    bool watched = false;
    float ex = 0, ez = 0, lx = 0, lz = 1, cone = .5f;           // as in city_traffic.h
    float far_ = 90 * traffic::kBlock;
    float hour = 12;
    float rate = 20;                    // game minutes a real one: how long a walk takes on the clock
    int day = 1;                        // 0 Sunday
    int plan = -1;                      // which day of the book: 0 Monday .. 6 Sunday, 7 school holidays; -1 from day
    float rain = 0;
    bool summer = false, snow = false;
    bool picnic = true;
    bool person = false;                // the player, on foot or in a car
    float px = 0, pz = 0, pvx = 0, pvz = 0, phalf = 110, plen = 110, pyaw = 0;
    double minute = 0;                  // of the town's clock, for whoever decides
    float pturned = 0;                  // her shoulders, radians, + the right one ahead
    float crowd = 1;                    // how people and Lara on foot get past each other: city_crowd.h; 0 the old rule
    // Does something solid that the net knows nothing of, a stall, stand between two points? nullptr: nobody can say.
    bool (*solid)(float x0, float z0, float x1, float z1) = nullptr;
    // Street physics at the walker's own height, including the treads underfoot.
    float (*floor)(float x, float y, float z) = nullptr;
    bool (*free)(float x, float y, float z) = nullptr;
    bool (*canopy)(float x, float y, float z) = nullptr;
    bool (*obstacle)(float x, float y, float z, float dx, float dy, float dz, float& nx, float& nz) = nullptr;
    // How much of its way somebody has gone, 0..1, who has been in such an act (city::ActAsideLeft..ActStaggered) for so long, and how
    // long it lasts. nullptr: a soft second.
    float (*stepped)(const Walker& w, uint8_t act, float since, float& lasts) = nullptr;
    struct Still { float x, z; };
    const Still* still = nullptr;       // people who are none of the book's and only stand there: one walks round them
    int stills = 0;
    struct Box { float x, z, fx, fz, hw, hd; bool stall; };
    const Box* boxes = nullptr;         // active market stalls & open seafront counters: walkers steer clear & never clip
    int nboxes = 0;
    bool market_ready = false;          // true once market::draw has reported active stalls/counters
    struct Ride {
        float x, y, z, yaw, vx, vz;
        float front, rear, half;
        uint8_t kind;                   // 0=bicycle, 1=moped/motorbike, 2=pushed bicycle
        bool bell;                      // bell rang recently
    };
    const Ride* rides = nullptr;
    int nrides = 0;
    struct Parked {
        float x, y, z, yaw;
        float front, rear, half;
    };
    const Parked* parked = nullptr;
    int nparked = 0;
};
struct Settings {
    int citizens = 9000;
    int most = 1500;
    float reach = 110 * traffic::kBlock;
    uint32_t seed = 1997;
};
struct Stats {
    int populate_us = 0, walkers_us = 0;
    int out = 0, waiting = 0, queueing = 0, sitting = 0, stuck = 0, most_stuck = 0, stepped = 0;
    // lost: found themselves beside their way, which must not happen; abroad_all: how many of all are out of doors
    // now
    int arrived = 0, astray = 0, hit = 0, citizens = 0, abroad = 0, abroad_all = 0, lost = 0;
};
struct Entry {                          // one line of a diary
    // hours; he sets off at from and is at the place from the end of the walk to until
    float from, until;
    uint16_t place;
    uint8_t purpose, doing;             // what he does there; Away: indoors
};
// One line of a day that somebody has written down (city_citizens.h). lead: he goes with him; with: who goes with him.
struct Line {
    float from = 4;                     // hours from four in the morning
    uint16_t place = 0;
    uint8_t purpose = 0, many = 0;
    bool inside = false;                // there he is indoors, whatever the place is
    int32_t lead = -1;
    uint16_t with[4]{};
};
// Who the citizens are, if it is known. Without it the walkers work out a day for everybody by themselves.
struct Book {
    virtual ~Book() = default;
    virtual int citizens() const = 0;
    virtual int day(uint32_t citizen, int plan, Line* out, int room) const = 0;         // plan: 0 Monday .. 6, 7 holidays
    virtual float pace(uint32_t citizen) const = 0;         // metres a second
    virtual uint8_t extra(uint32_t citizen) const = 0;
    virtual int home(uint32_t citizen) const = 0;
};
struct Handover { Pose pose; float vx, vz; uint32_t id, look; uint8_t mood, extra; };

class Walkers {
public:
    bool start(traffic::Net& net, const Settings& = Settings(), const Book* book = nullptr);
    void step(const Scene&, const traffic::Traffic&);
    // An emergency can hold the diary still while a walker takes a few unscheduled steps.
    void divert(int slot, const Walker& pose);
    bool (*diverted)(const Walker&) = nullptr;
    float (*injury)(uint32_t) = nullptr;

    int size() const { return int(out_.size()); }               // slots; doing == Away is an empty one
    const Walker& operator[](int slot) const { return out_[slot]; }
    Pose pose(int slot, float t) const;
    const Stats& stats() const { return stats_; }

    int citizens() const { return int(citizens_); }
    int places() const;
    int diary(uint32_t citizen, int day, Entry* lines, int room) const;         // his day, in order
    float arrives(uint32_t citizen, const Entry* lines, int i) const;           // when he gets to the i-th: hours, as his legs go
    int last_lost() const;                                      // for the tests: who was last found beside his way
    int slot_of(uint32_t citizen) const;                        // -1: indoors, or too far away
    void follow(int64_t citizen) { followed_ = citizen; }       // always out when his day says so; -1 nobody
    void alarm(float x, float z, float reach);                  // shots, screams: everybody runs
    void spectacle(float x, float z, float seconds);            // an accident: people stop and look
    // Somebody speaks to him: he stops and looks there, with those he walks with, and then goes on with his day.
    bool hold(uint32_t citizen, float x, float z, float seconds);
    void linger(uint32_t citizen, float seconds);            // two who talk have more to say
    const Book* book() const { return book_; }
    void think_with(const Will& w) { will_ = w; }
    bool take(int slot, Handover& out);                         // knocked down: gone from here
    // Somebody on duty (city_watch.h): out of a car and on foot, at that very spot, whatever his diary says; and into it again.
    int set_down(uint32_t citizen, float x, float z, float yaw);                // his slot; -1 there is no room
    void take_in(uint32_t citizen);
    bool kerb_for(float x, float z, float& kx, float& kz);      // where one gets out to be there soonest on foot; not the nearest road by the crow
    void release(uint32_t citizen);                             // his own day goes on from where he stands
    bool go_with(uint32_t citizen, uint32_t whom);              // he follows him from here on
    void go_alone(uint32_t citizen);                            // and no longer
    // For houses with an inside (city_rooms.cpp). keep: he is in there and does not come out by himself; let_out: now he
    // does, by that place's door, on his way to the next line of his diary. party: how many go about together, he the
    // first of them; 0 when he follows somebody. guise: what he looks like when he is about that business.
    // By the book everybody comes and goes for himself there: those who go together have the same lines.
    void keep(uint32_t citizen, bool on) { if (citizen < kept_.size()) kept_[citizen] = on; }
    bool let_out(uint32_t citizen, const Scene&);
    int party(uint32_t citizen) const;
    void known(std::vector<int> places) { known_ = std::move(places); }         // those with an inside: before anybody's diary is read
    Walker guise(uint32_t citizen, uint8_t purpose) const;
    int works_at(uint32_t citizen) const;                       // the place; -1 nowhere
    int lives_at(uint32_t citizen) const;
    float to_go(int slot) const;                                // along the ways he has chosen, metres; 0: he follows none
    // city_walk_crowd.inl. Those near a point as bodies, who = slot; what Lara's hand or shoulder does to one of them in
    // the step to come; whether he could stand there: no road, no house, no stall.
    int bodies(float x, float z, float reach, crowd::Body* out, int room) const;
    int near_walkers(float x, float z, float reach, int* out, int room) const;
    void nudge(const crowd::Push& p);
    bool can_stand(int slot, float x, float z, const Scene& w) const;
    void explain(int slot, char* text, int size) const;         // in a line, for whoever looks into it
    void clear();

private:
    struct Man {
        uint32_t id = 0;
        uint8_t doing = 0, mood = 0, extra = 0, purpose = 0, nleg = 0, leg = 0, there = 0, every = 1;
        bool back = false, last = false, crossing = false, bold = false, seated = false, fled = false, stared = false,
             struck = false;
        int16_t visit = -1;
        float ring_x = 0, ring_z = 0;
        bool mills = false;             // on the market, with every spot at the boards taken: he stands about in the aisle, or drifts
        uint8_t tries = 0;
        // over: the crossing whose carriageway he is on; aim: the place in his diary
        int16_t place = -1, with = -1, rank = 0, over = -1, aim = -1;
        uint16_t way = 0;
        float s = 0, d = 0;             // along the way from its node a, and to the left of it
        float lane = 0;                 // the side of the pavement he likes, -1..1
        float x = 0, z = 0, y = 0, vx = 0, vz = 0, yaw = 0, pace = 0;
        // ax az: where he was some seconds ago
        float phase = 0, wait = 0, until = 0, stuck = 0, fear = 0, fx = 0, fz = 0, stare = 0, chat = 0, ax = 0, az = 0,
              since = 0, push = 0, swept = 0;     // swept: the crowd takes him where he does not want to go
        float left = 0, right = 0;
        float rest = 0, folded = 0, skirt = 0, turn = 0;
        city::Course course; // JOY folk
        float gait() const {
            const float paceLimit = (doing==Run || leapt ? 4.5f : doing==Hurry ? 3.f : 2.f) * traffic::kMetre;
            return brisk>paceLimit ? brisk : paceLimit;
        }
        uint16_t route[64]{};           // ways to come; the high bit: from b to a
        float ox = 0, oz = 0, oyaw = 0; // where he was the step he was thought about before this one
        float fax = 1e9f, faz = 1e9f, fay = 0, lift = 0;    // where the floor was asked for last, the ground there, how far above it he stood
        float clx = 0, clz = 0, clear = 0;      // the way he looked along last, and how much of it is still known to be free
        float party = 0;                // which side of the one he goes with
        uint16_t line = 0;              // of the book: which one of today's he is at
        // What the mind wants of him: ask, seconds until it is asked again; halt: he stands where he walked; aside: on a
        // detour, his own way goes on from there; goal: straight to a point near by, gr how near
        uint8_t as = 0xFF;                  // Act he walks in, if it is not his own
    uint8_t act = 0xFF, manner = 0, look = 0;
        bool halt = false, aside = false, trip = false, goal = false, hid = false, arrived = false, leapt = false;
        int32_t at = -1;
        uint16_t card = 0;
        float ask = 1, gx = 0, gz = 0, gr = 0;
        // off: 1 away from fx fz until he is offr from it, -1 up to it; near_: what others keep clear of does not stop him
        int8_t off = 0;
        uint8_t haste = 0;
        bool near_ = false, barred = false, slips = false, own_ = false;      // slips: out by a way that leads nearer first; own_: off of his own accord, the mind has said nothing
        float brisk = 0;                // metres a second he has been told to go
        float offr = 0, shy = 0;        // shy: how much wider a berth than others he gives it
        uint32_t turned = 0;            // the step he last looked for a way round it
        uint8_t turns = 0;              // and how often he has
        passing::Bend bend;
        bool outer = false;
        float partner_side = 0, kerb_check = 0;
        crowd::V2 inland;
        crowd::Nearby by;               // what he makes of Lara
    };
    void grid();
    void conversations(const Scene&);
    void add_to_grid(int me);
    bool vacant(const Man&, int first, const int* party, int count) const;
    uint32_t fill_ = 0;
    bool placing_ = false;
    int64_t deadline_ = 0;
    bool route(Man&, int place);
    bool route(Man&, uint32_t way, float s, float x, float z);
    bool up_to(Man&);
    bool way_at(float x, float z, float reach, uint16_t& way, float& s) const;
    bool wake(const Scene&, uint32_t citizen, bool anywhere, int outing = -1);
    struct Outing { uint16_t from, to; uint8_t purpose, trade; };
    std::vector<Outing> outings_;
    std::vector<int16_t> visiting_;
    std::vector<std::vector<uint16_t>> nearby_;
    unsigned next_outing_ = 0, guest_ = 0;
    float centre_x_ = 0, centre_z_ = 0;
    int opening_ = -1;
    void invitations(const Scene& w);
    void invite(const Scene& w, unsigned count);
    void errand(Man&, int me, const Scene&);
    void set_out(Man&, int me, int place);
    void think(Man&, int me, const Scene&, float dt);
    void stand(Man&, int me, const Scene&, float dt);
    void steer(Man&, int me, const Scene&, float dt, float px, float pz, float top, bool walls, float left, float right,
               float nx, float nz, float d);
    void arrive(Man&, int me, const Scene&);
    void heed(Man&, int me, const Scene&, float dt);            // what the mind wants
    void flee(Man& m, int me, float x, float z);
    void let_go(Man&, int me);
    void leave_place(Man&, int me);
    bool mill(Man&, int me, const Scene&);
    // city_walk_off.inl
    void shunning();
    float widest(uint32_t way, float s, const minds::Shun&) const;
    float clear_of(float x, float z) const;
    bool shut(int place, float shy) const;
    bool into(const Man&, float look) const;
    int instead_of(int place, float shy) const;
    bool elsewhere(Man&, int me);
    void rouse(Man&, int me);
    void turn_from(Man&, float x, float z) const;
    void go_off(Man&);
    bool off_next(Man&);
    bool escape(Man&, float far_);
    bool off_done(Man&, int me);
    void off_stop(Man&);
    void set_off(Man&, int me, const minds::Move&, bool walks);
    void keep_clear(Man&, int me);
    void make_room(Man&, int me, float dt);
    // city_walk_crowd.inl
    static crowd::Manners manners(uint32_t citizen, uint8_t extra);
    crowd::Body body(int slot) const;
    bool minds_her(const Scene& w) const { return w.person && w.crowd > 0 && w.phalf < .5f * traffic::kMetre; }
    void sense(Man&, int me, const Scene&, float dt);
    void touched(Man&, int me, const Scene&, float dt);
    float lets_go(Man&, const Man& a, const Scene&, float dt);
    void take_step(Man&, uint8_t act, float x, float z);
    void go_step(Man&, int me, const Scene&, float dt);
    crowd::V2 gives(Man&, int me, const Scene&, float dt, float px, float pz, float room_left, float room_right);
    void remove(int me);
    void populate(const Scene&);
    bool hidden(const Scene&, float x, float z, float near_) const;
    int pick(uint32_t seed, uint32_t kinds, float x, float z, float reach) const;
    int book_day(uint32_t citizen, Line* out, int room) const;
    int written(uint32_t citizen, Line* out, int room) const;   // his lines of today out of the book
    void company(Man&, int me, const Line&);                    // who goes on with him from here, and who does not
    int lead(uint32_t citizen) const;                           // the citizen he goes about with
    void person(uint32_t citizen, Person& out) const;
    float pace(uint32_t citizen) const;
    float walk_hours(int from, int to, float pace) const;       // on the clock, by the crow and a third
    int now_line(const Entry* e, int n, float hour) const;
    void queue_spot(int place, int rank, float& x, float& z, float& yaw, float rain = 0.f, float* out_s = nullptr) const;
    void alight_at(int stop, const Scene& w);
    void build_vehs(const Scene& w);
    bool safe_spot(const Man& m, float tx, float tz, const Scene& w, bool allow_road) const;
    bool clear_of_vehs(float x, float y, float z, float pad, const Man* from=nullptr) const;
    void dodge_traffic(Man& m, const Scene& w, float dt);
    void spot(int place, int rank, float& x, float& z, float& yaw) const;
    passing::View view_{};
    void leave_room(const Scene&);
    void pass_step(Man&, int, const Scene&, float);
    void space(Man&, int me, const Scene&, float dt);

    traffic::Net* net_ = nullptr;
    const traffic::Traffic* traffic_ = nullptr;
    Settings set_;
    const Book* book_ = nullptr;
    Will will_;
    int plan_ = 0;
    uint32_t citizens_ = 0, cursor_ = 0, tick_ = 0;
    float rain_ = 0;                                        // of this step: umbrellas need more room in a queue
    int64_t followed_ = -1;
    std::vector<Man> men_;
    std::vector<Walker> out_;
    std::vector<int32_t> slot_;                                 // citizen -> slot
    std::vector<uint8_t> taken_;                                // guests at every place
    int around_ = 0;                                            // how many are within fifteen metres of her
    int square_ = 0;                                            // how many are at a stall of the market or on their way to one
    int milling_ = 0;                                           // Man::mills, and who is with them
    std::vector<uint8_t> side_;                                 // where several have room: which of their spots are taken
    std::vector<uint16_t> by_kind_[traffic::PlaceKinds];
    std::vector<uint8_t> by_market_;                            // within thirty metres of a pitch: the market draws people there on its days
    std::vector<std::pair<float, uint16_t>> homes_;             // by the room in them, added up
    std::vector<int32_t> cell_, next_;                          // who is near whom
    std::vector<int32_t> cell_used_;
    struct VehBox {
        float x, y, z, sn, cs, vx, vz, speed;
        float front, rear, half, rad;
        uint8_t kind;                   // 0=car/bus/van, 1=bicycle, 2=moped/moto, 3=parked car, 4=pushed bike
        bool heavy, bell;
    };
    static constexpr int kVCells = 64;
    static constexpr float kVCell = 8 * traffic::kBlock;
    std::vector<VehBox> vehs_;
    std::vector<int16_t> vcell_, vnext_, vcell_used_;
    std::vector<float> path_cost_;
    std::vector<uint32_t> path_mark_;
    std::vector<int32_t> path_from_;
    std::vector<std::pair<float, uint16_t>> heap_;
    uint32_t mark_ = 0;
    struct Sight { float x, z, left; };
    std::vector<Sight> sights_;
    std::vector<std::vector<int16_t>> line_;                    // who stands in line at a place, first one first
    std::vector<float> late_;                                   // hours a citizen is behind his diary
    std::vector<float> crowd_;                                  // people to the square metre on every way, lately
    std::vector<uint8_t> kept_;
    static constexpr int kShun = 12;
    minds::Shun shun_[kShun] = {};
    int nshun_ = 0;
    uint32_t barred_key_ = 0;
    std::vector<uint8_t> barred_;                               // by way: 1 there is no passing it far enough off, 2 for those who are shy of it
    std::vector<int> known_;
    std::vector<uint16_t> done_;                                // the last line of it he has been to: day and number
    std::vector<int> spare_;
    float reach_ = 0, rate_ = 20, at_x_ = 0, at_z_ = 0;        // at: where she was a step ago
    int routes_ = 0, abroad_ = 0, lost_ = -1;
    Stats stats_;
    traffic::Dice dice_;
};
} }
