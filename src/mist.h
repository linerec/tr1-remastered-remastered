// The upper face of the fog. Before the town is drawn, divide its optical
// depth between the street and the open air. After the finish, lay on the latter.
#pragma once
#include "airborne.h"
#include <cstdint>

namespace trmod { namespace mist {
extern bool on;
void force(float thick, float top, float creep);         // negative thick releases the test
void prepare(uint64_t frame, airborne::Loader load, const wchar_t* root, float eye,
             float& thick, float& top, float& creep, float low, float fret);
bool wanted(uint64_t frame);
void paint(const airborne::View& v);
void close();
}}
