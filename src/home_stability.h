#pragma once
#include <atomic>
#include <cmath>

namespace trmod { namespace stable {

// Do not write AlterFOV's game-owned value. A separate render scale keeps
// intermediate frames and the simulation on the same baseline.
inline std::atomic<float>& drive_scale() {
    static std::atomic<float> f{1.f};
    return f;
}

struct Lens {
    float degrees = 0;
    int tick = -1;
    bool zero = false;
    float sample(int now, float delta, bool chase) {
        if (!chase) { degrees = 0; tick = -1; zero = false; return 1.f; }
        if (tick != now) {
            // At 30 Hz, limit a boost or a missed update to 0.12 deg/tick.
            const float goal = std::fmin(2.5f, std::fmax(0.f, delta * .25f));
            // Ease back more slowly so lifting briefly between turns or
            // losing a single HD sample does not pump the lens.
            if (goal > 0.f || zero) {
                const float ease = goal > degrees ? .15f : .075f;
                degrees += std::fmax(-.09f, std::fmin(.12f, (goal - degrees) * ease));
            }
            zero = goal <= 0.f;
            tick = now;
        }
        if (degrees < .0001f) return 1.f;
        constexpr float base = .6293f; // TR1's standard vertical half angle tangent
        return base / std::tan(std::atan(base) + degrees * .00872664626f);
    }
};

// Measure distance along the line of sight from the moving car, not from the
// previous world position. Never retreat past the engine's collision result.
struct Arm {
    bool valid = false;
    int clear = 0;
    double length = 0, x = 0, y = 0, z = 0, ux = 0, uz = 0;
    double sample(double ax, double ay, double az, double dx, double dy, double dz) {
        const double d = std::sqrt(dx*dx+dy*dy+dz*dz);
        if (d < 400) { valid = false; return 1; }
        const bool follow = valid && std::fabs(ax-x)<650 && std::fabs(az-z)<650 &&
            std::fabs(ay-y)<200 && (ux*dx+uz*dz)>.75*d;
        x=ax; y=ay; z=az; ux=dx/d; uz=dz/d;
        valid = true;
        // Collision shortens immediately. Ease back out instead of bouncing
        // between the short and long clearances on alternating ticks.
        if (!follow || d<=length) { length=d; clear=0; }
        else if (d<=length+2) clear=0;
        else if (clear<2) ++clear;
        // An absolute car-sized step is too large close to a bicycle.
        else length+=std::fmin(std::fmin(44.,length*.014),(d-length)*.14);
        return length/d;
    }
};

// A room transition can skip the sky draw. Reuse only its sky texture,
// never the previous image of the world. Reject cuts and fast turns.
inline bool recent_sky(unsigned long long age, const float* view, const float* previous) {
    if (age==0) return true;
    if (age>2) return false;
    for (int i=0;i<12;++i) {
        const float limit = i%4==3 ? 720.f : .045f;
        if (!(std::fabs(view[i]-previous[i])<=limit)) return false;
    }
    return true;
}

// An option bit is not proof that a render path stopped drawing. Publish
// actual, completed Home room passes. The next frame may use the preceding
// submission until it has drawn its own rooms. Never feed a prediction back
// as evidence: the first frame without HD geometry clears corroboration.
struct HomeHD {
    std::atomic<bool> submitted{false};
    std::atomic<int> before{-1}, after{-1}, simulation{-1};
    void finish(bool level, bool rooms) {
        submitted.store(level && rooms, std::memory_order_relaxed);
    }
    bool resolve(bool level, bool flag) const {
        return flag || (level && submitted.load(std::memory_order_relaxed));
    }
};
inline HomeHD& home_hd() { static HomeHD h; return h; }

// One observation per render. A room seam can lose HD readiness for a
// few frames. Measure the gap in seconds, not frames: otherwise a faster
// display makes the same transient turn the whole weather layer off.
struct World {
    bool active = false;
    double missing = -1;
    bool sample(bool level, bool hd, double now) {
        if (!level || hd) {
            active = level && hd;
            missing = -1;
        } else if (active) {
            if (missing < 0 || now < missing) missing = now;
            if (now - missing >= .25) active = false;
        }
        return active;
    }
};

// "At once" also clears the snow lattice and wet road in one tick. Commit
// only a sustained selection, before changing any of those resources.
// First load, normal fades and changes back to the current mode need no wait.
struct WeatherChoice {
    int current = -1, pending = -1;
    double since = 0;
    int sample(int requested, bool instant, double now) {
        if (!instant || current < 0 || current == requested) {
            current = requested;
            pending = -1;
        } else if (pending != requested || now < since) {
            pending = requested;
            since = now;
        } else if (now - since >= .16) {
            current = pending;
            pending = -1;
        }
        return current;
    }
};

// A single ambiguous cell at a room seam should not change the sky. Wait
// for a persistent change before fading through a doorway. A cut is instant.
struct Shelter {
    bool valid = false, inside = false;
    double pending = 0;
    float amount = 0;
    float sample(int observation, double dt, bool cut) {
        if (observation<0) { pending=0; return amount; }
        if (!valid || cut) {
            valid = true;
            inside = observation!=0;
            amount = inside ? 1.f : 0.f;
            pending = 0;
            return amount;
        }
        dt = std::fmin(.05, std::fmax(0.,dt));
        if ((observation!=0)==inside) pending=0;
        else if ((pending+=dt)>=.08) { inside=!inside; pending=0; }
        const float step = float(dt*2.5);
        amount = inside ? std::fmin(1.f,amount+step) : std::fmax(0.f,amount-step);
        return amount;
    }
};

} }
