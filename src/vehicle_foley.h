// The vehicle runtime also runs without the city. Registered at start-up, used on the control thread.
#pragma once
namespace trmod { namespace vehiclefoley {
using Outlet=bool (*)(float,float,float,bool,bool);
inline Outlet& output() { static Outlet play=nullptr; return play; }
inline bool play(float x,float y,float z,bool opening,bool inside) {
    return output() && output()(x,y,z,opening,inside);
}
} }
