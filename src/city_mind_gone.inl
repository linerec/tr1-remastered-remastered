// Those who are no longer there, and those they leave. Part of city_mind_news.cpp.
//
// It is the one thing that never fades. His diary ends at that minute; at his house the blinds come down, his shop has a
// card in the door, his chair stays empty because nobody sits down for him. Whoever was close to him is told at the door
// within two hours, goes home, stays there for three days, and stands in the church on the fifth. All of it is reckoned
// from one line of twenty bytes when somebody asks. Children are never among them.
struct Lost { uint16_t who, church; uint32_t when; uint32_t deed; float x, z; uint16_t shop; uint8_t how, covered; };       // when: minutes, eight to the minute
constexpr uint16_t kNone_ = 0xFFFF;
Lost lost_[kLost];
int nlost = 0;
std::vector<uint8_t> struck_;                               // by citizen: 1 he is dead, 2 somebody close to him is, 4 he is or was laid up

const Lost* lost_of(uint32_t c) {
    if (c < struck_.size() && struck_[c] & 1) for (int i = 0; i < nlost; ++i) if (lost_[i].who == c) return lost_ + i;
    return nullptr;
}
// Those who were only hurt: carried off, and not about until the day the Infirmary has done with them.
struct LaidUp { uint16_t who, days; uint32_t when, deed; };
constexpr int kLaid = 24;
LaidUp laid_[kLaid];
int nlaid = 0;
const LaidUp* laid_of(uint32_t c) { for (int i = nlaid; i-- > 0;) if (laid_[i].who == c) return laid_ + i; return nullptr; }
int close_to(uint32_t c, uint32_t dead) { const Tie* t = tie_between(c, dead); return t ? t->close : 0; }
bool family(uint8_t kind) { return kind == TMate || kind == TChild || kind == TParent || kind == TSibling || kind == TLove || kind == THouse; }
bool at_the_door(const Tie* t) { return t && ((family(t->kind) && t->close > 20) || t->close > 62); }                 // a constable comes to tell him
bool keeps_house(const Tie* t) { return t && (t->kind == TMate || t->kind == TChild || t->kind == TParent) && t->close > 28; }
// When he hears of it: his own people from a constable at the door; everybody else as one hears of things.
double learns(uint32_t c, const Lost& l) { return double(l.when) / 8 + 50 + 80 * share(c, l.deed); }
double sinks_in(uint32_t c, const Lost& l, const Tie* t) { return at_the_door(t) ? learns(c, l) : double(l.when) / 8 + 1440 * (.3 + .8 * share(c, l.deed)); }
void count_in(const Lost& l) {                              // whom it touches
    struck_[l.who] |= 1;
    const Tie* t = nullptr;
    for (int i = 0, n = ties(l.who, &t); i < n; ++i)        // what the dead one was to them, not they to him: it need not be the same
        if (t[i].who < struck_.size() && std::abs(close_to(t[i].who, l.who)) >= 22) struck_[t[i].who] |= 2;
}
void fold_again(const Lost& l) {
    stale(l.who);
    const Tie* t = nullptr;
    for (int i = 0, n = ties(l.who, &t); i < n; ++i) stale(t[i].who);
}
bool bury(uint32_t c, uint32_t number, const Deed& d, uint8_t how) {
    if (c >= struck_.size() || struck_[c] & 1 || nlost >= kLost || person(c).age < 18) return false;
    Lost l = {uint16_t(c), kNone_, clock_of(d.minute), number, d.x, d.z, kNone_, how, 0};
    const auto& at = g.world.net->places;
    walkers::Line day[24];
    float hour = 0;
    const int n = lines(c, day_of(d.minute, hour), day, 24);
    float least = 1e30f;
    for (uint32_t p = 0; p < at.n && n; ++p) {              // the church nearest to his house
        if (at[p].kind != traffic::Church) continue;
        const float m = std::hypot(at[p].x - at[day[0].place].x, at[p].z - at[day[0].place].z);
        if (m < least) { least = m; l.church = uint16_t(p); }
    }
    for (int i = 0; i < n; ++i) {                           // if nobody else stands behind that counter, it is shut
        if (day[i].purpose != walkers::ToWork || day[i].place >= at.n) continue;
        const uint8_t k = at[day[i].place].kind;
        if (k != traffic::Shop && k != traffic::Stall && k != traffic::Cafe && k != traffic::Pub) continue;
        l.shop = day[i].place;
        break;
    }
    pinned[nlost] = {number, d};
    lost_[nlost++] = l;
    npinned = nlost;
    count_in(l);
    fold_again(l);
    return true;
}
bool anybody_else_at(uint16_t place, uint32_t but) {        // of those he worked with
    const Tie* t = nullptr;
    for (int i = 0, n = ties(but, &t); i < n; ++i) {
        if (t[i].kind != TWork || struck_[t[i].who] & 1) continue;
        walkers::Line day[24];
        for (int k = 0, m = g.world.book->day(t[i].who, 1, day, 24); k < m; ++k) if (day[k].purpose == walkers::ToWork && day[k].place == place) return true;
    }
    return false;
}

