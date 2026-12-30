// Inside bike.cpp. Kingsmere's motorcycles, mopeds and bicycles (city_twos.h): getting on, riding, falling, getting off
// again and picking one up that lies. They ride as the Home's motorbike and bicycle do (bike_sim.h); two_rider.h carries
// the movements of these over to the other machines. In the town a bike is a prop with a body: it is taken out when she
// gets on, and goes back on its stand, or falling, where she leaves it.
namespace two {
constexpr int PICKUP = 135;                          // Lara picks something up from the floor
constexpr float GRAB = 42, UP = 54, DONE = 65;       // of it: her hands are down; the back is straight again; the end
constexpr float LIFT_FROM = 145;                     // so far beyond the grip on the ground she kneels
constexpr float BESIDE_ANIM = 378;                   // where the getting on and off begins and ends

struct Session {
    bool ready = false, ask = false, lifting = false;
    int thing = -1, missed = 0;
    city::TwoKind kind;
    Ride r;
    bike::Tuning tune;
    cycle::Hop hop;
    rider::Machine from, to;
    rider::Fit fit;
    city::TwoShown shown;
    float from_y = 0, crank = 0, down = 0, soft = 0;            // soft: what a blow may take before she comes off
    float t = 0, roll = 0, x = 0, y = 0, z = 0;                 // picking up: the time in the clip; how it lay
    int side = 1;
    bool active() const { return ready && (ask || thing >= 0); }
};
Session now;

// The riding code above works on g_ride: hers for as long as one of these stands.
struct Lent {
    Lent() { swap(); }
    ~Lent() { swap(); }
    static void swap() { std::swap(g_ride, now.r); std::swap(g_tuning, now.tune); }
};
// The harbour is as good as a wall to it.
struct Ground : GameWorld {
    using GameWorld::GameWorld;
    bike::Ground at(float x, float y, float z) override {
        bike::Ground g = GameWorld::at(x, y, z);
        city::Ground under;
        if (!g.wall && city::ground(x, y - 200, z, under) && under.water) g.wall = true;
        return g;
    }
};

street::Frame frame_of(int anim, float tick) {
    uint8_t* const rec = anim_rec(anim);
    const uint8_t* const data = at<uint8_t*>(rec, 0);
    const int rate = (std::max)(1, int(rec[8])), last = (at<int16_t>(rec, tr1::ANIM_FRAME_END) - first_frame(anim)) / rate;
    const float k = clampf(tick / rate, 0, float(last));
    const int i = (std::min)(int(k), last);
    street::Frame a{}, b{};
    std::memcpy(&a, data + i * 80, 80);
    std::memcpy(&b, data + (std::min)(i + 1, last) * 80, 80);
    street::Frame f = a;
    street::blend(f, a, b, k - i);
    return f;
}
const street::Rig& rig() { return veh_rt::rider_contact_rig(); }
const poses::Clip* clip(const char* name) { return poses::bank().find(0, name); }
bool pedals() { return now.kind.pedals; }

void setup() {
    Session& t = now;
    const auto& k = t.kind;
    const street::V grip{k.grip[0], k.grip[1], k.grip[2]}, seat{0, k.seat[1], k.seat[2]}, peg{k.peg[0], k.peg[1], k.peg[2]};
    t.to.head = {0, k.head[1], k.head[2]};
    t.to.rake = k.rake;
    if (k.pedals) {
        t.from = rider::home_cycle();
        t.to.hips = seat + street::V{0, -44, 30};
        t.to.grip = grip + street::V{0, -14, -26};
        t.to.ankle = peg + street::V{0, -51, -38};
        t.tune = cycle::tuning();
        speeds::quicken(t.tune);
        t.tune.climb = 130;
        t.soft = 38;
    } else {
        const bool big = k.mass > 150;
        t.from = rider::home_bike();
        t.to.hips = seat + street::V{0, -50, -8};
        t.to.grip = grip + street::V{0, -13, -31};
        t.to.ankle = peg + street::V{2, -57, -30};
        t.tune = bike::Tuning();
        t.tune.top = big ? 250.f : 118.f;
        t.tune.accel = big ? 6.2f : 2.7f;
        t.tune.brake = big ? 7.f : 5.f;
        t.tune.circle = big ? 780.f : 560.f;
        t.tune.side = big ? 10.5f : 7.5f;
        t.tune.lean_max = big ? .74f : .5f;
        t.tune.climb = 130;
        speeds::quicken(t.tune);
        t.soft = big ? 78.f : 48.f;
    }
    t.tune.tyre = k.radius;
    t.fit = rider::fit(k.pedals ? clip("cycle.pedal")->at(0) : frame_of(g_data.anim + A_DRIVE, 0), rig(), t.from, t.to, k.pedals ? 190.f : 0.f);
}

// What her hands and feet do on Home's machine, and here. turned: the bars there.
rider::Holds holds(float turned, float time) {
    const Session& t = now;
    rider::Holds h;
    for (int i = 0; i < 2; ++i) {
        const bool left = i == 0;
        h.hand0[i] = rider::on_bars(t.from, rider::flip(t.from.grip, left), turned);
        h.hand1[i] = rider::on_bars(t.to, rider::flip(t.to.grip, left), g_ride.fork);
        if (pedals()) {
            const street::V sole{0, -51, -38};
            const rider::Pedals p{{0, t.kind.crank[1], t.kind.crank[2]}, {t.kind.peg[0], t.kind.peg[1], t.kind.peg[2]}};
            h.foot0[i] = rider::cycle_pedal(time, 40, left) + sole;
            h.foot1[i] = rider::pedal(p, t.crank, left) + sole;
            if (left && t.down > 0) h.foot1[i] = h.foot1[i] * (1 - t.down) + street::V{-150, -58, -52} * t.down;
        } else {
            h.foot0[i] = rider::flip(t.from.ankle, left);
            h.foot1[i] = rider::flip(t.to.ankle, left);
        }
    }
    return h;
}
// She is drawn from one frame that is written anew each tick, as on Home's bicycle.
void put_her(uint8_t* lara, const street::Frame& f, float dx, float dy, float dz, float dyaw, float lean) {
    const bike::State& s = g_ride.s;
    put_lara(lara, dx, dz, dyaw, lean);
    at<int32_t>(lara, tr1::ITEM_POS_Y) = whole(s.y() + dy);
    uint8_t* const data = at<uint8_t*>(anim_rec(road::rider), 0);
    std::memcpy(data, &f, 80);
    std::memcpy(data + 80, &f, 80);
    at<int16_t>(lara, tr1::ITEM_ANIM) = road::rider;
    at<int16_t>(lara, tr1::ITEM_FRAME) = first_frame(road::rider);
    at<int16_t>(lara, tr1::ITEM_STATE) = at<int16_t>(lara, tr1::ITEM_GOAL) = 85;
    update_her_room(lara);
}
void show(float stand) {
    Session& t = now;
    const bike::State& s = g_ride.s;
    city::TwoShown& d = t.shown;
    d.thing = t.thing;
    d.p[0] = s.x; d.p[1] = s.y(); d.p[2] = s.z;
    d.yaw = s.yaw; d.pitch = s.pitch(); d.roll = s.lean;
    d.front = s.spin_f / t.kind.radius; d.rear = s.spin_r / t.kind.radius;
    d.steer = g_ride.fork; d.crank = t.crank; d.stand = stand;
    d.ground = s.ground();
    const bool runs = g_ride.phase == RIDING || (g_ride.phase == GETTING_ON && g_ride.frame > 44);
    d.flags = runs && veh_rt::lamps_lit() ? 1u : 0u;
}
void keep() {                           // the last tick's place, for the pictures between
    city::TwoShown& d = now.shown;
    std::memcpy(d.p0, d.p, sizeof d.p);
    d.yaw0 = d.yaw; d.pitch0 = d.pitch; d.roll0 = d.roll; d.front0 = d.front; d.rear0 = d.rear;
    d.steer0 = d.steer; d.crank0 = d.crank; d.stand0 = d.stand;
}

// Her session with it ends; it stays where it is, leaning by `roll`.
void leave(uint8_t* lara, float roll) {
    Session& t = now;
    const bike::State& s = g_ride.s;
    city::car_park(t.thing, s.x, s.y(), s.z, s.yaw, s.pitch(), roll);
    city::two_show(nullptr);
    t.thing = -1;
    t.lifting = t.ask = false;
    g_ride.phase = PARKED;
    g_ride.want_off = false;
    set_vehicle(false);
    stand_up(lara);
    update_her_room(lara);
    if (!pedals()) sound::engine(EngineSound(), 0, 0, 0);
}
void ends() {                           // in the dark (off_in_the_dark)
    const Lent lent;
    if (now.thing >= 0 && tr1::lara_item()) leave(tr1::lara_item(), -now.kind.lean);
    veh_rt::rest_boarding();
}
// Off it in a hurry: she rolls on, it slides and falls over.
void fall(uint8_t* lara, float vx, float vz, float side, const char* why) {
    const bike::State s = g_ride.s;
    const float v = std::hypot(vx, vz);
    const int thing = now.thing;
    leave(lara, clampf(s.lean * .4f + side * .62f, -1.f, 1.f));         // past what its stand would catch
    const float vel[3] = {vx * .55f, 0, vz * .55f};
    cityphys::fling(thing, vel, side * (std::min)(.12f, v * .0008f));
    veh_audio::push_cue_3d(veh::impact_sound((std::max)(v, 34.f), true), std::fmin(1.f, .3f + v / 160.f), s.x / 1024, s.y() / 1024, s.z / 1024);
    veh_rt::knock_lara(lara, vx * .7f, vz * .7f, (std::max)(v * .7f, 30.f));
    log("two: %s, off it at %.0f", why, v);
}
void reset() {
    if (now.active() && now.thing >= 0) {
        vehicle_field(0);
        sound::engine(EngineSound(), 0, 0, 0);
    }
    city::two_show(nullptr);
    now = Session{};
}
void load() {
    now.ready = g_data.ready && road::ride.ready;
}

bool near_her(uint8_t* lara, city::TwoNear& n) {
    const float x = float(at<int32_t>(lara, tr1::ITEM_POS_X)), y = float(at<int32_t>(lara, tr1::ITEM_POS_Y)), z = float(at<int32_t>(lara, tr1::ITEM_POS_Z));
    if (!city::two_near(x, y, z, 460, n)) return false;
    city::Parked c;                     // a car door nearer to her hand
    return !city::car_near(x, y, z, 430, c) || c.away + 50 > n.away;
}
// 0 nothing, 1 get on, 2 get off, 3 stop and get off, 4 pick it up; -1 something is under way.
int offer(uint8_t* lara, city::TwoNear* found = nullptr) {
    if (!now.ready || !lara || lara != g_loaded_item) return 0;
    if (now.active()) {
        const Ride& r = now.r;
        if (now.ask || now.lifting || r.phase != RIDING || r.want_off) return -1;
        return std::fabs(r.s.speed) < 26 && r.s.ground() ? 2 : 3;
    }
    if (g_ride.phase != PARKED || road::ride.active() || drive.active() || veh_rt::is_riding() || veh_rt::boarding_rests() ||
        at<int16_t>(tr1::lara_info(), tr1::INFO_GUN_STATUS) != 0 || at<int16_t>(tr1::lara_info(), tr1::INFO_WATER_STATUS) != 0 ||
        (at<uint16_t>(lara, tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) || at<int16_t>(lara, tr1::ITEM_HITPOINTS) <= 0) return 0;
    city::TwoNear n;
    if (!near_her(lara, n)) return 0;
    if (found) *found = n;
    return n.lying ? 4 : 1;
}
bool act(uint8_t* lara) {
    const int k = offer(lara);
    if (k == 1 || k == 4) now.ask = true;
    if (k == 2 || k == 3) { now.r.want_off = true; now.r.gas_let_go = false; }
    return k != 0;
}

// She takes hold of one.
bool begin(uint8_t* lara) {
    Session& t = now;
    t.ask = false;
    city::TwoNear n;
    const int k = offer(lara, &n);
    if ((k != 1 && k != 4) || !city::two_kind(n.kind, t.kind)) return false;
    if (!pedals() ? !g_data.ready : !clip("cycle.pedal")) return false;
    if (!city::car_take(n.thing)) return false;
    t.thing = n.thing;
    t.missed = 0;
    t.r = Ride();
    t.hop = {};
    t.crank = t.down = 0;
    setup();
    const Lent lent;
    Ride& r = g_ride;
    const float lx = float(at<int32_t>(lara, tr1::ITEM_POS_X)), ly = float(at<int32_t>(lara, tr1::ITEM_POS_Y)), lz = float(at<int32_t>(lara, tr1::ITEM_POS_Z));
    {
        Ground w(at<int16_t>(lara, tr1::ITEM_ROOM), n.x, n.y, n.z);
        bike::place(r.s, w, n.x, n.y, n.z, n.yaw, t.kind.axle);
    }
    const float cs = std::cos(n.yaw), sn = std::sin(n.yaw);
    r.side = n.side < 0 ? -1 : 1;
    r.phase = GETTING_ON;
    r.s.lean = n.lying ? n.roll : -t.kind.lean;
    t.lifting = n.lying;
    float out = BESIDE_ANIM;
    if (n.lying) {
        // She lifts it by the end of the bars that is on the ground, from where the top of it lies.
        r.side = n.roll < 0 ? -1 : 1;
        out = std::fabs(t.kind.grip[1]) + LIFT_FROM;
        t.t = 0; t.roll = n.roll; t.x = n.x; t.y = n.y; t.z = n.z;
    } else if (!pedals()) {
        play(r.side < 0 ? A_ON_LEFT : A_ON_RIGHT);
        // From close by, the first step is not needed.
        for (int f = 0; f <= 14; f += 2) {
            const float x = std::fabs(float(frame_of(g_data.anim + r.anim, float(f)).root[0]));
            if (x < std::fabs(n.side)) break;
            r.frame = f;
        }
    } else {
        out = 0;
        play(0);
    }
    r.from_x = lx - (r.s.x + r.side * out * cs);
    r.from_z = lz - (r.s.z - r.side * out * sn);
    t.from_y = ly - r.s.y();
    r.from_yaw = bike::wrap(radians(at<int16_t>(lara, tr1::ITEM_ROT_Y)) - (pedals() && !n.lying ? r.s.yaw : r.s.yaw - r.side * kPi / 2));
    at<int16_t>(tr1::lara_info(), tr1::INFO_GUN_STATUS) = 1;
    std::memset(tr1::lara_info() + INFO_HEAD_Y, 0, 12);
    set_vehicle(true);
    show(1);
    if (n.lying) { t.shown.p[1] = n.y; t.shown.pitch = 0; }
    keep();
    log("two: %s %d, %s from the %s", t.kind.name, t.thing, n.lying ? "she picks it up" : "she gets on", r.side < 0 ? "left" : "right");
    return true;
}

void lift(uint8_t* lara) {
    Session& t = now;
    Ride& r = g_ride;
    const auto& k = t.kind;
    const float heavy = pedals() ? .8f : k.mass > 150 ? .4f : .55f;
    t.t += t.t >= GRAB && t.t < UP ? heavy : 1;
    const float up = ease(t.t, GRAB + 1, UP + 2), away = 1 - ease(t.t, 0, 14), side = float(r.side);
    const float cs = std::cos(r.s.yaw), sn = std::sin(r.s.yaw);
    r.s.lean = t.roll + (-k.lean - t.roll) * up;
    const float high = std::fabs(k.grip[1]) + LIFT_FROM, out = high - 150 * ease(t.t, GRAB + 2, UP + 2), mid = (k.grip[2] + k.seat[2]) * .5f;
    street::Frame f = frame_of(PICKUP, t.t);
    // Two places of it, before her as she stands: forward is towards the bike.
    const float c = std::cos(r.s.lean), n = std::sin(r.s.lean), raise = (t.y - r.s.y()) * (1 - up);
    const auto before = [&](float x, float y, float z) {
        return street::V{side * (z - mid), x * n + y * c + raise, out - side * (x * c - y * n)};
    };
    const street::V bars = before(side * k.grip[0], k.grip[1], k.grip[2]) + street::V{0, -12, -10},
                    seat = before(side * 60, k.seat[1] + 24, k.seat[2] - 40) + street::V{0, -12, -10};
    rider::grasp(f, rig(), side < 0 ? bars : seat, side < 0 ? seat : bars, ease(t.t, 27, GRAB - 3) * (1 - ease(t.t, UP + 2, UP + 8)));
    // Where the clip has her, and what is left of the way there.
    const float ox = side * out * cs + mid * sn, oz = -side * out * sn + mid * cs;
    put_her(lara, f, ox + r.from_x * away, t.from_y * away, oz + r.from_z * away, -side * kPi / 2 + r.from_yaw * away, 0);
    at<int16_t>(lara, tr1::ITEM_ROT_X) = 0;
    show(1);
    t.shown.p[0] = t.x; t.shown.p[2] = t.z;
    t.shown.p[1] = r.s.y() + raise;
    t.shown.pitch = r.s.pitch() * up;
    t.shown.ground = up > .8f;
    if (t.t < DONE) return;
    leave(lara, -k.lean);
    log("two: it stands again");
}

bool room_at(uint8_t* lara, int side, float out) {
    const bike::State& s = g_ride.s;
    Ground w(at<int16_t>(lara, tr1::ITEM_ROOM), s.x, s.y(), s.z);
    float y;
    if (!bike::room_beside(s, w, side, out, &y) || std::fabs(y - s.y()) > 150) return false;
    for (const float d : {.6f, 1.f})
        if (!city::free_spot(s.x + side * out * d * std::cos(s.yaw), y, s.z - side * out * d * std::sin(s.yaw))) return false;
    return true;
}
bool start_off(uint8_t* lara) {
    Ride& r = g_ride;
    const float out = pedals() ? 338 : BESIDE_ANIM;
    if (room_at(lara, -1, out)) r.side = -1;                // the side its stand is on
    else if (room_at(lara, 1, out)) r.side = 1;
    else return false;
    r.phase = GETTING_OFF;
    r.s.speed = r.s.turn = 0;
    if (pedals()) {
        play(0);
        r.from_x = r.side * out * std::cos(r.s.yaw);
        r.from_z = -r.side * out * std::sin(r.s.yaw);
    } else {
        play(r.side < 0 ? A_OFF_LEFT : A_OFF_RIGHT);
    }
    return true;
}

void getting_on(uint8_t* lara) {
    Session& t = now;
    Ride& r = g_ride;
    const float f = float(r.frame), stands = -t.kind.lean;
    if (pedals()) {
        const float u = ease(f, 0, 28);
        r.s.lean = stands * (1 - ease(f, 6, 20));
        street::Frame p = clip(r.side < 0 ? "cycle.mount.left" : "cycle.mount.right")->at(r.frame);
        rider::pass(p, rig(), t.from, t.fit, holds(0, 0), u);
        put_her(lara, p, r.from_x * (1 - u), t.from_y * (1 - u), r.from_z * (1 - u), r.from_yaw * (1 - u), r.s.lean * u);
        show(1 - ease(f, 12, 22));
        if (++r.frame >= 29) r.phase = RIDING;
        return;
    }
    const float away = 1 - ease(f, 0, 14);
    r.s.lean = stands + (FOOT_LEAN - stands) * ease(f, 20, 44);
    street::Frame p = frame_of(g_data.anim + r.anim, f);
    rider::pass(p, rig(), t.from, t.fit, holds(0, 0));
    put_her(lara, p, r.from_x * away, t.from_y * away, r.from_z * away, r.from_yaw * away, r.s.lean * ease(f, 16, 46));
    show(1 - ease(f, 40, 54));
    if (!run_on()) {
        r.phase = RIDING;
        play(A_IDLE);
        log("two: riding, %.0f %% upright", t.fit.tilt * 100);
    }
}
void getting_off(uint8_t* lara) {
    Session& t = now;
    Ride& r = g_ride;
    const float f = float(r.frame), stands = -t.kind.lean;
    r.fork += clampf(-r.fork, -.05f, .05f);
    if (pedals()) {
        const float u = ease(f, 0, 28);
        t.down *= .8f;
        t.crank += clampf(-t.crank, -.25f, .25f);
        r.s.lean += clampf(stands * ease(f, 8, 22) - r.s.lean, -.03f, .03f);
        street::Frame p = clip(r.side < 0 ? "cycle.dismount.left" : "cycle.dismount.right")->at(r.frame);
        rider::pass(p, rig(), t.from, t.fit, holds(0, 0), 1 - u);
        put_her(lara, p, r.from_x * u, 0, r.from_z * u, 0, r.s.lean * (1 - u));
        show(ease(f, 4, 14));
        if (++r.frame < 29) return;
    } else {
        r.s.lean = FOOT_LEAN + (stands - FOOT_LEAN) * ease(f, 8, 30);
        street::Frame p = frame_of(g_data.anim + r.anim, f);
        rider::pass(p, rig(), t.from, t.fit, holds(0, 0));
        put_her(lara, p, 0, 0, 0, 0, r.s.lean * (1 - ease(f, 10, 34)));
        show(ease(f, 2, 12));
        if (run_on()) return;
        at<int16_t>(lara, tr1::ITEM_ROT_Y) = units(bike::wrap(r.s.yaw - r.side * kPi / 2));
        at<int32_t>(lara, tr1::ITEM_POS_X) = whole(r.s.x + r.side * BESIDE_ANIM * std::cos(r.s.yaw));
        at<int32_t>(lara, tr1::ITEM_POS_Z) = whole(r.s.z - r.side * BESIDE_ANIM * std::sin(r.s.yaw));
    }
    {
        const float x = float(at<int32_t>(lara, tr1::ITEM_POS_X)), z = float(at<int32_t>(lara, tr1::ITEM_POS_Z));
        Ground w(at<int16_t>(lara, tr1::ITEM_ROOM), x, r.s.y(), z);
        const bike::Ground g = w.at(x, r.s.y(), z);
        if (!g.wall) at<int32_t>(lara, tr1::ITEM_POS_Y) = whole(g.floor);
    }
    log("two: she leaves it at %.1f %.1f", r.s.x / 1024, r.s.z / 1024);
    leave(lara, stands);
    veh_rt::rest_boarding();
}

void riding(uint8_t* lara) {
    Session& t = now;
    Ride& r = g_ride;
    bike::State& s = r.s;
    bike::Input in = read_controls();
    if (r.want_off) {
        if (in.gas < .1f) r.gas_let_go = true;
        else if (r.gas_let_go) r.want_off = false;
    }
    if (r.want_off) { const float steer = in.steer; in = bike::halt(s); in.steer = steer; }
    const bool jump = in.hand;
    if (pedals()) {
        if (!r.want_off) in.hand = false;
        if (t.hop.update(s, jump && !r.want_off, true)) sound::play("cycle_lift");
    }
    const float vx = std::sin(s.dir) * s.speed, vz = std::cos(s.dir) * s.speed, rolled = s.spin_f;
    const street::Pose before{s.x, s.y(), s.z, s.yaw};
    {
        Ground w(at<int16_t>(lara, tr1::ITEM_ROOM), s.x, s.y(), s.z, pedals() ? 890 : 800);
        w.motion = true;
        bike::step(s, in, w, g_tuning, pedals() ? 0 : FOOT_LEAN);
        if (s.crash > 0 && w.contactedCar) street_crash(lara, s.crash, false, w.contactedCar);
    }
    const float step_x = s.x, step_z = s.z, step_yaw = s.yaw;
    const float long_ = t.kind.axle + t.kind.radius;
    float y = s.y(), wx = std::sin(s.dir) * s.speed, wz = std::cos(s.dir) * s.speed, speed = s.speed, turn = s.turn, side = 0;
    const auto k = city::ride({before.x, before.y, before.z, before.yaw, &s.x, &y, &s.z, &s.yaw, &wx, &wz, &speed, &turn,
                               pedals() ? 115.f : 145.f, long_, long_, 520.f, t.kind.mass + 60, 9003});
    if (k.dv >= .5f) {
        s.speed = speed;
        side = k.lx < 0 ? -1.f : 1.f;
        if (k.dv > 12 && k.dv > s.crash) { s.crash = k.dv; s.crash_side = std::fabs(k.lx) > std::fabs(k.lz) * .5f ? (k.lx < 0 ? 2 : 3) : k.lz > 0 ? 0 : 1; }
    }
    // Somebody drives into her.
    city::Touch hit;
    float hx = s.x, hz = s.z;
    if (city::life_push(hx, s.y(), hz, 130, hit)) {
        const float v = std::hypot(hit.vx, hit.vz);
        s.x = hx; s.z = hz;
        if (hit.ahead && v > 2.4f * 434) { fall(lara, hit.vx * .8f / 30, hit.vz * .8f / 30, hit.side, "a car ran into her"); return; }
    }
    if (s.x != step_x || s.z != step_z || s.yaw != step_yaw) {
        Ground w(at<int16_t>(lara, tr1::ITEM_ROOM), s.x, s.y(), s.z, pedals() ? 890 : 800);
        w.motion = true;
        bike::resettle(s, w, g_tuning);
    }
    street::state().rider = {{s.x, s.y(), s.z, s.yaw}, s.speed, 182};
    if (street::state().ready) {
        street::state().drag = 0;
        street_contact(-1, pedals() ? 118 : 182, before, {s.x, s.y(), s.z, s.yaw}, true);
        s.speed *= 1 - street::state().drag;
    }
    if (speeds::old(s.crash) > t.soft || s.landed > 118) {
        // Over the bars, but not through the wall.
        const float much = s.crash > t.soft ? .45f : .8f;
        fall(lara, vx * much, vz * much, side != 0 ? side : s.lean < 0 ? -1.f : 1.f, s.crash > t.soft ? "a crash" : "a hard landing");
        return;
    }
    if (s.crash > 14)
        veh_audio::push_cue_3d(veh::impact_sound(s.crash, true), std::fmin(1.f, .25f + s.crash / 125), s.x / 1024, s.y() / 1024, s.z / 1024);
    street::Frame f;
    float turned = 0, time = 0, lean = s.lean;
    if (pedals()) {
        r.fork += clampf(.42f * s.steer * (1 - .6f * clampf(std::fabs(s.speed) / g_tuning.top, 0, 1)) - r.fork, -.06f, .06f);
        if (in.gas > .08f && s.ground() && !t.hop.charge) t.crank = bike::wrap(t.crank + (s.spin_f - rolled) / 335);
        const bool still = std::fabs(s.speed) < 3 && s.ground() && in.gas < .08f && !t.hop.charge;
        t.down += clampf((still ? 1.f : 0.f) - t.down, -.16f, .09f);
        const rider::Pedals p{{0, t.kind.crank[1], t.kind.crank[2]}, {t.kind.peg[0], t.kind.peg[1], t.kind.peg[2]}};
        time = rider::cycle_time(p, t.crank, 40);
        f = clip("cycle.pedal")->sample(time);
        const float tuck = t.hop.tuck();
        if (!s.ground() || tuck > 0)
            street::blend(f, f, clip(s.ground() ? "cycle.compress" : "cycle.air")->sample(time), s.ground() ? tuck : 1.f);
        lean = s.lean = s.lean + (-.13f - s.lean) * (t.down * .24f);
        rider::Fit seat = t.fit;
        seat.hips = seat.hips + street::V{-30, 18, 6} * t.down;
        rider::pass(f, rig(), t.from, seat, holds(0, time), 1);
        if (s.landed > 16) sound::play("cycle_land");
    } else {
        animate_rider(in);
        turned = fork_for(r.anim, r.frame);
        r.fork += clampf(turned - r.fork, -.12f, .12f);
        f = frame_of(g_data.anim + r.anim, float(r.frame));
        rider::pass(f, rig(), t.from, t.fit, holds(turned, 0), 1);
    }
    put_her(lara, f, 0, 0, 0, 0, lean);
    int16_t& head = at<int16_t>(tr1::lara_info(), INFO_HEAD_Y);
    head = int16_t(head + (int(s.steer * 0x1400) - head) / 5);
    show(0);
    if (!pedals() && in.brake > .1f && s.speed > 2) t.shown.flags |= 2u;
    if (r.want_off && std::fabs(s.speed) < 1 && s.ground() && (pedals() || r.anim == A_IDLE) && !start_off(lara)) {
        r.want_off = false;
        if (!off_in_the_dark(s.x, s.y(), s.z, at<int16_t>(lara, tr1::ITEM_ROOM), &ends)) street::state().blocked = 1;
        log("two: no room to get off here");
    }
}

void hear() {
    const Session& t = now;
    if (pedals() || t.thing < 0) return;
    const Ride& r = g_ride;
    const bool big = t.kind.mass > 150, runs = r.phase == RIDING;
    const float f = float(r.frame);
    EngineSound e;
    e.on = !t.lifting && (runs || (r.phase == GETTING_ON && r.frame > 44));
    e.rpm = (runs ? r.s.rpm : 1050 + 1100 * ease(f, 44, 47) * (1 - ease(f, 48, 58))) * (big ? 1.18f : 1.5f);
    e.load = runs ? r.s.load : .3f;
    e.gain = g_engine_volume * (big ? 1.f : .5f);
    e.car_model = 182;
    e.redline = big ? 7800.f : 9000.f;
    e.speed = r.s.speed;
    e.gear = r.s.gear + 1;
    e.shifting = r.s.shift > 0;
    sound::engine(e, r.s.x / 1024, r.s.y() / 1024, r.s.z / 1024);
}

// [bike] test = in a trr_test.ini (see above) drives these too, once she sits on one: to:x:z, and what is held for how long.
void test_steps() {
    static int since = 0;
    if (++since % 15 == 0) test_load();
    if (g_test_at >= g_test.size()) return;
    const Step& s = g_test[g_test_at];
    const bool there = s.to ? std::hypot(s.x * 1024 - g_ride.s.x, s.z * 1024 - g_ride.s.z) < 1300 || g_test_tick > 600 : g_test_tick >= s.ticks;
    ++g_test_tick;
    if (!there) return;
    g_test_tick = 0;
    if (++g_test_at == g_test.size()) log("two: test drive over");
}
bool tick(uint8_t* lara) {              // true: this was her tick
    Session& t = now;
    t.missed = 0;
    if (t.ask && !begin(lara)) return false;
    if (t.thing < 0) return false;
    const Lent lent;
    if (at<int16_t>(lara, tr1::ITEM_HITPOINTS) <= 0) { leave(lara, -t.kind.lean); return false; }
    if (cfg_testing() && g_ride.phase == RIDING) test_steps();
    keep();
    if (t.lifting) lift(lara);
    else if (g_ride.phase == GETTING_ON) getting_on(lara);
    else if (g_ride.phase == GETTING_OFF) getting_off(lara);
    else riding(lara);
    hear();
    if (t.thing >= 0) { city::two_show(&t.shown); camera(); }
    if (cfg_testing() && t.thing >= 0) {
        static int n = 0;
        const bike::State& s = g_ride.s;
        if (++n % 10 == 0) log("two: %.2f %.2f y %.0f yaw %.0f lean %.0f speed %.0f anim %d/%d phase %d", s.x / 1024, s.z / 1024, s.y(), s.yaw * 57.3f,
                               s.lean * 57.3f, s.speed, g_ride.anim, g_ride.frame, int(g_ride.phase));
    }
    return true;
}
// Her tick went elsewhere: she is in the water, or a scene took her.
void missed(uint8_t* lara) {
    if (++now.missed <= 2) return;
    if (now.thing < 0) { now.ask = false; return; }
    const Lent lent;
    log("two: she left it without getting off");
    const bike::State& s = g_ride.s;
    city::car_park(now.thing, s.x, s.y(), s.z, s.yaw, s.pitch(), -now.kind.lean);
    city::two_show(nullptr);
    now.thing = -1;
    now.lifting = false;
    g_ride.phase = PARKED;
    set_vehicle(false);
    if (lara) at<int16_t>(tr1::lara_info(), tr1::INFO_GUN_STATUS) = 0;
    sound::engine(EngineSound(), 0, 0, 0);
}
} // namespace two
