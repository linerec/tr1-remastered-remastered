#pragma once
#include "city_moments.h"
#include "weather.h"
#include "year.h"
namespace trmod { namespace moments {
// Only the explicit cheat changes the calendar. No camera or input changes.
inline void visit(int which) {
    struct Date { int m,d; float h; };
    static constexpr Date when[]={{0,0,0},
        {5,24,0.0f}, // dusk
        {7,18,22.26f}, // night
        {9,10,22.35f}, // beam
        {9,15,-1.0f}, // dawn
        {8,17,9.5f}, // lifeboat
        {12,24,14.65f}, // gale
        {6,21,-2.0f}, // sunrise
        {7,14,17.8f}, // mirror
        {7,12,8.4f}, // porpoises
        {9,23,23.2f}, // glow
        {8,18,22.1f}, // moon
        {7,11,18.75f}, // rainbow
        {8,23,18.5f}, // band
        {8,30,21.5f}, // fireworks
        {8,9,11.5f}, // sound
    };
    if (which<1 || which>Sound) return;
    auto a=when[which];
    const auto s=year::sun_hours(almanac::day_of(a.m,a.d));
    if (which==Dusk) a.h=s.set;
    if (which==Dawn) a.h=s.rise+.035f;
    if (which==Sunrise) a.h=s.rise+.015f;
    year::go_at(almanac::day_of(a.m,a.d),a.h);
    weather::state().hurry=true;
    weather::set(which==Gale ? weather::Rain : which==Beam ? weather::Fog : weather::Clear);
    requested.store(which);
}
} }
