// Blows, bullets and bodies of the townspeople: what the three parts of it say to each other (talk/FIGHT.md). City units, y up, the city's
// own frame, control thread. Nobody under eighteen is ever found by ray() or sweep(), and strike() refuses them.
#pragma once
#include <cstdint>

namespace trmod { namespace fight {
enum Part : uint8_t { Head, Chest, Belly, ArmL, ArmR, LegL, LegR, Parts, NoPart = 0xFF };
enum How : uint8_t { Fist, Foot, Shoved, Slapped, Blunt, Bullet, Pellet, ByCar, ByFall };          // Blunt: a truncheon, a handbag
enum Phase : uint8_t { Up, Reels, Falls, Down, GetsUp, OutCold, Wounded, Dead, GivesUp };          // Down: he lies, and will get up
struct Hit { uint32_t citizen; Part part; float t, at[3], out[3]; };                                // t: units from the start; out: the skin's own direction
struct Blow { uint32_t from; Part part; How how; float power, dir[3], at[3]; };                     // from: a citizen or minds::kLara; power: points of 100; dir: unit
struct Body { float points, breath, bleeds; Phase phase; uint8_t hurt; double since; uint32_t by; };// hurt: bits of Part; since: seconds of minds::seconds()

// ---- bodies (city_body.cpp)
bool ray(const float from[3], const float dir[3], float reach, uint32_t not_him, Hit& out);        // the nearest part of anybody, as he stands in this frame
bool sweep(const float a[3], const float b[3], float radius, uint32_t not_him, Hit& out);           // a fist, a foot, a stick from a to b
bool strike(uint32_t citizen, const Blow& b);                                                       // takes the points and answers with the body; false: he cannot be struck
const Body* body(uint32_t citizen);                                                                 // null: nothing has ever happened to him
bool does(uint32_t citizen, const char* clip, float speed = 1, bool round = false);                 // a clip of the bank "fight": "jab", "guard", "embrace"; blends from what he does
float clip_time(uint32_t citizen, const char** clip);                                               // seconds into it, -1: none
bool hand(uint32_t citizen, bool right, float at[3]);                                               // where his fist is in this frame
void mend(uint32_t citizen, float points);                                                          // tended, slept, fed
void body_step(float dt);

// ---- guns (city_gunplay.cpp)
enum Gun : uint8_t { NoGun, Pistols, Magnums, Uzis, Shotgun, Rifle, ServicePistol };
// One shot. dir: where it is aimed, the cone is added here; skill: 1 as the table has it, more is worse. from: who shoots.
void shoot(uint32_t from, Gun gun, const float muzzle[3], const float dir[3], float skill);
float cone(Gun gun);                                                                                // Lara's, degrees, as she stands now: for the crosshair
void hold(uint32_t citizen, float ms);                                                              // the moment a blow lands: he keeps still for so long
struct Loud { float x, y, z; double when; Gun gun; uint32_t from; };
int heard(Loud* out, int room, double since);                                                       // shots, for whoever listens
void guns_step(float dt);

// ---- brawls, tempers, police (city_brawl.cpp)
enum Rude : uint8_t { Insulted, Mocked, Threatened, ShovedHim, SlappedHim, HitHim, AimedAt, ShotNear, HurtHisOwn, Sorry_, Paid_ };
// Spoken provocations in precedence order. English words (a final * accepts
// a suffix), Korean stems. wills_words.py makes the companion's copy.
struct RudeWord { Rude how; const wchar_t* text; };
inline constexpr RudeWord rude_words[] = {
    {Threatened,L"i'll kill"},
    {Threatened,L"i'll shoot"},
    {Threatened,L"i'll hurt"},
    {Threatened,L"i\u2019ll kill"},
    {Threatened,L"i\u2019ll shoot"},
    {Threatened,L"i\u2019ll hurt"},
    {Threatened,L"kill you"},
    {Threatened,L"shoot you"},
    {Threatened,L"give me your money"},
    {Threatened,L"give me your wallet"},
    {Threatened,L"\uc8fd\uc77c"},
    {Threatened,L"\uc8fd\uc5ec"},
    {Threatened,L"\uc3e0\uac70"},
    {Threatened,L"\uc3e0 \uac70"},
    {Threatened,L"\uc3f4\ubc84"},
    {Threatened,L"\uc3f4 \ubc84"},
    {Threatened,L"\uac00\ub9cc \uc548\ub46c"},
    {Threatened,L"\uac00\ub9cc \uc548 \ub46c"},
    {Threatened,L"\uac00\uc9c4 \ub3c8 \ub2e4"},
    {Insulted,L"shut up"},
    {Insulted,L"go away"},
    {Insulted,L"out of my way"},
    {Insulted,L"clear off"},
    {Insulted,L"liar"},
    {Insulted,L"get lost"},
    {Insulted,L"piss"},
    {Insulted,L"fuck*"},
    {Insulted,L"bastard"},
    {Insulted,L"bitch"},
    {Insulted,L"damn you"},
    {Insulted,L"i hate you"},
    {Insulted,L"\ub2e5\uccd0"},
    {Insulted,L"\uaebc\uc838"},
    {Insulted,L"\ube44\ucf1c"},
    {Insulted,L"\uc800\ub9ac\uac00"},
    {Insulted,L"\uc800\ub9ac \uac00"},
    {Insulted,L"\uac70\uc9d3\ub9d0\uc7c1\uc774"},
    {Insulted,L"\ubbf8\uce5c"},
    {Insulted,L"\uc0c8\ub07c"},
    {Insulted,L"\ubcd1\uc2e0"},
    {Mocked,L"stupid"},
    {Mocked,L"idiot"},
    {Mocked,L"moron"},
    {Mocked,L"loser"},
    {Mocked,L"ugly"},
    {Mocked,L"useless"},
    {Mocked,L"\uba4d\uccad"},
    {Mocked,L"\ubc14\ubcf4"},
    {Mocked,L"\ud55c\uc2ec"},
    {Mocked,L"\uc7ac\uc218\uc5c6"},
    {Mocked,L"\uc7ac\uc218 \uc5c6"},
    {Mocked,L"\ubabb\uc0dd"},
};
void provoke(uint32_t citizen, Rude how, float strength = 1);                                       // Lara to him; in a talk or not
float temper(uint32_t citizen);                                                                     // 0 calm .. 1 it comes to blows
enum Answer : uint8_t { StaysCivil, WalksOff, InHerFace, Shoves, Slaps, Swings, Fetches };          // Fetches: friends, a constable
Answer answers(uint32_t citizen);                                                                   // what it has come to, once each time it rises
bool fighting(uint32_t citizen);                                                                    // with her, or with anybody
int against_her();                                                                                  // how many
int hunted();                                                                                       // the police: 0 .. 5
bool fond(uint32_t citizen, int step);                                                              // may this happen between them: 1 bashful 2 flower 3 arm 4 hug 5 kiss on the cheek 6 hand in hand
void brawl_step(float dt);

// ---- fear and disgust (city_feel.cpp)
enum Cause : uint8_t { ShotHeard, GunSeen, FightSeen, WoundSeen, BodySeen, BloodOnHer, ScreamHeard, CrashSeen, Chased_, Stench, Vermin, Deed_, HerFace, Comforted };
void feels(uint32_t citizen, Cause why, float strength, float x, float z);                          // seen, heard or smelt from there
float fear(uint32_t citizen);
float disgust(uint32_t citizen);                                                                    // 0..1; steps at .2, .45, .75
float stench();                                                                                     // Lara's own, 0..1: the sewer, the harbour mud
void feel_step(float dt);
// Wounds that last: what is to be seen of them today, for the people's renderer and for the talk.
enum Worn : uint8_t { HeadDressed = 1, Sling = 2, Crutch = 4, Plaster = 8, BlackEye = 16, HandDressed = 32, Pale = 64 };
uint8_t worn(uint32_t citizen);
float lame(uint32_t citizen);                                                                       // 0..1: how slowly he walks today
} }
