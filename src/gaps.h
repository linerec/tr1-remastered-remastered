// JOY lines. The route notebook and the little crossings between routes.
#pragma once
#include <cstdint>

namespace trmod { namespace city {
struct File;
struct PersonState;
namespace gaps {
void open(const File& file);
void leave();
void page();
void step(const float at[3], float paving, bool standing, bool away, bool quiet, bool korean);
void notice(uint32_t who, float x, float y, float z, PersonState& wants);
} } }
