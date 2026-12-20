#ifndef TRMOD_CROWD_RESPONSE_H
#define TRMOD_CROWD_RESPONSE_H

#include <cstdint>

namespace trmod {
namespace crowd {

enum Incident { NearMiss, Collision, Takeover, Scuffle, Noise };
enum Response { Ignore, Glance, Startle, Scatter, Object, CheckOn };

struct Profile { int courage, aggression, warmth; };

inline bool driverFlees(Profile p) {
    return p.courage<25 || (p.courage<48 && p.aggression<60);
}

namespace detail {

inline std::uint32_t mix(std::uint32_t v) {
    v ^= v >> 16;
    v *= 0x7feb352du;
    v ^= v >> 15;
    v *= 0x846ca68bu;
    v ^= v >> 16;
    return v;
}

// Distances are in eighths of a block. Loud noises carry farther.
inline float maxRadius(Incident kind) {
    switch (kind) {
        case Noise:     return 49.f;
        case NearMiss:  return 22.0f;
        case Scuffle:   return 24.0f;
        case Takeover:  return 26.0f;
        case Collision: return 32.0f;
    }
    return 0.0f;
}

inline int rank(Response r) {
    switch (r) {
        case Ignore:  return 0;
        case Glance:  return 1;
        case Startle: return 2;
        case Object:  return 3;
        case CheckOn: return 4;
        case Scatter: return 5;
    }
    return 0;
}

inline Response classify(Incident kind, Profile who, float distance, bool driver) {
    if (driver) {
        if (kind == Takeover) return driverFlees(who) ? Scatter : Object;
        if (kind == Collision || kind == NearMiss) return who.courage >= 45 ? Object : Startle;
        if (kind == Scuffle) return who.courage >= 55 ? Object : Scatter;
        return Glance;
    }
    switch (kind) {
        case Noise:
            return Scatter;
        case NearMiss:
            return distance < 7.0f ? (who.courage < 45 ? Scatter : Startle) : Glance;
        case Takeover:
            if (who.courage >= 70 && who.aggression >= 55 && distance < 14.0f) return Object;
            return who.courage < 40 ? Scatter : Glance;
        case Scuffle:
            if (who.courage < 45) return Scatter;
            return (who.aggression >= 60 && who.courage >= 65) ? Object : Startle;
        case Collision:
            if (who.warmth >= 60 && who.courage >= 35) return CheckOn;
            return (who.courage < 40 && distance < 16.0f) ? Scatter : Startle;
    }
    return Ignore;
}

inline int baseDuration(Response r) {
    switch (r) {
        case Glance:  return 55;
        case Startle: return 70;
        case Object:  return 105;
        case CheckOn: return 120;
        case Scatter: return 110;
        case Ignore:  return 0;
    }
    return 0;
}

} // namespace detail

inline Profile profile(int item) {
    std::uint32_t h = detail::mix(static_cast<std::uint32_t>(item) ^ 0x9e3779b9u);
    return Profile{
        static_cast<int>(h % 101u),
        static_cast<int>((h >> 8) % 101u),
        static_cast<int>((h >> 16) % 101u)
    };
}

struct Reaction {
    Response response = Ignore;
    int delay = 0, remaining = 0, span = 0;
    float x = 0.0f, z = 0.0f;
    int cooldown = 0, peakRank = 0;

    bool see(Incident kind, Profile who, int item, float distance, float originX, float originZ, bool driver) {
        if (distance < 0.0f || distance > detail::maxRadius(kind)) return false;
        Response next = detail::classify(kind, who, distance, driver);
        int nextRank = detail::rank(next);
        if (nextRank == 0) return false;
        if ((delay > 0 || remaining > 0 || cooldown > 0) && nextRank <= peakRank) return false;

        std::uint32_t j = detail::mix(static_cast<std::uint32_t>(item) ^ (static_cast<std::uint32_t>(kind) * 2654435761u));
        int d = static_cast<int>(distance * 0.35f) + (100 - who.courage) / 25 + static_cast<int>(j % 6u);
        if (driver) d /= 2;

        response = next;
        delay = d;
        span = remaining = detail::baseDuration(next) + static_cast<int>((j >> 8) % 31u);
        cooldown = 45 + static_cast<int>((j >> 16) % 31u);
        peakRank = nextRank;
        x = originX;
        z = originZ;
        return true;
    }

    void tick() {
        if (delay > 0) { --delay; return; }
        if (remaining > 0) {
            if (--remaining == 0) response = Ignore;
            return;
        }
        if (cooldown > 0 && --cooldown == 0) peakRank = 0;
    }
};

} // namespace crowd
} // namespace trmod

#endif
