// The country beyond the last field. The town and the Home share the same surface.
#pragma once
#include "city_gl.h"
#include "country_year.h"

namespace trmod { namespace city { namespace downs {
bool ready();
void alone(const View& v);
void bounds(std::vector<int>& xs, std::vector<int>& zs);
void meet(int x, int z, float& y);
}}}
