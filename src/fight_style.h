#pragma once
#include "spar.h"

namespace trmod { namespace spar {

constexpr int firstStyle=1421;
constexpr Move styledMoves[]={Left,Body,Right,Kick,Kick};
inline bool styled(int anim){return anim>=firstStyle && anim<firstStyle+5;}

inline Style variation(Move move,Rhythm rhythm,int hits,bool counter) {
    if (move==Left && hits>=3) return Hook;
    if (move==Right && rhythm==Even) return Backfist;
    if (move==Body && (counter || rhythm==Quick)) return Uppercut;
    if (move==Kick) return rhythm==Quick?RoundKick:SideKick;
    return Original;
}

} } // namespace trmod::spar
