// What one of them thinks of Lara before she has done anything, how word of a deed reaches those who were not there, and
// the eight gauges that follow. Part of city_mind_news.cpp.
//
// She is somebody one has heard of. How much depends on the set, the paper and the pictures; what one makes of it on
// one's temper. Nothing of that is kept: it is reckoned when asked, and only what happened is written down.

// ---- how much of her he has seen, 0..1: from his own habits (minds.py: fame), and what was on lately
struct Shown { int16_t doy; float hour; uint8_t paper; uint8_t much; };                 // much: of a hundred, for whoever saw it
constexpr Shown kShown[] = {                                // the year's programmes and pages with her in them
    {99, 20.0f, 0, 14}, {131, 9.0f, 1, 8}, {158, 21.0f, 0, 16}, {214, 8.0f, 1, 9}, {257, 19.5f, 0, 14}, {301, 21.5f, 0, 12}, {346, 8.0f, 1, 10}};
bool watches(const Person& p, uint32_t c, uint32_t what) { return share(dice(c, what), 0xA1) * 15 < float(p.roads & 15); }
bool reads(const Person& p, uint32_t c, uint32_t what) { return share(dice(c, what), 0xA2) * 15 < float(p.roads >> 4); }
float exposure(uint32_t c, const Person& p, double minute) {
    if (g.world.exposure) return g.world.exposure(c, minute);
    float e = float(p.fame) / 100;
    const double days = minute / 1440;
    for (uint32_t i = 0; i < sizeof kShown / sizeof *kShown; ++i) {
        const Shown& q = kShown[i];
        const double at = double(q.doy - 87) + q.hour / 24, ago = days - at;
        if (ago < 0 || ago > 60) continue;                  // two months on one has forgotten the programme
        if (q.paper ? reads(p, c, 0x5000u + i) : watches(p, c, 0x5000u + i)) e += .01f * q.much * float(1 - ago / 60);
    }
    return clamp(e, 0.f, 1.f);
}
// The eight as they stand before anything has happened between them.
void start_of(uint32_t c, const Person& p, double minute, float* v) {
    for (int i = 0; i < kScales; ++i) v[i] = 0;
    if (p.age < 4) return;
    const float e = 100 * exposure(c, p, minute);
    const auto lot = [&](uint32_t k) { return share(c, 0xF00u + k) - .5f; };
    const float cou = float(p.cou) - 50, war = float(p.war) - 50, pri = float(p.pri) - 50, tru = float(p.tru) - 50, wor = float(p.wor) - 50, age = p.age;
    const float near_ = clamp(1 - std::fabs(age - 29) / 30, 0.f, 1.f);      // who is of her age compares himself
    v[ScAdmiration] = e * clamp(.42f + .0055f * cou + .0035f * war - .004f * pri + (age < 20 ? .20f : 0.f) + .24f * lot(1), 0.f, 1.f);
    v[ScEnvy] = p.age < 13 ? 0.f : e * clamp(.08f + .011f * pri - .006f * war + .05f * (2 - float(p.purse)) + .22f * near_ + .20f * lot(2), 0.f, 1.f);
    v[ScLiking] = e * clamp(.10f + .006f * war + (age < 16 ? .15f : 0.f) + .12f * lot(3), 0.f, 1.f);
    v[ScTrust] = .30f * e * clamp(.5f + .01f * tru, 0.f, 1.f);
    v[ScRespect] = e * clamp(.16f + .004f * cou + .002f * (age - 40) + .10f * lot(4), 0.f, 1.f);
    v[ScWariness] = p.age < 13 ? 0.f : clamp(8 - .35f * tru + .25f * wor, 0.f, 60.f);
}

