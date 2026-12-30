// The sky over Lara's Home at any hour and in any weather: where the sun and the moon are, and the light of the air.
//
// The air is Hillaire's ("A Scalable and Production Ready Sky and Atmosphere Rendering Technique", EGSR 2020; Unreal
// Engine's sky): Rayleigh and Mie scattering and the ozone layer over a round earth, a transmittance table, a table of
// the light scattered many times (his isotropic approximation, cheap and close), and the sky as seen from the ground
// in a small latitude-biased table that the frame reads once a pixel. As in a big game, the frame never marches
// through the air: here the tables are even worked out on the CPU, on a thread of their own, and only when the sun
// has moved or the weather changed (a few milliseconds); the GPU's part is one texture read.
//
// The photographed sky (sky_photo.h) stays what it is at its own hour: the exposure is calibrated so the model's
// clear sky at that hour matches the photograph's, and the exposure at other hours follows a partial eye adaptation
// (as games do), so noon is bright, the blue hour dim and the night dark but readable.
//
// Header only (the DLL's home_sky.inl and test/sky_test.cpp). World axes as the game's: x east, y down, z north.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>
#include <vector>

#include "shortage.h"
#include "sky_photo.h"

namespace trmod { namespace sky {

struct V3 { float x, y, z; };
inline V3 v3(float a) { return {a, a, a}; }
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, V3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
inline V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline V3 operator/(V3 a, V3 b) { return {a.x / b.x, a.y / b.y, a.z / b.z}; }
inline V3 vexp(V3 a) { return {std::exp(a.x), std::exp(a.y), std::exp(a.z)}; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float len(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 unit(V3 a) { const float l = len(a); return l > 0 ? a * (1.f / l) : a; }
inline float lum(V3 c) { return .2126f * c.x + .7152f * c.y + .0722f * c.z; }

constexpr float kPi = 3.14159265358979f, kDeg = kPi / 180.f;

// ---- the sun and the moon -------------------------------------------------------------------------------------------
// The photographed morning is 07:00: its sun at azimuth kPhotoAz, kPhotoEl up. The town's day (home_daylight.h) has its
// golden light at 06:10 and at 19:05, so the sun rises and sets then: due at 12:37, at the latitude of the south of
// France, the declination follows from 07:00 (about 7 degrees: mid April, or the end of August), and the whole path is
// turned a little so 07:00 is exactly the photograph's. It sets in the west-north-west, behind the town; the sea is
// east. The moon is full: across the sky from the sun.
constexpr float kLat = 44.f, kNoon = 12.625f, kPhotoHour = 7.f, kPhotoAz = 70.f, kPhotoEl = 8.937f;
inline float declination() {   // sin(el) = sin(lat) sin(d) + cos(lat) cos(d) cos(h) at 07:00, for d
    const float a = std::sin(kLat * kDeg), b = std::cos(kLat * kDeg) * std::cos((kPhotoHour - kNoon) * 15.f * kDeg);
    return std::asin(std::sin(kPhotoEl * kDeg) / std::sqrt(a * a + b * b)) - std::atan2(b, a);
}
// (east, north, up) of a body at hour angle h (radians, 0 at its highest) and declination d
inline V3 enu(float h, float d) {
    const float la = kLat * kDeg;
    return {-std::cos(d) * std::sin(h), std::cos(la) * std::sin(d) - std::sin(la) * std::cos(d) * std::cos(h),
            std::sin(la) * std::sin(d) + std::cos(la) * std::cos(d) * std::cos(h)};
}
inline float turn() {   // radians added to every azimuth
    static const float t = [] {
        const V3 p = enu((kPhotoHour - kNoon) * 15.f * kDeg, declination());
        return kPhotoAz * kDeg - std::atan2(p.x, p.y);
    }();
    return t;
}
inline V3 world(V3 e) {
    const float c = std::cos(turn()), s = std::sin(turn());
    return {e.x * c + e.y * s, -e.z, e.y * c - e.x * s};
}
// noon: how high the sun gets that day, radians (year_air.h noon_height); 0: the painted path as it is, 53 degrees. Up to the height of
// the photographed morning nothing changes, so the photograph, sunrise and sunset stay; above it the path is bent to end where it should.
// Its place round the horizon stays the painted one.
inline V3 sun_dir(float hour, float noon = 0.f) {
    const V3 d = world(enu((hour - kNoon) * 15.f * kDeg, declination()));
    if (noon <= 0.f) return d;
    static const float top = std::asin(-world(enu(0.f, declination())).y);
    const float low = kPhotoEl * kDeg, el = std::asin((std::max)(-1.f, (std::min)(1.f, -d.y)));
    if (el <= low) return d;
    const float r = ((std::max)(noon, low + .02f) - low) / (top - low), x = (el - low) / (top - low);
    const float to = low + (top - low) * x / (1.f + (1.f / r - 1.f) * x);
    const float k = std::cos(to) / (std::max)(1e-4f, std::cos(el));
    return {d.x * k, -std::sin(to), d.z * k};
}
inline V3 moon_dir(float hour) { return world(enu((hour - kNoon) * 15.f * kDeg + kPi, -declination())); }
inline V3 pole() { return world({0.f, std::cos(kLat * kDeg), std::sin(kLat * kDeg)}); }   // the stars turn round it
inline float star_turn(float hour) { return (hour - kNoon) * 15.f * kDeg; }
inline float elevation(V3 d) { return std::asin((std::max)(-1.f, (std::min)(1.f, -d.y))); }
inline float azimuth(V3 d) { return std::atan2(d.x, d.z); }   // from north toward east
inline V3 from(float az, float el) { return {std::cos(el) * std::sin(az), -std::sin(el), std::cos(el) * std::cos(az)}; }

// ---- the air --------------------------------------------------------------------------------------------------------
struct Air {
    float bottom = 6360.f, top = 6460.f;               // km
    V3 rayleigh{5.802e-3f, 13.558e-3f, 33.1e-3f};      // scattering a km at sea level
    float rayleigh_h = 8.f;
    float mie_s = 3.996e-3f, mie_e = 4.440e-3f, mie_h = 1.2f, mie_g = .8f;
    V3 ozone{.650e-3f, 1.881e-3f, .085e-3f};           // absorption a km at its peak, 25 km up
    float albedo = .3f;
    float eye = .08f;                                  // km: the coast's cliffs
};
inline void medium(const Air& a, float haze, float h, V3& ray_s, float& mie_s, V3& ext) {
    const float dr = std::exp(-h / a.rayleigh_h), dm = std::exp(-h / a.mie_h) * haze;
    const float dz = (std::max)(0.f, 1.f - std::fabs(h - 25.f) / 15.f);
    ray_s = a.rayleigh * dr;
    mie_s = a.mie_s * dm;
    ext = ray_s + v3(a.mie_e * dm) + a.ozone * dz;
}
// how far along mu (the cosine from the zenith) from radius r to the sphere R; -1: not ahead
inline float to_sphere(float r, float mu, float R) {
    const float d = r * r * (mu * mu - 1.f) + R * R;
    if (d < 0) return -1.f;
    const float s = std::sqrt(d), t1 = -r * mu - s, t2 = -r * mu + s;
    return t1 > 0 ? t1 : (t2 > 0 ? t2 : -1.f);
}
inline float phase_r(float c) { return 3.f / (16.f * kPi) * (1.f + c * c); }
inline float phase_hg(float c, float g) {
    const float g2 = g * g;
    return (1.f - g2) / (4.f * kPi * std::pow((std::max)(1e-4f, 1.f + g2 - 2.f * g * c), 1.5f));
}

// The tables. Transmittance T(h, mu) to the top of the air (0 where the earth is in the way); the light scattered many
// times, Psi(h, mu of the light) (Hillaire 5.5); both for one haze (the weather's).
constexpr int kTW = 128, kTH = 48, kMW = 32, kMH = 32;
constexpr int kSW = 128, kSH = 64;   // the sky seen from the ground: azimuth x latitude-biased elevation
struct Tables {
    Air air;
    float haze = 1.f;
    std::vector<V3> trans, multi;
    static float mu_of(float x) { const float s = 2.f * x - 1.f; return s * std::fabs(s); }
    static float x_of(float mu) { return .5f + .5f * (mu < 0 ? -std::sqrt(-mu) : std::sqrt(mu)); }
    V3 lookup(const std::vector<V3>& t, int w, int hgt, float x, float y) const {
        x = (std::min)((std::max)(x * w - .5f, 0.f), w - 1.001f);
        y = (std::min)((std::max)(y * hgt - .5f, 0.f), hgt - 1.001f);
        const int i = static_cast<int>(x), j = static_cast<int>(y);
        const float fx = x - i, fy = y - j;
        const V3 a = t[j * w + i], b = t[j * w + i + 1], c = t[(j + 1) * w + i], d = t[(j + 1) * w + i + 1];
        return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy;
    }
    V3 T(float h, float mu) const {
        return lookup(trans, kTW, kTH, x_of((std::max)(-1.f, (std::min)(1.f, mu))),
                      std::sqrt((std::max)(0.f, (std::min)(1.f, h / (air.top - air.bottom)))));
    }
    V3 Psi(float h, float mu) const {
        return lookup(multi, kMW, kMH, .5f + .5f * mu, (std::max)(0.f, (std::min)(1.f, h / (air.top - air.bottom))));
    }
    void build(float hz) {
        haze = hz;
        const Air& a = air;
        trans.assign(kTW * kTH, v3(0));
        for (int j = 0; j < kTH; ++j)
            for (int i = 0; i < kTW; ++i) {
                const float y = (j + .5f) / kTH, h = y * y * (a.top - a.bottom), mu = mu_of((i + .5f) / kTW);
                const float r = a.bottom + h;
                if (mu < 0 && r * r * (mu * mu - 1.f) + a.bottom * a.bottom >= 0) continue;   // the earth
                const float d = to_sphere(r, mu, a.top);
                V3 tau = v3(0);
                const int n = 40;
                for (int k = 0; k < n; ++k) {
                    const float t = (k + .5f) / n * d;
                    const float hh = std::sqrt(r * r + t * t + 2.f * r * mu * t) - a.bottom;
                    V3 rs, e; float ms;
                    medium(a, haze, (std::max)(0.f, hh), rs, ms, e);
                    tau = tau + e * (d / n);
                }
                trans[j * kTW + i] = vexp(tau * -1.f);
            }
        // Psi: 64 directions round each point, second order with an isotropic phase, then the geometric series
        multi.assign(kMW * kMH, v3(0));
        V3 dirs[64];
        for (int k = 0; k < 64; ++k) {   // (a Fibonacci sphere)
            const float z = 1.f - (k + .5f) / 32.f, rr = std::sqrt((std::max)(0.f, 1.f - z * z)), p = k * 2.39996323f;
            dirs[k] = {rr * std::cos(p), z, rr * std::sin(p)};   // (y up here)
        }
        for (int j = 0; j < kMH; ++j)
            for (int i = 0; i < kMW; ++i) {
                const float h = (std::max)(.001f, (j + .5f) / kMH * (a.top - a.bottom)), mus = -1.f + 2.f * (i + .5f) / kMW;
                const float r = a.bottom + h;
                const V3 sun{std::sqrt((std::max)(0.f, 1.f - mus * mus)), mus, 0.f};
                V3 L2 = v3(0), F = v3(0);
                for (const V3& d : dirs) {
                    const float mu = d.y;
                    const bool ground = mu < 0 && r * r * (mu * mu - 1.f) + a.bottom * a.bottom >= 0;
                    const float tmax = ground ? to_sphere(r, mu, a.bottom) : to_sphere(r, mu, a.top);
                    if (tmax <= 0) continue;
                    V3 thr = v3(1), L = v3(0), f = v3(0);
                    const int n = 20;
                    for (int k = 0; k < n; ++k) {
                        const float t = (k + .5f) / n * tmax, dt = tmax / n;
                        const V3 p{d.x * t, r + d.y * t, d.z * t};
                        const float pr = len(p), hh = pr - a.bottom;
                        V3 rs, e; float ms;
                        medium(a, haze, (std::max)(0.f, hh), rs, ms, e);
                        const V3 sc = rs + v3(ms);
                        const V3 tsun = T(hh, dot(p, sun) / pr);
                        const V3 step = vexp(e * -dt);
                        const V3 S = sc * tsun * (1.f / (4.f * kPi));
                        L = L + thr * (S - S * step) / e;
                        f = f + thr * (sc - sc * step) / e;
                        thr = thr * step;
                    }
                    if (ground) {
                        const V3 p{d.x * tmax, r + d.y * tmax, d.z * tmax};
                        const float c = dot(unit(p), sun);
                        L = L + thr * T(0.f, c) * (a.albedo / kPi * (std::max)(0.f, c));
                    }
                    L2 = L2 + L * (1.f / 64.f);
                    F = F + f * (1.f / 64.f);
                }
                multi[j * kMW + i] = L2 / (v3(1) - F);
            }
    }
};

// The sky-view table's mapping (the shader's rk_atmo_uv is the same): u the azimuth from north toward east over a
// turn, v from the nadir (0) through the horizon (.5) to the zenith (1), squared toward the horizon (Hillaire 5.3).
inline float sky_v(float el) { const float l = el / (kPi * .5f); return .5f + .5f * (l < 0 ? -std::sqrt(-l) : std::sqrt(l)); }
inline float sky_el(float v) { const float s = 2.f * v - 1.f; return s * std::fabs(s) * kPi * .5f; }

// The light of the moon, as if it were a dim sun (its sky is the sun's sky, much dimmer and bluer: the eye at night).
const V3 kMoonTint{.62f, .78f, 1.f};
constexpr float kMoon = 2.2e-3f;

// What one hour and one weather look like: the sky (linear, exposed: 1 is a white the screen shows), and the light
// it gives, from the eye's place.
struct Sky {
    float hour = -1.f, haze = 1.f;
    std::vector<float> rgba;   // kSW x kSH, the sky seen from the eye (exposed)
    V3 sun{0, 0, 0}, moon{0, 0, 0};       // toward them
    V3 sun_c{0, 0, 0}, moon_c{0, 0, 0};   // their light where the eye is (exposed; the disc is far brighter)
    V3 amb{0, 0, 0};    // the sky's mean radiance over the upper half (exposed): a cloud's light from all round
    V3 ring{0, 0, 0};   // the mean of the sky's lowest 4 degrees all round (exposed): the distance's haze
    float exposure = 1.f;
    V3 low[4], high[4];  // the sun's light at 1.3 and at 8 km (clouds.h), where it stands 1 degree lower, a third, a third higher, 1 higher
};

// The raw sky (not yet exposed) toward d, sun and moon both, with the eye at the bottom of the air.
inline V3 radiance(const Tables& tb, V3 d, V3 sun, V3 moon, float moonlight = 1.f) {
    const Air& a = tb.air;
    const float r = a.bottom + a.eye, mu = -d.y;
    const bool ground = mu < 0 && r * r * (mu * mu - 1.f) + a.bottom * a.bottom >= 0;
    const float tmax = ground ? to_sphere(r, mu, a.bottom) : to_sphere(r, mu, a.top);
    if (tmax <= 0) return v3(0);
    const V3 up{0.f, -1.f, 0.f};
    const float cs = dot(d, sun), cm = dot(d, moon);
    const float prs = phase_r(cs), pms = phase_hg(cs, a.mie_g), prm = phase_r(cm), pmm = phase_hg(cm, a.mie_g);
    V3 thr = v3(1), L = v3(0);
    const int n = 30;
    float t0 = 0.f;
    for (int k = 0; k < n; ++k) {
        const float s1 = (k + 1.f) / n, t1 = tmax * s1 * s1, dt = t1 - t0, t = .5f * (t0 + t1);
        t0 = t1;
        const V3 p = up * r + d * t;
        const float pr = len(p), hh = (std::max)(0.f, pr - a.bottom);
        const V3 zen = p * (1.f / pr);
        V3 rs, e; float ms;
        medium(a, tb.haze, hh, rs, ms, e);
        const V3 sc = rs + v3(ms);
        const float mus = dot(zen, sun), mum = dot(zen, moon);
        const V3 S = (tb.T(hh, mus) * (rs * prs + v3(ms * pms)) + tb.Psi(hh, mus) * sc) +
                     (tb.T(hh, mum) * (rs * prm + v3(ms * pmm)) + tb.Psi(hh, mum) * sc) * kMoonTint * (kMoon * moonlight);
        const V3 step = vexp(e * -dt);
        L = L + thr * (S - S * step) / e;
        thr = thr * step;
    }
    return L;
}

// The eye's adaptation: what it is set by (the sky's light on the ground, the sun's too), and how far it follows (a
// partial adaptation: noon brighter than the photographed morning, the night far darker but not black).
inline float adapt_light(const Tables& tb, V3 amb_raw, V3 sun) {
    const float mu = -sun.y;
    const V3 direct = tb.T(tb.air.eye, mu) * (std::max)(0.f, mu);
    return lum(amb_raw) * kPi + .12f * lum(direct) + 2e-7f;
}

// The photograph's calibration: the exposure that makes the model's clear sky at the photographed hour (the moon
// below) as bright as the photograph's (sky_photo.h, its clear background, above 6 degrees, away from the sun).
inline float calibrate(const Tables& tb) {
    const V3 sun = sun_dir(kPhotoHour), moon = moon_dir(kPhotoHour);
    double num = 0, den = 0;
    for (int j = 0; j < kPhotoH; ++j) {
        const float el = (kPhotoElTop - (j + .5f) / kPhotoH * (kPhotoElTop - kPhotoElBot)) * kDeg;
        if (el < 6.f * kDeg) continue;
        for (int i = 0; i < kPhotoW; ++i) {
            const float az = (kPhotoAz0 + (i + .5f) / kPhotoW * 360.f) * kDeg;
            const V3 d = from(az, el);
            if (dot(d, sun) > std::cos(25.f * kDeg)) continue;
            const uint8_t* px = &kPhoto[(j * kPhotoW + i) * 4];
            if (px[3] > 60) continue;   // (clouds)
            auto lin = [](uint8_t v) { const float c = v / 255.f; return c <= .04045f ? c / 12.92f : std::pow((c + .055f) / 1.055f, 2.4f); };
            const V3 photo{lin(px[0]), lin(px[1]), lin(px[2])};
            const V3 m = radiance(tb, d, sun, moon);
            num += lum(photo) * lum(m);
            den += lum(m) * lum(m);
        }
    }
    return den > 0 ? static_cast<float>(num / den) : 1.f;
}

// One hour, one weather (haze: the Mie density's multiplier). k_photo: calibrate() of the clear air; a_photo: the
// adaptation light at the photographed hour.
// moon: where it really stands and how bright; without it the full one across from the sun.
inline float smooth(float a, float b, float x);
struct Moon { V3 dir{0.f, -1.f, 0.f}; float light = 1.f; bool real = false; };
inline void bake(const Tables& tb, float hour, float k_photo, float a_photo, Sky& out, const Moon& moon = {}, float noon = 0.f) {
    out.hour = hour;
    out.haze = tb.haze;
    out.sun = sun_dir(hour, noon);
    out.moon = moon.real ? moon.dir : moon_dir(hour);
    std::vector<V3> raw(kSW * kSH);
    for (int j = 0; j < kSH; ++j) {
        const float el = sky_el((j + .5f) / kSH);
        for (int i = 0; i < kSW; ++i) raw[j * kSW + i] = radiance(tb, from((i + .5f) / kSW * 2.f * kPi, el), out.sun, out.moon, moon.light);
    }
    V3 amb = v3(0), ring = v3(0);
    float wa = 0, wr = 0;
    for (int j = 0; j < kSH; ++j) {
        const float el = sky_el((j + .5f) / kSH), el1 = sky_el((j + 1.f) / kSH), el0 = sky_el(float(j) / kSH);
        const float solid = (std::max)(0.f, std::sin(el1) - std::sin(el0));   // (a band's share of the sphere)
        for (int i = 0; i < kSW; ++i) {
            if (el > 0) { amb = amb + raw[j * kSW + i] * solid; wa += solid; }
            if (el > 0 && el < 4.f * kDeg) { ring = ring + raw[j * kSW + i] * solid; wr += solid; }
        }
    }
    amb = amb * (1.f / (std::max)(wa, 1e-6f));
    ring = ring * (1.f / (std::max)(wr, 1e-6f));
    const float adapt = adapt_light(tb, amb, out.sun);
    out.exposure = k_photo * (std::min)(std::pow(a_photo / adapt, .72f), 25.f);   // (the night stays a night)
    const float k = out.exposure;
    out.rgba.resize(kSW * kSH * 4);
    for (int p = 0; p < kSW * kSH; ++p) {
        out.rgba[p * 4 + 0] = raw[p].x * k;
        out.rgba[p * 4 + 1] = raw[p].y * k;
        out.rgba[p * 4 + 2] = raw[p].z * k;
        out.rgba[p * 4 + 3] = 1.f;
    }
    out.amb = amb * k;
    out.ring = ring * k;
    // A night without a moon is not brown under the town's lamps, nor black: the air's own glow and all the stars, a dark blue
    // grey, somewhat paler low down where one looks through more of it. Under a moon it is lost in the moon's sky.
    const float glow = smooth(-.10f, -.24f, elevation(out.sun)) * (1.f - smooth(.06f, .60f, moon.light * smooth(-.02f, .20f, elevation(out.moon))));
    if (glow > 0.f) {
        const V3 own = V3{.0052f, .0092f, .0190f} * glow;
        const auto low = [](float el) { return 1.f + 1.1f * std::exp(-(std::max)(0.f, el) * 5.5f); };
        for (int j = 0; j < kSH; ++j) {
            const V3 c = own * low(sky_el((j + .5f) / kSH));
            for (int i = 0; i < kSW; ++i) { float* q = &out.rgba[(j * kSW + i) * 4]; q[0] += c.x; q[1] += c.y; q[2] += c.z; }
        }
        out.amb = out.amb + own * 1.25f;
        out.ring = out.ring + own * 1.95f;
    }
    // the light of the sun and the moon reaching the eye (exposed: per steradian of the disc, the shader scales it)
    out.sun_c = tb.T(tb.air.eye, -out.sun.y) * k;
    out.moon_c = tb.T(tb.air.eye, -out.moon.y) * kMoonTint * (kMoon * k * moon.light);
    for (int i = 0; i < 4; ++i) {
        const float mu = std::sin(elevation(out.sun) + (i * 2.f / 3.f - 1.f) * kDeg);
        out.low[i] = tb.T(1.3f, mu) * k; out.high[i] = tb.T(8.f, mu) * k;
    }
}

// The worker: the render thread asks (want) for an hour and a haze and takes (take) the sky when it is ready; the
// tables of the clear air and the photographed hour are made once, first.
class Baker {
public:
    void want(float hour, float haze, const Moon& moon = {}, float noon = 0.f) {
        std::lock_guard<std::mutex> lk(mx_);
        if (std::fabs(hour - want_hour_) < 1e-4f && std::fabs(haze - want_haze_) < 1e-4f && std::fabs(noon - want_noon_) < 1e-4f && dot(moon.dir, want_moon_.dir) > .99995f &&
            std::fabs(moon.light - want_moon_.light) < .02f && moon.real == want_moon_.real) return;
        want_moon_ = moon;
        want_hour_ = hour;
        want_haze_ = haze;
        want_noon_ = noon;
        dirty_ = true;
        if (!started_) {
            started_ = true;
            // (once: without it the painted sky stays)
            shortage::spare(shortage::Sky, [this] { std::thread([this] { shortage::spare(shortage::Sky, [this] { run(); }); }).detach(); });
        }
        cv_.notify_one();
    }
    // a new sky since the last take (true), and the photographed hour's (once)
    bool take(Sky& out) {
        std::lock_guard<std::mutex> lk(mx_);
        if (!fresh_) return false;
        out = ready_;
        fresh_ = false;
        return true;
    }
    bool photo(Sky& out) {
        std::lock_guard<std::mutex> lk(mx_);
        if (!photo_ready_) return false;
        out = photo_;
        return true;
    }
    // the whole work at once, on this thread (tests)
    static void once(float hour, float haze, Sky& out, Sky* at_photo = nullptr, float noon = 0.f, const Moon& moon = {}) {
        Tables clear;
        clear.build(1.f);
        const float k = calibrate(clear);
        Sky p;
        bake(clear, kPhotoHour, k, 1.f, p);
        const float a = adapt_light(clear, p.amb * (1.f / p.exposure), p.sun);
        bake(clear, kPhotoHour, k, a, p);
        if (at_photo) *at_photo = p;
        if (std::fabs(haze - 1.f) < 1e-4f) bake(clear, hour, k, a, out, moon, noon);
        else {
            Tables t;
            t.build(haze);
            bake(t, hour, k, a, out, moon, noon);
        }
    }

private:
    void run() {
        Tables clear;
        clear.build(1.f);
        const float k = calibrate(clear);
        Sky p;
        bake(clear, kPhotoHour, k, 1.f, p);
        const float a = adapt_light(clear, p.amb * (1.f / p.exposure), p.sun);
        bake(clear, kPhotoHour, k, a, p);
        {
            std::lock_guard<std::mutex> lk(mx_);
            photo_ = p;
            photo_ready_ = true;
        }
        Tables weather;
        float built = -1.f;
        for (;;) {
            float hour, haze, noon;
            Moon moon;
            {
                std::unique_lock<std::mutex> lk(mx_);
                cv_.wait(lk, [this] { return dirty_; });
                dirty_ = false;
                hour = want_hour_;
                haze = want_haze_;
                noon = want_noon_;
                moon = want_moon_;
            }
            const Tables* tb = &clear;
            if (std::fabs(haze - 1.f) > .01f) {
                if (std::fabs(haze - built) > .05f) { weather.build(haze); built = haze; }
                tb = &weather;
            }
            Sky s;
            bake(*tb, hour, k, a, s, moon, noon);
            std::lock_guard<std::mutex> lk(mx_);
            ready_ = std::move(s);
            fresh_ = true;
        }
    }
    std::mutex mx_;
    std::condition_variable cv_;
    bool started_ = false, dirty_ = false, fresh_ = false, photo_ready_ = false;
    float want_hour_ = -100.f, want_haze_ = -100.f, want_noon_ = 0.f;
    Moon want_moon_;
    Sky ready_, photo_;
};

// ---- what the frame passes to the shader (home_sky_glsl.h: uAtm, and uAtmHaze for every program's haze) ---------------
inline float smooth(float a, float b, float x) {
    const float t = (std::max)(0.f, (std::min)(1.f, (x - a) / (b - a)));
    return t * t * (3.f - 2.f * t);
}
// Rain or snow (0..1 falling) as cloud: a drizzle already greys most of the sky, a downpour or a blizzard all of it.
inline float overcast(float rain, float snow) {
    const float s = (std::max)(rain, snow);
    return smooth(0.f, .08f, s) * (.55f + .45f * (std::min)(1.f, s / .6f));
}
// A few clouds are the photograph's; from half the sky on they close.
inline float dull(float cloud) { return smooth(.38f, .92f, cloud); }
inline float haze_of(float ov) { return 1.f + 3.f * ov; }   // (the Mie density: the air thickens under cloud)
// The photograph's share: whole around its own hour in clear weather, none an hour and a half away or under cloud.
inline float photo_share(float hour, float ov) {
    return (1.f - smooth(.35f, 1.4f, std::fabs(hour - kPhotoHour))) * (1.f - smooth(.05f, .35f, ov));
}
// What one sees of thick fog: light from everywhere, whatever way one looks. By day it is bright.
inline V3 fog_light(const Sky& now, float rain, const Moon& real) {
    const V3 moon = real.real ? real.dir : moon_dir(now.hour);
    const float up = elevation(now.sun), above = lum(now.amb) * 2.f + lum(now.sun_c) * .6f * (std::max)(0.f, -now.sun.y) + lum(now.moon_c) * .3f * (std::max)(0.f, -moon.y);
    const float l = .70f * (1.f - std::exp(-above * .50f)) * (1.f - .25f * rain), low = 1.f - smooth(.02f, .30f, up);
    return (V3{.965f, 1.f, 1.03f} * (1.f - low) + V3{1.07f, .985f, .90f} * low) * l;
}
struct Look {
    float hour = 12.f, rain = 0.f, snow = 0.f, lamps = 0.f, seconds = 0.f;
    float cloud = 0.f;                         // a dull sky without rain
    float noon = 0.f;                          // as for sun_dir
    float clouds = 1.f, which = 0.f;           // how many of the photograph's clouds are there, and another part of them for every number
    Moon moon;
};
// now: the baked sky nearest the hour; then: the photographed hour's. u: uAtm[15]; haze: uAtmHaze (rgb the haze's
// colour over the photographed hour's, w 1). The sun, the moon and the stars are where they were for the air baked (a
// few milliseconds behind while the hour runs), so its glow stays round the disc.
inline void uniforms(const Sky& now, const Sky& then, const Look& l, float u[15][4], float haze[4]) {
    auto put = [&](int i, V3 v, float w) { u[i][0] = v.x; u[i][1] = v.y; u[i][2] = v.z; u[i][3] = w; };
    const float hour = now.hour >= 0.f ? now.hour : l.hour;
    const float ov = (std::max)(overcast(l.rain, l.snow), dull(l.cloud)), snowy = l.snow / (std::max)(1e-4f, l.rain + l.snow);
    const float share = photo_share(hour, ov);
    const V3 sun = now.hour >= 0.f ? now.sun : sun_dir(hour, l.noon), moon = l.moon.real ? l.moon.dir : moon_dir(hour);
    const float se = elevation(sun), me = elevation(moon);
    const float night = smooth(-.03f, -.15f, se);
    put(0, {1.f, share, ov}, snowy);
    put(1, sun, (1.f - ov) * smooth(-.02f, .01f, se));
    put(2, now.sun_c, l.seconds);
    put(3, moon, (1.f - ov) * smooth(-.02f, .03f, me) * (.12f + .88f * night));
    put(4, now.moon_c, (1.f - ov) * smooth(-.07f, -.2f, se));
    put(5, now.amb, star_turn(hour));
    put(6, then.amb, .035f * l.lamps);
    put(7, then.sun_c, (std::min)(1.f, l.rain * 1.2f + ov * .3f));
    put(8, {kPhotoSun[0], kPhotoSun[1], kPhotoSun[2]}, l.which);
    // the overcast's underside: a share of all the light above it, greyer and darker in rain, white in snow
    const float above = lum(now.amb) * 2.f + lum(now.sun_c) * .6f * (std::max)(0.f, -sun.y) +
                        lum(now.moon_c) * .3f * (std::max)(0.f, -moon.y);
    const V3 tint = V3{.78f, .82f, .86f} * (.6f * (1.f - snowy)) + V3{.80f, .83f, .88f} * snowy;
    const V3 deck = tint * (.22f * above);
    // the far land: lit by the sky and the sun as now over as then (under cloud, by the deck)
    auto land_light = [](const Sky& s) { return s.amb * 2.f + s.sun_c * (.5f * (std::max)(0.f, -s.sun.y)); };
    auto clampv = [](V3 v, float lo, float hi) {
        return V3{(std::min)(hi, (std::max)(lo, v.x)), (std::min)(hi, (std::max)(lo, v.y)), (std::min)(hi, (std::max)(lo, v.z))};
    };
    const V3 lt = land_light(then);
    V3 land = land_light(now) / (lt + v3(1e-6f));
    land = land * (1.f - ov) + (deck * .8f) / (lt + v3(1e-6f)) * ov;
    put(9, clampv(land, .003f, 4.f), 0.f);
    put(10, deck, 0.f);
    put(11, pole(), 0.f);
    put(12, {kPhotoAz0, kPhotoElTop, kPhotoElBot}, l.clouds);
    put(13, {kLand[0], kLand[1], kLand[2]}, kLand[3]);
    put(14, {kCloudMean[0], kCloudMean[1], kCloudMean[2]}, 0.f);
    // the haze of the distance: the sky's lowest band now over then; under cloud the deck's
    V3 h = now.ring / (then.ring + v3(1e-6f));
    h = h * (1.f - ov) + (deck * .9f) / (then.ring + v3(1e-6f)) * ov;
    h = clampv(h, .005f, 3.f) * (1.f - share) + v3(share);
    haze[0] = h.x; haze[1] = h.y; haze[2] = h.z; haze[3] = 1.f;
}

} }
