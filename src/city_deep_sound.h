// One ear, one control step. Axes and metres as in Travel. No mixer or game state here.
#pragma once
#include "city_deep.h"

namespace trmod { namespace city { namespace deep {
struct Folk;
struct Bed {
    const char* name = nullptr;
    unsigned key = 0;
    float gain = 0, pitch = 1, cut = 8000, side = 0, send = 0;
};
struct Strike {
    const char* name = nullptr;
    Spot at;
    float gain = 0, pitch = 1, wait = 0;
};
struct Sound {
    static constexpr int capacity = 21;
    Bed loops[capacity];
    Strike starts[16];
    int count = 0, hits = 0;
    float vault = 0, inside = 0;
    void step(const Travel& t, float people, Spot ear, float yaw, float dt, const Folk* folk = nullptr);
    void bore(const Travel& t, int number, Spot ear, float yaw, float dt, bool hit);        // out on the line, in the metres of the stretch
    void cue(const char* name, Spot p, float gain, float pitch = 1);
    void hold_notice(float seconds) { if (notice < seconds) notice = seconds; }
private:
    Bed playing[capacity];
    float previous = -1, since = -1, quiet = 0, notice = 0, song = 0, strap = 11;
    float rolling = 0;
    const char* recent = nullptr;
    int last = -1, piece = 0, place = -1;
    unsigned seed = 1997;
    int rotation[2] = {};
    int warned[kLines]={}, flashed[kLines]={};
    unsigned sounded[kLines]={};
    bool struck=false;
    float random();
    void incident(const char* name, Spot p, float level);
    void axles(Spot centre, Spot ear, float travel, float gain, float dt, bool aboard);
    void flow(const Bed* want, bool quick, float dt);
    void midnight(const Travel& t, float left);
    void timetable(const Travel& t, Spot ear, bool high, float dt);
};
} } }
