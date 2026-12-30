#pragma once
#include "trek.h"
#include "home_objectives.h"
#include <cwchar>

namespace trmod::trek {
enum Access { Ready, Missing, Different, Off, Standalone, Locked, Busy };
Access wall_access(bool unlocked, bool check);
Access access(int row, bool check);              // of any region of another game, by a way that comes home again
const wchar_t* offer(Access access, bool ko, bool waiting);
inline bool waiting() { return current().trips[regions::find("wall")].waiting(); }

// The same marker as the tower survey. The nested visit returns to the exact point it left.
inline void pins(objectives::Page& page) {
    for (const auto& t : current().trips) {
        if (!t.waiting() || t.door.room < 0 || page.count >= objectives::capacity) continue;
        const auto& r = regions::k_regions[t.region];
        auto& pin = page.pins[page.count++];
        pin.goal = objectives::Goal::Errand;
        pin.x = t.door.x;
        pin.y = t.door.y - 540;
        pin.z = t.door.z;
        if (r.first == r.last)
            swprintf_s(pin.name, page.ko ? L"%ls \ud0d0\ud5d8 \uacc4\uc18d" : L"Resume %ls", page.ko ? r.ko : r.en);
        else
            swprintf_s(pin.name, page.ko ? L"%ls \ud0d0\ud5d8 \uacc4\uc18d (%d/%d)" : L"Resume %ls (%d/%d)",
                       page.ko ? r.ko : r.en, t.index() + 1, regions::levels_of(t.region));
    }
}
}
