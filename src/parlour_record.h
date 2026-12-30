// One turn of the record from the prompter's box. The sound bank may
// arrive before or after the room, and only its length crosses threads.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace trmod { namespace parlour {
inline std::atomic<int> duration{0};
template<class Bank> void measure(const Bank* bank) {
    int ticks=0;
    const int id=bank ? bank->find("bassi_voice") : -1;
    if (id>=0) {
        const auto& group=bank->groups()[size_t(id)];
        if (group.count) {
            const auto& clip=bank->clip(int(group.first));
            if (clip.rate) ticks=int(std::ceil(30.*clip.frames/clip.rate));
        }
    }
    duration=ticks;
}
struct Disc {
    int tick=0, length=0;
    bool spinning() const { return tick<length; }
    float across() const { return spinning()?float(tick)/length:0; }
    float phase() const { return std::fmod(tick*(78.f/(60*30)),1.f); }
};
struct Record {
    Disc disc;
    bool pending=false, test=false;
    std::vector<uint32_t> crowd;
    bool hears(uint32_t id) const {
        return !crowd.empty() && std::find(crowd.begin(),crowd.end(),id)!=crowd.end();
    }
    static bool street(float x,float y,float z) {
        // In front of the open door, not on a floor above or on the pier.
        return std::fabs(y)<1.6f && z>1.3f && z<38.f && std::fabs(x)<11 && std::hypot(x,z+7.8f)<45;
    }
    template<class Start> void step(bool nearDoor,Start start) {
        if (disc.spinning()) {
            if (++disc.tick>=disc.length) crowd.clear();
            return;
        }
        if (!pending || !nearDoor) return;
        const int ticks=duration.load();
        if (ticks>0) {
            if (!start()) return;
            disc={0,ticks};
        } else if (test) {
            // Only a silent rehearsal on a tree without the Venice bank.
            disc={0,74*30};
        } else return;
        pending=test=false;
    }
};
inline Record record;
inline void play() {
    if (!record.disc.spinning()) record.pending=true;
}
} }
