// Home-only weather and a snapshot of traffic lamps. The renderer must
// never dereference level items while the game thread is moving them.
#pragma once
#include <cmath>
#include <mutex>
#include "home_daylight.h"

namespace trmod { namespace weather {
struct Fall {
    float rate, wet;
};
enum class Mode { Auto, Clear, Shower, Wet };
// The photographed hour is independent of the residents' persistent clock.
inline std::atomic<int>& exposure(){static std::atomic<int> t{-1};return t;}
// The test channel's hour (testctl: sky <hour>), over a scene's and the player's: -1 none.
inline std::atomic<float>& test_hour(){static std::atomic<float> h{-1.f};return h;}
inline std::atomic<float>& shower(){static std::atomic<float> s{-1};return s;}
inline Fall current(int ticks, Mode mode);


inline Fall sample(int ticks, Mode mode = Mode::Auto) {
    if (mode == Mode::Clear) return {};
    if (mode == Mode::Shower) return {1.f,1.f};
    if (mode == Mode::Wet) return {0.f,1.f};
    // Forecasts repeat from the journal clock on reload. Include yesterday's
    // last shower so road water does not disappear at midnight.
    const int minutes = town::minutes(ticks);
    const float minute = float(minutes%1440) + float(ticks%90)/90.f;
    Fall result{};
    for (int i=0; i<=1 && i<=minutes/1440; ++i) {
        const unsigned day = unsigned(minutes/1440-i);
        const unsigned key = (day * 1664525u + 1013904223u) ^ (day * 2246822519u);
        for (int slot=0; slot<3; ++slot) {
            const unsigned v = (key >> (slot*9)) & 511u;
            if (day == 0 ? slot==1 : v%5 >= 2) continue;
            const int start = day == 0 ? (slot ? 1230 : 504) : 340+slot*422+int(v%185);
            const int span = day == 0 ? (slot ? 145 : 52) : 46+int((v*31)%143);
            const float t = minute + 1440.f*i - float(start);
            if (t <= 0.f || t >= span+64.f) continue;
            const float gust = .82f + .12f*std::sin(.18f*t) + .06f*std::sin(.49f*t);
            const float rain = gust * daylight::ease(t/6.f) * daylight::ease((span-t)/9.f);
            const float water = daylight::ease(t/14.f) * daylight::ease((span+64.f-t)/64.f);
            result.rate = std::fmax(result.rate,rain);
            result.wet = std::fmax(result.wet,water);
        }
    }
    return result;
}

inline Fall current(int ticks, Mode mode){
    float s=shower().load();
    return mode==Mode::Auto && s>=0?Fall{s,s}:sample(ticks,mode);
}
// coachwork.py uses a pair of recessed lamps at each end of the vehicle.
constexpr int capacity = 64, visible = 6;
struct Car {
    float x = 0, y = 0, z = 0, brake = 0;
    float dx = 0, dz = 1, halfTrack = 280.f, length = 891.f;
    uint8_t lamp_mask = 0x0Fu;     // bits 0..3: fl, fr, rl, rr working
    uint8_t high_beam = 0;         // 0 low, 1 high beam
    uint8_t hazard = 0;            // 1 daytime/night flashing hazard or alarm
    uint8_t wheel_count = 4;       // 2 (bike/cycle) or 4 (car/bus)
    uint8_t grounded_mask = 0x0Fu; // bits 0..3: grounded wheels for snow tracks
    float rear = 0.f; // rear extent of the body in world units
    int16_t item_idx = -1;         // TR1 item index for boarded-car deduplication
    float lamp[2][4] = {};         // front, rear: the middle between its lamps, below y; half their distance; how far ahead or behind; to the right. 0 0 0 0: not known
    float was[5] = {0, 0, 0, 0, 1};    // x y z dx dz of the tick before, Channel::publish()
};
// Where the lamps of one end are, for the shaders.
inline void lamps_of(const Car& c, int end, float out[4]) {
    const float old[4] = {0.f, c.halfTrack, c.length, 0.f};
    for (int k=0; k<4; ++k) out[k] = c.lamp[end][2]>0.f ? c.lamp[end][k] : old[k];
}
inline void pack_car_lamp_ext(const Car& c, float out[4]) {
    out[0] = static_cast<float>(c.lamp_mask & 0x0Fu);
    out[1] = c.high_beam ? 1.55f : 1.0f;
    out[2] = c.hazard ? 1.0f : 0.0f;
    out[3] = (c.wheel_count == 2) ? 0.0f : 1.0f;
}
struct Fleet {
    Car car[capacity];
    int count = 0;
    int boarded_item = -1;
};
// The fleet as this picture shows it. The game counts thirty times a second and draws sixty: a body in the picture between two
// ticks stands between their two places. Lamps left at the later one were half a tick ahead of it, up to a hand's breadth
// and more at speed, so tail lamps, the beam on the road and its light on the rider went on and off in every other picture.
inline Fleet drawn(Fleet f, float share) {
    share=share<0.f ? 0.f : share>1.f ? 1.f : share;
    for (int i=0; i<f.count; ++i) {
        Car& c=f.car[i];
        c.x=c.was[0]+(c.x-c.was[0])*share;
        c.y=c.was[1]+(c.y-c.was[1])*share;
        c.z=c.was[2]+(c.z-c.was[2])*share;
        const float dx=c.was[3]+(c.dx-c.was[3])*share, dz=c.was[4]+(c.dz-c.was[4])*share, l=std::hypot(dx,dz);
        if (l>.01f) { c.dx=dx/l; c.dz=dz/l; }
    }
    return f;
}
// How far to move the end of the view corridor toward the camera.
// Keep the driven chassis opaque. Do not allocate a sight layer for
// empty roads or cars in the next lane.
inline float driving_cover(const Fleet& fleet, float eyeX, float eyeZ) {
    if (fleet.boarded_item < 0) return 0.f;
    const Car* rider = nullptr;
    for (int i=0; i<fleet.count; ++i)
        if (fleet.car[i].item_idx == fleet.boarded_item) { rider=&fleet.car[i]; break; }
    if (!rider) return 0.f;
    const float dx=eyeX-rider->x, dz=eyeZ-rider->z;
    const float dist=std::hypot(dx,dz);
    if (!(dist>850.f && dist<8192.f)) return 0.f;
    const float x=dx/dist, z=dz/dist;
    const auto extent = [](const Car& car, float ax, float az) {
        const float along = car.dx*ax + car.dz*az;
        const float across = car.dz*ax - car.dx*az;
        return std::fabs(along)*(along<0 && car.rear>0 ? car.rear : car.length)
             + std::fabs(across)*(car.halfTrack+165.f);
    };
    const float own=extent(*rider,x,z);
    if (dist-own<700.f) return 0.f;
    for (int i=0; i<fleet.count; ++i) {
        const Car& c=fleet.car[i];
        if (c.item_idx==fleet.boarded_item || std::fabs(c.y-rider->y)>900.f) continue;
        const float rx=c.x-rider->x, rz=c.z-rider->z;
        const float t=rx*x + rz*z;
        if (t<=own || t>dist+extent(c,-x,-z)+150.f) continue;
        if (std::fabs(rx*z-rz*x)<extent(c,z,-x)+330.f) return own;
    }
    return 0.f;
}
struct Track {
    float x=0, z=0, speed=0, stop=0;
    bool seen=false;
    Car update(int model, float px,float py,float pz,float yaw) {
        const float now=std::hypot(px-x,pz-z);
        if (!seen || now>420) stop=0;
        else if (speed>5 && now<speed-3) stop=1;
        else stop=std::fmax(0.f,stop-(now>4 ? .12f : .025f));
        speed = seen && now<=420 ? now : 0.f;
        seen=true;
        x=px; z=pz;
        Car c{};
        c.x = x; c.y = py - 308.f; c.z = z; c.brake = stop;
        c.dx = std::sin(yaw); c.dz = std::cos(yaw);
        c.halfTrack = model==138 ? 397.f : model==137 ? 293.f : 280.f;
        c.length = model==138 ? 1384.f : model==137 ? 940.f : 891.f;
        c.lamp_mask = 0x0Fu;
        c.wheel_count = (model == 182 || model == 118) ? 2 : 4;
        c.grounded_mask = (c.wheel_count == 2) ? 0x03u : 0x0Fu;
        return c;
    }
};
struct Channel {
    std::mutex lock;
    Fleet fleet{};
    void publish(Fleet f) {
        std::lock_guard<std::mutex> guard(lock);
        for (int i=0; i<f.count; ++i) {
            Car& c=f.car[i];
            const float now[5]={c.x,c.y,c.z,c.dx,c.dz};
            for (int k=0; k<5; ++k) c.was[k]=now[k];
            if (c.item_idx<0) continue;
            for (int j=0; j<fleet.count; ++j) {
                const Car& o=fleet.car[j];
                if (o.item_idx!=c.item_idx) continue;
                // Further than any ride in one tick: it was put elsewhere.
                if (std::fabs(o.x-c.x)+std::fabs(o.y-c.y)+std::fabs(o.z-c.z)<900.f) {
                    const float before[5]={o.x,o.y,o.z,o.dx,o.dz};
                    for (int k=0; k<5; ++k) c.was[k]=before[k];
                }
                break;
            }
        }
        fleet=f;
    }
    Fleet read() {
        std::lock_guard<std::mutex> guard(lock);
        return fleet;
    }
};
inline Channel& channel(){static Channel c;return c;}
inline std::atomic<Mode>& override_mode(){static std::atomic<Mode> mode{Mode::Auto};return mode;}
} }
