// Whether Lara is drawn while something in a room has her eyes: a film, a roll in its bag, the keys of a piano. Her body stays where she
// stood when she took it up, as often as not between her own eyes and what they look at. By itself, for test/rooms_eye_test.cpp.
//
// She must never stay unseen. So it takes three voices at once, each heard anew all the time: the thing says that its view is her own
// (control thread, every step); nothing has happened to her; and the camera has just been put at those eyes. Another camera, a scene, a
// loaded game, another level, a city that closes: whichever falls silent, she is there again.
#pragma once
#include <atomic>

namespace trmod { namespace city { namespace unseen {
constexpr unsigned kCamera = 12;                    // steps for which the camera's word is good: a slow PC draws a picture in five or six
constexpr unsigned kHurt = 90;                      // steps for which one sees her after a blow
constexpr long long kStep = 1000;                   // ms without a step: nobody plays this any more
class Unseen {
    std::atomic<bool> own_{false};
    std::atomic<unsigned> steps_{1000}, began_{0}, eyes_{0}, struck_{0};      // struck_, eyes_: the step in which it was last so
    std::atomic<long long> ms_{0};
    int health_ = -1;
public:
    // Control thread, once a step, after the thing has had its turn. own: it shows what she sees herself. well: alive, on her feet, no
    // scene. before, after: her health when the step began and now; what she loses in between she gives of her own free will.
    void step(bool own, bool well, int before, int after, long long ms) {
        const unsigned n = steps_.load() + 1;
        if (health_ >= 0 && before < health_) struck_ = n;
        health_ = after;
        if (own && well && !own_) began_ = n;
        own_ = own && well;
        ms_ = ms;
        steps_ = n;
    }
    // Whoever puts the camera somewhere: at those eyes, or not.
    void camera(bool there) { eyes_ = there ? steps_.load() : 0u; }
    bool now(long long ms) const {
        const unsigned n = steps_.load();
        if (!own_ || ms - ms_.load() > kStep || n - struck_.load() < kHurt) return false;
        return n - eyes_.load() <= kCamera || n - began_.load() <= kCamera;        // the first picture is drawn before the camera has moved
    }
    void clear() { own_ = false; eyes_ = 0; began_ = 0; health_ = -1; }
};
} } }
