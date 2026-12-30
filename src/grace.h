#pragma once
#include <cstdint>
// GRACE.md: the way she lands, leaps, rolls, swims and stands, drawn over the games' own animations in every level of all three.
namespace trmod { namespace grace {
void tick();                            // after everybody else has had the chance to ask for a pose of her
bool stands();                          // the easy stand is drawn just now (pause.cpp keeps its boots)
float ease();                           // how far that stand is, 0..1
void finish(uint8_t* item);              // the last word on her legs, of whatever is about to be drawn
void note(const char* where);           // [lara] grace_log=1: what is drawn, and how it measures
} }
