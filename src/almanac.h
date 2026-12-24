// 1997 as it stood in the sky: dates, the sun, the moon with its two eclipses, comet Hale-Bopp. Kingsmere keeps that
// year (docs: laras_home/city/README.md), so whoever looks up on 30 March sees what stood there on 30 March.
//
// Positions good to a few hundredths of a degree for the sun and moon (the leading terms of Meeus, Astronomical
// Algorithms, chapters 25 and 47) and for the comet (its orbit of March 1997 as two bodies). test/almanac_test.cpp
// holds them against dated facts: full moons, both eclipses, the comet's closest day.
#pragma once
#include <algorithm>
#include <cmath>

namespace trmod { namespace almanac {
constexpr double kPi = 3.14159265358979323846, kDeg = kPi / 180.;
constexpr double kLatitude = 50.7, kLongitude = -1.2;          // an English Channel town of our own
constexpr int kDays = 365;

struct Date { int day = 1, month = 1, weekday = 0; };           // weekday 0 Monday
// Day 0 is Wednesday, 1 January 1997.
inline Date date(int day) {
    static const int n[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    day = (day % kDays + kDays) % kDays;
    Date d;
    d.weekday = (day + 2) % 7;
    for (int m = 0; m < 12; day -= n[m++]) if (day < n[m]) { d.month = m + 1; d.day = day + 1; break; }
    return d;
}
inline int day_of(int month, int day) {
    static const int before[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
    return before[(std::max)(1, (std::min)(12, month)) - 1] + day - 1;
}
constexpr int kSummerFrom = 88, kSummerTo = 298;                // clocks: 30 March and 26 October 1997, both at 01:00 UT
inline bool summer(int day, double hour) { return day * 24. + hour >= kSummerFrom * 24. + 2. && day * 24. + hour < kSummerTo * 24. + 2.; }
// Julian day of a wall clock's hour in England.
inline double julian(int day, double hour) { return 2450449.5 + day + (hour - (summer(day, hour) ? 1. : 0.)) / 24.; }

struct Place { double ra = 0, dec = 0, dist = 1; };              // radians, equator of date (near enough J2000); AU or earth radii
struct Sight { double az = 0, el = 0; };                        // radians: azimuth from north toward east

inline double turn(double a) { a = std::fmod(a, 2 * kPi); return a < 0 ? a + 2 * kPi : a; }
inline Place equator(double lon, double lat, double dist, double t) {
    const double e = (23.439291 - .0130042 * t) * kDeg;
    return {turn(std::atan2(std::sin(lon) * std::cos(e) - std::tan(lat) * std::sin(e), std::cos(lon))),
            std::asin(std::sin(lat) * std::cos(e) + std::cos(lat) * std::sin(e) * std::sin(lon)), dist};
}
inline Sight look(const Place& p, double jd, double latitude = kLatitude, double longitude = kLongitude) {
    const double d = jd - 2451545., st = (280.46061837 + 360.98564736629 * d + longitude) * kDeg;
    const double h = st - p.ra, f = latitude * kDeg;
    return {turn(std::atan2(-std::sin(h) * std::cos(p.dec), std::sin(p.dec) * std::cos(f) - std::cos(p.dec) * std::sin(f) * std::cos(h))),
            std::asin(std::sin(p.dec) * std::sin(f) + std::cos(p.dec) * std::cos(f) * std::cos(h))};
}
struct Ecliptic { double lon, lat, dist; };
inline Ecliptic sun_ecliptic(double jd) {
    const double t = (jd - 2451545.) / 36525., m = (357.52911 + 35999.05029 * t) * kDeg;
    const double c = (1.914602 - .004817 * t) * std::sin(m) + .019993 * std::sin(2 * m) + .000289 * std::sin(3 * m);
    const double e = .016708634 - .000042037 * t, v = m + c * kDeg;
    return {turn((280.46646 + 36000.76983 * t + c) * kDeg), 0., 1.000001018 * (1 - e * e) / (1 + e * std::cos(v))};
}
inline Place sun(double jd) { const auto s = sun_ecliptic(jd); return equator(s.lon, 0, s.dist, (jd - 2451545.) / 36525.); }
inline Ecliptic moon_ecliptic(double jd) {
    const double t = (jd - 2451545.) / 36525.;
    const double l = 218.3164477 + 481267.88123421 * t, d = (297.8501921 + 445267.1114034 * t) * kDeg, m = (357.5291092 + 35999.0502909 * t) * kDeg,
                 n = (134.9633964 + 477198.8675055 * t) * kDeg, f = (93.2720950 + 483202.0175233 * t) * kDeg;
    const double e = 1 - .002516 * t;
    static const struct { signed char d, m, n, f; float s, c; } lon[] = {
        {0, 0, 1, 0, 6.288774f, -20905.355f}, {2, 0, -1, 0, 1.274027f, -3699.111f}, {2, 0, 0, 0, .658314f, -2955.968f}, {0, 0, 2, 0, .213618f, -569.925f},
        {0, 1, 0, 0, -.185116f, 48.888f}, {0, 0, 0, 2, -.114332f, -3.149f}, {2, 0, -2, 0, .058793f, 246.158f}, {2, -1, -1, 0, .057066f, -152.138f},
        {2, 0, 1, 0, .053322f, -170.733f}, {2, -1, 0, 0, .045758f, -204.586f}, {0, 1, -1, 0, -.040923f, -129.620f}, {1, 0, 0, 0, -.034720f, 108.743f},
        {0, 1, 1, 0, -.030383f, 104.755f}, {2, 0, 0, -2, .015327f, 10.321f}, {0, 0, 1, 2, -.012528f, 0.f}, {0, 0, 1, -2, .010980f, 79.661f},
        {4, 0, -1, 0, .010675f, -34.782f}, {0, 0, 3, 0, .010034f, -23.210f}, {4, 0, -2, 0, .008548f, -21.636f}, {2, 1, -1, 0, -.007888f, 24.208f},
        {2, 1, 0, 0, -.006766f, 30.824f}, {1, 0, -1, 0, -.005163f, -8.379f}, {1, 1, 0, 0, .004987f, -16.675f}, {2, -1, 1, 0, .004036f, -12.831f}};
    static const struct { signed char d, m, n, f; float s; } lat[] = {
        {0, 0, 0, 1, 5.128122f}, {0, 0, 1, 1, .280602f}, {0, 0, 1, -1, .277693f}, {2, 0, 0, -1, .173237f}, {2, 0, -1, 1, .055413f}, {2, 0, -1, -1, .046271f},
        {2, 0, 0, 1, .032573f}, {0, 0, 2, 1, .017198f}, {2, 0, 1, -1, .009266f}, {0, 0, 2, -1, .008822f}, {2, -1, 0, -1, .008216f}, {2, 0, -2, -1, .004324f},
        {2, 0, 1, 1, .004200f}, {2, 1, 0, -1, -.003359f}};
    double a = 0, b = 0, r = 385000.56;
    const auto w = [&](int k) { return k == 0 ? 1. : (k == 1 || k == -1) ? e : e * e; };
    for (const auto& q : lon) { const double x = q.d * d + q.m * m + q.n * n + q.f * f; a += q.s * w(q.m) * std::sin(x); r += q.c * w(q.m) * std::cos(x); }
    for (const auto& q : lat) b += q.s * w(q.m) * std::sin(q.d * d + q.m * m + q.n * n + q.f * f);
    return {turn((l + a) * kDeg), b * kDeg, r / 6378.14};
}
inline Place moon(double jd) { const auto q = moon_ecliptic(jd); return equator(q.lon, q.lat, q.dist, (jd - 2451545.) / 36525.); }
// The moon sinks by up to a degree for somebody who stands on the earth and not in its middle.
inline Sight moon_sight(double jd) {
    const Place p = moon(jd);
    Sight s = look(p, jd);
    s.el -= std::asin(std::cos(s.el) / p.dist);
    return s;
}
// How much of the moon is lit, 0..1.
inline double moon_lit(double jd) {
    const auto q = moon_ecliptic(jd), s = sun_ecliptic(jd);
    return .5 * (1 - std::cos(q.lat) * std::cos(q.lon - s.lon));
}
// The earth's shadow on the moon: distance of the moon's middle from the shadow's, and the shadow's radius, both in
// radii of the moon. Dark within shadow - 1, touched below shadow + 1.
struct Eclipse { double off, shadow; };
inline Eclipse eclipse(double jd) {
    const auto q = moon_ecliptic(jd), s = sun_ecliptic(jd);
    const double x = std::remainder(q.lon - s.lon - kPi, 2 * kPi) * std::cos(q.lat), r = std::asin(.2725 / q.dist);
    const double shadow = 1.02 * (std::asin(1 / q.dist) + 8.794 / 3600 * kDeg / s.dist - .26656 * kDeg / s.dist);
    return {std::hypot(x, q.lat) / r, shadow / r};
}

// Hale-Bopp: where it stood, where the sun stood from it. Elements of March 1997 (J2000).
// r: from the sun, AU; away: from the sun through the comet; along: its way; geo: from the earth, AU (all equatorial)
struct Comet { Place at; double r = 1; double away[3] = {}, along[3] = {}, geo[3] = {}; };
inline Comet comet(double jd) {
    constexpr double q = .9141335, e = .9950817, inc = 89.42889 * kDeg, node = 282.47069 * kDeg, peri = 130.59067 * kDeg, T = 2450539.6381;
    const double a = q / (1 - e), m = .01720209895 / (a * std::sqrt(a)) * (jd - T);
    double E = m < 0 ? -.05 : .05;                               // a long ellipse: Newton from near its tip
    for (int i = 0; i < 60; ++i) {
        const double g = E - e * std::sin(E) - m, d = g / (1 - e * std::cos(E));
        E -= (std::max)(-.2, (std::min)(.2, d));
        if (std::fabs(d) < 1e-13) break;
    }
    const double v = 2 * std::atan(std::sqrt((1 + e) / (1 - e)) * std::tan(E / 2)), r = a * (1 - e * std::cos(E)), u = v + peri;
    const double x = r * (std::cos(node) * std::cos(u) - std::sin(node) * std::sin(u) * std::cos(inc)),
                 y = r * (std::sin(node) * std::cos(u) + std::cos(node) * std::sin(u) * std::cos(inc)), z = r * std::sin(u) * std::sin(inc);
    const auto s = sun_ecliptic(jd);                             // the sun from the earth
    const double gx = x + s.dist * std::cos(s.lon), gy = y + s.dist * std::sin(s.lon), dist = std::sqrt(gx * gx + gy * gy + z * z);
    Comet c;
    c.at = equator(std::atan2(gy, gx), std::asin(z / dist), dist, (jd - 2451545.) / 36525.);
    c.r = r;
    const double o = 23.4393 * kDeg;
    const auto turned = [&](double ax, double ay, double az, double k, double* out) {
        out[0] = ax * k; out[1] = (ay * std::cos(o) - az * std::sin(o)) * k; out[2] = (ay * std::sin(o) + az * std::cos(o)) * k;
    };
    turned(x, y, z, 1 / r, c.away);
    turned(gx, gy, z, 1, c.geo);
    const double w = u + kPi / 2;                                // a quarter turn on: the way round the sun
    turned(std::cos(node) * std::cos(w) - std::sin(node) * std::sin(w) * std::cos(inc), std::sin(node) * std::cos(w) + std::cos(node) * std::sin(w) * std::cos(inc),
           std::sin(w) * std::sin(inc), 1, c.along);
    return c;
}
// A place in its tail: so dist from the head (AU), lagging behind the line away from the sun by an angle.
inline Place tail(const Comet& c, double dist, double lag) {
    double p[3];
    for (int i = 0; i < 3; ++i) p[i] = c.geo[i] + dist * (c.away[i] * std::cos(lag) - c.along[i] * std::sin(lag));
    const double d = std::sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
    return {turn(std::atan2(p[1], p[0])), std::asin(p[2] / d), d};
}
// Its brightness as the eye saw it (the British Astronomical Association's curve, smoothed): magnitude.
inline double comet_magnitude(double jd) {
    const Comet c = comet(jd);
    return -.95 + 5 * std::log10(c.at.dist) + 8. * std::log10(c.r);
}
} }
