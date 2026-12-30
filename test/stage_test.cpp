// No engine, inventory or player files. One complete section and both orders
// through the hub, with work, effects and belt replaced by measuring hooks.
#include "../src/stage_run.h"
#include "../src/city_closed.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <new>

namespace st=trmod::city::stage;
namespace kc=trmod::city::closed;
#define CHECK(x) do { if (!(x)) { std::printf("line %d: %s\n",__LINE__,#x); std::exit(1); } } while(0)
static size_t allocations=0;
void* operator new(size_t n) {
    ++allocations;
    if (auto* p=std::malloc(n?n:1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p,size_t) noexcept { std::free(p); }
namespace {
int belts=0, chimes=0, bells=0, wakes=0, restores=0, sounds=0;
bool accept=false;
float door=0;
constexpr char rules[]=R"(
# two rooms, independent of their numeric order
enter kc_halt first : beast coat 1 2 ; sound kc_bang at bt_coat_1
near bt_coat_2 2.5 if !power : set watched ; sound rustle
use sw_box needs fuse spends : set power ; lamps kc_halt 0
use sw_point if power : toggle work points
when did sw_point & power : work door 1 for 2
use sw_lift if !lit : level pool 3 ; set raised
when level kc_halt pool >= 2.9 & raised : set high
room kc_halt always when lit & have kioskkey : clear high
room kc_halt every 1 if watched : sound tick
use sw_latch needs kioskkey & seal1 spends : shut door ; crumble lip ; say stop
take token1 : calm coat ; set taken
use sg_1 needs token1 : work kg_1 1 ; gate 1
leave kc_halt : set gone
room kc_shed every .01 : sound empty
)";
void init(st::Run& r,bool reverse=false) {
    r=st::Run{};
    auto& b=r.book;
    b.rooms.emplace_back(reverse?"kc_shed":"kc_halt");
    b.rooms.emplace_back(reverse?"kc_halt":"kc_shed");
    const int h=reverse?1:0;
    for (auto a:{"st_fuse","sw_box","sw_point","st_kioskkey","sw_latch","sw_lift","sp_shells2","ss_01","ss_02","ss_03","st_token1","sg_1"})
        b.rows.push_back({a,h,st::Kind::Use});
    b.rows[3].p.x=11;
    b.rows[11].p.x=22;
    b.rows[10].p.x=10;
    for (auto a:{"points","door","kg_1","lip"}) b.rows.push_back({a,h,st::Kind::Work});
    b.rows.push_back({"pool",h,st::Kind::Water,{},-3,5});
    b.rows.push_back({"bt_coat_1",h,st::Kind::Mark,{2}});
    b.rows.push_back({"bt_coat_2",h,st::Kind::Mark,{1}});
    b.rows.push_back({"cp_1",h,st::Kind::Mark,{0}});
    b.rows.push_back({"cp_2",h,st::Kind::Mark,{10}});
    b.rows.push_back({"cp_3",h,st::Kind::Mark,{20}});
    r.hooks.belt=[](int n) { CHECK(n==2); if (accept) ++belts; return accept; };
    r.hooks.bell=[](bool secret,st::Spot) { if (secret) ++chimes; else ++bells; };
    r.hooks.drive=[](const st::Row& a,float f,bool restoring) {
        if (restoring) ++restores;
        if (a.name=="door") door=f;
    };
    r.hooks.effect=[](const st::Action& a,st::Spot pos) {
        if (a.verb==st::Beast) { ++wakes; CHECK(pos.x>0); }
        if (a.verb==st::Sound) { CHECK(a.name!="empty" || st::current().here==1); ++sounds; }
    };
    std::string why;
    if (!r.start(rules,why)) { std::puts(why.c_str()); std::exit(1); }
}
void badInput() {
    st::Run r;
    init(r);
    for (auto s:{"use sw_missing : set yes","near nowhere 1 : set yes","use sw_box : work missing 1",
        "enter kc_halt : beast coat 3","use sg_1 needs token1 spends : gate 1","use sw_box needs lamp spends : set x",
        "use st_fuse : sound bells at missing","take valvekey : set valve","when madeup : work door 1",
        "use sw_box : level door 1","use sw_box : level pool 100","use sw_box : work door 1 for -5",
        "use sw_box : work door .1 rubbish","enter kc_ghost : set yes","use sw_box : gate 1","use sw_box :",
        "use sw_box : set x ; bad","every 2 : sound free","when have nowhere : work door 0"}) {
        auto b=r.book;
        std::string why;
        CHECK(!b.compile(s,why) && !why.empty());
    }
}
std::vector<unsigned char> save(const st::Run& r) {
    st::Progress h;
    r.save(h);
    std::vector<unsigned char> result(sizeof h+sizeof(st::Slot)*h.count);
    std::memcpy(result.data(),&h,sizeof h);
    std::memcpy(result.data()+sizeof h,r.slots.data(),sizeof(st::Slot)*h.count);
    return result;
}
void section() {
    auto& r=st::current();
    init(r);
    int16_t hp=900;
    r.health=&hp;
    const auto use=[&](const char* name){ return r.use(r.book.find(name,st::Kind::Use)); };
    r.step(0,{},false);
    CHECK(st::open() && st::section()==1 && st::flag("watched") && wakes==2 && sounds==2);
    CHECK(!use("sw_box") && !use("sg_1") && !use("sw_point"));
    CHECK(use("st_fuse") && st::have(st::Fuse) && !use("st_fuse"));
    CHECK(use("sw_box") && !r.lamps() && !st::have(st::Fuse) && !use("st_fuse") && !use("sw_box"));
    CHECK(use("st_kioskkey") && !use("sw_latch") && r.has(st::KioskKey));
    CHECK(r.p.checkpoint.x==10 && use("sw_lift"));
    r.step(0,{},false);
    CHECK(r.is("high") && r.slots[16].target==.75f);
    r.step(0,{},true);
    CHECK(!r.is("high"));
    CHECK(!use("sp_shells2"));
    accept=true;
    CHECK(use("sp_shells2") && belts==1 && !use("sp_shells2"));
    for (auto s:{"ss_01","ss_02","ss_03"}) CHECK(use(s) && !use(s));
    CHECK(chimes==3 && r.p.stats.secrets==7);
    CHECK(use("sw_point"));
    r.step(0,{},false);
    CHECK(door==1);
    for (int i=0;i<59;++i) r.step(0,{},false);
    CHECK(door==1 && sounds==4);
    r.step(0,{},false);
    CHECK(door==0);
    CHECK(use("st_token1") && st::flag("taken") && use("sg_1") && !use("sg_1"));
    CHECK(!r.has(st::Token1) && r.p.gates==1 && r.is("gate1") && r.p.checkpoint.x==20 && bells==1);
    st::shot(0); st::shot(2);
    r.step(1,{},false);
    CHECK(st::flag("gone") && r.p.stats.hits==2 && r.p.stats.shots==2);
    st::hurt(100,"rat",0,0,0); CHECK(hp==800);
    st::hurt(800,"coat",0,0,0); CHECK(r.dark==45 && hp>0);
    for (int i=0;i<44;++i) CHECK(!r.recover());
    CHECK(r.recover() && hp==500 && r.checkpoint()==0 && restores==5);
    r.step(0,{},false);
    CHECK(wakes==2 && !use("st_token1") && !use("st_fuse") && !use("ss_01"));
    const auto data=save(r);
    init(r,true);
    CHECK(!r.load(data.data(),data.size()-1));
    auto broken=data;
    broken.back()^=1;
    CHECK(!r.load(broken.data(),broken.size()));
    CHECK(r.load(data.data(),data.size()));
    CHECK(r.checkpoint()==1 && r.p.checkpoint.x==20 && r.has(st::KioskKey) && r.is("taken"));
    r.step(1,{},false);
    CHECK(!use("sp_shells2") && !use("st_fuse") && !use("ss_02") && !use("sg_1") && !r.lamps());
    CHECK(r.give(st::Seal1,{}) && use("sw_latch") && !r.has(st::Seal1) && !r.has(st::KioskKey));
    CHECK(!r.give(st::Seal1,{}) && !use("st_kioskkey"));
    for (int n:{2,3,5,4}) {
        CHECK(r.give(st::Token1+n-1,{}));
        r.gate(n,{});
        r.gate(n,{});
    }
    CHECK(bells==5 && r.is("five") && (r.p.held&st::tokens)==st::tokens);
    CHECK(r.give(st::Lamp,{}));
    r.set(r.book.flag("lamp_parked"),true); CHECK(!r.has(st::Lamp));
    r.set(r.book.flag("lamp_parked"),false); CHECK(r.has(st::Lamp));
    const auto t=std::chrono::steady_clock::now();
    const auto before=allocations;
    for (int i=0;i<100000;++i) r.step(1,{},false);
    CHECK(before==allocations);
    const auto elapsed=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-t).count();
    std::printf("100000 occupied ticks, %.1f ns/tick, no allocations, record %zu bytes\n",elapsed/100000,data.size());
    r.signal();
    CHECK(r.is("green") && !(r.p.held&st::tokens) && (r.p.found&st::tokens)==st::tokens);
    CHECK(!r.give(st::Token5,{}));
    r.finish(); CHECK(!st::open() && st::section()==8 && r.table==420);
}
void signals() {
    st::Run r;
    auto& b=r.book;
    for (auto room:{"kc_walk","kc_coats","kc_clerk","kc_wait","kc_throat"}) b.rooms.emplace_back(room);
    b.rows.push_back({"sp_charge_1",0,st::Kind::Mark});
    b.rows.push_back({"sp_charge_1",0,st::Kind::Use});
    b.rows.push_back({"sp_pistols",0,st::Kind::Use});
    std::string why;
    CHECK(r.start("",why));
    r.step(0,{},false);
    CHECK(!r.spendSignal() && r.use(1) && r.p.charges==6);
    CHECK(!r.visible(1) && !r.use(1));
    r.hooks.armed=[]() { return true; };
    CHECK(!r.visible(2) && !r.use(2));
    r.hooks.armed=nullptr;
    r.hooks.belt=[](int n) { return n==st::Pistols; };
    CHECK(r.use(2) && !r.visible(2));
    r.p.guns=1;
    r.p.taught=1;
    CHECK(r.spendSignal() && r.spendSignal());
    const auto data=save(r);
    r.again();
    CHECK(r.load(data.data(),data.size()));
    CHECK(r.p.charges==4 && r.p.guns==1 && r.p.taught==1 && !r.visible(2));
    for (int i=0;i<2699;++i) r.step(0,{},false);
    CHECK(!r.visible(1));
    r.step(0,{},false);
    CHECK(r.visible(1) && r.use(1) && r.p.charges==6);
    for (int i=1;i<=3;++i) {
        r.step(i,{},false);
        CHECK(!r.spendSignal() && r.p.charges==6);
    }
    r.step(4,{},false);
    CHECK(r.spendSignal());
    r.step(0,{},false);
    int16_t hp=200;
    r.health=&hp;
    r.damage(201);
    CHECK(!r.spendSignal() && !r.visible(1));
    for (int i=0;i<44;++i) CHECK(!r.recover());
    CHECK(r.recover() && r.p.charges==5 && r.use(1) && r.p.charges==6);
    CHECK(!r.visible(2));
    for (int i=0;i<6;++i) CHECK(r.spendSignal());
    CHECK(!r.spendSignal() && !r.p.charges);
}
void story() {
    kc::Story s;
    s.staged=true;
    s.saved.flags=kc::Ticket|kc::Loan;
    s.step({kc::Wait,{0,0,-13}});
    CHECK(s.can(kc::Wait,kc::Bath) && s.can(kc::Wait,kc::River) && s.can(kc::Wait,kc::Throat));
    CHECK(!s.can(kc::Wait,kc::Shelter) && !s.can(kc::Halt,kc::Shed));
    s.step({kc::Hypo}); CHECK(s.borrowed());
    s.step({kc::Throat}); s.in.raised=true;
    s.gates=15; s.signalReady=true;
    s.use("kc_signal"); CHECK(!s.saved.has(kc::Green));
    s.gates=31; s.use("kc_signal"); CHECK(s.saved.has(kc::Green));
    int rewards=0;
    while (s.train<117*kc::hz) {
        s.step({kc::Wait,{0,0,-13}});
        if (s.out.reward) ++rewards;
    }
    CHECK(rewards==1 && s.seated==61 && s.phase==kc::Gift);
    s.step({kc::Wait}); CHECK(s.phase==kc::Breath);
    for (int i=0;i<42;++i) s.step({kc::Wait});
    CHECK(s.saved.has(kc::Left) && s.can(kc::Wait,kc::Shelter) && !s.borrowed());
    CHECK(kc::Record(s.saved).valid());
}
}
int main() {
    badInput(); section(); story(); signals();
    std::puts("stage_test passed");
}
