#pragma once
#include <atomic>

namespace trmod { namespace roads {
// All positions are on the Home road centre lines, in game units. The game
// thread rechecks the floor and occupancy before moving either rider.
struct Point {
    const wchar_t* label;
    int x, y, z, room, yaw;
};
constexpr Point points[] = {
    {L"A37  /  Manor gate", 91712,1776,87041,199,2},
    {L"A37  /  Beech Hollow", 36138,494,274916,173,32},
    {L"A37  /  Lighthouse bend", 104583,1279,323287,229,37},
    {L"A37  /  Down to Kingsmere", 34979,-1487,437355,194,329},
    {L"Coast lane  /  To the sands", 89572,2186,172283,132,64}
};
constexpr int count = int(sizeof(points)/sizeof(points[0]));
inline std::atomic<bool>& available() { static std::atomic<bool> a{false}; return a; }
inline std::atomic<int>& pending() { static std::atomic<int> p{-1}; return p; }
inline bool request(int index) {
    if (!available() || index<0 || index>=count) return false;
    int empty=-1;
    return pending().compare_exchange_strong(empty,index);
}
inline void reset() { available()=false; pending()=-1; }
} }
