#pragma once
#include <cstdint>

// src/stage.h                                   control thread, once per tick where nothing else is said
namespace trmod::city::stage {
enum Thing : uint8_t { Fuse, KioskKey, Crank, Accu, Sluice, BoxKey, Seal1, Seal2, Seal3, Seal4, ValveKey, ShelterKey, Token1, Token2, Token3, Token4, Token5, Leaf1, Leaf2, Leaf3, Leaf4, Leaf5, Lamp, Ticket, kThings };
bool have(Thing); bool flag(const char*); int section();      // 1..5, 6 the middle, 7 the finale, 8 done, 0 not begun
void hurt(int points, const char* by, float x, float y, float z);   // city units; her health through the engine's own field; at none: dark, last checkpoint
void shot(int hits);                                       // for the closing table
bool open();                                               // she is in the stage and it is running
}
