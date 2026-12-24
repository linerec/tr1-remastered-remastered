// What boils over in the town on a day by itself. Part of city_mind_news.cpp.
//
// Nobody is drawn by lot for it. Whoever has more in him that day than his manners hold, of an evening among his own or over
// a glass, raises his voice; whoever carries more grief than he can keep in where others are, is seen to cry; and once in a
// long while somebody rough and drunk hits out. Three of the town look at themselves in a step, from four in the morning on, and by five all of
// them have; what they find happens at its hour, whether Lara is near or not, and goes round like any other news.
struct Boil { double at; uint32_t who, to; uint8_t kind; float x, z; };
constexpr int kBoils = 48;
Boil boil[kBoils];
int nboil = 0, next_boil = 0, boil_day = -1 << 30;
uint32_t boil_at = 0;
bool boil_sorted = false;

// With whom he is at that hour, if it is a grown one of his own.
uint32_t grown_beside(uint32_t c, int day, float hour, uint16_t place) {
    const Tie* t = nullptr;
    uint32_t best = kNobody;
    int most = -101;
    for (int i = 0, n = ties(c, &t); i < n; ++i) {
        const bool his = t[i].kind == TMate || t[i].kind == TParent || t[i].kind == TSibling || t[i].kind == TChild || t[i].kind == THouse || t[i].kind == TKeeper || t[i].kind == TPub || t[i].kind == TWork;
        if (!his || person(t[i].who).age < 18) continue;
        walkers::Line l[24];
        const int m = lines(t[i].who, day, l, 24);
        int k = 0;
        while (k + 1 < m && l[k + 1].from <= hour) ++k;
        if (!m || l[k].place != place) continue;
        const int weight = (t[i].kind == TMate ? 60 : 0) - std::abs(int(t[i].close));       // his wife before his friend, before the barman
        if (weight > most) { most = weight; best = t[i].who; }
    }
    return best;
}
void find_boil(uint32_t c, int day) {
    const Person p = person(c);
    if (p.age < 14 || nboil >= kBoils) return;
    const auto& at = g.world.net->places;
    static const float evening[] = {18.4f, 19.7f, 21.1f, 22.4f}, by_day[] = {9.6f, 11.3f, 13.2f, 15.1f, 16.6f};
    const auto put = [&](float hour, uint8_t kind, const Seg& s, uint32_t to) {
        const double minute = day * 1440. + (hour + .5 * share(c, uint32_t(day))) * 60;
        const auto& q = at[s.place < at.n ? s.place : 0];
        boil[nboil++] = {minute, c, to, kind, q.x, q.z};
    };
    for (float h : evening) {
        const State s = state(c, day * 1440. + h * 60);
        if (s.shown[Anger] < kHeld - 7) continue;                 // at home and in the pub one holds it back a little less: five to ten a day in all the town
        const Digest d = digest(c, day);
        const Seg q = seg_at(d, h);
        if (q.at != AtHome && q.at != AtPub && q.at != AtVisit) continue;
        const uint32_t to = grown_beside(c, day, h, q.place);
        if (to == kNobody && q.at != AtPub) continue;      // to the walls nobody shouts
        const bool hits = q.at == AtPub && p.agg > 74 && p.courtesy < 48 && s.seems == Tipsy;
        put(h, hits ? uint8_t(Fight) : uint8_t(Quarrel), q, to);
        return;
    }
    for (float h : by_day) {
        const State s = state(c, day * 1440. + h * 60);
        if (s.shown[Sorrow] < kHeld) continue;
        const Digest d = digest(c, day);
        const Seg q = seg_at(d, h);
        if (q.at == AtHome || q.at == Asleep || q.at == OnWay) continue;
        put(h, Tears, q, c);
        return;
    }
}
void boil_step(double minute) {
    if (!boils) return;
    float hour = 0;
    const int day = day_of(minute, hour);
    if (day != boil_day) { boil_day = day; boil_at = 0; nboil = next_boil = 0; boil_sorted = false; }
    const uint32_t n = uint32_t(g.world.book->citizens());
    // One a step: in the night there is time for all of them. Two if she comes in the middle of a day.
    apart = true;
    for (int k = 0, many = hour > 9 ? 2 : 1; k < many && boil_at < n; ++k) find_boil(boil_at++, day);
    apart = false;
    if (boil_at < n) return;
    if (!boil_sorted) {
        std::sort(boil, boil + nboil, [](const Boil& a, const Boil& b) { return a.at < b.at; });
        boil_sorted = true;
        while (next_boil < nboil && boil[next_boil].at < minute - 5) ++next_boil;       // before she came
    }
    if (next_boil < nboil && boil[next_boil].at <= minute) {
        const Boil b = boil[next_boil++];
        if (is_gone(b.who, minute)) return;
        const uint32_t to = b.kind == Tears ? as_who(b.who) : b.to == kNobody ? kNobody : as_who(b.to);
        deed({b.kind == Tears ? kNobody : as_who(b.who), to, b.kind, b.x, b.z, b.at, 0});
        // It is out: lighter for it, and ashamed of it until the next day.
        if (b.kind != Tears) leave(b.who, last_deed, b.at, {Anger, -26}, {Shame, 30}, Saw, 30);
        else leave(b.who, last_deed, b.at, {Sorrow, -20}, {Shame, 16}, Saw, 30);
    }
}
