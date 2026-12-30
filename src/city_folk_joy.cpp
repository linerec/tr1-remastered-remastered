// The people at the machinery. Short engagements like the market extras.
// City coordinates, the same clock and moving decks as the player's.
#include "city_folk_joy.h"
#include "snowball.h" // JOY winter
#include "city_walkers.h"
#include "city_people.h"
#include "city_life.h"
#include "city_citizens.h"
#include "city_physics.h"
#include "city_climb.h"
#include "city_hum.h"
#include "city_outcry.h"
#include "toys.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace trmod { namespace city { namespace folk {
namespace {
using toys::P;
constexpr float M=434, dt=1.f/30, pi=3.14159265f;
float square(float x) { return x*x; }
float far2(P a,P b) { return square(a.x-b.x)+square(a.y-b.y)+square(a.z-b.z); }
P feet(const PersonState& s) { return {s.p[0],s.p[1],s.p[2]}; }
P block(float u,float v,float h) { return {u*1024,h*M,v*1024}; }
P offset(P p,float yaw,float right,float ahead) {
    const float s=std::sin(yaw),c=std::cos(yaw);
    return {p.x+M*(s*ahead+c*right),p.y,p.z+M*(c*ahead-s*right)};
}
enum Part {
    Mason, Winch, Green, Flags, Dray, NightBell, Stone, Hops,
    Driver, Banksman, Clerk, Shovel, Boxes, Tide, Cage, Lock,
    Fitter, Rigger, Porter, Sorting, Stage, Wire, Gas, Parcel,
    Electric, Stoker, Ash, Laundry, Keeper, Knitter, Tubs, Court,
    Paint, Tin, Barrier, Linen, Hotel, Tea, Brush, Park, Count
};
struct Post {
    const char *toy,*dress;
    int age,from,to;
    Act work,rest;
    P place,watch;
};
const Post posts[]={
    {"old_stone_lift","builder",48,7,17,ActPapers,ActThink,block(167.8000f,269.0125f,0.380f),block(166.368f,268.511f,1)}, // mason
    {"old_stone_lift","docker",56,7,17,ActWriteDown,ActWatch,block(166.0375f,269.4400f,0.417f),block(166.368f,268.511f,1)}, // winch
    {"old_sheets","man",54,7,17,ActDrink,ActLookUp,block(166.7000f,261.1800f,0.006f),block(167.4f,260.2f,1.3f)}, // green
    {"old_wedding","woman",34,10,22,ActPhoto,ActWave,block(225.6125f,274.1375f,23.572f),block(225,274.3f,27.3f)}, // flags
    {"old_hops","officewoman",46,7,17,ActNote,ActPoint,block(132.1200f,203.8300f,0.648f),block(131.317f,203.039f,1)}, // dray
    {"old_stone_lift","oldman",67,17,23,ActRead,ActLookUp,block(165.4000f,268.0000f,0.279f),block(166.368f,268.511f,1)}, // nightbell
    {"old_stone_lift","builder",29,7,17,ActWarmCup,ActCheer,{},{}}, // stone
    {"old_hops","docker",39,7,17,ActDrink,ActLaugh,{},{}}, // hops
    {"dq_brake","docker",51,7,17,ActPapers,ActWatch,block(466.5875f,184.2225f,11.000f),block(467.167f,184.198f,11)}, // driver
    {"dq_hook","woman",40,7,23,ActWriteDown,ActMoveOn,block(464.9425f,183.8000f,0.060f),block(465.378f,182.854f,1)}, // banksman
    {"dq_spout","officeman",55,7,17,ActNote,ActPoint,block(327.7000f,227.7000f,7.250f),block(328.371f,227.5f,7.26f)}, // clerk
    {"dq_sand","docker",42,7,17,ActInspectBoot,ActLookUp,block(330.5f,222,-4.05f),block(328.4f,222.5f,-3)}, // shovel
    {"dq_box","docker",26,7,17,ActWriteDown,ActWave,block(455.2500f,381.5400f,0.206f),block(455.99f,380.7f,0.4f)}, // boxes
    {"dq_slew","oldwoman",70,15,23,ActDrink,ActWatch,block(462.98f,323.7f,0),block(461.4f,324.55f,0.2f)}, // tide
    {"dq_box","docker",35,7,17,ActPhoto,ActWave,{},{}}, // cage
    {"dq_slew","man",60,15,21,ActWatch,ActLaugh,{},{}}, // lock
    {"st_governor","builder",49,7,17,ActWriteDown,ActWringCloth,block(362.2300f,354.1000f,-0.133f),block(362.624f,353.454f,0)}, // fitter
    {"st_painter","woman",38,7,17,ActWriteDown,ActFrontCount,block(361.9600f,355.7000f,-0.165f),block(361.196f,354.891f,0)}, // rigger
    {"st_parcelturn","porter.m",45,7,17,ActWatch,ActClap,block(248.25f,418.78f,6.62f),block(246.931f,419.146f,6.78f)}, // porter
    {"st_sacks","railway.f",36,13,24,ActNote,ActStoop,block(257.9500f,427.5000f,6.620f),block(257.5f,428.3f,7.1f)}, // sorting
    {"st_fly","cinema.f",32,14,23,ActPapers,ActLookUp,block(228.3000f,346.8500f,0.702f),block(229.3f,346.136f,1)}, // stage
    {"st_haul","builder",41,7,17,ActDrink,ActPoint,block(372.8000f,361.9900f,22.042f),block(372.358f,362.495f,22.05f)}, // wire
    {"st_bell","builder",37,12,20,ActPhoto,ActPoint,{},{}}, // gas
    {"st_parcelturn","porter.f",31,7,17,ActTipCap,ActLaugh,{},{}}, // parcel
    {"weir_breaker","builder",52,7,17,ActNote,ActWriteDown,block(27.6000f,271.4000f,30.554f),block(28.23f,271.52f,30.55f)}, // electric
    {"weir_tubs","man",45,7,17,ActNote,ActFrontCount,block(21.95f,281.31f,0.216f),block(20.982f,280.6f,0.35f)}, // stoker
    {"weir_wagon","cleaner.f",50,7,17,ActWringCloth,ActLookUp,block(24.8000f,265.2300f,0.000f),block(23.4f,265.6f,1.4f)}, // ash
    {"larch_basket","woman",58,7,17,ActWringCloth,ActPoint,block(14.0000f,63.4600f,1.337f),block(14.5f,62.2f,2.5f)}, // laundry
    {"park_net0","gardener",58,7,17,ActInspectBoot,ActClap,block(22.4500f,161.7000f,1.060f),block(24.7f,161.7f,2.4f)}, // keeper
    {"court_round","oldwoman",68,14,22,ActRead,ActLookRound,block(12.0000f,49.4500f,2.856f),block(12.82f,48.58f,3.1f)}, // knitter
    {"weir_tubs","builder",27,7,17,ActWatch,ActWave,{},{}}, // tubs
    {"court_round","woman",42,14,21,ActLaugh,ActTipCap,{},{}}, // court
    {"sea_brake","builder",36,7,17,ActWringCloth,ActLookUp,block(326.8950f,84.5360f,9.668f),block(326.2f,86,10)}, // paint
    {"sea_scaffold","man",47,7,17,ActWringCloth,ActInspectBoot,block(327.0190f,84.0690f,9.668f),block(325.75f,84.8f,9.7f)}, // tin
    {"sea_scaffold","woman",56,10,23,ActStreetMap,ActNo,block(325.1390f,88.2920f,0.121f),block(324.79f,84.938f,1)}, // barrier
    {"sea_linen","hotel.f",38,7,17,ActWringCloth,ActBrushSleeve,block(332.9400f,103.3200f,0.031f),block(331.8f,102.9f,1)}, // linen
    {"sea_goods","hotel.m",39,7,17,ActWriteDown,ActLookUp,block(326.6600f,105.7400f,0.179f),block(327.585f,105.051f,0.32f)}, // hotel
    {"sea_roundabout","oldman",72,14,22,ActPhoto,ActLaugh,block(319.2900f,376.7300f,0.264f),block(320.2f,376.4f,0.56f)}, // tea
    {"sea_scaffold","builder",32,7,17,ActBrushSleeve,ActWave,{},{}}, // brush
    {"sea_roundabout","oldwoman",67,14,21,ActWave,ActLaugh,{},{}}, // park
};
static_assert(sizeof posts / sizeof *posts==Count);
struct Line { const wchar_t *en,*ko; };
const Line lines[][5]={
    { // mason
        {L"It was level when it left here.",L"\uc5ec\uae30\uc11c \ub5a0\ub0a0 \ub550 \uc218\ud3c9\uc774\uc5c8\ub294\ub370."},
        {L"Up for another look at the nose?",L"\ucf54 \uc880 \ub354 \ubcf4\uc2dc\uac8c\uc694?"},
        {L"He sat for that nose on Tuesday.",L"\ud654\uc694\uc77c\uc5d0 \uc800 \ucf54 \ubcf8\ub728\ub7ec \uc624\uc168\uc796\uc544\uc694."},
        {L"Mind your thumb there.",L"\uac70\uae30 \uc5c4\uc9c0 \uc870\uc2ec\ud574\uc694."},
        {L"Leave the tea. It's holding the paper down.",L"\ucc3b\uc794\uc740 \ub46c\uc694. \ub3c4\uba74 \ub0a0\uc544\uac00\uc694."},
    },
    { // winch
        {L"Two rings for up. One for me dinner.",L"\ub450 \ubc88 \uc6b8\ub9ac\uba74 \uc62c\ub77c\uac00\uace0 \ud55c \ubc88\uc774\uba74 \ubc25 \uba39\uace0."},
        {L"Same floor, is it?",L"\uc544\uae4c \uadf8 \uce35\uc774\uc8e0?"},
        {L"I'll leave it running, shall I?",L"\uadf8\ub0e5 \uacc4\uc18d \ub3cc\ub824 \ub193\uc744\uae4c\uc694?"},
        {L"Steady. Give it a second.",L"\ucc9c\ucc9c\ud788\uc694. \uc7a0\uae50\ub9cc \uae30\ub2e4\ub824\uc694."},
        {L"Someone's had the pencil again.",L"\ub204\uac00 \ub610 \uc5f0\ud544 \uac00\uc838\uac14\ub124."},
    },
    { // green
        {L"His sandwiches beat him down.",L"\uc544\uae4c \uadf8 \uc591\ubc18\uc740 \ub3c4\uc2dc\ub77d\uc774 \uba3c\uc800 \ub0b4\ub824\uc654\uc5b4\uc694."},
        {L"That's the third bucket today.",L"\uc624\ub298\ub9cc \uc138 \ud1b5\uc9f8\ub124."},
        {L"I'll put a clean sheet on for you.",L"\uc0c8 \uc2dc\ud2b8 \uae54\uc544 \ub4dc\ub9b4\uac8c\uc694."},
        {L"A bit nearer the middle, love.",L"\uc870\uae08\ub9cc \ub354 \uac00\uc6b4\ub370\ub85c \uc640\uc694."},
        {L"I was told to watch this end.",L"\uc804 \uc774\ucabd \ub05d\ub9cc \ubcf4\uace0 \uc788\uc73c\ub7ac\uc5b4\uc694."},
    },
    { // flags
        {L"You came all that way on the bunting?",L"\uc800\uae30\uc11c \uc5ec\uae30\uae4c\uc9c0 \uc800 \uae43\ubc1c \ud0c0\uace0 \uc654\uc5b4\uc694?"},
        {L"I got your feet that time.",L"\uc774\ubc88\uc5d4 \ubc1c \ucc0d\uc5c8\uc5b4\uc694."},
        {L"One more. Last one on the roll.",L"\ud55c \ubc88\ub9cc \ub354\uc694. \ud544\ub984 \ud55c \uc7a5 \ub0a8\uc558\uc5b4\uc694."},
        {L"Oh! Are you all right there?",L"\uc5b4\uba38! \uac70\uae30 \uad1c\ucc2e\uc544\uc694?"},
        {L"The flash'll never reach the church.",L"\ud50c\ub798\uc2dc\uac00 \uc131\ub2f9\uae4c\uc9c4 \uc548 \ub2ff\uaca0\uc8e0?"},
    },
    { // dray
        {L"That one's paid by the barrel.",L"\uc800 \uc591\ubc18\uc740 \ud55c \ud1b5\uc5d0 \uc5bc\ub9c8\uc529 \ubc1b\uc544\uc694."},
        {L"You've overtaken the empties.",L"\ube48 \ud1b5\uc744 \ucd94\uc6d4\ud558\uc168\ub124\uc694."},
        {L"Shall I put you down for a dozen?",L"\uc5f4\ub450 \ud1b5\uc73c\ub85c \uc801\uc5b4 \ub4dc\ub9b4\uae4c\uc694?"},
        {L"Watch the lip of the dray.",L"\uc9d0\uc218\ub808 \ud131 \uc870\uc2ec\ud574\uc694."},
        {L"He bets his tea on the lift.",L"\uc800 \uc591\ubc18\uc740 \uc2b9\uac15\uae30\uc5d0 \ucc3b\uac12 \uac78\uc5c8\ub300\uc694."},
    },
    { // nightbell
        {L"There's still a bit of light up there.",L"\uc704\uc5d0\ub294 \uc544\uc9c1 \uc880 \ud658\ud574\uc694."},
        {L"Have they left you the key?",L"\uc5f4\uc1e0\ub3c4 \ub9e1\uae30\uace0 \uac14\uc5b4\uc694?"},
        {L"You might as well wind the clock.",L"\uac04 \uae40\uc5d0 \uc2dc\uacc4 \ud0dc\uc5fd\ub3c4 \uac10\uc544 \uc918\uc694."},
        {L"Last step's a long one.",L"\ub9c8\uc9c0\ub9c9 \ub2e8\uc774 \uaf64 \ub192\uc544\uc694."},
        {L"That'll be the bell, then.",L"\uadf8\ub7fc \uc800\uac8c \uc885\uc18c\ub9ac\uaca0\ub124\uc694."},
    },
    { // stone
        {L"Quick, before he starts counting.",L"\uc800 \uc591\ubc18 \uc138\uae30 \uc804\uc5d0 \uc5bc\ub978 \ud0c0\uc694."},
        {L"We've knocked a second off.",L"\uc6b0\ub9ac \uc77c \ucd08 \uc904\uc600\uc5b4\uc694."},
        {L"Don't tell him I had a start.",L"\ub098 \uba3c\uc800 \ucd9c\ubc1c\ud55c \uac74 \ube44\ubc00\uc774\uc5d0\uc694."},
        {L"Hold on, I'll come back down.",L"\uc7a0\uae50\ub9cc\uc694. \ub2e4\uc2dc \ub0b4\ub824\uac08\uac8c\uc694."},
        {L"Cold by the time it gets up there.",L"\uc704\uc5d0 \ub2e4 \uac00\uba74 \ucc28\uac00 \uc2dd\uc5b4\uc694."},
    },
    { // hops
        {L"First one up gets the last bun.",L"\uba3c\uc800 \uc62c\ub77c\uac00\ub294 \uc0ac\ub78c\uc774 \ub0a8\uc740 \ube75 \uba39\uae30\uc608\uc694."},
        {L"You had the light end.",L"\uadf8\ucabd\uc774 \uac00\ubcbc\uc6b4 \ucabd\uc774\uc796\uc544\uc694."},
        {L"All right. Half each.",L"\uc54c\uc558\uc5b4\uc694. \ubc18\uc529 \ub098\ub220\uc694."},
        {L"Easy, there's another one coming.",L"\ucc9c\ucc9c\ud788\uc694. \ub610 \uc640\uc694."},
        {L"I can smell the bread from here.",L"\uc5ec\uae30\uae4c\uc9c0 \ube75 \ub0c4\uc0c8\uac00 \ub098\uc694."},
    },
    { // driver
        {L"That one's going upstairs.",L"\uc800\uac74 \uc704\uce35\uc73c\ub85c \uac00\uc694."},
        {L"We've got a lift. You're standing on it.",L"\uc2b9\uac15\uae30 \uc788\uc5b4\uc694. \uc9c0\uae08 \ud0c0\uace0 \uacc4\uc2dc\uc796\uc544\uc694."},
        {L"I'll have to put you on the docket.",L"\uc774\uc820 \uc804\ud45c\uc5d0 \uc62c\ub824\uc57c\uaca0\ub124\uc694."},
        {L"Watch the rail on the way back.",L"\ub3cc\uc544\uc62c \ub54c \ub09c\uac04 \uc870\uc2ec\ud574\uc694."},
        {L"If you drop your change, it goes abroad.",L"\ub3d9\uc804 \ud758\ub9ac\uba74 \uc678\uad6d \uac00\uc694."},
    },
    { // banksman
        {L"Wait till you see the ship from there.",L"\uac70\uae30\uc11c \ubc30 \ud55c\ubc88 \ubcf4\uc138\uc694."},
        {L"Other way this time?",L"\uc774\ubc88\uc5d4 \ubc18\ub300\ub85c \uac00\uc694?"},
        {L"You can do my shift tomorrow.",L"\ub0b4\uc77c\uc740 \ub0b4 \ub300\uc2e0 \ub098\uc640\uc694."},
        {L"Mind the swing coming back.",L"\ub3cc\uc544\uc62c \ub54c \ud655 \ud754\ub4e4\ub824\uc694."},
        {L"Just the lights and that hook all night.",L"\ubc24\uc0c8 \uc800 \ubd88\ube5b\uc774\ub791 \uac08\uace0\ub9ac\ub9cc \ubcf4\ub294 \uac70\uc8e0."},
    },
    { // clerk
        {L"Sand's the next boat.",L"\ubaa8\ub798\ub294 \ub2e4\uc74c \ubc30\uc608\uc694."},
        {L"Same weight as yesterday.",L"\uc5b4\uc81c\ub791 \ubb34\uac8c\uac00 \ub611\uac19\ub124."},
        {L"That's two tons and a passenger.",L"2\ud1a4\uc5d0 \uc2b9\uac1d \ud55c \ubd84\uc774\uc694."},
        {L"Give the coal a head start.",L"\uc11d\ud0c4 \uba3c\uc800 \uc880 \ubcf4\ub0b4\uc694."},
        {L"I had a white shirt this morning.",L"\uc544\uce68\uc5d4 \ud770 \uc154\uce20\uc600\uc5b4\uc694."},
    },
    { // shovel
        {L"Well, that's the sand levelled.",L"\ub355\ubd84\uc5d0 \ubaa8\ub798\uac00 \ud3c9\ud3c9\ud574\uc84c\ub124\uc694."},
        {L"Boots full yet?",L"\uc774\uc820 \uc7a5\ud654 \uaf49 \ucc3c\uc5b4\uc694?"},
        {L"Do the other end while you're here.",L"\uc628 \uae40\uc5d0 \ubc18\ub300\ucabd\ub3c4 \uc880 \ud574 \uc918\uc694."},
        {L"There's boards under that bit.",L"\uac70\uae30 \ubc11\uc5d0 \ub110\ube64\uc9c0 \uc788\uc5b4\uc694."},
        {L"If you find a pencil down there, it's mine.",L"\uac70\uae30\uc11c \uc5f0\ud544 \ub098\uc624\uba74 \uc81c \uac70\uc608\uc694."},
    },
    { // boxes
        {L"Look out, he's got the camera.",L"\uc870\uc2ec\ud574\uc694. \uc800 \uc591\ubc18 \uce74\uba54\ub77c \ub4e4\uc5c8\uc5b4\uc694."},
        {L"Get my good side this time.",L"\uc774\ubc88\uc5d4 \ub098 \uc798 \ub098\uc624\ub294 \ucabd\uc73c\ub85c\uc694."},
        {L"He charges for the second print.",L"\ud55c \uc7a5 \ub354 \ubf51\uc73c\uba74 \ub3c8 \ubc1b\uc544\uc694."},
        {L"Wait for the floor to come down.",L"\ubc14\ub2e5 \ub0b4\ub824\uc62c \ub54c\uae4c\uc9c0 \uae30\ub2e4\ub824\uc694."},
        {L"He sends one home every Friday.",L"\uae08\uc694\uc77c\ub9c8\ub2e4 \uc9d1\uc5d0 \ud55c \uc7a5\uc529 \ubd80\uccd0\uc694."},
    },
    { // tide
        {L"He'll come round again in a minute.",L"\uc800 \uc591\ubc18 \uae08\ubc29 \ud55c \ubc14\ud034 \ub3cc\uc544\uc640\uc694."},
        {L"You've got the hang of it.",L"\uc774\uc81c \uac10 \uc7a1\uc73c\uc168\ub124."},
        {L"You're both going backwards now.",L"\uc774\uc81c \ub458 \ub2e4 \uac70\uafb8\ub85c \ub3c4\ub124."},
        {L"Careful there, it's wet by the gate.",L"\uc870\uc2ec\ud574\uc694. \uc218\ubb38 \ucabd\uc774 \uc816\uc5c8\uc5b4\uc694."},
        {L"You can hear the tide in the dark.",L"\uc5b4\ub450\uc6cc\uc9c0\uba74 \ubb3c \ub4e4\uc5b4\uc624\ub294 \uc18c\ub9ac\uac00 \ub4e4\ub824\uc694."},
    },
    { // cage
        {L"Squeeze in. There's room for the ship.",L"\uc880 \ubd99\uc5b4\uc694. \ubc30\ub3c4 \ub098\uc624\uaca0\uc5b4\uc694."},
        {L"Eyes open this time.",L"\uc774\ubc88\uc5d4 \ub208 \ub728\uc138\uc694."},
        {L"That'll do for the Christmas card.",L"\ud06c\ub9ac\uc2a4\ub9c8\uc2a4 \uce74\ub4dc\ub85c \uc4f0\uba74 \ub531\uc774\ub124."},
        {L"Hang on, I'll mind the gap.",L"\uc7a0\uae50\ub9cc\uc694. \ud2c8\uc740 \uc81c\uac00 \ubcfc\uac8c\uc694."},
        {L"It takes the whole yard in from up here.",L"\uc5ec\uae30 \uc62c\ub77c\uc624\uba74 \uc57c\uc801\uc7a5\uc774 \ub2e4 \ucc0d\ud600\uc694."},
    },
    { // lock
        {L"Keep walking. You'll stay where you are.",L"\uacc4\uc18d \uac78\uc5b4\uc694. \uadf8\ub7fc \uc81c\uc790\ub9ac\uc608\uc694."},
        {L"Now try it the other way.",L"\uc774\ubc88\uc5d4 \ubc18\ub300\ucabd\uc73c\ub85c \ud574 \ubd10\uc694."},
        {L"That's further than I walk to work.",L"\ub0b4 \ucd9c\uadfc\uae38\ubcf4\ub2e4 \ub354 \uac78\uc73c\uc168\ub124."},
        {L"You're better off nearer the middle.",L"\uac00\uc6b4\ub370 \ucabd\uc774 \uc880 \ub098\uc544\uc694."},
        {L"I get the sunset twice round here.",L"\uc5ec\uae30\uc120 \ub178\uc744\uc744 \ub450 \ubc88 \ubd10\uc694."},
    },
    { // fitter
        {L"One turn. We pay for the gas.",L"\ud55c \ubc14\ud034\ub9cc\uc694. \uac00\uc2a4\ube44 \uc6b0\ub9ac\ud55c\ud14c \ub098\uc640\uc694."},
        {L"It was down when I left it.",L"\uac08 \ub550 \ub0b4\ub824\uc640 \uc788\uc5c8\ub294\ub370."},
        {L"You'll have the whole street boiling kettles.",L"\uc628 \ub3d9\ub124\uc5d0\uc11c \uc8fc\uc804\uc790 \uc62c\ub9ac\uaca0\ub124."},
        {L"Mind the paint. That's my lunch.",L"\ud398\uc778\ud2b8 \uc870\uc2ec\ud574\uc694. \uadf8 \uc606\uc740 \ub0b4 \ub3c4\uc2dc\ub77d\uc774\uc5d0\uc694."},
        {L"If it sticks, I'm on my break.",L"\uac78\ub9ac\uba74 \uc800 \uc26c\ub294 \uc2dc\uac04\uc774\uc5d0\uc694."},
    },
    { // rigger
        {L"That's a long way up for a window.",L"\ucc3d\ubb38 \ud558\ub098 \ub2e6\uc73c\ub7ec \ud55c\ucc38 \uc62c\ub77c\uac00\uc8e0?"},
        {L"You missed a bit on the left.",L"\uc67c\ucabd\uc5d0 \ud55c \uad70\ub370 \ube7c\uba39\uc5c8\uc5b4\uc694."},
        {L"Lovely. I can see my house in it.",L"\uc88b\ub124\uc694. \uc6b0\ub9ac \uc9d1\uae4c\uc9c0 \ube44\uce58\ub124."},
        {L"Wait for it to settle.",L"\ud754\ub4e4\ub9bc \uba4e\uc744 \ub54c\uae4c\uc9c0 \uae30\ub2e4\ub824\uc694."},
        {L"The pigeons have a better view.",L"\ube44\ub458\uae30\ub4e4 \uc804\ub9dd\uc774 \ub354 \uc88b\uc544\uc694."},
    },
    { // porter
        {L"Ten pence says she gets round first.",L"\uc800\ubd84\uc774 \uba3c\uc800 \ub3c8\ub2e4\uc5d0 \uc2ed \ud39c\uc2a4."},
        {L"Double or quits?",L"\ub450 \ubc30 \uac78\uace0 \ud55c \ud310 \ub354?"},
        {L"That's my bus fare gone.",L"\ubc84\uc2a4\ube44 \ub2e4 \ub0a0\ub838\ub124."},
        {L"Take your time. He's still counting.",L"\ucc9c\ucc9c\ud788 \ud574\uc694. \uc544\uc9c1 \uc138\uace0 \uc788\uc5b4\uc694."},
        {L"We had a trolley on Monday.",L"\uc6d4\uc694\uc77c\uae4c\uc9c4 \uc9d0\uc218\ub808\uac00 \uc788\uc5c8\uc5b4\uc694."},
    },
    { // sorting
        {L"First class goes on the same belt.",L"\uc18d\ub2ec\ub3c4 \uac19\uc740 \ubca8\ud2b8\ub85c \uc640\uc694."},
        {L"Back by return of post.",L"\ub2f5\uc7a5\ucc98\ub7fc \ubc14\ub85c \ub3cc\uc544\uc624\uc168\ub124."},
        {L"I'll get you a season ticket.",L"\uc815\uae30\uad8c \ud558\ub098 \ub04a\uc5b4 \ub4dc\ub9b4\uac8c\uc694."},
        {L"Stand clear. There's a cake in there.",L"\uc7a0\uae50 \ube44\ucf1c\uc694. \uac70\uae30 \ucf00\uc774\ud06c \ub4e4\uc5c8\uc5b4\uc694."},
        {L"That one's for yesterday.",L"\uc800\uac74 \uc5b4\uc81c \uac14\uc5b4\uc57c \ub3fc\uc694."},
    },
    { // stage
        {L"That's the cheap view of the palace.",L"\uac70\uae30\uac00 \uad81\uc804 \ubcf4\ub294 \uc2fc \uc790\ub9ac\uc608\uc694."},
        {L"You're on again after the interval.",L"\uc26c\ub294 \uc2dc\uac04 \ub05d\ub098\uba74 \ub610 \ub098\uc624\uc138\uc694."},
        {L"You'll want your own dressing room next.",L"\uc774\ub7ec\ub2e4 \uac1c\uc778 \ubd84\uc7a5\uc2e4\ub3c4 \ub2ec\ub77c\uaca0\ub124."},
        {L"Mind the net. It's on hire.",L"\uadf8\ubb3c \uc870\uc2ec\ud574\uc694. \ube4c\ub9b0 \uac70\uc608\uc694."},
        {L"The moon comes down at half past.",L"\ubc18 \ub418\uba74 \ub2ec \ub0b4\ub824\uc694."},
    },
    { // wire
        {L"All the way from the gasworks?",L"\uac00\uc2a4 \uacf5\uc7a5\uc5d0\uc11c \uc5ec\uae30\uae4c\uc9c0\uc694?"},
        {L"You beat the cradle by a mile.",L"\uace4\ub3cc\ub77c\ubcf4\ub2e4 \ud6e8\uc52c \ube60\ub974\ub124\uc694."},
        {L"I'll send my flask over with you.",L"\ubcf4\uc628\ubcd1\ub3c4 \uac00\ub294 \uae38\uc5d0 \uc880 \ubd80\ud0c1\ud574\uc694."},
        {L"There's a board just under you.",L"\ubc14\ub85c \ubc11\uc5d0 \ubc1c\ud310 \uc788\uc5b4\uc694."},
        {L"I can feel it hum through my boots.",L"\uc7a5\ud654 \ubc11\uc73c\ub85c\ub3c4 \uc904 \uc6b8\ub9ac\ub294 \uac8c \ub290\uaef4\uc838\uc694."},
    },
    { // gas
        {L"Come round here. You can see the trains.",L"\uc774\ub9ac \uc640 \ubd10\uc694. \uae30\ucc28 \ubcf4\uc5ec\uc694."},
        {L"Another floor since you left.",L"\ub2e4\ub140\uc628 \uc0ac\uc774\uc5d0 \ud55c \uce35 \ub354 \uc62c\ub77c\uc654\uc5b4\uc694."},
        {L"Same houses. Smaller gardens.",L"\uc9d1\uc740 \uadf8\ub300\ub860\ub370 \ub9c8\ub2f9\uc774 \uc791\uc544\uc84c\ub124."},
        {L"Mind the edge of the lid.",L"\ub69c\uaed1 \uac00\uc7a5\uc790\ub9ac \uc870\uc2ec\ud574\uc694."},
        {L"There's the six o'clock. Bit late.",L"\uc5ec\uc12f \uc2dc \uae30\ucc28\ub124. \uc880 \ub2a6\uc5c8\uad70."},
    },
    { // parcel
        {L"Keep your eye on his watch.",L"\uc800 \uc591\ubc18 \uc2dc\uacc4 \uc798 \ubd10\uc694."},
        {L"He starts it before I move.",L"\ub098 \uc6c0\uc9c1\uc774\uae30\ub3c4 \uc804\uc5d0 \ub20c\ub7ec\uc694."},
        {L"Right, I'll buy the teas.",L"\uc88b\uc544\uc694. \ucc28\ub294 \uc81c\uac00 \uc0b4\uac8c\uc694."},
        {L"Watch your heel on that rim.",L"\uac00\uc7a5\uc790\ub9ac\uc5d0 \ub4a4\uafc8\uce58 \uc870\uc2ec\ud574\uc694."},
        {L"We used to do this with a barrow.",L"\uc804\uc5d4 \uc190\uc218\ub808\ub85c \uc774\uac70 \ud588\uc5b4\uc694."},
    },
    { // electric
        {L"The meter's still going.",L"\uacc4\ub7c9\uae30\ub294 \uc544\uc9c1 \ub3c4\ub124\uc694."},
        {L"Give the last light a second.",L"\ub9c8\uc9c0\ub9c9 \ubd88 \ub4e4\uc5b4\uc62c \ub54c\uae4c\uc9c0 \uc7a0\uae50\ub9cc\uc694."},
        {L"There goes my other glove.",L"\ub098\uba38\uc9c0 \uc7a5\uac11\ub3c4 \ub0a0\uc544\uac14\ub124."},
        {L"Mind your head under the switch.",L"\uc2a4\uc704\uce58 \ubc11\uc5d0\uc11c \uba38\ub9ac \uc870\uc2ec\ud574\uc694."},
        {L"We got the bridge second hand.",L"\uc800 \ub2e4\ub9ac \uc911\uace0\ub85c \ub4e4\uc5ec\uc654\uc5b4\uc694."},
    },
    { // stoker
        {L"Right. Count the windows on the way up.",L"\uc790, \uc62c\ub77c\uac00\uba74\uc11c \ucc3d\ubb38 \uc138 \ubd10\uc694."},
        {L"I make it eleven.",L"\ub0b4\uac00 \uc138 \ubcf4\ub2c8 \uc5f4\ud558\ub098\uc608\uc694."},
        {L"All right, the little one counts.",L"\uc54c\uaca0\uc5b4\uc694. \uc791\uc740 \uac83\ub3c4 \uccd0\uc694."},
        {L"Wait till the cage is level.",L"\ubc1c\ud310 \ub192\uc774 \ub9de\uc744 \ub54c\uae4c\uc9c0 \uae30\ub2e4\ub824\uc694."},
        {L"That's the day shift's tea.",L"\uc800\uac74 \uc8fc\uac04\uc870 \ucc28\uc608\uc694."},
    },
    { // ash
        {L"That's one way to empty your pockets.",L"\uc8fc\uba38\ub2c8\uac00 \ub9d0\ub054\ud788 \ube44\uaca0\ub124\uc694."},
        {L"I'll have to turn the hose on you.",L"\uc774\uc820 \ud638\uc2a4\ub85c \uc53b\uaca8 \ub4dc\ub824\uc57c\uaca0\ub124."},
        {L"I can see where you've been.",L"\uc5b4\ub514 \ub2e4\ub140\uc654\ub294\uc9c0 \ub2e4 \ubcf4\uc5ec\uc694."},
        {L"Mind the corner of the wagon.",L"\uc218\ub808 \ubaa8\uc11c\ub9ac \uc870\uc2ec\ud574\uc694."},
        {L"Every Friday I wash that step.",L"\uae08\uc694\uc77c\ub9c8\ub2e4 \uc800 \uacc4\ub2e8 \ub2e6\uc544\uc694."},
    },
    { // laundry
        {L"I put two socks in.",L"\uc591\ub9d0 \ub450 \uc9dd \ub123\uc5c8\ub294\ub370."},
        {L"Back in the wash already?",L"\ubc8c\uc368 \ub610 \ube68\ub7ec \uc654\uc5b4\uc694?"},
        {L"I'll do you with the darks.",L"\uc0c9\uae54 \uc637\uc774\ub791 \uac19\uc774 \ube68\uc544 \ub4dc\ub9b4\uac8c\uc694."},
        {L"A bit to your left for the basket.",L"\ubc14\uad6c\ub2c8\ub294 \uc67c\ucabd\uc73c\ub85c \uc870\uae08\ub9cc \ub354\uc694."},
        {L"Pin the corners or it's off to sea.",L"\uadc0\ud241\uc774 \uc9d1\uc5b4 \ub194\uc694. \ubc14\ub2e4\uae4c\uc9c0 \ub0a0\uc544\uac00\uc694."},
    },
    { // keeper
        {L"That's the best save this week.",L"\uc774\ubc88 \uc8fc\uc5d0 \uc81c\uc77c \uc798 \ub9c9\uc558\uc5b4\uc694."},
        {L"Same corner twice. Brave.",L"\uac19\uc740 \uad6c\uc11d\uc73c\ub85c \ub450 \ubc88\uc774\ub77c\ub2c8. \ubc30\uc9f1 \uc88b\ub124."},
        {L"Any plans for Saturday?",L"\ud1a0\uc694\uc77c\uc5d0 \ubb50 \ud558\uc138\uc694?"},
        {L"Mind the new bit of turf.",L"\uc0c8\ub85c \uc2ec\uc740 \uc794\ub514 \uc870\uc2ec\ud574\uc694."},
        {L"I wondered where my scarf went.",L"\ub0b4 \ubaa9\ub3c4\ub9ac\uac00 \uc5b4\ub528\ub098 \ud588\ub354\ub2c8."},
    },
    { // knitter
        {L"She's been saving you a place.",L"\uc800 \uc591\ubc18\uc774 \uc790\ub9ac \ub9e1\uc544 \ub1a8\uc5b4\uc694."},
        {L"I lose my place every time you go round.",L"\ud55c \ubc14\ud034 \ub3cc \ub54c\ub9c8\ub2e4 \uc5b4\ub514\uae4c\uc9c0 \uc77d\uc5c8\ub098 \uae4c\uba39\uc5b4\uc694."},
        {L"I've read that line three times.",L"\uac19\uc740 \uc904\ub9cc \uc138 \ubc88 \uc77d\uc5c8\uc5b4\uc694."},
        {L"Steady, give yourself a minute.",L"\ucc9c\ucc9c\ud788\uc694. \uc7a0\uae50 \uc26c\uc5c8\ub2e4 \ud574\uc694."},
        {L"I can just about read by that lamp.",L"\uc800 \uac00\ub85c\ub4f1\uc774\uba74 \uaca8\uc6b0 \uc77d\uc744 \ub9cc\ud574\uc694."},
    },
    { // tubs
        {L"You count that side. I'll do this one.",L"\uadf8\ucabd \uc138\uc138\uc694. \uc5ec\uae34 \uc81c\uac00 \uc140\uac8c\uc694."},
        {L"Are we counting the broken one?",L"\uae68\uc9c4 \uac83\ub3c4 \uc138\ub294 \uac70\uc608\uc694?"},
        {L"He always forgets the top one.",L"\uc800 \uc591\ubc18\uc740 \uaf2d \ub9e8 \uc704\uc5d0 \uac78 \ube7c\uba39\uc5b4\uc694."},
        {L"Best let it come to you.",L"\uadf8\ub0e5 \uae30\ub2e4\ub9ac\uba74 \uc774\ub9ac \uc640\uc694."},
        {L"Four seconds up. All day down.",L"\uc62c\ub77c\uac08 \ub550 \uc0ac \ucd08, \ub0b4\ub824\uc62c \ub550 \ud558\ub8e8 \uc885\uc77c."},
    },
    { // court
        {L"You're just in time for my stop.",L"\ub9c8\uce68 \ub0b4\ub9b4 \ub54c\uac00 \ub410\ub124\uc694."},
        {L"Missed it again.",L"\ub610 \uc9c0\ub098\ucce4\ub124."},
        {L"I'm going to have to walk home.",L"\uc9d1\uae4c\uc9c0 \uac78\uc5b4\uac00\uc57c\uaca0\uc5b4\uc694."},
        {L"Keep your feet clear of the edge.",L"\ubc1c\uc774 \ub05d\uc5d0 \uc548 \ub2ff\uac8c \ud574\uc694."},
        {L"I can see my own front door every turn.",L"\ud55c \ubc14\ud034 \ub3cc \ub54c\ub9c8\ub2e4 \uc6b0\ub9ac \uc9d1 \ud604\uad00\uc774 \ubcf4\uc5ec\uc694."},
    },
    { // paint
        {L"I did that bit on Tuesday.",L"\uac70\uae34 \ud654\uc694\uc77c\uc5d0 \uce60\ud588\uc5b4\uc694."},
        {L"Mind the bit that looks dry.",L"\ub9d0\ub77c \ubcf4\uc774\ub294 \ucabd \uc870\uc2ec\ud574\uc694."},
        {L"Another coat, then.",L"\uadf8\ub7fc \ud55c \ubc88 \ub354 \uce60\ud574\uc57c\uaca0\ub124."},
        {L"There's a board to your right.",L"\uc624\ub978\ucabd\uc5d0 \ubc1c\ud310 \uc788\uc5b4\uc694."},
        {L"You can see the sea through the boards.",L"\ub110\ube64\uc9c0 \uc0ac\uc774\ub85c \ubc14\ub2e4\uac00 \ubcf4\uc5ec\uc694."},
    },
    { // tin
        {L"See if he's got my brush up there.",L"\uc704\uc5d0 \uc800 \uc591\ubc18\uc774 \ub0b4 \ubd93 \uac16\uace0 \uc788\ub098 \ubd10 \uc918\uc694."},
        {L"I had three brushes at dinner.",L"\uc810\uc2ec\ub550 \ubd93\uc774 \uc138 \uac1c\uc600\ub294\ub370."},
        {L"He can keep it now.",L"\uc774\uc820 \uadf8\ub0e5 \uac00\uc9c0\ub77c \uadf8\ub798\uc694."},
        {L"Mind the tin by your foot.",L"\ubc1c\ubc11\uc5d0 \uae61\ud1b5 \uc870\uc2ec\ud574\uc694."},
        {L"That's the tea tin.",L"\uadf8\uac74 \ucc3b\uc78e \ud1b5\uc774\uc5d0\uc694."},
    },
    { // barrier
        {L"It does say closed.",L"\ubd84\uba85\ud788 \ub2eb\uc558\ub2e4\uace0 \uc4f0\uc5ec \uc788\ub294\ub370."},
        {L"That used to cost sixpence.",L"\uc804\uc5d4 \uc800\uac70 \ud55c \ubc88\uc5d0 \uc721 \ud39c\uc2a4\uc600\uc5b4\uc694."},
        {L"I'll wait down here.",L"\uc804 \uc5ec\uae30\uc11c \uae30\ub2e4\ub9b4\ub798\uc694."},
        {L"Oh, easy there. No hurry.",L"\uc544\uc774\uace0, \uc0b4\uc0b4 \ud574\uc694. \uae09\ud560 \uac70 \uc5c6\uc5b4\uc694."},
        {L"They've painted round the padlock.",L"\uc790\ubb3c\uc1e0\ub9cc \uc3d9 \ube7c\uace0 \uce60\ud588\ub124."},
    },
    { // linen
        {L"And I just folded those.",L"\ubc29\uae08 \ub2e4 \uac30\ub294\ub370."},
        {L"Same room as last time?",L"\uc9c0\ub09c\ubc88\uc774\ub791 \uac19\uc740 \ubc29\uc774\uc138\uc694?"},
        {L"I'll leave the corners out for you.",L"\ubaa8\uc11c\ub9ac\ub294 \uc548 \uc811\uace0 \ub458\uac8c\uc694."},
        {L"Watch the wicker, it catches.",L"\uace0\ub9ac\ubc84\ub4e4\uc5d0 \uc637 \uac78\ub824\uc694. \uc870\uc2ec\ud574\uc694."},
        {L"Two hundred pillowcases and one sock.",L"\ubca0\uac2f\uc787 \uc774\ubc31 \uc7a5\uc5d0 \uc591\ub9d0 \ud55c \uc9dd."},
    },
    { // hotel
        {L"Straight up for the sea view?",L"\ubc14\ub2e4 \ubcf4\ub7ec \ubc14\ub85c \uc62c\ub77c\uac00\uc138\uc694?"},
        {L"No, the umbrella came on its own.",L"\uc544\ub1e8, \uc6b0\uc0b0\uc740 \ud63c\uc790 \uc654\uc5b4\uc694."},
        {L"I'll put it on your bill.",L"\uc219\ubc15\ube44\uc5d0 \ub2ec\uc544 \ub458\uac8c\uc694."},
        {L"Stand clear of the doors, please.",L"\ubb38\uc5d0\uc11c \uc880 \ub5a8\uc5b4\uc838 \uc8fc\uc138\uc694."},
        {L"The stairs have a better carpet.",L"\uce74\ud3ab\uc740 \uacc4\ub2e8 \ucabd\uc774 \ub354 \uc88b\uc544\uc694."},
    },
    { // tea
        {L"That's it. Both look this way.",L"\ub410\uc5b4\uc694. \ub450 \ubd84 \ub2e4 \uc774\ucabd \ubcf4\uc138\uc694."},
        {L"I've got the backs of your heads.",L"\ub450 \ubd84 \ub2e4 \ub4a4\ud1b5\uc218\ub9cc \ub098\uc654\ub124."},
        {L"I'll turn round with you this time.",L"\uc774\ubc88\uc5d4 \uc800\ub3c4 \uac19\uc774 \ub3cc\uac8c\uc694."},
        {L"Never mind the picture. Are you all right?",L"\uc0ac\uc9c4\uc740 \ub410\uc5b4\uc694. \uad1c\ucc2e\uc544\uc694?"},
        {L"I've left the lens cap on.",L"\ub69c\uaed1\uc744 \uc548 \uc5f4\uc5c8\ub124\uc694."},
    },
    { // brush
        {L"Race you to the kettle.",L"\ub204\uac00 \uba3c\uc800 \uc8fc\uc804\uc790\uae4c\uc9c0 \uac00\ub098 \ud574\uc694."},
        {L"You took the short way.",L"\uc9c0\ub984\uae38\ub85c \uac00\uc168\ub124."},
        {L"Right. Two sugars, is it?",L"\uadf8\ub7fc \uc124\ud0d5 \ub450 \uc21f\uac08\uc774\uc8e0?"},
        {L"Here, mind that wet bit.",L"\uac70\uae30 \uc544\uc9c1 \ub35c \ub9d0\ub790\uc5b4\uc694."},
        {L"They said one coat.",L"\ud55c \ubc88\ub9cc \uce60\ud558\uba74 \ub41c\ub314\ub294\ub370."},
    },
    { // park
        {L"Wave when you see him.",L"\uc800 \uc591\ubc18 \ubcf4\uc774\uba74 \uc190 \ud754\ub4e4\uc5b4\uc694."},
        {L"He's still winding it on.",L"\uc544\uc9c1\ub3c4 \ud544\ub984 \uac10\uace0 \uc788\ub124\uc694."},
        {L"This is our silver wedding, you know.",L"\uc6b0\ub9ac \uc624\ub298 \uc740\ud63c\uc2dd\uc774\uc5d0\uc694."},
        {L"Steady, there's a handle here.",L"\ucc9c\ucc9c\ud788\uc694. \uc5ec\uae30 \uc190\uc7a1\uc774 \uc788\uc5b4\uc694."},
        {L"He bought that camera for the honeymoon.",L"\uc2e0\ud63c\uc5ec\ud589 \uac04\ub2e4\uace0 \uc0b0 \uc0ac\uc9c4\uae30\uc608\uc694."},
    },
};
static_assert(sizeof lines / sizeof *lines==Count);
struct Player {
    Person body{};
    int row=-1, count=0, seen=-1000, spoke=-10000, recoil=0;
    float shift=0,way=0,side=0,back=0;
    Act avoid=ActStepBack;
    int touched=-1000, said[5]={-10000,-10000,-10000,-10000,-10000};
    bool live=false, bound=false, fixed=false;
    P home;
};
Player cast[Count];
int nearby[Count], howMany;
walkers::Scene::Still still[32+Count];
minds::Shun loading[5];
int stations;
int ticks, hush, speaker=-1, word, until, last=-10000, began;
unsigned spoken;
Find find;
Clip recording;
P her;
bool night;
toys::Table machines;
bool fits(P p,float y) {
    return std::abs(p.y-y)<35 && cityphys::space(p.x,y+4,p.z,815,137);
}
bool anchor(Player& a,const Post& p) {
    P q=p.place;
    auto f=cityphys::under(q.x,q.y,q.z,55,22);
    if (!fits(q,f.y) || f.matter==cityphys::WATER) return false;
    q.y=f.y;
    a.home=q;
    return true;
}
void face(PersonState& q,P p) {
    q.flags|=PersonLooks;
    q.look[0]=p.x; q.look[1]=p.y+590; q.look[2]=p.z;
}
void put(PersonState& q,P p) { q.p[0]=p.x; q.p[1]=p.y; q.p[2]=p.z; }
bool sight(P from,P to) {
    float a[]={from.x,from.y+643,from.z}, b[]={to.x,to.y+520,to.z};
    return !cityphys::ray(a,b,cityphys::SEE_FIXED).hit;
}
void pose(int i,const walkers::Scene& s);
void listen(const walkers::Scene& s);
bool ride(int i,Player& a,PersonState& q,P& base,float phase);
}
void open(const toys::Table& table) {
    machines=table;
    stations=0;
    // Working ends of cranes, at street level. Use moving obstacles so that
    // passers-by give them room without closing a road or a doorway.
    for (size_t j=0;j<table.count && stations<5;++j) {
        const auto& m=table.row[j];
        int point=0;
        float radius=1.85f;
        if (!std::strcmp(m.name,"dq_hook")) point=1;
        else if (!std::strcmp(m.name,"dq_box")) radius=3.4f;
        else if (std::strcmp(m.name,"dq_forks") && std::strcmp(m.name,"dq_mail") && std::strcmp(m.name,"st_builders")) continue;
        const auto* at=table.point[m.first+point].p;
        loading[stations++]={at[0],at[2],radius*M,true};
    }
    ticks=hush=until=howMany=0; last=-10000; speaker=-1;
    for (int i=0;i<Count;++i) {
        auto& a=cast[i];
        a={};
        const auto& p=posts[i];
        if (p.age<18) continue;
        for (size_t j=0;j<table.count;++j) {
            const auto& m=table.row[j];
            if (std::strcmp(m.name,p.toy)) continue;
            a.fixed=p.place.x!=0;
            if (!a.fixed && m.kind!=toys::LIFT && m.kind!=toys::SPIN) break;
            if (a.fixed) {
                bool found=false;
                for (unsigned k=0;k<m.count;++k) {
                    const float* v=table.point[m.first+k].p;
                    if (far2(p.watch,{v[0],v[1],v[2]})<square(15*M)) found=true;
                }
                if (!found) break;
            }
            a.row=int(j);
            break;
        }
    }
}
namespace {
// Feet in the machine's own frame. The hoists really stop, a rider on
// the turntable really can speed it up, and the gas bell keeps its own hours.
bool ride(int i,Player& a,PersonState& q,P& base,float phase) {
    P deck;
    float yaw;
    if (!toys::deck(a.row,deck,yaw)) return false;
    const auto& m=machines.row[a.row];
    const float up=deck.y-machines.point[m.first].p[1];
    const float rise=a.live?deck.y-a.body.now.p[1]:0;
    float side=.4f,along=.18f,turn=pi;
    int mate=-1;
    switch (i) {
    case Stone: // Beat the winch man's count without spilling the mug.
        mate=Winch; side=-.37f; along=.4f;
        q.act=rise>0?ActGlass:up>26*M?ActCheer:rise<0?ActDrink:ActWatch;
        break;
    case Hops: // The empties go downhill while he goes up.
        mate=Dray; side=.37f; along=-.39f; turn=0;
        q.act=rise>0?ActLookUp:up>16*M?ActTipCap:rise<0?ActPoint:ActLaughLow;
        break;
    case Cage: // The yard in one photograph, between the frames.
        mate=Boxes; side=-.62f; along=1.75f; turn=0;
        q.act=rise>0?ActWave:up>11*M?(phase<14?ActPhoto:ActLookRound):ActWatch;
        break;
    case Lock: // Walk against the turn of the bridge, then let it carry him.
    case Parcel: { // A porter runs a lap for ten pence. His mate keeps time.
        mate=i==Lock?Tide:Porter;
        const float radius=i==Lock?2.14f:1.53f;
        const Act gait=i==Lock?ActWalk:ActRun;
        const bool racing=ticks>=hush && !a.recoil && !a.shift && phase<(i==Lock?8.f:5.f) && far2(her,deck)>square(3.7f*M);
        if (racing) {
            const float step=people_pace(a.body.look,gait)*dt;
            a.way=std::remainder(a.way-step/radius,2*pi);
            q.walked+=step;
        }
        side=radius*std::sin(a.way); along=radius*std::cos(a.way);
        turn=a.way-pi*.5f;
        q.act=racing?gait:phase<10?ActWinded:phase<15?ActLaughLow:ActWatch;
        break;
    }
    case Gas: { // The afternoon mile around the rising lid.
        const float radius=11.3f;
        const bool running=ticks>=hush && !a.recoil && !a.shift && phase<19 && (!a.live || far2(feet(a.body.now),her)>square(2.7f*M));
        if (running) {
            const float step=people_pace(a.body.look,ActRun)*dt;
            a.way=std::remainder(a.way+step/radius,2*pi);
            q.walked+=step;
        }
        side=radius*std::sin(a.way); along=radius*std::cos(a.way);
        turn=a.way+pi*.5f;
        q.act=running?ActRun:phase<22?ActWinded:ActPhoto;
        break;
    }
    case Tubs: // Count the windows going up. Dispute the total coming down.
        mate=Stoker; side=.49f; along=-.46f; turn=pi*.5f;
        q.act=rise>0?ActFrontCount:rise<0?ActNo:up>12*M?ActWave:ActShrug;
        break;
    case Court: // Always one stop late. Her friend pretends not to notice.
        mate=Knitter; side=.68f; along=.68f; turn=pi*.25f;
        q.act=std::cos(yaw)>.75f?ActHalt:std::cos(yaw)<-.55f?ActLaugh:ActLookRound;
        break;
    case Brush: // The painter's dash for the kettle, up against his mate's watch.
        mate=Tin; side=.35f; along=.46f; turn=pi*.5f;
        q.act=rise>0?ActWatch:up>9*M?ActCheer:rise<0?ActBrushSleeve:ActDrink;
        break;
    case Park: // A silver wedding portrait. Wave only while facing the lens.
        mate=Tea; side=.28f; along=.77f; turn=pi/9; // handles start at -25 degrees
        q.act=std::sin(yaw+turn)<-.55f?ActWave:ActLaughLow;
        break;
    default: return false;
    }
    base=offset(deck,yaw,side,along);
    q.yaw=std::remainder(yaw+turn,2*pi);
    if (mate>=0 && cast[mate].live && far2(base,cast[mate].home)<square(9*M))
        face(q,cast[mate].home);
    if (a.live) {
        const auto was=feet(a.body.now);
        q.rides[0]=a.body.now.rides[0]+base.x-was.x;
        q.rides[1]=a.body.now.rides[1]+base.z-was.z;
    }
    return true;
}
void audience(int i,PersonState& q) {
    int mate=-1;
    switch (i) {
    case Winch: mate=Stone; break;
    case Dray: mate=Hops; break;
    case Boxes: mate=Cage; break;
    case Tide: mate=Lock; break;
    case Porter: mate=Parcel; break;
    case Stoker: mate=Tubs; break;
    case Knitter: mate=Court; break;
    case Tin: mate=Brush; break;
    case Tea: mate=Park; break;
    default: return;
    }
    if (!cast[mate].live) return;
    const auto& one=cast[mate].body.now;
    const auto at=feet(one);
    if (far2(at,posts[i].place)>square(13*M)) return;
    face(q,at); q.signs=0;
    if (i==Porter) q.act=one.act==ActRun?ActWatch:one.act==ActWinded?ActClap:one.act==ActLaughLow?ActPay:ActWait;
    if (i==Winch && one.act==ActGlass) q.act=ActFrontCount;
    if (i==Tin && one.act==ActWatch) q.act=ActWristwatch;
    if (i==Boxes && one.act==ActWave) q.act=ActWave;
    if (i==Stoker && one.act==ActNo) q.act=ActYes;
    if (i==Knitter && one.act==ActHalt) q.act=ActLaughLow;
    if (i==Tea) q.act=one.act==ActWave?ActPhoto:ActThink;
}
// Threats are predicted at the height of the deck. No push back on the player.
// Follow the crowd's step clip and take the short walk back when she is past.
void choose(Player& a,P base,float yaw,float x,float z) {
    a.back=a.side=0;
    float best=square(x)+square(z);
    for (int dir=-1;dir<=1;++dir) {
        const float side=dir*.65f,back=dir?0.f:.48f;
        const P end=offset(base,yaw,side,-back);
        const float d=square(end.x-base.x-x)+square(end.z-base.z-z);
        if (d<=best) continue;
        const P middle=offset(base,yaw,side*.5f,-back*.5f);
        if (!fits(end,cityphys::under(end.x,end.y,end.z,55,20).y) ||
            !fits(middle,cityphys::under(middle.x,middle.y,middle.z,55,20).y)) continue;
        bool clear=true;
        for (const auto& other:cast)
            if (&other!=&a && other.live && far2(end,feet(other.body.now))<square(.78f*M)) clear=false;
        if (!clear) continue;
        best=d; a.side=side; a.back=back;
        a.avoid=dir<0?ActAsideLeft:dir>0?ActAsideRight:ActStepBack;
    }
}
void give(Player& a,PersonState& q,P base,const walkers::Scene& s) {
    const float x=her.x-base.x,z=her.z-base.z;
    const float t=std::clamp(-(x*s.pvx+z*s.pvz)/(1+square(s.pvx)+square(s.pvz)),0.f,.62f);
    const bool close=s.person && her.y>base.y-435 && her.y<base.y+1360 &&
        square(x+s.pvx*t)+square(z+s.pvz*t)<square((a.shift>0?1.23f:.92f)*M);
    if (close) a.recoil=24;
    else if (a.recoil>0) --a.recoil;
    if (!a.recoil && !a.shift) return;
    if (a.fixed && !a.shift) choose(a,base,q.yaw,x+s.pvx*t,z+s.pvz*t);
    const float prev=a.shift;
    const float duration=(std::max)(.3f,people_lasts(a.body.look,a.avoid));
    a.shift=std::clamp(a.shift+(a.recoil?dt:-dt*.8f),0.f,duration);
    if (a.fixed && (a.side || a.back)) {
        const Went now=people_went(a.body.look,a.avoid,a.shift),end=people_went(a.body.look,a.avoid,duration);
        const float all=std::hypot(end.ahead,end.right);
        const float scale=all>.02f?(std::min)(1.f,std::hypot(now.ahead,now.right)/all):a.shift/duration;
        P at=offset(base,q.yaw,a.side*scale,-a.back*scale);
        const auto g=cityphys::under(at.x,at.y,at.z,55,20);
        if (fits(at,g.y)) { at.y=g.y; put(q,at); }
        if (a.shift>prev) q.act=a.avoid;
        else if (a.shift<prev) {
            q.walked+=std::sqrt(far2(feet(q),feet(a.body.now)))/M;
            q.act=a.side>0?ActAsideLeft:a.side<0?ActAsideRight:ActWalk;
        } else q.act=ActLetsThrough;
    } else {
        // No backward step off a moving board.
        q.act=ActLetsThrough;
        q.turned=95;
    }
    q.signs=0;
    face(q,her);
}
void pose(int i,const walkers::Scene& s) {
    auto& a=cast[i];
    const auto& p=posts[i];
    auto& b=a.body;
    const unsigned seed=0x736100u+i*733u;
    if (!a.live) {
        b.look=uint16_t(people_look(p.dress,seed));
        b.wears=people_wears(b.look,seed+11);
        a.shift=0; a.recoil=0;
    }
    PersonState q{};
    q.walked=b.now.walked;
    q.manner=p.age>=62?MannerOld:MannerPlain;
    float phase=std::fmod((ticks%54000)*dt+i*7.21f,27.f+float(i%5));
    const bool lunch=p.from==7 && s.hour>=11.6f+.25f*(i%4) && s.hour<12.f+.25f*(i%4);
    q.act=lunch?ActDrink:phase<16?p.work:phase<21?p.rest:ActWait;
    P base=a.home;
    q.yaw=std::atan2(p.watch.x-base.x,p.watch.z-base.z);
    if (a.fixed) {
        face(q,p.watch);
        q.signs=SignAway;
        if (!lunch) audience(i,q);
    } else {
        if (!ride(i,a,q,base,phase)) { a.live=false; return; }
    }
    put(q,base);
    if (ticks-a.seen<85 || (i==speaker && ticks<until)) {
        face(q,her); q.signs=0;
        q.mien=word==3?MienSurprise:MienJoy; q.felt=195;
        if (i==speaker && ticks<until) {
            if (recording.clip<0) q.flags|=PersonSpeaks;
            else if (const int k=int((ticks-began)*dt*50); k<recording.samples) { // a value for every fiftieth of a second
                q.flags|=PersonSpeaks;
                q.loud=(std::max)(uint8_t(4),recording.curve[k]);
            }
            if (q.act!=ActRun && q.act!=ActWalk) q.act=word==3?ActCalm:word==2?ActLaughLow:word==1?ActClap:ActTalkRelaxed;
        }
    }
    if (ticks<hush) q.act=ActFrozen;
    give(a,q,base,s);
    if (q.act==ActDrink || q.act==ActGlass) q.flags|=PersonMug;
    if (!a.live || q.act!=b.now.act || q.manner!=b.now.manner) {
        b.before=a.live?b.now.act:q.act;
        b.before_manner=a.live?b.now.manner:q.manner;
        q.since=a.live?0.f:float(i%6);
    } else q.since=b.now.since+dt;
    b.was=a.live && far2(feet(b.now),feet(q))<square(400)?b.now:q;
    b.now=q;
    a.live=true;
    nearby[howMany++]=i;
}
}
bool adult(unsigned citizen) {
    const auto* book=life_book();
    return book && book->age(citizen)>=18;
}
const minds::Shun* clearances(int& count) {
    const auto* avoid=minds::shunned(count);
    static minds::Shun both[12]; // walkers' kShun. Alarms always come first.
    int n=count;
    for (int j=0;j<stations && n<12;++j) {
        const auto& a=loading[j];
        if (square(a.x-her.x)+square(a.z-her.z)>square(80*M)) continue;
        if (n==count && n) std::copy_n(avoid,n,both);
        both[n++]=a;
    }
    if (n==count) return avoid;
    count=n;
    return both;
}
void gather(walkers::Scene& s,float feetY) {
    ++ticks;
    howMany=0;
    her={s.x,feetY,s.z};
    night=s.hour>=19 || s.hour<6;
    if (!machines.count || !people_ready()) return;
    if (outcry::crowd().near_>.05f || outcry::caption()) { hush=ticks+1200; until=0; }
    int n=(std::min)(32,s.stills);
    if (n) std::copy_n(s.still,n,still);
    for (int i=0;i<Count;++i) {
        auto& a=cast[i];
        const auto& p=posts[i];
        if (a.row<0 || s.hour<p.from || s.hour>=p.to) { a.live=false; continue; }
        P from=p.place;
        float angle;
        if (!a.fixed && !toys::deck(a.row,from,angle)) { a.live=false; continue; }
        if (square(from.x-s.ex)+square(from.z-s.ez)>square(56*M)) { a.live=false; continue; }
        if (a.fixed && !a.bound) {
            if (!anchor(a,p)) { a.row=-1; continue; }
            a.bound=true;
        }
        pose(i,s);
        if (!a.live) continue;
        const auto q=feet(a.body.now);
        if (std::abs(q.y-cityphys::ground(q.x,q.y,q.z))<180) still[n++]={q.x,q.z};
    }
    s.still=still; s.stills=n;
    listen(s);
}
namespace {
bool matches(int i,int row) {
    if (row==cast[i].row) return true;
    if (row<0) return i==Flags || i==Wire;
    const char* key=machines.row[row].name;
    switch (i) {
    case Driver: return !std::strcmp(key,"dq_hook") || !std::strcmp(key,"dq_high_hook");
    case Dray: return !std::strcmp(key,"old_empties");
    case Shovel: return !std::strcmp(key,"dq_spout");
    case Sorting: return !std::strcmp(key,"st_nightmail");
    case Ash: return !std::strcmp(key,"weir_ash");
    case Paint: return !std::strcmp(key,"sea_scaffold");
    case Barrier: return !std::strcmp(key,"sea_dust") || !std::strcmp(key,"sea_brake");
    default: return false;
    }
}
const char* const names[]={
    "mason","winch","green","flags","dray","nightbell","stone","hops",
    "driver","banksman","clerk","shovel","boxes","tide","cage","lock",
    "fitter","rigger","porter","sorting","stage","wire","gas","parcel",
    "electric","stoker","ash","laundry","keeper","knitter","tubs","court",
    "paint","tin","barrier","linen","hotel","tea","brush","park"
};
static_assert(sizeof names/sizeof *names==Count);
void say(int i,int line) {
    static const char* const when[]={"first","again","regular","miss","aside"};
    char group[48];
    std::snprintf(group,sizeof group,"jf_%s_%s",names[i],when[line]);
    recording=find?find(group,unsigned(ticks)*2654435761u):Clip{};
    speaker=i; word=line; last=began=ticks; ++spoken;
    until=ticks+(recording.clip>=0?int(recording.seconds*30)+24:99);
    cast[i].said[line]=cast[i].spoke=cast[i].seen=ticks;
}
void witness(int row,P where,bool missed) {
    if (ticks<hush || !hum::setting.load()) return;
    int best=-1, line=-1;
    float score=1e12f;
    for (int k=0;k<howMany;++k) {
        const int i=nearby[k];
        auto& a=cast[i];
        if (!missed && !matches(i,row)) continue;
        P at=feet(a.body.now);
        float d=far2(at,where);
        if (d>square((missed?6.5f:10.f)*M)) continue;
        if (missed && far2(where,a.fixed?posts[i].watch:at)>square(4*M)) continue;
        if (ticks-a.touched<45) { a.touched=ticks; continue; }
        if (!sight(at,where)) continue;
        a.seen=a.touched=ticks;
        if (ticks-a.spoke<120) continue;
        int choice=missed?3:(std::min)(2,a.count);
        if (!missed && night && !a.count && ticks-a.said[4]>=7200) choice=4;
        if (!missed && choice==2 && a.said[2]>a.said[1]) choice=1;
        if (ticks-a.said[choice]<7200) continue;
        d+=a.fixed?0:square(2.5f*M);
        if (d<score) { score=d; best=i; line=choice; }
    }
    if (best<0 || ticks-last<120) return;
    if (!missed) ++cast[best].count;
    say(best,line);
}
void listen(const walkers::Scene& s) {
    if (!howMany || !s.person || ticks<hush || !hum::setting.load()) return;
    if (climb::now().kind==climb::Line) witness(-1,her,false);
    // Only an unhurried visitor hears an aside. Watchers never hail her on approach.
    if (ticks-last<420 || ticks%45 || square(s.pvx)+square(s.pvz)>square(.55f*M)) return;
    for (int k=0;k<howMany;++k) {
        const int i=nearby[k];
        auto& a=cast[i];
        if ((a.said[4]>=0 && ticks-a.said[4]<10800) || ticks-a.spoke<1800 || ticks-a.seen<150) continue;
        if (a.body.now.act==ActRun || a.body.now.act==ActWalk) continue;
        const P p=feet(a.body.now);
        if (far2(p,her)>square(4*M) || (p.x-her.x)*s.lx+(p.z-her.z)*s.lz<0 || !sight(p,her)) continue;
        say(i,4);
        return;
    }
}
}
void contact(const toys::Tick& t) {
    static int fall=-100, good=-100;
    if (!howMany) { fall=good=-100; return; }
    if (t.row>=0 && size_t(t.row)<machines.count) {
        good=ticks; fall=-100;
        witness(t.row,t.p,false);
    } else if (t.air) {
        if (t.v.y< -78) fall=ticks;
    } else {
        if (ticks>=fall && ticks-fall<4 && ticks-good>12) witness(-2,t.p,true);
        fall=-100;
    }
}
void recordings(Find fn) {
    if (find==fn) return;
    find=fn; recording={}; until=0;
}
bool sounding(Voice& v) {
    if (recording.clip<0 || speaker<0 || ticks<hush || (ticks-began)*dt>=recording.seconds || !cast[speaker].live || !hum::setting.load()) return false;
    const P at=feet(cast[speaker].body.now);
    v={recording.clip,{at.x,at.y-690,at.z},spoken};
    return true;
}
const wchar_t* caption(bool ko) {
    if (hum::setting.load()) if (const auto* word_=snowball::caption(ko)) return word_; // JOY winter
    if (speaker<0 || ticks>=until || ticks<hush || !cast[speaker].live || !hum::setting.load()) return nullptr;
    const auto& line=lines[speaker][word];
    return ko?line.ko:line.en;
}
void join(std::vector<Person>& out) {
    for (int k=0;k<howMany && out.size()<kPeople;++k)
        out.push_back(cast[nearby[k]].body);
}
} } }
