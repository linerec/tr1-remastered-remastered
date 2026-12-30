// JOY tide. A single compositor for the board, both editions of the
// paper, the harbour booklet and the boatmen. All times are local.
#pragma once
#include "tide.h"
#include <cstdint>

namespace trmod::tide {
inline int minute(double h) { return int(std::lround(h*60)); }
struct Reading { int minute; float metres; bool high; };
struct Page {
    Reading row[5]{};
    int count;
    explicit Page(int day) {
        Turn t[5];
        count=turns(day,t);
        for (int i=0;i<count;++i) row[i]={minute(t[i].hour),printed(t[i].level),t[i].high};
    }
};
inline Reading next(int day,float hour,bool low=false) {
    const int at=int(hour*60);
    for (int d=0;d<2;++d) {
        const Page p((day+d)%365);
        for (int i=0;i<p.count;++i) {
            auto q=p.row[i];
            q.minute+=1440*d;
            if (q.minute>=at && (!low || !q.high)) return q;
        }
    }
    return {};
}
// The painter is registered with the other books. The wheel also runs
// in builds with no town and no printing press.
using Paint=void (*)(uint32_t*,int,int,int);
inline Paint paintBook=nullptr;
}
