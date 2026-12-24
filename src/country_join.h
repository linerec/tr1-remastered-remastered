// The seam between the country and Kingsmere. On its last blocks the country's ground is laid over once more, in the town's
// own tar and turf and by the town's own light, from nothing up to all of it where the town begins: laras_home/shire/join.py
// makes the sheet (JOIN in GYM.LND), this file draws it. Render thread.
#pragma once
#include "city_gl.h"

namespace trmod { namespace country {
void join_draw(const city::View& v, city::Loader gl);     // after city::draw
void join_close();
int join_ahead(city::Loader gl);                          // as city::ahead
} }  // namespace trmod::country
