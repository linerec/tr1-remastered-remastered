// Lantern line. One control step at a time, even across midnight. No render or wall clock drives a door.
#pragma once
#include <cmath>
#include <cstring>
#include "city_rooms_gl.h"
#include "city_people.h"

namespace trmod { namespace city { namespace under {
enum Place { Hall, Central, Down, Up, Car, Stair, Lost, Old, High = Old, Great, Below, Ride, South, Sea, Ocean, Dock, Back, H2, H3, H4, H5, Count };       // from High on: city_deep.h
inline int place(const char* name) {
    constexpr const char* names[] = {"ku_h0", "ku_h1", "ku_p0", "ku_p1", "ku_car", "ku_spiral", "ku_lost", "kd_high", "kd_hall", "kd_deep", "kd_ride",
        "kd_south", "kd_sea", "kd_ocean", "kd_dock", "kd_back", "ku_h2", "ku_h3", "ku_h4", "ku_h5"};
    for (int i = 0; i < Count; ++i) if (!std::strncmp(name, names[i], 16)) return i;
    return -1;
}
inline float clamp(float x) { return x < 0 ? 0.f : x > 1 ? 1.f : x; }
inline float ease(float x) { x = clamp(x); return x * x * (3 - 2 * x); }
constexpr int Whole = 48 * 8, Veil = 6;                      // of the stairs, in steps of 1/30 s. They last until the world at their end is there and not a step longer; the dark at either end
constexpr int Hz = 30, Period = 60 * Hz, Open = 10 * Hz, Close = 25 * Hz, Leave = 28 * Hz;
struct Landing { int room; float x, z, yaw, y; };            // yaw in degrees of the room
struct Line {
    int rooms[Count] = {};
    int here = -1, tick = 0, trip = -1, stair = -1, end = 0, serial = 0;
    bool live = false, night = false, ticket = false, found = false, rise = false, last = false;
    float hour = 12, rate = 20;
    Landing move = {-1, 0, 0, 0, 0};
    bool deep = false;                                       // the big stations are there: stairs and lifts go to them
    Landing exit[4] = {};
    bool extended = false;
    int crossing = -1, held = 0;
    int leaving = -1, veil = 0;                              // of the dark at the end of the stairs, and after it
    bool ready = true;                                       // what lies at their end can be seen
    bool booking() const { return here==Hall || here==Central || here>=H2; }
    bool big() const { return here == High || here == Great || (here>=South && here<=Dock); }
    const char* message = nullptr;
    const char* noise = nullptr;

