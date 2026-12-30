// The rails, the stairs and the gate without a game: she walks where a person would.
#include "city_deep.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../src/city_deep.cpp"
float trmod::city::deep::car_sink(float) { return 0; }         // the crowd's, tested with it
using namespace trmod::city::deep;
static int bad = 0;
#define WANT(c, ...) do { if (!(c)) { ++bad; std::printf("line %d: ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)
constexpr float dt = 1.f / 30;
struct Walker {
    Travel t; float yaw = 0; int cuts = 0; float jump = 0;
    void go(float vx, float vz) {
        Spot was = t.her;
        t.her.x += vx * dt; t.her.z += vz * dt;
        t.step(dt);
        t.her.x += t.carried.x; t.her.y += t.carried.y; t.her.z += t.carried.z;
        if (t.cut.room >= 0) { t.room = t.cut.room; t.her = t.cut.to; yaw += t.cut.turn; ++cuts; }
        else { const float d = std::hypot(t.her.x - was.x, t.her.z - was.z); if (d > jump) jump = d; }
    }
    void to_door(int line) { const Train q = t.now(line); t.her.x += trmod::city::deep::clamp(q.x + car(1) + kDoor - t.her.x, -.2f, .2f); }
};
static void trip(int line, Room from, Room to, int then) {
    Walker w; w.t.room = from; w.t.hour = 12; w.t.her = {car(1) + kDoor, Travel::floor(line), Travel::track(line) + (line == 0 ? -3.f : 3.f)};
    w.t.full = false; // Old two-station files. city_deep_line_test covers the six-stop timetable.
    w.t.clock = 5; const float in = line == 0 ? 1.f : -1.f;
    int n = 0;
    while (!w.t.aboard && n++ < 30 * 200) {
        const bool open = w.t.now(line).speed == 0 && w.t.now(line).door > .6f;       // nothing but her own sense keeps her from the edge now
        w.go(0, open || std::fabs(w.t.her.z - Travel::track(line)) > 2.02f ? in * 1.4f : 0.f);
        WANT(!w.t.down, "killed at the edge of the platform");
        if (!w.t.aboard && std::fabs(w.t.her.z - Travel::track(line)) < 2.1f && w.t.now(line).door > .6f) WANT(w.t.sill, "the edge is shut before an open door");
        if (!w.t.aboard) WANT(w.t.now(line).door > .5f || std::fabs(w.t.her.z - Travel::track(line)) > 1.9f, "over the edge of line %d, door %.2f", line, w.t.now(line).door);
    }
    WANT(w.t.aboard, "line %d: never got in", line);
    for (int i = 0; i < 20; ++i) w.go(0, in * 1.4f);          // right through the car and against its far door
    WANT(w.t.aboard || line != 2, "through the far side");
    if (!w.t.aboard) { std::printf("  line %d: straight through and out at the other platform\n", line); while (!w.t.aboard && n++ < 30 * 400) w.go(0, w.t.now(line).speed == 0 && w.t.now(line).door > .6f ? -in * 1.4f : 0.f); }
    float dark = 0; int minutes = 0; bool stood = false;
    for (n = 0; n < 30 * 160 && !stood; ++n) {
        w.go(.3f * std::sin(n * .05f), .2f * std::cos(n * .07f));
        dark = std::fmax(dark, w.t.dark); minutes += w.t.minutes;
        if (!w.t.tunnel) { const Train q = w.t.now(w.t.line); WANT(w.t.aboard, "lost the train at phase %.1f", q.phase); if (!w.t.aboard) return;
            WANT(std::fabs(w.t.her.z - Travel::track(w.t.line)) < 1.3f, "beside the train"); stood = w.cuts == 2 && q.speed == 0 && q.door > .9f; }
    }
    WANT(stood && w.t.room == to && w.t.line == then, "line %d went to room %d, line %d", line, w.t.room, w.t.line);
    WANT((dark > .99f) == (line == 1) && minutes == (line == 1 ? 40 : 0), "dark %.2f, %d minutes", dark, minutes);
    // Out again on the side of the platform: to the nearest door first.
    const float out = w.t.line == 0 ? -1.f : 1.f, target = [&] { const Train q = w.t.now(w.t.line); float best = 1e9f, at = 0; for (int k = 0; k < 8; ++k) { const float x = q.x + car(k / 2) + (k % 2 ? kDoor : -kDoor); if (std::fabs(x - w.t.her.x) < best) { best = std::fabs(x - w.t.her.x); at = x; } } return at; }();
    for (n = 0; n < 400 && std::fabs(w.t.her.x - target) > .1f; ++n) w.go((target > w.t.her.x ? 1.4f : -1.4f), (Travel::track(w.t.line) - w.t.her.z) * 2);
    for (n = 0; n < 200 && w.t.aboard; ++n) w.go(0, out * 1.4f);
    for (n = 0; n < 40; ++n) w.go(0, out * 1.4f);
    WANT(!w.t.aboard && std::fabs(w.t.her.z - Travel::track(w.t.line)) > 1.9f, "could not get out of line %d: z %.2f", w.t.line, w.t.her.z);
    std::printf("line %d -> room %d: %d cuts, no step longer than %.2f m a tick, dark %.2f\n", line, w.t.room, w.cuts, w.jump, dark);
}
int main() {
    trip(0, Deep, High, 2); trip(2, High, Deep, 1); trip(1, Deep, High, 2);
    {   // stairs: standing still she goes down 0 and up 2
        Walker w; w.t.room = Hall; w.t.her = {14.5f, Travel::stair_height(14.5f), kStairZ[0]};
        int n = 0; while (w.t.her.x > kStairFoot + .05f && n < 3000) { w.go(0, 0); ++n; if (w.t.her.y < -1) w.t.room = Deep; }
        WANT(std::fabs(w.t.her.y - kFloor) < .2f && n < 30 * 45, "down: y %.2f after %d", w.t.her.y, n); std::printf("down in %.1f s\n", n * dt);
        w.t.her = {-14.5f, Travel::stair_height(-14.5f), kStairZ[2]}; n = 0; while (w.t.her.x < kStairTop - .05f && n < 3000) { w.go(0, 0); ++n; }
        WANT(std::fabs(w.t.her.y) < .2f, "up: y %.2f", w.t.her.y);
    }
    {   // the lattice: from outside no way in after ten, from inside a way out
        Walker w; w.t.room = Hall; w.t.hour = 22.3f; w.t.her = {22, 0, 0}; for (int i = 0; i < 200; ++i) w.go(-1.4f, 0); WANT(w.t.her.x > kGates, "through the lattice");
        w.t.hour = 21; for (int i = 0; i < 100; ++i) w.go(-1.4f, 0); WANT(w.t.her.x < kGates - 1, "gate shut by day");
        w.t.hour = 22.3f; for (int i = 0; i < 200; ++i) w.go(1.4f, 0); WANT(w.t.her.x > kGates + 1, "locked in");
        w.t.room = High; w.t.her = {-15.5f, 0, -3}; w.go(0, 0); for (int i = 0; i < 200; ++i) w.go(0, -1.4f); WANT(w.t.her.z > kHighWall, "through the lattice of High Street");
        w.t.her = {-15.5f, 0, -8}; w.go(0, 0); for (int i = 0; i < 200; ++i) w.go(0, 1.4f); WANT(w.t.her.z > kHighWall + 1, "locked in at High Street");
    }
    {   // midnight: one train, seen from behind the gate only
        Travel t; t.room = Hall; t.her = {10, 0, 9}; t.hour = 23.99f; t.step(dt); int seen = 0, runs = 0; bool was = false;
        for (int i = 0; i < 30 * 200; ++i) { t.hour = float(std::fmod(23.99 + i * dt * 20 / 3600., 24.)); t.step(dt); std::vector<Put> o; dress(t, Deep, o); bool g = false; for (const Put& p : o) g |= !std::strcmp(p.name, "kd_ghost_car"); seen += g; runs += g && !was; was = g; WANT(!t.now(0).there && !t.now(1).there && !t.now(2).there, "a day train at %.2f", t.hour); }
        WANT(runs == 1 && seen > 30 * 90, "midnight: %d trains, %.0f s", runs, seen * dt); std::printf("midnight: %d train, %.0f s in sight\n", runs, seen * dt);
    }
    {   // the last trains: nobody is left in one that vanishes, and none comes after them
        Travel t; t.room = Deep; t.her = {0, kFloor, 0}; float last = 0; int first = 0;
        for (int i = 0; i < 30 * 60 * 30; ++i) {
            t.hour = float(std::fmod(21.5 + i * dt * 20 / 3600., 24.)); bool was[3]; for (int l = 0; l < 3; ++l) was[l] = t.now(l).there;
            t.step(dt);
            for (int l = 0; l < 3; ++l) { const Train q = t.now(l); if (q.there && (t.hour >= 21 || t.hour < 2)) last = t.hour; if (q.there && !was[l] && t.hour > 5 && t.hour < 6) ++first; WANT(q.there || !was[l] || q.phase >= kGone - .1f || q.phase < 1, "line %d vanished at phase %.1f", l, q.phase); }
        }
        std::printf("last train gone at %.2f, %d trains before six\n", last, first); WANT(last > 22 && last < 22.4f && first > 0, "hours of the line");
    }
    for (int l : {0, 1, 2}) for (float x : {-44.f, -20.f, 0.f, 25.f, 44.f}) for (int god = 0; god < 2; ++god) {        // on the track: warned to the tenth of a second, killed once, up again
        Walker w; w.t.full = false; w.t.room = platform(l); w.t.hour = 12; w.t.clock = offset(l) + 60; w.t.mortal = !god;
        w.t.her = {x, Travel::floor(l) - .82f, Travel::track(l)}; w.go(0, 0); w.go(0, 0);
        WANT(w.t.bed == l && w.t.on_track(w.t.room, w.t.her) && w.t.coming > 20, "line %d at %.0f: bed %d, coming %.1f", l, x, w.t.bed, w.t.coming);
        const float said = w.t.coming; int n = 0, blows = 0, risen = 0; float dark = 0;
        for (; n < 30 * 100 && !w.t.struck; ++n) w.go(0, 0);
        WANT(w.t.struck && std::fabs(n * dt - said) < .15f, "line %d at %.0f: %.2f s said, %.2f s", l, x, said, n * dt);
        for (int i = 0; i < 90; ++i) { if (w.t.down > 0) w.t.room = w.t.fell; w.go(0, 0); blows += w.t.struck; risen += w.t.risen; dark = std::fmax(dark, w.t.dark); if (w.t.risen) WANT(w.t.her.y == Travel::floor(l) && std::fabs(w.t.her.z - Travel::track(l)) > 2.5f, "raised on the track"); }
        WANT(god ? !risen && !w.t.down && dark == 0 : risen == 1 && !blows && dark > .99f && w.t.dark == 0 && !w.t.down, "god %d: %d blows, %d risen, dark %.2f", god, blows, risen, dark);
    }
    {   // the side of a train is a wall from the platform, coming in or standing, and a train that has all but stopped does not kill
        Walker w; w.t.full = false; w.t.room = High; w.t.hour = 12; w.t.clock = offset(2) + 6; w.t.her = {-20, 0, kHighTrack + 2.6f};
        for (int i = 0; i < 30 * 40; ++i) { const Train q = w.t.now(2); const bool by = q.there && std::fabs(w.t.her.x - q.x) < 31 && q.door < .3f; w.go(0, by && !w.t.aboard ? -1.4f : 0.f); WANT(!w.t.struck && w.t.her.z > kHighTrack + 1.9f, "through the side, z %.2f", w.t.her.z); }
        w.t.her = {44, -.82f, kHighTrack}; w.t.clock = offset(2) + 60; w.go(0, 0); for (int i = 0; i < 60; ++i) w.go(1.4f, 0); WANT(w.t.her.x < Travel::kReach, "out of the end of the tunnel");
        w.t.her = {33, -.82f, kHighTrack}; w.t.clock = offset(2) + kStop + 1; w.go(0, 0); for (int i = 0; i < 60; ++i) w.go(-1.4f, 0); WANT(w.t.her.x > 31.2f && !w.t.down, "into the nose of a standing train");
        for (int i = 0; i < 30 * 30 && !w.t.struck; ++i) w.go(0, 0);
        WANT(w.t.struck, "it set off through her");
    }
    std::vector<Put> o; Travel t; t.room = Deep; for (int i = 0; i < 30 * 96; ++i) { t.her = {0, kFloor, 0}; t.step(dt); std::vector<Put> p; dress(t, Deep, p); if (p.size() > o.size()) o = p; }
    std::printf("at most %zu things to draw\n", o.size()); WANT(o.size() < 600, "too many");
    std::printf(bad ? "%d BAD\n" : "all right\n", bad); return bad != 0;
}
