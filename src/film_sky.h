// The sky of a film's set: the game's own air (sky_atmo.h, home_sky_glsl.h) and a layer of clouds of our own, laid behind everything.
// The tables for an hour are worked out on a thread of its own: ask ahead for those a film needs. Used by film_gl.cpp.
#pragma once
#include <cmath>
#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "home_sky_glsl.h"
#include "shortage.h"
#include "sky_atmo.h"
#include "sky_events.h"

namespace trmod { namespace filmsky {
struct Baked { sky::Sky now; };
class Skies {
public:
    static int key(float hour, float overcast) { return int(std::lround(hour * 50)) * 100 + int(std::lround(overcast * 20)); }
    void ahead(float hour, float overcast) { const std::lock_guard<std::mutex> hold(gate_); want(key(hour, overcast), hour, overcast); }
    std::shared_ptr<Baked> get(float hour, float overcast) {            // waits if nobody asked in time. Null: there was no memory for the tables
        std::unique_lock<std::mutex> hold(gate_);
        const int k = key(hour, overcast);
        want(k, hour, overcast);
        done_.wait(hold, [&] { return gone_ || done_of_.count(k) != 0; });
        const auto i = done_of_.find(k);
        return i != done_of_.end() ? i->second : nullptr;
    }
    const sky::Sky& photo() { return photo_; }                           // after the first get()
    ~Skies() { { const std::lock_guard<std::mutex> hold(gate_); over_ = true; } more_.notify_all(); if (work_.joinable()) work_.join(); }
private:
    struct Wish { int key; float hour, overcast; };
    void want(int k, float hour, float overcast) {
        if (done_of_.count(k)) return;
        for (const Wish& w : list_) if (w.key == k) return;
        list_.push_back({k, hour, overcast});
        if (!work_.joinable()) work_ = std::thread([this] {
            if (shortage::spare(shortage::Sky, [this] { run(); })) return;
            { const std::lock_guard<std::mutex> hold(gate_); gone_ = true; }        // or who waits would wait for ever
            done_.notify_all();
        });
        more_.notify_one();
    }
    void run() {
        sky::Tables clear;
        clear.build(1.f);
        const float k = sky::calibrate(clear);
        sky::Sky p;
        sky::bake(clear, sky::kPhotoHour, k, 1.f, p);
        const float a = sky::adapt_light(clear, p.amb * (1.f / p.exposure), p.sun);
        sky::bake(clear, sky::kPhotoHour, k, a, p);
        std::map<int, sky::Tables> thick;
        for (;;) {
            Wish w;
            {
                std::unique_lock<std::mutex> hold(gate_);
                photo_ = p;
                more_.wait(hold, [&] { return over_ || at_ < list_.size(); });
                if (over_) return;
                w = list_[at_++];
            }
            auto b = std::make_shared<Baked>();
            const float haze = sky::haze_of(w.overcast);
            const sky::Tables* t = &clear;
            if (std::fabs(haze - 1.f) > .01f) { sky::Tables& own = thick[int(std::lround(w.overcast * 20))]; if (own.haze != haze) own.build(haze); t = &own; }
            sky::bake(*t, w.hour, k, a, b->now);
            { const std::lock_guard<std::mutex> hold(gate_); done_of_[w.key] = b; }
            done_.notify_all();
        }
    }
    std::mutex gate_;
    std::condition_variable more_, done_;
    std::vector<Wish> list_;
    size_t at_ = 0;
    std::map<int, std::shared_ptr<Baked>> done_of_;
    sky::Sky photo_;
    std::thread work_;
    bool over_ = false, gone_ = false;
};
const char* const kHead = R"GLSL(#version 450 core
layout(location=0) in vec2 v_q;
layout(location=0) out vec4 o;
uniform vec4 uRow[3];
uniform vec4 uLens;           // the projection's two; seconds, how much cloud
uniform vec4 uWay;            // where the clouds go (x z), the sun as a film may have put it elsewhere: 1
uniform vec4 uRes;
vec3 rk_dec(vec3 c) { return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c)); }
vec3 rk_enc(vec3 l) { return mix(l * 12.92, 1.055 * pow(l, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), l)); }
)GLSL";
const char* const kMain = R"GLSL(
float cl(vec2 p) { return rk_afbm(p)*.62+rk_afbm(p*2.9+7.)*.27+rk_afbm(p*7.7+3.)*.11; }
void main() {
    vec2 q = (v_q * 2. - 1.) / uLens.xy;
    vec3 d = normalize(uRow[0].xyz * q.x + uRow[1].xyz * q.y - uRow[2].xyz);
    vec3 up = d; up.y = min(up.y, -.004);                                    // no sea here: below the world's edge its haze
    up = normalize(up);
    vec3 c = rk_dec(rk_atm_sky(rk_enc(rk_atm_photo(up).rgb), up, 0.));
    float s = dot(d, ATM_SUN.xyz), h = -up.y;
    float many = uLens.w;
    if (many > .01 && h > .01) {                                            // small clouds drawn out by the wind, lit from where the sun stands
        vec2 p = up.xz/(h+.10)*1.15+uWay.xy*uLens.z*.0035;
        vec2 l = normalize(ATM_SUN.xz+1e-4)*.09;
        float a = cl(p), t = mix(.74,.34,clamp(many,0.,1.));
        float k = smoothstep(t,t+.22,a), b = smoothstep(t,t+.34,cl(p+l));
        vec3 lit = ATM_AMB.rgb*1.7+ATM_SUNC.rgb*ATM_SUN.w*(.62*(1.-b*.75)+.9*pow(max(s,0.),9.)*(1.-k*.5))*vec3(1.,.96,.90);
        c = mix(c,lit,k*(.35+.55*k)*smoothstep(.02,.16,h));
    }
    c += ATM_SUNC.rgb*ATM_SUN.w*(smoothstep(.99994,.99998,s)*7.+.012*pow(max(s,0.),900.)+.004*pow(max(s,0.),60.));
    o = vec4(c, 1.);
}
)GLSL";
} }
