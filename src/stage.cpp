#include "stage_run.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace trmod::city::stage {
Run& current() { static Run state; return state; }
bool have(Thing key) { return current().has(key); }
bool flag(const char* name) { return name && current().is(name); }
int section() { return current().section(); }
void hurt(int points,const char*,float,float,float) { current().damage(points); }
void shot(int hits) { current().counts(hits); }
bool open() { return current().running(); }

namespace {
float distance2(Spot p,Spot q) {
    const float x=p.x-q.x, y=p.y-q.y, z=p.z-q.z;
    return x*x+y*y+z*z;
}
uint32_t sum(Progress h,const void* data) {
    h.check=0;
    return uint32_t(stamp({static_cast<const char*>(data),sizeof(Slot)*h.count},
                          stamp({reinterpret_cast<const char*>(&h),sizeof h})));
}
}
bool Run::start(View text,std::string& why) {
    ready=false;
    if (!book.compile(text,why)) return false;
    flags=int(book.rows.size());
    rooms=flags+int(book.flags.size());
    rules=rooms+int(book.rooms.size());
    slots.assign(rules+book.rules.size(),Slot{});
    for (int i=0;i<flags;++i) {
        const auto& a=book.rows[i];
        slots[i].tag=stamp(a.name,stamp(book.rooms[a.room].name,stamp(a.isWork()?"w":a.kind==Kind::Mark && a.name.compare(0,3,"sp_")==0?"s":"u")));
    }
    for (int i=flags;i<rooms;++i) slots[i].tag=stamp(book.flags[i-flags],stamp("flag"));
    for (int i=rooms;i<rules;++i) {
        slots[i].tag=stamp(book.rooms[i-rooms].name,stamp("place"));
        slots[i].target=1;
    }
    for (int i=0;i<int(book.rules.size());++i) slots[rules+i].tag=book.rules[i].tag;
    ready=true;
    return true;
}
void Run::save(Progress& h) const {
    h=p; h.count=uint32_t(slots.size());
    h.check=sum(h,slots.data());
}
bool Run::valid(const void* bytes,size_t n) const {
    Progress h;
    if (n<sizeof h) return false;
    std::memcpy(&h,bytes,sizeof h);
    if (h.magic!=p.magic || h.version!=1 || n!=sizeof h+h.count*sizeof(Slot) ||
        h.charges>6 || h.taught>1 || h.guns>3 || h.room[16] || (h.found>>kThings) || (h.held&~h.found) || h.gates>31 ||
        (h.stats.secrets>>15) || ((h.found&tokens)>>Token1 & h.gates)!=h.gates) return false;
    const auto* data=static_cast<const char*>(bytes)+sizeof h;
    return h.check==sum(h,data);
}
bool Run::load(const void* bytes,size_t n) {
    if (!valid(bytes,n)) return false;
    std::memcpy(&p,bytes,sizeof p);
    const auto* data=static_cast<const char*>(bytes)+sizeof p;
    for (unsigned i=0;i<p.count;++i) {
        Slot old;
        std::memcpy(&old,data+i*sizeof old,sizeof old);
        if (i<slots.size() && slots[i].tag==old.tag) slots[i]=old;
        else for (auto& slot:slots) if (slot.tag==old.tag) { slot=old; break; }
    }
    here=-1; dark=table=0; dirty=false;
    restore();
    return true;
}
void Run::set(int i,bool on) {
    if (i>=0 && i<rooms-flags && flag(i)!=on) {
        slots[flags+i].value=on; dirty=true;
    }
}
bool Run::has(int k) const {
    return unsigned(k)<kThings && (p.held&bit(k)) && (k!=Lamp || !flag(Parked));
}
int Run::section() const {
    if (!ready) return 0;
    if (flag(Done)) return 8;
    if (here<0) return 0;
    if (p.gates==31 && book.rooms[here].name=="kc_wait") return 7;
    return book.rooms[here].section;
}
bool Run::passes(const Rule& r) const {
    if ((p.held&r.needs)!=r.needs || ((r.needs&bit(Lamp)) && !has(Lamp))) return false;
    for (const auto& c:r.tests) {
        bool ok=false;
        switch (c.test) {
        case Flag: ok=flag(c.id); break;
        case Have: ok=has(c.id); break;
        case Did: ok=slots[c.id].value!=0; break;
        case Lit: ok=lit; break;
        default: {
            const auto& a=book.rows[c.id];
            const float h=hooks.water?hooks.water(a):a.low+(a.high-a.low)*slots[c.id].target;
            ok=c.test==Below?h<c.height:c.test==Above?h>c.height:c.test==AtMost?h<=c.height:
               c.test==AtLeast?h>=c.height:c.test==Equal?std::abs(h-c.height)<.0001f:std::abs(h-c.height)>=.0001f;
            break;
        }
        }
        if (ok==c.negate) return false;
    }
    return true;
}
void Run::drive(int i,float target,int ticks) {
    auto& slot=slots[i];
    if (slot.target==target && !slot.left && !ticks) return;
    if (ticks && !slot.left) slot.back=slot.target;
    slot.left=ticks;
    slot.target=target;
    slot.value=1;
    if (hooks.drive) hooks.drive(book.rows[i],target,false);
    dirty=true;
}
void Run::fire(const Rule& r,Spot at) {
    if (r.spends) { p.held&=~r.needs; dirty=true; }
    for (const auto& a:r.actions) {
        switch (a.verb) {
        case Work: drive(a.id,a.value,a.ticks); break;
        case Toggle: drive(a.id,slots[a.id].target>.5f?0.f:1.f,0); break;
        case Lamps:
            if (slots[rooms+a.id].target!=a.value) { slots[rooms+a.id].target=a.value; dirty=true; }
            break;
        case Set: case Clear: set(a.id,a.verb==Set); break;
        case Gate: drive(a.id,1,0); gate(int(a.value),at); break;
        default:
            if (hooks.effect && !(flag(Done) && a.verb==Beast))
                hooks.effect(a,(a.verb==Beast || (a.verb==Sound && a.id>=0))?book.rows[a.id].p:at);
        }
    }
}
void Run::events(Trigger on,int id) {
    if (here<0) return;
    for (int j:book.rooms[here].rules) {
        const auto& r=book.rules[j];
        if (r.on==on && (on!=Take || id==r.id) && (!r.first || !slots[rooms+here].value) && passes(r)) fire(r,her);
        if (on==Leave && r.on==Near) slots[rules+j].value=0;
    }
}
void Run::mark(int room,Spot at) {
    if (room<0) return;
    const auto& place=book.rooms[room];
    Spot best=her;
    float d=1.e9f;
    for (int i:place.rows) {
        auto& a=book.rows[i];
        if (a.kind!=Kind::Mark || a.name.compare(0,3,"cp_")) continue;
        const float next=distance2(a.p,at);
        if (next<d) { best=a.p; d=next; }
    }
    if (d==1.e9f && p.room[0]) return; // keep the last dry spot in an unmarked dive
    std::memset(p.room,0,sizeof p.room);
    place.name.copy(p.room,16);
    p.checkpoint=best;
    dirty=true;
}
bool Run::give(int k,Spot at) {
    if (unsigned(k)>=kThings || (p.found&bit(k))) return false;
    p.found|=bit(k);
    p.held|=bit(k);
    if (k==Lamp) set(Loan,true);
    if (k==Ticket) set(HasTicket,true);
    mark(here,at);
    events(Take,k);
    dirty=true;
    return true;
}
void Run::gate(int n,Spot at) {
    const int k=Token1+n-1;
    if (n<1 || n>5 || !has(k) || (p.gates&bit(n-1))) return;
    p.gates|=bit(n-1);
    set(n-1,true);
    p.held&=~bit(k);
    if (p.gates==31) { p.held|=tokens; set(Five,true); }
    mark(here,at);
    if (hooks.bell) hooks.bell(false,at);
}
void Run::open(int n) {
    const int k=Token1+n-1;
    if (n<1 || n>5 || (p.gates&bit(n-1))) return;
    p.found|=bit(k);
    p.held|=bit(k);
    for (const auto& r:book.rules)
        for (const auto& a:r.actions) if (a.verb==Gate && int(a.value)==n) { fire(r,her); return; }
}
void Run::again() {
    if (!ready) return;
    p=Progress{};
    for (int i=0;i<int(slots.size());++i) {
        Slot fresh;
        fresh.tag=slots[i].tag;
        if (i>=rooms && i<rules) fresh.target=1;
        slots[i]=fresh;
    }
    here=-1; dark=table=0; dirty=true;
    restore();
}
bool Run::spendSignal() {
    if (!running() || dark || safeRoom() || !p.charges) return false;
    --p.charges;
    dirty=true;
    return true;
}
bool Run::visible(int i) const {
    const auto& a=book.rows[i];
    if (a.key>=0) return !(p.found&bit(a.key));
    if (a.secret>=0) return !(p.stats.secrets&bit(a.secret));
    if (a.supply==Signals) {
        const auto when=slots[i].value;
        return !when || p.stats.ticks-(when-1)>=90*30;
    }
    if (a.supply==Pistols && hooks.armed && hooks.armed()) return false;
    if (a.supply>=0) return !slots[i].value;
    if (a.machine) return !(p.gates&bit(a.machine-1));
    return true;
}
const Rule* Run::choice(int i) const {
    if (here<0) return nullptr;
    for (int j:book.rooms[here].rules) {
        auto& r=book.rules[j];
        if (r.on==Use && r.id==i && passes(r)) return &r;
    }
    return nullptr;
}
bool Run::use(int i) {
    if (dark || here<0 || unsigned(i)>=book.rows.size() || !visible(i)) return false;
    auto& a=book.rows[i];
    if (a.room!=here || a.kind!=Kind::Use) return false;
    const auto* rule=choice(i);
    if (!rule) {
        if (a.key<0 && a.supply<0 && a.secret<0) return false;
        for (int j:book.rooms[here].rules) if (book.rules[j].on==Use && book.rules[j].id==i) return false;
    }
    if (a.supply==Signals) {
        if (p.charges>=6 || !running()) return false;
        p.charges=6;
        slots[i].value=p.stats.ticks+1;
        dirty=true;
        return true;
    }
    if (a.supply>=0 && (!hooks.belt || !hooks.belt(a.supply))) return false;
    slots[i].value=1;
    if (a.key>=0) give(a.key,a.p);
    if (a.secret>=0) {
        p.stats.secrets|=bit(a.secret);
        if (hooks.bell) hooks.bell(true,a.p);
    }
    if (rule) fire(*rule,a.p);
    dirty=true;
    return true;
}
void Run::restore(int area) {
    if (!hooks.drive) return;
    for (int i=0;i<flags;++i) {
        const auto& a=book.rows[i];
        if (!a.isWork() || (area && book.rooms[a.room].section!=area)) continue;
        auto& slot=slots[i];
        if (area && slot.left) { slot.left=0; slot.target=slot.back; }
        hooks.drive(a,slot.target,true);
    }
}
void Run::step(int room,Spot feet,bool raised) {
    if (!ready) return;
    if (table) --table;
    if (dark) return;
    if (room!=here) {
        if (here>=0) dirty=true;
        events(Leave);
        here=room;
        her=feet; lit=raised;
        if (here<0) return;
        if (checkpoint()<0) mark(here,feet);
        events(Enter);
        if (!slots[rooms+here].value) { slots[rooms+here].value=1; dirty=true; }
    }
    if (here<0) return;
    her=feet; lit=raised;
    if (!flag(Done) && ++p.stats.ticks%900==0) dirty=true;
    const auto& place=book.rooms[here];
    for (int i:place.rows) {
        auto& slot=slots[i];
        if (slot.left && !--slot.left) drive(i,slot.back,0);
    }
    for (int j:place.rules) {
        const auto& r=book.rules[j];
        if (r.on<Near) continue;
        auto& s=slots[rules+j];
        if (r.on==Every) {
            if (++s.left<r.interval) continue;
            s.left=0;
        }
        const bool yes=(r.on!=Near || distance2(her,book.rows[r.id].p)<=r.radius*r.radius) && passes(r);
        if (yes && (r.on==Every || r.on==Always || !s.value)) fire(r,her);
        if (r.on==Near || r.on==When) {
            if (r.on==When && bool(s.value)!=yes) dirty=true;
            s.value=yes;
        }
    }
}
void Run::damage(int amount) {
    if (!ready || here<0 || !health || dark || amount<0) return;
    if (amount<*health) { *health=int16_t(*health-amount); return; }
    *health=1;
    dark=45;
    dirty=true;
}
bool Run::recover() {
    if (!dark || --dark) return false;
    if (health) *health=(std::max)(*health,int16_t(500));
    for (int i=0;i<flags;++i) if (book.rows[i].supply==Signals) slots[i].value=0;
    const int area=book.rooms[here].section;
    restore(area);
    const int cp=checkpoint();
    if (cp>=0 && book.rooms[cp].section!=area) restore(book.rooms[cp].section);
    dirty=true;
    return true;
}
void Run::counts(int hits) {
    if (!running() || dark) return;
    ++p.stats.shots;
    if (hits>0) p.stats.hits+=unsigned(hits);
}
void Run::signal() {
    if (p.gates!=31 || (p.held&tokens)!=tokens) return;
    p.held&=~tokens;
    set(Green,true);
}
void Run::finish() {
    if (flag(Done)) return;
    set(Done,true); set(Parked,false);
    table=30*14;
}
}
