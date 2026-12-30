// Light falling on Kingsmere. Coordinates in the atmosphere are y down, as in View.
#pragma once
#include "sky_atmo.h"
#include "year.h"
#include "weather.h"

namespace trmod { namespace city { namespace twilight {
using sky::V3;
inline float ramp(float a, float b, float x) { return year::ease((x-a)/(b-a)); }
inline float mix(float a, float b, float t) { return a + (b-a)*t; }
inline V3 mix(V3 a, V3 b, float t) { return a + (b-a)*t; }
inline void put(float* dest, V3 c) { dest[0] = c.x; dest[1] = c.y; dest[2] = c.z; }
inline V3 position(int ticks) { return sky::sun_dir(year::sky_hour(ticks), year::sun_at_noon()); }
inline float degrees(V3 d) { return sky::elevation(d)/sky::kDeg; }
inline bool dipped(int ticks) { return -position(ticks).y <= .017452406f; }

// sky::bake, haze 1, photo exposure, at integer elevations. Direct normal and three
// cosine integrals of the upper sky / pi, in linear RGB. For each texel sum
// L * max(0,n.d) * 2*(sin(el1)-sin(el0))/kSW. Rotational symmetry leaves only
// altitude to interpolate. No sky texture readback, worker dependency or frame allocation.
struct Sample { float height; V3 sun, up, facing, away; };
inline Sample sample(float h) {
    static constexpr Sample table[] = {
        {-10, {0.00000f, 0.00000f, 0.00000f}, {0.00479f, 0.00965f, 0.02204f}, {0.00603f, 0.00913f, 0.01616f}, {0.00790f, 0.01164f, 0.01848f}},
        { -8, {0.00000f, 0.00000f, 0.00000f}, {0.00611f, 0.00981f, 0.02247f}, {0.01277f, 0.01113f, 0.01783f}, {0.00817f, 0.01092f, 0.01719f}},
        { -6, {0.00000f, 0.00000f, 0.00000f}, {0.01652f, 0.01493f, 0.03251f}, {0.04655f, 0.02439f, 0.03218f}, {0.01046f, 0.01119f, 0.01870f}},
        { -5, {0.00000f, 0.00000f, 0.00000f}, {0.04433f, 0.03317f, 0.07173f}, {0.10257f, 0.05328f, 0.07300f}, {0.01962f, 0.01656f, 0.03107f}},
        { -4, {0.00000f, 0.00000f, 0.00000f}, {0.09811f, 0.06826f, 0.14261f}, {0.17500f, 0.09253f, 0.12604f}, {0.04765f, 0.03360f, 0.06617f}},
        { -3, {0.00000f, 0.00000f, 0.00000f}, {0.13219f, 0.08786f, 0.16307f}, {0.19801f, 0.10652f, 0.13310f}, {0.07523f, 0.04466f, 0.07801f}},
        { -2, {0.00000f, 0.00000f, 0.00000f}, {0.16275f, 0.10911f, 0.17602f}, {0.22012f, 0.12203f, 0.13662f}, {0.11152f, 0.06074f, 0.08759f}},
        { -1, {0.00000f, 0.00000f, 0.00000f}, {0.17742f, 0.13343f, 0.20104f}, {0.24269f, 0.14078f, 0.14992f}, {0.14436f, 0.08471f, 0.10649f}},
        {  0, {6.89530f, 0.63548f, 0.00367f}, {0.18110f, 0.15308f, 0.21764f}, {0.27869f, 0.16152f, 0.15728f}, {0.16838f, 0.11076f, 0.12379f}},
        {  1, {10.81852f, 1.90986f, 0.05584f}, {0.17454f, 0.16954f, 0.23511f}, {0.28475f, 0.18405f, 0.16871f}, {0.17245f, 0.13421f, 0.14075f}},
        {  2, {12.67683f, 3.32025f, 0.25219f}, {0.16594f, 0.18188f, 0.25495f}, {0.28054f, 0.20402f, 0.18580f}, {0.16843f, 0.15205f, 0.15893f}},
        {  3, {13.43736f, 4.54655f, 0.61374f}, {0.15748f, 0.19100f, 0.27811f}, {0.27214f, 0.21989f, 0.20759f}, {0.16185f, 0.16543f, 0.18070f}},
        {  4, {13.69663f, 5.55210f, 1.10713f}, {0.15048f, 0.19749f, 0.29905f}, {0.26327f, 0.23188f, 0.22886f}, {0.15537f, 0.17486f, 0.20052f}},
        {  6, {13.62602f, 6.97091f, 2.21189f}, {0.14015f, 0.20536f, 0.33302f}, {0.24652f, 0.24699f, 0.26618f}, {0.14448f, 0.18587f, 0.23292f}},
        {  8, {13.29262f, 7.83459f, 3.23774f}, {0.13305f, 0.20924f, 0.35781f}, {0.23153f, 0.25425f, 0.29550f}, {0.13603f, 0.19055f, 0.25608f}},
        { 10, {12.90500f, 8.35299f, 4.07856f}, {0.12796f, 0.21115f, 0.37572f}, {0.21809f, 0.25669f, 0.31697f}, {0.12947f, 0.19219f, 0.27228f}},
        { 12, {12.52424f, 8.66276f, 4.73962f}, {0.12411f, 0.21194f, 0.38864f}, {0.20602f, 0.25625f, 0.33253f}, {0.12414f, 0.19198f, 0.28310f}},
        { 16, {11.82512f, 8.91108f, 5.64018f}, {0.11861f, 0.21187f, 0.40495f}, {0.18556f, 0.25086f, 0.35086f}, {0.11588f, 0.18907f, 0.29480f}},
        { 20, {11.22051f, 8.91785f, 6.16072f}, {0.11472f, 0.21075f, 0.41369f}, {0.16931f, 0.24323f, 0.35894f}, {0.10955f, 0.18471f, 0.29868f}},
    };
    const Sample* b = table + 1;
    while (b->height < h && b->height < 20) ++b;
    const Sample& a = b[-1];
    const float t = (std::max)(0.f,(std::min)(1.f,(h-a.height)/(b->height-a.height)));
    return {h,mix(a.sun,b->sun,t),mix(a.up,b->up,t),mix(a.facing,b->facing,t),mix(a.away,b->away,t)};
}
struct Light {
    float weight = 0, height = 0, beam = 0, four = 0, mist = 0;
    V3 dir{}, disc{}, fill{}, sideLight{};
};
inline Light light(int day, float hour, float cloud, float wind, float fog) {
    Light l;
    const int ticks = daylight::clock_ticks().load(std::memory_order_relaxed);
    // As in year::sky_hour / sun_at_noon, using the date and civil hour of
    // this View. A still renderer need not run the town clock.
    const bool held = weather::light_ticks(ticks) != ticks;
    const bool scene = weather::exposure().load() >= 0 && weather::test_hour().load() < 0 && weather::state().shown.load() < 0;
    const float clock = held ? hour : year::painted_hour(day,hour);
    l.dir = sky::sun_dir(clock,scene ? 0.f : year::noon_height(day));
    const float h = l.height = degrees(l.dir);
    // Use the unbent arc for the daylight join too. Even a midwinter noon stays noon.
    const float arc = degrees(sky::sun_dir(clock));
    l.weight = ramp(-16,-10,h)*(1-ramp(16,25,arc));
    if (l.weight <= 0) return l;
    const Sample s = sample(h);
    const float grey = ramp(.35f,.94f,cloud), blue = ramp(-6,-1,h), gold = ramp(0,10,h);
    // Direct light loses energy along its long path. Split intensity from chromaticity
    // so that foliage, the water and the shadow pass agree when the last limb goes.
    l.beam = ramp(-.28f,.28f,h)*(.44f+.56f*ramp(.0f,9.f,h))*s.sun.x/13.6f*(1-.92f*grey);
    l.disc = s.sun*(1.f/(std::max)(.01f,s.sun.x));
    // Convert the atmosphere's spectral ratios to the street's direct scale.
    // A neutral card is gold at three degrees and loses its blue cast in cloud.
    const float low = blue*(1-ramp(4,12,h));
    l.disc.y = powf(l.disc.y,1+.26f*low);
    l.disc.z = powf(l.disc.z,1+.56f*low);
    // The red of the low arc belongs to the bright side only. Use sky luminance
    // for the diffuse floor and retain its blue excess as the sun climbs.
    const float y = sky::lum(s.up), b = (std::max)(0.f,s.up.z-y);
    V3 fill = {y*(.70f-.186f*low),y*(.96f-.15f*low),y*(1.17f-.01f*low)+b*(.68f+.05f*low)};
    fill = mix(fill,sky::v3(y*.97f),grey*.80f);
    l.fill = fill + V3{.013f,.023f,.055f}*((1-ramp(-9,-1,h))*(.7f+.3f*ramp(-10,-6,h)));
    const V3 side = s.facing-s.away;
    l.sideLight = side*((1-grey)*blue*(1.85f-.8f*gold+.85f*ramp(1,-2,h)));
    if (h < 3 && h > -4) {
        // Clock minutes, even when the season stretches one side of sunset more than the other.
        const float delta = clock < sky::kNoon ? 4.f/60 : -4.f/60;
        const float then = year::painted_hour(day,hour+delta), now = year::painted_hour(day,hour);
        l.four = (std::max)(.1f,degrees(sky::sun_dir(clock+(held ? delta : then-now)))-h);
    }
    if (clock < sky::kNoon && h < 10) {
        const auto a = year::air(day,hour);
        const float cool = ramp(5.f,.2f,a.warm-a.dew), still = 1-ramp(.12f,.63f,wind);
        const float bank = (std::max)(a.fog,year::fogs_made(day).thick);
        l.mist = ramp(-10,-4,h)*(1-ramp(1,10,h))*still*(.015f+cool*a.damp()*(.045f+.25f*bank))*(1-.7f*fog);
    }
    return l;
}
} } }