// ---- half past six on the set, and the paper in the morning: what the whole town hears, each of them once
struct Aired { uint32_t deed = 0; double set = 0, paper = 0; };
constexpr int kAired = 16;
Aired aired[kAired];
int naired = 0;
std::vector<uint32_t> road_;                                // by citizen, two bits for each: 0 not asked yet, 1 it passes him by, 2 the set, 3 the paper
void air(uint32_t number, const Deed& d) {
    if (kDeed[d.kind].news < 3 || d.size < 70) return;
    int k = naired % kAired;
    ++naired;
    const double day = std::floor(d.minute / 1440), hour = (d.minute - day * 1440) / 60;
    // The set wants an hour and a half to get there; the presses start at ten.
    aired[k] = {number, (day + (hour > 17 ? 1 : 0)) * 1440 + 18.5 * 60, (day + (hour > 22 ? 2 : 1)) * 1440 + 6.8 * 60};
    for (uint32_t& r : road_) r &= ~(3u << 2 * k);
}
uint32_t road_of(uint32_t c, const Person& p, int k) {
    uint32_t& r = road_[c];
    if (!(r >> 2 * k & 3)) {
        const Aired& a = aired[k];
        uint32_t how = 1;
        if (p.age > 6 && watches(p, c, a.deed)) {           // if he is at home at that hour
            walkers::Line l[24];
            const int n = lines(c, int(std::floor(a.set / 1440)), l, 24);
            int i = 0;
            while (i + 1 < n && l[i + 1].from <= 18.4f) ++i;
            if (n && l[i].place == l[0].place) how = 2;
        }
        if (how == 1 && p.age > 11 && reads(p, c, a.deed)) how = 3;
        r |= how << 2 * k;
    }
    return r >> 2 * k & 3;
}
bool was_there(uint32_t c, uint32_t deed) {
    for (uint16_t at = head_[c]; at; at = trace[at - 1u].next) if (trace[at - 1u].source <= HeardIt && number_of(trace[at - 1u].deed) == deed) return true;
    return false;
}
// All that others have told him by that minute, by word of mouth, on the set and in the paper: of every deed only what came first.
struct Told { uint32_t deed, from; const Deed* d; double when; uint8_t source, hops, twist; };
constexpr int kTold = kNewsRooms + kAired + 8;
int told_of(uint32_t c, const Person& p, double minute, Told* out) {
    int n = 0;
    if (told[c])
        for (int s = 0; s < kNewsRooms; ++s) {
            const Word* w = told[c] >> s & 1 ? word_in(s, c) : nullptr;
            const Row* r = w ? row_of(room[size_t(s)].deed) : nullptr;
            if (r && double(w->when) / 8 <= minute) out[n++] = {r->number, w->pad & 256 ? kLara : as_who(w->from), &r->d, double(w->when) / 8, uint8_t(w->pad & 256 ? ToldBy : WasTold), w->hops, w->twist};
        }
    for (int k = 0; k < (std::min)(naired, kAired); ++k) {
        const Aired& a = aired[k];
        if ((std::min)(a.set, a.paper) > minute) continue;
        const Row* r = row_of(a.deed);
        if (!r) continue;
        const uint32_t how = road_of(c, p, k);
        if (how < 2 && (r->d.size < 90 || p.age < 7)) continue;                 // what is on everybody's lips reaches the last of them in three days
        const double when = how == 2 ? a.set + 20 * share(c, a.deed) : how == 3 ? a.paper + 110 * share(c, a.deed) : a.paper + 150 + 3600 * share(c, a.deed);
        if (when > minute || r->d.to == as_who(c) || r->d.who == as_who(c) || was_there(c, a.deed)) continue;
        const Told t = {a.deed, kNobody, &r->d, when, uint8_t(how == 2 ? OnTheSet : how == 3 ? InThePaper : WasTold), 1, 0};
        int i = 0;
        while (i < n && out[i].deed != a.deed) ++i;
        if (i == n) out[n++] = t;
        else if (when < out[i].when) out[i] = t;
    }
    if (struck_[c] & 2)                                     // his own people hear it at the door
        for (int k = 0; k < nlost; ++k) {
            const Row* r = row_of(lost_[k].deed);
            const double when = learns(c, lost_[k]);
            if (!r || when > minute || !at_the_door(tie_between(c, lost_[k].who)) || was_there(c, lost_[k].deed)) continue;
            int i = 0;
            while (i < n && out[i].deed != lost_[k].deed) ++i;
            if ((i < n && out[i].when <= when) || i >= kTold) continue;
            out[i] = {lost_[k].deed, kNobody, &r->d, when, WasTold, 1, 0};
            n += i == n;
        }
    return n;
}
// How much of it reaches him: a friend's word, a picture on the set, six lines in the paper.
float weight_of(const Told& t) { return t.source == OnTheSet ? .85f : t.source == InThePaper ? .7f : t.twist & 1 ? 1.3f : 1.f; }

