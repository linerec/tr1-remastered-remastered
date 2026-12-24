// Models of our own in the live level (`set home`), for the control thread. The renderer knows where every part of them is, but only while it
// draws; the lens (film_home.cpp) and the live Lara (film_live.inl) are placed a tick before. So their bones are worked out here once a
// tick, without a card, and told to filmplay::stands as "heli.root", "crane.eye": bones and spots, turned.
#pragma once
#include <string>
#include <vector>

#include "film.h"

namespace trmod { namespace film_rigs {
void tick(const films::Shot& s, const std::vector<films::Cast>& cast, float ms);      // the control thread's, once a tick
bool ride(films::Pose& p);                                                             // p counts from a part of something (p.in): into metres of the film. false: nobody knows that part
void forget();                                                                         // the film is over
// The sum of it: a place o in the axes of q, turned with it.
void carried(const films::Pose& q, films::Pose& o);
} }
