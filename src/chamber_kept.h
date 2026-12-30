#pragma once
#include "chamber_sim.h"
#include "kept_file.h"
#include <cstring>

namespace trmod::chamber {
// A finished rescue waits here until the quest has it. A drill and its
// entry in the wall book change in the same write.
struct Book {
    uint32_t magic=0x45574f4c, version=1;
    Run run;
    int best=0, last=0, drills=0, evening=-1, story=0;
    uint32_t check=0;
    uint32_t sum() const {
        const auto* p=reinterpret_cast<const unsigned char*>(this);
        uint32_t h=2166136261u;
        for (size_t i=0;i<sizeof(Book)-4;++i) h=(h^p[i])*16777619u;
        return h;
    }
    void finish() {
        if (run.phase!=Out || !run.dummy) return;
        last=run.ticks;
        if (!best || last<best) best=last;
        if (drills<99999) ++drills;
        run=Run{};
        run.dummy=1;
    }
    static kept::Looks inspect(const std::vector<uint8_t>& data) {
        if (data.size()>sizeof(Book)) return kept::Later;
        if (data.size()!=sizeof(Book)) return kept::Broken;
        Book b;
        std::memcpy(&b,data.data(),sizeof b);
        if (b.version>1) return kept::Later;
        return b.version==1 && b.magic==0x45574f4c && b.check==b.sum() && b.run.valid() &&
               b.best>=0 && b.last>=b.best && b.last<=90000000 && unsigned(b.drills)<=99999 &&
               b.evening>=-1 && b.evening<=366 && unsigned(b.story)<4 ? kept::Whole : kept::Broken;
    }
};
static_assert(sizeof(Book)==sizeof(Run)+32);
}
