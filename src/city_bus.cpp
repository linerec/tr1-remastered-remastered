// See city_bus.h.
#include "city_bus.h"

#include <algorithm>
#include <atomic>
#include <cmath>

#include "city_address.h"
#include "city_cars.h"
#include "city_game.h"
#include "city_life.h"
#include "city_moves.h"
#include "city_people.h"
#include "city_sound.h"
#include "city_traffic.h"
#include "citytape.h"
#include "common.h"
#include "game_tr1.h"
#include "machines.h"
#include "year.h"
#if __has_include("city_rooms_rail.h")
#include "city_rooms_rail.h"                            // the ticket, and what is painted over the picture
#endif
#ifdef ROOMS_RAIL_TICKETS
#define BUS_RAIL 1
#endif
#if __has_include("hud.h")
#include "hud.h"
#define BUS_HUD 1
#endif

namespace trmod { namespace city {
namespace {
constexpr float kX0 = kX * 1024.f, kZ0 = kZ * 1024.f, kY0 = 2560.f, kPi = 3.14159265f, M = traffic::kMetre;
constexpr int kFare = 70;                               // pence, any distance: the Corporation cannot add
template <class T> T& at(uint8_t* p, uint32_t off) { return *reinterpret_cast<T*>(p + off); }

// Seats she may choose: metres of the bus, left of its middle, over the street, ahead of the middle of the model.
struct Seat { float left, up, ahead; bool top; };
const Seat kSeats[] = {{.76f, 3.50f, 3.22f, true}, {-.76f, 3.50f, 3.22f, true}, {.84f, 3.50f, -.05f, true}, {-.84f, 3.50f, -.05f, true}, {.84f, 3.50f, -3.95f, true},
                       {.84f, 1.86f, 1.40f, false}, {-.84f, 1.86f, 1.40f, false}, {.84f, 1.86f, -1.75f, false}};
constexpr int kSeatsN = int(sizeof kSeats / sizeof *kSeats);
constexpr float kDoorLeft = 1.24f, kDoorAhead = 3.95f;

struct Ride_ {
    int slot = -1;
    uint32_t id = 0;
    int seat = 0;
    bool outside = false, paid_again = false;
    float yaw0 = 0, sat = 0;                            // where it looked when she got in; seconds since
    uint32_t keys = 0;                                  // held a tick ago
    int32_t at[3] = {};                                 // where the bus had her last
    bool put = false;
    int stop_was = -1;
} r;
struct Glide { float left = 0, from[3] = {}, look[3] = {}; } glide;           // from the last picture to the next owner of the camera
constexpr float kGlide = .8f;
std::atomic<bool> hidden{false};
struct Words { std::wstring text; float left = 0; } said;
int reading = -1;                                       // the stop whose timetable is open
float reading_x = 0, reading_z = 0;
uint32_t dice = 1997;
unsigned roll(unsigned n) { dice = dice * 1664525u + 1013904223u; return (dice >> 12) % n; }
bool korean() { return quest_in_korean(); }

struct Line { const wchar_t *en, *ko; };
const Line kBoarding[] = {
    {L"Seventy. Sit where you like. Most do.", L"70\ud39c\uc2a4\uc694. \uc544\ubb34 \ub370\ub098 \uc549\uc73c\uc138\uc694. \ub2e4\ub4e4 \uadf8\ub7ec\ub2c8\uae4c\uc694."},
    {L"No climbing on the outside, miss. I've read the papers.", L"\ubc14\uae65\uc5d0 \ub9e4\ub2ec\ub9ac\uae30 \uc5c6\uae30\uc785\ub2c8\ub2e4. \uc2e0\ubb38 \ubd24\uc5b4\uc694."},
    {L"We leave when the clock says. The clock and I have an understanding.", L"\uc2dc\uac04 \ub418\uba74 \ub5a0\ub0a9\ub2c8\ub2e4. \uc2dc\uacc4\ud558\uace0\ub294 \uc598\uae30\uac00 \ub410\uc5b4\uc694."},
    {L"Front seat upstairs is free. It's always the grown-ups who ask.", L"2\uce35 \ub9e8 \uc55e\uc790\ub9ac \ube44\uc5c8\uc5b4\uc694. \uaf2d \uc5b4\ub978\ub4e4\uc774 \ubb3b\ub354\ub77c\uace0\uc694."},
    {L"Mind the tractor. I mean me. I'll be minding the tractor.", L"\ud2b8\ub799\ud130 \uc870\uc2ec\ud558\uc138\uc694. \uc544\ub2c8, \uc81c\uac00 \uc870\uc2ec\ud560\uac8c\uc694."},
    {L"Exact money. Now there's a thing.", L"\uc794\ub3c8\uc744 \ub531 \ub9de\ucdb0 \uc624\uc2dc\ub2e4\ub2c8. \ubcc4\uc77c\uc774\ub124\uc694."}};
const Line kPenniless[] = {
    {L"Nothing on you? Get in. Tell nobody, it isn't that sort of bus.", L"\ud55c \ud47c\ub3c4 \uc5c6\uc5b4\uc694? \ud0c0\uc138\uc694. \uc18c\ubb38\ub0b4\uc9c0\ub294 \ub9c8\uc2dc\uace0\uc694."},
    {L"You own a manor and no seventy pence. In you get.", L"\uc800\ud0dd\uc740 \uc788\ub294\ub370 70\ud39c\uc2a4\uac00 \uc5c6\uc73c\uc2dc\ub2e4\ub2c8. \uc77c\ub2e8 \ud0c0\uc138\uc694."}};
const Line kAllChange = {L"All change. Or don't, it's going back anyway.", L"\uc885\uc810\uc785\ub2c8\ub2e4. \uc548 \ub0b4\ub9ac\uc154\ub3c4 \ub429\ub2c8\ub2e4. \uc5b4\ucc28\ud53c \ub3cc\uc544\uac00\uc694."};

void speak(const Line& l) { said = {korean() ? l.ko : l.en, 4.5f}; }

struct Frame { float o[3], f[3], l[3], u[3], yaw; };    // city units: the model's origin on the street, ahead, left, up
bool frame(int slot, float share, Frame& a) {
    const traffic::Traffic* const t = life_traffic();
    CarPose now;
    if (!t || !life_pose(slot, now)) return false;
    const auto p = t->pose(slot, share);
    const auto& v = (*t)[slot];
    // The model stands a little off the middle between its axles: life_pose knows by how much.
    const float mid = (v.now.x - now.p[0]) * std::sin(v.now.yaw) + (v.now.z - now.p[2]) * std::cos(v.now.yaw);
    const float s = std::sin(p.yaw), c = std::cos(p.yaw), sp = std::sin(p.pitch), cp = std::cos(p.pitch);
    a = {{p.x - s * mid, p.y, p.z - c * mid}, {s * cp, sp, c * cp}, {-c, 0, s}, {-s * sp, cp, -c * sp}, p.yaw};
    return true;
}
void put(const Frame& a, float left, float up, float ahead, float* out) {
    for (int k = 0; k < 3; ++k) out[k] = a.o[k] + M * (a.l[k] * left + a.u[k] * up + a.f[k] * ahead);
}
float minute() { return life_minute(); }

// ---- the train
struct Rail {
    int row = -1, train = 0, stage = 0;
    int32_t from[3] = {};                               // where she stood, on the platform
    int16_t yaw = 0;
    float side = 1, sat = 0, went = 0, look = 0;        // which window; seconds; metres since it left
    float dark = 0;                                     // the tunnel's page, seconds to go
    bool used = false, outside = false, through = false;
    Carriage now, was;
} trip;                                                 // not "rail": that is a namespace of city_rooms_rail.h
#ifdef BUS_RAIL
void rail_stage(int n) { if (trip.stage != n) { trip.stage = n; city::rail::aboard(n); } }
#else
void rail_stage(int n) { trip.stage = n; }
#endif
// Back on the platform she left from, or out of the door while it stands there.
void rail_end(uint8_t* it) {
    if (it) {
        std::copy(trip.from, trip.from + 3, &at<int32_t>(it, tr1::ITEM_POS_X));
        at<int16_t>(it, tr1::ITEM_ROT_Y) = trip.yaw;
        at<int16_t>(it, tr1::ITEM_SPEED) = at<int16_t>(it, tr1::ITEM_FALL_SPEED) = 0;
    }
    rail_stage(0);
    trip = {};
    hidden = false;
    glide = {};
}
void rail_tick(uint8_t* it) {
    if (trip.dark > 0) {                                // the tunnel, or a guard who has opinions
        trip.dark -= 1 / 30.f;
        if (trip.dark <= 0) {
            [[maybe_unused]] const bool through = trip.through;
            rail_end(it);
#ifdef BUS_RAIL
            if (through) city::rail::line("bh_ride_back");
#endif
        }
        return;
    }
    trip.sat += 1 / 30.f;
    if (trip.sat > .35f) hidden = true;
    const float none[3] = {};
    trip.was = trip.now;
    const bool there = moves_carriage(trip.row, none, trip.now);
    if (there && trip.now.speed > 0) trip.went += trip.now.speed / 30;
#ifdef BUS_RAIL
    if (trip.went > 20 && !trip.used) { trip.used = true; city::rail::ticket_used(); }
#endif
    if (!there || trip.went > 930) { trip.dark = 8; trip.through = true; rail_stage(2); log("train: into the hill after %.0f m", trip.went); return; }
    rail_stage(trip.outside ? 0 : 1);
    if (at<int16_t>(it, tr1::ITEM_HITPOINTS) <= 0) { rail_end(it); return; }
    // She goes along on its rails: nothing of the town is where a train is.
    at<int32_t>(it, tr1::ITEM_POS_X) = int32_t(std::lround(trip.now.p[0] + kX0));
    at<int32_t>(it, tr1::ITEM_POS_Y) = int32_t(std::lround(kY0 - trip.now.p[1]));
    at<int32_t>(it, tr1::ITEM_POS_Z) = int32_t(std::lround(trip.now.p[2] + kZ0));
    at<int16_t>(it, tr1::ITEM_SPEED) = at<int16_t>(it, tr1::ITEM_FALL_SPEED) = 0;
}
float g_door[2] = {};                                      // the open one she has been offered last, level coordinates
bool rail_key(uint8_t* it, bool act, std::wstring& prompt, float x, float z, float up) {
    const bool ko = korean();
    if (trip.dark > 0) return true;
    if (trip.row >= 0) {
        if (trip.now.wait >= 0) {
            if (act && trip.sat > 1) {
#ifdef BUS_RAIL
                city::rail::line("bh_ride_off");
#endif
                rail_end(it);
            } else prompt = ko ? L"\uae30\ucc28\uc5d0\uc11c \ub0b4\ub9ac\uae30" : L"Get off the train";
        } else if (act) {                               // fifty pounds, in those days
#ifdef BUS_RAIL
            city::rail::line("bh_ride_cord");
#endif
            trip.dark = 3;
            rail_stage(2);
        } else prompt = ko ? L"\ube44\uc0c1 \ub048 \ub2f9\uae30\uae30" : L"Pull the cord";
        return true;
    }
    const float me[3] = {x, up, z};
    Carriage c;
    if (!moves_carriage(-1, me, c) || c.wait < 0 || c.away > 1.9f || std::fabs(c.p[1] - up) > 900) return false;
    const float s = (std::max)(-c.half, (std::min)(c.half, (x - c.p[0]) * c.ax + (z - c.p[2]) * c.az));          // p is its middle: the place beside her
    g_door[0] = c.p[0] + c.ax * s + kX0; g_door[1] = c.p[2] + c.az * s + kZ0;
#ifdef BUS_RAIL
    int train = -1, to = -1;
    if (!city::rail::ticket(train, to)) { prompt = ko ? L"\ud45c\ub294 \ub9e4\ud45c\uc18c\uc5d0\uc11c \ud31d\ub2c8\ub2e4" : L"Tickets are sold in the booking hall"; return true; }
    if (train != c.train) { prompt = ko ? L"\uc774 \uae30\ucc28\uac00 \uc544\ub2d9\ub2c8\ub2e4: \uac74\ub108\ud3b8 \uc2b9\uac15\uc7a5" : L"Not this one: the other platform"; return true; }
    if (!act) { prompt = ko ? city::rail::ticket_name(to, true) + L"\ud589 \uae30\ucc28 \ud0c0\uae30" : L"Board the train to " + city::rail::ticket_name(to, false); return true; }
    trip = {};
    trip.row = c.row;
    trip.train = c.train;
    trip.now = trip.was = c;
    std::copy(&at<int32_t>(it, tr1::ITEM_POS_X), &at<int32_t>(it, tr1::ITEM_POS_X) + 3, trip.from);
    trip.yaw = at<int16_t>(it, tr1::ITEM_ROT_Y);
    glide.left = kGlide;
    log("train: Lara boards %d, to %d, it leaves in %.0f s", c.train, to, c.wait);
    return true;
#else
    (void)act; (void)it;
    return false;
#endif
}
// Her eyes: just outside the glass, for the frame of the window is painted over the picture and the carriage has no inside.
bool rail_view(float* from, float* look, float dx, float dy, float dz) {
    Carriage c;
    const float none[3] = {};
    if (!moves_carriage(trip.row, none, c)) c = trip.now;
    if (trip.outside) {
        for (int k = 0; k < 3; ++k) look[k] = c.p[k];
        look[1] += 1.8f * M;
        const float l = (std::max)(std::sqrt(dx * dx + dy * dy + dz * dz), 1.f), back = 16 * M;
        from[0] = look[0] - dx / l * back; from[1] = look[1] + (std::max)(1.f * M, -dy / l * back + 1.5f * M); from[2] = look[2] - dz / l * back;
        return true;
    }
    const float sx = -c.az * trip.side, sz = c.ax * trip.side;          // out of the window
    from[0] = c.p[0] + sx * 1.46f * M; from[1] = c.p[1] + 2.32f * M; from[2] = c.p[2] + sz * 1.46f * M;
    // She turns her head, but not further than one does at a window.
    const float turn = std::remainder(std::atan2(dx, dz) - trip.look, 2 * kPi), a = std::atan2(sx, sz) + (std::max)(-.95f, (std::min)(.95f, turn));
    const float tilt = (std::max)(-.35f, (std::min)(.35f, std::atan2(dy, std::hypot(dx, dz)) + .16f));
    look[0] = from[0] + std::sin(a) * std::cos(tilt) * 2000; look[1] = from[1] + std::sin(tilt) * 2000; look[2] = from[2] + std::cos(a) * std::cos(tilt) * 2000;
    return true;
}

void get_off(uint8_t* it, bool thrown) {
    Frame a;
    float p[3] = {};
    traffic::Traffic* const t = life_traffic();
    const traffic::Net* const n = life_net();
    if (n && frame(r.slot, 1, a)) {
        put(a, kDoorLeft + .75f, 0, kDoorAhead, p);
        at<int32_t>(it, tr1::ITEM_POS_X) = int32_t(std::lround(p[0] + kX0));
        at<int32_t>(it, tr1::ITEM_POS_Z) = int32_t(std::lround(p[2] + kZ0));
        at<int32_t>(it, tr1::ITEM_POS_Y) = int32_t(std::lround(kY0 - n->height(p[0], p[2])));
        at<int16_t>(it, tr1::ITEM_ROT_Y) = int16_t(int((a.yaw - kPi / 2) * (65536.f / 6.2831853f)));      // her back to the bus
    }
    if (t) t->aboard(r.slot, false);
    log("bus: Lara gets off%s", thrown ? " (it is gone)" : "");
    r = {};
    hidden = false;
    glide.left = kGlide;
}
}

bool bus_aboard() { return r.slot >= 0 || trip.row >= 0; }
int bus_slot() { return r.slot; }
bool bus_hides_her() { return hidden.load(std::memory_order_relaxed); }

std::wstring bus_stop_name(int stop, bool ko) {
    const traffic::Net* const n = life_net();
    if (!n || stop < 0 || stop >= int(n->stops.n)) return L"";
    const auto& s = n->stops[uint32_t(stop)];
    if (s.z < 0) {                                      // out in the country: the nearest of its names
        static const struct { float x, z; const wchar_t *en, *ko; } kNames[] = {
            {82, 88, L"Croft Manor", L"\ud06c\ub85c\ud504\ud2b8 \uc800\ud0dd"}, {93, 107, L"St Bride's Church", L"\uc138\uc778\ud2b8 \ube0c\ub77c\uc774\ub4dc \uad50\ud68c"},
            {74, 176, L"Coast Lane", L"\ud574\uc548\uae38"}, {36, 219, L"Home Farm", L"\ub18d\uc7a5"}, {109, 356, L"Bellweather Point", L"\ubca8\uc6e8\ub354 \uacf6"},
            {26, 448, L"Long Hare Down", L"\ub871\ud5e4\uc5b4 \uc5b8\ub355"}};
        const wchar_t* best = L"";
        float least = 1e30f;
        for (const auto& q : kNames) {
            const float d = std::hypot(q.x - kX - s.x / 1024, q.z - kZ - s.z / 1024);
            if (d < least) { least = d; best = ko ? q.ko : q.en; }
        }
        return best;
    }
    int own = -1, cross = -1;
    streets_at(s.x / 1024, s.z / 1024, own, cross);
    const char* const name = own >= 0 ? kStreet[own].name : "";
    if (const wchar_t* const read = ko ? tape::street_ko(name) : L""; read && read[0]) return read;        // as the map has it
    return std::wstring(name, name + strlen(name));
}

void bus_before() {
    if (!bus_aboard()) return;
    if (const uint8_t* const it = tr1::lara_item(); it && r.slot >= 0 && r.put) {      // a save was loaded, or something else has taken her away
        const auto* const p = reinterpret_cast<const int32_t*>(it + tr1::ITEM_POS_X);
        if (std::abs(p[0] - r.at[0]) > 2500 || std::abs(p[2] - r.at[2]) > 2500) {
            if (traffic::Traffic* const t = life_traffic()) t->aboard(r.slot, false);
            log("bus: she is somewhere else");
            r = {};
            glide = {};
            hidden = false;
            return;
        }
    }
    auto& flags = *reinterpret_cast<uint32_t*>(g_base + tr1::RVA_INPUT_FLAGS);
    auto* const axes = reinterpret_cast<int16_t*>(g_base + tr1::RVA_INPUT_AXES);
    uint32_t held = flags & (1u | 2u | 4u | 8u | tr1::IN_JUMP);
    if (flags & 0x400) held |= 4;                       // the step keys, and the stick: a full turn is 256 either way
    if (flags & 0x800) held |= 8;
    if (axes[0] < -150) held |= 4; else if (axes[0] > 150) held |= 8;
    if (axes[1] > 150) held |= 1; else if (axes[1] < -150) held |= 2;
    flags &= tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN;            // the rest of her sits still
    axes[0] = axes[1] = 0;
    const uint32_t fresh = held & ~r.keys;
    r.keys = held;
    if (trip.row >= 0) {
        if (trip.sat < .6f || trip.dark > 0) return;
        if (fresh & tr1::IN_JUMP) { trip.outside = !trip.outside; glide.left = kGlide; }
        else if (fresh & 15 && !trip.outside) { trip.side = -trip.side; glide.left = kGlide; }       // over to the other window
        return;
    }
    if (r.sat < .6f) return;
    if (fresh & tr1::IN_JUMP) { r.outside = !r.outside; glide.left = kGlide; return; }
    if (r.outside) return;
    int to = r.seat;
    if (fresh & 12) for (int k = 0; k < kSeatsN; ++k) {     // the next one on this deck
        to = (to + (fresh & 8 ? 1 : kSeatsN - 1)) % kSeatsN;
        if (kSeats[to].top == kSeats[r.seat].top) break;
    }
    if ((fresh & 1 && !kSeats[r.seat].top) || (fresh & 2 && kSeats[r.seat].top)) to = kSeats[r.seat].top ? 5 : 0;        // the stairs
    if (to != r.seat) { r.seat = to; glide.left = kGlide; }
}

void bus_after(uint8_t* it) {
    if (said.left > 0) {
        said.left -= 1 / 30.f;
#ifdef BUS_HUD
        hud::say(hud::Room, {korean() ? L"\ubc84\uc2a4 \uae30\uc0ac" : L"Driver", said.text, 1, 0});
#endif
    }
    if (trip.row >= 0 && it) { rail_tick(it); return; }
    if (r.slot < 0 || !it) return;
    traffic::Traffic* const t = life_traffic();
    const traffic::Net* const n = life_net();
    if (!t || !n || (*t)[r.slot].doing == traffic::Nothing || (*t)[r.slot].id != r.id || !t->bus(r.slot).there || at<int16_t>(it, tr1::ITEM_HITPOINTS) <= 0) { get_off(it, true); return; }
    r.sat += 1 / 30.f;
    if (r.sat > .35f) hidden = true;
    t->aboard(r.slot, true);
    Frame a;
    if (!frame(r.slot, 1, a)) return;
    float p[3];
    put(a, 0, 0, 0, p);
    at<int32_t>(it, tr1::ITEM_POS_X) = int32_t(std::lround(p[0] + kX0));
    at<int32_t>(it, tr1::ITEM_POS_Z) = int32_t(std::lround(p[2] + kZ0));
    at<int32_t>(it, tr1::ITEM_POS_Y) = int32_t(std::lround(kY0 - n->road(p[0], p[2])));
    at<int16_t>(it, tr1::ITEM_ROT_Y) = int16_t(int(std::remainder(a.yaw, 2 * kPi) * (65536.f / 6.2831853f)));
    at<int16_t>(it, tr1::ITEM_SPEED) = at<int16_t>(it, tr1::ITEM_FALL_SPEED) = 0;
    std::copy(&at<int32_t>(it, tr1::ITEM_POS_X), &at<int32_t>(it, tr1::ITEM_POS_X) + 3, r.at);
    r.put = true;
    const auto b = t->bus(r.slot);
    if (b.stands && b.stop != r.stop_was && b.next < 0 && r.stop_was != -1) speak(kAllChange);
    r.stop_was = b.stands ? b.stop : -2;
}

bool bus_door(float& x, float& z) { x = g_door[0]; z = g_door[1]; return true; }
bool bus_key(uint8_t* it, bool act, std::wstring& prompt) {
    traffic::Traffic* const t = life_traffic();
    const traffic::Net* const n = life_net();
    if (!t || !n || !it) return false;
    if (trip.row >= 0) return rail_key(it, act, prompt, 0, 0, 0);
    const bool ko = korean();
    if (r.slot >= 0) {
        const auto b = t->bus(r.slot);
        const std::wstring next = bus_stop_name(b.next, ko);
        if (b.stands && r.sat > 1) {
            if (act) { get_off(it, false); return true; }
            prompt = (ko ? L"\ub0b4\ub9ac\uae30: " : L"Get off: ") + bus_stop_name(b.stop, ko);
        } else if (next.empty()) prompt = ko ? L"\uace7 \uc885\uc810" : L"The end of the line is near";
        else if (b.rang || b.last) prompt = ko ? L"\ub2e4\uc74c \uc815\ub958\uc7a5: " + next : L"Stopping at " + next;
        else {
            if (act) { t->ring(r.slot); return true; }
            prompt = ko ? L"\ubca8 \ub204\ub974\uae30 (\ub2e4\uc74c: " + next + L")" : L"Ring the bell (next: " + next + L")";
        }
        return true;
    }
    if (at<uint16_t>(it, tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) return false;
    const float x = float(at<int32_t>(it, tr1::ITEM_POS_X)) - kX0, z = float(at<int32_t>(it, tr1::ITEM_POS_Z)) - kZ0, up = kY0 - float(at<int32_t>(it, tr1::ITEM_POS_Y));
    if (rail_key(it, act, prompt, x, z, up)) return true;
    for (int i = 0; i < t->size(); ++i) {               // a bus of ours with its doors open
        const auto& v = (*t)[i];
        if (v.kind != traffic::BusK || v.doing != traffic::Serving || std::fabs(v.now.x - x) > 4500 || std::fabs(v.now.z - z) > 4500 || std::fabs(v.now.y - up) > 500) continue;
        const auto b = t->bus(i);
        Frame a;
        float door[3];
        if (!b.stands || t->due(b.route, b.leg, b.stop, 0) < 0 || !frame(i, 1, a)) continue;
        put(a, kDoorLeft + .5f, 0, kDoorAhead, door);
        if (std::hypot(door[0] - x, door[2] - z) > 1.9f * M) continue;
        g_door[0] = door[0] + kX0; g_door[1] = door[2] + kZ0;
        // At its terminus it is about to go the other way.
        const auto& route = n->routes[uint32_t(b.route)];
        const int leg = b.next < 0 ? b.leg ^ 1 : b.leg, last = n->chains[route.stops[leg] + route.nstops[leg] - 1u];
        if (!act) {
            const std::wstring to = bus_stop_name(last, ko);
            prompt = ko ? L"9\ubc88 \ubc84\uc2a4 \ud0c0\uae30: " + to + L" \ubc29\uba74, 70\ud39c\uc2a4" : L"Board the 9 to " + to + L", 70p";
            return true;
        }
        const bool paid = machines::pay(kFare);
        if (paid) { const float s[3] = {door[0], door[1] + 500, door[2]}; citysound::play("coins", s); }
        dice ^= uint32_t(minute() * 97) + v.id;
        speak(paid ? kBoarding[roll(6)] : kPenniless[roll(2)]);
        r = {};
        r.slot = i;
        r.id = v.id;
        r.yaw0 = a.yaw;
        r.stop_was = -1;
        glide.left = kGlide;
        reading = -1;
        t->aboard(i, true);
        log("bus: Lara boards the %d at stop %d, %s", b.number, b.stop, paid ? "paid" : "on the house");
        return true;
    }
    // The timetable at the pole.
    int pole = -1;
    for (uint32_t i = 0; i < n->stops.n && pole < 0; ++i) {
        const auto& s = n->stops[i];
        if (std::fabs(s.x - x) > 900 || std::fabs(s.z - z) > 900 || std::hypot(s.x - x, s.z - z) > 1.7f * M || std::fabs(n->height(s.x, s.z) - up) > 400) continue;
        for (const auto& q : n->times) {
            const auto& route = n->routes[q.route];
            for (int k = 0; k < route.nstops[q.leg]; ++k) if (n->chains[route.stops[q.leg] + uint32_t(k)] == i) pole = int(i);
        }
    }
    if (pole < 0 || (reading >= 0 && std::hypot(x - reading_x, z - reading_z) > 1.2f * M)) reading = -1;
    if (pole < 0) return false;
    if (act) { reading = reading < 0 ? pole : -1; reading_x = x; reading_z = z; }
    if (reading < 0) { prompt = ko ? L"\uc2dc\uac04\ud45c \ubcf4\uae30" : L"Read the timetable"; return true; }
    // Whichever way it goes from here: at a terminus that is the way back.
    for (const auto& q : n->times) {
        const auto& route = n->routes[q.route];
        const int first = n->chains[route.stops[q.leg ^ 1] + route.nstops[q.leg ^ 1] - 1u], last = n->chains[route.stops[q.leg] + route.nstops[q.leg] - 1u];
        bool here = first == pole;
        for (int k = 0; k + 1 < route.nstops[q.leg]; ++k) here |= int(n->chains[route.stops[q.leg] + uint32_t(k)]) == pole;
        if (!here) continue;
        const std::wstring to = bus_stop_name(last, ko);
        const float now = minute();
        std::wstring line;
#ifdef BUS_HUD
        hud::Panel p;
        p.title = ko ? L"9\ubc88  " + to + L" \ubc29\uba74" : L"9   to " + to;
        p.side = bus_stop_name(pole, ko);
#endif
        bool said_next = false;
        for (int k = 0; k < q.count; ++k) {
            const float due = t->due(q.route, q.leg, pole, k);
            if (due < 0) break;
            wchar_t time[16], wait[48] = L"";
            swprintf_s(time, L"%02d.%02d", int(due) / 60 % 24, int(due) % 60);
            const bool next = !said_next && due >= now - 4;
            if (next) { said_next = true; swprintf_s(wait, ko ? L"%d\ubd84 \ub4a4" : L"in %d minutes", (std::max)(0, int(due - now))); }
            line += (line.empty() ? L"" : L"  ") + std::wstring(next ? L"[" : L"") + time + (next ? L"]" : L"");
#ifdef BUS_HUD
            p.rows.push_back({time, wait, due < now - 4, false});
            if (next) p.at = k;
#endif
        }
#ifdef BUS_HUD
        p.foot = ko ? L"\uc2dc\uac04\uc740 \ub300\uac1c \ub9de\uc2b5\ub2c8\ub2e4. \ud2b8\ub799\ud130\ub294 \uc801\ud600 \uc788\uc9c0 \uc54a\uc2b5\ub2c8\ub2e4." : L"Times are true as a rule. The tractor is not shown.";
        p.keys = {{L"{use}", ko ? L"\ub2eb\uae30" : L"Close"}};
        hud::panel(&p);
        prompt.clear();
#else
        prompt = L"9 > " + to + L":  " + line;
#endif
        return true;
    }
    return true;
}

bool bus_camera(int* x, int* y, int* z, int* tx, int* ty, int* tz) {
    if (!bus_aboard() && glide.left <= 0) return false;
    const float at_[3] = {*x - kX0, kY0 - *y, *z - kZ0}, to[3] = {*tx - kX0, kY0 - *ty, *tz - kZ0};
    float from[3] = {at_[0], at_[1], at_[2]}, look[3] = {to[0], to[1], to[2]};
    const float share = (std::min)(1.f, (std::max)(0.f, float(*reinterpret_cast<const int32_t*>(g_base + tr1::RVA_FRAME_FRAC)) / 256.f));
    Frame a;
    if (trip.row >= 0) {
        if (trip.sat < .1f) trip.look = std::atan2(to[0] - at_[0], to[2] - at_[2]);
        rail_view(from, look, to[0] - at_[0], to[1] - at_[1], to[2] - at_[2]);
    } else if (r.slot >= 0 && frame(r.slot, share, a)) {
        // The game's own free look says where she looks; the bus turns it along, as it turns her.
        float dx = to[0] - at_[0], dy = to[1] - at_[1], dz = to[2] - at_[2];
        const float l = (std::max)(std::sqrt(dx * dx + dy * dy + dz * dz), 1.f);
        const auto* const host = *reinterpret_cast<uint8_t* const*>(g_base + tr1::RVA_IFACE_PTR);
        const float turn = host && (host[tr1::IFACE_FLAGS] & 2) ? std::remainder(a.yaw - r.yaw0, 2 * kPi) : 0.f, c = std::cos(turn), s = std::sin(turn);
        const float vx = (dx * c + dz * s) / l, vz = (dz * c - dx * s) / l, vy = dy / l + .16f;          // the game looks down on her; she looks ahead
        if (r.outside) {
            float mid[3];
            put(a, 0, 3.f, 0, mid);
            const float back = 12.5f * M;
            for (int k = 0; k < 3; ++k) look[k] = mid[k];
            from[0] = mid[0] - vx * back; from[1] = mid[1] + (std::max)(.6f * M, 3.f * M - vy * back); from[2] = mid[2] - vz * back;
            if (const traffic::Net* const n = life_net()) from[1] = (std::max)(from[1], n->height(from[0], from[2]) + 1.2f * M);
        } else {
            const Seat& q = kSeats[r.seat];
            put(a, q.left, q.up, q.ahead, from);
            look[0] = from[0] + vx * 2000; look[1] = from[1] + vy * 2000; look[2] = from[2] + vz * 2000;
        }
    }
    static uint64_t was = 0;
    const uint64_t now = GetTickCount64();
    const float dt = was && now - was < 200 ? float(now - was) / 1000 : .016f;
    was = now;
    if (glide.left > 0) {
        glide.left -= dt;
        const float t = 1 - (std::max)(glide.left, 0.f) / kGlide, e = t * t * (3 - 2 * t);
        if (t < .06f || (glide.from[0] == 0 && glide.from[2] == 0)) { if (glide.from[0] == 0) { std::copy(at_, at_ + 3, glide.from); std::copy(to, to + 3, glide.look); } }
        for (int k = 0; k < 3; ++k) { from[k] = glide.from[k] + (from[k] - glide.from[k]) * e; look[k] = glide.look[k] + (look[k] - glide.look[k]) * e; }
        if (glide.left <= 0) { std::copy(from, from + 3, glide.from); std::copy(look, look + 3, glide.look); }
    } else { std::copy(from, from + 3, glide.from); std::copy(look, look + 3, glide.look); }
    if (!bus_aboard() && glide.left <= 0) { glide = {}; return false; }
    *x = int(std::lround(from[0] + kX0)); *y = int(std::lround(kY0 - from[1])); *z = int(std::lround(from[2] + kZ0));
    *tx = int(std::lround(look[0] + kX0)); *ty = int(std::lround(kY0 - look[1])); *tz = int(std::lround(look[2] + kZ0));
    seen_from(*x, *y, *z);
    return true;
}

// Somebody else is always going to town: more of them when the town goes to work and comes home, few late at night.
// Also seated holidaymakers in motorcoaches on Ringway and the coast road.
void bus_riders(std::vector<Person>& out, float ex, float ez) {
    const traffic::Traffic* const t = life_traffic();
    if (!t) return;
    struct Place { float left, ahead, floor, ceil; };
    // bus_double: lower floor 0.70 (rows -3.30..+0.65, +1.50 left wheelarch at 1.06; NO right seat at +1.39 where the stair is),
    // upper floor 2.42 (rows -4.00..+0.80 both sides, +1.60..+3.20 left only, +3.95 front both sides). ahead = row_z + 0.04 on cushion.
    static const Place kDouble[] = {
        { .95f,  .69f, .70f, 2.36f}, {-.54f, -.10f, .70f, 2.36f}, {-.95f, -.89f, .70f, 2.36f}, { .54f, -2.47f, .70f, 2.36f},
        { .95f, -3.26f, .70f, 2.36f}, { .95f, 1.54f, 1.06f, 2.36f}, {-.95f, -2.47f, .70f, 2.36f}, { .95f, -.89f, .70f, 2.36f},
        { .95f,  3.99f, 2.42f, 4.18f}, {-.95f,  3.99f, 2.42f, 4.18f}, { .95f,  2.44f, 2.42f, 4.18f}, { .95f,  1.64f, 2.42f, 4.18f},
        {-.54f, -.76f, 2.42f, 4.18f}, {-.95f, -2.36f, 2.42f, 4.18f}, { .54f, -3.16f, 2.42f, 4.18f}, { .95f, -3.96f, 2.42f, 4.18f}};
    // bus_single: floor 0.64, rows -4.45..+1.95 step 0.80, cushion centre row_z + 0.04, ceiling 2.86
    static const Place kSingle[] = {
        {-.95f,  1.99f, .64f, 2.84f}, { .95f,  1.19f, .64f, 2.84f}, {-.54f,  .39f, .64f, 2.84f}, { .95f, -.41f, .64f, 2.84f},
        {-.95f, -1.21f, .64f, 2.84f}, { .54f, -2.01f, .64f, 2.84f}, {-.95f, -2.81f, .64f, 2.84f}, { .95f, -3.61f, .64f, 2.84f},
        {-.54f, -1.21f, .64f, 2.84f}, { .54f,  1.19f, .64f, 2.84f}, { .95f, -4.41f, .64f, 2.84f}, {-.95f, -4.41f, .64f, 2.84f}};
    // motorcoach: high floor 1.08, rows -4.50..+2.70 step 0.80, cushion centre row_z + 0.04, rack/ceiling 2.66
    static const Place kCoach[] = {
        { .95f,  2.74f, 1.08f, 2.74f}, {-.95f,  2.74f, 1.08f, 2.74f}, { .95f,  1.94f, 1.08f, 2.74f}, {-.54f,  1.14f, 1.08f, 2.74f},
        { .95f,   .34f, 1.08f, 2.74f}, {-.95f,  .34f, 1.08f, 2.74f}, { .54f, -.46f, 1.08f, 2.74f}, {-.95f, -1.26f, 1.08f, 2.74f},
        { .95f, -2.06f, 1.08f, 2.74f}, {-.54f, -2.86f, 1.08f, 2.74f}, { .95f, -3.66f, 1.08f, 2.74f}, {-.95f, -4.46f, 1.08f, 2.74f}};
    static const char* const kWho[] = {"oldwoman", "man", "woman", "oldman", "youngwoman", "youngman", "officewoman", "schoolgirl"};
    const float hour = year::hour();
    const bool rush = (hour > 7.4f && hour < 9.4f) || (hour > 16.f && hour < 18.6f);
    for (int i = 0; i < t->size(); ++i) {
        const auto& v = (*t)[i];
        const bool is_coach = v.kind == traffic::Coach;
        if ((v.kind != traffic::BusK && !is_coach) || v.doing == traffic::Nothing || std::hypot(v.now.x - ex, v.now.z - ez) > 92 * 1024.f) continue;
        CarPose whole;
        char kind[24];
        if (!life_pose(i, whole)) continue;
        car_kind(whole.number, kind, sizeof kind);
        const bool single = !std::strcmp(kind, "bus_single");
        const bool coach_m = !std::strcmp(kind, "motorcoach");
        if (!single && !coach_m && std::strcmp(kind, "bus_double")) continue;
        Frame a, b;
        if (!frame(i, 0, a) || !frame(i, 1, b)) continue;
        const Place* const seats = coach_m ? kCoach : single ? kSingle : kDouble;
        const unsigned nseats = coach_m ? 12u : single ? 12u : 16u;
        const unsigned many = is_coach ? 6u + v.seed % 6u
                              : !v.route ? 0u
                              : hour < 6 || hour > 23 ? 1u
                              : hour > 20 ? 2u + v.seed % 3u
                              : rush ? (single ? 7u : 10u) + v.seed % 4u
                              : (single ? 4u : 5u) + v.seed % 5u;
        for (unsigned k = 0; k < nseats && out.size() + 1 < kPeople; ++k) {
            const uint32_t h = traffic::mix(v.id * 131u + k * 7919u);
            if (h % nseats >= many + 1u) continue;
            const auto& q = seats[k];
            const unsigned who = is_coach ? 6u : ((hour > 7.7f && hour < 9) || (hour > 15.3f && hour < 16.6f) ? 8u : 7u);
            const unsigned look = people_look(kWho[(h >> 12) % who], h);
            const float tall = people_height(look);
            // Sit solidly on the cushion, clamped so tall heads never clip the window frame or ceiling
            const float up = (std::min)(q.floor, q.ceil - .08f - .45f - .50f * tall);
            Person p = {};
            put(a, q.left, up, q.ahead, p.was.p);
            put(b, q.left, up, q.ahead, p.now.p);
            p.was.yaw = a.yaw; p.now.yaw = b.yaw;
            p.now.act = p.was.act = uint8_t(h >> 8 & 3 ? ActSit : ActSitRead);
            p.now.since = p.was.since = 9.f + float(h % 90);
            p.before = p.now.act;
            p.look = uint16_t(look);
            out.push_back(p);
        }
    }
}

void bus_test(const char* what) {
    traffic::Traffic* const t = life_traffic();
    const traffic::Net* const n = life_net();
    uint8_t* const it = tr1::lara_item();
    if (!t || !n || !it) { log("bus: no traffic here"); return; }
    char word[24] = {};
    int k = 0;
    sscanf_s(what, "%23s %d", word, unsigned(sizeof word), &k);
    const std::string op = word;
    const float x = float(at<int32_t>(it, tr1::ITEM_POS_X)) - kX0, z = float(at<int32_t>(it, tr1::ITEM_POS_Z)) - kZ0;
    if (op == "who") {
        const auto s = t->stats();
        log("bus: %02d:%02d, %d drivers, %d in the country; she is %s", int(minute()) / 60, int(minute()) % 60, s.driving, s.country, r.slot >= 0 ? "aboard" : trip.row >= 0 ? "in the train" : "on foot");
        for (int i = 0; i < t->size(); ++i) {
            const auto& v = (*t)[i];
            if (v.doing == traffic::Nothing || !(v.route == 9 || n->lanes[v.lane].flags & traffic::Country)) continue;
            log("bus:   slot %d kind %d route %d doing %d at level %.1f %.1f, %.1f up, %.1f m/s, lamps %d", i, v.kind, v.route, v.doing, v.now.x / 1024 + kX, v.now.z / 1024 + kZ, v.now.y, v.speed / M, v.lamps);
        }
    } else if (op == "board") {
        float best = 1e30f;
        int slot = -1;
        for (int i = 0; i < t->size(); ++i) {
            const auto& v = (*t)[i];
            const float d = std::hypot(v.now.x - x, v.now.z - z);
            if (v.kind == traffic::BusK && v.doing == traffic::Serving && v.route == 9 && d < best) { best = d; slot = i; }
        }
        Frame a;
        float p[3];
        if (slot < 0 || !frame(slot, 1, a)) { log("bus: none stands anywhere"); return; }
        put(a, kDoorLeft + .7f, 0, kDoorAhead, p);
        at<int32_t>(it, tr1::ITEM_POS_X) = int32_t(std::lround(p[0] + kX0));
        at<int32_t>(it, tr1::ITEM_POS_Z) = int32_t(std::lround(p[2] + kZ0));
        at<int32_t>(it, tr1::ITEM_POS_Y) = int32_t(std::lround(kY0 - n->height(p[0], p[2])));
        std::wstring words;
        bus_key(it, true, words);
    } else if (op == "seat") { r.seat = (std::max)(0, (std::min)(kSeatsN - 1, k)); glide.left = kGlide; }
    else if (op == "outside") { r.outside = trip.outside = k != 0; glide.left = kGlide; }
    else if (op == "ring") t->ring(r.slot);
    else if (op == "off") { if (trip.row >= 0) rail_end(it); else if (r.slot >= 0) get_off(it, false); }
    else if (op == "break") {
        float best = 1e30f;
        int slot = -1;
        for (int i = 0; i < t->size(); ++i) {
            const auto& v = (*t)[i];
            const float d = std::hypot(v.now.x - x, v.now.z - z);
            if (v.doing == traffic::Driving && !v.route && v.speed > 4 * M && d < best) { best = d; slot = i; }
        }
        log("bus: %s", slot >= 0 && t->fail(slot) ? "a car near her gives up" : "none that could break down");
    } else log("bus: who | board | seat 0..7 | outside 0|1 | ring | off | break");
}
} }
