// JOY tide. The town writes the water once, just after publishing its clock.
#pragma once
#include "tide.h"

namespace trmod::tide {
inline std::atomic<bool> enabled{true};
constexpr float byTable=100.f;
inline std::atomic<float> manual{byTable};

inline void tick(int day,float hour) {
    const float pick=manual.load();
    current.store(!enabled ? 0.f : pick==byTable ? level(day,hour) : pick,std::memory_order_relaxed);
}
// How high the sand is still dark from the last high water: it falls behind the ebb, for it dries from above.
inline float damp(int day,float hour) {
    float top=now();
    if (enabled && manual.load()==byTable) for (int k=1;k<=20;++k) top=(std::max)(top,level(day,hour-.25*k)-.0425f*k);
    return top;
}
inline int choice() {
    const float h=manual.load();
    return h==byTable ? 0 : h>kMean ? 1 : 2;
}
inline float sea(float x,float z) { return water(x/1024,z/1024); } // city units
inline float line(float x,float z) { return 2560-water(x/1024+180,z/1024-488); } // level units
inline int surface(float x,float z) { return int(std::lround(2560-sea(x,z))); }
// Chest-deep she wades; her boots clear the bed when she treads the water there.
constexpr float wade=564.2f;
// What the water leaves of her pace: nothing to a boot's depth, not two fifths chest-deep.
inline float slow(float depth) { return 1-.62f*std::clamp((depth-108)/(wade-108),0.f,1.f); }
// Resolve an old surface save against the sand and water at load time.
// Feet stand on a bar, hips float one unit below deep water.
inline int restored(float x,float z,float bed,int savedY,int status) {
    const int bottom=int(std::lround(2560-bed)), top=surface(x,z);
    if (sea(x,z)-bed<=wade) return bottom;
    // An old dive stays a dive while there is still room below the surface.
    if (status==1 && savedY>top) return (std::min)(savedY,bottom-131);
    return top+1;
}
}
