// Westborough market square. Coordinates use town.py's floor and facing
// convention. The approach point is for the feet, not the mesh centre.
#pragma once
#include "resident_actions.h"

namespace trmod { namespace daily {
struct Place {
    Context kind;
    int x,z,fx,fz;
    bool stationary() const { return kind==Clock || kind==Memorial || kind==Coast; }
    bool exclusive() const { return !stationary(); }
    bool serves(int item,float px,float pz) const {
        const float dx=px-x,dz=pz-z;
        switch(kind) {
        case Coast:{
            const int block=int(pz/1024)-128;
            // westborough.py paints a crossing across the centre of
            // each 24-block district, in addition to the corner crossings.
            const int phase=block%24;
            return px>=168*1024 && px<=171*1024 && block>=0 && block<120 &&
                ((phase>=4 && phase<10) || (phase>=15 && phase<20));
        }
        case Seat:
            // Never cut through the back or walk over a bench from one end.
            return dx*fx+dz*fz>=-25 && std::hypot(dx,dz)<=1650;
        case Market:return item>=32 && item<=34 && std::hypot(dx,dz)<64;
        case Phone:return dx>=-15 && dx<750 && std::fabs(dz)<390;
        case Clock:return px>9300 && px<13300 && std::fabs(dz)<3400;
        case Memorial:return std::hypot(dx,dz)<3460;
        default:return false;
        }
    }
};
constexpr Place places[]={
    {Seat,12780,45568,1,0},{Seat,16916,45568,-1,0},
    {Seat,14848,43090,0,1},{Seat,14848,48046,0,-1},
    {Market,11776,52070,0,-1},{Market,14336,52070,0,-1},{Market,16896,52070,0,-1},
    {Phone,19470,39475,-1,0},
    {Clock,7168,46080,0,0},{Memorial,14848,45568,0,0},
    {Coast,0,0,1,0}
};
constexpr int placeCount=int(sizeof(places)/sizeof(*places));
inline bool waterfront(int room){
    return room==139 || room==144 || room==153 || room==162 || room==171;
}
inline bool seller(int i){return i>=32 && i<=34;}
} }
