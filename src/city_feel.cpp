// One first response per witness. Feet, companions, phones and the longer scene belong to the walkers, alarm and focus.
#include "city_feel.h"
#include "city_outcry.h"
#include "city_focus.h"
#include "city_mind_in.h"
#include "city_people.h"

namespace trmod { namespace fight {
bool chest(uint32_t,float*);
namespace {
using minds::in::g;
using minds::in::person;
using minds::in::share;
using minds::in::clamp;
constexpr float M = 434;
enum ReflexAct { None, Look, Back, Shelter, Mouth, Bolt, Crouch, Stiff, CryOut, Trip, Tremble, Tears, Nose, Turn, Recoil, Sick, Scorn, Spit, Aid, Press,
    Hands, Point, Knees, Scramble, Hide, Behind, WaveOff, Grieve, Furious, Winded, Ears, Slide };
const char* const clip[] = {"", "fear_look", "fear_step", "", "", "fear_run", "cower", "frozen",
    "scream", "stumble", "shake", "weep", "nose", "", "recoil", "gag", "contempt", "spit", "", "press_other",
    "head_hands","point_shout","knees_weep","fall_back","hide_eyes","look_back","wave_off","grieve",
    "rage_fist","double_over","cover_ears","wall_slide"};
struct Reflex {
    uint32_t who;
    Cause why;
    ReflexAct act, shown;
    float x, z, fear, sick, beat;
    double at, until, kneel;
    bool wake, called;
    bool flight=false, started=false, close=false, moving=false, inner=false, left=false, family=false;
    float pace=0, side=0;
    double duck=-100, glance=-100, nextLook=0;
    float lookSide=1, lookX=0, lookZ=0;
    uint32_t mate=~0u;
    bool leads=false, linked=false, aggrieved=false, visible=false;
    double sight=-1;
};
constexpr int room = 512;
Reflex street[room];
int count;
std::vector<int16_t> index;
double launch=-100, reportAt=-100, lastShot, lastWave, last;
float smell, blood;
Reflex* find(uint32_t c) { return c < index.size() && index[c] >= 0 ? street + index[c] : nullptr; }
float distance(float x, float z, float a, float b) { return std::hypot(x-a,z-b)/M; }
// Neighbours seldom make the same gesture. Prefer his first choice unless it is already common here.
ReflexAct choose(const ReflexAct (&choices)[10], float r, Cause why, float x, float z) {
    int first = (std::min)(9,int(r*10)), seen[Slide+1] = {};
    for (int j=0;j<count;++j) {
        auto& a = street[j];
        if (a.why == why && g.now.seconds-a.at < 1 && std::abs(a.x-x)+std::abs(a.z-z) < 2*M) ++seen[a.act];
    }
    int best = first;
    for (int k=1;k<10 && seen[choices[best]];++k) {
        const int next = (first+k)%10;
        if (seen[choices[next]] < seen[choices[best]]) best = next;
    }
    return choices[best];
}
bool fallen(Cause w) { return w == BodySeen || w == WoundSeen; }
bool gunfire(Cause w) { return w == ShotHeard || w == ScreamHeard || w == GunSeen; }
bool dirty(Cause w) { return w == Stench || w == BloodOnHer || w == Vermin; }
bool engaged(uint32_t c) {
    const Body* b = body(c);
    return (b && b->phase != Up) || fighting(c) || minds::in::on_duty(c);
}
bool locate(uint32_t id,outcry::Person& out) {
    if(!g.on || id>=index.size()) return false;
    const auto p=person(id);
    if(p.age<18) return false;
    out={0,0,0,p.age,bool(p.flags&minds::in::Woman),p.courtesy<45 || p.purse<2,p.courtesy>68};
    int i=minds::slot_of(id);
    if(i>=0) {
        const auto& w=minds::body(i);
        if(w.id==id && !w.hid && w.doing!=walkers::Away) {
            out.x=w.now.x;out.y=w.now.y+650;out.z=w.now.z;
            return true;
        }
    }
    float at[3];
    if(!chest(id,at)) return false;
    out.x=at[0];out.y=at[1];out.z=at[2];
    return true;
}
}
void clear_feelings() {
    index.assign(g.world.book ? size_t(g.world.book->citizens()) : 0,-1); count = 0;
    launch = reportAt = lastShot = lastWave = -100;
    last = g.now.seconds;
    smell = blood = 0;
    outcry::reset(int(index.size()),391,locate);
}
float stench() { return smell; }
void stained(Cause w, float r) { if (w == Stench) smell = clamp(r,0,1); if (w == BloodOnHer) blood = clamp(r,0,1); }
float berth() { return (std::max)(3.15f * smell, 2.45f * blood); }
float fear(uint32_t c) { const auto a = find(c); return a ? a->fear : 0; }
float disgust(uint32_t c) { const auto a = find(c); return a ? a->sick : 0; }
const char* response(uint32_t c) {
    const auto a = find(c);
    if (!a) return "";
    if (a->act == Shelter) return "shelter";
    if (a->act == Turn) return "turn";
    return a->act == Aid ? "help" : a->act == Mouth ? "aghast" : clip[a->act];
}
bool place(int at, float& x, float& z) {
    const auto a = find(uint32_t(at - origin));
    if (!a) return false;
    x = a->x; z = a->z;
    return true;
}

void feels(uint32_t c, Cause w, float strength, float x, float z) {
    if (!g.on || c >= index.size() || engaged(c)) return;
    Reflex* a = find(c);
    float s = clamp(strength,0,1);
    const double now = g.now.seconds;
    if (w == Comforted) {
        if (a) { a->fear *= 1-s; a->sick *= 1-s; a->until = now; a->wake = true; }
        return;
    }
    if(s<.16f) return;
    if(a && a->flight) return;
    if (w == ShotHeard) lastShot = now;
    if (a && now < a->until && (w == ScreamHeard || (dirty(w) && a->why == w) || (fallen(w) && fallen(a->why)))) return;
    if (a && now < a->until && w == a->why && now < a->at+5) {
        if (w == ShotHeard || w == GunSeen) a->until = now + 12;
        return;
    }
    const auto p = person(c);
    const bool young = p.age < 18, medic = (p.flags & minds::in::Medic) != 0;
    const bool brave = medic || p.cou >= 72 || (p.flags & minds::in::Police);
    const float edge = (p.wor - p.cou)*.0035f;
    const float f = clamp(s + edge - (brave ? .2f : 0),0,young ? .69f : 1.f);
    const float r = share(c, uint32_t(now/12) + 391);
    float dread = f, revulsion = 0;
    ReflexAct act;
    if (w == Deed_) {
        dread = 0;
        revulsion = s*.58f;
        act = !young && p.agg > 60 && p.courtesy < 40 ? Spit : Scorn;
    } else if (dirty(w) || fallen(w)) {
        dread = fallen(w) ? .74f*f : w == BloodOnHer ? .48f*f : 0;
        revulsion = clamp(s*(.54f + .006f*p.neat + .32f*r),0,young ? .69f : 1.f);
        if (fallen(w) && brave && !young) { act = Aid; revulsion *= .3f; }
        else if (young) act = fallen(w) ? Back : Turn;
        else if (fallen(w)) {
            static const ReflexAct choices[] = {Mouth, Hands, Stiff, Nose, Recoil, Tremble, Hide, CryOut, Turn, Sick};
            act = choose(choices,r,w,x,z);
            if (revulsion < .45f) act = Turn;
            if (act == Sick) revulsion = (std::max)(revulsion,.76f);
        } else act = revulsion >= .75f && r > .78f ? Sick : r < .2f ? Recoil : r < .49f ? Nose : Turn;
    } else if (w == GunSeen) {
        if (a && a->why == GunSeen) return;
        act = young || r<.45f ? Turn : Back;
    } else if(w==FightSeen) act=young?Back:r<.25f?Mouth:r<.55f?Back:Look;
    else if (f < .45f) act = Look;
    else if (young) act = Back;
    else if (gunfire(w)) {
        // A street empties. Most run, each a heartbeat later than the one before; the few who cannot are what one remembers.
        if (f < .72f) act = r < .38f ? Bolt : r < .58f ? Shelter : r < .8f ? Back : Mouth;
        else act = r < .62f ? Bolt : r < .69f ? Stiff : r < .76f ? CryOut : r < .81f ? Trip : r < .89f ? Crouch : r < .96f ? Shelter : Back;
        if (act == Trip && (p.age > 66 || p.limits)) act = Crouch;
    } else if (f < .75f) act = r < .32f ? Shelter : r < .66f ? Back : Mouth;
    else {
        static const ReflexAct panic[] = {Bolt, Crouch, Stiff, CryOut, Trip, Back, Mouth, Shelter, Tremble, Bolt};
        act = choose(panic,r,w,x,z);
        if (act == Trip && (p.age > 66 || p.limits)) act = Crouch;
    }
    if (a && now < a->until) {
        // A burst keeps them running. It never restarts the first flinch. A scream cannot feed itself.
        if (now < a->at+4 && w != ShotHeard && !(act == Aid && fallen(w)) &&
            (a->why == ShotHeard || dread + revulsion < a->fear + a->sick)) return;
    }
    if (!a) {
        if (count == room) return;
        index[c] = int16_t(count);
        a = street + count++;
        *a = {};
    }
    const int i = minds::slot_of(c);
    const float d = i < 0 ? 0 : distance(x,z,minds::body(i).now.x,minds::body(i).now.z);
    if(fallen(w) && !young) outcry::heard(outcry::Found,x,z,c,d<6);
    const float beat = share(c,77);
    const double at = now + .04 + .29*beat + (w == ShotHeard || w == ScreamHeard ? .027*d : .04);
    *a = {c,w,act,None,x,z,(std::max)(a->fear,dread),(std::max)(a->sick,revulsion),beat,at,
          at + (dirty(w) ? 11 : fallen(w) ? 18 : gunfire(w) ? 14 : 8) + beat*4,0,true,false};
}

// Direct events without a deed. Only those on this side of a wall see it.
void shock(outcry::Event e,float x,float z,uint32_t subject,float yaw) {
    if(!g.on || !g.world.net || (g.now.room>=0 && e!=outcry::Rail && e!=outcry::Pop)) return;
    const bool sea=e==outcry::Sea, small=e==outcry::Pop;
    const float reach=sea || e==outcry::Blast?42.f:small?9.f:21.f;
    float best=reach;
    uint32_t one=~0u;
    for(int i=0;i<minds::bodies();++i) {
        const auto& w=minds::body(i);
        if(w.id==subject || w.id>=index.size() || w.hid || w.doing==walkers::Away || w.doing==walkers::Lie ||
           w.doing==walkers::Board || minds::in::zone(i)!=g.now.room) continue;
        const auto& p=w.now;
        float d=distance(p.x,p.z,x,z);
        if(d>reach || engaged(w.id)) continue;
        float u=sea?p.x+12*M*std::sin(yaw):x,v=sea?p.z+12*M*std::cos(yaw):z;
        if(g.now.room<0 && !g.world.net->sees(p.x,p.z,u,v)) continue;
        if(sea && std::cos(p.yaw-yaw)<.12f) continue;
        if(small) {
            if(d<best && person(w.id).age>=18 && !find(w.id)) {one=w.id;best=d;}
            continue;
        }
        bool child=person(w.id).age<18;
        if(!child) outcry::heard(e,x,z,w.id,d<6);
        feels(w.id,sea?Chased_:e==outcry::Torn?BodySeen:CrashSeen,1-.35f*d/reach,u,v);
        if(auto a=find(w.id); a && !a->flight) {
            if(child) {a->act=Bolt;a->at=g.now.seconds;}
            else if(sea) a->act=a->beat<.5f?Hands:Stiff;
            else if(e==outcry::Torn && a->beat<.38f) a->act=Sick;
        }
    }
    if(one!=~0u) {
        outcry::heard(e,x,z,one);
        feels(one,Chased_,.5f,x,z);
        if(auto a=find(one)) a->act=Look;
    }
}
void witness(uint32_t c, const minds::Deed& d, bool saw, float m) {
    Cause w;
    float s = 1;
    switch (d.kind) {
    case minds::Shot: w = ShotHeard; break;
    case minds::Threat: w = FightSeen; s = .62f; break;
    case minds::Weapon: w = GunSeen; s = .86f; break;
    case minds::Fight: w = FightSeen; s = .76f; break;
    case minds::Killed: w = BodySeen; break;
    case minds::KnockedDown: w = minds::in::lies_there == minds::kNobody ? CrashSeen : WoundSeen; break;
    case minds::Crash: w = CrashSeen; break;
    case minds::Chased: w = Chased_; s = .7f; break;
    case minds::Insult: case minds::Theft: case minds::Shove:
        if (d.who != minds::kLara) return;
        w = Deed_; break;
    default: return;
    }
    if (!saw && w != ShotHeard && w != CrashSeen) return;
    if(saw && (d.kind==minds::Killed || d.kind==minds::KnockedDown)) {
        const int i=minds::slot_of(c);
        if(i>=0 && d.to!=minds::as_who(c)) {
            const auto& p=minds::body(i).now;
            bool face=m<8 && (d.x-p.x)*std::sin(p.yaw)+(d.z-p.z)*std::cos(p.yaw)>0;
            outcry::heard(d.kind==minds::Killed?outcry::Killing:outcry::Fall,d.x,d.z,c,face,false,d.who==minds::kLara);
            if(auto a=find(c);a && d.kind==minds::Killed) {
                a->aggrieved=d.who==minds::kLara;
                if(a->mate==minds::as_citizen(d.to) && !a->family) {
                    a->linked=false;
                    a->until=std::min(a->until,g.now.seconds+3.2);
                }
            }
        }
    }
    if(d.kind==minds::Fight && d.to!=minds::as_who(c) && !engaged(c))
        outcry::heard(outcry::Brawl,d.x,d.z,c);
    if(d.kind==minds::Threat && saw && m<6 && share(c,301)<.16f) outcry::speak(c,outcry::Stop);
    if(d.kind==minds::Crash) outcry::heard(outcry::Road,d.x,d.z,c);
    feels(c,w,s - (std::max)(0.f,m-5)*(w == ShotHeard ? .013f : .031f),d.x,d.z);
}

// Called with the minds' short list, after focus has given people their parts.
void nearby(const int* slots, int n, uint8_t* wake) {
    const auto& now = g.now;
    if (now.seconds < last) clear_feelings();
    float tx,tz;
    if(outcry::dropped(tx,tz)) shock(outcry::Pop,tx,tz);
    Loud shots[8];
    const int bangs = heard(shots,8,last);
    // A casualty from BODY may have no road accident or death in the news.
    static unsigned part;
    if (now.room < 0) for (int j=int(++part%8);j<n;j+=8) {
        const auto& down = minds::body(slots[j]);
        if (down.doing == walkers::Away || down.id >= index.size()) continue;
        const Body* b = body(down.id);
        if (!b || (b->phase != Wounded && b->phase != OutCold && b->phase != Dead) || person(down.id).age < 18) continue;
        for (int k=0;k<n;++k) if (k != j) {
            const auto& w = minds::body(slots[k]);
            const float d = distance(w.now.x,w.now.z,down.now.x,down.now.z);
            if (d < 16 && w.doing != walkers::Away && g.world.net->sees(w.now.x,w.now.z,down.now.x,down.now.z))
                feels(w.id,b->phase == Dead ? BodySeen : WoundSeen,1-.032f*d,down.now.x,down.now.z);
        }
    }
    const bool look = now.armed || smell > .2f || blood > .2f;
    if (bangs) {const auto& q=shots[bangs-1];volley(q.x,q.z,q.from);}
    if (look && !now.riding && now.room < 0) for (int j=0;j<n;++j) {
        const auto& w = minds::body(slots[j]);
        if (w.doing == walkers::Away || w.doing == walkers::Lie || minds::indoors(slots[j])) continue;
        const auto& p = w.now;
        if (!look || now.riding || now.room >= 0 || std::abs(now.y-p.y) > 2*M) continue;
        const float d = distance(p.x,p.z,now.x,now.z);
        const Cause cause = now.armed ? GunSeen : blood > smell ? BloodOnHer : Stench;
        if (d > (now.armed ? 8 : cause == Stench ? 5 : 8) || !g.world.net->sees(p.x,p.z,now.x,now.z)) continue;
        if (d > 2 && cause != GunSeen && cause != Stench && (now.x-p.x)*std::sin(p.yaw)+(now.z-p.z)*std::cos(p.yaw) < 0) continue;
        feels(w.id,cause,now.armed ? 1-.045f*d : (std::max)(blood,smell)*(1.16f-.083f*d),now.x,now.z);
    }
    // A real cry, once. The delay in feels carries it on past those who saw the shot.
    for (int k=0;k<count;++k) {
        auto& a = street[k];
        const auto voice=outcry::mouth(a.who);
        const bool calls=voice && voice->kind==outcry::Scream && !a.called && a.why!=ScreamHeard && now.seconds-lastWave>1.1;
        const int slot=minds::slot_of(a.who);
        if(slot>=0) {
            const auto& w=minds::body(slot);
            const auto state=a.shown==Grieve ? outcry::Mourning : a.shown==Sick ? outcry::Sick :
                a.shown==Furious ? outcry::Angry : a.shown==Crouch || a.shown==Slide ? outcry::Hiding :
                a.leads && a.linked ? outcry::Pulling : w.doing==walkers::Run ? outcry::Running :
                now.seconds>a.at+5 ? outcry::Shaken : outcry::Still;
            if(now.seconds>=a.sight) {
                a.visible=!minds::indoors(slot) && g.world.net->sees(now.x,now.z,w.now.x,w.now.z);
                a.sight=now.seconds+.36+.21*a.beat;
            }
            outcry::react(w.id,state,a.visible && !w.hid && w.doing!=walkers::Away);
        }
        if (!a.wake && !calls) continue;
        const int i = minds::slot_of(a.who);
        if (i < 0 || i >= minds::bodies()) continue;
        if (a.wake) { wake[i] = 1; a.wake = false; }
        if (!calls) continue;
        a.called = true;
        lastWave = now.seconds;
        const auto& p = minds::body(i).now;
        for (int j=0;j<n;++j) {
            const auto& w = minds::body(slots[j]);
            if (w.doing != walkers::Away && w.id != a.who && !minds::indoors(slots[j]))
                feels(w.id,ScreamHeard,.83f-.032f*distance(p.x,p.z,w.now.x,w.now.z),p.x,p.z);
        }
    }
    feel_step(clamp(float(now.seconds-last),0,.25f));
    last = now.seconds;
}
void feel_step(float dt) {
    const auto& n = g.now;
    const float wash = focus::street().submerged && n.room < 0 ? 1.f : dt*(.009f + .092f*n.rain);
    smell = (std::max)(0.f,smell-wash);
    blood = (std::max)(0.f,blood-wash);
    for (int i=count; i-- > 0;) {
        auto& a = street[i];
        if(a.shown==Grieve) {
            int slot=minds::slot_of(a.who);
            if(slot<0 || (minds::body(slot).act!=city::ActKneel && n.seconds>a.kneel+.5)) {
                if(!engaged(a.who)) does(a.who,"");
                a.shown=Tears;
            }
        }
        if (n.seconds >= a.until) {
            index[a.who] = -1;
            if (i != --count) { a = street[count]; index[a.who] = int16_t(i); }
        } else if (n.seconds > a.at+3) {
            a.fear = (std::max)(0.f,a.fear-dt*.085f);
            a.sick = (std::max)(0.f,a.sick-dt*.105f);
        }
    }
}

namespace {
// Look along the pavement for a corner that really hides him, or a wall to steady himself against.
bool refuge(Reflex& a, const walkers::Pose& p, bool wall) {
    const auto& net = *g.world.net;
    const float h = std::atan2(p.x-a.x,p.z-a.z);
    for (float side : {0.f,1.2f,-1.2f,.65f,-.65f}) {
        const float dx = M*std::sin(h+side), dz = M*std::cos(h+side);
        for (float t=.6f;t<5;t+=.55f) {
            const float x = p.x+t*dx, z = p.z+t*dz;
            int ground = net.lies(x,z);
            if (ground < 0 || (ground & 24)) break;
            if (wall ? (net.lies(x+.6f*dx,z+.6f*dz)&16) == 0 : net.sees(x,z,a.x,a.z)) continue;
            if (!net.sees(p.x,p.z,x,z) || (focus::street().can && !focus::street().can(minds::slot_of(a.who),x,z))) break;
            a.x = x; a.z = z;
            return true;
        }
    }
    return false;
}
void show(Reflex& a, ReflexAct what) {
    if (a.shown == what) {
        if (what != Bolt && what != Look && what != Press) return;
        const char* playing = nullptr;
        if (clip_time(a.who,&playing) >= 0) return;
    }
    a.shown = what;
    if (*clip[what] && person(a.who).age >= 18) does(a.who,clip[what],.94f+.16f*a.beat,what==Grieve);
}
}
// A report reaches the whole square, including people who are outside the conversation shortlist.
void volley(float x,float z,uint32_t from) {
    const double now=g.now.seconds;
    if (!g.on || g.now.room>=0 || now-reportAt<.065) return; // deed and gun report of the same round
    const bool fresh=now-reportAt>6;
    reportAt=lastShot=now;
    struct Near { float d; int i; } near[room];
    int n=0;
    for(int i=0;i<minds::bodies() && n<room;++i) {
        const auto& w=minds::body(i);
        if(w.doing==walkers::Away || w.hid || minds::indoors(i) || w.doing==walkers::Board || minds::as_who(w.id)==from) continue;
        float d=distance(x,z,w.now.x,w.now.z);
        if(d<34) near[n++]={d,i};
    }
    std::sort(near,near+n,[](Near a,Near b){return a.d<b.d;});
    int frame=0, roles=0;
    bool tripped=false;
    for(int j=0;j<n;++j) {
        const auto& w=minds::body(near[j].i);
        const float d=near[j].d;
        auto a=find(w.id);
        if(a && a->flight) {
            if(d<21) a->duck=now;
            a->until=now+15+9*a->beat;
            continue;
        }
        feels(w.id,ShotHeard,1-.009f*d,x,z);
        a=find(w.id);
        if(!a || engaged(w.id)) continue;
        const auto p=person(w.id);
        const int wait=p.age<18?1:d<=10 ? ++frame : int(.9f*d+(5+.96f*d)*a->beat);
        a->at=now+wait/30.; a->until=now+13+9*a->beat;
        a->x=x; a->z=z; a->why=ShotHeard; a->flight=true; a->inner=d<=10;
        a->act=Bolt; a->shown=None; a->wake=false; a->close=j<39;
        if(p.age>=18) outcry::heard(outcry::Report,x,z,w.id,false,false,from==minds::kLara);
        a->nextLook=now+1.52+1.45*share(w.id,315);
        a->pace=p.age>68 ? 2.75f+.56f*a->beat : p.age<12 ? 3.65f : 3.72f+.88f*a->beat;
        if(p.age>=18 && w.with<0 && d<15 && fresh) {
            ++roles;
            static const ReflexAct choices[]={CryOut,Ears,Stiff,Hands,Point,Crouch,WaveOff,Hide,Bolt,Scramble};
            a->act=choose(choices,roles==1?0.f:a->beat,ShotHeard,x,z);
            if(a->act==Scramble) {
                if(tripped || p.age>=65 || p.limits) a->act=Bolt;
                else tripped=true;
            }
        }
    }
    for(int j=0;j<n;++j) {
        const auto& w=minds::body(near[j].i);
        if(w.with<0 || w.with>=minds::bodies()) continue;
        if(person(w.id).age>=18) {
            const auto& lead=minds::body(w.with);
            auto a=find(lead.id),b=find(w.id);
            if(a && b && a->flight && b->flight && person(lead.id).age>=18) {
                a->mate=w.id;b->mate=lead.id;a->leads=true;
                a->act=b->act=Bolt;
                a->at=b->at=std::min(a->at,b->at);
            }
            continue;
        }
        auto adult=find(minds::body(w.with).id), child=find(w.id);
        if(adult && child && adult->flight && child->flight) {
            adult->family=true; adult->close=false; adult->act=Bolt;
            adult->at=child->at=now;
            adult->mate=~0u;adult->linked=adult->leads=false;
            child->until=adult->until;
        }
    }
    // Friends who happened to meet here have no permanent walker link.
    if(fresh) for(int j=0;j<n && near[j].d<15;++j) {
        const auto& w=minds::body(near[j].i);
        auto a=find(w.id);
        if(!a || !a->flight || a->family || a->mate!=~0u || w.with>=0 || person(w.id).age<18) continue;
        const minds::in::Tie* ties=nullptr;
        int many=minds::in::ties(w.id,&ties);
        for(int k=0;k<many;++k) {
            const auto& tie=ties[k];
            if(tie.kind<minds::in::TMate || tie.kind>minds::in::TFriend || tie.close<28) continue;
            auto b=find(tie.who);
            if(!b || !b->flight || b->mate!=~0u || b->family || person(b->who).age<18) continue;
            int slot=minds::slot_of(b->who);
            if(slot<0) continue;
            const auto& other=minds::body(slot);
            if(other.with>=0 || distance(other.now.x,other.now.z,w.now.x,w.now.z)>1.5f ||
               !g.world.net->sees(other.now.x,other.now.z,w.now.x,w.now.z)) continue;
            a->mate=b->who;b->mate=a->who;a->leads=true;
            a->act=b->act=Bolt;
            a->at=b->at=std::min(a->at,b->at);
            break;
        }
    }
}

// A single owner from the first turn to the pause at the edge of the square.
bool flight(uint32_t id,float x,float y,float z,const walkers::Scene& s,const walkers::Walker* leader,Flight& step) {
    auto a=find(id);
    if(!a || !a->flight) return false;
    const double now=g.now.seconds;
    const float t=float(now-a->at), d=distance(x,z,a->x,a->z);
    step={0,0,0,city::ActFright,!a->started,false,a->family};
    if(now>=a->until-.05 || engaged(id)) {
        if(a->moving && !engaged(id)) does(id,"");
        step.done=true; a->flight=false; a->until=now; return a->started;
    }
    a->started=true;
    float dir=std::atan2(x-a->x,z-a->z);
    step.x=std::sin(dir); step.z=std::cos(dir);
    if(t<-.001f) { if(t<-.3f) step.x=step.z=0; return true; }
    if((a->act==CryOut || a->act==Stiff || a->act>=Hands) && t<(a->act==Scramble?2.1f:1.05f+.82f*a->beat)) {
        step.x=-step.x;step.z=-step.z;
        show(*a,a->act);return true;
    }
    if(a->mate!=~0u) {
        int i=minds::slot_of(a->mate);
        if(i>=0 && fleeing(a->mate)) {
            if(!a->leads && !leader) leader=&minds::body(i);
            const auto& other=minds::body(i).now;
            float dx=other.x-x,dz=other.z-z;
            float gap=std::hypot(dx,dz)/M;
            a->linked=t<2.8f && gap<1.15f;
            if(a->leads && gap>1.65f && t<3.5f) {
                step.x=dx;step.z=dz;show(*a,WaveOff);return true;
            }
        } else a->linked=false;
    }
    if(const auto c=outcry::mouth(id); c && c->kind==outcry::Scream && t<1.8f && !a->moving) {
        step.x=-step.x;step.z=-step.z;show(*a,CryOut);return true;
    }
    if(a->act==Trip && t<1.55f) {step.act=city::ActStaggered;show(*a,Trip);return true;}
    if(!leader && (d>=29+14*a->beat || t>11)) {
        if(a->moving) {does(id,""); a->moving=false;}
        step.x=-step.x; step.z=-step.z; step.act=a->beat>.8f ? city::ActWinded : city::ActWatch;
        if(a->close && person(id).age>=18) {
            if(a->aggrieved && !g.now.armed && d>12 && a->beat>.72f) show(*a,Furious);
            else if(a->beat>.8f) show(*a,Winded);
            else if(a->beat<.14f) show(*a,Knees);
        }
        return true;
    }
    float pace=a->pace;
    if(leader && leader->doing!=walkers::Away) {
        const float dx=leader->now.x-x,dz=leader->now.z-z;
        float gap=std::hypot(dx,dz)/M;
        if(auto b=find(leader->id);b && b->flight) {
            float side=std::remainder(std::atan2(dx,dz)-dir,6.2831853f);
            dir+=clamp(side,-1.23f,1.23f)*clamp(gap-.55f,0,1);
            pace=clamp(b->pace+(gap-1)*1.6f,2.3f,5.25f);
            if(leader->speed<.1f*M && gap<1.1f && t>1) { stride(id,0); step.act=city::ActWatch;return true; }
        }
    }
    if(a->linked) pace=2.4f;
    if(a->close && a->moving && !a->linked && now>=a->nextLook) {
        bool other=false;
        for(int j=0;j<count;++j) {
            const auto& b=street[j];
            if(now-b.glance<.82 && distance(x,z,b.lookX,b.lookZ)<2.6f) {other=true;break;}
        }
        a->nextLook=now+(other?.19:1.5+1.5*share(id,315));
        if(!other) {
            a->glance=now;a->lookX=x;a->lookZ=z;
            float cross=(a->x-x)*std::cos(dir)-(a->z-z)*std::sin(dir);
            a->lookSide=std::abs(cross)<.1f*M?(a->beat<.5f?-1.f:1.f):cross<0?-1.f:1.f;
        }
    }
    const float turnBack=glance_back(id);
    dir+=.11f*turnBack; pace*=1-.09f*std::abs(turnBack);
    if(now-a->duck<1.65) pace+=.86f;
    // Choose the nearest clear outward line. Remember which way he passed the stall.
    float nx,nz;
    const float side=a->side ? a->side : a->beat<.5f ? 1.f : -1.f;
    const auto clear=[&](float dx,float dz,float len) {
        const float u=x+dx*len,v=z+dz*len;
        if(g.world.net->lies(u,v)&16) return false;
        for(int i=0;i<s.nboxes;++i) {
            const auto& b=s.boxes[i];
            const float rx=u-b.x, rz=v-b.z;
            if(std::abs(rx*b.fx+rz*b.fz)<b.hd+.29f*M && std::abs(rx*b.fz-rz*b.fx)<b.hw+.29f*M) return false;
        }
        return true;
    };
    const float h=std::atan2(x-a->x,z-a->z);
    for(float turn : {0.f,.58f,-.58f,1.13f,-1.13f,1.49f,-1.49f}) {
        const float angle=dir+side*turn;
        if(std::cos(angle-h)<.015f) continue;
        const float dx=std::sin(angle),dz=std::cos(angle);
        if(!clear(dx,dz,.32f*M) || !clear(dx,dz,.82f*M)) continue;
        if(s.obstacle && s.obstacle(x,y+185,z,.84f*M*dx,0,.84f*M*dz,nx,nz)) continue;
        // Below the waist ray a plinth can rise several treads in a single stride.
        if(a->close && s.floor && std::abs(s.floor(x+dx*.65f*M,y,z+dz*.65f*M)-y)>.18f*M) continue;
        if(turn) a->side=turn>0 ? side:-side;
        step.x=dx;step.z=dz;step.pace=pace;
        break;
    }
    if(!step.pace || (a->act==Crouch && t>.7f && t<2.8f)) {
        step.pace=0;step.act=city::ActCower;
        if(a->close && a->shown!=Crouch) {
            if(a->act==Crouch) outcry::speak(id,outcry::GetDown);
            show(*a,Crouch);
        }
        a->moving=false;
    }
    return true;
}
bool fleeing(uint32_t id) {const auto a=find(id); return a && a->flight;}
// Test the actual step too. The crowd can have pushed him aside after he chose his line.
bool footfall(uint32_t id,float x,float z,float u,float v,const walkers::Scene& s) {
    auto a=find(id);
    if(!a || (u-x)*(x-a->x)+(v-z)*(z-a->z)<=0 || (g.world.net->lies(u,v)&16)) return false;
    for(int i=0;i<s.nboxes;++i) {
        const auto& b=s.boxes[i];
        float dx=u-b.x,dz=v-b.z;
        if(std::abs(dx*b.fx+dz*b.fz)<b.hd && std::abs(dx*b.fz-dz*b.fx)<b.hw) return false;
    }
    if(a->inner && !a->left) {
        if(g.now.seconds-launch<.03 || distance(x,z,u,v)<.002f) return false;
        launch=g.now.seconds; a->left=true;
    }
    return true;
}
float glance_back(uint32_t id) {
    auto a=find(id);
    if(!a || !a->moving || !a->flight) return 0;
    float t=float(g.now.seconds-a->glance)/(.5f+.3f*a->beat);
    if(t<0 || t>=1) return 0;
    float s=std::sin(t*3.14159265f);
    return a->lookSide*s*s;
}
float duck(uint32_t id) {
    auto a=find(id);
    if(!a || !a->flight || !a->moving) return 0;
    float t=float(g.now.seconds-a->duck);
    return clamp(t*7,0,1)*clamp((.58f-t)*3,0,1);
}
void stride(uint32_t id,float speed) {
    auto a=find(id);
    if(!a || !a->close || person(id).age<18) return;
    if(speed<.85f) { if(a->moving) does(id,""); a->moving=false;return; }
    if(a->linked) {
        a->moving=does(id,a->leads?"hand_in_hand":"arm_in_arm",1,true);
        a->shown=Bolt;return;
    }
    const bool low=a->beat<.8f;
    a->moving=does(id,low?"fear_run":"fear_look",1,true);
    a->shown=low?Bolt:Behind;
}
bool reaction(int i, minds::Move& m, bool reserved) {
    using namespace city;
    using namespace minds;
    const auto& w = minds::body(i);
    auto* ptr = find(w.id);
    if (!ptr || ptr->flight || reserved || w.with >= 0 || w.doing == walkers::Lie || w.doing == walkers::Board || engaged(w.id)) return false;
    auto& a = *ptr;
    const double now = g.now.seconds;
    const float t = float(now-a.at), b = a.beat;
    int k;
    const auto* scene = focus::town().member(w.id,k);
    if (scene && a.why!=GunSeen) {
        const auto role = scene->m[k].role;
        if (role == focus::Helper || role == focus::Kin || role == focus::Second || role == focus::Caller ||
            role == focus::Shepherd || role == focus::Child || role == focus::Subject || scene->voice.speaker == k) return false;
    }
    const int at = origin + int(w.id);
    m = {kActNone,MannerNervous,LookAhead,kNoWhere,.35f,0};
    if (t < 0) { m.seconds = -t; return true; }
    const bool child = person(w.id).age < 18;
    const auto still = [&](ReflexAct act, uint8_t fallback, uint8_t gaze = LookAt) {
        m.act = fallback; m.look = gaze; m.at = at; m.up = true; show(a,act);
        return true;
    };
    const auto leave = [&](ReflexAct act, float pace) {
        m.act = ActWalk; m.at = kOffAt | at; m.off = act == Bolt ? 24+18*b : 12+8*b; m.haste = 1; m.up = true; m.pace = pace;
        if (act == Bolt) m.as = ActRun;
        show(a,act);
        return true;
    };
    if (w.doing == walkers::Sit && t < .55f) { m.act = ActChairNervous; m.look = LookAround; return true; }
    const bool first = a.shown == None;
    const float d = distance(w.now.x,w.now.z,a.x,a.z);
    if(child && (fallen(a.why) || a.why==CrashSeen || a.why==FightSeen)) return leave(Bolt,3.1f);
    if (a.act == Aid) {
        // Focus and the alarm normally have the patient. A direct sighting without a deed still gets one pair of hands.
        for (auto& c : focus::town().groups) if (c.type && c.down && distance(a.x,a.z,c.event.p.x*M,c.event.p.z*M)<6) return false;
        if (g.now.armed || now-lastShot < 4) return still(Mouth,ActAghast);
        for (int j=0;j<count;++j) {
            auto& o = street[j];
            if (o.who == w.id || o.act != Aid || distance(a.x,a.z,o.x,o.z)>2 || slot_of(o.who)<0) continue;
            const bool trained = sent_for(w.id)==FirstAid, other = sent_for(o.who)==FirstAid;
            if (o.kneel || (trained != other ? other : o.who < w.id)) { a.act = Mouth; return still(Mouth,ActHalt); }
        }
        m.into = true;
        if (d > .92f) {
            if (t > 8 || (w.arrived && t > 1)) return false;
            m.act = ActWalk; m.at = at; m.reach = .72f; m.up = true; m.pace = 3.1f; m.haste = 1; return true;
        }
        if (!a.kneel) { a.kneel = now; outcry::speak(w.id,outcry::Ambulance); }
        if (now-a.kneel < 2) return still(Aid,ActKneelDown);
        if (now > a.until-2) return still(Aid,ActKneelUp);
        return a.why == WoundSeen ? still(Press,ActTend,LookDown) : still(Aid,ActKneel,LookDown);
    }
    if (a.why == Deed_) {
        if (first && b < .5f) outcry::speak(w.id,outcry::Shame);
        if (t < 2+b) return still(a.act,ActNo,LookLara);
        if (t < 4) return still(a.act,ActTurned,LookAway);
        return false;
    }
    if (dirty(a.why) || (fallen(a.why) && (a.act == Nose || a.act == Turn || a.act == Sick || a.act == Recoil))) {
        if (first && a.why == Stench) outcry::speak(w.id,b < .6f ? outcry::Smell : outcry::Wash);
        if (first && a.why == BloodOnHer) outcry::speak(w.id,outcry::Stain);
        // Inside the bow he steps away even if he was waiting in a queue.
        if ((a.why == Stench || a.why == BloodOnHer) && distance(w.now.x,w.now.z,g.now.x,g.now.z) < berth()-.25f && t < 3.2f) {
            if (first && a.act == Recoil) return still(Recoil,ActStepBack);
            m.act = ActWalk; m.at = kOffAt | kLaraAt; m.off = berth()+.25f+b; m.pace = 1.65f;
            m.up = true; m.look = LookAway; a.shown = Turn;
            return true;
        }
        if (a.act == Sick) {
            if (t < 2.8f) return still(Sick,ActCough,LookAway);
            if (a.shown != Shelter && !refuge(a,w.now,true)) a.act = Nose;
            if (a.act == Sick && t < 6) {
                if (distance(w.now.x,w.now.z,a.x,a.z) > .5f) {
                    m.act = ActWalk; m.at = at; m.reach = .3f; a.shown = Shelter; return true;
                }
                return still(Shelter,ActLeanWall,LookDown);
            }
        }
        if (a.act == Recoil && t < 1.3f) return still(Recoil,ActStepBack);
        if (a.act == Nose && t < 1.6f+b) return still(Nose,ActTouchFace,LookAway);
        if (t > 5) return false;
        m.look = LookAway; m.pace = 1.65f; m.haste = 1;
        show(a,Turn);
        return true;
    }
    if (a.act == Look) {
        if (t > 4) return false;
        m.look = LookAround; m.haste = 1; m.pace = 1.8f; show(a,Look); return true;
    }
    if (a.why == GunSeen) {
        if (!child && first) outcry::speak(w.id,outcry::HasGun);
        if (!child && a.act==Back && t<1.6f) {
            if(first) does(w.id,"hands_up");
            a.shown=Back; m.act=ActStepBack; m.look=LookLara; return true;
        }
        if(a.shown==Back) { does(w.id,""); a.shown=Turn; }
        if(d>10 || t>5) return false;
        m.act=ActWalk; m.at=kOffAt|at; m.off=11; m.up=true; m.pace=1.85f; a.shown=Turn;
        return true;
    }
    if (child) return leave(Back,2.45f);
    if (first && a.why == ShotHeard && a.act == Crouch && now-reportAt>.55) outcry::speak(w.id,outcry::GetDown);
    if (a.act == Shelter && first && !refuge(a,w.now,false)) a.act = Back;
    if (a.act == Shelter) {
        if (distance(w.now.x,w.now.z,a.x,a.z) > .6f && !w.arrived && t < 3) {
            m.act = ActWalk; m.at = at; m.pace = 2.45f; m.haste = 1; m.reach = .35f; show(a,Look); return true;
        }
        return t < 5 && still((g.world.net->lies(w.now.x+.45f*M,w.now.z)&16)?Slide:Crouch,ActCower,LookDown);
    }
    if (a.act == Back && t < 2.5f+b) return still(Back,ActStepBack);
    if (a.act == Mouth && t < 1.8f+b) return still(Mouth,ActAghast);
    if (a.why==FightSeen) return false;
    if (a.act == Crouch && t < 3.4f+3*b) return still(Crouch,ActCower,LookDown);
    if ((a.act==Hands || a.act==Hide) && t<2+b) return still(a.act,ActAghast);
    if (a.act == Stiff && t < (gunfire(a.why) ? 1.1f+1.4f*b : 2+3*b)) return still(Stiff,ActFrozen);
    if (a.act == CryOut && t < 1.5f+b) return still(CryOut,ActFright);
    if (a.act == Tremble && t < 4) return still(Tremble,ActHearNervous,LookDown);
    if (a.act == Tears && t < 5) return still(Tears,ActWeep,LookDown);
    if (fallen(a.why) && t > 3 && !g.now.armed && now-lastShot > 5) {
        if (d < 3.1f) { m.act = ActWalk; m.at = kOffAt | at; m.off = 3.5f+b; m.pace = 1.6f; return true; }
        if (b > .45f && t < 6+6*b && d < 8) return still(Mouth,ActHearSad);
        return false;
    }
    if (a.act == Trip && t < 3.6f) return still(Trip,ActStaggered);
    const bool wild = gunfire(a.why) && a.act != Back && a.act != Mouth;
    if (t < (wild ? 11+3*b : 6+b) && d < (wild ? 24+18*b : 12+8*b) && !(w.arrived && t>2))
        return wild || a.fear >= .61f ? leave(Bolt,(person(w.id).age > 62 ? 2.5f : 3.7f)+.9f*b) : leave(Look,2.5f);
    if (b > .61f && t < (wild ? 14 : 9) && !g.now.armed) return b > .85f ? still(Tears,ActWeep,LookDown) : still(Tremble,ActWinded,LookDown);
    if (distance(w.now.x,w.now.z,g.now.x,g.now.z) < 5) { m.at = kOffAt | kLaraAt; m.off = 8; m.act = ActWalk; m.haste = 1; return true; }
    return false;
}
void grieve(uint32_t id,float x,float z) {
    if(person(id).age<18) return;
    if(!find(id)) feels(id,BodySeen,1,x,z);
    if(auto a=find(id)) {
        a->kneel=g.now.seconds; a->until=g.now.seconds+50;
        show(*a,Grieve);
        outcry::heard(outcry::Found,x,z,id,true,true);
        outcry::react(id,outcry::Mourning,true);
    }
}
void tending(uint32_t c, minds::Move& m) {
    if(m.act==city::ActKneelUp) {
        if(auto a=find(c);a && a->shown==Grieve) {does(c,"");a->shown=Tears;}
        return;
    }
    if (m.act != city::ActKneel || !m.into) return;
    auto a = find(c);
    if (person(c).age < 18) return;
    int j;
    if (auto f = focus::town().member(c,j)) {
        if(!f->down) return;
        if(minds::gone(f->event.subject)) {
            if(f->m[j].role==focus::Kin || f->m[j].role==focus::Helper)
                grieve(c,f->event.p.x*M,f->event.p.z*M);
            return;
        }
        if(f->m[j].role!=focus::Helper) return;
        if (!a) {
            feels(c,WoundSeen,1,f->event.p.x*M,f->event.p.z*M);
            a=find(c);
            if (!a) return;
        }
        const auto p = f->m[j].human.p, q = f->event.p;
        if (std::hypot(p.x-q.x,p.z-q.z) > 1.05f) return;
        // Look along the same line beyond the patient. Walkers ignore a turn towards anything within .7 m.
        a->x = (2*q.x-p.x)*M; a->z = (2*q.z-p.z)*M;
        m.look = minds::LookAt; m.at = origin + int(c);
    } else if (!a || a->why != WoundSeen) return;
    if (a->shown != Press) outcry::speak(c,a->beat < .5f ? outcry::Stay : outcry::Room);
    m.act = city::ActTend;
    show(*a,Press);
}
} }
