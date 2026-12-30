// The rider and machine pass through the same snapshot as people and cars.
#pragma once
#include "city_people.h"
#include "city_traffic.h"
#include "city_twos.h"
#include "city_walkers.h"

namespace trmod { namespace cyclists {
struct Picture {
    city::TwoShown bike;
    int kind;
    uint32_t tint, seed;
};
struct Machine {
    float x, y, z, yaw, vx, vz;
    float front, rear, half;
    uint32_t id;
    uint8_t kind;                       // 0=bicycle, 1=moped/motorbike, 2=pushed bicycle
    bool bell;
};
struct Event {
    float x, y, z;
    bool bell;
};
void step(traffic::Net&, const traffic::Traffic&, const traffic::Scene&, std::vector<traffic::Obstacle>&,
          const walkers::Walkers* folk = nullptr, const walkers::Scene::Parked* parked = nullptr, int nparked = 0,
          const walkers::Scene::Box* stalls = nullptr, int nstalls = 0);
void mark_crossings(traffic::Net&);
const std::vector<Machine>& machines();
const std::vector<Event>& events();
void show(std::vector<Picture>&, std::vector<city::Person>&, bool dark);
void draw(const std::vector<Picture>&, std::vector<city::Moving>&, float f);
void clear();
} }
