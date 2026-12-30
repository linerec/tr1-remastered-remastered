// A rumour is a belief, never a deed credited to Lara. One version per person.
// Included in city_mind_news.cpp for the diaries, ties and evening calls of tell_on().
namespace trmod { namespace lasttrain {
namespace {
using namespace minds::in;
struct WordOfMouth {
    int at = -1;
    uint16_t from = 0;                   // as_who, 0 Lara, 65535 wireless, paper or a public sight
    uint8_t seed = 0, twist = 0, hops = 0, told = 0;
};
std::vector<WordOfMouth> known;
uint32_t first[3], cursor;
int seeded;
bool adult(uint32_t c) { return c < known.size() && person(c).age >= 18 && !minds::gone(c); }
void begin(unsigned n) {
    book = {};
    stage = {};
    publish();
    known.assign(n, WordOfMouth{});
    cursor = 0;
    seeded = -1;
    for (auto& c : first) c = minds::kNobody;
    unsigned best[3]{};
    for (unsigned c = 0; c < n; ++c) {
        const auto p = person(c);
        if (p.age < 23 || p.standing == Visits) continue;
        const char* job = g.world.book->ways(c);
        const int role = strstr(job,"title=charwoman") ? 0 : strstr(job,"title=ticket_rail") ? 2 :
                         (p.flags & minds::in::Drinker) && !(p.flags & Woman) ? 1 : -1;
        if (role < 0) continue;
        const Tie* contacts = nullptr;
        const unsigned weight = unsigned(ties(c,&contacts)) * 4u + p.tal;
        if (weight > best[role]) { first[role] = c; best[role] = weight; }
    }
}
bool learn(uint32_t c, uint32_t from, int when, int seed, int twist, int hops) {
    if (!adult(c)) return false;
    auto& w = known[c];
    if (w.at >= 0 && ((w.seed >= 3 && seed < 3) || ((w.seed < 3) == (seed < 3) && w.at <= when))) return false;
    w = {when, uint16_t(from), uint8_t(seed), uint8_t(twist), uint8_t(hops), 0};
    return true;
}
int change(int v, uint32_t a, uint32_t b) {
    return !v ? 1 + int(dice(a,b)%5) : (dice(a,b)%3 ? v : 1 + v%5);
}
// One diary at a time. Find actual overlap after six, then try the family telephone.
void pass_on(uint32_t a, const WordOfMouth& w) {
    const Tie* t = nullptr;
    const int count = ties(a,&t);
    const int day = w.at / 1440;
    const float after = (std::max)(18.f, (w.at % 1440 + 10) / 60.f);
    Stay mine[24], his[24];
    const int many = stays(a,day,mine);
    for (int i = 0; i < count; ++i) {
        const uint32_t b = t[i].who;
        if (!adult(b) || t[i].close < 0 || (known[b].at >= 0 && known[b].at <= w.at && known[b].seed / 3 == w.seed / 3)) continue;
        const float chance = .16f + .0062f*t[i].close + .0038f*person(a).tal + (t[i].kind == TKeeper ? .1f : 0.f);
        if (share(dice(a,b),unsigned(day)) > chance * .37f) continue;
        float at = 24;
        const int n = stays(b,day,his);
        for (int j = 0; j < many; ++j) for (int k = 0; k < n; ++k) {
            const Stay& x = mine[j];
            const Stay& y = his[k];
            if (x.place != y.place && !(t[i].kind == TNext && x.home && y.home)) continue;
            const float arrive = (std::max)({x.from,y.from,after});
            if ((std::min)(x.to,y.to) > arrive + .08f) at = (std::min)(at,arrive);
        }
        if (at >= 24 && t[i].close > 38 && (t[i].kind == TParent || t[i].kind == TChild || t[i].kind == TSibling || t[i].kind == TFriend))
            at = (std::max)(18.6f, after) + .3f * share(a,b);
        if (at < 23.9f) learn(b,minds::as_who(a),day*1440 + int(at*60) + 3,w.seed,change(w.twist,a,b),w.hops+1);
    }
}
void step(int minute) {
    if (known.empty()) return;
    if (book.start < 0) return;
    if (seeded != book.gift) {
        seeded = book.gift;
        for (int i = 0; i < 3; ++i) {
            if (book.gift) learn(first[i],minds::kNobody,book.given + 30 + i*57,2 + seeded,1+i,1);
            else learn(first[i],minds::as_who(first[i]),book.start,i,0,0);
        }
    }
    // Two rounds of the street a minute at the usual rate. Never unfold two diaries in one step.
    for (int i = 0; i < 320; ++i) {
        if (++cursor >= known.size()) cursor = 0;
        auto& w = known[cursor];
        if (w.at < 0 || w.at > minute || (w.seed < 3) != !book.gift) continue;
        const int day = w.at / 1440;
        if (day + w.told > minute / 1440 || w.told >= 3 || w.hops >= 10) continue;
        WordOfMouth next = w;
        if (w.told) next.at = (day + w.told) * 1440 + 1080;
        if (next.at > minute) continue;
        ++w.told;
        if (adult(cursor)) pass_on(cursor,next);
        break;
    }
}
bool news(uint32_t c, int minute, minds::News& out) {
    if (c >= known.size() || book.start < 0) return false;
    auto w = known[c];
    if (book.gift) {
        const unsigned roll = dice(c,1962);
        const auto p = person(c);
        // Readers, then their neighbours. At the gate the flowers get noticed slowly.
        const int delay = book.gift == Courier ? int(roll%420) + ((p.roads>>4) >= 7 ? 0 : 480) :
                          book.gift == MrsVale ? int(roll%15840) : int(roll%10080);
        if ((w.seed < 3 || w.at > book.given + delay) && p.age >= 18) {
            w = {book.given + delay,65535,uint8_t(2+book.gift),uint8_t(roll/17%6),1,0};
        }
    }
    if (w.at < 0 || minute < w.at || (w.seed < 3 && (!evening(minute) || book.gift))) return false;
    if (w.seed >= 3 && !fresh(minute)) w.twist = uint8_t(6+c%3);
    out = {firstStory+w.seed,w.from == 65535 ? minds::kNobody : unsigned(w.from),double(w.at),w.hops,w.twist};
    return true;
}
bool save_word(uint32_t c, int minute, minds::News& out) {
    minds::News v[12];
    for (int i = 0, n = minds::heard(c,minute,v,12); i < n; ++i)
        if (ours(v[i].deed)) { out = v[i]; return true; }
    return false;
}
bool read(const uint8_t* p,size_t bytes) {
    if (bytes != sizeof book + sizeof(WordOfMouth)*known.size()) return false;
    Book saved;
    memcpy(&saved,p,sizeof saved);
    if (saved.version != book.version || saved.gift > Museum || saved.visit > 2 || saved.heard > 7 ||
        saved.start < -1 || saved.given < -1 || (saved.gift && saved.given < 0)) return false;
    memcpy(known.data(),p+sizeof saved,bytes-sizeof saved);
    for (const auto& w : known) if (w.seed >= 6 || w.twist >= 6 || (w.from != 65535 && w.from > known.size())) return false;
    book = saved;
    publish();
    return true;
}
}
uint32_t owner(int i) { return first[i]; }
bool station(float x, float z) {
    // Chat coordinates, level units.
    return hypotf(x-24.456f*1024,z-764.151f*1024) < 36*434 ||
           hypotf(x-62.732f*1024,z-911.771f*1024) < 44*434;
}
Talk exchange(uint32_t a, uint32_t b, int minute, bool near_, const wchar_t* question) {
    const bool pair = !question;
    if (!minds::ready() || book.start < 0 || !adult(a) || (pair && !adult(b)) || (!book.gift && !evening(minute))) return {};
    bool explicit_ = false;
    if (question) {
        std::wstring s(question);
        for (auto& ch : s) if (ch >= 'A' && ch <= 'Z') ch += 32;
        for (auto part : {L"midnight", L"23:47", L"beacon halt", L"\uc790\uc815", L"\ube44\ucee8 \uac04\uc774\uc5ed"})
            if (s.find(part) != s.npos) explicit_ = true;
        if (!explicit_ && citizens::topic(question) != citizens::AskHeard) return {};
    }
    const unsigned roll = dice(a ^ b, unsigned(minute/15));
    if (!explicit_ && roll%100 >= (pair ? (near_ ? 42u : 13u) : (near_ ? 77u : 36u))) return {};
    minds::News w;
    bool reverse = false;
    if (!save_word(a,minute,w)) {
        if (pair && save_word(b,minute,w)) { std::swap(a,b); reverse = true; }
        else if (!book.gift && near_) {
            // A customer at the station has just heard one of the three tell it.
            const int i = int(roll%3);
            if (!adult(first[i]) || !learn(a,minds::as_who(first[i]),minute,i,change(0,first[i],a),1) || !save_word(a,minute,w)) return {};
        } else {
            if (!book.gift && explicit_ && book.heard) {
                int i = 0;
                while (!(book.heard & (1<<i))) ++i;
                if (learn(a,minds::kLara,minute,i,change(0,0,a),1)) ++book.questions;
                return {NeverHeard};
            }
            return {};
        }
    }
    const int seed = int(w.deed-firstStory);
    if (seed < 3) book.heard |= uint8_t(1u<<seed);
    if (pair) learn(b,minds::as_who(a),minute,seed,change(w.twist%6,a,b),w.hops+1);
    else if (seed < 3) {
        ++book.questions;
        // A question makes him tell it again tonight.
        WordOfMouth q = known[a];
        if (q.at / 1440 < minute / 1440) { q.at = minute; pass_on(a,q); }
    }
    const int say = line(w.deed,w.twist);
    return {say,pair ? ReplyHear + seed : -1,reverse};
}
int passing(uint32_t c, int minute) {
    if (!adult(c)) return -1;
    if (!book.gift && !restored() && stage.leaves) return stage.lamp && c%3 == 2 ? Lantern : c%2 ? Boots : Soot;
    if (fresh(minute) && book.gift == Courier) {
        minds::News n;
        if (news(c,minute,n)) return c%2 ? Question : Another;
    }
    return -1;
}
} }
