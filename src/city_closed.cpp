#include "city_closed.h"
#include "city_deep_plan.h"
#include "city_deep_seats.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace trmod { namespace city { namespace closed {
const char* const names[]={"","kd_high","kc_walk","kc_halt","kc_shed","kc_storm","kc_coats","kc_clerk","kc_wait",
    "kc_throat","kc_bath","kc_shaft","kc_river","kc_shelter","kc_home","","","kc_cable","kc_pits","kc_drain","kc_hypo","kc_lock"};
Room room(const char* name) {
    for (int i=High;i<=Lock;++i) if (*names[i] && !strncmp(name,names[i],16)) return Room(i);
    return Away;
}
bool Progress::operator==(const Progress& b) const {
    return flags==b.flags && finds==b.finds && holes==b.holes && pass==b.pass && level==b.level && date==b.date;
}
Record::Record(Progress state):p(state) {
    check=magic;
    for (unsigned n:{version,p.flags,p.finds,p.holes,p.pass,p.level,p.date}) check=(check^n)*16777619u;
}
bool Record::valid() const {
    return magic==Record{}.magic && version==1 && p.pass>=1 && p.pass<=3 && p.level<=2 && p.date<365 && check==Record(p).check;
}
static_assert(sizeof(Record)==36,"closed line kept record");
namespace {
constexpr float pi=3.14159265f;
float span(Point a,Point b) { return hypotf(a.x-b.x,a.z-b.z); }
float mix(float a,float b,float f) { return a+(b-a)*deep::clamp(f); }
float face(Point a,Point b) { return atan2f(b.x-a.x,b.z-a.z); }
float door(int n) { return deep::car(n/2)+(n%2?1:-1)*deep::kDoor; }
bool same(const char* a,const char* b) { return !strcmp(a,b); }
void walk(Actor& a,Point p,Point q,float f) {
    a.pose=Step;
    a.p={mix(p.x,q.x,f),mix(p.y,q.y,f),mix(p.z,q.z,f)};
    a.yaw=face(p,q);
}
constexpr struct Find { Room where; const char *use,*text,*sound; } finds[]={
    {Walk,"kc_roster","kc_duty","kc_page"}, {Halt,"kc_book","kc_note","kc_page"},
    {Halt,"kc_phone","kc_wire","kc_lineout"}, {Coats,"kc_tags","kc_stubs","kc_page"},
    {Storm,"kc_radio","kc_set","kc_static"}, {Storm,"kc_tally","kc_chalk","kc_drop"},
    {Shelter,"kc_record","kc_disc","kc_needle"}, {Shaft,"kc_names","kc_cut","kc_wind"}
};
constexpr struct Trouble { Room where; unsigned done; const char *first,*second; } troubles[]={
    {High,Key,"kc_hint_key","kc_help_key"}, {Halt,Gate,"kc_hint_gate","kc_help_gate"},
    {Shed,Table,"kc_hint_table","kc_help_table"}, {Shed,Crane|Trolley,"kc_hint_crane","kc_help_crane"},
    {Storm,Filled,"kc_hint_water","kc_help_water"}, {Clerk,Loan,"kc_hint_desk","kc_help_desk"},
    {Wait,Green,"kc_hint_edge","kc_help_edge"}, {Throat,Green,"kc_hint_light","kc_help_light"},
    {Bath,Wheel,"kc_hint_wheel","kc_help_wheel"},
    {Shaft,Fan,"kc_hint_fan","kc_help_fan"}, {River,Pump|valves,"kc_hint_taps","kc_help_taps"}
};
}
int minutes_to_six(float hour) {
    int n=360-int(hour*60);
    return n<=0?n+1440:n;
}
void Output::cue(const char* name, Point at, float gain) {
    if (sounds<4) cues[sounds++]={name,at,gain};
}
bool Story::lit() const {
    return in.quiet || saved.has(Left) || !(dark || breath || (in.here==Coats && saved.pass==2));
}
float Story::fade() const {
    return failing?deep::ease(failing/36.f):deep::ease(fadeIn/24.f);
}
bool Story::borrowed() const {
    if (staged) return saved.has(Loan) && !parked && in.here>=Walk && !saved.has(Left);
    return saved.has(Loan) && !saved.has(Left) && (in.here==Clerk || in.here==Wait || in.here==Throat);
}
bool Story::can(Room from, Room to) const {
    if (from==High) return in.hour>=6 && in.hour<22 && saved.has(Key);
    if (staged) {
        if (saved.has(Left)) return true;
        if (from==Halt && to==Home) return saved.has(Car);
        if (from==Halt && to==Shed) return (gates&1)!=0;
        if (from==Shed && to==Storm) return (gates&2)!=0;
        if (from==Storm && to==Coats) return (gates&4)!=0;
        if (from==Coats && to==Clerk) return saved.pass==3;
        if (from==Clerk && to==Wait) return saved.has(Loan);
        if (from==Wait) {
            if (failing || breath || saved.has(Green)) return false;
            if (to==Shaft) return (gates&8)!=0;
            if (to==Shelter) return (gates&16)!=0;
            if (to!=Clerk) return saved.has(Loan);
        }
        if (from==Shaft && to==Wait) return (gates&8)!=0;
        if (from==Shelter && to==Wait) return (gates&16)!=0;
        return true;
    }
    if (from==Halt && to!=Walk) return to==Home?saved.has(Car):saved.has(Gate);
    if (from==Shed && to!=Halt) return saved.has(Table|Crane|Trolley);
    if (from==Storm && to==Coats) return saved.has(Filled);
    if (from==Coats && to==Clerk) return saved.pass==3 || saved.has(Left);
    if (from==Clerk && to==Wait) return saved.has(Loan) || saved.has(Left);
    if (from==Wait) {
        if (failing || breath || (saved.has(Green) && !saved.has(Left))) return false;
        if (to==Bath || to==River) return saved.has(Left);
    }
    if (from==Bath && to!=Wait) return saved.has(Wheel);
    if (from==River && to==Shelter) return saved.has(Pump|valves);
    if (from==Shaft && to==Park) return saved.has(Fan);
    return true;
}
bool Story::crossing(Room from,Room to,bool forward) {
    if (from==Coats && to==Coats) {
        if (!forward) return saved.pass==3;
        if (saved.pass<3) ++saved.pass;
        return true;
    }
    if (can(from,to)) return true;
    if (staged) return false;
    if (from==Clerk) out.text=saved.has(Ticket)?"kc_waiting":"kc_grille";
    if (from==Shed) out.text=saved.has(Table)?"kc_chain_stop":"kc_spurs";
    if (from==Storm) out.text="kc_tide";
    if (from==River) out.text="kc_pressure";
    return false;
}
void Story::place() {
    // The measured wall marks run straight across both open passages.
    // Leave her an arm's length to either side, even in complete darkness.
    for (float doorX:{-22.f,26.f}) {
        int j=0;
        while (j<count && wall[j].p.x<doorX) ++j;
        for (int i=j-1;i>=0;--i)
            wall[i].p.x=(std::min)(wall[i].p.x,doorX-.91f-.74f*(j-1-i));
        for (int i=j;i<count;++i)
            wall[i].p.x=(std::max)(wall[i].p.x,doorX+.91f+.74f*(i-j));
    }
    const int visits=staged ? int((gates&8)!=0)+int((gates&16)!=0) : 0;
    for (int i=0;i<count;++i) {
        const float lag=float((i*17)%11)*.013f;
        const float turn=visits ? (visits==1?.46f:.92f)-lag : 0.f;
        folk[i]={wall[i].p,mix(wall[i].yaw,openFloor[i].yaw,turn)};
    }
    until=(18+7*visits)*hz;
    dark=outages=0;
    longLight=false;
}
void Story::wait() {
    const unsigned back=staged ? (gates&24u) : 0u;
    if (in.quiet || back==24u) { dark=0; until=18*hz; return; }
    if (outages && !longLight && in.her.x>17 && !dark) { longLight=true; until=30*hz; }
    if (!dark && --until<=0) {
        ++outages;
        dark=back ? 21 : 42;
        until=(longLight?30:outages==1?17:outages==2?16:15)*hz-dark;
        out.cue("kc_contact",{in.her.x+5,3,-13},.39f);
    } else if (dark && !--dark) out.cue("kc_return",{in.her.x-4,3,-13},.23f);
    if (!dark) return;
    const auto held=[&](Point p) {
        if (!in.raised) return false;
        p.y+=1.15f;
        return span(p,in.her)<=5 || (in.covers && in.covers(p));
    };
    for (int i=0;i<count;++i) {
        Actor& a=folk[i];
        if (held(a.p)) continue;
        // Nobody changes files. A clear walk remains just inside the edge.
        if ((i*17+outages*7)%11<6 && dark<39 && dark>3) {
            Point q=a.p;
            q.z=(std::max)((std::max)(-13.83f,openFloor[i].p.z),a.p.z-.034f);
            if (!held(q)) {
                a.walked+=span(a.p,q);
                a.p=q;
                a.yaw=mix(a.yaw,openFloor[i].yaw,.138f);
            }
        }
        if (span(a.p,in.her)<.81f && fabsf(in.her.y-a.p.y)<1.65f) {
            failing=1;
            out={};
            out.cue("kc_breath",in.her,.72f);
            return;
        }
    }
}
// Four pairs per doorway. Each pair has two parallel lanes through the sill,
// then splits along the aisle. Fill from the ends of each bench inwards.
void Story::last() {
    const float t=++train/float(hz);
    phase=t<7?Arriving:t<89?Boarding:t<105?Guard:t<117?Leaving:Gift;
    const float approachTime=(std::max)(0.f,7-t), away=(std::max)(0.f,t-105);
    offset=-1.88f*approachTime*approachTime+.69f*away*away;
    doors=deep::ease(t-7)*deep::ease(105-t);
    if (train==7*hz) out.cue("kc_doors",{door(6),1,-16},.49f);
    if (train==104*hz) out.cue("kc_doors",{door(guardDoor),1,-16},.4f);
    if (train==105*hz) out.cue("kc_depart",in.her,.58f);
    seated=0;
    for (int i=0;i<count;++i) {
        Actor& a=folk[i];
        if (t<7) continue;
        const int d=i/8, lane=i%2, row=i%8/2;
        const float k=t-9-(i/2)*2.38f;
        if (k<0) {
            a.yaw=mix(a.yaw,pi,.079f);
            a.pose=i==44 && k>-2?Tip:Still;
            continue;
        }
        const int pick=d%2?(lane?17-row:9+row):(lane?8-row:row);
        const auto& seat=deep::kCarSeats[pick];
        const float x=door(d)+(lane?.336f:-.336f);
        const Point start={wall[i].p.x,0,-14.48f}, line={x,0,-15.37f}, inside={x,.06f,-17.4f};
        const Point aisle={deep::car(d/2)+seat.x,.06f,-17.4f};
        const Point end={aisle.x+offset,.06f,-17.4f+seat.z};
        const Point was=a.p;
        if (k<2.35f) {
            // Remaining distance, so the first leg may start anywhere in its file.
            walk(a,was,start,1/(1+(2.35f-k)*hz));
        } else if (k<4.38f) walk(a,start,line,(k-2.35f)/2.03f);
        else if (k<5.91f) walk(a,line,inside,(k-4.38f)/1.53f);
        else if (k<7.64f) walk(a,inside,aisle,(k-5.91f)/1.73f);
        else if (k<8.38f) walk(a,aisle,end,(k-7.64f)/.74f);
        else {
            a.p=end; a.yaw=seat.yaw;
            a.pose=k<9.45f?Sit:Seated;
            ++seated;
        }
        if (a.pose==Step) a.walked+=span(was,a.p);
        if (k<1.f/hz && !lane) out.cue("kc_pair",a.p,.23f);
    }
    if (t<89) return;
    if (train==89*hz) {
        lamp={std::clamp(in.her.x,-30.f,30.f),0,std::clamp(in.her.z-.42f,-15.18f,-11.75f)};
        for (int i=0;i<8;++i) if (fabsf(door(i)-lamp.x)<fabsf(door(guardDoor)-lamp.x)) guardDoor=i;
        approach={lamp.x,0,lamp.z-.46f};
    }
    const Point was=guard.p, gate={door(guardDoor),0,-15.55f}, inside={gate.x+offset,.06f,-17.39f};
    if (t<93) walk(guard,{approach.x+(approach.x>0?-5:5),0,-14.5f},approach,(t-89)/4);
    else if (t<98) {
        guard.p=approach; guard.yaw=face(approach,in.her);
        guard.pose=t<94?Still:t<96?Bow:Watch;
        if (train==95*hz) { out.cue("kc_brass",lamp,.51f); if (staged) out.reward=true; }
    } else if (t<102) walk(guard,approach,gate,(t-98)/4);
    else if (t<104) walk(guard,gate,inside,(t-102)*.5f);
    else { guard.p=inside; guard.pose=Still; guard.yaw=0; }
    if (guard.pose==Step && train>89*hz) guard.walked+=span(was,guard.p);
}
void Story::hints() {
    int n=-1;
    for (int i=0;i<int(sizeof troubles/sizeof *troubles);++i)
        if (in.here==troubles[i].where && !saved.has(troubles[i].done)) { n=i; break; }
    if (in.here==High && (in.her.x<26 || in.hour<6 || in.hour>=22)) n=-1;
    if (hint!=n) { hint=n; stuck=0; }
    if (hint<0) return;
    if (++stuck==90*hz) out.text=troubles[n].first;
    if (stuck==180*hz) out.text=troubles[n].second;
}
void Story::step(const Input& next) {
    out={};
    ++ticks;
    if (fadeIn) --fadeIn;
    const Point was=in.her;
    if (in.here!=next.here) {
        local=atDesk=0; steps=0;
        dark=0;
        if (next.here==Wait && (!saved.has(Green) || (!train && !outages))) place();
    }
    in=next;
    ++local;
    if (failing) {
        if (++failing>=36) {
            failing=0; fadeIn=24; dark=0;
            saved.pass=1;
            if (saved.holes<0xffffffffu) ++saved.holes;
            out.cut=Coats;
        }
        return;
    }
    if (saved.has(Left)) phase=Empty;
    if (!staged) hints();
    if (in.here==Clerk && (atDesk || span(in.her,{0,0,-13.21f})<1.58f)) ++atDesk;
    if (in.here==Halt && !saved.has(Rang) && fabsf(in.her.x-11)<12) {
        saved.flags|=Rang; out.cue("kc_ring",{10.98f,1.44f,-12.99f},.64f);
    }
    if (in.here==Wait && !saved.has(Left)) {
        if (!saved.has(Green)) wait();
        else if (breath) {
            if (!--breath) {
                saved.flags|=Left; phase=Empty; out.reward=!staged;
            }
        } else if (staged && phase==Gift) use("kc_pick",lamp);
        else if (phase!=Gift && (staged || train || in.her.z<-11.15f)) last();
    }
    if (in.here==Throat && !saved.has(Left) && !in.quiet) {
        if (local%360==1) out.cue("kc_air",{in.her.x+4,2,-14},.42f);
        if (local>1 && span(was,in.her)<.5f) steps+=span(was,in.her);
        if (steps>.82f) { steps-=.82f; out.cue("kc_echo",{in.her.x-3,0,-14},.25f); }
    }
}
const char* Story::prompt(const char* name) const {
    if (same(name,"kd_door")) return !saved.has(Roster)?"do_kc_slip":!saved.has(Key)?"do_kc_key":"do_kc_unlock";
    if (same(name,"kc_sluice")) return saved.level==2?"do_kc_low":saved.level?"do_kc_high":"do_kc_sluice";
    if (same(name,"kc_signal") && !in.raised && !saved.has(Green)) return "do_kc_raise";
    return nullptr;
}
void Story::use(const char* name,Point at) {
    if (failing || breath) return;
    for (int i=0;i<8;++i) if (in.here==finds[i].where && same(name,finds[i].use)) {
        saved.finds|=1u<<i; out.text=finds[i].text; out.cue(finds[i].sound,at,.48f); return;
    }
    const auto set=[&](unsigned bits,const char* sound) {
        if (!saved.has(bits)) { saved.flags|=bits; out.cue(sound,at,.58f); }
        else out.text="kc_setfast";
    };
    switch (in.here) {
    case High:
        if (!same(name,"kd_door")) break;
        if (in.hour<6 || in.hour>=22) out.text="kc_hours";
        else if (!saved.has(Roster)) { set(Roster,"kc_page"); out.text="kc_slip"; }
        else if (!saved.has(Key)) { set(Key,"kc_keys"); out.text="kc_brass_key"; }
        else { out.cut=Walk; out.cue("kc_lock",at,.57f); }
        break;
    case Walk:
        if (same(name,"kc_back")) {
            if (in.hour>=22 || in.hour<6) out.minutes=minutes_to_six(in.hour);
            out.cut=High;
        }
        break;
    case Halt:
        if (same(name,"kc_lever")) set(Gate,"kc_points");
        if (same(name,"kc_gate")) out.text=saved.has(Gate)?"kc_open":"kc_wire_up";
        if (same(name,"kc_returncar") && saved.has(Car)) { out.cut=Home; out.minutes=7; }
        break;
    case Shed:
        if (same(name,"kc_table")) set(Table,"kc_iron");
        if (same(name,"kc_crane")) set(Crane,"kc_travel");
        if (same(name,"kc_trolley")) set(Trolley,"kc_travel");
        if (same(name,"kc_chain")) { out.cue("kc_chain",at,.44f); out.text="kc_chain_stop"; }
        break;
    case Storm:
        if (same(name,"kc_sluice")) {
            saved.level=(saved.level+1)%3;
            if (saved.level==2) saved.flags|=Filled;
            out.cue("kc_sluice",at,.53f);
        }
        break;
    case Clerk:
        if (saved.has(Left)) break;
        if (same(name,"kc_ticket")) {
            if (!saved.has(Ticket)) saved.date=unsigned(in.today)%365;
            saved.flags|=Ticket; out.text="kc_single"; out.cue("kc_punch",at,.49f);
        }
        if (same(name,"kc_lamp")) {
            if (saved.has(Ticket)) set(Loan,"kc_brass"); else out.text="kc_grille";
        }
        break;
    case Throat:
        if (same(name,"kc_signal") && (!staged || (signalReady && gates==31)) && saved.has(Loan) && in.raised && !saved.has(Green)) set(Green,"kc_green");
        break;
    case Wait:
        if (same(name,"kc_pick") && phase==Gift) {
            phase=Breath; breath=42; out.cue("kc_breath",lamp,.32f);
        }
        break;
    case Bath:
        if (same(name,"kc_wheel")) set(Wheel,"kc_drain");
        if (same(name,"kc_park") && can(Bath,Park)) out.cut=Park;
        break;
    case River:
        if (same(name,"kc_pump")) set(Pump,"kc_pump");
        for (int i=0;i<3;++i) if (!strncmp(name,"kc_valve_",9) && name[9]=='0'+i) set(ValveA<<i,"kc_valve");
        if (saved.has(Pump|valves)) out.text="kc_open";
        break;
    case Shelter: if (same(name,"kc_sleep")) { out.minutes=minutes_to_six(in.hour); fadeIn=24; } break;
    case Shaft:
        if (same(name,"kc_fan")) set(Fan,"kc_brake");
        if (same(name,"kc_park") && can(Shaft,Park)) out.cut=Park;
        if (same(name,"kc_nest")) out.text="kc_straw";
        if (same(name,"kc_paint")) out.text="kc_colour";
        break;
    case Home:
        if (same(name,"kc_drive") || same(name,"kc_museum")) {
            saved.flags|=Car;
            out.cut=same(name,"kc_drive")?Halt:Museum;
            if (out.cut==Halt) out.minutes=7;
        }
        break;
    default: break;
    }
}
} } }
