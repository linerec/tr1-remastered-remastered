// What Lara can do in the public library (the card catalogue), the Nordic seamen's church (a candle, the harmonium, the
// guest book) and Mrs Pellow's kitchen (the kettle, a word, the Admiral). laras_home/city/places_d.py leaves the marks,
// things_d.py the models, sound_rooms_d.py the sounds. See city_rooms_play.h.
#include "city_rooms_play.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "almanac.h"
#include "common.h"
#include "machine_paint.h"
#include "year.h"

namespace trmod { namespace city { namespace play {
namespace {
constexpr uint32_t FWD = 1, BACK = 2, LEFT = 4, RIGHT = 8, WALK = 15;
constexpr float kPi = 3.14159265f;
float unit01(float x) { return (std::min)(1.f, (std::max)(0.f, x)); }
float smooth(float x) { x = unit01(x); return x * x * (3 - 2 * x); }
float toward(float now, float want, float step) { return now < want ? (std::min)(want, now + step) : (std::max)(want, now - step); }
// A place in a mark's own frame: x along the wall, y up, z out of it.
void at_mark(const Mark& m, float x, float y, float z, float* out) {
    const float c = std::cos(m.yaw), s = std::sin(m.yaw);
    out[0] = m.p[0] + x * c + z * s; out[1] = m.p[1] + y; out[2] = m.p[2] - x * s + z * c;
}
// Rolled about its own z, then turned: x y z w.
void turn_roll(float yaw, float roll, float* q) {
    const float a = yaw * .5f, b = roll * .5f;
    q[0] = std::sin(a) * std::sin(b); q[1] = std::sin(a) * std::cos(b); q[2] = std::cos(a) * std::sin(b); q[3] = std::cos(a) * std::cos(b);
}
void put(std::vector<roomgl::Extra>& e, int room, const char* name, const float* p, float yaw = 0, float roll = 0, float scale = 1) {
    roomgl::Extra x;
    x.room = room; x.model = model(name); x.scale = scale;
    if (x.model < 0) return;
    memcpy(x.p, p, 12);
    turn_roll(yaw, roll, x.q);
    e.push_back(x);
}
float roll01(uint32_t& d) { d = d * 1664525u + 1013904223u; return float(d >> 8) / 16777216.f; }

// ================================================================================================ clocks
// The hands of the library's great clock, of the two ships' clocks in the church (the second one keeps the time at home,
// an hour on) and of the one on Mrs Pellow's mantelpiece; and the ticking of whichever is near.
class Clock final : public Thing {
    struct Face { Mark m; float ahead = 0; };
    std::vector<Face> face_;
    bool looked_ = false;
    float beat_ = 0, scale_ = 1, loud_ = 1;
    int which_ = 0;
    void find(Play& p) {
        if (looked_) return;
        looked_ = true;
        const struct { const char* n; float ahead; } all[2] = {{"dclock_c", 0}, {"dclock_1", 1}};
        for (const auto& q : all) { Face f; f.m = p.mark(q.n); f.ahead = q.ahead; if (f.m.there) face_.push_back(f); }
        const bool hall = p.name == "library", church = p.name == "sjomannskirke";
        scale_ = hall ? 1.f : church ? .27f : .125f;
        loud_ = hall ? 1.f : church ? .30f : .45f;
    }
public:
    bool step(Play&, bool, uint32_t, uint32_t, float) override { return false; }
    void idle(Play& p, float dt) override {
        find(p);
        if (face_.empty()) return;
        beat_ += dt;
        if (beat_ < 1) return;
        beat_ = std::fmod(beat_, 1.f);
        p.sound("d_tick", face_[0].m.p, loud_);
        which_ ^= 1;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        find(p);
        for (const Face& f : face_) {
            const float h = std::fmod(p.hour + f.ahead + 24.f, 12.f), min = (h - std::floor(h)) * 60;
            float a[3], b[3];
            at_mark(f.m, 0, 0, .001f, a);
            at_mark(f.m, 0, 0, .001f + .012f * (std::max)(.25f, scale_), b);
            put(e, p.at, "d_hand_h", a, f.m.yaw, -h / 12 * 2 * kPi, scale_);
            put(e, p.at, "d_hand_m", b, f.m.yaw, -min / 60 * 2 * kPi, scale_);
        }
    }
};

// ================================================================================================ the library: the cards
// Everything on them is made up. The remarks are the librarians', in pencil, over ninety years.
struct Card {
    const wchar_t *head, *title, *print, *shelf, *note;     // as typed
    const wchar_t *ko, *ko_note;
};
const Card kCards[] = {
    {L"ABLETT, Rev. C.", L"Fog: a personal history", L"Kingsmere, 1887.  312 p.  No illustrations.", L"551.575", L"Illustrations were intended.", L"\uc548\uac1c: \uac1c\uc778\uc801\uc778 \uc5ed\uc0ac", L"\uc0bd\ud654\ub97c \ub123\uc744 \uc0dd\uac01\uc740 \uc788\uc5c8\ub2e4\uace0 \ud568."},
    {L"BARROW, Enid", L"Knots I have regretted", L"London, 1931.  96 p.", L"623.888", L"Came back tied.", L"\ud6c4\ud68c\ud558\ub294 \ub9e4\ub4ed\ub4e4", L"\ubb36\uc778 \ucc44\ub85c \ubc18\ub0a9\ub428."},
    {L"BRINE, Capt. O.", L"Sailing by smell", L"Portsmouth, 1904.  Folding maps, scented.", L"623.89", L"See also: Wrecks, local.", L"\ub0c4\uc0c8\ub85c \ud558\ub294 \ud56d\ud574", L"\uc9c0\uc5ed \ub09c\ud30c\uc120 \ud56d\ubaa9\ub3c4 \ubcf4\uc2dc\uc624."},
    {L"CLAMP & SON", L"The compleat bollard. 3 vols", L"Kingsmere, 1922.", L"627.2", L"Vol. II is holding open the door of Local History.", L"\ub9d0\ub69d \ub300\uc804 (\uc804 3\uad8c)", L"2\uad8c\uc740 \ud5a5\ud1a0\uc0ac\uc2e4 \ubb38\uc744 \uad34\uace0 \uc788\uc74c."},
    {L"CROFT, L.", L"Eleven days to read a bell", L"Kingsmere, 1993.  212 p.  One map, on a biscuit packet.", L"916.88", L"Whoever has it out is always late with it. It is catching.", L"\uc885 \ud558\ub098 \uc77d\uc73c\ub7ec \uc5f4\ud558\ub8e8", L"\ube4c\ub824 \uac04 \uc0ac\ub78c\uc740 \uaf2d \ub2a6\uac8c \ubc18\ub0a9\ud568. \uc62e\ub294 \ubaa8\uc591."},
    {L"CROFT, L.", L"The slow post", L"Kingsmere, 1995.  188 p.", L"914.897", L"A postman in Inari has written to ask whether there is any reply.", L"\ub290\ub9b0 \uc6b0\ud3b8", L"\uc774\ub098\ub9ac\uc758 \uc9d1\ubc30\uc6d0\uc774 \ub2f5\uc7a5\uc740 \uc5c6\ub290\ub0d0\uace0 \ud3b8\uc9c0\ub85c \ubb3c\uc5b4 \uc634."},
    {L"DREW, Miss P.", L"A short walk to the end of the pier", L"Kingsmere, 1958.  40 p.", L"914.2", L"Ends abruptly.", L"\ubd80\ub450 \ub05d\uae4c\uc9c0 \uc9e7\uc740 \uc0b0\ucc45", L"\uac11\uc790\uae30 \ub05d\ub0a8."},
    {L"EGGLESTON, H.", L"Herring: the later novels", L"Hull, 1974.  6 vols.", L"F EGG", L"Nobody has finished the earlier ones.", L"\uccad\uc5b4: \ud6c4\uae30 \uc18c\uc124\ub4e4", L"\ucd08\uae30 \uc18c\uc124\uc744 \ub2e4 \uc77d\uc740 \uc0ac\ub78c\uc774 \uc544\uc9c1 \uc5c6\uc74c."},
    {L"FELL, Dr J.", L"On stairs", L"Oxford, 1899.", L"690", L"Kept on the top shelf. Ask.", L"\uacc4\ub2e8\uc5d0 \uad00\ud558\uc5ec", L"\ub9e8 \uc704 \uce78\uc5d0 \uc788\uc74c. \uc9c1\uc6d0\uc5d0\uac8c \ubd80\ud0c1\ud560 \uac83."},
    {L"FIRTH, M.", L"Your budgerigar and the law", L"Leeds, 1962.", L"636.686", L"On loan to a Mrs Pellow since 1988. We have stopped asking.", L"\uc789\uaf2c\uc640 \ubc95\ub960", L"1988\ub144\ubd80\ud130 \ud3a0\ub85c \ubd80\uc778\uc774 \ub300\ucd9c \uc911. \ub3c5\ucd09\uc740 \ud3ec\uae30\ud568."},
    {L"GANNET, A.", L"Teach yourself silence", L"London, 1966.  With a gramophone record.", L"418", L"The record is missing. This may be the point.", L"\ub3c5\ud559 \uce68\ubb35", L"\uc74c\ubc18 \ubd84\uc2e4. \uc5b4\uca4c\uba74 \uadf8\uac8c \uc694\uc810\uc77c\uc9c0\ub3c4."},
    {L"HALE, R.", L"A dictionary of tides, A to M", L"Bristol, 1949.", L"551.46", L"N to Z is expected at high water.", L"\ubb3c\ub54c \uc0ac\uc804, A~M", L"N~Z\ub294 \ub9cc\uc870 \ub54c \ub4e4\uc5b4\uc62c \uc608\uc815."},
    {L"HOBB, G.", L"Which screw?", L"Kingsmere, 1971.  Many diagrams.", L"621.882", L"The most borrowed book in the building. Also the least returned.", L"\uc5b4\ub290 \ub098\uc0ac\uc77c\uae4c?", L"\ub300\ucd9c 1\uc704. \ubbf8\ubc18\ub0a9\ub3c4 1\uc704."},
    {L"ISLIP, D.", L"The town that moved slightly", L"Kingsmere, 1983.", L"L 942", L"By four feet, to the east. The Council disagrees.", L"\uc0b4\uc9dd \uc6c0\uc9c1\uc778 \ub9c8\uc744", L"\ub3d9\ucabd\uc73c\ub85c 1\ubbf8\ud130 \ub0a8\uc9d3. \uc2dc\uc758\ud68c\ub294 \ubd80\uc778\ud568."},
    {L"KNAPP, Prof. E.", L"Invisible ink through the ages", L"Edinburgh, 1938.", L"652.8", L"Appears to be blank. Do not withdraw.", L"\ud22c\uba85 \uc789\ud06c\uc758 \uc5ed\uc0ac", L"\ubc31\uc9c0\ub85c \ubcf4\uc784. \ud3d0\uae30\ud558\uc9c0 \ub9d0 \uac83."},
    {L"LARK, S.", L"How to leave a party", L"London, 1927.", L"395", L"Four pages.", L"\ud30c\ud2f0\uc5d0\uc11c \ub098\uac00\ub294 \ubc95", L"\ucd1d 4\ucabd."},
    {L"LOOM, E.", L"The other door: hidden rooms in country houses", L"Bath, 1936.  Plans.", L"728.8", L"The young lady from the manor has corrected p.\u00a088. She was right.", L"\ub610 \ud558\ub098\uc758 \ubb38: \uc2dc\uace8 \uc800\ud0dd\uc758 \uc228\uc740 \ubc29", L"\uc800\ud0dd \uc544\uac00\uc528\uac00 88\ucabd\uc744 \uace0\uccd0 \uc801\uc5c8\uc74c. \uadf8\ucabd\uc774 \ub9de\uc558\uc74c."},
    {L"MERE, J.", L"Rain: the Kingsmere years. 14 vols", L"Kingsmere, 1901-34.", L"551.577", L"Vols 1 to 9 water damaged.", L"\ube44: \ud0b9\uc2a4\ubbf8\uc5b4 \uc2dc\ub300 (\uc804 14\uad8c)", L"1~9\uad8c \uce68\uc218 \ud53c\ud574."},
    {L"MUMFORD, T.", L"Great lifts of the world", L"Derby, 1969.", L"621.877", L"Goes up. Comes down. Recommended.", L"\uc138\uacc4\uc758 \uc704\ub300\ud55c \uc2b9\uac15\uae30", L"\uc62c\ub77c\uac14\ub2e4\uac00 \ub0b4\ub824\uc634. \ucd94\ucc9c."},
    {L"NOAKES, W.", L"The dullest men of Lincolnshire", L"Lincoln, 1948.  Portraits.", L"920", L"All of them have written to thank us.", L"\ub9c1\ucee8\uc154\uc5d0\uc11c \uac00\uc7a5 \uc2ec\uc2ec\ud55c \uc0ac\ub78c\ub4e4", L"\ub2f9\uc0ac\uc790 \uc804\uc6d0\uc774 \uac10\uc0ac \ud3b8\uc9c0\ub97c \ubcf4\ub0c4."},
    {L"PARGETER, L.", L"Owls of the night bus", L"Leicester, 1977.", L"598.97", L"Sightings after closing time are not evidence.", L"\uc2ec\uc57c\ubc84\uc2a4\uc758 \uc62c\ube7c\ubbf8", L"\uc220\uc9d1 \ubb38 \ub2eb\uc740 \ub4a4\uc758 \ubaa9\uaca9\ub2f4\uc740 \uc99d\uac70\uac00 \uc544\ub2d8."},
    {L"QUILL, H.", L"Sh", L"Kingsmere, 1979.", L"025.5", L"By the present Librarian. One copy. It is enough.", L"\uc26c", L"\ud604 \uad00\uc7a5 \uc9c0\uc74c. \ud55c \ubd80. \uadf8\uac78\ub85c \ucda9\ubd84\ud568."},
    {L"ROPER, N.", L"Lost property: an autobiography", L"London, 1990.", L"920 ROP", L"Handed in by the driver of the 14.", L"\ubd84\uc2e4\ubb3c: \uc790\uc11c\uc804", L"14\ubc88 \ubc84\uc2a4 \uae30\uc0ac\uac00 \uac00\uc838\ub2e4 \uc90c."},
    {L"STRAKER, J.", L"Ships I could not read", L"Kingsmere, 1909.  As told to his typist.", L"L 920", L"Our founder. The spelling is the typist's.", L"\ub0b4\uac00 \uc77d\uc9c0 \ubabb\ud55c \ubc30\ub4e4", L"\uc124\ub9bd\uc790\uc758 \ucc45. \ub9de\ucda4\ubc95\uc740 \ud0c0\uc790\uc218\uc758 \uac83."},
    {L"TARN, B.", L"Beer and the moral life", L"Kingsmere, 1890.", L"178 / 663", L"Shelved under both.", L"\ub9e5\uc8fc\uc640 \ub3c4\ub355\uc801 \uc0b6", L"\uc591\ucabd \uc11c\uac00\uc5d0 \ub2e4 \uaf42\uc544 \ub460."},
    {L"TRIMBLE, A.", L"The trousers of the Admiralty", L"London, 1926.", L"391.1", L"Some letting out in chapter six.", L"\ud574\uad70\ubd80\uc758 \ubc14\uc9c0", L"6\uc7a5\uc5d0\uc11c \ud488\uc744 \uc870\uae08 \ub298\ub9bc."},
    {L"UNDERHILL, F.", L"Tombs, and how to be let out of them", L"London, 1934.", L"913", L"The author's second book. There was no third.", L"\ubb34\ub364, \uadf8\ub9ac\uace0 \ub098\uc624\ub294 \ubc95", L"\uc800\uc790\uc758 \ub450 \ubc88\uc9f8 \ucc45. \uc138 \ubc88\uc9f8\ub294 \uc5c6\uc74c."},
    {L"VANE, Capt. I.", L"An atlas of places I have not been", L"Kingsmere, 1911.", L"912", L"The blue is sea. So is most of the rest.", L"\uac00 \ubcf4\uc9c0 \ubabb\ud55c \uacf3\ub4e4\uc758 \uc9c0\ub3c4", L"\ud30c\ub780 \ub370\ub294 \ubc14\ub2e4. \ub098\uba38\uc9c0\ub3c4 \uac70\uc758 \ubc14\ub2e4."},
    {L"WHITLOCK, A.", L"The vegetarian butcher", L"Kingsmere, 1995.", L"F WHI", L"Moved to Fiction at the family's request.", L"\ucc44\uc2dd\ud558\ub294 \uc815\uc721\uc810 \uc8fc\uc778", L"\uac00\uc871\uc758 \uc694\uccad\uc73c\ub85c \uc18c\uc124 \uc11c\uac00\ub85c \uc62e\uae40."},
    {L"YARROW, M.", L"Zebras: the last word", L"Whitby, 1953.", L"599.72", L"It was not, but it is the end of the drawer.", L"\uc5bc\ub8e9\ub9d0: \ub9c8\uc9c0\ub9c9 \ub9d0", L"\ub9c8\uc9c0\ub9c9\uc740 \uc544\ub2c8\uc5c8\uc9c0\ub9cc, \uc11c\ub78d\uc740 \uc5ec\uae30\uc11c \ub05d."},
};
constexpr int kAll = int(sizeof kCards / sizeof kCards[0]);

class Lookup final : public Thing {
    char letter_;
    int first_ = 0, last_ = 0, now_ = 0;
    float open_ = 0, t_ = 0;
    bool on_ = false;
    Mark front_;
    int drawn_ = -1, drawn_ko_ = -1;
    float x_ = 0;                                           // of the drawer, along the front
    static constexpr float kUp = .202f;
public:
    explicit Lookup(char letter) : letter_(letter) {
        const wchar_t from = letter == 'a' ? L'A' : letter == 'h' ? L'H' : L'P', to = letter == 'a' ? L'G' : letter == 'h' ? L'O' : L'Z';
        first_ = kAll;
        for (int i = 0; i < kAll; ++i) if (kCards[i].head[0] >= from && kCards[i].head[0] <= to) { first_ = (std::min)(first_, i); last_ = i; }
        now_ = first_;
        x_ = letter == 'a' ? -.455f : letter == 'h' ? .065f : .585f;
    }
    void begin(Play& p) override {
        front_ = p.mark("drawers");
        on_ = true; t_ = 0;
        float s[3];
        at_mark(front_, x_, kUp, .1f, s);
        p.sound("d_drawer", s, .9f);
        p.say("lookup_keys");
    }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt;
        open_ = toward(open_, 1, dt * 2.4f);
        if (!front_.there) { on_ = false; return false; }
        float s[3];
        at_mark(front_, x_, kUp, .1f, s);
        if (t_ > .5f && ((fresh & (FWD | BACK)) || t_ > 600)) {
            on_ = false;
            p.sound("d_drawer", s, .8f);
            p.say("lookup_shut");
            return false;
        }
        const int to = pressed && t_ > .5f ? 1 : fresh & RIGHT ? 1 : fresh & LEFT ? -1 : 0;
        if (!to) return true;
        if (now_ + to > last_) {                            // the drawer has been read
            now_ = first_;
            on_ = false;
            p.sound("d_drawer", s, .8f);
            p.say("lookup_end");
            return false;
        }
        now_ = (std::max)(first_, now_ + to);
        p.sound("d_card", s, .9f);
        return true;
    }
    void idle(Play&, float dt) override { on_ = false; open_ = toward(open_, 0, dt * 2.6f); }
    bool view(float* from, float* look) override {
        if (!on_ || !front_.there) return false;
        at_mark(front_, x_, kUp + .50f, .78f, from);
        at_mark(front_, x_, kUp - .02f, .16f, look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        if (open_ <= 0) return;
        if (!front_.there) front_ = p.mark("drawers");
        float s[3];
        at_mark(front_, x_, kUp, .003f + .34f * smooth(open_), s);
        put(e, p.at, "d_drawer", s, front_.yaw);
    }
    bool page(std::vector<uint32_t>& rgba, int& w, int& h, uint64_t& of) override {
        if (!on_ || open_ < .9f) return false;
        const bool ko = quest_in_korean();
        w = 1360; h = 900;
        of = 0xD0C0000u + uint64_t(now_) * 2 + (ko ? 1 : 0);
        if (drawn_ == now_ && drawn_ko_ == int(ko) && rgba.size() == size_t(w) * h) return true;
        drawn_ = now_; drawn_ko_ = int(ko);
        const Card& c = kCards[now_];
        paint::Canvas v(w, h);
        const uint32_t ink = 0xFF2A2622, red = 0xFFB8483C, line = 0x60789CB4, pencil = 0xFF5A5E68;
        // The ones behind it, and its shadow.
        v.box(212, 130, 940, 560, 0xFFC9BA92, 6);
        v.box(206, 142, 950, 560, 0xFFD8CAA2, 6);
        v.box(236, 118, 118, 40, 0xFFA9C4CC, 6);
        v.text(std::wstring(1, c.head[0]), L"Courier New", 26, ink, 236, 121, 118, paint::Canvas::CENTRE, true);
        v.box(208, 166, 960, 566, 0x50000000, 8);
        v.box(200, 158, 960, 566, 0xFFEFE5C8, 6);
        for (int i = 0; i < 9; ++i) v.line(200, 268.f + i * 46, 1160, 268.f + i * 46, line, 1.6f);
        v.line(200, 222, 1160, 222, red, 2.2f);
        v.line(330, 158, 330, 724, red, 2.2f);
        v.disc(680, 690, 15, 15, 0xFF1C1612);
        v.ring(680, 690, 16, 0x70A08C60, 2);
        v.text(c.shelf, L"Courier New", 25, ink, 212, 182, 116, paint::Canvas::LEFT, true, false, true, .92f);
        v.text(c.head, L"Courier New", 34, ink, 346, 178, 800, paint::Canvas::LEFT, true);
        const float high = v.text(c.title, L"Courier New", 33, ink, 382, 234, 760, paint::Canvas::LEFT, true, false, true);
        v.text(c.print, L"Courier New", 25, 0xFF5C544A, 382, 246 + high, 760, paint::Canvas::LEFT, true, false, true);
        v.turn(-1.6f, 660, 560);
        v.text(c.note, L"Segoe Print", 31, pencil, 356, 420, 780, paint::Canvas::LEFT, false, false, true);
        v.turn(0, 0, 0);
        v.ring(1078, 652, 44, 0x90B04038, 3);
        v.ring(1078, 652, 34, 0x90B04038, 1.6f);
        v.text(L"KINGSMERE", L"Georgia", 9, 0xB0B04038, 1034, 638, 88, paint::Canvas::CENTRE, true);
        v.text(L"LIBRARY", L"Georgia", 9, 0xB0B04038, 1034, 652, 88, paint::Canvas::CENTRE, true);
        wchar_t s[32];
        swprintf_s(s, L"%d / %d", now_ - first_ + 1, last_ - first_ + 1);
        v.text(s, L"Courier New", 20, 0xFF8A7C60, 1040, 176, 104, paint::Canvas::RIGHT);
        if (ko) {                                           // a slip laid under it for whoever reads Korean
            v.box(200, 742, 960, 118, 0xE8221E1A, 8);
            v.text(c.ko, L"Malgun Gothic", 32, 0xFFF4EBD8, 224, 752, 912, paint::Canvas::CENTRE, true);
            v.text(c.ko_note, L"Malgun Gothic", 26, 0xFFD8CDB4, 224, 802, 912, paint::Canvas::CENTRE);
        }
        rgba = v.rgba();
        return true;
    }
};

// ================================================================================================ the church
constexpr int kCups = 16;
int lit_ = 5;                                               // others have been here before her. Stays while the game runs
class Candle final : public Thing {
    Mark cup_[kCups], board_;
    bool looked_ = false;
    float t_ = 0, at_[3], flicker_ = 0;
    int stage_ = 0, word_ = 0;
    uint32_t dice_ = 77;
    float lean_[kCups + 1] = {};
    void find(Play& p) {
        if (looked_) return;
        looked_ = true;
        for (int i = 0; i < kCups; ++i) cup_[i] = p.mark("cand" + std::to_string(i));
        board_ = p.mark("candboard");
    }
public:
    explicit Candle(const float* p) { memcpy(at_, p, 12); }
    void begin(Play& p) override {
        find(p);
        t_ = 0;
        stage_ = lit_ < kCups ? 0 : 2;
        if (stage_ == 0) p.sound("d_match", at_, 1); else p.say("candle_full");
    }
    bool step(Play& p, bool, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt;
        if ((fresh & WALK) && t_ > .4f) {                   // she has struck the match: nobody walks off with it
            if (stage_ == 0) light(p);
            return false;
        }
        if (stage_ == 0 && t_ > 1.25f) light(p);
        return t_ < (stage_ == 2 ? 2.5f : 5.f);
    }
    void light(Play& p) {
        stage_ = 1;
        if (lit_ < kCups) ++lit_;
        static const char* const kSay[3] = {"candle_1", "candle_2", "candle_3"};
        p.say(kSay[word_++ % 3], std::to_wstring(lit_ + 1));        // with the big one
    }
    void idle(Play& p, float) override { find(p); }
    bool view(float* from, float* look) override {
        if (!board_.there) return false;
        const float s = smooth(t_ / 6.f);
        at_mark(board_, .30f - .12f * s, .04f, 1.62f - .22f * s, from);
        at_mark(board_, 0, -.22f, .30f, look);
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        find(p);
        flicker_ += 1.f / 30;
        if (board_.there) put(e, p.at, ("d_glow" + std::to_string(lit_)).c_str(), board_.p, board_.yaw);
        for (int i = 0; i < kCups; ++i) {
            if (!cup_[i].there || i >= lit_) continue;
            put(e, p.at, "d_candle", cup_[i].p, float(i) * 1.7f);
            // Flames keep their own time, and now and then one ducks.
            lean_[i] += (roll01(dice_) - .5f) * .10f - lean_[i] * .16f;
            const float tall = 1 + .07f * std::sin(flicker_ * (3.1f + i * .37f) + i) + lean_[i] * .9f;
            float f[3] = {cup_[i].p[0], cup_[i].p[1] + .084f, cup_[i].p[2]};
            put(e, p.at, "d_lick", f, float(i) * 1.7f, lean_[i] * 1.6f, tall);
        }
    }
};

class Harmonium final : public Thing {
    Mark stool_;
    float t_ = 0, at_[3];
    bool said_ = false;
public:
    explicit Harmonium(const float* p) { memcpy(at_, p, 12); }
    void begin(Play& p) override { stool_ = p.mark("organ"); t_ = 0; said_ = false; p.sound("room_chair", at_, .7f); p.say("harmonium_1"); }
    bool step(Play& p, bool pressed, uint32_t, uint32_t, float dt) override {
        t_ += dt;
        if (t_ > 1.4f) {
            p.music = "d_hymn";
            p.music_gain = smooth((t_ - 1.4f) / 1.2f);
            memcpy(p.music_p, at_, 12);
            p.hush = .45f * smooth((t_ - 1.4f) / 2.f);
        }
        if (t_ > 27.5f && !said_) { said_ = true; p.say("harmonium_2"); }
        return !(pressed && t_ > 1.f);
    }
    bool seated() const override { return true; }
    bool view(float* from, float* look) override {
        if (!stool_.there) return false;
        const float s = std::sin(t_ * .62f) * .010f, r = std::sin(t_ * .11f) * .10f;
        at_mark(stool_, 0, .27f + s, .10f, from);           // she faces the notes
        at_mark(stool_, r, .14f + s, -.70f, look);
        return true;
    }
};

// ================================================================================================ Mrs Pellow
struct Said { const char* key; int parts; };
const Said kPellow[] = {{"pellow_1", 2}, {"pellow_2", 2}, {"pellow_4", 2}, {"pellow_6", 1}, {"pellow_3", 2}, {"pellow_8", 1}, {"pellow_5", 2}, {"pellow_7", 1}, {"pellow_9", 2}, {"pellow_11", 1},
                        {"pellow_10", 1}, {"pellow_12", 2}};
constexpr int kLines = int(sizeof kPellow / sizeof kPellow[0]);
int next_line = 0, next_bird = 0, tea_day = -1;             // she does not repeat herself before she has said it all
float bird_talks = 0;                                       // the Admiral is at it
float cups_full = 0;                                        // seconds until they are washed up
bool tea_time(const Play& p) { return p.hour > 15.75f && p.hour < 17.2f; }
class Voice {                                               // one thing she says, in one or two breaths
    Said now_ = {"pellow_1", 1};
    float t_ = 0;
    int part_ = 0;
public:
    void begin(Play& p) {
        if (tea_time(p) && tea_day != p.day) { tea_day = p.day; now_ = {"pellow_four", 1}; }
        else now_ = kPellow[next_line++ % kLines];
        t_ = 0; part_ = 1;
        p.say(now_.key);
    }
    bool step(Play& p, float dt) {                          // false when she has finished
        t_ += dt;
        if (part_ < now_.parts && t_ > 4.6f) { ++part_; t_ = 0; p.say(std::string(now_.key) + "b"); }
        return part_ < now_.parts || t_ < 4.2f;
    }
};
void bird_speaks(Play& p, const float* at, int which = -1) {
    static const char* const kSay[5] = {"admiral_1", "admiral_4", "admiral_2", "admiral_3", "admiral_5"};
    p.say(kSay[(which >= 0 ? which : next_bird++) % 5]);
    p.sound("d_budgie", at, 1);
    bird_talks = 2.2f;
}

class Talk final : public Thing {
    Voice v_;
    float t_ = 0;
public:
    void begin(Play& p) override { t_ = 0; v_.begin(p); }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt;
        if ((fresh & WALK) || (pressed && t_ > 1.f)) return false;
        return v_.step(p, dt);
    }
};

class Admiral final : public Thing {
    Mark perch_;
    float t_ = 0, wait_ = 6, pose_t_ = 0, hop_ = 1;
    int pose_ = 0;
    float along_ = 0, from_ = 0, to_ = 0;                   // where on his perch
    void find(Play& p) { if (!perch_.there) perch_ = p.mark("perch"); }
    void live(Play& p, float dt) {
        bird_talks = (std::max)(0.f, bird_talks - dt);
        pose_t_ -= dt;
        if (pose_t_ < 0) {
            pose_ = int(p.unit() * 2.99f);
            pose_t_ = bird_talks > 0 ? .14f + .12f * p.unit() : .7f + 3.f * p.unit() * p.unit();
            if (hop_ >= 1 && p.unit() < .28f) { from_ = along_; to_ = (p.unit() - .5f) * .19f; hop_ = 0; }
        }
        if (hop_ < 1) { hop_ = (std::min)(1.f, hop_ + dt * 5.5f); along_ = from_ + (to_ - from_) * smooth(hop_); }
    }
public:
    void begin(Play& p) override { find(p); t_ = 0; bird_speaks(p, perch_.p); }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        live(p, dt);
        t_ += dt;
        return !(((fresh & WALK) || pressed) && t_ > .5f) && t_ < 4.6f;
    }
    void idle(Play& p, float dt) override {
        find(p);
        live(p, dt);
        if ((wait_ -= dt) < 0) { wait_ = 11 + 26 * p.unit(); if (perch_.there) { p.sound("d_budgie", perch_.p, .45f); bird_talks = 1.4f; } }
    }
    bool view(float* from, float* look) override {
        if (!perch_.there) return false;
        for (int i = 0; i < 3; ++i) { from[i] = perch_.p[i]; look[i] = perch_.p[i]; }
        from[0] += perch_.p[0] > 0 ? -.20f : .20f; from[1] += .10f; from[2] += .74f;
        look[1] += .03f;
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        find(p);
        if (!perch_.there) return;
        static const char* const kPose[3] = {"d_budgie_a", "d_budgie_b", "d_budgie_c"};
        const float q[3] = {perch_.p[0] + along_, perch_.p[1] + .035f * std::sin(hop_ * kPi) * (hop_ < 1), perch_.p[2]};
        put(e, p.at, kPose[pose_], q, perch_.yaw + (pose_ == 1 ? .25f : 0.f), 0, .25f);
    }
};

// The kettle: gas, a mutter, the whistle; the pot goes round; she says one of her things, and the Admiral has the last word.
class Kettle final : public Thing {
    Mark hob_, pot_, cup_l_, cup_h_, cake_;
    float t_ = 0, at_[3], talk_ = 0;
    int stage_ = 0;                                         // 0 matches, 1 on the ring, 2 pouring, 3 she talks, 4 he answers, 5 nothing
    Voice v_;
    bool on_ = false, talking_ = false;
    void find(Play& p) {
        if (pot_.there) return;
        hob_ = p.mark("hob"); pot_ = p.mark("teapot_m"); cup_l_ = p.mark("cup_l"); cup_h_ = p.mark("cup_h"); cake_ = p.mark("cake_m");
    }
    void go(int s) { stage_ = s; t_ = 0; }
public:
    explicit Kettle(const float* p) { memcpy(at_, p, 12); }
    void begin(Play& p) override {
        find(p);
        on_ = true; go(0);
        p.sound("d_gas", hob_.there ? hob_.p : at_, 1);
        p.say("kettle_on");
    }
    void end() { on_ = false; stage_ = 5; }
    bool step(Play& p, bool, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt;
        if (!hob_.there || !pot_.there) { end(); return false; }
        if ((fresh & WALK) && (stage_ > 0 || t_ > .6f)) { end(); return false; }        // she turns it off herself; it is her kettle
        switch (stage_) {
        case 0: if (t_ > 1.1f) { go(1); p.sound("d_boil", hob_.p, 1); } return true;
        case 1: if (t_ > 8.9f) { go(2); cups_full = 0; p.say("kettle_pour"); } return true;
        case 2: {
            const float was = t_ - dt;
            if (was < .7f && t_ >= .7f) p.sound("d_pour", cup_h_.p, 1);
            if (was < 3.1f && t_ >= 3.1f) p.sound("d_pour", cup_l_.p, 1);
            if (was < 4.4f && t_ >= 4.4f) p.say("kettle_cup");
            if (t_ > 4.9f) cups_full = 240;
            if (t_ > 8.8f) { go(3); v_.begin(p); }
            return true;
        }
        case 3: if (!v_.step(p, dt)) { go(4); const Mark b = p.mark("perch"); if (b.there) bird_speaks(p, b.p); } return true;
        default: if (t_ > 4.4f) { end(); return false; } return true;
        }
    }
    void idle(Play& p, float dt) override { find(p); on_ = false; cups_full = (std::max)(0.f, cups_full - dt); }
    bool view(float* from, float* look) override {
        if (!on_ || !pot_.there) return false;
        // From the cooker to the table; there she sits across from the light.
        const float side = hob_.p[0] > 0 ? 1.f : -1.f;
        const float a[3] = {hob_.p[0] - side * .62f, 1.52f, hob_.p[2] + 1.02f}, la[3] = {hob_.p[0], .98f, hob_.p[2]};
        const float b[3] = {pot_.p[0] - side * .55f, 1.42f, pot_.p[2] + .98f}, lb[3] = {pot_.p[0] + side * .10f, .84f, pot_.p[2] - .10f};
        const float k = stage_ < 2 ? 0.f : stage_ == 2 ? smooth(t_ / 1.1f) : 1.f, close = stage_ == 1 ? .16f * smooth(t_ / 8.f) : 0.f;
        for (int i = 0; i < 3; ++i) {
            from[i] = a[i] + (la[i] - a[i]) * close;
            from[i] += (b[i] - from[i]) * k;
            look[i] = la[i] + (lb[i] - la[i]) * k;
        }
        const float up = stage_ >= 3 ? smooth(stage_ == 3 ? t_ / 1.6f : 1.f) : 0.f;             // and then she looks up at her
        look[1] += .16f * up; look[2] -= .55f * up;
        return true;
    }
    void show(Play& p, std::vector<roomgl::Extra>& e, std::vector<roomgl::Screen>&) override {
        find(p);
        if (on_ && ((stage_ == 0 && t_ > .5f) || (stage_ == 1 && t_ < 8.4f)) && hob_.there) put(e, p.at, "d_flame", hob_.p, t_ * 3.f, 0, .96f + .06f * std::sin(t_ * 31));
        if (!pot_.there) return;
        // The pot, in its place or over a cup.
        float q[3] = {pot_.p[0], pot_.p[1], pot_.p[2]}, yaw = pot_.yaw, roll = 0;
        if (on_ && stage_ == 2) {
            const Mark& c = t_ < 2.9f ? cup_h_ : cup_l_;
            const float t = t_ < 2.9f ? t_ : t_ - 2.4f, up = smooth(t / .6f) * (1 - smooth((t - 2.3f) / .5f));
            const float dx = c.p[0] - pot_.p[0], dz = c.p[2] - pot_.p[2], l = (std::max)(.01f, std::hypot(dx, dz));
            const float over[3] = {c.p[0] - dx / l * .155f, c.p[1] + .115f, c.p[2] - dz / l * .155f};
            for (int i = 0; i < 3; ++i) q[i] += (over[i] - q[i]) * up;
            q[1] += .05f * std::sin(up * kPi);
            float want = std::atan2(-dz, dx);               // its spout is along x
            while (want - yaw > kPi) want -= 2 * kPi;
            while (want - yaw < -kPi) want += 2 * kPi;
            yaw += (want - yaw) * smooth(t / .4f) * (1 - smooth((t - 2.4f) / .4f));
            roll = -.62f * smooth((t - .4f) / .4f) * (1 - smooth((t - 1.9f) / .4f));
        }
        put(e, p.at, "d_teapot_cosy", q, yaw, roll);
        const bool pouring = on_ && stage_ == 2, h = cups_full > 0 || (pouring && t_ > 1.4f), l = cups_full > 0 || (pouring && t_ > 3.8f);
        put(e, p.at, h ? "d_cup_tea" : "d_cup_dry", cup_h_.p, 3.4f);
        put(e, p.at, l ? "d_cup_tea" : "d_cup_dry", cup_l_.p, .6f);
        if (tea_time(p) && cake_.there) put(e, p.at, "d_cake", cake_.p, cake_.yaw);
    }
};

// ================================================================================================ a word; something to look at closely
class Word final : public Thing {
    std::vector<std::string> keys_;
    const char* sound_;
    float p_[3], t_ = 0;
    size_t k_ = 0;
public:
    Word(std::vector<std::string> keys, const char* sound, const float* p) : keys_(std::move(keys)), sound_(sound) { memcpy(p_, p, 12); }
    void begin(Play& p) override { t_ = 0; p.say(keys_[k_++ % keys_.size()]); if (sound_) p.sound(sound_, p_, .8f); }
    bool step(Play&, bool, uint32_t, uint32_t, float dt) override { return (t_ += dt) < .4f; }
};
class Look final : public Thing {                           // from: where her eyes go; look: what is there; any key ends it
    std::string key_;
    float from_[3], look_[3], t_ = 0, lens_;
    bool on_ = false;
public:
    Look(std::string key, const float* from, const float* look, float lens) : key_(std::move(key)), lens_(lens) { memcpy(from_, from, 12); memcpy(look_, look, 12); }
    void begin(Play& p) override { on_ = true; t_ = 0; p.say(key_); p.sound("d_card", look_, .6f); }
    bool step(Play& p, bool pressed, uint32_t, uint32_t fresh, float dt) override {
        t_ += dt;
        p.lens = lens_;
        if (t_ > .5f && (pressed || (fresh & WALK))) on_ = false;
        return on_;
    }
    void idle(Play&, float) override { on_ = false; }
    bool view(float* from, float* look) override { if (!on_) return false; memcpy(from, from_, 12); memcpy(look, look_, 12); return true; }
};

// Mrs Pellow turns the leaf on the first, and strikes out every night what has been. Over the one laid by for March (paint_d.py).
void month(paint::Canvas& c, int today) {
    const auto d = almanac::date(today);
    const int first = today - d.day + 1, before = almanac::date(first).weekday, m = d.month - 1;
    static const wchar_t* const name[] = {L"JANUARY", L"FEBRUARY", L"MARCH", L"APRIL", L"MAY", L"JUNE", L"JULY", L"AUGUST", L"SEPTEMBER", L"OCTOBER", L"NOVEMBER", L"DECEMBER"};
    static const int many[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    static const uint32_t over[] = {0xFF8C9CB0, 0xFF78AAD2, 0xFF58A4E0, 0xFF6C8CB8}, under[] = {0xFFD8DCE0, 0xFFF0DCB4, 0xFFF8E8C0, 0xFFF0B878}, sea[] = {0xFF50687C, 0xFF467896, 0xFF2C86A8, 0xFF3C5A78},
        land[] = {0xFFDCE2E6, 0xFF605C54, 0xFF5C7044, 0xFF7C5C3C};
    const int q = d.month == 12 || d.month < 3 ? 0 : d.month < 6 ? 1 : d.month < 9 ? 2 : 3;
    const uint32_t ink = 0xFF1E1E24, red = 0xFF782824, blue = 0xFF1E3C96;
    c.box(0, 0, 480, 696, 0xFFF4F0E2);
    for (int y = 0; y < 174; y += 3) {
        uint32_t t = 0xFF000000;
        for (int k = 0; k < 24; k += 8) t |= uint32_t(float(over[q] >> k & 255) + (float(under[q] >> k & 255) - float(over[q] >> k & 255)) * float(y) / 174.f) << k;
        c.box(18, 18.f + float(y), 444, 3.5f, t);
    }
    c.box(18, 192, 444, 84, sea[q]);
    c.shape({228, 204, 408, 186, 462, 228, 462, 276, 198, 276}, land[q]);
    c.shape({288, 198, 306, 72, 336, 72, 354, 198}, 0xFFF0EEE6);
    c.shape({298.5f, 126, 343.5f, 126, 347, 150, 295, 150}, 0xFFBE322C);
    c.box(309, 52, 24, 20, 0xFF3A3C40); c.box(313, 56, 16, 14, 0xFFF8E090);
    c.text(L"GARRETT & SON   COAL   PARAFFIN", L"Arial", 23, red, 0, 284, 480, paint::Canvas::CENTRE, true, false, false, .92f);
    c.text(std::wstring(name[m]) + L" 1997", L"Times New Roman", 46, ink, 0, 312, 480, paint::Canvas::CENTRE, true);
    static const wchar_t* const head[] = {L"M", L"T", L"W", L"T", L"F", L"S", L"S"};
    for (int i = 0; i < 7; ++i) c.text(head[i], L"Arial", 25, i > 4 ? red : 0xFF3C3C42, 24.f + 63 * i, 367, 57, paint::Canvas::CENTRE, true);
    const float high = before + many[m] > 35 ? 40.f : 48.f;
    int tuesdays = 0;
    for (int day = 1; day <= many[m]; ++day) {
        const int k = day - 1 + before;
        const float x = 24.f + 63 * float(k % 7), y = 402.f + high * float(k / 7);
        c.text(std::to_wstring(day), L"Arial", 27, k % 7 == 6 ? red : 0xFF28282E, x, y, 40, paint::Canvas::LEFT);
        const bool feet = k % 7 == 1 && ++tuesdays == 2;
        if (k % 7 == 6) c.text(L"M.", L"Segoe Print", 21, blue, x + 30, y + 4, 40);
        if (feet || day == 19 || day == 24) c.oval(x + 16, y + 16, 24, 19, blue, 2.4f);
        if (feet) c.text(L"feet", L"Segoe Print", 17, blue, x + 38, y + 10, 50);
        if (day == 19) c.text(L"H.", L"Segoe Print", 23, blue, x + 40, y + 8, 40);
        if (day < d.day) c.line(x - 3, y + 27, x + 33, y + 4, 0xB0505058, 2.2f);
    }
    c.text(L"M. = Michael rings, 3 pm (gone midnight there)", L"Segoe Print", 18, blue, 0, 656, 480, paint::Canvas::CENTRE, false, false, false, .95f);
}
class Calendar final : public Thing {
    Look look_;
    float at_[3], side_;
public:
    Calendar(const float* p, float side, const float* from, const float* look) : look_("calendar_1", from, look, 1.9f), side_(side) { memcpy(at_, p, 12); }
    void begin(Play& p) override { look_.begin(p); }
    bool step(Play& p, bool pressed, uint32_t keys, uint32_t fresh, float dt) override { return look_.step(p, pressed, keys, fresh, dt); }
    void idle(Play& p, float dt) override { look_.idle(p, dt); }
    bool view(float* from, float* look) override { return look_.view(from, look); }
    void show(Play& p, std::vector<roomgl::Extra>&, std::vector<roomgl::Screen>& s) override {
        static std::vector<uint32_t> px;
        static int of = -1;
        const int day = year::today();
        if (of != day) {
            of = day;
            paint::Canvas c(480, 696);
            month(c, day);
            px = c.rgba();
        }
        roomgl::Screen q = {};
        q.picture = canvas("d_month", 480, 696, px, uint64_t(of) + 1);
        if (q.picture < 0) return;
        q.room = p.at; q.s1 = q.t1 = 1; q.rough = .75f;
        q.o[0] = at_[0] + side_ * (.60f - .0185f); q.o[1] = at_[1] - .076f; q.o[2] = at_[2] - .128f * side_;
        q.u[2] = .256f * side_; q.v[1] = .371f;
        s.push_back(q);
    }
};

std::unique_ptr<Thing> make_d(const std::string& what, const float* p) {
    const auto is = [&](const char* s) { return what == s; };
    if (what.compare(0, 7, "lookup_") == 0 && what.size() > 7) return std::make_unique<Lookup>(what[7]);
    if (is("dclock")) return std::make_unique<Clock>();
    if (is("candle_d")) return std::make_unique<Candle>(p);
    if (is("harmonium")) return std::make_unique<Harmonium>(p);
    if (is("coffee_d")) return std::make_unique<Word>(std::vector<std::string>{"coffee_1", "coffee_2", "coffee_3", "coffee_4"}, "cups", p);
    if (is("guestbook")) {                                  // the stand looks into the room; she bends over it from there
        const float from[3] = {p[0], p[1] + .40f, p[2] - .30f}, look[3] = {p[0], p[1], p[2] + .09f};
        return std::make_unique<Look>("guest_1", from, look, 1.f);
    }
    if (is("calendar_d")) {
        const float side = p[0] > 0 ? 1.f : -1.f, from[3] = {p[0] + side * .02f, p[1] + .10f, p[2]}, look[3] = {p[0] + side * .60f, p[1] + .10f, p[2]};
        return std::make_unique<Calendar>(p, side, from, look);
    }
    if (is("pellow")) return std::make_unique<Talk>();
    if (is("admiral")) return std::make_unique<Admiral>();
    if (is("kettle_d")) return std::make_unique<Kettle>(p);
    return nullptr;
}
const Registered r1("lookup_", make_d), r2("dclock", make_d), r3("candle_d", make_d), r4("harmonium", make_d), r5("coffee_d", make_d), r6("guestbook", make_d), r7("calendar_d", make_d),
    r8("pellow", make_d), r9("admiral", make_d), r10("kettle_d", make_d);
}
} } }
