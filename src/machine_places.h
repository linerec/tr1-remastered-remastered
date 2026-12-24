// Where the machines stand: read from the city as it lies in memory (city.trc), so they follow when it is built anew.
#pragma once
#include <vector>
#include "machine_show.h"

namespace trmod { namespace places {
struct Found {
    std::vector<show::Place> box;                          // telephone boxes, sorted: their order gives their numbers
    std::vector<unsigned> row;                             // which things of the file they are (city::hide)
    show::Place shop, room, door;                          // Purbright's window; the lodging; its street door
    bool shop_there = false, room_there = false;
    struct Plate { show::Place at; int street; };
    std::vector<Plate> plate;
};
Found find();                                              // after city::open
} }
