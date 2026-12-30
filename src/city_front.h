// The same places for the book, the walks and the sellers. fit_life.py appends them.
#pragma once
#include "city_citizens.h"
#include "city_people.h"
#include <algorithm>

namespace trmod { namespace front {
enum Role { Shore, Rail, Seat, Gate, Door, Wheel, Games, Shelter, Keeper, Queue, Second, Ticket,
    Chips, Fish, School, Music, Board, Photo, Porter, Brush, Search, Quarrel, Break, Patrol,
    Pair, Family, Mole, Square, Station, Park, Dock, High, Terrace, Roles };
constexpr int mark = 0xa000;
inline int role(const traffic::Place& p) { return (p.pad & 0xf000) == mark ? (p.pad-mark)/64 : -1; }
inline int number(const traffic::Place& p) { return p.pad&63; }
struct Counter { float x, z, y, yaw; };     // LFST, at the keeper's feet, facing the customer
struct Hours { float first, last; };
inline Hours hours(int i, int date, bool sunday, float rain) {
    const bool summer = date >= 100 && date <= 281;
    if (i >= 11) return {10.f, summer ? 22.f : 20.f};
    if (i >= 8) return rain > .48f ? Hours{0,0} : Hours{10.f, summer ? 20.75f : 17.f};
    return {i == 0 || i == 5 ? 7.5f : sunday ? 10.f : 9.5f,
            (summer ? 20.5f : 17.f) - (i%3 == 1 ? 1.f : 0.f)};
}

// Control thread only. A book in a tool, or a town without the extension, keeps its own days.
struct Visit { uint32_t first = 0; int count = 0; };
struct Diary {
    const citizens::Citizens* book = nullptr;
    const traffic::Net* net = nullptr;
    int plan = -1, date = -1, wet = 0;
    std::vector<int> cast;
    std::vector<Visit> by;
    std::vector<walkers::Line> lines;
};
inline thread_local Diary diary;
inline int outing(const citizens::Citizens* book, uint32_t c, int plan, walkers::Line* out, int room) {
    if (book != diary.book || plan != diary.plan || c >= diary.by.size() || !diary.by[c].count) return -1;
    const Visit& v = diary.by[c];
    const int n = (std::min)(room,v.count);
    std::copy_n(diary.lines.data()+v.first,n,out);
    return n;
}
inline const wchar_t* where(int i,bool ko) {
    if (!diary.net || i<0 || unsigned(i)>=diary.net->places.n) return L"";
    const auto& p = diary.net->places[i];
    const int r = role(p);
    if (r < 0) return L"";
    const bool buys = r == Keeper || r == Queue || r == Second;
    if (r == Wheel || r == Quarrel || (buys && number(p)==10)) return ko ? L"\ub300\uad00\ub78c\ucc28" : L"the big wheel";
    if (r == Games || (buys && number(p)>10) || (r==Shelter && number(p)>=6)) return ko ? L"\uc624\ub77d\uc2e4" : L"the arcades";
    if (r == Door || r == Shelter) return ko ? L"\ud30c\ube4c\ub9ac\uc628" : L"the Pavilion";
    if (r == Shore) return ko ? L"\ud574\ubcc0 \uc0b0\ucc45\ub85c" : L"the promenade";
    if (r == Mole) return ko ? L"\ubc29\ud30c\uc81c" : L"the breakwater";
    if (r == Station) return ko ? L"\uc5ed \uad11\uc7a5" : L"the station forecourt";
    if (r == Park) return ko ? L"\uacf5\uc6d0" : L"the park";
    if (r == Dock) return ko ? L"\ubd80\ub450" : L"the docks";
    if (r == Square) return ko ? L"\uad11\uc7a5" : L"the square";
    if (r == High) return ko ? L"\uc0c1\uc810\uac00" : L"the shops";
    return ko ? L"\ud0b9\uc2a4\ubbf8\uc5b4 \uc794\uad50" : L"Kingsmere Pier";
}

void prepare(const traffic::Net&, const citizens::Citizens&, const walkers::Scene&, int date);
void dress(const traffic::Net&, const walkers::Walker&, city::PersonState&, std::vector<city::Moving>&,
           const walkers::Scene&, float seconds, float wind);
} }
