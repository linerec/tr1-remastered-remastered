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
constexpr int capacity = 46, visible = 6;
struct Car {
    float x,y,z,brake;
    float dx,dz,halfTrack,length;
};
struct Fleet {
    Car car[capacity];
    int count;
};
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
        return {x,py-308.f,z,stop,std::sin(yaw),std::cos(yaw),
                model==138 ? 397.f : model==137 ? 293.f : 280.f,
                model==138 ? 1384.f : model==137 ? 940.f : 891.f};
    }
};
struct Channel {
    std::mutex lock;
    Fleet fleet{};
    void publish(const Fleet& f) {
        std::lock_guard<std::mutex> guard(lock);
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