    // Where the stairs she is on come out.
    Landing goal() const {
        return crossing>=0 ? Landing{crossing,-17.8f,crossing==Back ? -1.69f : -3.21f,180,0} :
               end>=2 ? (rise ? Landing{H2+end-2,1.72f,-6.3f,0,0} : exit[end-2]) :
               rise ? Landing{Hall + end, 1.72f, -6.3f, 0, 0} : !deep ? Landing{Down + end, 1.72f, -3.15f, 180, 0} :
               end ? Landing{Great, -2.4f, -6.7f, 180, 10.4f} : Landing{High, -15.5f, -3.05f, 180, 0};
    }
    float shade() const {
        if (stair < 0) return ease(float(veil) / Veil);
        const float in = ease(1 - float(stair) / Veil), out = leaving >= 0 ? ease(float(leaving) / (Veil - 1)) : 0;
        return in > out ? in : out;
    }
    bool riding() const { return trip >= 0; }
    bool busy() const { return riding() || stair >= 0; }
    bool platform() const { return here == Down || here == Up; }
    bool open() const { return !night && tick >= Open && tick < Close; }
    float door() const { return night ? 0 : ease(float(tick - Open + Hz) / Hz) * ease(float(Close + Hz - tick) / Hz); }
    float time() const { return float(tick) / Hz; }
    float travel() const { return float(trip - Leave) / Hz; }
    float offset() const {
        const float t = time(), a = t < 8 ? t - 8 : t > 28 ? t - 28 : 0;
        return .77f * a * std::fabs(a);
    }
    float speed() const {
        const float t = travel();
        return clamp(t / 4) * clamp((40 - t) / 4);
    }
    // Integral of speed: 336 m from stop to stop.
    float distance() const {
        const auto ramp = [](float t, float length) { return t < 0 ? 0.f : t < length ? t*t/(2*length) : t - .5f*length; };
        const float t = travel();
        return 28.f / 3 * (ramp(t, 4) - ramp(t - 36, 4));
    }
    int minutes() const {
        if (night) return 16;
        if (tick <= Close) return 0;
        const int mins = int(std::ceil((68-time())*rate/60));
        return mins < 1 ? 1 : mins > 15 ? 15 : mins;
    }
    bool can(const char* name) const {
        if (busy()) return false;
        if (!std::strcmp(name,"ku_cross") || !std::strcmp(name,"ku_over")) return extended;
        if (!std::strcmp(name, "ku_steps") && here>=H2 && !extended) return false;
        if (!std::strcmp(name, "ku_board")) return platform() && open();
        if (!std::strcmp(name, "ku_edge")) return platform() && night;
        if (!std::strcmp(name, "ku_find")) return !found;
        return true;
    }
    void use(const char* name) {
        if (!can(name)) return;
        if (platform()) end = here - Down;
        if (!std::strcmp(name, "ku_coin") || !std::strcmp(name, "ku_grille")) {
            noise = ticket ? "paper_bag" : "coin_in";
            message = ticket ? "ku_have" : "ku_paid";
            ticket = true;
        } else if (!std::strcmp(name, "ku_check")) {
            message = ticket ? "ku_have" : "ku_need";
        } else if (!std::strcmp(name, "ku_sweet")) {
            noise = "coin_in"; message = "ku_cocoa";
        } else if (!std::strcmp(name, "ku_board")) {
            if (!ticket) { message = "ku_need"; return; }
            ticket = false;
            trip = tick;
            message = end ? "ku_to0" : "ku_to1";
            noise = "paper_bag";
        } else if (!std::strcmp(name,"ku_cross") || !std::strcmp(name,"ku_over")) {
            rise=here==Back; crossing=rise ? High : Back; stair=0; noise="room_latch";
        } else if (!std::strcmp(name, "ku_steps")) {
            crossing=-1;
            rise = platform() || big();
            end = here>=H2 ? 2+here-H2 : here>=South ? 2+here-South : big() ? here - High : rise ? end : here - Hall;
            stair = 0;
            noise = "room_latch";
        } else if (!std::strcmp(name, "ku_private") || !std::strcmp(name, "ku_edge")) {
            move = {Lost, 5.f, -2.5f, -90, 0};
            noise = "room_door";
        } else if (!std::strcmp(name, "ku_back")) {
            move = {Down + end, -1.48f, -4.2f, 90, 0};
            noise = "room_latch";
        } else if (!std::strcmp(name, "ku_find")) {
            found = true; noise = "paper_bag";
        } else if (!std::strcmp(name, "ku_exit")) {
            move = {Down + end, 3, -8.95f, 0, 0};
        }
    }
    void step(int room, float h) {
        if (room != here && busy()) trip = stair = leaving = -1;       // another scene took her away
        if (veil > 0) --veil;
        here = room;
        hour = h;
        const bool closed = h >= .5f && h < 5;
        if (!serial && !tick && closed) night = true;
        if (++tick == Period) { tick = 0; ++serial; }
        if (!closed) { if (night) tick = 0; night = last = false; }
        else if (!night && !riding()) {
            if (tick < 36 * Hz && (last || h < .8f)) last = true;
            else night = true;
        }
        if (riding()) {
            ++trip;
            if (trip == Close) { message = "ku_close"; noise = "whistle_guard"; }
            if (trip == Close + Hz) noise = "slam_train";
            if (trip == Leave + 8 * Hz || trip == Leave + 8 * Hz + 7 || trip == Leave + 32 * Hz) noise = "slam_train";
            if (trip == Leave + 10 * Hz) message = "ku_beacon";
            if (trip == Leave + 35 * Hz) noise = "air_brake";
            if (trip == Leave + 36 * Hz) message = end ? "ku_next0" : "ku_next1";
            if (trip >= Period + Open) {
                trip = -1;
                end = 1-end;
                move = {Down + end, 3, -8.95f, 0, 0};
                noise = "lift_doors"; message = "ku_gap";
            }
        } else if (stair >= 0) {
            ++stair;
            if (leaving < 0 && (ready || stair >= Whole - Veil)) leaving = stair < Veil ? Veil - stair : 0;       // still dark: then it is as near to the end
            if (leaving >= 0 && ++leaving >= Veil) { stair = leaving = -1; veil = Veil; move = goal(); }
        } else if (platform() && !night) {
            if (tick == 46 * Hz) message = (serial & 1) ? "ku_crumble" : "ku_property";
            if (tick == 2 * Hz) message = last ? "ku_last" : "ku_coming";
            if (tick == 7 * Hz) noise = "air_brake";
            if (tick == 9 * Hz) { noise = "lift_doors"; message = "ku_gap"; }
            if (tick == Close - 2 * Hz) { message = "ku_close"; noise = "whistle_guard"; }
            if (tick == Close + Hz) noise = "slam_train";
        }
    }
};
void dress(const Line& l, int at, int room, roomgl::State& state, std::vector<roomgl::Extra>& out);
void people(const Line& l, int at, const rooms::House& h, std::vector<Person>& out);
void eyes(const Line& l, float* from, float* look);
} } }
