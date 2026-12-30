#pragma once
#include "strip.h"

namespace trmod { namespace strip {
enum Shape { Turf, SeaBed, BladesOfGrass, Shed, Lid, Case, Lens, Barrow, Crank, Halo, Body, Door, Ladder, Blades, Disc, Track, Ticket, Wake, Shapes };
void aircraft(kit::Mesh& out,Shape part);
void make(kit::Mesh& out,Shape part,const country::Field& field);
} }
