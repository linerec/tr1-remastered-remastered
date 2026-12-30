// Where things can stand in Kingsmere: its doors, windows and shop fronts, lamp posts, walls to tie a rope to, the floor.
// Read once from the city as it lies in memory, so it follows when the city is built anew. City units: x east, y up from
// the quays, z north; "blocks" are 1024 of them.
#pragma once
#include <cstdint>
#include <vector>

#include "machine_kit.h"

namespace trmod { namespace yearplace {
struct Cell {                                              // one bay of a front
    float x, y, z;                                         // the middle of its lower edge, on the wall's face
    float yaw;                                             // as machine_show.h's Place: 0 looks south
    int module;                                            // facade.py: 6..9 a sash window, 13 a door, 14 15 a window beside it, 16..20 one in brick or stone, 37..42 shops
    uint32_t seed;
    float wide, high;
    int street;                                            // city_names.h
    float along;                                           // blocks from that street's beginning
    bool custom = false;                                   // replaced by a bespoke ROOM facade (rooms.trr)
};
struct Post { float x, y, z, yaw; int kind, street; };     // kind 0 tall, 1 double, 2 old, 3 quay
struct Rope { kit::V3 a, b; };

bool open();                                               // after city::open; false without a city
void close();
const std::vector<Cell>& doors();
const std::vector<Cell>& windows();
const std::vector<Cell>& shops();
const std::vector<Post>& posts();
bool cross(kit::V3& at);                                    // the butter cross on the market place
// The shop with that name over it (its number in SIGNS of textures.py) nearest to a place; null: none.
enum Sign { BUTCHER = 3, SAVINGS_BANK = 5, TRAVEL = 7, TAILOR = 10, BOOKS = 11, CHINESE = 12, CAFE = 15, HARDWARE = 19, DRY_CLEANER = 21, FLORIST = 29, TOYS = 30, VIDEO = 36, RADIO = 44, TOBACCONIST = 53, COOP = 55, PRESS = 57 };
const Cell* named(Sign sign, float u, float v);
int sign_of(const Cell& shop);                             // which of the 64 names stands over it
inline bool is(const Cell& shop, Sign sign) { return sign_of(shop) == sign; }
const Cell* shop_on(const char* street, int n);            // the n-th from its beginning, round again after the last; null: none
const Cell* near_door(float u, float v);                   // blocks
const Cell* near_sill(float u, float v);                   // a window of the street floor, one can reach what lies on its sill (420 up)
float floor(float x, float z);                             // what one stands on
bool built(float x, float z);
bool water(float x, float z);
bool road(float x, float z);
kit::Mat face(float yaw);                                  // +z looks out, x to the right as one looks at it
// Ropes from wall to wall over a street, so many blocks apart, so many units over the road. wide: no further apart than that.
std::vector<Rope> across(const char* street, float every, float high, float wide = 26);
bool along(const char* street, float s, float& u, float& v, float& du, float& dv);         // a point of a street and its way, blocks
float length(const char* street);
} }
