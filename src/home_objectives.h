// The Home journal is a view of existing quest facts. It never awards an item,
// sets a flag or changes a save. Only the simulation touches the script/items.
#pragma once
#include <cstdint>
#include <mutex>

namespace trmod { namespace objectives {
enum class Goal {
    Phone, StudyExit, Town, Inn, Callum, Geoffrey, Key, Outfit, Guns, Gate, Cave, Wall,
    Neighbour, Auditions, Report, Site, Errand
};
inline bool side(Goal g) { return g >= Goal::Neighbour; }
constexpr const char* cast[] = {"businesswoman", "monk", "mayor", "loafer", "exterminator",
                               "butler", "hunter", "masked", "pilgrim"};
constexpr int castCount = int(sizeof(cast)/sizeof(*cast));
constexpr int capacity = 2 + castCount + 3 + 4;

// Each entry represents one destination. The journal groups the interviews
// into a single row, but each of the remaining actors can be located.
struct Pin {
    Goal goal = Goal::Phone;
    int x = 0, y = 0, z = 0;         // world point just above the object / head
    wchar_t name[40] = {};
    bool visible = false;             // nearby, available and outside dialogue
};
struct Page {
    Pin pins[capacity] = {};
    int count = 0, interviews = 0, visits = 0, errands = 0;
    bool ko = false, needsGuns = false;
    uint32_t revision = 0;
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
// the origin. Leave the equipment tasks independent of the order of pickup.
template<class World, class Place>
void collect(Page& page, const World& w, bool key, bool guns, Place place) {
    if (!w.flag("campaign")) return;
    const bool open = w.flag("gate_open");
    const bool wall = w.flag("tr1_complete");
    if (wall) place(Goal::Wall, "china");
    else if (open) place(Goal::Cave, "peru_door");
    else if (!w.flag("called")) place(Goal::Phone, "desk");
    else if (!w.flag("town_clothes")) place(Goal::Town, "wardrobe");
    else if (!w.flag("briefed")) place(Goal::Inn, "inn");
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
    if (page.visits < 4 && !page.needsGuns) place(Goal::Neighbour, "villager");
    for (auto id : cast) {
        if (w.seen(id)) ++page.interviews;
        else place(Goal::Auditions, id);
    }
    // Winston's optional conversation must not obscure his main objective.
    if (open && w.flag("casting") && !w.seen("winston_casting")) place(Goal::Report, "winston");
    if (open && !wall && !w.seen("foreman")) place(Goal::Site, "foreman");
}
} }
