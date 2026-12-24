// Lara's own hand, read at run time from the player's game (ITEM\HAND_*.TRM), never shipped: laid into the kit's axes,
// its fingers bent for what it does, an arm added where the game's piece ends.
#pragma once
#include <string>
#include "machine_kit.h"

namespace trmod { namespace hand {
enum Pose : int { REST, POINT, GRIP, FLAT, PINCH, kPoses };
struct Shape {
    kit::Mesh skin, glove;    // the right hand, palm down, fingers along -z, thumb to the left
    kit::V3 tip, grip;                                     // the index finger's end; the middle of what it could hold
    kit::V3 wrist;                                         // where the game's piece ends: the arm goes on from there
    float wide = 0, thick = 0, u = 0, v = 0;               // its half axes there; the colour of the skin beside it
    int skin_picture = 0, glove_picture = 0;               // numbers of the game's pictures (TEX\n.DDS), 0 none
    bool ok = false;
};
Shape load(const wchar_t* game_dir, bool gloves, Pose pose);
kit::Mesh arm(const Shape& s, const kit::Mat& hand, kit::V3 elbow,
    bool gloves);    // from a hand that lies so, in the same axes as the elbow
kit::Mesh mirrored(const kit::Mesh& m);                    // the left one
} }
