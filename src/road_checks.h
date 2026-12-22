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
    {L"A37  /  Long straight", 24064,2560,318464,188,0},
    {L"A37  /  Underpass", 24064,2560,350720,190,0},
    {L"Westborough  /  High Street", 24064,2560,93696,120,90},
    {L"Manor road  /  Hill climb", 91648,2560,87552,123,180},
    {L"Manor road  /  Downhill", 91648,1792,66560,82,180}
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
