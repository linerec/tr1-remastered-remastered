// The models of the year's things (year_things.cpp puts them out). Units and axes as machine_kit.h: 434 to a metre, x to
// the right along the front, y up, z towards whoever looks. Those marked "unit" are one unit long and are stretched.
#pragma once
#include "machine_kit.h"

namespace trmod { namespace yearmodel {
enum Id : int {
    SHEET,        // unit: a paper, x and y -.5 .. .5, looks to +z
    TWO,          // unit: a board with a picture on both sides, thin
    BOX,          // unit: a block round its middle
    BALL,         // unit radius
    ROD,          // unit: along +x from 0 to 1, radius 1 in y and z
    CLOTH_,       // unit: a hanging cloth, its upper edge at y 0, down to -1; x -.5 .. .5
    FLAG_,        // unit: x 0 .. 1 from the pole, y 0 down to -1
    PENNANT,      // unit: a triangle that hangs
    BULB,         // a coloured lamp, its cap up
    DECAL,        // unit: on the ground, y 0, x to the right, its top to the north (-z)
    SOFT,         // unit: the soft dark under a thing
    A_BOARD,      // a folding board on the pavement: 1.0 m, pictures on both sides
    STAKE,        // a placard on a stick, 1.7 m
    CONE,
    BARRIER,      // steel, 2.3 m
    TRESTLE,      // a table 1.8 m, with a cloth of the tint
    CHAIR,
    DECKCHAIR,
    WINDBREAK,
    BATH,
    DUCK,
    LEAVES,       // a heap raked together
    WREATH,       // of poppies
    BUCKET,       // of flowers, their heads in the tint
    BUNCH,        // a bunch in paper
    FIR,          // a big Christmas tree, 9 m
    FIR_OUT,      // a small one, 1.6 m
    STAR,         // 1.7 m, for a lamp post
    BELL,
    LANTERN,      // of paper on a stick, carried
    GUY,          // sacking, a mask, in a wheelbarrow
    PYRE,         // pallets, boughs, 5 m
    FLAME,        // unit: crossed cards, 1 high
    SMOKE,        // unit
    TELESCOPE,    // on three legs, looks up along +z
    BINOCULAR,    // the seaside kind, for a coin
    BOOTH,        // a fairground stall of striped canvas, 3 m
    RIDE_POST,    // the chair-o-plane: what stands
    RIDE_TOP,     // what turns
    RIDE_SEAT,
    MAYPOLE,
    SHEAF,
    CASTLE,       // of sand
    TAG,          // a luggage tag on its string
    LADDER,       // a pair of steps
    CLOCK_FACE,   // a shop's clock on a bracket: the faces take the picture
    HAND,         // unit: a hand of it, y 0 .. 1
    BALLOT,       // a black tin box
    PUMPKIN,
    DIYA,         // a clay lamp
    WREATH_DOOR,
    SLEDGE,
    SACKS,        // of post
    TOLLHOUSE,    // the museum on the old bridge, from outside
    TOLLROOM,     // and within
    TOLLWALLS,
    CASE_,        // its glass case
    CASE_GLASS,
    FIGUREHEAD,
    STOVE,
    SAIL,         // unit: a triangle of cloth, the foot along x
    KITE,
    HANDBELL,     // of a school, brass, its mouth down on 0
    EYEPIECE,     // all black but a round hole of radius 1, across the look
    SHIRT, DENIM, LINEN, STOCKINGS, MUFFLER, COLLAR_, COCK_,
    PARCEL_, LETTER_, APPLE_, CHINA_, DART_,
    FRAME_, COVER_, POOL_, BASKET_, BASKET_FAR, HALL_, HALL_B, HALL_C, DRAPE_,
    kModels
};
kit::Mesh make(Id id);
constexpr float kTollIn = 1130 * .924f;                    // from the middle of the room to its walls
} }
