// One small cast around Lara. The town owns their positions, the book their ties.
#include "city_brawl.h"
#include "city_brawl_fit.h"
#include "city_will.h"
#include "city_fight.h"
#include "city_mind_in.h"
#include "city_people.h"
#include "city_watch.h"
#include <atomic>

namespace trmod {
namespace minds { void ask_now(uint32_t); }
namespace watch { int pursuit(); uint32_t pursuer(); bool searching(); }
namespace brawl {
#include "city_brawl_words.inl"
using namespace city;
using minds::in::g;
using minds::kNobody;
using minds::ask_now;
constexpr float M = 434;
enum Mode { Free, Sharp, Off, Face, Scrap, Ring, Peace, Hands, Run, Warm, Together, HerTurn };
enum Style { Boxer, Wild, Pusher, Cover };
struct Player {
    uint32_t who = kNobody, friend_ = kNobody;
    Mode mode = Free;
    Style style = Cover;
    Choice choice = Nothing;
    fight::Answer answer = fight::StaysCivil;
    float heat = 0, x = 0, z = 0, angle = 0;
    float stand = 0;
    double meet = 0, until = 0, next = 0, contact = 0, recover = 0, start = 0, refusal = 0, thanked = -1e6;
    int blows = 0, swung = 0, damage = 0;
    bool close = false, calls = false, guarding = false;
};
static Player cast[24];
static minds::World town;
static struct { uint32_t who = kNobody; const wchar_t *en, *ko; double until; } line;
static Incoming coming{};
static Reach palm{};
static std::atomic<int> wanted{0};
static uint32_t together = kNobody, flower = kNobody;
static double gap, aim, given;
const walkers::Walker* here(uint32_t c);
static bool rose;         // else whatever he holds out: his own act shows it, her hand goes to his all the same
static bool give(uint32_t c,bool bloom=true) {
    if (bloom && !fight::does(c,"flower")) return false;
    if (!bloom && (!here(c) || g.now.armed)) return false;
    flower=c; rose=bloom; given=g.now.seconds;
    return true;
}
static bool present, ring, waiting;
static float centreX, centreZ;
double now() { return g.now.seconds; }
bool adult(uint32_t c) {
    return g.on && g.world.book && c < uint32_t(g.world.book->citizens()) && g.world.book->age(c) >= 18 && !minds::gone(c);
}
const walkers::Walker* here(uint32_t c) {
    const int i = adult(c) ? minds::slot_of(c) : -1;
    if (i < 0 || minds::in::zone(i) != g.now.room) return nullptr;
    const auto& w = minds::body(i);
    if (w.id != c || w.doing == walkers::Away || w.doing == walkers::Lie || w.hid || (w.extra & walkers::Child)) return nullptr;
    return &w;
}
bool able(uint32_t c) {
    const auto* b = fight::body(c);
    return !b || b->phase == fight::Up || b->phase == fight::Reels;
}
float distance(const walkers::Pose& p) { return std::hypot(p.x-g.now.x,p.z-g.now.z); }
bool clear(const walkers::Pose& p) {
    if (std::fabs(p.y-g.now.y) > 210) return false;
    const float a[] = {g.now.x,g.now.y+530,g.now.z}, b[] = {p.x,p.y+530,p.z};
    return g.world.wall ? !g.world.wall(a,b) : !g.world.net || g.world.net->sees(a[0],a[2],b[0],b[2]);
}
float facing(const walkers::Pose& p) { return (g.now.x-p.x)*std::sin(p.yaw)+(g.now.z-p.z)*std::cos(p.yaw); }
Player* find(uint32_t c) {
    if (!present || c == kNobody) return nullptr;
    for (auto& p : cast) if (p.who == c) return &p;
    return nullptr;
}
Player* add(uint32_t c) {
    if (auto* p = find(c)) return p;
    if (!adult(c)) return nullptr;
    Player* spare=nullptr;
    for (auto& p:cast) {
        if (p.who==kNobody) { spare=&p; break; }
        if ((p.mode==Free && now()>=p.refusal && p.who!=watch::pursuer()) || !here(p.who))
            if (!spare || p.until<spare->until) spare=&p;
    }
    if (spare) {
        auto& p=*spare;
        if (p.who==together) together=kNobody;
        p=Player{};
        present = true;
        p.who = c;
        const auto a = minds::in::person(c);
        p.style = a.cou < 34 || a.age > 70 ? Cover : a.cou >= 65 ? Boxer : a.agg > 52 ? Wild : Pusher;
        return &p;
    }
    return nullptr;
}
void say(uint32_t c, const wchar_t* en, const wchar_t* ko) { line = {c,en,ko,now()+2}; }
bool says(uint32_t& c, const wchar_t*& en, const wchar_t*& ko) {
    if (line.who == kNobody || now() > line.until) return false;
    c = line.who; en = line.en; ko = line.ko; line = {}; return true;
}
void play(Player& p, Mode mode, double seconds) {
    if (p.who == flower) flower = kNobody;
    if (p.mode==Together && p.close && able(p.who)) {
        const char* clip=nullptr;
        fight::clip_time(p.who,&clip);
        if (clip && (!strcmp(clip,"arm_in_arm") || !strcmp(clip,"hand_in_hand"))) fight::does(p.who,"");
    }
    if (p.guarding) {
        const char* clip=nullptr;
        fight::clip_time(p.who,&clip);
        if (clip && (!strcmp(clip,"guard") || !strcmp(clip,"taunt") || !strcmp(clip,"in_face"))) fight::does(p.who,"");
        p.guarding=false;
    }
    if (p.who == together && mode != Together) together = kNobody;
    p.mode = mode; p.start = now(); p.until = now()+seconds;
    p.contact = p.recover = p.meet = 0; p.next = now()+(mode==Scrap?.96:.33); p.close = false;
    ask_now(p.who);
}
bool leaves(uint32_t c) {
    auto* p = find(c);
    return p && p->mode != Free && p->mode != Sharp && p->mode != Ring;
}
void yield(Player& p) {
    play(p,Hands,3.2);
    if (!fight::does(p.who,"hands_up")) fight::does(p.who,"surrender");
    say(p.who,L"Enough! Please, that's enough.",L"\uadf8\ub9cc! \uc81c\ubc1c \uadf8\ub9cc\ud574\uc694.");
    p.answer = fight::WalksOff;
    p.heat = .12f;
}
void insult(Player& p, fight::Rude how, float strength) {
    using namespace fight;
    const auto a = minds::in::person(p.who);
    const bool timid = a.cou < 28 || a.age > 76;
    const float amount[] = {.48f,.34f,.71f,.64f,.83f,1.4f,.95f,.6f,1.2f,-.56f,-.8f};
    const float before = p.heat;
    p.heat = minds::in::clamp(before + amount[how]*strength*(how >= Sorry_ ? 1.f : .65f+.007f*a.agg+.002f*(50-a.pat)),0,1);
    if (how >= Sorry_) {
        if (p.heat < .24f && (p.mode == Face || p.mode == Sharp || p.mode == Scrap)) play(p,Free,0);
        p.answer = StaysCivil;
        return;
    }
    if (p.mode == Hands || p.mode == Run || !able(p.who) || minds::duty(p.who)) return;
    if (p.who == Spoken::to() && how <= Threatened && p.mode != Scrap) return;
    if (how == HitHim || how == SlappedHim || how == ShovedHim) ++p.blows;
    if (g.now.armed || how == AimedAt || how == ShotNear || timid) {
        if (!timid && (p.who&1)) yield(p);
        else { play(p,Run,5); p.answer = WalksOff; }
        return;
    }
    if (p.mode == Scrap) { p.until = now()+13; p.contact = 0; p.next = now()+.62; return; }
    if (how == HitHim || how == HurtHisOwn || (p.heat >= .97f && before >= .6f)) {
        play(p,Scrap,14);
        p.answer = Swings;
        p.calls = how != HurtHisOwn;
    } else if (p.heat >= .62f && a.agg >= 42) {
        p.answer = a.agg >= 76 && (p.who&1) ? Slaps : Shoves;
        play(p,Face,3.6);
    } else if (p.heat >= .49f && a.agg >= 55) {
        p.answer = InHerFace;
        play(p,Face,2.4);
    } else if (p.heat >= .51f || (p.heat > .24f && a.pat < 34)) {
        p.answer = a.cou < 39 ? Fetches : WalksOff;
        play(p,Off,4);
    } else {
        play(p,Sharp,3);
        p.answer = StaysCivil;
    }
    p.choice = p.answer == Slaps ? Slap : p.answer == Shoves ? Push : Nothing;
    if (p.answer == Fetches) say(p.who,L"Somebody get a constable!",L"\uacbd\ucc30 \uc880 \ubd88\ub7ec \uc8fc\uc138\uc694!");
    if (p.mode == Face && !fight::does(p.who,"in_face")) fight::does(p.who,"taunt",1.3f);
    if (p.mode == Off) fight::does(p.who,"contempt",1.5f);
}
bool takes(uint32_t c, Choice k) {
    const auto* w = here(c);
    if (!w || !able(c) || g.now.riding || minds::duty(c)) return false;
    const bool kind = k == Arm || k == Hug || k == Hand || k == Cheek;
    if (!kind && k != Push && k != Slap && k != Threat) return false;
    if (kind && ((together != kNobody && together != c) || !fight::fond(c,k == Hand ? 6 : k == Cheek ? 5 : k == Hug ? 4 : 3))) return false;
    auto* p = add(c);
    if (!p || p->mode == Hands || p->mode == Run) return false;
    if (kind) {
        p->x = w->now.x; p->z = w->now.z;
        if (k == Arm || k == Hand) { play(*p,Together,90); together = c; }
        else play(*p,Warm,5);
        p->choice = k;
        return true;
    }
    p->heat = (std::max)(p->heat,k == Threat ? .97f : .66f);
    p->answer = k == Threat ? fight::Swings : k == Slap ? fight::Slaps : fight::Shoves;
    p->choice = k == Threat ? Nothing : k;
    play(*p,k == Threat ? Scrap : Face,k == Threat ? 14 : 3.6);
    p->calls = k == Threat;
    return true;
}
void deed(uint32_t c, uint8_t kind, uint8_t size=0) {
    minds::deed({minds::kLara,minds::as_who(c),kind,g.now.x,g.now.z,g.now.minute,size});
}
void insulted(uint32_t c, bool threat) {
    Spoken one(c);
    deed(c,threat ? minds::Threat : minds::Insult);
}
void word(uint32_t c, const minds::Talk& t) {
    Spoken one(c);          // the model's verdict on what she said: the word itself has had its effect already
    if (t.kind == minds::Threat) fight::provoke(c,fight::Threatened,.35f);
    else if (t.kind == minds::Insult || t.liking <= -8 || t.feel[minds::Anger] >= 25) fight::provoke(c,fight::Insulted,.35f);
    else if (t.kind == minds::Kindness || t.kind == minds::Praise || t.liking > 3) fight::provoke(c,fight::Sorry_);
}
void witness(uint32_t number, const minds::Deed& d) {
    if (town.witness) town.witness(number,d);
    if (d.who != minds::kLara) return;
    if (d.kind == minds::Shot) {
        int near_[24];
        if (!g.world.folk) return;
        int n = g.world.folk->near_walkers(d.x,d.z,7*M,near_,24);
        for (int j=0;j<n;++j) {
            const auto& w = minds::body(near_[j]);
            if (adult(w.id) && clear(w.now)) fight::provoke(w.id,fight::ShotNear);
        }
        return;
    }
    const uint32_t c = minds::as_citizen(d.to);
    if (!adult(c)) return;
    switch (d.kind) {
    case minds::Fight: fight::provoke(c,d.size == 19 ? fight::SlappedHim : fight::HitHim); break;
    case minds::Shove: fight::provoke(c,fight::ShovedHim,d.size < 20 ? .58f : 1.f); break;
    case minds::Threat: if (c != Spoken::to()) fight::provoke(c,fight::Threatened); break;
    case minds::Weapon: fight::provoke(c,fight::AimedAt); break;
    case minds::Insult: if (c != Spoken::to()) fight::provoke(c,fight::Insulted); break;
    case minds::Kindness: case minds::Praise: fight::provoke(c,fight::Sorry_); break;
    case minds::Help: case minds::Rescue: case minds::Returned: case minds::Paid: case minds::Gift:
        fight::provoke(c,fight::Paid_); break;
    }
}
} // brawl

namespace fight {
void provoke(uint32_t c, Rude how, float strength) {
    if (strength <= 0 || how > Paid_ || !brawl::adult(c)) return;
    auto* p = how >= Sorry_ ? brawl::find(c) : brawl::add(c);
    if (p) brawl::insult(*p,how,strength);
}
float temper(uint32_t c) { const auto* p = brawl::find(c); return p ? p->heat : 0; }
Answer answers(uint32_t c) {
    auto* p = brawl::find(c);
    if (!p) return StaysCivil;
    const Answer a = p->answer; p->answer = StaysCivil; return a;
}
bool fighting(uint32_t c) { const auto* p = brawl::find(c); return p && p->mode == brawl::Scrap; }
int against_her() {
    int n = 0;
    for (const auto& p : brawl::cast) if (p.mode == brawl::Scrap) ++n;
    return n;
}
int hunted() { return watch::pursuit(); }
bool fond(uint32_t c, int step) {
    using namespace brawl;
    if (!adult(c) || step < 1 || step > 6 || g.now.armed || g.now.riding || minds::duty(c) ||
        temper(c) >= .16f || fear(c) >= .35f || !able(c)) return false;
    const auto* p = find(c);
    if (p && (p->refusal > now() || (p->mode != Free && p->mode != Sharp && p->mode != Warm && p->mode != Together))) return false;
    const auto b = minds::bond(c);
    if (b.fear >= 30 || b.trust < -4 || b.liking < 6) return false;
    if (step == 1) return true;
    if (step == 2) return b.trust >= 4 && b.liking >= 16;
    if (b.trust < 5 || b.liking < 21 || !b.talks) return false;
    return step <= 4 || (b.liking >= 36 && b.trust >= 12 && b.talks >= 2);
}
}
namespace brawl {
const wchar_t* offer(uint32_t c, Choice k, bool ko) {
    if (!adult(c) || k == Nothing) return nullptr;
    auto* p = add(c);
    if (!p) return nullptr;
    if (k == Kind || k == Apology) {
        const bool fresh = now()-p->thanked > 20 || g.now.minute-minds::bond(c).last > 20;
        if (fresh && k == Kind) {
            minds::Talk t{};
            t.kind = minds::Kindness; t.trust = 6; t.liking = 13; t.feel[minds::Joy] = 18;
            minds::talked(c,g.now.minute,t);
            p->thanked = now();
        } else fight::provoke(c,fight::Sorry_);
        if (k == Apology) return ko ? L"\uc54c\uc558\uc5b4\uc694. \uadf8\ub9cc\ud558\uc8e0." : L"All right. Leave it there.";
        if (fight::fond(c,1)) {
            if (fresh && fight::fond(c,2) && give(c)) {
                return ko ? L"\uc774\uac70 \ubc1b\uc73c\uc138\uc694. \uc798 \uc5b4\uc6b8\ub9b4 \uac70\uc608\uc694." : L"Here. I think this would suit you.";
            }
            fight::does(c,"bashful");
            minds::perform(c,{ActShyWave,ActTalkRelaxed,MannerMerry,minds::LookLara,MienJoy,38,3,1});
            return ko ? L"\uc6c3\uc73c\uc2dc\ub2c8\uae4c \ucc38 \ubcf4\uae30 \uc88b\uc544\uc694." : L"You've got a lovely smile, you know.";
        }
        return ko ? L"\uace0\ub9c8\uc6cc\uc694." : L"Thank you.";
    }
    if (k == Threat || k == Insult || k == Mock) {
        if (k == Mock) fight::provoke(c,fight::Mocked);
        else deed(c,k == Threat ? minds::Threat : minds::Insult);
        if (p->mode == Off || p->mode == Run) return ko ? L"\ub410\uc5b4\uc694. \uac08\uac8c\uc694." : L"That's it. I'm off.";
        if (p->mode == Face || p->mode == Scrap) return ko ? L"\ub2e4\uc2dc \ub9d0\ud574 \ubd10." : L"Go on. Say that again.";
        return ko ? L"\ub9d0\uc870\uc2ec\ud558\uc138\uc694." : L"Mind your tongue.";
    }
    const auto* w = here(c);
    if (!w || !clear(w->now) || !able(c) || distance(w->now) > 3*M || g.now.armed || g.now.riding)
        return ko ? L"\uc9c0\uae08\uc740 \uc548 \ub3fc\uc694." : L"Not just now.";
    if (k == Push || k == Slap) {
        if (distance(w->now) > .91f*M || (w->now.x-g.now.x)*std::sin(g.now.yaw)+(w->now.z-g.now.z)*std::cos(g.now.yaw)<.76f*distance(w->now))
            return ko ? L"\uadf8 \uc190 \uce58\uc6cc\uc694." : L"Keep your hands to yourself.";
        play(*p,HerTurn,.65);
        p->choice = k; p->contact = now()+.29;
        return ko ? L"\uc774\ubd10\uc694!" : L"Oi!";
    }
    const int step_ = k == Hand ? 6 : k == Cheek ? 5 : k == Hug ? 4 : k == Arm ? 3 : 1;
    if (!fight::fond(c,step_) || (together != kNobody && together != c)) {
        p->refusal = now()+60;
        minds::perform(c,{ActNo,ActStepBack});
        return ko ? L"\uc544\ub1e8. \uadf8\ub7ec\uace0 \uc2f6\uc9c0 \uc54a\uc544\uc694." : L"No, I'd rather not.";
    }
    p->choice = k;
    if (k == Arm || k == Hand) {
        together = c;
        p->x=w->now.x; p->z=w->now.z;
        play(*p,Together,90);
        return ko ? L"\uac19\uc774 \uc880 \uac78\uc744\uae4c\uc694?" : L"Let's walk a little way.";
    }
    play(*p,Warm,5);
    return ko ? L"\uc88b\uc544\uc694." : L"Come here, then.";
}
bool target(int id, float& x, float& y, float& z) {
    if (id < first) return false;
    const uint32_t c = uint32_t(id-first);
    const auto* w = here(c);
    if (!w || !able(c) || !clear(w->now) || g.now.riding || g.now.armed) return false;
    x=w->now.x; y=w->now.y; z=w->now.z;
    return true;
}
int nearest(float x,float y,float z,float yaw,int prefer,float& distance_,float& bearing) {
    if (!g.on || !g.world.folk || g.now.armed || g.now.riding) return -1;
    int slots[32], best=-1;
    float score=1e6f, sn=std::sin(yaw), cs=std::cos(yaw);
    const int n = g.world.folk->near_walkers(x,z,556,slots,32);
    auto consider = [&](int i) {
        const auto& w = minds::body(i);
        if (w.doing == walkers::Away || std::fabs(w.now.y-y)>135) return;
        const float dx=w.now.x-x, dz=w.now.z-z, d=std::hypot(dx,dz);
        if (d < 128 || d > 556) return;
        const float a=std::atan2(dx*cs-dz*sn,dx*sn+dz*cs);
        if (std::fabs(a)>.72f) return;
        const int id=first+int(w.id);
        const float s=d+340*std::fabs(a)-(id==prefer?1500.f:0.f);
        float u,v,h;
        if (s<score && target(id,u,h,v)) { score=s; best=id; distance_=d; bearing=a; }
    };
    for (int i=0;i<n;++i) consider(slots[i]);
    for (int i=minds::first_indoor();i<minds::bodies();++i) consider(i);
    return best;
}
bool land(uint32_t c, fight::How how, bool low, bool counter, int chain, const float* fist) {
    using namespace fight;
    float x,y,z;
    if (waiting || !target(first+int(c),x,y,z)) return false;
    const float dx=x-g.now.x,dz=z-g.now.z,d=std::hypot(dx,dz);
    const bool kick=how==Foot, push=how==Shoved, slap=how==Slapped;
    const float range=kick?528.f:push||slap?490.f:455.f;
    if (d<100 || d>range || dx*std::sin(g.now.yaw)+dz*std::cos(g.now.yaw)<.76f*d) return false;
    const float h=push?510.f:low?388.f:660.f;

    Hit contact{c,push?Chest:low?Belly:Head,0,{x-dx/d*65,y+h,z-dz/d*65},{}};
    if (!sweep(fist,fist,16,kNobody,contact) || contact.citizen!=c) return false;
    auto* p=find(c);
    const bool block=p && p->mode==Scrap && p->close && !counter && !p->contact && !kick &&
                     (p->style==Cover || (p->style==Boxer && !low && !chain && now() < p->next-.25));
    const float power=block?4.f:push?6.f:slap?10.f:kick?48.f:counter?36.f:low?26.f:22.f+3*(std::min)(chain,3);
    Blow blow{minds::kLara,block?ArmL:contact.part,how,power,{dx/d,0,dz/d},{}};
    std::copy_n(contact.at,3,blow.at);
    if (!strike(c,blow)) return false;
    if (block) does(c,"block",1.65f);
    hold(c,40);
    deed(c,push?minds::Shove:minds::Fight,slap?19:push?32:48);
    return true;
}
bool hit(int id,bool kick,bool slap,bool low,bool counter,int chain,const float* fist) {
    return id>=first && land(uint32_t(id-first),kick?fight::Foot:slap?fight::Slapped:fight::Fist,low,counter,chain,fist);
}
bool incoming(Incoming& blow) { blow=coming; coming={}; return blow.id!=0; }
// A man in guard can step onto her lead hand. A passer-by never does.
void meet(int id,float reach) {
    auto* p=find(uint32_t(id-first));
    if (!p || p->mode!=Scrap || p->contact || p->style==Cover || p->recover>now() || waiting) return;
    p->stand=minds::in::clamp(reach/M,.64f,.89f);
    p->meet=now()+.29; ask_now(p->who);
}
static float tip[3];
static double sampled=-1;
void palm_at(float x,float y,float z) {
    tip[0]=x; tip[1]=y; tip[2]=z; sampled=now();
}
bool reach(Reach& out) {
    out=palm;
    float at[3];
    if (const auto* p=find(together); p && p->close) {
        if (p->choice==Arm ? fight::crook(together,at) : fight::hand(together,true,at))
            out={at[0],at[1],at[2],(std::min)(1.f,float(now()-p->start)*3),-1,p->choice};
    } else if (flower!=kNobody && fight::hand(flower,true,at)) {
        float w=float((std::min)(now()-given-.31,1.45-(now()-given)))*2.3f;
        if (w>0) out={at[0],at[1]+18,at[2],(std::min)(1.f,w),-1,Kind};
    }
    return out.weight>0;
}
int helmets() { return wanted.load(std::memory_order_relaxed); }

void circle(Player& p, const walkers::Pose& a) {
    p.angle = std::atan2(a.x-g.now.x,a.z-g.now.z);
    p.x=a.x; p.z=a.z;
}
void gather(Player& p, const walkers::Walker& w) {
    if (!town.folk || g.now.room >= 0) return;
    int slots[32], spectators=0;
    int n=town.folk->near_walkers(w.now.x,w.now.z,6*M,slots,32);
    bool peace=false;
    for (const auto& q:cast) {
        if (q.mode==Ring) ++spectators;
        if (q.mode==Peace) peace=true;
    }
    for (int i=0;i<n;++i) {
        const auto& q=minds::body(slots[i]);
        if (q.id==w.id || !here(q.id) || find(q.id) || minds::duty(q.id) || !able(q.id) || !clear(q.now)) continue;
        const auto a=minds::in::person(q.id);
        const bool friend_=q.with==minds::slot_of(w.id) || w.with==slots[i] ||
            town.book->stance(q.id,w.id,int(g.now.minute/1440)).g[citizens::GWarmth]>=42;
        if (friend_ && a.cou>=40 && fight::against_her()<4) {
            fight::provoke(q.id,fight::HurtHisOwn);
            say(q.id,L"Get off my mate!",L"\ub0b4 \uce5c\uad6c\ud55c\ud14c\uc11c \ub5a8\uc5b4\uc838!");
            continue;
        }
        if (spectators>=6) continue;
        auto* other=add(q.id);
        if (!other) break;
        ++spectators;
        circle(*other,q.now);
        if (!peace && p.style!=Wild && a.cou>55 && a.agg<43) {
            play(*other,Peace,6); other->friend_=p.who; peace=true;
        } else {
            play(*other,a.cou<35?Run:Ring,8);
            if (other->mode==Ring && spectators<=2 && (line.who==kNobody || line.until<now()))
                say(q.id,L"Oi! Pack it in!",L"\uc774\ubd10\uc694! \uadf8\ub9cc \uc880 \ud574\uc694!");
        }
    }
}
void position(Player& p,float x,float z) {
    if (town.net) {
        int l=town.net->lies(x,z);
        if (l<0 || (l&24)) return;
    }
    p.x=x; p.z=z;
}
bool point(int i,float& x,float& z) {
    if (i<mark || i>=mark+int(std::size(cast))) return town.point && town.point(i,x,z);
    const auto& p=cast[i-mark];
    x=p.x; z=p.z;
    return p.mode!=Free;
}
static bool young(const walkers::Walker& w) {
    return (w.extra & walkers::Child) || (w.id<uint32_t(town.book->citizens()) && town.book->age(w.id)<18);
}
static int around(minds::Shun* out,int room) {
    int n=town.tapes?town.tapes(out,room):0;
    if (ring && n<room) out[n++]={centreX,centreZ,3.45f*M,false};
    return n;
}
static void audience() {
    waiting=false;
    bool active=false;
    for (const auto& p:cast)
        if (p.mode==Scrap || p.mode==HerTurn || (p.mode==Face && p.choice!=Nothing)) active=true;
    if (!town.folk || g.now.room>=0 || !active) { ring=false; return; }
    if (!ring || std::hypot(centreX-g.now.x,centreZ-g.now.z)>.72f*M) {
        centreX=g.now.x; centreZ=g.now.z; ring=true;
    }
    int slots[64];
    int n=town.folk->near_walkers(g.now.x,g.now.z,7*M,slots,64);
    for(int i=0;i<n;++i) {
        const auto& w=minds::body(slots[i]);
        if (!young(w) || w.hid || w.doing==walkers::Away) continue;
        if (distance(w.now)<5.2f*M && clear(w.now)) waiting=true;
        if (!w.off) ask_now(w.id);
    }
}
bool move(int slot,uint32_t c,minds::Move& m) {
    if (ring && young(minds::body(slot)) && distance(minds::body(slot).now)<7*M) {
        m={ActWalk,MannerNervous,minds::LookAhead,minds::kLaraAt|minds::kOffAt,1.f,0};
        m.up=m.haste=true; m.pace=2.6f; m.off=9;
        return true;
    }
    if (town.duty && town.duty(slot,c,m)) return true;
    const auto* p=find(c);
    if (!p || p->mode==Free) return false;
    const auto& w=minds::body(slot);
    const float d=distance(w.now);
    const int at=minds::kDutyAt|mark|int(p-cast);
    m={ActTalkAngry,MannerCross,minds::LookLara,minds::kLaraAt,.17f,0};
    m.up=m.into=true;
    auto go=[&](int to,float pace,float stop) { m.act=ActWalk; m.at=to; m.pace=pace; m.reach=stop; };
    switch (p->mode) {
    case Off: case Run:
        if (p->mode==Off && now()-p->start<.65) { m.act=ActNo; break; }
        m.act=ActWalk; m.at|=minds::kOffAt; m.off=p->mode==Run?14.f:7.f; m.haste=p->mode==Run; m.look=minds::LookAhead;
        if (p->mode==Run) { m.as=ActRun; m.pace=3.6f; }
        break;
    case Hands: m.act=now()-p->start<.85?ActCalm:ActBeg; m.manner=MannerNervous; break;
    case Face: case Scrap:
        if (p->mode==Scrap && p->style==Cover) { m.act=ActCower; break; }
        if (p->recover>now()) { m.act=ActHearAngry; break; }
        if (now()<p->meet && !p->contact) {
            if (d>p->stand*M) go(minds::kLaraAt,1.45f,p->stand);
            else m.act=ActHearAngry;
        } else if (p->mode==Scrap && !p->close) {
            go(at,d>1.65f*M?1.7f:.69f,.075f);
        } else if (d>(p->choice==Slap?.69f:.78f)*M && !p->contact)
            go(minds::kLaraAt,1.36f,p->choice==Slap?.67f:.755f);
        else m.act=p->contact?uint8_t(p->choice==Push?ActCalm:ActMoveOn):uint8_t(p->style==Cover?ActCower:ActHearAngry);
        break;
    case Ring: case Peace:
        if (std::hypot(p->x-w.now.x,p->z-w.now.z)>.38f*M) go(at,1.55f,.23f);
        else m.act=p->mode==Peace?ActCalm:(c&1)?ActWatch:ActCheer;
        break;
    case Warm:
        m.manner=MannerMerry;
        if (!p->close) {
            if (p->choice==Shake) go(minds::kLaraAt,1.1f,.76f);
            else go(at,.79f,.035f);
        }
        else m.act=p->choice==Shake?ActShakeHands:ActHug;
        break;
    case Together:
        m.manner=MannerStrolling;
        if (std::hypot(w.now.x-p->x,w.now.z-p->z)>41) {
            float speed=std::hypot(g.now.vx,g.now.vz);
            float lag=(g.now.x-w.now.x)*std::sin(g.now.yaw)+(g.now.z-w.now.z)*std::cos(g.now.yaw);
            go(at,minds::in::clamp((speed+2*lag)/M,.65f,2.6f),.069f);
            m.look=minds::LookAhead;
        } else m.act=ActHearRelaxed;
        break;
    case HerTurn: m.act=ActDoubleTake; break;
    default: break;
    }
    return true;
}
// Release a place in front while recovering. The third man can step in.
void answer(Player& p,const walkers::Pose& a,float d,bool baton=false) {
    const bool faces=facing(a)>.964f*d;
    if (p.contact) {
        const char* clip=nullptr;
        const float age=fight::clip_time(p.who,&clip);
        const auto k=clip?fight::swing_of(clip):fight::Other;
        if (k==fight::Other) { p.contact=0; p.next=now()+.85; return; }
        const int left=fight::touch_tick[k]-int(std::lround(age*30));
        const bool front=(a.x-g.now.x)*std::sin(g.now.yaw)+(a.z-g.now.z)*std::cos(g.now.yaw)>.38f*d;
        if ((left>0 || fight::meets(p.who)) && faces && (!coming.id || coming.ticks>left) && clear(a))
            coming={first+int(p.who),p.damage,left,int((p.contact-p.start)*30),front};
        if (left>0) return;
        p.contact=0;
        p.recover=now()+(!fight::meets(p.who)?.86:p.choice==Push || p.style==Pusher?.64:.42);
        p.close=false;
        p.next=now()+(!fight::meets(p.who)?1.8:p.style==Boxer && (p.swung&1)?.53:1.45);
        if (p.mode==Face) play(p,Off,3.7);
        ask_now(p.who);
        return;
    }
    if (now()<p.next || now()<gap || d>(baton?1.1f:p.choice==Slap?.70f:.79f)*M || d<.53f*M || !faces || !clear(a)) return;
    if (!baton && p.mode==Face && p.choice==Nothing) return;
    const bool push=p.mode==Face?p.choice==Push:p.style==Pusher;
    const bool jab=p.style==Boxer && !(p.swung&1);
    const bool slap=p.mode==Face && !push;
    const char* clip=baton?"baton":push?"shove":slap?"slap":p.style==Wild?"swing":jab?"jab":"cross";
    p.damage=baton?75:push?14:p.mode==Face?22:jab?32:58;
    if (!fight::does(p.who,clip)) return;
    p.guarding=false;
    p.start=now(); p.contact=now()+fight::touch_tick[fight::swing_of(clip)]/30.;
    ++p.swung;
    gap=now()+(fight::against_her()>2?.41:.56);
    ask_now(p.who);
}
void company(Player& p,const walkers::Pose& a,float d) {
    const bool walk=p.mode==Together, hers=p.mode==HerTurn;
    const float speed=std::hypot(g.now.vx,g.now.vz)/M;
    if (speed>2.7f || (!walk && d>3*M) || (walk && d>2.5f*M && now()>p.start+2) || !clear(a) ||
        (!hers && (fight::fear(p.who)>.4f || p.heat>.2f))) { play(p,Free,0); return; }
    const float sn=std::sin(g.now.yaw),cs=std::cos(g.now.yaw);
    if (walk) {
        const float lead=(std::max)(0.f,(speed-.42f)/1.1f)*M;
        const float width=(p.choice==Hand?.65f:.54f)*M;
        position(p,g.now.x-cs*width+sn*lead,g.now.z+sn*width+cs*lead);
        const bool side=std::hypot(a.x-g.now.x+cs*width,a.z-g.now.z-sn*width)<(p.close?.24f:.15f)*M &&
                        std::cos(a.yaw-g.now.yaw)>.85f && speed>.25f;
        if (side!=p.close) {
            fight::does(p.who,!side?"":p.choice==Hand?"hand_in_hand":"arm_in_arm",1,side);
            p.start=now(); p.close=side;
        }
        return;
    }
    const bool near=p.choice==Hug || p.choice==Cheek;
    if (near) {
        const float gap_=p.choice==Hug?132.f:149.f;
        position(p,g.now.x+sn*gap_-cs*55,g.now.z+cs*gap_+sn*55);
        if (std::hypot(a.x-p.x,a.z-p.z)>29) {
            if (p.close) { fight::does(p.who,""); play(p,Free,0); }
            return;
        }
    }
    if (!p.close && d<1.16f*M && (hers || facing(a)>.7f*d)) {
        p.close=true;
        if (!hers) {
            p.start=now(); p.until=now()+(p.choice==Hug?4:2.6);
            if (p.choice!=Shake) {
                fight::does(p.who,p.choice==Hug?"embrace":"cheek",1.15f);
                deed(p.who,minds::Embrace);
            }
            ask_now(p.who);
        }
    }
    if (p.close && p.choice!=Cheek && d < 1.22f*M) {
        const float blend=float((std::min)(now()-p.start,p.until-now()))*(hers?5.f:2.4f);
        float at[]={a.x,a.y+(p.choice==Slap?660.f:500.f),a.z};
        if (p.choice==Shake) fight::hand(p.who,true,at);
        palm={at[0],at[1],at[2],(std::min)(1.f,blend),-1,p.choice};
        if (hers && p.choice==Slap) palm.slap=int(std::lround((now()-p.start)*30));
    }
    if (hers && p.contact && now()>=p.contact) {
        p.contact=0;
        const bool push=p.choice==Push;
        if (sampled>=p.start && now()-sampled<.08 && land(p.who,push?fight::Shoved:fight::Slapped,false,false,0,tip))
            coming={push?-2:-1,0,0,0,false}; // the player's own contact sound
    }
}
int equipment(float at[3],float& yaw) {
    const auto c=watch::pursuer();
    const auto* w=here(c);
    if (flower!=kNobody) {
        if (now()>given+1.55 || !here(flower) || !able(flower) || g.now.armed) flower=kNobody;
        else if (fight::hand(flower,true,at)) {
            if (!rose) return 0;
            if (now()>given+.85 && now()-sampled<.09) std::copy_n(tip,3,at);
            yaw=here(flower)->now.yaw;
            return 5;
        }
    }
    if (!w || fight::hunted()<3 || !able(c) || !fight::hand(c,true,at)) return 0;
    yaw=w->now.yaw;
    return fight::hunted()>=4 && g.now.armed ? 4 : 3;
}
void patrol() {
    wanted.store(watch::searching()?-watch::pursuit():watch::pursuit(),std::memory_order_relaxed);
    const uint32_t c=watch::pursuer();
    const auto* w=here(c);
    if (!c || !w || !able(c) || fight::hunted()<3 || g.now.riding || watch::state()==watch::Asked) return;
    auto* p=add(c);
    if (!p) return;
    const float d=distance(w->now);
    p->until=now()+1;
    if (p->mode!=Free) play(*p,Free,1);
    if (!g.now.armed) {
        if (waiting) { p->contact=0; return; }
        if (watch::state()==watch::Chased && (std::hypot(g.now.vx,g.now.vz)>M || p->contact)) answer(*p,w->now,d,true);
        return;
    }
    p->contact=0;
    if (fight::hunted()<4 || d>28*M || d<100 || facing(w->now)<.8f*d || !clear(w->now)) { p->next=now()+.8; return; }
    if (!p->swung && !p->next) { fight::does(c,"aim"); p->next=now()+.86; }
    if (now()<p->next) return;
    float muzzle[]={w->now.x,w->now.y+580,w->now.z};
    fight::hand(c,true,muzzle);
    float dir[]={g.now.x-muzzle[0],g.now.y+483-muzzle[1],g.now.z-muzzle[2]};
    const float len=std::hypot(dir[0],dir[1],dir[2]);
    for (float& v:dir) v/=(std::max)(len,1.f);
    fight::shoot(c,fight::ServicePistol,muzzle,dir,1.8f);
    fight::does(c,(p->swung+1)%6?"fire":"reload");
    p->next=now()+(++p->swung%6==0?3.2:p->swung%2==0?1.3:.31);
}
void step(float dt) {
    palm.weight=(std::max)(0.f,palm.weight-4*dt);
    coming={};
    if (present || ring) audience();
    patrol();
    if (g.now.armed && now()>=aim && town.folk) {
        aim=now()+.45;
        int slots[24];
        const int n=town.folk->near_walkers(g.now.x,g.now.z,8*M,slots,24);
        for (int j=0;j<n;++j) {
            const auto& w=minds::body(slots[j]);
            const auto& a=w.now;
            if ((a.x-g.now.x)*std::sin(g.now.yaw)+(a.z-g.now.z)*std::cos(g.now.yaw)>.96f*distance(a)
                && !find(w.id) && clear(a)) fight::provoke(w.id,fight::AimedAt);
        }
    }
    if (!present) return;
    int front=0;
    for (const auto& p:cast) if (p.contact && p.mode!=HerTurn) ++front;
    present=false;
    for (auto& p:cast) {
        if (p.who==kNobody) continue;
        present=true;
        p.heat=(std::max)(0.f,p.heat-dt*.019f);
        if (now()>=p.until) {
            p.contact=0;
            if (p.mode==Hands) play(p,Run,6);
            else if (p.mode!=Free) play(p,Free,0);
            if (p.heat<=0 && now()>=p.refusal && now()>p.thanked+20) p=Player{};
            continue;
        }
        if (p.mode==Free) continue;
        const auto* w=here(p.who);
        if (!w || !able(p.who) || g.now.riding || distance(w->now)>12*M || minds::duty(p.who)) { play(p,Free,0); continue; }
        const auto& a=w->now;
        const float d=distance(a);
        if (p.mode==Hands) {
            if (now()>=p.next && now()>p.start+1.55 && !g.now.armed) {
                fight::does(p.who,"plead");
                p.next=p.until;
            }
            continue;
        }
        if (p.mode==Run || p.mode==Off) continue;
        if (g.now.armed) { yield(p); continue; }
        if (p.mode==Together || p.mode==Warm || p.mode==HerTurn) { company(p,a,d); continue; }
        if (p.mode==Sharp) continue;
        if (p.mode==Peace) {
            auto* other=find(p.friend_);
            const auto* u=here(p.friend_);
            if (!u || !other || other->mode!=Scrap) { play(p,Free,0); continue; }
            position(p,(g.now.x+u->now.x)*.5f,(g.now.z+u->now.z)*.5f);
            if (now()>p.start+1 && std::hypot(a.x-u->now.x,a.z-u->now.z)<1.22f*M && other->style!=Wild) {
                fight::does(p.who,"apart");
                say(p.who,L"Leave it, both of you!",L"\ub458 \ub2e4 \uadf8\ub9cc\ud574\uc694!");
                play(*other,Off,4);
                play(p,Sharp,1);
            }
            continue;
        }
        if (p.mode==Ring) {
            if (!fight::against_her()) play(p,Free,0);
            else {
                circle(p,a);
                const float r=(3.72f+.21f*(p.who%5))*M;
                position(p,g.now.x+std::sin(p.angle)*r,g.now.z+std::cos(p.angle)*r);
            }
            continue;
        }
        if (p.calls) { p.calls=false; circle(p,a); gather(p,*w); }
        const auto* b=fight::body(p.who);
        if (b && b->phase==fight::Reels) { p.contact=0; p.guarding=false; continue; }
        if (p.mode==Scrap && (p.blows>=(p.style==Cover?2:p.style==Boxer?5:3) || (b && b->points<29) || fight::fear(p.who)>.72f)) {
            yield(p); continue;
        }
        if (p.mode==Scrap && p.style==Cover) {
            if (!p.close) { fight::does(p.who,"block"); ask_now(p.who); }
            p.close=true;
            if (now()>p.start+2.6) yield(p);
            continue;
        }
        if (waiting && p.contact) { p.contact=0; p.guarding=false; fight::does(p.who,""); }
        if (now()<p.recover) continue;
        const bool was=p.close;
        p.close=p.contact || (!waiting && front<2 && now()>=p.next && now()>=gap && (d>.57f*M || p.mode==Face));
        if (!p.contact && p.close) ++front;
        if (p.mode==Scrap && !p.contact && !p.guarding && d<1.75f*M) {
            const char* stance=p.style==Boxer?"guard":p.style==Wild?"taunt":"in_face";
            p.guarding=fight::does(p.who,stance,1,true);
            ask_now(p.who);
        }
        if (p.close!=was) ask_now(p.who);
        if (p.close) answer(p,a,d);
        else if (p.mode==Scrap) {
            circle(p,a);
            p.angle+=(p.who&1?.22f:-.22f);
            position(p,g.now.x+std::sin(p.angle)*1.13f*M,g.now.z+std::cos(p.angle)*1.13f*M);
        }
    }
}
void reset() {
    for (auto& p:cast) p=Player{};
    sampled=-1;
    together=flower=kNobody; line={}; palm={}; coming={}; wanted=0; gap=aim=0; present=ring=waiting=false;
}
void join(minds::World& w) {
    reset();
    town=w;
    w.tapes=&around; w.duty=&move; w.point=&point; w.witness=&witness;
    private_word=&word;
    will::hands_on=[](uint32_t c,int how) { static const Choice as[]={Push,Slap,Threat,Arm,Hand,Hug,Cheek}; return how==7?give(c):how==8?give(c,false):how>=0 && how<7 && takes(c,as[how]); };
}
}
namespace fight { void brawl_step(float dt) { brawl::step(dt); } }
}
