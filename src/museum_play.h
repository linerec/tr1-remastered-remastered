// The gallery's life: museum.cpp (the game's thread) and museum_pass.inl (the drawing one).
#pragma once
#include "museum.h"
#include <string>
namespace trmod { namespace stages { int clear_gallery(); }              // stage_view.cpp
namespace museum {
void chapter(bool home);                                 // a level has begun; after dressing::loadScenery
void before();                                           // each tick, before the engine reads her keys
void tick(uint8_t* lara);                                // each tick, after the talks
void test(const std::string& what);
float clock();                                           // seconds, the same for both threads; never 0
Ear ear();                                               // drawing thread: what a thing wishes to be heard
unsigned life();                                         // counts up with every loading of the Home
void cleared(unsigned life);                             // drawing thread: the old tables of that loading are gone from the picture
}  }  // namespace trmod::museum
