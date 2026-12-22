// Adaptive Lara's Home score. Decisions stay on the game thread.
#pragma once
#include <cstdint>
#include <cstring>

namespace trmod { namespace score {
enum Cue { Quiet, Manor, Phone, Market, City, A37, Fields, Coast, Cheque, Rain, Escape, Chase, Pass, Count };
inline const char* name(Cue c) {
    static constexpr const char* names[] = {"quiet", "manor", "phone", "market", "city", "a37",
        "fields", "coast", "cheque", "rain", "escape", "chase", "pass"};
    return names[c];
}
inline Cue parse(const char* s) {
    for (int i=1; i<Count; ++i) if (!std::strcmp(name(Cue(i)),s)) return Cue(i);
    return Quiet;
}
struct Context {
    int room = -1;
    float x = 0, z = 0, speed = 0;
    bool driving = false, threatened = false, nightRain = false, dialogue = false, cinematic = false;
    Cue scene = Quiet;
};
Context world();
inline bool story(Cue c) { return c==Phone || c==Cheque; }
inline bool danger(Cue c) { return c==Escape || c==Chase; }
struct Director {
    Cue current = Quiet, pending = Quiet;
    int since = 0, dangerUntil = 0;
    Cue choose(Context w, int tick) {
        if (w.cinematic) return w.scene;
        if (w.threatened) dangerUntil = tick + 30*14;
        if (tick < dangerUntil)
            return w.driving && w.speed > (current==Chase ? 95.f : 135.f) ? Chase : Escape;
        if (w.room==90 || w.room==91 || w.room==105 || (w.room>=107 && w.room<=118)) return Pass;
        if (w.room==98 || w.room==99) return Quiet; // church organ
        // The manor approach crosses town room 123 on a raised lane.
        const bool lane = w.room==123 && w.x>=82 && w.x<97 && w.z>=62 && w.z<91;
        if (lane && w.driving && w.speed > (current==Fields ? 36.f : 68.f)) return Fields;
        const bool town = (w.room>=102 && w.room<=104) || (w.room>=119 && w.room<=172);
        if (town && w.nightRain) return Rain;
        if (w.driving && w.x>=12 && w.x<=36 && w.z>=248) return A37;
        if (w.room==89 || (w.x>=163 && w.x<=200 && w.z>=70 && w.z<=248)) return Coast;
        if (town) return w.driving ? City : Market;
        if (w.driving && w.speed > (current==Fields ? 36.f : 68.f)) return Fields;
        if (w.x>=0 && w.x<76 && w.z>=0 && w.z<70) return Manor;
        return Quiet;
    }
    Cue update(Context w, int tick, unsigned available) {
        auto has = [available](Cue c) { return (available & (1u << c)) != 0; };
        Cue next = choose(w,tick);
        if (next != Quiet && !has(next)) {
            if (danger(next) && has(Escape)) next = Escape;
            else if (!w.cinematic && w.driving && has(City)) next = City;
            else next = Quiet;
        }
        if (next!=pending) { pending=next; since=tick; }
        // Never let a brief stop, a portal or a speed threshold restart the score.
        const int hold = w.cinematic || story(current) || !has(current) ||
            (danger(next) && !danger(current)) ? 0 : danger(next) ? 24 : 60;
        if (tick-since>=hold) current = next;
        return current;
    }
};
} }