// His own days after it: none for the dead one; for those he leaves the way home, the days behind drawn curtains, the church.
int alter_day(uint32_t c, int day, walkers::Line* l, int n, int most) {
    if (struck_[c] & 4) if (const LaidUp* q = laid_of(c)) {
        float hour = 0;
        const int from = day_of(double(q->when) / 8, hour);
        if (day > from && day <= from + q->days) return (std::min)(n, 1);
        if (day == from) while (n > 1 && l[n - 1].from > hour) --n;
    }
    if (struck_[c] & 1) {
        const Lost* q = lost_of(c);
        float hour = 0;
        const int last = q ? day_of(double(q->when) / 8, hour) : -1;
        if (day < last || !n) return n;
        if (day > last) return 1;
        while (n > 1 && l[n - 1].from > hour) --n;
        return n;
    }
    for (int i = 0; i < nlost; ++i) {
        const Lost& q = lost_[i];
        float hour = 0;
        const int gone_ = day - day_of(double(q.when) / 8, hour);
        if (gone_ < 0 || gone_ > 5 || !n) continue;
        const Tie* t = tie_between(c, q.who);
        if (keeps_house(t) && gone_ == 0) {                    // the constable at the door, or at the works; then home
            float at = 0;
            const int d = day_of(learns(c, q), at);
            if (d > day) continue;
            while (n > 1 && l[n - 1].from >= at) --n;
            if (l[n - 1].place != l[0].place && n < most) { l[n] = l[0]; l[n].from = at; l[n].purpose = walkers::ToHome; l[n].many = 0; l[n].lead = -1; ++n; }
        } else if (keeps_house(t) && gone_ <= 3) n = 1;
        else if (gone_ == 5 && t && (t->close >= 32 || (family(t->kind) && t->close > 0)) && q.church != kNone_ && person(c).age > 6) {
            const float from = 10.1f + .5f * share(c, q.deed), to = 12.2f + .4f * share(c, q.deed + 1);
            walkers::Line rest[24], next = l[0];
            next.purpose = walkers::ToHome;
            int m = 0, k = 0;
            for (int j = 0; j < n; ++j) {
                if (l[j].from < from) { k = j + 1; if (j) next = l[j]; }
                else if (l[j].from < to) next = l[j];
                else if (m < 24) rest[m++] = l[j];
            }
            if (k + 2 + m > most) continue;
            walkers::Line church;
            church.from = from; church.place = q.church; church.purpose = walkers::ToSee; church.inside = true;
            l[k++] = church;
            next.from = to; next.many = 0; next.lead = -1;
            l[k++] = next;
            for (int j = 0; j < m; ++j) l[k++] = rest[j];
            n = k;
        }
    }
    return n;
}
// Grief is no trace that is gone in two days: the nearer, the longer, and it comes back of an evening.
void mourn(uint32_t c, const Person& p, double minute, Felt& out) {
    for (int i = 0; i < nlost; ++i) {
        const Lost& q = lost_[i];
        const Tie* t = tie_between(c, q.who);
        const double days = t ? (minute - sinks_in(c, q, t)) / 1440 : -1;
        if (!t || t->close < 15 || days < 0 || p.age < 3) continue;
        const float own = own_of(t->close) * (family(t->kind) ? 1.f : .8f), slow = 5 + 34 * own * own;
        const float grief = (p.age < 13 ? 58.f : 104.f) * own * (.62f + .0076f * p.war) * float(.35 * std::exp(-days / 2.5) + .65 * std::exp(-days / slow));
        out.add[Sorrow] += grief;
        if (grief > out.most[Sorrow]) { out.most[Sorrow] = grief; out.by[Sorrow] = q.deed & 0x0FFFFFFFu; }
        const Row* r = row_of(q.deed);
        if (r && p.age > 12 && r->d.who != kNobody) {
            const float rage = 78 * own * temper(p, Anger) * float(std::exp(-days / (3 + .12 * p.agg)));
            out.add[Anger] += rage;
            if (rage > out.most[Anger]) { out.most[Anger] = rage; out.by[Anger] = q.deed & 0x0FFFFFFFu; }
        }
        out.add[Joy] -= .5f * grief;
        out.add[Feelings + Food] -= .10f * grief;           // he does not think of eating
        out.add[Feelings + Company] += .16f * grief;
    }
}