// ---- the gauges: what he thought before, and what has happened since. v: as they are; from: without what happened
void reckon(uint32_t c, const Person& p, double minute, float* v, float* from) {
    start_of(c, p, minute, from);
    const Kept* k = kept_of(c, false);
    // Whoever has met her knows her, and not the woman on the set: the picture pales, and what she does from then on counts double.
    const bool met = k && k->talks;
    const double since = met ? double(k->first) * 1440 : 1e30;
    for (int i = 0; i < kScales; ++i) v[i] = from[i] * (met ? .6f : 1.f);
    if (k) for (int i = 0; i < kScales; ++i) v[i] += i == ScDebt ? float(k->v[i]) : faded(k->v[i], (minute - k->last) / 1440);
    const auto count = [&](const Deed& d, int part, double when, float w) {
        if (d.who != kLara || when > minute) return;
        // And to whom she did it: his own brother, a stranger, somebody he never could stand.
        const bool bad = hard(kDeed[d.kind].group);
        const int close = part && d.to != kNobody && d.to != kLara ? close_to(c, as_citizen(d.to)) : 0;
        const float own = own_of(close), twice = (when >= since && part < 2 ? 1.6f : 1.f) * (close < 0 ? (bad ? .45f : .7f) : 1.f);
        const auto mine = [&](int i) {
            const float t = bad && part ? (i == ScFear ? temper(p, Fear) : i == ScLiking ? .4f + .012f * p.war : i == ScWariness ? 1.4f - .008f * p.tru : 1.f) : 1.f;
            return i == ScDebt ? 1.f : t * (i == ScFear ? 1 + own : bad ? 1 + 3.4f * own * own : 1 + own);
        };
        for (int i = 0; i < kScales; ++i) v[i] += faded(float(kDeed[d.kind].bond[part][i]) * w * twice * mine(i), i == ScDebt ? 0. : (minute - when) / 1440 / (kDeed[d.kind].group == G_death ? 6 + 30 * double(own) : 1.));
    };
    uint32_t last = 0;
    for (uint16_t at = head_[c]; at; at = trace[at - 1u].next) {
        const Delta& d = trace[at - 1u];
        const uint32_t id = number_of(d.deed);
        if (id == last || d.source > HeardIt) continue;
        last = id;
        if (const Row* r = row_of(id)) {
            const bool his = r->d.to == as_who(c);
            if (his || d.source == Saw) count(r->d, his ? 0 : 1, double(d.when) / 8, his ? 1.f : .4f + .006f * d.depth);
        }
    }
    Told t[kTold];
    for (int i = 0, n = told_of(c, p, minute, t); i < n; ++i) count(*t[i].d, 2, t[i].when, t[i].twist == 2 ? .3f : weight_of(t[i]));
    for (int i = 0; i < kScales; ++i) v[i] = clamp(v[i], i == ScTrust || i == ScLiking || i == ScRespect || i == ScDebt ? -100.f : 0.f, 100.f);
    if (p.age < 13) {                                       // a child is upset with somebody; it does not hate
        v[ScFear] = (std::min)(v[ScFear], 24.f);
        v[ScWariness] = (std::min)(v[ScWariness], 30.f);
        for (int i : {int(ScTrust), int(ScLiking), int(ScRespect)}) v[i] = (std::max)(v[i], -24.f);
    }
}
