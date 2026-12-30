// Single objects in the street. City units, y up. See fit_loose.py.
#pragma once
#include "city_gl.h"

namespace trmod { namespace loose {
// Control thread. Legs off while riding or staged. Set out follows the shop clock.
void step(const float feet[3], float yaw, bool legs, bool riding);
bool set_out(int thing, bool out);
void shut();
int trace(const float from[3], const float way[3], float& distance);
void shot(int id, const float way[3], float power);
bool hook(float x, float y, float z, float u, float v, float w);
// Render thread, after nods_draw.
inline bool (*spill)(int mesh, const float* p, const float* v, float radius) = nullptr;
void draw(const city::View& v, std::vector<city::Moving>& list, float share);
} }
