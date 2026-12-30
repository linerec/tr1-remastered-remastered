// The people of Kingsmere (laras_home/city/people97.py makes them): up to kPeople bodies turned by the card, drawn with
// the city's own light. Whoever thinks for them hands over two states each and how far between them the picture is.
#pragma once
#include "city_gl.h"
#include <cstdint>

namespace trmod { namespace city {

constexpr unsigned kPeople = 2048;
// New ones only at the end. "Once": it runs from since = 0 for people_lasts() seconds and then stands or sits on by
// itself; everything else goes on.
enum Act : uint8_t {
    ActStand, ActWalk, ActHurry, ActRun, ActTalk, ActWait, ActSit, ActLean, ActEat, ActPhone, ActShop, ActPram, ActDog,
    ActLookUp, ActPoint, ActCower, ActFall, ActGetUp, ActListen, ActLaugh, ActRead, ActSmoke, ActBrowse, ActWork,
    ActSitRead, ActSitTalk, ActRail, ActFlee,
    // Standing, by feeling. ActTalk and ActListen take theirs from the manner; these say it whatever the manner is.
    ActTalkAngry, ActTalkNervous, ActTalkSad, ActTalkExcited, ActTalkRelaxed, ActTalkSure,
    ActHearAngry, ActHearNervous, ActHearSad, ActHearExcited, ActHearRelaxed, ActHearSure,
    ActYes, ActNo, ActShrug,                                // once
    ActThink, ActCalm,                                      // a hand at the chin; both hands: now, now
    ActLaughLow, ActLaughLoud, ActCheer, ActClap, ActWave,  // Wave: once
    ActCough, ActYawn, ActStretch, ActDustOff, ActLookRound, ActScratch, ActTouchFace,      // once
    ActPace,                                                // a step here, a step there: waiting, and not gladly
    // Hands on things: what they hold comes with the act.
    ActPapers, ActNote, ActHandOver, ActPhoto, ActDrink, ActGlass,      // Drink: lifts it now and then; Glass: holds it
    ActKnock, ActListenDoor, ActTryDoor, ActInvite,         // once: at a door before them; the hand that offers a seat
    ActCounter, ActServe, ActReach,         // busy on something 0.9 m high; giving over it; a hand out to a shelf
    // At a table, hands on it, and on a chair without one: hips as ActSit has them. Down and Up: once, see below.
    ActTable, ActTableTalk, ActTableHear, ActTableThink, ActTableNervous, ActTableYawn, ActTableDrink,
    ActChair, ActChairTalk, ActChairHear, ActChairThink, ActChairNervous, ActChairYawn, ActChairLaugh,
    ActSitDown, ActStandUp, ActTableDown, ActTableUp,
    ActDance,
    // For rooms. Pull: the right hand on a lever 1.3 m up, the left holds a glass; Wipe: over a board .9 m high; High:
    // both hands busy 1.3 m up, before them; HandsOn: both on something 1 m high; Stoop: over something low.
    ActPull, ActWipe, ActHigh, ActHandsOn, ActStoop,
    ActTableEat, ActKeys, ActChairStill,                    // with the fingers; both hands on .72 m; hardly moves
    ActGrief,                                               // hands before the face
    // Hit: once, and then they lie there. Grown-ups only: a child given one of these ducks (ActCower). Backwards;
    // forwards over the knees; down a wall behind them, .35 m off, to sit against it; off their feet, forwards. They
    // come to lie with the hips .9 m behind, 1.0 m, .2 m behind and 2.1 m ahead of where they stood.
    ActHitBack, ActHitFront, ActHitWall, ActHitSide,
    ActLieBack, ActLieFront, ActLieWall, ActLieSide,        // as these end: for whoever lay there before
    // Beside them. Down and Up: once. The one on the ground lies across, .55 m ahead.
    ActKneelDown, ActKneel, ActKneelUp,
    ActCover,                                               // once: lays a coat over them; then PersonCovered on them
    ActAghast,                                              // a hand at the mouth, or at the forehead
    // Walking by twos. Leads: the right arm round the shoulders of Led, who is .48 m to the right, level.
    ActLeads, ActLed,
    // Turns: once, bends to a child .5 m ahead and turns it round, while the child does Turned: about face on the spot,
    // people_went says how far round. Then they walk off, the child .42 m to the right, .1 ahead.
    ActTurnsChild, ActTurned, ActWithChild, ActChildAlong,
    // Beside somebody famous. DoubleTake, Nudge (the left elbow; the friend is .55 m to the left), ShyWave: once.
    ActDoubleTake, ActNudge, ActAskName, ActShyWave, ActPretend,    // paper and pen held out; the window, and a glance
    // Small signs, the ones that are seen a thousand times. Once: the watch, half a step back (people_went), a hand
    // raised a little for sorry, a breath, a nod. Whoever turns to go does Turned, and walks.
    ActWatch, ActStepBack, ActSorry, ActBreath, ActNod,
    ActFrozen,                                              // stands and does not believe it
    ActBackAway,                                            // slowly backwards: walked grows, they go against their yaw
    // Work on somebody. Tend: kneels, both hands busy on whoever lies .55 m ahead. Bear: walking, two by two, with a
    // stretcher between them; Fore walks 2.5 m ahead of Aft, who shows it (Hold: the same, standing).
    ActTend, ActBearFore, ActBearAft, ActHoldFore, ActHoldAft,
    ActHalt,                                                // once: a palm against whoever comes
    ActMoveOn,                                              // and off you go, there is nothing to see: a sweeping arm
    ActWriteDown,                                           // in a notebook, looking up now and then
    ActSign, ActPay,                                        // once: signs on something .9 m high; purse out, money over
    // By twos, once each, both begin together, facing each other: .80 m apart, .34 m apart.
    ActShakeHands, ActHug,
    ActTipCap, ActFright,                                   // once: a finger to the cap; a start of fright
    ActBrolly,                                              // once: puts an umbrella up; then the flag
    // Jobs. What they hold comes with them: a broom, a cloth, a guitar, a shovel. Bonnet: bent over an edge .85 m up.
    ActSweep, ActWindows, ActBusk, ActSnow, ActBonnet,
    ActTray, ActTrayStand,                                  // a tray on the left hand: walking; standing
    ActCoin,                                                // once: bends and drops a coin into something low
    ActWinded,                                              // out of breath: hands on the knees, or on the hips
    ActTrolley,                                             // walking, both hands on a bar .95 m high and .55 m ahead
    ActInCustody,                                           // walking, hands behind the back
    ActByTheArm,                                            // walking, a hand on the arm of who goes .46 m to the right
    // A crowd. Once each, people_went() says how far they get, up to Staggered. Half a step to that side, for somebody
    // who comes; pushed at the left arm, at the right one, from behind, at the chest: one step that catches it; run into:
    // two or three steps back. Then: looks back over that shoulder; shows the way, after you. Goes on: holds the bag close.
    ActAsideLeft, ActAsideRight, ActJostledLeft, ActJostledRight, ActJostledBack, ActJostledFront, ActStaggered,
    ActLooksAfterLeft, ActLooksAfterRight, ActLetsThrough, ActHoldsBag,
    // At the stations, in the order of deep_acts.py.
    ActFlowers, ActRehearse, ActLetter, ActComic, ActLunchBox, ActStrap,
    ActWhistle, ActDrowse, ActTouchGlass, ActFeedTicket, ActSuitcase, ActHangGlove,
    ActLightBulb, ActCountHeads, ActSortKeys, ActShutter, ActScarf, ActGatherPapers,
    ActDropChange, ActHum, ActTicket, ActTurnRing, ActNecktie, ActWarmCup,
    ActCrossword, ActKnit, ActParcel, ActCricket, ActTuckHair, ActPostcard,
    ActSpectacles, ActCamera, ActTieParcel, ActReceiver, ActStreetMap, ActFan,
    ActWarmHands, ActHeadphones, ActZipBag, ActInspectBoot, ActBrushSleeve, ActViolinCase,
    ActBread, ActLiftCap, ActWringCloth, ActLeanWall, ActSlump, ActWristwatch,
    ActTiptoe, ActSitFloor, ActBeg, ActGuitar, ActFiddle, ActAccordion,
    ActWeep,
    ActFrontChips, ActFrontCast, ActFrontPoint, ActFrontPhoto, ActFrontCount, ActFrontPaint, ActFrontHat,
    kActs
};
// How somebody walks, stands, waits, talks and listens; the other acts are the same for all.
enum Manner : uint8_t {
    MannerPlain, MannerBrisk, MannerTired, MannerLow, MannerCross, MannerMerry, MannerNervous, MannerDrunk,
    MannerLimping, MannerStrolling, MannerOld, kManners
};
// What people do at the sea, over and above the acts: PersonState::beach. `act` beside it says what the rest of the town takes
// it for (ActStand, ActSitFloor, ActKneel ...), so nothing else has to know these. Made by laras_home/city/beach_acts.py, in
// this order; a bank without them shows `act`. Kneels, sits, lies and swims: the ground says nothing to the feet.
enum Beach : uint8_t {
    BeachNone,
    BeachDig, BeachPat, BeachScoop, BeachSpade, BeachPaddle, BeachCold, BeachSplash, BeachHopWave, BeachThrow, BeachCatch,
    BeachKick, BeachBowl, BeachBat, BeachRacket, BeachKite, BeachTowel, BeachDry, BeachMallet, BeachUnfold, BeachIce,
    BeachSkim, BeachTelescope, BeachShade, BeachGust, BeachBreast, BeachCrawl, BeachTread, BeachFloat, BeachSitBack, BeachKnees,
    BeachRecline, BeachCrab, BeachDetector, BeachRow, BeachWinch, BeachHaul, BeachStrum, BeachBeckon,
    BeachAstride, BeachHorn, BeachHoist, BeachGaze, BeachCheer,     // a seat with the legs apart (the place is the seat); a cornet; a crane's hand; up at the sky
    // Winter, night and far off, in the order of folk_acts.py. Skating, the torch, the tray and the sack go along; the slip, the
    // vault, the cast, the toss and the yawn are once; down a chute the place is the ground he sits on.
    FolkSkate, FolkStride, FolkSlip, FolkChute, FolkVault, FolkTorch, FolkTray, FolkHose, FolkCast, FolkLampWork, FolkWaveFar,
    FolkToss, FolkDance, FolkYawn, FolkLookDown, FolkLowerRope, FolkSackRun,
    kBeach
};
// The face. The first are minds::Feeling + 1.
enum Mien : uint8_t {
    MienPlain, MienJoy, MienAnger, MienFear, MienSorrow, MienShame, MienPride, MienFondness, MienSurprise,
    MienTired, MienThought, MienPain, MienDisgust,
    // of two feelings at once: wonder and fear; hatred held back; envy behind a smile
    MienAwe, MienHatred, MienEnvy,
    MienPolite, MienTight, kMiens                           // a smile that does not reach the eyes; a tight mouth
};
// Beside any act that leaves the hands free: an umbrella up, shopping in both hands, a pram in front, a dog's lead in
// the right hand (the dog is somebody of kind "dog", .42 m to the right and .67 m ahead). ActShop, ActPram and ActDog
// are walking with one of these. Speaks: the mouth moves, by loud, or by a beat of its own when that is 0; the acts
// that talk do so anyway. Looks: head and eyes turn to look[], as far as a neck goes.
enum : uint8_t { PersonUmbrella = 1, PersonBags = 2, PersonPram = 4, PersonDog = 8, PersonSpeaks = 16,
    PersonLooks = 32,
    PersonMug = 64,         // what ActDrink, ActGlass and ActTableDrink hold, in the right hand, is a mug and no pint
    PersonCovered = 128 };  // whoever lies there has a coat over him

struct PersonState {
    float p[3];             // city units, the soles
    float yaw;              // turns from north to east, radians
    // metres gone since they were put there: the legs follow this, so shoes stay where they step
    float walked;
    float since;            // seconds in this act, or in this manner of it
    uint8_t act, flags;
    uint8_t manner;         // Manner
    uint8_t mien;           // Mien
    uint8_t felt;           // how much of that face, 0 to 255; it comes in .4 s and goes in 1.5 s by itself
    uint8_t chat = 0;
    uint8_t loud;           // of what is being said just now
    // How much of the manner, 1 to 255; 0 is all of it, too. Below 160 they do what everybody does and only bear
    // themselves that way: at 64 one sees it from three metres and not from ten.
    uint8_t bears;
    uint8_t signs;          // SignAway: with PersonLooks they look past that point, and at it only now and then
    float look[3];          // city units: what to look at, if PersonLooks
    // Over whatever they do, hips and legs left alone, -127 to 127. turned: the shoulders turned to let somebody by, +
    // the right one ahead, the eyes stay on the way. sway: the upper body knocked to the right and ahead. Grown-ups only.
    int8_t turned = 0, sway[2] = {0, 0};
    float motion[4] = {}, injury[4] = {};
    // How far a train or a moving stair has taken them in all, city units along x and z: their feet stay on that, not on the ground under it.
    float rides[2] = {};
    uint8_t beach = 0;      // Beach: what the body really does, if not 0
};
enum : uint8_t { SignAway = 1, SignFade = 2 };          // upper seven bits of signs: fraction to fade, 0..127
struct Person {
    PersonState was, now;   // the last two steps of whoever moves them
    uint8_t before;         // the act this one came from
    uint8_t before_manner;  // and its manner; since starts anew when either changes
    uint16_t look;          // people_look()
    uint16_t wears;         // people_wears(); 0: what goes with the look
    uint8_t outfit = 0;     // outdoors: automatic, mid-season, summer, winter
    uint8_t winter = 0;     // closed line: 1 wet, 2 in shadow, 3 teller, 4 lifting his hat, 5 in carriage
    uint64_t owner = 0;     // JOY folk: stable across list reordering, zero for unnamed extras
};

// people.trp and people.tex; after city::open
bool people_open(const wchar_t* folder, Loader gl, std::string& why);
int people_ahead(Loader gl);                                 // as city::ahead
bool people_ready();
void people(const Person* list, unsigned n, float between);                // copied; between: 0 was .. 1 now
// Kinds: "man" "youngman" "woman" "youngwoman" "oldman" "oldwoman" "teenboy" "teengirl" "boy" "girl" "schoolboy"
// "schoolgirl" "officeman" "officewoman" "docker" "builder" "police" "policewoman" "warden" "wardenwoman" "nurse"
// "postman" "gardener" "dog"; at work, men and women, or with .m or .f one of them ("cook.f"): "ambulance" "doctor"
// "porter" "railway" "hotel" "cinema" "waiter" "cook" "barber" "sweeper" "cleaner" "busker"; "" anybody, in the shares
// of a street. Another seed is another person; the same one stays the same. What they have on goes by the day of the
// year, one sooner and one later, and in a room (kIndoors of city_rooms.h) most have their coats off: the number of the
// look stays, and with it all else.
unsigned people_look(const char* kind, uint32_t seed);
// Of the one who does `act` within a step of p (as drawn last): how many rows into that clip, and how large the figure.
bool people_beat(int act, const float* p, float& row, float& tall);
// In whose clothes: those of another look of the same kind, for the same seed always the same ones. Face, hair, height
// and build stay those of the look, so that a few hundred looks of a kind are many thousand people.
uint16_t beach_look(const char* kind, uint32_t seed);
uint16_t people_beach_wears(unsigned look, uint32_t seed);
uint16_t people_wears(unsigned look, uint32_t seed);
// metres a second at which this one looks natural in that act; 0 in one place. bears: as in PersonState
float people_pace(unsigned look, Act act, Manner manner = MannerPlain, uint8_t bears = 0);
float people_height(unsigned look);              // metres
float people_lasts(unsigned look, Act act);      // seconds of what happens once; 0 for what goes on
float people_beach_lasts(unsigned look, Beach b);    // the same of those; below 0: this bank has it not
// How far one has come since such an act began, from where and as he stood then: metres ahead and to the right, radians
// to add to his yaw. For ActStepBack, ActTurned and ActAsideLeft to ActStaggered, whose shoes stay where they step if
// whoever moves them does this.
struct Went { float ahead, right, turn; };
Went people_went(unsigned look, Act act, float since);
// A film's own motions (laras_home/films/people_film.py): lent to everybody while it plays, as acts beyond kActs; null
// gives them back, and who still does one of them stands. false: not such a file, or too long, and nothing is lent. The
// data are copied. Render thread. Each stays as it ended or goes round, as it was built; people_lasts() and
// people_went() know them.
bool people_lend(const void* data, size_t size);
int people_lent(const char* name);               // its number as an act, -1: it is not there
Stats people_stats();
void people_close();

// For city_gl.cpp. frame: before the shadow maps; cast: into the first of them; draw: after the city.
// six planes round the camera; the near shadow map
struct PeopleView { const float* plane; const float* casc; double seconds; int quality; int day = 100;
    float nearer = 1;                   // nearer: governor.h
    // The lens, and where Lara stands if it follows her: whoever comes too near it then makes way.
    const float* lens = nullptr; const float* her = nullptr; };
bool people_there();
Stats people_count();                    // asks the card and waits: for tests
void people_frame(const PeopleView& v);
void people_cast(const float* cast);
void people_draw(bool squares = false);     // squares: the picture of rates is bound (city_rate.inl)
} }
