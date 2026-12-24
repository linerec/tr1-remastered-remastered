// The Home journal is a view of existing quest facts. It never awards an item,
// sets a flag or changes a save. Only the simulation touches the script/items.
#pragma once
#include <cstdint>
#include <mutex>

namespace trmod { namespace objectives {
enum class Goal {
    Phone, StudyExit, Town, Inn, Callum, Geoffrey, Key, Outfit, Guns, Gate, Cave, Wall,
    Car, Neighbour, Auditions, Report, Site, Errand
};
inline bool side(Goal g) { return g >= Goal::Neighbour; }
constexpr const char* cast[] = {"businesswoman", "monk", "mayor", "loafer", "exterminator",
                               "butler", "hunter", "masked", "pilgrim"};
constexpr int castCount = int(sizeof(cast)/sizeof(*cast));
constexpr int capacity = 3 + castCount + 3 + 18;

// Each entry represents one destination. The journal groups the interviews
// into a single row, but each of the remaining actors can be located.
struct Pin {
    Goal goal = Goal::Phone;
    int x = 0, y = 0, z = 0;         // world point just above the object / head
    wchar_t name[40] = {};
    bool visible = false;             // nearby, available and outside dialogue
    bool later = false;               // somebody will be there, on the day the name gives
};
struct Page {
    Pin pins[capacity] = {};
    int count = 0, interviews = 0, visits = 0, errands = 0;
    bool ko = false, needsGuns = false;
    uint32_t revision = 0;
    int favours = 4;                  // errands there are at all; errands: how many of them are done
    int absent = 0;                   // of those the journal still counts on: not in town now, so without a pin
    int comings = 0;                  // the first of them to come: who, and when
    wchar_t coming[3][64] = {};
};
struct Channel {
    std::mutex lock;
    Page page;
    void publish(Page p) {
        std::lock_guard<std::mutex> guard(lock);
        p.revision = page.revision + 1;
        page = p;
    }
    Page read() {
        std::lock_guard<std::mutex> guard(lock);
        return page;
    }
};
inline Channel& channel() { static Channel instance; return instance; }

// Location binding is injected, so missing residents cannot produce a pin at
// the origin. Who comes to town on certain days only (away) has none until
// he is there, but still counts. Leave the equipment tasks independent of the order of pickup.
// (far away and on foot: publish_objectives puts Goal::Car beside it, whichever car of hers is nearest)
struct Nobody_later { void operator()(Goal, const char*) const {} };
template<class World, class Place, class Away, class Later = Nobody_later>
void collect(Page& page, const World& w, bool key, bool guns, Place place, Away away, Later later = Later()) {
    if (!w.flag("campaign")) return;
    const bool open = w.flag("gate_open");
    const bool wall = w.flag("tr1_complete");
    if (wall) place(Goal::Wall, "china");
    else if (open) place(Goal::Cave, "peru_door");
    else if (!w.flag("called")) place(Goal::Phone, "desk");
    else if (!w.flag("town_clothes")) place(Goal::Town, "wardrobe");
    else if (!w.flag("briefed")) place(Goal::Inn, "kettle_door");
    else if (!w.flag("hired")) {
        place(Goal::Callum, "punk");
        place(Goal::Geoffrey, "porter");
    } else {
        const bool dressed = w.flag("dressed");
        if (!dressed) {
            if (key) place(Goal::Outfit, "wardrobe");
            else place(Goal::Key, "poolkey");
        }
        if (!guns) place(Goal::Guns, "pistols");
        if (dressed && guns) place(Goal::Gate, "winston");
    }

    if (!w.flag("door_open")) return;
    for (auto id : {"villager_1","villager_2","villager_3","villager_4"})
        if (w.seen(id)) ++page.visits;
    page.needsGuns = page.visits == 3 && !guns;
    auto visit = [&](Goal goal, const char* id) { if (away(id)) { ++page.absent; later(goal, id); } else place(goal, id); };
    if (page.visits < 4 && !page.needsGuns) visit(Goal::Neighbour, "villager");
    for (auto id : cast) {
        if (w.seen(id)) ++page.interviews;
        else visit(Goal::Auditions, id);
    }
    // Winston's optional conversation must not obscure his main objective.
    if (open && w.flag("casting") && !w.seen("winston_casting")) place(Goal::Report, "winston");
    // Behind the tunnel the way goes down only: not before she has stood at the cave, or she could not get to it any more.
    if (open && !wall && w.seen("flight") && !w.seen("foreman")) place(Goal::Site, "foreman");
}
} }
