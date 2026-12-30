#include "city_odd.h"
#include "city_mind.h"
#include <algorithm>
#include <cmath>

namespace trmod { namespace odd {
namespace {
using namespace minds;
// Continuous seconds to qualify, rest after a distinct occurrence, memory of a run of them.
// The third small breach makes a question. A fall or a danger needs no repetition.
struct Rule { const char *name, *event; uint8_t deed; float delay, rest, span; bool small = false; };
constexpr Rule rule[] = {
    {"in_harbour","into_the_water",InHarbour,0,1,180},
    {"comes_out","into_the_water",0,0,1,180},
    {"dripping","dripping",0,4,30,180},
    {"climbs_front","up_a_front",0,.45f,8,120},
    {"walks_roof","up_a_front",0,1,8,120},
    {"at_edge","up_a_front",0,1,6,120},
    {"on_the_rope","up_a_front",0,.25f,6,120},
    {"drops_beside","down_beside",0,0,2,45,true},
    {"falls_hard","hard_fall",0,0,4,90},
    {"limps","hard_fall",0,2,30,150},
    {"weapon","gun_out",Weapon,0,8,120},
    {"on_car","stands_on_it",OnTheCar,1.1f,45,240},
    {"on_stall","stands_on_it",0,.7f,6,120},
    {"on_bench","stands_on_it",0,1.2f,4,90,true},
    {"on_statue","stands_on_it",0,.7f,6,120},
    {"stares","behaves_oddly",Stared,6,10,90},
    {"circles","behaves_oddly",0,0,2,60},
    {"follows","behaves_oddly",0,10,12,120},
    {"blocks_road","behaves_oddly",0,4,20,90},
    {"same_again","behaves_oddly",0,0,.38f,10,true},
    {"same_again","behaves_oddly",0,0,.32f,10,true},
    {"same_again","behaves_oddly",Shove,0,.2f,25,true},
    {"tries_doors","behaves_oddly",0,0,.4f,45,true},
    {"rings_and_goes","behaves_oddly",0,0,2,90,true},
    {"over_pavement","crash",OverPavement,.7f,18,120},
    {"stands_in_rain","behaves_oddly",0,60,120,600},
    {"collapse","collapsed",Collapse,.3f,120,600},
    {"tears","in_tears",Tears,1,100,600},
    {"talks_to_himself","behaves_oddly",0,1.4f,60,300},
    {"drunk","behaves_oddly",0,3,120,600},
    {"quarrel","quarrel",Quarrel,1,60,300},
    {"lost","behaves_oddly",0,2,60,300},
    {"dropped","dropped_things",0,0,20,180},
    {"child_alone","child_alone",0,8,90,300}
};
static_assert(sizeof rule / sizeof *rule == Kinds);
int at = -1;
bool ring = false;
}
void tried(int door, bool bell) { at = door; ring = bell; }
int doorstep(bool& bell) { int d = at; at = -1; bell = ring; ring = false; return d; }

Result Watch::read(const Sample& s) {
    const double t = s.time;
    if (t < prev || (prev >= 0 && t - prev > 2)) *this = Watch();
    Result out = {};
    unsigned facts = s.facts;
    const auto check = [&](Kind k, bool yes, bool pulse = false) {
        Mark& m = mark[k];
        const Rule& r = rule[k];
        if (!yes) { m.since = -1; m.held = false; return; }
        if (m.since < 0) m.since = t;
        if ((!pulse && m.held) || t - m.since + 1e-6 < r.delay || t - m.last < r.rest) return;
        m.held = true;
        m.count = uint8_t(t - m.last > r.span ? 1 : (std::min)(255, m.count + 1));
        m.last = t;
        if (out.n < 12) out.item[out.n++] = {k,m.count,r.deed,facts,r.name,r.event,r.small && m.count < 3};
    };
    if (s.citizen) {
        check(Faint,s.faint); check(Cry,s.cries); check(Mutter,s.mutters);
        check(Drunk,s.drunk); check(Row,s.quarrel); check(Lost,s.lost);
        check(Drop,s.dropped); check(Alone,s.alone);
    } else {
        facts|=Hers;
        const bool swimming = s.water == 1 || s.water == 2;
        const bool jumping = s.state == 3 || (s.state >= 25 && s.state <= 28);
        if (jumping && !leap) { jumped = t; takeoff = s.speed; }
        if (s.state == 52 || s.state == 53) dive = t;
        if (swimming) wet = t;
        if (t - wet < 38) facts |= Wet;
        if (s.rope) facts |= Hanging;
        if (s.roof) facts |= Above;
        if (s.above >= 6) facts |= High;
        else if (s.above > 0) facts |= NearGround;
        if (swimming && !water) {
            if (t - dive < 2) facts |= Dived;
            else if (t - jumped < 2.5 && takeoff > 2.4f) facts |= Ran;
            else if (peak > 4 && t - jumped > 2.5) facts |= Fell;
        }
        check(In,swimming && !water && prev >= 0);
        check(Out,water && !swimming);
        check(Drips,!swimming && t - wet < 38 && s.ground && s.above < 1 && !s.riding);
        check(Gun,s.gun == 4);
        check(Front,s.climbing && !s.rope);
        check(Rope,s.rope);
        check(Roof,s.roof && s.ground && s.speed > .25f);
        check(Edge,s.edge && s.ground && s.speed < .35f);
        const bool foot = !swimming && !s.riding && !s.climbing && !s.rope;
        const bool land = air && s.ground && foot;
        check(Fall,land && peak >= 9);
        check(Beside,land && peak >= 4 && peak < 9 && s.range < 1.9f);
        peak = !foot || s.ground ? 0 : (std::max)(peak,s.down);
        air = foot && !s.ground;
        check(Limp,foot && s.ground && s.life > 0 && s.life <= 250 && s.speed > .2f && s.speed < 1.8f);
        for (int i = Car; i <= Statue; ++i) check(Kind(i),foot && s.ground && i == s.on);
        if (s.near_id != near_id) {
            near_id = s.near_id;
            arc = 0;
            bearing = s.bearing;
            for (Kind k : {Stare,Circle,Follow}) mark[k] = Mark();
        }
        const bool near_ = foot && near_id != ~0u;
        check(Stare,near_ && s.facing > .96f && s.range < 2.8f && s.speed < .18f);
        if (near_ && s.range < 3.5f && s.speed > .35f) arc += std::remainder(s.bearing - bearing,6.2831853f);
        else if (!near_ || s.range > 4) arc = 0;
        bearing = s.bearing;
        check(Circle,std::fabs(arc) > 5.55f);
        if (std::fabs(arc) > 5.55f) arc = 0;
        check(Follow,near_ && s.range < 5 && s.behind > .7f && s.along > .65f && s.speed > .5f);
        check(Blocks,foot && s.road && s.speed < .22f);
        check(Jump,foot && jumping); check(Crouch,foot && s.crouch);
        check(Bump,s.bump,true);
        if (t - mark[Doors].last > rule[Doors].span) { for (int& d : doors) d = -1; }
        const bool fresh = s.door >= 0 && std::find(doors,doors+3,s.door) == doors+3;
        if (fresh) doors[next++ % 3] = s.door;
        check(Doors,fresh,true);
        if (s.bell) { rang = t; x = s.x; z = s.z; }
        const bool gone = t - rang < 4 && std::hypot(s.x-x,s.z-z) > 3;
        check(Bell,gone);
        if (gone) rang = -1e6;
        if(s.riding && s.pave) facts|=OnPavement;
        check(Pavement,s.riding && s.pave && s.speed > 4);
        check(Rain,foot && s.ground && s.rain > .2f && s.speed < .1f);
        water = swimming; leap = jumping;
    }
    prev = t;
    return out;
}
} }
