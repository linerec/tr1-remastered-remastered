// The big stations as something to use: trains one walks into while they stand and rides on in, moving stairs that carry, a lattice at ten in
// the evening, the way round outside the town. One control step at a time and by the measures of city_deep_plan.h; no engine, no card.
//
// Places are in S for the hall and the platforms of the square, in the room's own metres at High Street and in the carriage (city_deep_folk.h
// has them the same). Until a train is well in the tunnel she stands in the very train that is drawn at the platform and goes with it; there,
// in the dark, she changes to kd_ride, which looks the same, and at the other end back again.
#pragma once
#include <algorithm>
#include <vector>
#include "city_deep_layout.h"

namespace trmod { namespace city { namespace deep {
struct Put { const char* name; Spot p; float yaw = 0, tilt = 0, scale = 1; Spot step; };          // tilt: about its own z; step: how far it came with the last control step

struct Travel {
    // ---- what the game says, every step
    int room = -1;                      // a Room, or -1: she is somewhere else
    Spot her;
    float hour = 12, rate = 20;
    bool sunday = false;
    // ---- what the game does then
    Spot carried;                       // she and everything that looks at her goes along by this: a stair, a train
    bool pushed = false;                // `her` is where she may be; her own step went into something
    struct Cut { int room = -1; Spot to; float turn = 0; } cut;       // she is there now; turn: added to her yaw in the axes of the rooms
    float dark = 0;                     // over the picture
    int minutes = 0;                    // so many go by on the town's clock at once
    const char* noise = nullptr;        // at `at` if given, else about her
    Spot at;
    const char* say = nullptr;          // a line of rooms_words
    // ---- what is going on
    double clock = 0;                   // of the lines
    bool aboard = false, tunnel = false;
    bool sill = false;                  // before an open door: the rail along the platform's edge is not for her now
    int line = 0, ahead = 0;            // of the train she is in; how many cars are behind hers
    float in_x = 0, in_z = 0;           // in her car: along it, forward; across, to the left of forward when below 0
    float gone = 0, way = 0, pace = 0, speed = 0;       // in the tunnel: seconds, metres, metres a second when it came in and now
    float midnight = -1;                // seconds since it struck twelve, while its train is due
    bool glad = false;                  // it was brought home: from then on it passes with its lamps lit
    int serial = 0;                     // of the train she sits in: the same faces in the tunnel
    // ---- down on a track. The front of a train kills; its side is a wall to whoever stands on the platform.
    static constexpr float kReach = 45;  // so far from the middle of a platform one can walk on its track, into the mouths of the tunnel
    int bed = -1;                       // the line whose bed she is on
    int near_ = -1;                     // ... or at whose edge she stands
    float coming = -1;                  // seconds until its train is where she is; 0 while it goes by; -1: none before the morning
    bool struck = false;                // in this very step
    Spot blow;                          // where it throws her, metres a second
    bool mortal = true;                 // said by the game
    int down = 0;                       // control steps since; below 0 the picture comes back
    bool risen = false;                 // in this very step: on the platform again
    int fell = -1;                      // the room it happened in
    bool on_track(int k, const Spot& p) const {              // p in the axes of room k: over a bed or in the mouth of its tunnel
        for (int l = firstLine(k); l < lastLine(k); ++l) {
            const Spot& r = rail(l).p;
            if (std::fabs(p.x - r.x) < kReach + 1 && std::fabs(p.z - r.z) < 2.2f && p.y - r.y > -1.5f && p.y - r.y < 4.2f) return true;
        }
        return false;
    }

    Layout layout[kRooms];
    bool timed = false, full = true;
    bool outside = false;
    double arrival = 0, departure = 0;
    Travel() {
        layout[Deep].rails[0]={{0,kFloor,kTrack},-32,32,-1,1.7f,true};
        layout[Deep].rails[1]={{0,kFloor,-kTrack},-32,32,1,1.7f,true};
        layout[High].rails[0].p={0,0,kHighTrack};
        layout[Back].rails[1].p={0,0,-9.1f};
    }
    const TrackBed& rail(int l) const { return layout[platform(l)].rails[l%2]; }
    bool ends(int l) const { return night() || (timed && stretch(l)==5); }
    bool goes[kLines] = {};                  // whether the train of this moment runs at all
    Train now(int l) const { Train t = run(l, clock); if (!goes[l]) { t.there = false; t.speed = t.door = 0; } return t; }
    bool night() const { return shut(hour); }
    bool behind_gate() const { return night() && (room == Hall || (room == High && her.z > kHighWall)); }
    static float stair_way(int i, float hour) { return i == 0 || (i == 1 && hour < 14) ? -1.f : 1.f; }        // along x: down is -1
    static float stair_height(float x) { return kFloor * clamp((kStairTop - x) / (kStairTop - kStairFoot)); }
    static float ahead_of(int l) { return l%2 ? -1.f : 1.f; }
    static float track(int l) { return l == 2 ? kHighTrack : l == 1 ? -kTrack : kTrack; }
    static float floor(int l) { return l == 2 ? 0.f : kFloor; }
    int next(int l) const { return full ? onward(l) : l==2 ? 1 : 2; }
    bool round() const { return full ? stretch(line)==5 : line==1; }
    float share() const { return clamp(float((clock-departure)/(std::max)(1.,arrival-departure))); }        // of the way to the next stop
    float due(int l, float x) const;       // x relative to rail(l).p.x
    Spot beside(int l, float x, float side) const;   // on the platform, before the door nearest to x: the way is always clear there
    bool wet = false;
    void step(float dt);
    void leave() { aboard = tunnel = false; dark = 0; }       // another scene took her away
private:
    int number_[kLines] = {};
    void settle();
    float say_ = 0;                                          // until the closed lattice may be spoken of again
    float was_[kLines] = {};                                      // phases of the lines, for what is heard once
    float hour_was_ = 12;
    void stairs(float dt);
    void gates();
    void edges();
    void lies();
    float from_ = 0;                                         // the side of the track she was last on
    int over_ = 0;                                           // the line that struck her
    void ride(float dt, float dx, float dz);
    void through(float dt);
    void heard();
    void inside_car(float& x, float& z, bool open) const;
    Spot before_;
};
// What moves in a room, in the axes of that room.
void dress(const Travel& t, Room room, std::vector<Put>& out);
// How far its lamps are up and how used the eye is to the dark there. night: of the sky, 0 .. 1.
void mood(const Travel& t, Room room, float night, float& lamps, float& day);
// How much of the way from a to b one sees, 0 .. 1: within the car she is in, or as far as the side of a train at the platform.
float seen_past(const Travel& t, int room, const Spot& a, const Spot& b);
} } }
