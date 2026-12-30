#include "city_deep_folk.h"
#include "city_deep.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace trmod { namespace city { namespace deep {
namespace {
#include "city_deep_marks.h"
#include "city_deep_hands.h"
constexpr float pi = 3.14159265f, dt = 1.f/30;
unsigned mix(unsigned x) {
    x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; return x ^ (x >> 16);
}
float unit(unsigned x) { return float(mix(x) & 65535) / 65536; }
float sq(float x) { return x*x; }
float len(float x, float z) { return std::sqrt(x*x+z*z); }
Point operator+(Point a, Point b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
Point operator-(Point a, Point b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
Point operator*(Point a, float b) { return {a.x*b,a.y*b,a.z*b}; }
Point world(const Frame& f, Point a) {
    if (!f.city) return a;
    return f.o + Point{f.ax*a.x+f.az*a.z,a.y,f.az*a.x-f.ax*a.z}*f.scale;
}
float track(int line) { return line == 2 ? kHighTrack : line ? -kTrack : kTrack; }
float floor_y(int line) { return line == 2 ? 0 : kFloor; }
float door(int n) { return car(n/2) + (n%2 ? kDoor : -kDoor); }
}
void Frame::house(Room room, const float* origin, const float* along) {
    ax = along[0]; az = along[1]; scale = 434; city = true;
    o = {origin[0],origin[1],origin[2]};
    if (room <= Deep) {
        o.y -= scale*kFrom[room][1];
        o.x -= scale*az*kFrom[room][2];
        o.z += scale*ax*kFrom[room][2];
    }
}

// The sound editor and the springs use the same boarding times. A pair may
// climb aboard almost together. A long silence before the last one.
Footfall footfall(int n, int line) {
    const int i = n/7, j = n%7;
    const float a = 28.4f + (i == 23 ? 33.f : i*1.24f+.84f*unit(i+8));
    const float b = i%2 ? 1.f : -1.f;
    return {a+j*(.32f+.13f*unit(47+i)), {door((i*5+2)%8)+b*(6-j)*.24f+(j%2 ? .11f : -.11f),
        floor_y(line)+(j == 6 ? kCarFloor : .01f), track(line)+4.92f-j*.65f}};
}
float car_sink(float t) {
    if (t < kGhostOpen || t >= kGhostGo) return 0;
    float y = 0;
    for (int i = 0; i < 24; ++i) {
        float s = t-footfall(i*7+6,1).at;
        if (s > 0) y += .00058f*ease(s*4)+.010f*std::sin(s*10)*std::exp(-s*3.7f);
    }
    return y*ease((kGhostGo-t)/4);
}
namespace {
void midnight(Folk& f, const Visit& v, float last) {
    Night& a = f.night;
    a = {};
    a.lattice = shut(v.hour) ? 1.f : ease((v.hour-(22-8/3600.f))*450);
    if (!shut(v.hour) || !v.outside || v.room == Ride || v.midnight < 0 || v.midnight >= kGhostGone) return;
    const float t = v.midnight;
    a.line = v.room == High ? 2 : 1;
    a.train = ghost(t); a.sink = car_sink(t);
    for (int i = 0; i < kFeet; ++i) {
        const Footfall s = footfall(i,a.line);
        if (last < s.at && s.at <= t) f.cues.push_back({i%7 == 6 ? "df_board" : "df_heel",nullptr,s.p,v.clock+s.at-t});
    }
    if (last < 65 && t >= 65) f.cues.push_back({"df_bell",nullptr,v.room==High ? Point{-18,2,-10} : Point{16,1,-2},v.clock+65-t});
    float drift = 0, lift = 0;
    for (int i = 0; i < 8; ++i) {
        const float r = clamp((t-30-i*4.17f)*.54f);
        drift += ease(r)*(.4f+unit(i)*.87f);
        lift += 4*r*(1-r);
    }
    a.paper = v.room==High ? Point{-20.26f+.236f*drift,.013f+.22f*lift,-10.82f+.043f*drift}
                            : Point{16.85f+.27f*drift,.014f+.18f*lift,-3.47f+.053f*drift};
    a.turn = 1.6f*drift+.4f*lift;
    f.things.push_back({"df_leaf",a.paper,a.turn,-1});
}
// Their clips, in the order of the poses. See laras_home/city/deep_acts.py.
enum Pose { pbouquet, pspeech, pletter, pcomic, plunch, pstrap, pvault, pwhistle, pdrowse, pwindow, pclip, pcase, pglove, pbulb, pcount, pkeys, pshutter, pscore, pgather, phat, pscratch, pharm, pticket, pring, pshoe, ptie, psteam, pcrossword, pbaton, pwool, pparcel, pcricket, pveil, ppostcard, pglasses, pcamera, pparcelstring, pcall, pstamp, pmap, pfan, pcold, plisten, ptune, pzip, pboots, psleeve, pcradle, pbread, psalute, pfold, pbucket };
constexpr Act motion[] = {
    ActFlowers, ActRehearse, ActLetter, ActComic, ActLunchBox, ActStrap, ActHigh,
    ActWhistle, ActDrowse, ActTouchGlass, ActFeedTicket, ActSuitcase, ActHangGlove, ActLightBulb,
    ActCountHeads, ActSortKeys, ActShutter, ActScarf, ActGatherPapers, ActDropChange, ActChairThink,
    ActHum, ActTicket, ActTurnRing, ActStoop, ActNecktie, ActWarmCup, ActCrossword,
    ActWork, ActKnit, ActParcel, ActCricket, ActTuckHair, ActPostcard, ActSpectacles,
    ActCamera, ActTieParcel, ActReceiver, ActWork, ActStreetMap, ActFan, ActWarmHands,
    ActHeadphones, ActWork, ActZipBag, ActInspectBoot, ActBrushSleeve, ActViolinCase, ActBread,
    ActLiftCap, ActPapers, ActWringCloth
};
struct Story {
    const char* kind;
    unsigned coat;                    // wardrobe family; four variants by season
    Manner manner;
    Mien mien;
    const char* prop;
    Act a,b,c;
    float first, second, third;
    const char* note;
};
enum Place { Clock, Rail, Phone, Pillar, Seat, Edge, Wall, Pair, Places };
// Ten in each bay, the last bay in pairs.
constexpr Story stories[Places][10] = {
  {
    {"youngwoman",49,MannerNervous,MienFondness,"df_flowers",motion[pbouquet],ActLookUp,ActWatch,6,2,2,
        "She bought the flowers an hour ago and the clock has gone round once."},
    {"officeman",86,MannerBrisk,MienShame,nullptr,motion[pletter],motion[ptie],ActRead,7,3,3,
        "The interview starts at nine and he knows the letter by heart."},
    {"youngman",123,MannerNervous,MienPride,nullptr,motion[pspeech],ActBreath,ActTalkSure,8,4,4,
        "He starts the best man's speech again whenever he loses the first laugh."},
    {"oldwoman",160,MannerLow,MienSorrow,"df_lunch",motion[plunch],ActThink,ActHoldsBag,9,2,5,
        "She still packs two sandwiches for the journey they made together."},
    {"nurse",197,MannerTired,MienJoy,nullptr,ActWatch,ActYawn,ActLaughLow,10,3,6,
        "The night shift ended early and she has beaten the milk train."},
    {"builder",234,MannerBrisk,MienSurprise,nullptr,ActLookUp,ActNo,ActWatch,11,4,2,
        "He set his new watch by this clock yesterday."},
    {"woman",271,MannerPlain,MienFondness,"df_violin",motion[pcradle],ActListen,motion[pveil],12,2,3,
        "She is picking out the first note of the audition."},
    {"postman",308,MannerMerry,MienPolite,nullptr,ActLookUp,motion[psalute],ActWatch,13,3,4,
        "He gives the clock a little salute when he beats his round."},
    {"youngman",345,MannerCross,MienTight,"df_case",motion[pcase],ActPace,ActWatch,6,4,5,
        "He told the hotel to have the taxi here at seven."},
    {"officewoman",382,MannerPlain,MienPride,nullptr,motion[ppostcard],ActLookUp,ActNote,7,2,6,
        "She draws the iron ribs in the margin of a postcard home."},
  },
  {
    {"oldman",419,MannerStrolling,MienAwe,"df_camera",motion[pcamera],ActRail,ActThink,8,3,2,
        "He is trying to fit the entire dome into a single frame."},
    {"woman",456,MannerLow,MienThought,nullptr,ActRail,motion[pring],ActLookRound,9,4,3,
        "Her wedding ring has got rather loose."},
    {"docker",493,MannerTired,MienTired,nullptr,ActRail,ActCough,ActStretch,10,2,4,
        "He counts the trains until the first boat comes in."},
    {"youngwoman",530,MannerMerry,MienJoy,nullptr,motion[pbaton],ActRail,ActLaughLow,11,3,5,
        "She conducts the escalators in three time."},
    {"officeman",567,MannerBrisk,MienEnvy,nullptr,ActRail,ActPoint,ActLookUp,12,4,6,
        "He is working out what a sign here would cost."},
    {"oldwoman",604,MannerOld,MienThought,nullptr,motion[pmap],ActRail,ActNo,13,2,2,
        "Her street has vanished from the new folding map."},
    {"man",641,MannerNervous,MienSurprise,"df_radio",motion[ptune],ActRail,ActListen,6,3,3,
        "He gets the score only when the aerial points down."},
    {"officewoman",678,MannerLow,MienSorrow,nullptr,ActRail,ActTouchFace,ActBreath,7,4,4,
        "She gives herself until the next train to compose herself."},
    {"youngman",715,MannerPlain,MienPride,nullptr,ActRail,ActNote,ActLookUp,8,2,5,
        "An apprentice is drawing the bracket under the gallery."},
    {"woman",752,MannerStrolling,MienFondness,nullptr,ActWave,ActTiptoe,ActShyWave,9,3,6,
        "She waves again in case her daughter missed the first one."},
  },
  {
    {"youngman",789,MannerNervous,MienShame,nullptr,motion[pcall],ActNo,ActTalkNervous,10,4,2,
        "His third call home begins with the same apology."},
    {"woman",826,MannerMerry,MienSurprise,nullptr,motion[pcall],ActLaughLoud,ActHearExcited,11,2,3,
        "The twins have arrived a fortnight early."},
    {"postman",863,MannerBrisk,MienTight,nullptr,ActNote,motion[pcall],ActYes,12,3,4,
        "He copies the new house number on his cuff."},
    {"oldman",900,MannerOld,MienJoy,nullptr,motion[pcall],ActLaughLow,ActTipCap,13,4,5,
        "He always tips his cap to his wife on the telephone."},
    {"officewoman",937,MannerCross,MienAnger,nullptr,motion[pcall],ActTalkAngry,ActWatch,6,2,6,
        "She has been passed back to the first department."},
    {"teengirl",974,MannerPlain,MienJoy,nullptr,motion[pcall],ActShyWave,ActLaughLow,7,3,2,
        "She forgets her friend cannot see her waving."},
    {"nurse",1011,MannerTired,MienThought,nullptr,motion[pcall],ActThink,ActNote,8,4,3,
        "She spells out the name of a ward very slowly."},
    {"man",1048,MannerLow,MienShame,nullptr,motion[pcall],ActCough,ActTalkSad,9,2,4,
        "He is practising how to ask his brother for the fare."},
    {"youngwoman",1085,MannerBrisk,MienPride,nullptr,motion[pcall],ActHearSure,ActYes,10,3,5,
        "She has just agreed to start on Monday."},
    {"docker",1122,MannerPlain,MienSurprise,nullptr,motion[pcall],ActShrug,ActLookRound,11,4,6,
        "He thought the caller was in the next booth."},
  },
  {
    {"youngman",1159,MannerTired,MienPolite,nullptr,ActSitFloor,ActSitFloor,ActSitFloor,12,2,2,
        "Three countries in a fortnight, and the money ran out in this one."},
    {"youngwoman",1196,MannerCross,MienTight,nullptr,ActLean,ActWatch,ActPace,13,3,3,
        "She is making a point of waiting exactly five minutes."},
    {"officeman",1233,MannerNervous,MienFear,nullptr,ActLean,motion[ptie],ActLookRound,6,4,4,
        "He is hiding the stain beneath his tie."},
    {"woman",1270,MannerStrolling,MienJoy,"df_headphones",motion[plisten],ActLean,ActLaughLow,7,2,5,
        "She has got to the funny bit of a talking book."},
    {"oldman",1307,MannerOld,MienFondness,nullptr,ActLean,motion[pcricket],ActThink,8,3,6,
        "He follows his grandson's name down the batting order."},
    {"oldman",1344,MannerLow,MienPolite,nullptr,ActBeg,ActBeg,ActBeg,9,4,2,
        "He wishes everyone a good morning, and one in forty wishes it back."},
    {"teenboy",1381,MannerNervous,MienPride,nullptr,ActLean,ActPretend,ActWatch,10,2,3,
        "He is trying to look too busy for his first date."},
    {"officewoman",1418,MannerTired,MienTight,nullptr,ActLean,motion[pshoe],ActBreath,11,3,4,
        "She regrets buying those shoes on a workday."},
    {"youngman",1455,MannerMerry,MienPolite,nullptr,ActLean,ActTipCap,ActNudge,12,4,5,
        "He practises his doorman's greeting in the polished brass."},
    {"woman",1492,MannerLow,MienThought,"df_spectacles",motion[pglasses],ActLean,ActLookUp,13,2,6,
        "She cannot tell if the mist is inside the glass."},
  },
  {
    {"boy",1529,MannerMerry,MienThought,"df_comic",motion[pcomic],ActChairThink,ActSitRead,6,3,2,
        "A used ticket keeps his place in a borrowed comic."},
    {"oldwoman",1566,MannerOld,MienJoy,"df_knitting",motion[pwool],ActChairHear,ActChairLaugh,7,4,3,
        "The first sleeve is already too long for a newborn."},
    {"officeman",1603,MannerBrisk,MienThought,nullptr,motion[pcrossword],ActChairThink,ActSitRead,8,2,4,
        "Eight across has followed him all week."},
    {"oldman",1640,MannerTired,MienTired,nullptr,motion[pdrowse],ActChairYawn,ActChairStill,9,3,5,
        "A retired signalman can sleep through any bell."},
    {"youngwoman",1677,MannerPlain,MienSurprise,nullptr,ActSitRead,ActChairLaugh,ActChairThink,10,4,6,
        "The letter begins with a drawing of their old cat."},
    {"docker",1714,MannerTired,MienShame,nullptr,motion[pboots],ActChairThink,ActChairStill,11,2,2,
        "He has brought half the quay in on his boots."},
    {"woman",1751,MannerLow,MienSorrow,nullptr,ActWeep,ActChairStill,ActChairThink,12,3,3,
        "She has read just the date on the programme."},
    {"officewoman",1788,MannerNervous,MienTight,nullptr,ActChairNervous,ActSitRead,ActChairYawn,13,4,4,
        "She has turned to the wrong page in her notes again."},
    {"oldman",1825,MannerOld,MienPride,nullptr,ActSitRead,ActChairLaugh,ActChairHear,6,2,5,
        "His allotment gets a mention on the back page."},
    {"nurse",1862,MannerTired,MienFondness,nullptr,ActSlump,ActChairYawn,ActChairThink,7,3,6,
        "She allows her feet a minute between visits."},
  },
  {
    {"youngman",1899,MannerBrisk,MienPride,nullptr,motion[pticket],ActWatch,ActLookRound,8,4,2,
        "He has memorised the exact place the doors will stop."},
    {"woman",1936,MannerNervous,MienPolite,"df_parcel",motion[pparcel],motion[pparcelstring],ActLookRound,9,2,3,
        "The cake must stay level all the way to the party."},
    {"man",1973,MannerStrolling,MienThought,nullptr,motion[pcricket],ActThink,motion[pfold],10,3,4,
        "He folds the sports page to leave only the table."},
    {"oldman",2010,MannerOld,MienPolite,nullptr,ActWristwatch,ActThink,ActLookRound,3,4,5,
        "He taught the driver of the next train."},
    {"officewoman",2047,MannerBrisk,MienThought,nullptr,motion[pzip],ActWatch,ActHoldsBag,12,2,6,
        "She checks the pocket with the wages twice."},
    {"youngwoman",2084,MannerPlain,MienJoy,nullptr,ActRead,motion[pveil],ActLaughLow,13,3,2,
        "Her sister's first review is in the evening edition."},
    {"docker",2121,MannerBrisk,MienTired,nullptr,motion[pcold],ActStretch,ActWatch,6,4,3,
        "He has walked all the way from the cold store."},
    {"builder",2158,MannerTired,MienPride,nullptr,ActEat,motion[pbread],ActLookRound,7,2,4,
        "He is saving the larger half for his mate."},
    {"oldwoman",2195,MannerOld,MienFondness,"df_case_b",motion[pcase],ActShyWave,ActLookRound,8,3,5,
        "She knows which window the dog will be at."},
    {"man",2232,MannerPlain,MienSurprise,nullptr,ActDoubleTake,ActRead,ActThink,9,4,6,
        "He has just seen his own street on the front page."},
  },
  {
    {"youngwoman",2269,MannerStrolling,MienJoy,nullptr,motion[pmap],ActPoint,ActNote,10,2,2,
        "She marks every place still open on a Sunday."},
    {"officewoman",2306,MannerBrisk,MienTight,nullptr,motion[pstamp],ActWatch,ActThink,11,3,3,
        "She has one blank square left on the club card."},
    {"man",2343,MannerTired,MienThought,nullptr,motion[psteam],ActDrink,ActGlass,12,4,4,
        "He lets the tea cool for exactly one train."},
    {"oldman",2380,MannerOld,MienAwe,nullptr,ActLookUp,motion[pglasses],ActThink,13,2,5,
        "He can still make out the old lettering under the enamel."},
    {"youngman",2417,MannerPlain,MienJoy,nullptr,motion[pfan],ActLaughLow,ActBrowse,6,3,6,
        "His programme is doing duty as a fan."},
    {"builder",2454,MannerBrisk,MienPride,nullptr,ActPoint,ActLookUp,ActNote,7,4,2,
        "He fitted the tiles and is counting the odd ones."},
    {"woman",2491,MannerLow,MienThought,nullptr,ActBrowse,ActNote,ActThink,8,2,3,
        "She copies the address from a faded dancing poster."},
    {"youngwoman",2528,MannerNervous,MienShame,nullptr,ActPace,motion[pveil],ActWatch,9,3,4,
        "The reflection in the tiles is her last mirror."},
    {"postman",2565,MannerStrolling,MienTired,nullptr,ActDrink,ActYawn,ActGlass,10,4,5,
        "His flask has finally run out of tea."},
    {"man",2602,MannerBrisk,MienTight,nullptr,ActPapers,ActNo,ActLookUp,11,2,6,
        "He has found a misprint on the fare notice."},
  },
  {
    {"youngwoman",2639,MannerCross,MienAnger,nullptr,ActHearAngry,motion[pring],ActLooksAfterLeft,12,3,2,
        "She said she never wanted to see his face again."},
    {"youngman",2676,MannerLow,MienShame,nullptr,ActHearSad,ActThink,ActLooksAfterRight,13,4,3,
        "He has turned his back and is waiting for a sign."},
    {"oldman",2713,MannerMerry,MienJoy,nullptr,ActTalkExcited,ActLaughLow,ActPoint,6,2,4,
        "He has seen their old engine in the photograph."},
    {"oldwoman",2750,MannerOld,MienFondness,nullptr,ActHearRelaxed,ActYes,ActLaughLow,7,3,5,
        "She knows exactly which engine he will point out."},
    {"officeman",2787,MannerNervous,MienShame,nullptr,ActPapers,ActTalkNervous,ActShrug,8,4,6,
        "He has left the carbon copy on the bus."},
    {"officewoman",2824,MannerBrisk,MienTight,nullptr,ActHearSure,ActWatch,ActNo,9,2,2,
        "She has kept the original in her bag all along."},
    {"woman",2861,MannerPlain,MienFondness,nullptr,ActTalkRelaxed,ActYes,ActPoint,10,3,3,
        "She shows her father the short way home."},
    {"oldman",2898,MannerOld,MienPride,nullptr,ActHearSure,ActNo,ActThink,11,4,4,
        "He built the long way and prefers it."},
    {"docker",2935,MannerMerry,MienJoy,nullptr,ActTalkExcited,ActLaughLoud,ActCheer,12,2,5,
        "He almost caught the winning ball."},
    {"builder",2972,MannerPlain,MienPolite,nullptr,ActHearExcited,ActClap,ActLaughLow,13,3,6,
        "He knows the ball was nowhere near him."},
  },
};

// A route is an ordered walk through the junctions below. Time on an arc is
// distance / personal pace, except on a belt. Pin one node to the train clock.
// Thus even the first picture after a change of station has the right wave.
enum Leg { Open, Narrow, Belt, Carriage, Threshold, Pause };
struct Arc { Point p; float at, yaw; Act act; Leg leg; };
struct Path {
    Arc a[64];
    int n = 0, cursor = 1, line = -1, serial = 0;
    float pace = 1.35f, zero = 0;
    void start(Point p) { n = 1; cursor = 1; a[0] = {p,0,0,ActWalk,Open}; }
    Arc& end() { return a[n-1]; }
    void go(Point p, Leg way = Open, float sec = 0, Act act = ActWalk) {
        const Point d = p-end().p;
        if (sec == 0) sec = std::sqrt(sq(d.x)+sq(d.z)+sq(d.y))/pace;
        const float t = end().at+sec;
        if (sec > .001f) a[n++] = {p,t,std::atan2(d.x,d.z),act,way};
    }
    void hold(Act act, float s, float yaw, Leg leg = Pause) {
        if (s <= .001f) return;
        go(end().p,leg,s,act); end().yaw = yaw;
    }
    void pin(float phase) { zero = end().at-phase; }
    void until(float phase, Act act, float yaw, Leg mode = Pause) { hold(act,phase+zero-end().at,yaw,mode); }
    void xy(float x, float z, Leg way = Open) { go({x,end().p.y,z},way); }
    void reverse() {
        const float t = end().at;
        std::reverse(a,a+n);
        for (int i = n-1; i > 0; --i) {
            a[i].at = t-a[i].at;
            a[i].yaw = a[i-1].yaw + pi;
            a[i].leg = a[i-1].leg;
        }
        a[0].at = 0;
    }
};
struct Mark {
    Point p, look;
    int trainLine = -1;
    bool ascending = false, chair = false, ladder = false;
    float yaw = 0, fade = 0, carry = 0;
    Act act = ActWait;
    Leg leg = Pause;
    uint8_t flags = 0;
    const char* note = nullptr;
    const char* prop = nullptr;
    int line = -1, serial = 0;
    int reaction=-1;                     // act to play when standing still
    Mien expression=MienPlain;
    Point tow;                          // how far a moving stair of the long stations takes them this tick
};
Mark sample(Path& r, float phase, const Train& train) {
    Mark m;
    const float t = clamp(r.zero+phase,0,r.end().at);
    int i = r.cursor;
    if (t < r.a[i-1].at) i = 1;
    while (i+1 < r.n && t > r.a[i].at) ++i;
    r.cursor = i;
    const Arc& a = r.a[i-1]; const Arc& b = r.a[i];
    m.p = a.p+(b.p-a.p)*((t-a.at)/(b.at-a.at));
    m.ascending = b.p.x>a.p.x; m.trainLine=r.line;
    m.yaw = b.yaw; m.act = b.act; m.leg = b.leg;
    if (b.leg == Carriage) {
        m.chair=std::fabs(m.p.z-track(r.line))>.50f && std::fabs(m.p.z-track(r.line))<=.99f;
        m.line = r.line; m.serial = r.serial;
        m.p.x += train.x; m.carry = train.x;
    } else if (b.leg == Belt) m.carry = m.p.x-kStairFoot;
    if (b.act == ActGlass || b.act == ActDrink) m.flags |= PersonMug;
    return m;
}
Point ring(float angle, float radius, float y) {
    const float a = angle*pi/180;
    return {radius*std::sin(a),y,radius*std::cos(a)};
}
// A pair of lanes on each flight. The higher landing is entered from
// behind the column, the lower one empties outside the pavilion.
Point phone(int j) {
    const float x=(j-2.5f)*1.17f;
    return ring(-30,26.42f,0)+Point{-.8660254f*x,0,-.5f*x};
}
void gallery(Path& r, int side, bool up, float lane) {
    const float radius = (up ? 24.49f : 23.48f)+lane*.24f;
    r.start({side*2.4f,kTier[2],27.8f});
    for (int i = 1; i <= 24; ++i) {
        const float t = i*5.f, h = kTier[2]-5.2f*(clamp((t-40)/35)+clamp((t-85)/35));
        r.go(ring(side*t,radius,h),Narrow);
    }
    // Finish the arc beyond the end panel before turning into the hall.
    r.xy(side*(up ? 20.38f : 19.76f),up ? -13.44f : -12.68f,Narrow);
    r.xy(side*(up ? 18.89f : 18.42f),up ? -12.58f : -11.94f);
    r.xy(side*(up ? 18.16f : 17.34f),-10.02f);
}
// Docks -> front of the pit -> Main Line, and Docks -> Market.
// Separate ways round the two kiosks, not chords across the pit.
void street(Path& r, int route, float lane) {
    const int side = route < 2 ? 1 : -1;
    const float s = float(side);
    const float w = .75f*lane+(route%2 ? .76f : -.76f);
    r.start({-30.5f,0,s*(1.14f+w*.62f)});
    r.xy(-24.8f,s*(1.14f+w*.62f)); r.xy(-20.3f+w,s*5);
    r.xy(-16.5f+w,s*(9.42f+w*.78f));
    r.xy(-8,s*(9.31f+w*.75f)); r.xy(-1+w,s*(9.34f+w*.78f));
    if (side > 0) {
        r.xy(14.6f,s*(9.31f+w*.75f)); r.xy(18.3f+w,9.2f+w);
        r.xy(23.8f+w,5.8f); r.xy(25.6f,1.5f+w*.65f); r.xy(30.5f,1.5f+w*.65f);
    } else {
        r.xy(1.8f+w*.55f,-14); r.xy(1.8f+w*.55f,-20); r.xy(1.8f+w*.55f,-25); r.xy(1.4f+w*.7f,-30.5f);
    }
    if (route%2) r.reverse();
}
void crossTown(Path& r, int route, float lane) {
    if (route < 4) { street(r,route,lane); return; }
    const float w = lane*.72f + (route%2 ? .93f : -.91f);
    r.start({30.5f,0,-1.48f+w*.65f}); r.xy(25.8f,-1.48f+w*.65f);
    // The through crowd takes the outside of the stairs, away
    // from the pinch between the inner column and the last gate.
    r.xy(25.95f+w*.34f,-3.9f); r.xy(24.92f+w*.32f,-8.27f);
    r.xy(23.56f+w*.27f,-11.25f); r.xy(22.03f+w*.35f,-13.54f);
    r.xy(18.91f+w*.31f,-17.62f);
    r.xy(15.2f,-20.4f+w); r.xy(10,-19+w); r.xy(3,-21+w); r.xy(-.9f+w*.65f,-25); r.xy(-.9f+w*.65f,-30.5f);
    if (route%2) r.reverse();
}
// Join the lower end of a flight to the street.
void landing(Path& r, int side, bool up) {
    if (side < 0) {
        r.xy(-19,-6); r.xy(-24,-1.43f); r.xy(-30.5f,-1.43f);
    } else {
        r.xy(19.18f,-8.89f); r.xy(19.76f,-7.84f); r.xy(20.83f,-7.32f); r.xy(22.65f,-4.03f); r.xy(26,-.25f); r.xy(30.5f,-.25f);
    }
    if (up) r.reverse();
}
void belt(Path& r, bool up, int stair, bool walk) {
    const float side = up ? 1.f : -1.f;
    const float z = kStairZ[stair]+side*(walk ? -.265f : .265f);
    const float y = up ? kFloor : 0;
    r.go({-side*16.1f,y,z},Narrow);
    r.go({-side*kStairTop,y,z},Narrow);
    const float speed = kStairPace+(walk ? 1.1f : 0.f);
    r.go({side*kStairTop,kFloor-y,z},Belt,2*kStairTop/speed,walk ? ActWalk : ActRail);
    r.go({side*16.1f,kFloor-y,z},Narrow);
}
void bridge(Path& r, float s, bool back) {
    float offset=back ? -.36f : .36f;
    r.xy(-16,s*3.21f); r.xy(31.25f,s*3.21f);
    r.xy(31.25f,s*(5.04f+offset));
    r.xy(30.75f,s*(5.04f+offset),Narrow);
    r.go({23.5f,-11.4f,s*(5.04f+offset)},Narrow);
    r.xy(22+offset,s*(5.04f+offset),Narrow);
    r.xy(22+offset,s*(14.39f+offset),Narrow);
    r.xy(20.5f,s*(14.39f+offset),Narrow);
    r.go({10.7f,kFloor,s*(14.39f+offset)},Narrow);
    r.xy(10.04f,s*12.41f);
}

// A door has two pockets for the waiting queue and a clear channel in
// the middle. Alighters use that channel first. The same seat numbers
// are used when looking out of the car as when looking in.
Point seat(int i) {
    auto& p=coachMarks[i];
    return {p.x,p.y,p.z};
}
Act seated(int i) {
    constexpr Act a[] = {ActSitRead,ActChairThink,ActChairHear,ActChairStill,ActChairNervous,ActSitRead,motion[pdrowse],ActChairTalk};
    return i < 36 ? a[mix(i)%8] : motion[pstrap];
}
int berth(bool in, int gate, int row, float side) {
    const int k = in ? (row%2 ? 2 : 5) : (row%2 ? 3 : 4);
    return (gate%2 ? 17-k : k)+((row>=2 ? -side : side)>0 ? 18 : 0);
}
Point inCar(int line, int gate, int berthNo) {
    return seat(berthNo)+Point{car(gate/2),floor_y(line)+kCarFloor,track(line)};
}
// spot: only as far as where they wait beside the door; from there Work::changers has them.
void arrive(Path& r, int line, int g, int row, bool middle, unsigned dice, bool spot = false) {
    const bool high = line == 2, outer = !high && row == 3 && g >= 4;
    const float s = line == 0 ? 1.f : -1.f;
    const float side = outer ? s : -s;
    const int lane = (g*5+row*2+line)%3;
    const float x = door(g), z = track(line), y = floor_y(line);
    const float a = unit(dice)-.5f, b = row%2 ? 1.f : -1.f;
    if (high) {
        r.start({lane ? -20.f : -15.5f,0,lane ? -1.55f : -2.6f});
        r.xy(r.end().p.x,-5.45f); r.xy(x+b*1.3f,-6.75f+a);
        r.pin(-8.f-9*row-3*g);
    } else {
        if (g%4 == 0 && row != 3) {
            gallery(r,1,false,a);
            r.xy(19.52f,-7.83f); r.xy(20.83f,-7.49f);
        } else if (!spot && (g+row)%3 == 0) {
            r.start({-.52f+a,0,-30.5f}); r.xy(-.52f+a,-24);
            r.xy(5+a,-18); r.xy(7.2f,-13.1f); r.xy(8.93f,-11.24f); r.hold(ActBrowse,1.86f,0);
            r.xy(9.5f,-11.96f,Narrow); r.hold(ActHoldsBag,1.45f,0);
            r.xy(9.95f,-12.84f,Narrow); r.hold(ActPay,2.7f,2.6f);
            r.xy(9.8f,-10.12f); r.xy(15.97f,-9.48f); r.xy(19.52f,-7.83f); r.xy(20.83f,-7.49f);
        } else {
            r.start({30.5f,0,-1.7f+a}); r.xy(24.6f,-1.7f+a);
            if (lane == 0) r.xy(23.5f,-4.9f);
        }
        constexpr float entry[]={-5.615f,-3.29f,-.99f};
        const float gate = entry[lane];
        r.xy(21.47f,gate); r.xy(20.54f,gate,Narrow);
        r.hold(motion[pclip],.73f,-pi/2);
        r.xy(18.62f,gate,Narrow);
        // Consecutive reservations in the two files alternate by door.
        const int q = (g*7+row*8+line*16)%32;
        const bool walk = ((q+line)&1) != 0 || outer;
        belt(r,false,middle && lane==2 ? 1 : 0,walk);
        r.zero = r.a[r.n-3].at + 58.f+1.48f*q-(walk ? 18.f : 0.f);
        const float around = -17.1f-(g%3)*.75f;
        r.xy(around,r.end().p.z);
        r.xy(around,s*(3.52f+unit(dice+7)*.96f));
        if (outer) bridge(r,s,false);
        else r.xy(x+b*1.4f,s*(4.19f+a));
    }
    r.xy(x+b*(1.08f+row/2*.65f),z+side*(outer ? 2.31f : 2.55f+row/2*.58f));
    const float face = side>0 ? pi : 0;
    const float board = 21+row*2.34f;
    r.zero = (std::max)(r.zero,r.end().at-board+1);
    if (spot) { r.zero = r.end().at-22.2f+7+11*unit(dice+5); return; }
    r.until(board-3.2f,row == 0 ? ActWatch : ActPapers,face);
    r.until(board,ActLetsThrough,face);
    r.xy(x+b*.25f,z+side*2.05f,Threshold);
    r.go({x,y+kCarFloor,z+side*.55f},Threshold);
    const int k = berth(true,g,row,-s);
    const Point p = inCar(line,g,k);
    r.xy(p.x,z+(p.z-z)*.37f,Threshold);
    r.go(p,Threshold);
    r.hold(ActSitDown,1.25f,p.z>z ? pi : 0,Carriage);
    r.until(60,seated(k),p.z>z ? pi : 0,Carriage);
}
// spot: from the platform before the door on, 19.8 seconds after the train came into sight.
void depart(Path& r, int line, int g, int row, bool middle, unsigned dice, bool spot = false) {
    const bool high = line == 2;
    const float s = line == 0 ? 1.f : -1.f, x = door(g), z = track(line), y = floor_y(line);
    const int k = berth(false,g,row,-s);
    const Point p = inCar(line,g,k);
    const float face = p.z>z ? pi : 0;
    if (spot) { r.start({x,y,z-s*2.72f}); r.pin(19.8f); }
    else {
    r.start(p);
    r.hold(seated(k),10+row*1.51f,face,Carriage);
    r.hold(ActStandUp,1.25f,face,Carriage);
    r.xy(p.x,z+(p.z-z)*.36f,Carriage);
    r.xy(x+(row-1)*.51f,z-s*(.56f-row*.36f),Carriage);
    r.until(15.36f+row*1.52f,ActLookRound,s>0 ? pi : 0,Carriage);
    r.go({x,y,z-s*2.32f},Threshold);
    }
    const float w = unit(dice);
    if (high) {
        const float u = row%2 ? -15.5f : -20.f;
        r.xy(x+.18f,z+5.27f+w*.49f); r.xy(u+.62f,-8.24f+w*.58f);
        r.xy(u+.42f,-4.68f); r.xy(u+.26f,row%2 ? -2.55f : -1.55f);
    } else {
        const float lane = s*(5.24f+.47f*row);
        r.xy(x,lane);
        const float around = -17.03f-.71f*row;
        r.xy(around,lane); r.xy(around,2.77f);
        const bool walk = g%2 != 0;
        const float join = 30.8f+11.15f*(g/2)+2.4f*row+(walk ? 1.2f : 0.f);
        r.until(join,ActHoldsBag,pi/2);
        belt(r,true,!middle && g%4 >= 2 ? 1 : 2,walk);
        const float gate = g%2 ? 3.685f : 1.31f;
        r.xy(18.65f,gate,Narrow); r.xy(20.74f,gate,Narrow); r.xy(21.24f,gate);
        if (g%4 == 2) {
            r.xy(21.35f,7.86f); r.xy(17.6f,10); r.xy(7,13+w); r.xy(2.25f,22+w); r.xy(2.25f,25.6f);
        } else if (g%4 == 3) {
            r.xy(21.3f,-5.34f); r.xy(20.75f,-7.52f); r.xy(19.58f,-8.27f); r.xy(18.7f,-14); r.xy(18.2f,-18);
            r.xy(13,-19); r.xy(1+w,-22); r.xy(1+w,-30.5f);
        } else if (g%4 == 1) {
            r.xy(21.5f,8); r.xy(17.3f,10.2f); r.xy(10,11+w); r.xy(-6,10.65f);
            r.xy(-16.5f,10.45f); r.xy(-21,5.2f); r.xy(-25,.56f); r.xy(-30.5f,.56f);
        } else {
            r.xy(24,3+w); r.xy(26,.68f+1.27f*w); r.xy(30.5f,.68f+1.27f*w);
        }
    }
}
// The long stations, and the lower bore of High Street. belt: the moving stair that leads here, or -1.
struct WayPoint { float x, y, z; int belt; };
struct WayRow { int first, count; };
#include "city_deep_ways.inl"
struct Walk { Point p, tow; float yaw = 0; bool belt = false; };
// Of a moving stair: its foot, the way up along the floor, how far apart foot and top are, and how far along two points of the way lie.
struct Belt_ { Point foot; float x, z, long_, rise, from, to; };
Belt_ belt_of(const Layout& plan, const WayPoint& a, const WayPoint& b) {
    const auto& s = plan.stairs[b.belt];
    const float ex = s.top.x-s.foot.x, ez = s.top.z-s.foot.z, d = (std::max)(.001f,len(ex,ez)), x = ex/d, z = ez/d;
    return {{s.foot.x,s.foot.y,s.foot.z},x,z,d,s.top.y-s.foot.y,(a.x-s.foot.x)*x+(a.z-s.foot.z)*z,(b.x-s.foot.x)*x+(b.z-s.foot.z)*z};
}
float takes(const Layout& plan, const WayPoint& a, const WayPoint& b, float pace) {
    if (b.belt < 0) return len(len(b.x-a.x,b.z-a.z),b.y-a.y)/pace;
    const Belt_ s = belt_of(plan,a,b);
    return std::fabs(s.to-s.from)/kStairPace;
}
float hops(const WayRow& w, float pace, const Layout& plan) {                  // seconds from one end to the other
    float t = 0;
    for (int i = w.first+1; i < w.first+w.count; ++i) t += takes(plan,wayPoints[i-1],wayPoints[i],pace);
    return t;
}
Walk along(const WayRow& w, float t, float pace, const Layout& plan, double clock, Point lara) {
    Walk q;
    for (int i = w.first+1; i < w.first+w.count; ++i) {
        const WayPoint &a = wayPoints[i-1], &b = wayPoints[i];
        const float h = (std::max)(.001f,len(b.x-a.x,b.z-a.z)), all = takes(plan,a,b,pace);
        const bool last = i+1 == w.first+w.count;
        if (t > all && !last) { t -= all; continue; }
        const float u = clamp(t/(std::max)(.001f,all)), dx = (b.x-a.x)/h, dz = (b.z-a.z)/h;
        q.p = {a.x+u*(b.x-a.x),a.y+u*(b.y-a.y),a.z+u*(b.z-a.z)};
        q.yaw = std::atan2(dx,dz);
        const float inner = ease((std::min)(t,all-t)/.7f);          // nothing at the corners, or he would jump there
        if (b.belt >= 0) {
            // On the middle of a tread: they pass by at every .4 m, as fast as he does.
            const Belt_ s = belt_of(plan,a,b);
            const float way = s.to<s.from ? -1.f : 1.f, slope = s.rise/s.long_, c0 = s.from+way*t*kStairPace;
            const float off = float(std::remainder(way*std::fmod(clock*kStairPace,.4)-c0,.4));
            const float c = clamp(c0+off*inner,0,s.long_), on = ease((std::min)(t,all-t)/.4f);
            const Point tread{s.foot.x+s.x*c,s.foot.y+c*slope+.038f*inner,s.foot.z+s.z*c};
            q.p = q.p+(tread-q.p)*on;
            q.tow = {s.x*way*kStairPace*dt,slope*way*kStairPace*dt,s.z*way*kStairPace*dt};
            q.belt = true;
            return q;
        }
        // Keep left, so that those who go and those who come do not meet head on.
        float aside = .31f*inner;
        const float lx = lara.x-q.p.x, lz = lara.z-q.p.z, before = lx*dx+lz*dz, side = lx*dz-lz*dx-aside;
        if (std::fabs(lara.y-q.p.y) < 1.2f && std::fabs(before) < 1.7f && std::fabs(side) < .64f)
            aside += (side < 0 ? .64f+side : side-.64f)*ease((1.7f-std::fabs(before))/1.1f)*inner;
        q.p.x += dz*aside; q.p.z -= dx*aside;
        return q;
    }
    return q;
}
enum Event {
    Music, Lunch, Papers, Bird, Class, Team, Dial, Parcel, Lens, Dry, Jump, Home, Lamp, Truce, Lost, Change, Wind, Thread, Edition, Tea, Miss, Blocked, Bye, Sleep, Wrong, Tune, Offer, Ink, Draft, Directions, Pocket, Radio, Wake, Shops, Round, Look
};
struct Bill {
    Event event;
    const char* name;
    int bay;
    float duration, from, to;
    unsigned weight;
    float at;
    const char* sound;
};
constexpr Bill bills[] = {
    {Music,"df_busker",0,74,7,20,5,24,"df_coin"},
    {Lunch,"df_sandwich",0,68,9,21,4,23,"df_wrap"},
    {Papers,"df_papers",0,38,6,20,6,10,"df_flutter"},
    {Bird,"df_pigeon",0,49,6,21,4,12,"df_wings"},
    {Class,"df_school",0,54,8,16,5,17,"df_shoes"},
    {Team,"df_scarves",0,67,17,21,7,28,"df_shoes"},
    {Dial,"df_telephone",0,39,7,21,5,14,"df_dial"},
    {Parcel,"df_string",0,51,7,20,5,16,"df_snap"},
    {Lens,"df_photo",0,42,9,19,5,18,"df_click"},
    {Dry,"df_cleaning",0,45,5,12,4,15,"df_bucket"},
    {Jump,"df_chase",1,48,7,20,4,3,"df_whistle"},
    {Home,"df_reunion",1,55,6,21,6,17,"df_case"},
    {Lamp,"df_lamp",1,73,6,19,3,34,"df_glass"},
    {Truce,"df_truce",1,59,7,21,6,32,"df_cloth"},
    {Lost,"df_glove",1,78,6,21,4,58,"df_cloth"},
    {Change,"df_change",1,49,6,21,5,16,"df_coin"},
    {Wind,"df_watch",1,41,7,20,5,21,"df_tick"},
    {Thread,"df_button",1,56,6,20,4,26,"df_snap"},
    {Edition,"df_news",1,40,6,18,5,12,"df_flutter"},
    {Tea,"df_tea",1,49,6,19,4,21,"df_cup"},
    {Miss,"df_runner",2,51,6,21,7,37,"df_sole"},
    {Blocked,"df_full",2,50,7,19,7,34,"df_latch"},
    {Bye,"df_farewell",2,57,7,21,7,31,"df_glass"},
    {Sleep,"df_asleep",2,54,6,21,5,40,"df_knock"},
    {Wrong,"df_wrong",2,53,6,21,5,24,"df_sole"},
    {Tune,"df_singing",2,57,20,22,8,26,"df_heel"},
    {Offer,"df_seat",2,50,6,21,4,17,"df_cloth"},
    {Ink,"df_stain",2,48,7,20,4,22,"df_snap"},
    {Draft,"df_draft",2,47,6,21,4,12,"df_flutter"},
    {Directions,"df_way",2,55,6,21,6,21,"df_shoes"},
    {Pocket,"df_pass",2,46,6,20,6,31,"df_cloth"},
    {Radio,"df_results",2,52,11,21,5,23,"df_tick"},
    {Wake,"df_waking",0,60,21,22,1,19,"df_keys"},
    {Shops,"df_closing",1,48,21,22,1,18,"df_shutter"},
    {Round,"df_keys",2,78,21,22,1,28,"df_keys"},
    {Look,"df_last",2,78,21,22,1,34,"df_keys"},
};

constexpr int cap = 980, firstChanger = 200, slots = 1900;        // firstChanger: trainsAt has these 128 while only two stations are open
struct Walker {
    Person q = {};
    unsigned key = 0, tick = 0;
    bool dressed = false, child=false, guard=false, dog=false, she=false;
    float aside=0;
    float pace = 0;
    Point at, aim;
    Leg leg = Pause;
    float carry = 0, enter = 0;
    unsigned blocked = 0;
    Manner manner = MannerPlain;
    Mien mien = MienPlain;
};
const char* commuter(unsigned k) {
    constexpr const char* jobs[] = {"man","youngwoman","woman","officeman","officewoman","oldman","youngman",
        "nurse","man","woman","builder","officeman","officewoman","docker","oldwoman","youngwoman"};
    return jobs[mix(k)%16];
}
unsigned passenger(int line, int serial, int coach, int place, unsigned seed) {
    return mix(seed+unsigned(serial)*1024u+line*256+coach*48+place);
}
struct Cast {
    int slot;
    Mark mark;
    bool fresh;
};
bool walking(Act a) { return a == ActWalk || a == ActHurry || a == ActRun; }
float dist2(Point a) { return sq(a.x)+sq(a.z); }
Room roomOf(Room room, Point p) { return room >= High ? room : p.y < -8.5f ? Deep : Hall; }
// Constrain a lateral step to the part of the floor that is really there.
void clearPost(Point& p, float x, float z, float r) {
    const float a = p.x-x, b = p.z-z, d = a*a+b*b;
    if (d >= r*r) return;
    if (d < .00001f) { p.x += r; return; }
    const float k = r/std::sqrt(d);
    p.x = x+a*k; p.z = z+b*k;
}
void box(Point& p, float x, float z, float w, float d) {
    const float a = p.x-x, b = p.z-z;
    if (std::fabs(a)>=w || std::fabs(b)>=d) return;
    if (w-std::fabs(a)<d-std::fabs(b)) p.x = x+std::copysign(w,a);
    else p.z = z+std::copysign(d,b);
}
void floorSpace(Point& p, const Mark& m, Room room) {
    if (m.leg == Carriage || m.leg == Threshold || room == Ride || m.chair || m.ladder) return;
    if (m.leg == Belt) {
        p.z = clamp(p.z,m.p.z-.035f,m.p.z+.035f);
        p.y = kFloor*clamp((kStairTop-p.x)/(2*kStairTop)); return;
    }
    if (room == High) {
        if (m.p.z < -4.97f && std::fabs(m.p.x+20)>.75f && std::fabs(m.p.x+15.5f)>.75f) p.z = clamp(p.z,-11.f,-4.97f);
        p.x = clamp(p.x,-31.4f,28.3f);
    } else if (room == Deep) {
        if (p.y > -16.99f) return;
        if (std::fabs(m.p.z) > kTrack) p.z = std::copysign(clamp(std::fabs(p.z),12.2f,16.55f),m.p.z);
        else {
            p.z = clamp(p.z,-8,8);
            if (m.leg!=Narrow || std::fabs(m.p.z)>2.68f) box(p,0,0,15.1f,2.86f);
        }
    } else if (p.y > .05f && m.leg!=Pause) {
        const float d = len(p.x,p.z);
        p = {p.x*clamp(d,23.05f,27.8f)/d,p.y,p.z*clamp(d,23.05f,27.8f)/d};
    } else {
        if (m.leg!=Narrow || std::fabs(m.p.z)>2.68f) box(p,0,0,15.34f,7.4f);
        if (m.p.x > 15 && m.p.x < 19.8f && std::fabs(m.p.z)>7) p.z = std::copysign((std::max)(7.4f,std::fabs(p.z)),m.p.z);
        if (m.leg==Narrow && p.x>18.91f && p.x<20.09f && std::fabs(m.p.z)<6) {
            const float gate = m.p.z;
            p.z = clamp(p.z,gate-.22f,gate+.22f);
        }
        // Clearance under the last third of each gallery flight.
        if (m.leg==Open && p.z< -3.f && p.z> -10 && std::fabs(p.x)>19 && std::fabs(p.x)<25 && dist2(m.p)<625) {
            const float wall = 21.90f+.33f*(p.z+6)+1.65f*clamp(p.z+4.5f,0,1.5f);
            p.x=std::copysign((std::min)(std::fabs(p.x),wall),p.x);
        }
        if (dist2(p)>450 && dist2(p)<566) {
            const float x = std::copysign(15.91f,p.x), z = std::copysign(15.91f,p.z);
            clearPost(p,x,z,.87f);
            clearPost(p,0,std::copysign(kRail,p.z),.87f);
            clearPost(p,std::copysign(kRail,p.x),0,.87f);
        }
    }
}
// A cell only sees nearby decks and prisms. Build once, with enough
// margin to find the next tread even on a turn.
struct Station {
    struct Cell { std::vector<unsigned short> walls, floors; };
    Cell cells[3][68*68];
    static int coord(float v) { return int(clamp(v+34,0,67)); }
    const Cell& at(Point p, int site) const { return cells[site][coord(p.x)+68*coord(p.z)]; }
    Station() {
        auto index = [&](int site,float x,float z,float w,float d,bool wall,unsigned short i) {
            for (int a=coord(x-w);a<=coord(x+w);++a) for (int b=coord(z-d);b<=coord(z+d);++b) {
                Cell& c=cells[site][a+68*b];
                (wall ? c.walls : c.floors).push_back(i);
            }
        };
        for (auto& b:blocks) {
            index(int(b.site),b.x,b.z,std::fabs(b.u*b.w)+std::fabs(b.v*b.d)+.27f,
                  std::fabs(b.u*b.d)+std::fabs(b.v*b.w)+.27f,true,static_cast<unsigned short>(&b-blocks));
        }
        for (auto& d:decks) {
            float x=d.u*d.length*.5f,z=d.v*d.length*.5f;
            index(int(d.site),d.x+x,d.z+z,std::fabs(x)+std::fabs(d.v*d.width)+1.1f,
                  std::fabs(z)+std::fabs(d.u*d.width)+1.1f,false,static_cast<unsigned short>(&d-decks));
        }
    }
    static bool push(Point& p,const Block& b,float height) {
        if (b.high<=p.y+.012f || b.low>=p.y+height) return false;
        const float dx=p.x-b.x,dz=p.z-b.z,x=b.u*dx+b.v*dz,z=b.u*dz-b.v*dx;
        float a=b.w+.17f-std::fabs(x),c=b.d+.17f-std::fabs(z);
        if (a<=.0002f || c<=.0002f) return false;
        if (a<c) { a=std::copysign(a,x); p.x+=a*b.u; p.z+=a*b.v; }
        else { c=std::copysign(c,z); p.x-=c*b.v; p.z+=c*b.u; }
        return true;
    }
    void support(Point& p,int site,float target) const {
        Point best=p;
        float score=10000;
        for (auto i:at(p,site).floors) {
            const Deck& d=decks[i];
            const float dx=p.x-d.x,dz=p.z-d.z,x=d.u*dx+d.v*dz,z=d.u*dz-d.v*dx;
            const float t=clamp(x,0,d.length);
            float y=d.y+t*d.rise;
            float a=t-x,b=clamp(z,-d.width,d.width)-z;
            if (std::fabs(y-target)>1.25f) continue;
            float error=sq(a)+sq(b)+.055f*sq(y-target);
            if (error>=score) continue;
            best={p.x+d.u*a-d.v*b,y,p.z+d.v*a+d.u*b};
            score=error;
            if (score<.000001f) break;
        }
        p=best;
    }
    void fit(Point& p,const Mark& m,Room room,float run) const {
        if (m.leg==Carriage || room==Ride) return;
        if (m.leg==Threshold) {
            float gap=std::fabs(p.z-track(m.trainLine));
            p.y=floor_y(m.trainLine)+(gap<1.55f ? kCarFloor : 0);
            return;
        }
        if (m.leg==Belt) {
            const float lane=1.75f*std::round(m.p.z/1.75f);
            p.z=clamp(p.z,lane-.34f,lane+.34f);
            const float start=kStairFoot+(m.ascending ? run : .4f-run);
            const float tread=start+.4f*std::round((p.x-start)*2.5f);
            p.x=clamp(p.x,tread-.166f,tread+.166f);
            p.y=kFloor*clamp((kStairTop-tread)/(2*kStairTop))+.006f;
            return;
        }
        const int site=room==High;
        if (m.chair) { p=m.p; return; }
        if (m.ladder) { p=m.p; return; }
        // The two banks on the island are back to back.
        if (room==Deep && p.y< -16.5f && std::fabs(p.z)<.96f &&
            (std::fabs(p.x+20)<1.43f || std::fabs(p.x+26)<1.43f))
            p.z=std::copysign(.99f,p.z);
        for (int pass=0;pass<6;++pass) {
            support(p,site,m.p.y);
            bool changed=false;
            for (auto i:at(p,site).walls) changed|=push(p,blocks[i],1.72f);
            if (!changed) break;
        }
    }
};
} // namespace

struct Folk::Work {
    Station station;
    double startled[6]={};
    void pigeons() {
        if (v.room>Deep || shut(v.hour)) return;
        for (int j=0;j<6;++j) {
            const float side=j<3 ? 1.f : -1.f;
            const Point ground={-7.28f+2.83f*j,0,side*(9.26f+.56f*std::sin(8.f*j))};
            const Point perch={ground.x+.45f,1.10f,side*7};
            if (first) startled[j]=-100;
            if (v.clock-startled[j]>13+j) {
                bool near=std::fabs(v.lara.y)<1 && dist2(v.lara-ground)<1;
                for (auto& p:f.trace) if (p.flow && std::fabs(p.p.y)<1 && dist2(p.p-ground)<1) { near=true; break; }
                if (near) startled[j]=v.clock;
            }
            float t=float(v.clock-startled[j]),out=ease(t/.91f)-ease((t-9-j)/1.32f);
            bool flying=out>0 && out<1;
            Point at=ground+(perch-ground)*out;
            at.y+=4.4f*out*(1-out);
            bool peck=out==0 && std::fmod(v.clock+.73*j,3.2)<.65;
            f.things.push_back({flying ? "df_pigeon_fly" : peck ? "df_pigeon_peck" : "df_pigeon",
                                at,(side>0 ? pi : 0)+(t>8 ? pi : 0)+.28f*j,-1});
        }
    }
    Visit v;
    Folk& f;
    Walker walkers[slots];
    Path paths[820];
    float late[128] = {};               // of who changes trains: how long others were in his way
    Point stood[128];                   // and where he waited
    Cast stage[cap];
    int n = 0, left[kRooms] = {};
    unsigned tick = 1, week = 0;
    float previousHour = 0, density = 0, yaw = 0;
    bool first = true;
    Train trains[3];
    double last = -1;
    Frame frame;
    explicit Work(Folk& folk) : f(folk) {}
    bool dress(int i, unsigned key, const char* kind = nullptr, Manner manner = MannerPlain,
               Mien mien = MienPlain, unsigned coat = 0) {
        Walker& w = walkers[i];
        if (w.key == key && w.dressed && !first) return false;
        w = {}; w.key = key; w.dressed = true;
        if (!kind) {
            kind = commuter(key);
            constexpr Manner how[] = {MannerBrisk,MannerPlain,MannerNervous,MannerTired,MannerMerry,MannerPlain};
            manner = how[key%6]; mien = key%3 ? MienThought : MienTired;
        }
        w.child=std::strstr(kind,"boy") || std::strstr(kind,"girl");
        w.guard=!std::strncmp(kind,"railway.",8);
        w.dog=!std::strcmp(kind,"dog");
        w.she=std::strstr(kind,"woman") || std::strstr(kind,"girl") || !std::strcmp(kind,"nurse");
        w.manner = manner; w.mien = mien;
        w.q.look = uint16_t(people_look(kind,key));
        w.q.wears = people_wears(w.q.look,mix(key+coat*4+unsigned((v.day+10)/91)%4));
        w.pace = people_pace(w.q.look,ActWalk,manner);
        if (w.pace < .6f) w.pace = 1.32f;
        return true;
    }
    bool add(int i, const Mark& m) {
        const Room room = roomOf(v.room,m.p);
        if (left[room] <= 0 || n >= cap) return false;
        --left[room];
        Walker& w = walkers[i];
        stage[n++] = {i,m,first || w.tick+1 != tick};
        w.tick = tick;
        return true;
    }
    struct Alarm {
        int line=-1, guard=-1;
        double began=0, back=-100, call=-100, impact=-100;
        bool below=false, spoke=false, answered=false;
        Point spot;
    } alarm;
    void platform();
    void streetLife(int count);
    void trainsAt(int line);
    void carriages(int l);
    void changers(int l);
    void marked();
    void waiting(Room room);
    void scenes();
    void play(const Bill& b, float t, unsigned key, int bay, int line);
    void settle();
    void aboard_at_twelve();
    void send(Cast& c);
};

#include "city_deep_line.inl"
#include "city_deep_alarm.inl"
void Folk::Work::streetLife(int count) {
    for (int j = 0; j < count; ++j) {
        const int i=j<180 ? j : 1500+j;
        const int route = (j*7)%10;
        const unsigned seed = mix(v.seed+131*i+1);
        const float loop = route>=4 && route<8 ? 60.f : route<2 ? 61.f : 48.f;
        const double time = v.clock+(float((j/10*13)%34)+unit(seed)*.87f)*loop/34+route*4;
        const int pass = int(std::floor(time/loop));
        const unsigned key = mix(seed+pass*199u);
        Path& r = paths[440+j];
        if (dress(i,key,v.hour<6 ? (i%2 ? "cleaner" : "porter") : nullptr)) {
            r = {}; r.pace = walkers[i].pace;
            const float lane = unit(key)*1.6f-.8f;
            if (route>=4 && route<8) {
                const int side = route%2 ? 1 : -1;
                gallery(r,side,route>=6,lane);
                landing(r,side,route>=6);
            } else crossTown(r,route,lane);
        }
        const float s = float(time-pass*double(loop))/loop;
        Mark m = sample(r,s*r.end().at,{});
        m.fade = clamp(1-(std::min)(s,1-s)*loop*1.6f);
        add(i,m);
    }
}
void Folk::Work::trainsAt(int line) {
    const Train& train = trains[line];
    const bool high = line == 2, ride = v.room == Ride;
    const bool middle = v.hour < 14;
    const int serial = ride ? v.serial : train.serial;
    const int base = line%2, firstCar = ride ? v.coach : 0;
    // The regulars who stay on. Order spreads even a very quiet train
    // over both sides and both ends of a carriage.
    constexpr int seats[] = {6,28,17,18,8,9,1,34,7,26,10,27,16,19,31,35,0,24,
        12,23,30,5,15,20,2,33,11,29,13,22,3,32,4,21,14,25,36,39,40,43,37,38,41,42};
    if (ride || train.there) {
        const int wanted = int(density*(ride ? 44 : high ? 16 : 24)+.5f);
        for (int i = 0; i < wanted; ++i) {
            const int coach = firstCar+(ride ? 0 : i%4), k = seats[ride ? i : i/4];
            const int id = 430+(ride ? 0 : base*24)+i;
            const unsigned key = passenger(line,serial,coach,k,v.seed);
            dress(id,key);
            Mark m;
            m.p = seat(k);
            m.yaw = coachMarks[k].yaw; m.act = seated(k); m.chair=k<36;
            m.line = line; m.serial = serial; m.leg = Carriage;
            if (ride) m.p.z += kRideMiddle;
            else {
                m.carry = train.x;
                m.p = m.p + Point{car(coach)+train.x,floor_y(line)+kCarFloor,track(line)};
            }
            add(id,m);
        }
    }
    if (ride) return;
    for (int flow = 0; flow < 2; ++flow) {
        const bool in = !flow;
        const int count = int((in && !high ? 32 : 24)*density+.5f);
        for (int j = 0; j < count; ++j) {
            const int g = (j*5+base*3)%8, row = j/8;
            for (int pair = 0; pair < (high ? 1 : 2); ++pair) {
                const int delta = in ? (train.phase<kGone ? pair : pair+1) : -pair;
                const float t = train.phase-delta*kEvery;
                if (in && t < (high ? -42 : -137)) continue;
                if (!in && t > (high ? 95 : 165)) continue;
                const int visit = serial+delta;
                const int i = (in ? 200+64*base : 330+48*base)+j*2+(visit&1);
                const int k = berth(in,g,row,line ? 1.f : -1.f);
                const unsigned key = passenger(line,visit,g/2,k,v.seed);
                Path& r = paths[i];
                if (dress(i,key)) {
                    r = {}; r.pace = clamp(walkers[i].pace,1.23f,1.67f);
                    r.serial = visit; r.line = line;
                    if (in) arrive(r,line,g,row,middle,key);
                    else depart(r,line,g,row,middle,key);
                    if (in && r.end().at-r.zero > 60.2f) {
                        r = {}; r.serial = visit; r.line = line; r.pace = 1.7f;
                        arrive(r,line,g,row,middle,key);
                    }
                }
                const float at = r.zero+t;
                if (at < 0 || at >= r.end().at) continue;
                Mark m = sample(r,t,train);
                if (m.leg == Carriage && delta != 0) continue;
                if (m.leg != Carriage) m.fade = clamp(1-1.4f*(std::min)(at,r.end().at-at));
                add(i,m);
            }
        }
    }
}

void Folk::Work::waiting(Room room) {
    const bool hall = room == Hall, high = room == High;
    const int start = hall ? 520 : 1000;
    for (int j = 0; left[room]>0 && j<(hall ? 480 : 440); ++j) {
        const int i = start+j, rank = j/2;
        const float s = j%2 ? 1.f : -1.f;
        const unsigned seed = mix(i+v.seed*359);
        const float u = unit(seed), w = unit(seed+1);
        Mark m;
        Place place = Wall;
        // The first files from the bridge are visible from either platform.
        if (room==Deep && j<40 && j%9!=1) {
            Path& route=paths[780+j];
            const bool back=j%4>=2;
            const double cycle=70, time=v.clock+cycle*((j/4)*.1+u*.058);
            const int pass=int(time/cycle);
            if (dress(i,mix(seed+pass*17u))) {
                route={}; route.pace=1.29f+.24f*u;
                route.start({-17.4f,kFloor,s*3.21f});
                bridge(route,s,back);
                route.xy(-9,s*12.45f);
                if (back) route.reverse();
            }
            float progress=float(time/cycle-pass);
            m=sample(route,progress*route.end().at,{});
            m.fade=clamp(1-50*(std::min)(progress,1-progress));
            add(i,m);
            continue;
        }
        if (hall) {
            const int bay = j%12, k = j/12;
            const float x = ((k*7)%15-7)*1.23f+.79f*(u-.5f);
            if (j>=108 && j<124) {
                const int index=j-108;
                const float side=index%2 ? 1.f : -1.f;
                float u0=(index%4<2 ? -1.17f : 1.17f)+.18f*(u-.5f);
                float v0=2.02f+.79f*(index/4)+.15f*w;
                m.p={side*(12+.85717f*u0-.51504f*v0),0,side*(-14+.51504f*u0+.85717f*v0)};
                m.yaw=side>0 ? 2.60054f : -.54105f;
                place=Wall;
            } else if (j>=124) {
                const float angle = float((j*137)%360)+u*4;
                const bool top = j%3==0;
                const float arc = top ? std::fmod(angle,75.f)-37.5f : angle;
                const float y = top ? 10.4f : j%3==1 ? 5.2f : 0.f;
                float radius=y>0 ? 25.31f+1.66f*w : 16.8f+4.1f*w;
                if (y==5.2f && ((arc>83 && arc<123) || (arc>237 && arc<277))) radius=25.7f+w;
                float angleAt=y==0 && arc>63 && arc<117 ? arc+65 : arc;
                m.p=ring(angleAt,radius,y);
                m.yaw=angleAt*pi/180+pi+(u-.5f)*1.65f;
                place=j%5==0 ? Clock : y>0 ? Rail : Pillar;
            } else if (bay==0 || bay==1) {
                place = Clock;
                m.p = {x+.5f*bay,0,bay ? 13.5f+w : -12.65f-w};
                m.yaw = bay ? pi : 0;
            } else if (bay == 2 && k<6) {
                place = Phone; m.p = phone(k); m.yaw = -pi/6;
            } else if (bay == 3 && k < 7) {
                const auto& a=hallMarks[3+k*4];
                place=Seat; m.p={a.x,a.y,a.z}; m.yaw=a.yaw;
            } else if (bay == 4 && k<8) {
                place = Pillar; m.p = ring(k*45.f,21.56f,0); m.yaw = pi+k*pi/4;
            } else if (bay==5 || bay==6) {
                place = Rail; m.p = {x*1.46f,0,(bay==5 ? 1 : -1)*(7.49f+.48f*w)}; m.yaw = bay==5 ? pi : 0;
            } else if (bay==8 || bay==9) {
                place = Pair; m.p = {x*.8f+(bay==8 ? -.32f : .32f),0,18.9f+.37f*(k%3)};
                m.yaw = bay==8 ? pi/2 : -pi/2;
            } else {
                place = bay==10 ? Rail : Wall;
                float angle = (j*137%212)+74.f;
                if (angle > 74 && angle < 124) angle += 53;
                if (angle > 236 && angle < 286) angle -= 52;
                m.p = ring(angle,place==Rail ? 23.17f : 26.15f+w*.63f,kTier[1]);
                m.yaw = angle*pi/180+(place==Rail ? pi : 0);
            }
        } else if (high) {
            const float x = -30+float((rank*31)%71)*.82f+.71f*(u-.5f)+(j%2 ? -.23f : .26f);
            place = j%2 ? Wall : Edge;
            m.p = {x,0,j%2 ? -5.18f-2.47f*w : -8.65f-2.35f*w};
            m.yaw = pi+.6f*(u-.5f);
        } else {
            const int k = rank/4;
            const float x = -29.65f+float((k*19+rank%4*7)%33)*1.83f+(u-.5f)*1.97f;
            const bool outer = rank%4!=0;
            place = rank%4==2 ? Wall : Edge;

            float z = place == Wall ? 16.35f-w*.67f :
                    !outer ? 6.92f+.88f*w : rank%4==1 ? 12.42f+.82f*w : 15.14f+w*.55f;
            m.p = {x,kFloor,s*z}; m.yaw = (outer == (s>0) ? pi : 0)+.52f*(u-.5f);
        }
        if (high && j%12==5 && j<144) {
            constexpr float seats[]={-26.45f,8.674f,22.131f,-7.71f};
            place=Seat; m.p={seats[j/12%4]+(j/48-1)*.78f,0,-5.08f}; m.yaw=pi;
        } else if (!hall && !high && j%9==1 && j/9<42) {
            const auto& a=deepMarks[(j/9*17)%42];
            place=Seat; m.p={a.x,a.y,a.z}; m.yaw=a.yaw;
        } else if (!hall && j%3!=1 && j<144) {
            const int g=(j/3*3)%8;
            float side=high ? 1.f : (g%2 ? -s : s);
            const int line=high ? 2 : s>0 ? 0 : 1;
            const float z=track(line);
            m.p.x=door(g)+(j%3 ? 1 : -1)*(.97f+1.45f*u);
            m.p.z=z+side*(2.21f+w*1.73f);
            m.yaw=(side>0 ? pi : 0)+(u-.5f)*.89f;
            place=Edge;
        }
        m.chair=place==Seat;
        // People following the signs between bridge and side platforms.
        // A few walk the length of a bay while they wait.
        if (!hall && j%7==3 && place!=Seat) {
            const float phase = float(std::fmod(v.clock+u*40.,40.));
            const float shift = clamp(phase-3,0,9)-clamp(phase-23,0,9);
            if ((phase>3 && phase<12) || (phase>23 && phase<32)) {
                m.yaw=phase<12 ? pi/2 : -pi/2;
                m.act=ActWalk; m.leg=Open;
            }
            m.p.x = clamp(m.p.x,-25,high ? 22.f : 25.f)+1.25f*(shift-4.5f);
            if (!high) m.p.z = s*(12.47f+.41f*w);
            else m.p.z=-6.97f-.46f*w;
        }
        const unsigned turn = mix(week+unsigned(place)*817);
        const int row = place==Pair ? int((turn%5+j/12)%5)*2+j%2 : int((turn+(hall ? j/12 : rank/4)+j%2*3)%10);
        const Story& a = stories[place][row];
        const unsigned key = mix(week+seed+row);
        const bool clean = v.hour < 6 && v.hour >= 5.5f && j%2==0 && place!=Seat;
        dress(i,key,clean ? "cleaner" : a.kind,a.manner,a.mien,a.coat);
        const float cycle = a.first+a.second+a.third;
        const double time = v.clock+u*cycle;
        const float t = float(time-std::floor(time/cycle)*cycle);
        if (m.leg!=Open) m.act = clean ? ActSweep : t<a.first ? a.a : t<a.first+a.second ? a.b : a.c;
        if (hall && j>=108 && j<112) m.act=t<a.first ? ActPay : ActBrowse;
        if (m.chair && !(m.act==ActSitRead || m.act==ActSitTalk || m.act==ActChairStill ||
                         m.act==ActComic || m.act==ActDrowse || m.act==ActCrossword || m.act==ActKnit || m.act==ActInspectBoot ||
                         m.act==ActSlump || m.act==ActWeep || (m.act>=ActChair && m.act<=ActChairLaugh))) m.act=ActChairThink;
        m.note = clean ? "She starts at the far end before the boots come in." : a.note;
        m.prop = clean ? nullptr : a.prop;
        if (place == Clock && (m.act==ActLookUp || row==0)) { m.look = {0,13,0}; m.flags |= PersonLooks; }
        if (place == Clock && row == 2 && t<a.first) m.flags |= PersonSpeaks;
        if (place == Pair) {
            if (row<2) m.yaw += pi;
            else { m.look = m.p+Point{-.64f*s,1.54f,0}; m.flags |= PersonLooks; }
        }
        if (m.act==ActDrink || m.act==ActGlass) m.flags |= PersonMug;
        add(i,m);
    }
}

// Each corner has its own bill. Alternate two halves of the bill: a
// minimum of one whole slot off after an appearance, even on re-entry.
void Folk::Work::scenes() {
    const int line = v.room == High ? 2 : 0;
    if (v.hour>=21+40/60.f) {
        const float s = (v.hour-21)*3600;
        const auto lastCall = [&](Event e, float start) {
            const Bill& b = bills[e];
            if (s >= start && s < start+b.duration && (line!=2 || b.bay==2))
                play(b,s-start,mix(week+e),b.bay,line);
        };
        lastCall(Tune,2400); lastCall(Wake,2550); lastCall(Shops,2850);
        lastCall(Round,3050); lastCall(Look,3480);
        return;
    }
    for (int bay = line==2 ? 2 : 0; bay<3; ++bay) {
        const double cycle = bay==2 ? kEvery : 48.;
        const double time = v.clock+(line==2 ? (v.travel && v.travel->full ? -offset(2) : 120.) : bay==0 ? 22. : 0.);
        const int serial = int(std::floor(time/cycle));
        const float t = float(time-serial*cycle);
        const unsigned key = mix(serial*71u+v.seed*11+bay*3);
        if (bay!=2 && (density<.09f || (bay==1 && density < .5f && unit(key)>.4f))) continue;
        if (bay==2 && density<.12f && v.hour<20) continue;
        const int start = bay*10, end = bay==2 ? int(Wake) : start+10;
        unsigned total = 0;
        const Bill* chosen = nullptr;
        for (int j = start; j < end; ++j) {
            const Bill& b = bills[j];
            if (v.hour<b.from || v.hour>=b.to || (j+serial)%2 || (b.event==Class && v.weekday==0)) continue;
            total += b.weight;
            if (mix(key+j)%total < b.weight) chosen = &b;
        }
        if (!chosen) continue;
        const float rate = bay==2 ? 1.f : chosen->duration/48;
        if (t*rate < chosen->duration) play(*chosen,t*rate,key,bay,line);
    }
}
void Folk::Work::play(const Bill& b, float t, unsigned key, int bay, int line) {
    f.scene[bay] = b.name;
    const float d = b.duration, s = line==2 ? -1.f : 1.f;
    const float gy = floor_y(line), gz = track(line);
    Point origin = bay==0 ? Point{-6,0,16} : bay==1 ? Point{6,0,-11.9f} : Point{door(3),gy,gz-3.24f*s};
    int index = 480+bay*12;
    const auto prop = [&](const char* name, Point p, float a = 0) { f.things.push_back({name,p,a,-1}); };
    const auto actor = [&](const char* kind, Point p, float yaw_, Act act, const char* thing = nullptr,
                           Mien mien = MienThought, int on = -1) {
        const int id = index++;
        dress(id,mix(key+id),kind,b.event==Tune ? MannerDrunk : MannerPlain,mien);
        Mark m;
        m.chair = (b.event==Wake || b.event==Lunch) && id==480+bay*12 && act!=ActWalk;
        m.ladder = b.event==Lamp && id==480+bay*12;
        m.p = p; m.yaw = yaw_; m.act = act; m.prop = thing;
        m.fade = clamp(1-(std::min)(t,d-t)*.56f);
        if (on>=0) {
            m.leg = Carriage; m.chair=std::fabs(m.p.z-gz)>.8f; m.line = on; m.serial = trains[on].serial; m.carry = trains[on].x; m.p.x += m.carry;
        } else if (walking(act)) m.leg = Open;
        if (act==ActTalkNervous || act==ActTalkRelaxed) m.flags |= PersonSpeaks;
        if (act==ActDrink) m.flags |= PersonMug;
        add(id,m);
    };
    // Enter separately. Let the business finish, then make a departure.
    const auto join = [&](const char* kind, Point p, float a, Act act, float from, float to,
                          float steps = 3, const char* propName = nullptr, Mien mood = MienThought) {
        const float r = clamp((from-t)*1.21f,0,steps)+clamp((t-to)*1.21f,0,steps);
        if (r>=steps) { ++index; return; }
        p.x -= r*std::sin(a); p.z -= r*std::cos(a);
        const int before = n;
        actor(kind,p,t>to ? pi+a : a,r>0 ? ActWalk : act,propName,mood);
        if (n>before) stage[n-1].mark.fade = (std::max)(stage[n-1].mark.fade,clamp(1-(steps-r)));
    };
    const auto cue = [&](float at, const char* sound, const char* strip) {
        const float length = v.hour>=21+40/60.f ? (v.hour-previousHour)*3600 :
                             float(v.clock-last)*(bay==2 ? 1 : d/48);
        if (!first && t>=at && t-at < length) f.cues.push_back({sound,strip,origin,v.clock});
    };
    switch (b.event) {
    case Music:
        actor("busker",origin,pi,t<61 ? ActGuitar : t<66 ? ActYes : ActStoop);
        if (t<69) prop("df_hat",origin+Point{0,.01f,-.83f});
        for (int i=0;i<6;++i) {
            const float a = (i-2.5f)*.51f, r = i==2 ? 1.48f : 2.24f;
            const Point p = origin-Point{std::sin(a)*r,0,std::cos(a)*r};
            const Act act = i==2 && t>23 && t<26 ? motion[phat] : i==3 ? ActDance :
                            i==5 ? (t<61 ? ActListen : ActMoveOn) : t>55 ? ActClap : ActHearRelaxed;
            join(i==5 ? "railway.m" : i==3 ? "girl" : commuter(key+i),p,a,act,6+i*6.f,54+i*2.4f,2);
        }
        if (t>24 && t<68) prop("df_coin",origin+Point{.05f,.07f,-.81f});
        cue(61,"df_shoes",b.name); break;
    case Wake: case Lunch: {
        const bool wake = b.event==Wake;
        origin = {hallMarks[1].x,0,hallMarks[1].z};
        const float rise = wake ? clamp((t-36)*1.1f,0,11) : 0;
        actor("oldman",origin+Point{0,0,-rise},pi,wake && t<20 ? motion[pdrowse] : rise>0 ? ActWalk :
              wake && t>34 ? ActStandUp : t>26 && t<34 ? ActChairTalk : motion[pscratch],t>26 && !wake ? "df_lunch" : nullptr);
        actor("dog",origin+Point{-.68f,0,-.49f-rise},pi,rise>0 ? ActWalk : ActWait);
        join(wake ? "porter" : "woman",origin+Point{.55f,0,-1.03f},-.48f,t<21 ? ActTalkRelaxed :
             wake ? ActInvite : t<26 ? ActHandOver : ActHearRelaxed,14,33,3,!wake && t<26 ? "df_lunch" : nullptr);
        break;
    }
    case Papers:
        actor("officewoman",origin,pi,t<8 ? ActPapers : t<12 ? ActAghast : t<23 ? motion[pgather] : ActTalkRelaxed);
        for (int i=0;i<3;++i) {
            const float x = (i-1)*1.02f;
            if (t>8 && t<16+i*2) prop("df_leaf",origin+Point{x*.72f,.02f+clamp(9-t),-1},x);
            join(commuter(key+i),origin+Point{x,0,-1.5f},-.58f*x,t<17+i*2 ? ActStoop : ActHandOver,13+i*2.f,24+i*2.f);
        }
        break;
    case Bird:
        origin={-7.28f,0,9.26f};
        join("oldwoman",origin+Point{0,0,1.2f},pi,t<14 ? ActPoint : ActLookUp,6,33);
        join("postman",origin+Point{1,0,1.2f},pi,ActLaughLow,10,27);
        break;
    case Class: case Team: {
        const bool school = b.event==Class;
        const float x = clamp((t-14)*.88f,0,11)-6;
        origin = {x,0,-13.82f};
        for (int i=0;i<(school ? 8 : 5);++i) {
            const bool moving = x>-6 && x<5;
            actor(school ? (i%2 ? "schoolgirl" : "schoolboy") : commuter(key+i),
                  origin+Point{-(i/2)*1.04f,0,(i%2)*.82f},pi/2,moving ? ActWalk :
                  school ? (i%3 ? ActListen : ActShyWave) : i%2 ? motion[pscore] : ActClap,
                  !school && i%2 ? "df_scarf" : nullptr,MienJoy);
        }
        if (school) actor("woman",origin+Point{1.13f,0,.41f},-pi/2,x>-6 && x<5 ? ActWalk : motion[pcount]);
        break;
    }
    case Jump: {
        // The way down, round the foot and to the second pair of doors.
        const bool caught = (key&2)!=0 || (v.travel && v.travel->full);
        origin = {19.5f,0,-3.29f};
        for (int i=0;i<2;++i) {
            Path r;
            r.line=0; r.serial=trains[0].serial;
            r.start({25,0,-3.29f});
            r.go({20.1f,0,-3.29f},Open,2,ActRun);
            r.go({19.5f,0.f,-3.29f},Narrow,.35f,i ? ActRun : motion[pvault]);
            r.go({18.87f,0,-3.29f},Narrow,.35f,i ? ActRun : motion[pvault]);
            r.go({14.7f,0,-1.5f},Narrow,2,ActRun);
            r.go({-14.7f,-17,-1.5f},Belt,15,ActHurry);
            r.go({-16.8f,-17,-1.5f},Open,1,ActRun);
            r.go({-17.1f,-17,5.2f},Open,3.6f,ActRun);
            r.go({door(1)+i*.8f,-17,6.96f},Open,2,ActRun);
            r.hold(i ? ActHalt : ActWinded,5,0);
            if (!caught && !i) {
                r.go({door(1),-16.94f,10.06f},Threshold,2.4f,ActHurry);
                r.hold(ActWinded,30,pi,Carriage);
            } else r.hold(i ? (caught ? ActWriteDown : ActWatch) : ActHandOver,30,i ? -pi/2 : pi/2);
            Mark m = sample(r,(std::max)(0.f,t-i*(caught ? 1.1f : 3.6f)),trains[0]);
            if (i && t<3.62f) { m.act=motion[pwhistle]; m.prop="df_whistle"; m.p.z-=.61f; }
            m.fade=clamp(1-(std::min)(t,d-t));
            const int before=n;
            actor(i ? "railway.m" : "youngman",m.p,m.yaw,m.act);
            if (n>before) stage[n-1].mark = m;
        }
        break;
    }
    case Home: case Truce: {
        const bool truce = b.event==Truce;
        origin = {3.51f,0,14.81f};
        const float hug = truce ? 36.f : 17.f;
        for (int i : {-1,1}) {
            const float gap = .19f+.48f*ease((std::fabs(t-hug)-1)/2);
            const Act a = std::fabs(t-hug)<1.6f ? ActHug : t<hug ?
                (truce ? (t<17 ? ActTalkAngry : ActTalkSad) : ActWave) : ActLaughLow;
            join(i==1 ? "youngwoman" : "youngman",origin+Point{gap*i,0,0},-i*pi/2,a,
                 truce ? 4.f : 13.f,d-6,4,!truce && i>0 ? "df_case" : nullptr,t>hug-2 ? MienJoy : MienTight);
        }
        break;
    }
    case Lamp:
        origin = {7.45f,10.4f,25.44f};
        prop("df_ladder",origin);
        actor("builder",origin+Point{0,1.38f*ease(t/12)*ease((d-t)/12),-.17f},0,t<24 ? ActReach : motion[pbulb]);
        actor("porter",origin+Point{.57f,0,-.82f},-.4f,t<43 ? ActLookUp : ActYes);
        if (t<36) prop("df_bulb",origin+Point{.42f,.23f,-.1f});
        break;
    case Lost:
        origin = {6,0,-7.67f};
        join("woman",origin,0,t<18 ? ActLookRound : motion[pglove],12,21);
        if (t>19 && t<58) prop("df_glove",{6,1.1f,-7.03f});
        join("man",origin,0,t<59 ? ActReach : ActLaughLow,56,70,3,t>=58 ? "df_glove" : nullptr);
        break;
    case Miss: case Blocked: {
        const bool run = b.event==Miss;
        const float x = run ? 2.87f*clamp(kClose+1-t,0,6) : 0;
        if (run && t<30.99f) { join("porter",origin+Point{1,0,-s},pi/2,ActWatch,5,26,2); break; }
        if (run) ++index;
        actor("officeman",origin+Point{x,0,.41f*s},x>0 ? -pi/2 : line==2 ? pi : 0,
              x>0 ? ActRun : run ? ActWinded : t<33 ? ActHoldsBag : ActShrug,nullptr,MienTired);
        if (!run) for (int i : {-1,1}) join("woman",origin+Point{i*.41f,0,.96f*s},
            line==2 ? 0 : pi,t<34 ? ActLetsThrough : ActSorry,24,37,1.36f);
        break;
    }
    case Bye: case Sleep: case Offer: {
        const bool sleep = b.event==Sleep;
        if (v.travel && v.travel->full) {
            // Give the scene to two through passengers already on the manifest.
            // Neither can be in the pair of seats that changes at this stop.
            for (int i=0;i<n;++i) {
                auto& c=stage[i];
                if (c.mark.line!=line || (c.slot!=1522 && c.slot!=1523)) continue;
                if (c.slot==1522) {
                    origin.x=c.mark.p.x-c.mark.carry;
                    c.mark.act=sleep ? (t<40 ? ActDrowse : ActChairNervous) :
                        b.event==Offer ? (t<18 ? ActChairThink : ActInvite) : (t<30 ? ActSitTalk : ActTouchGlass);
                } else if (b.event!=Bye) c.mark.act=t<32 ? ActChairHear : ActPoint;
            }
            if (b.event==Bye) join("youngman",origin,s>0 ? 0 : pi,t<28 ? ActTalkRelaxed : ActWave,11,46,2.1f);
            break;
        }
        const int k = line==2 ? 29 : 11;
        Point a = inCar(line,3,k);
        origin.x = a.x;
        actor(sleep ? "oldman" : "youngwoman",a,line==2 ? pi : 0,
              sleep ? (t<40 ? motion[pdrowse] : ActChairNervous) :
              b.event==Offer ? (t<18 ? ActChairThink : ActInvite) : (t<30 ? ActSitTalk : motion[pwindow]),nullptr,
              sleep ? MienTired : MienFondness,line);
        if (sleep || b.event==Offer)
            actor("woman",{a.x+.26f,gy+kCarFloor,gz},s>0 ? pi : 0,
                  t<32 ? ActListen : ActPoint,nullptr,MienSurprise,line);
        else join("youngman",origin,s>0 ? 0 : pi,t<28 ? ActTalkRelaxed : ActWave,11,46,2.1f);
        break;
    }
    case Wrong:
        actor("man",origin+Point{clamp(t-26,0,18),0,-s},t<26 ? 0 : pi/2,
              t<19 ? ActLookUp : t<26 ? ActDoubleTake : t<44 ? ActWalk : ActBrowse);
        join("railway.f",origin+Point{.7f,0,-1.6f*s},-pi/2,ActPoint,17,30,1.8f);
        break;
    case Tune:
        join("man",origin+Point{0,0,-s},pi/2,t<35 ? motion[pharm] : ActLaughLow,12,46,6,nullptr,MienJoy);
        break;
    case Shops:
        origin = {17.4f,0,18.6f};
        actor("woman",origin,.82f,t<17 ? ActWork : t<21 ? motion[pshutter] : motion[pkeys]);
        prop("df_shutter",origin+Point{.55f,2.3f*(1-ease((t-17)/4)),.5f},.82f);
        break;
    case Round: case Look: {
        const float x = clamp(t-7,0,50)-25;
        origin = {x,gy,gz-4.21f*s};
        actor("porter",origin,x==25 ? -pi/2 : pi/2,x<25 && x>-25 ? ActWalk :
              b.event==Look ? ActLookRound : motion[pkeys],"df_keys",MienTired);
        break;
    }
    default: {
        struct Exchange { Event event; const char *kind,*other,*item; Act a,b,c,answer; };
        static constexpr Exchange little[] = {
            {Dial,"woman","postman",nullptr,ActPay,motion[pcall],ActTalkExcited,ActHearExcited},
            {Parcel,"docker","man","df_parcel",ActHoldsBag,motion[pparcelstring],ActNod,ActHandsOn},
            {Lens,"youngwoman","oldman","df_camera",ActWave,motion[pcamera],ActYes,ActTipCap},
            {Dry,"cleaner","porter",nullptr,ActSweep,motion[pbucket],ActSweep,ActLetsThrough},
            {Change,"oldwoman","postman",nullptr,ActPay,ActHandOver,ActNod,ActPay},
            {Wind,"officeman","oldman",nullptr,ActWatch,ActLookUp,ActNo,ActWatch},
            {Thread,"woman","builder",nullptr,ActDustOff,ActWork,ActLaughLow,ActThink},
            {Edition,"youngman","woman",nullptr,ActPapers,ActLaughLoud,ActRead,ActPoint},
            {Tea,"nurse","man",nullptr,ActGlass,ActDrink,ActBreath,ActCalm},
            {Ink,"officeman","woman",nullptr,ActWriteDown,ActDoubleTake,ActDustOff,ActPoint},
            {Draft,"officewoman","officeman",nullptr,ActPapers,ActStoop,ActRead,ActReach},
            {Directions,"woman","porter",nullptr,motion[pmap],ActAskName,ActYes,ActPoint},
            {Pocket,"docker","oldman",nullptr,ActThink,ActWatch,motion[pticket],ActLaughLow},
            {Radio,"builder","youngman","df_radio",motion[ptune],ActListen,ActCheer,ActClap}
        };
        if (b.event==Dial) origin = phone(5);
        if (b.event==Dry) prop("df_bucket",origin+Point{.52f,0,0});
        for (auto& a : little) if (a.event==b.event) {
            join(a.kind,origin,b.event==Dial ? -pi/6 : pi/2,t<b.at-3 ? a.a : t<b.at+6 ? a.b : a.c,4,d-5,3,a.item);
            join(a.other,origin+Point{1.02f,0,0},-pi/2,t<b.at ? ActListen : t<b.at+6 ? a.answer : ActTalkRelaxed,b.at-5,d-10);
        }
        break;
    }
    }
    cue(b.at,b.sound,b.event==Music ? nullptr : b.name);
}

// One-metre bins. Keep lateral displacement from the previous tick and
// let it die away gradually after passing. The route stays the reference
// for a narrow doorway. The player is never pushed by this code.
// Once the train has been brought home one of its passengers stands at an open door and lifts his hat to her.
void Folk::Work::aboard_at_twelve() {
    if (!v.glad || v.midnight<1 || v.midnight>=kGhostGone || !v.outside) return;
    const int line=v.room==High ? 2 : 1, id=431;
    const float t=v.midnight, x=v.room==High ? -18.f : 16.f;
    int gate=0;                         // the door nearest the lattice she looks through
    for (int i=1;i<8;++i) if (std::fabs(door(i)-x)<std::fabs(door(gate)-x)) gate=i;
    const Train q=ghost(t);
    const float run=v.room==High ? q.x : -q.x;
    dress(id,mix(2347),"oldman");
    Mark m;
    m.p={door(gate)+run,floor_y(line)+kCarFloor-car_sink(t),track(line)+.84f};
    m.yaw=std::atan2(v.lara.x-m.p.x,v.lara.z-m.p.z);
    m.act=(t>43 && t<51) || (t>kGhostGo-6 && t<kGhostGo+5) ? ActLiftCap : ActWait;
    m.line=line; m.trainLine=line; m.serial=-1; m.leg=Carriage; m.carry=run;
    left[roomOf(v.room,m.p)]=1;         // nobody else is let in at this hour
    add(id,m);
}
void Folk::Work::settle() {
    constexpr int width = 128;
    const float run=float(std::fmod(v.clock*kStairPace,.4));
    int head[width*64], next[cap], prior[width*64], link[cap];
    Point old[cap]; bool done[cap]={};
    std::memset(prior,-1,sizeof prior);
    const auto bin = [=](Point q) { return (int(q.x+256)&127)+width*(int(q.z+256)&63); };
    std::memset(head,-1,sizeof head);
    int order[cap], priority[cap], off[4] = {};
    for (int j=0;j<n;++j) {
        auto& a = stage[j];
        if (!a.fresh) {
            const Walker& earlier = walkers[a.slot];
            old[j] = earlier.at;
            if (a.mark.leg==Carriage && earlier.leg==Carriage) old[j].x += a.mark.carry-earlier.carry;
            old[j].y = a.mark.p.y;
            const int cell = bin(old[j]);
            link[j] = prior[cell]; prior[cell] = j;
        }
        const int rank = a.mark.leg==Carriage || a.mark.chair || a.mark.leg==Belt || a.mark.leg==Threshold ? 0 :
                         a.slot>=520 && a.mark.leg==Pause ? 1 :
                         a.mark.leg==Open ? 3 : 2;
        priority[j] = rank;
        ++off[rank];
    }
    for (int i=1;i<4;++i) off[i] += off[i-1];
    for (int j=n-1;j>=0;--j) order[--off[priority[j]]]=j;
    for (int h0=0;h0<n;++h0) {
        const int j = order[h0];
        done[j]=true;
        Cast& c = stage[j];
        Mark& m = c.mark;
        Walker& w = walkers[c.slot];
        const Room room = roomOf(v.room,m.p);
        if (m.leg==Pause || c.fresh) {
            if (!c.fresh && c.slot>=520 && w.leg==Pause && dist2(w.at-m.p)<1.f &&
                std::fabs(m.p.y-w.at.y)<.1f && dist2(v.lara-w.at)>2 && !m.chair) m.p=w.at;
            else station.fit(m.p,m,room,run);
        }
        // Most people in a queue are still on their last clear mark.
        // They have priority over the walkers who will pass them.
        if (!c.fresh && c.slot>=520 && room!=High && m.leg==Pause && w.leg==Pause &&
            dist2(w.at-m.p)<.000001f && std::fabs(w.at.y-m.p.y)<.001f &&
            dist2(v.lara-m.p)>2.f) {
            const int cell=bin(m.p);
            next[j]=head[cell]; head[cell]=j;
            w.aim=m.p;
            send(c);
            continue;
        }
        const Point a = m.p;
        const bool free = m.leg==Open || m.leg==Pause;
        Point p = a;
        if (!c.fresh) {
            Point error = w.at-w.aim;
            const float h = dist2(error);
            if (h>.00001f) {
                const float k = c.slot>=520 && m.leg==Pause ? 0.f : (std::min)(1.f, (free ? .018f : .036f)/std::sqrt(h));
                p.x += error.x*(1-k); p.z += error.z*(1-k);
            }
        }
        if (!c.fresh && free && dist2(w.at-w.aim)>.11f && (c.slot<520 || m.leg==Open)) {
            const Point delta=a-w.at;
            const float d=len(delta.x,delta.z);
            if (d>.07f) {
                p.x=w.at.x+.073f*delta.x/d;
                p.z=w.at.z+.073f*delta.z/d;
            }
        }
        if (m.leg!=Carriage && std::fabs(a.y-v.lara.y)<1.35f && dist2(p-v.lara)<1.8f) {
            Point to = v.lara-p;
            if (m.leg==Open && !c.fresh) {
                const Point dir = a-w.aim;
                const float cross = dir.x*to.z-dir.z*to.x;
                if (dir.x*to.x+dir.z*to.z>0 && std::fabs(cross)<.033f) {
                    const float k = cross>0 ? .51f : -.51f;
                    p.x += dir.z*k; p.z -= dir.x*k;
                }
            }
            clearPost(p,v.lara.x,v.lara.z,.54f);
            m.look = v.lara+Point{0,1.48f,0}; m.flags |= PersonLooks;
        }
        // The tangent step can take several ticks to rejoin the route.
        const float trainMove = w.leg==Carriage && m.leg==Carriage ? m.carry-w.carry : 0;
        const Point before = {w.at.x+trainMove,a.y,w.at.z};
        const float advance = m.act==ActRun ? .145f : .094f;
        const auto limit = [&]() {
            const float d = dist2(p-before);
            if (!c.fresh && d>advance*advance && free) {
                const float k = advance/std::sqrt(d);
                p.x = before.x+(p.x-before.x)*k; p.z = before.z+(p.z-before.z)*k;
            }
        };
        floorSpace(p,m,room);
        limit();
        const auto clear = [&](Point at) {
            if (std::fabs(at.y-v.lara.y)<1.35f && dist2(at-v.lara)<.25f && m.leg!=Carriage) return false;
            const int x = int(at.x+255.51f), z = int(at.z+255.51f);
            for (int b=0;b<4;++b) {
                const int cell = ((x+(b&1))&127)+width*((z+(b>>1))&63);
                for (int k=head[cell];k>=0;k=next[k]) {
                    const Point u=walkers[stage[k].slot].at;
                    if (std::fabs(at.y-u.y)<1.88f && dist2(at-u)<.2135f) return false;
                }
                for (int k=prior[cell];k>=0;k=link[k]) if (!done[k]) {
                    if (std::fabs(at.y-old[k].y)<1.88f && dist2(at-old[k])<.2135f) return false;
                }
            }
            return true;
        };
        // Only visit bins touched by a shoulder disc. Corrections use the
        // previous neighbour's solved position, not its timetable.
        for (int pass=0;pass<4 && m.leg!=Belt && m.leg!=Carriage && m.leg!=Threshold;++pass) {
            bool hit = false;
            const int x = int(p.x+255.51f), z = int(p.z+255.51f);
            for (int b=0;b<4;++b) {
                const int h = ((x+(b&1))&127)+width*((z+(b>>1))&63);
                for (int k=head[h];k>=0;k=next[k]) {
                    const Walker& other = walkers[stage[k].slot];
                    const Point u = other.at;
                    if (std::fabs(u.y-p.y)>1.88f) continue;
                    const float l = dist2(p-u);
                    if (l >= .47f*.47f) continue;
                    {
                        if (!c.fresh && l>.01f && pass<2) {
                            const Point dir = a-w.aim;
                            const float side = (p.x-u.x)*dir.z-(p.z-u.z)*dir.x;
                            const float k0 = side>=0 ? .41f : -.41f;
                            p.x += dir.z*k0; p.z -= dir.x*k0;
                        }
                        clearPost(p,u.x,u.z,.477f);
                    }
                    hit = true;
                }
            }
            if (!hit) break;
            floorSpace(p,m,room);
            limit();
            if (pass==2 && free) {
                // A corner can trap alternating projections. Try the
                // other shoulder before letting the queue back up.
                p.x += .064f*std::cos(m.yaw); p.z -= .064f*std::sin(m.yaw);
                floorSpace(p,m,room);
                limit();
            }
        }
        const bool onFoot=free || m.leg==Narrow;
        if (onFoot && (m.leg!=Pause || dist2(p-a)>.000001f)) station.fit(p,m,room,run);
        const bool stuck = !c.fresh && walking(m.act) && dist2(p-before)<.00006f && dist2(a-before)>.006f;
        if (onFoot && !m.chair && !m.ladder && (stuck || !clear(p))) {
            // Reserve the previous footprints of people not yet stepped. When a
            // lane is full choose a short tangent, or yield this tick altogether.
            const Point base = c.fresh ? a : before;
            const float dx = a.x-base.x, dz = a.z-base.z;
            const float length = len(dx,dz);
            const Point dir = length>.001f ? Point{dx/length,0,dz/length} : Point{1,0,0};
            const float sign = w.key%2 ? 1.f : -1.f;
            const Point across{sign*dir.z,0,-sign*dir.x};
            const float step = c.fresh ? .5f : .060f;
            constexpr float offset[][2]={{.84f,.54f},{.84f,-.54f},{.44f,.9f},{.44f,-.9f},{0,1},{0,-1},
                                        {-.5f,.86f},{-.5f,-.86f},{-.87f,.5f},{-.87f,-.5f},{-1,0},{1,0}};
            bool found=false;
            for (int test=0;test<(c.fresh ? 36 : 12);++test) {
                const auto& o=offset[test%12];
                Point probe=base+(dir*o[0]+across*o[1])*(step*(c.fresh ? float(1+test/12) : 1.f/(1+test/12)));
                floorSpace(probe,m,room);
                if (!c.fresh && (dist2(probe-before)>.009f || dist2(probe-before)<.0001f)) continue;
                if (!clear(probe)) continue;
                station.fit(probe,m,room,run);
                if (!c.fresh && dist2(probe-before)<.0001f) continue;
                if (m.leg==Narrow && dist2(probe-a)>.22f) continue;
                if (!clear(probe)) continue;
                p=probe; found=true; break;
            }
            if (!found && !c.fresh && clear(before) && (free || dist2(before-a)<.22f)) {
                p=before; station.fit(p,m,room,run);
            }
        }
        if (m.leg==Belt || m.leg==Threshold || m.leg==Carriage) p=a;
        if (room==Hall && std::fabs(p.x-19.5f)<1.06f && std::fabs(a.z)<6.6f && a.y<.1f) {
            if (m.leg==Narrow) p.z=clamp(p.z,a.z-.3f,a.z+.3f);
            else if (a.x>20.45f && p.x<20.45f) { p.x=20.45f; station.fit(p,m,room,run); }
        }
        // Reserve a second tread behind a rider when two trains feed
        // the same lane. Both continue at the speed of the chain.
        if (m.leg==Belt) {
            const float dir=m.ascending ? 1.f : -1.f;
            if (!c.fresh && w.leg==Belt) {
                const float shift=(w.at.x-w.aim.x)*dir;
                p.x+=dir*shift*clamp((kStairTop-dir*p.x)/1.7f);
            }
            for (int pass=0;pass<4;++pass) {
                bool busy=false;
                for (int b=0;b<2;++b) {
                    int cell=((int(p.x+255.51f)+b)&127)+width*(int(p.z+256)&63);
                    for (int k=head[cell];k>=0;k=next[k]) {
                        const Walker& other=walkers[stage[k].slot];
                        if (other.leg==Belt && std::fabs(other.at.z-p.z)<.4f &&
                            std::fabs(other.at.x-p.x)<.47f) busy=true;
                    }
                }
                if (!busy || std::fabs(p.x-dir*.4f)>kStairTop) break;
                p.x-=dir*.4f;
            }
        }
        if (m.leg==Belt && std::fabs(p.y-v.lara.y)<1 && dist2(p-v.lara)<.34f) {
            const float lane=1.75f*std::round(a.z/1.75f);
            p.z=lane+(v.lara.z<lane ? .338f : -.338f);
            if (dist2(p-v.lara)<.30f) p.x=v.lara.x+std::copysign(std::sqrt(.30f-sq(p.z-v.lara.z)),p.x-v.lara.x);
        }
        if (m.leg==Narrow && dist2(p-a)>.25f) {
            float k=.499f/std::sqrt(dist2(p-a));
            p=a+(p-a)*k;
        }
        if (!free) station.fit(p,m,room,run);
        if (m.leg==Narrow && !c.fresh && dist2(p-before)>.021f && dist2(a-before)<.49f) {
            Point nearStep=before+(p-before)*(.122f/std::sqrt(dist2(p-before)));
            station.fit(nearStep,m,room,run);
            if (clear(nearStep)) p=nearStep;
        }
        // A reservation may have been overtaken by a train wave. Look
        // round the nearest shoulder, keeping the chosen side until past.
        const bool fixed=m.chair || m.ladder || !onFoot;
        const bool held=!fixed && !c.fresh && walking(m.act) && dist2(p-before)<.00006f;
        w.blocked=held ? w.blocked+1 : 0;
        if (!fixed && (w.blocked>12 || (m.leg==Narrow && !clear(p)))) {
            const float sign=w.key%2 ? 1.f : -1.f;
            float u=.069f*sign,v0=0;
            for (int i=0;i<12;++i) {
                const float x=u*.5f-v0*.8660254f;
                v0=u*.8660254f+v0*.5f; u=x;
                if (i==6) { u*=1.98f; v0*=1.98f; }
                Point test=(c.fresh ? p : before)+Point{u,0,v0};
                floorSpace(test,m,room);
                station.fit(test,m,room,run);
                if (m.leg==Narrow && dist2(test-a)>.25f) continue;
                if (!clear(test)) continue;
                p=test;
                break;
            }
        }
        const int h = bin(p);
        next[j] = head[h]; head[h] = j;
        w.aim = a;
        m.p = p;
        send(c);
    }
}
void Folk::Work::send(Cast& c) {
    Walker& w = walkers[c.slot];
    Mark& m = c.mark;
    Person& q = w.q;
    q.was = q.now;
    PersonState& a = q.now;
    float carry = 0;
    const bool towed = m.leg==Belt && (m.tow.x!=0 || m.tow.z!=0);
    if (!c.fresh && !towed && m.leg==w.leg && (m.leg==Carriage || m.leg==Belt))
        carry = m.leg==Belt ? std::copysign(kStairPace*dt,m.carry-w.carry) : m.carry-w.carry;
    if (!c.fresh && !towed && m.leg==Belt && w.leg!=Belt && m.act==ActRail) carry=m.p.x-w.at.x;
    const Point drift = c.fresh ? Point{} : towed ? Point{m.tow.x,0,m.tow.z} : Point{carry,0,0};
    const Point since_ = m.p-w.at;
    const float dx = since_.x-drift.x, dz = since_.z-drift.z;
    const float d = c.fresh ? 0 : len(dx,dz);
    // The rail clip braces both palms on a horizontal bar. On the moving
    // stairs the handrail is beside the rider, so keep the hands free.
    if (m.leg==Belt && m.act==ActRail) {
        constexpr Act riding[]={ActWait,ActListen,ActThink,ActHoldsBag,ActStand,ActLookUp,ActWait};
        m.act=riding[w.key%7];
    }
    // The people renderer already equips a few acts with its own mesh.
    // Use hands with no built-in object for the station's loose models.
    if (m.prop) {
        if (m.act==ActPhoto) m.act=ActHigh;
        else if (m.act==ActSitRead) m.act=ActChairThink;
        else if (m.act==ActWork || m.act==ActHandOver || m.act==ActPapers) m.act=ActHandsOn;
    }
    const bool flow = walking(m.act);
    if (!c.fresh && d>.004f && !flow) m.act=ActWalk;
    if (flow && d<.002f && !c.fresh) m.act = ActWait;
    if (d>.003f && walking(m.act)) m.yaw = std::atan2(dx,dz);
    if (m.reaction>=0 && d<.006f) m.act=Act(m.reaction);
    if (!c.fresh) {
        float change = (frame.city ? yaw-m.yaw : m.yaw)-a.yaw;
        while (change>pi) change -= 2*pi;
        while (change< -pi) change += 2*pi;
        a.yaw += clamp(change,-.29f,.29f);
    } else a.yaw = frame.city ? yaw-m.yaw : m.yaw;
    if (walking(m.act)) a.walked += d;
    if (c.fresh || m.act!=a.act) {
        q.before = c.fresh ? uint8_t(m.act) : a.act;
        q.before_manner = uint8_t(w.manner);
        a.since = c.fresh && m.act!=ActWalk ? unit(w.key)*1.3f : 0;
    } else a.since += dt;
    a.act = uint8_t(m.act); a.mien = uint8_t(m.expression==MienPlain ? w.mien : m.expression); a.manner = uint8_t(w.manner);
    a.flags = uint8_t(m.flags|PersonCovered); a.felt = 190;
    if (c.fresh) w.enter = first || m.leg==Carriage ? 0.f : 1.f;
    w.enter = clamp(w.enter-.045f);
    a.signs = uint8_t(int((std::max)(m.fade,w.enter)*127)*SignFade);
    const Point p = world(frame,m.p);
    a.p[0] = p.x; a.p[1] = p.y; a.p[2] = p.z;
    // Whoever crosses a sill stands on no car, so only what really carries him counts.
    const Point left_ = world(frame,m.p-drift);
    a.rides[0] += p.x-left_.x; a.rides[1] += p.z-left_.z;
    if (m.flags&PersonLooks) {
        const Point look = world(frame,m.look);
        a.look[0] = look.x; a.look[1] = look.y; a.look[2] = look.z;
    }
    if (c.fresh) q.was = a;
    if (m.prop) {
        const bool leftHand=!std::strcmp(m.prop,"df_knitting") || !std::strcmp(m.prop,"df_comic");
        Point grip=hands[a.act][leftHand ? 0 : 1];
        const float turn=frame.city ? yaw-a.yaw : a.yaw;
        float angle=turn;
        if (!std::strncmp(m.prop,"df_case",7)) { grip.y-=.37f; angle+=pi/2; }
        if (!std::strcmp(m.prop,"df_violin")) grip.y-=.75f;
        if (!std::strcmp(m.prop,"df_whistle")) angle-=pi/2;
        float u=std::cos(turn),z=std::sin(turn);
        Point at=m.p+Point{u*grip.x+z*grip.z,grip.y,u*grip.z-z*grip.x};
        f.things.push_back({m.prop,at,angle,int(f.people.size()),c.fresh ? Point{} : since_});
    }
    f.trace.push_back({w.key,roomOf(v.room,w.aim),m.p,m.line,m.serial,m.note,carry,flow,m.chair,m.ladder,m.leg==Threshold,m.leg==Belt,m.ascending,m.trainLine});
    f.people.push_back(q);
    w.at = m.p; w.carry = m.carry; w.leg = m.leg;
}
Folk::Folk() : work(new Work(*this)) {
    people.reserve(cap); trace.reserve(cap); cues.reserve(kFeet+4); things.reserve(cap+16);
}
Folk::~Folk() = default;
void Folk::step(const Visit& v, const Frame& frame) {
    Work& a = *work;
    people.clear(); trace.clear(); cues.clear(); things.clear();
    for (auto& b : scene) b = nullptr;
    a.first = a.tick==1 || a.v.seed!=v.seed || v.clock<a.last || v.clock-a.last>.2 ||
              (a.v.room!=v.room && (v.room>=High || a.v.room>=High)) || frame.city!=a.frame.city;
    midnight(*this,v,a.first || a.v.midnight<0 ? v.midnight-dt : a.v.midnight);
    a.previousHour = a.v.hour;
    a.v = v; a.frame = frame; a.n = 0; ++a.tick;
    a.yaw = std::atan2(frame.az,-frame.ax);
    a.week = mix(v.seed+int(v.hour)+24*v.weekday);
    const float h=v.hour;
    auto wave=[&](float start,float end) { return ease(1.f+1.5f*(std::min)(h-start,end-h)); };
    const float peak=v.weekday>0 && v.weekday<6 ? (std::max)(wave(8,9.25f),wave(17.25f,18.75f)) : 0.f;
    const float day=.33f*ease((h-5.35f)/1.65f)*ease((22-h)/2.6f);
    a.density=day+(1-day)*peak;
    if (v.travel) a.density=bustle(v.hour,v.weekday==0);
    const bool closed = shut(v.hour);
    if (v.hour>=21+40/60.f && !closed) a.density = bustle(v.hour,v.weekday==0)*clamp((22-v.hour)*3);
    a.left[Hall] = closed ? (v.hour>=22 || v.hour<1 ? 6 : 0) : int(560*a.density+.5f);
    a.left[Deep] = int(420*a.density+.5f);
    a.left[High] = int(140*a.density+.5f);
    a.left[Ride] = int(44*a.density+.5f);
    if (v.midnight>=0 && v.midnight<kGhostGone) a.left[Hall] = 0;
    const bool service=v.travel && v.travel->full;
    if (service && v.room>=Ride) {
        a.left[v.room]=cap;
        if (v.room==Ride) a.carriages(v.line);
        else if (!closed) {
            for (int l=firstLine(v.room);l<lastLine(v.room);++l) { a.carriages(l); a.changers(l); }
            a.marked();
        }
        a.platform();
        // The old station's fitted collision grid has no meaning in these rooms.
        for (int i=0;i<a.n;++i) a.send(a.stage[i]);
        a.last=v.clock;
        return;
    }
    if (service) {
        // A carriage entering the bore must not empty the platform.
        // Reserve its seats separately and count only those actually on foot.
        const int deepPlaces=a.left[Deep], highPlaces=a.left[High], hallPlaces=a.left[Hall];
        a.left[Deep]+=216; a.left[High]+=108; a.left[Hall]+=64;
        for (int l=firstLine(v.room);l<lastLine(v.room);++l) { a.carriages(l); if (!closed) a.changers(l); }
        int feet[kRooms]={};
        for (int i=0;i<a.n;++i) if (a.stage[i].mark.leg!=Carriage)
            ++feet[roomOf(v.room,a.stage[i].mark.p)];
        a.left[Deep]=(std::max)(0,deepPlaces-feet[Deep]);
        a.left[High]=(std::max)(0,highPlaces-feet[High]);
        a.left[Hall]=(std::max)(0,(std::min)(hallPlaces-feet[Hall],cap-a.n-a.left[Deep]-2));
    }
    if (closed) {
        if (v.room<=Deep && a.left[Hall]) a.streetLife(a.left[Hall]);
    } else {
        for (int i=0;i<3;++i) a.trains[i] = train(i,v.clock,v.hour);
        if (v.room==Ride) a.trainsAt(v.line);
        else {
            if (v.hour>=21+58/60.f) {
                a.left[Deep] = a.left[High] = v.hour<21+3558/3600.f ? 1 : 0;
                a.left[Hall] = 6;
                a.scenes();
                if (v.room<=Deep) a.streetLife(6);
            } else {
                a.scenes();
                if (v.room==High) { if (!service) a.trainsAt(2); a.waiting(High); }
                else {
                    if (!service) { a.trainsAt(0); a.trainsAt(1); }
                    a.streetLife(int(340*a.density+.5f));
                    a.waiting(Hall); a.waiting(Deep);
                }
            }
        }
    }
    a.aboard_at_twelve();
    a.platform();
    a.settle();
    a.pigeons();
    a.last = v.clock;
}
} } }
