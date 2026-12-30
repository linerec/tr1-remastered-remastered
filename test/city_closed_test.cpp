#define NOMINMAX
#include "../src/city_closed_kept.h"
#include "../src/city_deep_plan.h"
#include "../src/city_wild_detail.h"
#include <cstdio>
#include <cstdlib>
#include <algorithm>
using namespace trmod::city::closed;
#define CHECK(x) do { if (!(x)) {printf("line %d: %s\n",__LINE__,#x); exit(1);} } while(0)
constexpr Point marks[]={
#include "city_closed_marks.inl"
};
static_assert(sizeof marks/sizeof *marks==122);
float distance(Point a,Point b) {return hypotf(a.x-b.x,a.z-b.z);}
Story fresh() {
    Story s;
    for (int j=0;j<count;++j) {s.wall[j]={marks[2*j],0}; s.openFloor[j]={marks[2*j+1],3.14159f};}
    s.place();
    return s;
}
float least=10;
void clear(const Story& s) {
    for (int j=0;j<count;++j) for (int i=0;i<j;++i) {
        const float d=distance(s.folk[i].p,s.folk[j].p);
        least=(std::min)(least,d);
        if (d<.54f) printf("at %d, %d %d gap %.3f\n",s.train,i,j,d);
        CHECK(d>=.54f);
    }
}
void waiting() {
    Story s=fresh();
    Input v{Wait,{0,0,-15}};
    v.raised=true;
    int starts=0, changes=0;
    for (int t=1;t<=160*hz;++t) {
        const Story was=s;
        if (t==87*hz) v.her.x=19;
        if (t==120*hz) v.quiet=true;
        s.step(v);
        if (s.dark && !was.dark) {
            ++starts;
            if (starts==1) CHECK(t==18*hz);
            if (starts==2) CHECK(t==35*hz);
            if (starts==3) CHECK(t==51*hz);
        }
        if (t<18*hz || v.quiet) CHECK(s.lit());
        CHECK(!s.failing);
        for (int i=0;i<count;++i) {
            auto a=was.folk[i], b=s.folk[i];
            CHECK(b.p.z>=-13.84f); // z=-15 remains open over all 60 metres
            CHECK(fabsf(b.p.x+22)>.9f && fabsf(b.p.x-26)>.9f);
            if (a.yaw!=b.yaw || distance(a.p,b.p)>0) {
                CHECK(!s.lit() && distance(a.p,v.her)>5 && distance(b.p,v.her)>5);
                ++changes;
            }
        }
        clear(s);
    }
    CHECK(starts==6 && changes && s.longLight);
    // One file outside the five metres is also lit by the actual beam.
    Story beam=fresh();
    Input raised{Wait,beam.wall[0].p};
    raised.raised=true;
    raised.covers=[](Point p){return p.x>0;};
    for (int t=0;t<21*hz;++t) {
        beam.step(raised);
        CHECK(!beam.failing);
        for (int i=0;i<count;++i) if (beam.wall[i].p.x>0 || distance(beam.wall[i].p,raised.her)<=5)
            CHECK(beam.folk[i].yaw==0 && distance(beam.folk[i].p,beam.wall[i].p)==0);
    }
    printf("outages %d, unlit changes %d, waiting min %.3f m\n",starts,changes,least);
    for (int i=0;i<count;++i) {
        s=fresh(); s.saved={Gate|Loan|Ticket,3,unsigned(i),3};
        v={Wait,s.wall[i].p};
        for (int t=1;t<=18*hz+35;++t) {
            s.step(v);
            if (t==18*hz) CHECK(s.failing && s.out.sounds==1 && !strcmp(s.out.cues[0].name,"kc_breath"));
            if (t>18*hz) CHECK(!s.out.sounds);
        }
        CHECK(s.out.cut==Coats && s.saved.pass==1 && s.saved.holes==unsigned(i+1) && s.saved.has(Gate|Loan|Ticket));
        CHECK(s.fade()==1 && !s.failing);
        v.here=Coats; s.step(v); CHECK(s.lit());
    }
}
void permutations() {
    const char* actions[]={"kc_valve_0","kc_valve_1","kc_valve_2","kc_pump","kc_table","kc_crane","kc_trolley"};
    int seq[]={0,1,2,3,4,5,6},n=0;
    do {
        Story s=fresh();
        for (int i:seq) {
            s.step({i<4?River:Shed});
            s.use(actions[i]); s.use(actions[i]);
            CHECK(s.can(River,Wait) && s.can(Shed,Halt));
        }
        CHECK(s.can(River,Shelter) && s.can(Shed,Storm));
        ++n;
    } while (std::next_permutation(seq,seq+7));
    CHECK(n==5040);
}
void visit(Story& s,Room r,const char* use) {
    Input v{r}; v.today=358; s.step(v); s.use(use);
}
void boarding(bool quiet) {
    Story s=fresh();
    Input v{Wait,{-28,0,-15}};
    v.quiet=quiet;
    s.saved.flags=Ticket|Loan;
    for (int i=0;i<220*hz;++i) {
        s.step(v);
        CHECK(!s.failing && !s.can(Wait,River));
        if (quiet) CHECK(s.lit() && !s.outages);
    }
    s.saved.flags|=Green;
    if (quiet) {
        // Loaded after pulling the lever. Only the room marks and progress exist.
        for (auto& a:s.folk) a={};
        s.in.here=Away;
    }
    int through=0;
    bool lifted=false;
    for (int i=0;i<118*hz;++i) {
        s.step(v);
        clear(s);
        CHECK(s.lit());
        for (int j=0;j<count;++j) {
            const auto& a=s.folk[j];
            if (a.pose==Tip) lifted=true;
            if (a.pose!=Step || a.p.z>-16.02f || j<through) continue;
            CHECK(j==through && s.doors==1);
            const int d=j/8;
            namespace rail=trmod::city::deep;
            const float x=rail::car(d/2)+(d%2?1:-1)*rail::kDoor;
            CHECK(fabsf(a.p.x-x)<rail::kDoorWide*.5f-.25f);
            ++through;
        }
    }
    CHECK(lifted && through==count && s.seated==count && s.phase==Gift);
    s.use("kc_pick");
    for (int t=0;t<42;++t) { s.step(v); if (quiet) CHECK(s.lit()); }
    CHECK(s.out.reward && s.phase==Empty);
    Story again=fresh();
    again.saved=s.saved;
    for (int t=0;t<20*hz;++t) {
        again.step(v);
        CHECK(again.phase==Empty && !again.showing() && again.lit() && !again.out.reward);
    }
}
void journey() {
    Story s=fresh();
    Input v{High,{29,0,-5}};
    v.hour=22; s.step(v); s.use("kd_door"); CHECK(!s.saved.flags);
    v.hour=6;
    for (int i=1;i<=180*hz;++i) { s.step(v); CHECK(bool(s.out.text)==(i==90*hz || i==180*hz)); }
    s.use("kd_door"); CHECK(!s.can(High,Walk)); s.use("kd_door"); CHECK(s.can(High,Walk));
    s.use("kd_door"); CHECK(s.out.cut==Walk);
    visit(s,Walk,"kc_roster"); visit(s,Halt,"kc_book"); visit(s,Halt,"kc_phone");
    CHECK(!s.can(Halt,Shed)); s.use("kc_lever"); CHECK(s.can(Halt,Shed));
    visit(s,Shed,"kc_crane"); s.use("kc_trolley"); s.use("kc_table");
    visit(s,Storm,"kc_tally"); s.use("kc_radio");
    for (int i=0;i<5;++i) s.use("kc_sluice");
    CHECK(s.can(Storm,Coats) && s.saved.level==2);
    visit(s,Coats,"kc_tags");
    for (int i=0;i<2;++i) {
        CHECK(!s.crossing(Coats,Clerk) && !s.crossing(Coats,Coats,false));
        CHECK(s.crossing(Coats,Coats));
    }
    CHECK(s.crossing(Coats,Clerk));
    visit(s,Clerk,"kc_lamp"); CHECK(!s.borrowed());
    s.use("kc_ticket"); CHECK(s.saved.date==358 && !s.can(Clerk,Wait));
    s.use("kc_lamp"); CHECK(s.borrowed() && s.can(Clerk,Wait));
    for (int k=0;k<60*hz;++k) s.step({Wait,{-29+k*.033f,0,-15}});
    CHECK(!s.failing && !s.can(Wait,Bath) && !s.can(Wait,River));
    visit(s,Throat,"kc_signal"); CHECK(!s.saved.has(Green));
    v={Throat}; v.raised=true; s.step(v); s.use("kc_signal"); CHECK(s.saved.has(Green));
    v={Wait,{21,0,-13}};
    int first=0,last=0;
    for (int t=1;t<=118*hz;++t) {
        v.hour=t<400?23.999f:0.f;
        s.step(v); clear(s);
        if (!first && s.folk[0].pose==Step) first=t;
        if (!last && s.seated==count) last=t;
        for (int j=0;j<s.seated;++j) CHECK(s.folk[j].pose==Sit || s.folk[j].pose==Seated);
        if (t==97*hz) CHECK(s.guard.pose==Watch);
        if (t==100*hz) CHECK(s.doors==1);
        CHECK(!s.can(Wait,River) && s.lit() && !s.out.reward);
    }
    CHECK(last-first>=70*hz && last-first<=90*hz && s.phase==Gift);
    printf("61 aboard in %.2f s, minimum gap incl. seating %.3f m\n",(last-first)/30.f,least);
    s.use("kc_pick"); CHECK(!s.lit());
    for (int i=0;i<42;++i) s.step(v);
    CHECK(s.out.reward && s.can(Wait,River) && s.can(Wait,Bath) && !s.borrowed());
    s.step(v); CHECK(!s.out.reward);
    visit(s,Bath,"kc_wheel"); CHECK(s.can(Bath,Shaft));
    visit(s,Shaft,"kc_names"); s.use("kc_fan"); s.use("kc_park"); CHECK(s.out.cut==Park);
    visit(s,River,"kc_pump"); s.use("kc_valve_1"); s.use("kc_valve_0"); s.use("kc_valve_2");
    visit(s,Shelter,"kc_record"); CHECK(s.saved.finds==255);
    v={Shelter}; v.hour=23.5f; s.step(v); s.use("kc_sleep"); CHECK(s.out.minutes==390);
    visit(s,Home,"kc_drive"); CHECK(s.out.cut==Halt);
    visit(s,Halt,"kc_returncar"); CHECK(s.out.cut==Home);
    visit(s,Home,"kc_museum"); CHECK(s.out.cut==Museum);
    v={Walk}; v.hour=0; s.step(v); s.use("kc_back"); CHECK(s.out.minutes==360 && s.out.cut==High);
    CHECK(trmod::city::deep::ghost(0).there && !trmod::city::deep::ghost(104).there);
    const std::wstring path=L"city_closed_test_"+std::to_wstring(GetCurrentProcessId())+L".bin";
    CHECK(GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES);
    Store store;
    CHECK(store.open(path)==Progress{});
    store.update(s.saved);
    CHECK(store.open(path)==s.saved);
    Record r(s.saved); r.p.holes++; CHECK(!r.valid());
    CHECK(trmod::kept::write(path,&r,sizeof r));
    CHECK(store.open(path)==s.saved && store.dirty);
    CHECK(DeleteFileW((path+L".broken").c_str()));
    CHECK(DeleteFileW((path+L".old").c_str()));
    r.version=2;
    CHECK(trmod::kept::write(path,&r,sizeof r));
    CHECK(store.open(path)==Progress{} && store.locked);
    store.update(s.saved);
    CHECK(store.open(path)==Progress{} && store.locked);
    CHECK(DeleteFileW(path.c_str()));
}
namespace w=trmod::city::wild;
namespace rm=trmod::rooms;
template<class T,size_t N> void section(rm::File& f,const char* tag,const T (&rows)[N]) {
    const uint32_t stride=sizeof(T);
    const uint64_t start=f.raw.size(), bytes=sizeof rows;
    size_t i=32+24*f.count++;
    memcpy(f.raw.data()+i,tag,4);
    memcpy(f.raw.data()+i+4,&stride,4);
    memcpy(f.raw.data()+i+8,&start,8);
    memcpy(f.raw.data()+i+16,&bytes,8);
    f.raw.resize(size_t(start+bytes));
    memcpy(f.raw.data()+start,rows,sizeof rows);
}
void works() {
    rm::File f;
    f.raw.resize(32+4*24);
    rm::Plan plan[4]{};
    static rm::House houses[4]{};
    const char* roomNames[]={"kc_storm","kc_river","kc_coats","kc_clerk"};
    for (int i=0;i<4;++i) {
        strcpy_s(plan[i].name,roomNames[i]);
        houses[i].along[0]=1;
    }
    rm::Use uses[]={
        {"neck_kc_shed",{0,0,0},-1090},
        {"neck_kc_coats",{0,0,-6},-1090},{"neck_kc_coats",{0,0,-12},-1090},
        {"neck_kc_clerk",{0,0,-18},-1090},{"neck_kc_coats",{0,0,-24},-1090}};
    plan[0].uses[1]=1;
    plan[2].uses[0]=1; plan[2].uses[1]=3;
    plan[3].uses[0]=4; plan[3].uses[1]=1;
    const w::Row rows[]={
        {"kc_water",0,w::Level,{7,0,7},{9,0,9},{0,-7.9f,0},{0,3.1f,0},{},0,0,12,0},
        {"kc_water",1,w::Level,{7,0,7},{9,0,9},{0,.49f,0},{0,.16f,0},{},0,0,7,0},
        {"kc_crane",2,w::Slide,{-1,-1,-1},{1,1,1},{0,10,0},{6,10,0},{},0,0,8,0},
        {"kc_trolley",2,w::Slide,{-1,-1,-1},{1,1,1},{0,9,0},{0,9,-4},{},0,0,5,0},
        {"kc_chain",2,w::Swing,{-.1f,-3,-.1f},{.1f,0,.1f},{0,8,0},{0,8,0},{},0,0,2,3},
        {"kc_fan",3,w::Turn,{-1,-1,-1},{1,1,1},{0,11,0},{0,11,0},{0,1,0},6.2831853f,0,18,0}};
    section(f,"PLAN",plan); section(f,"USES",uses); section(f,"WORK",rows);
    w::open(f,[](int i)->const rm::House*{return houses+i;});
    w::restore(0,"kc_water",.5f);
    w::step(1,{},true);
    CHECK(w::at("kc_water")==0);
    w::set("kc_water",1);
    for (int i=0;i<7*hz;++i) w::step(1,{},true);
    CHECK(fabsf(w::level("kc_water")-.16f)<.001f);
    w::step(0,{},true);
    CHECK(fabsf(w::level("kc_water")+2.4f)<.001f);
    w::step(2,{-50,0,2604},true);
    w::set("kc_crane",1); w::set("kc_trolley",1);
    for (int i=0;i<8*hz;++i) w::step(2,{-50,0,2604},true);
    w::P p{};
    CHECK(w::tip("kc_chain",p) && p.x==6 && p.y==5 && p.z==-4);
    w::passages([](int from,int to,bool forward){return from==2 && to==2 && forward?3:-1;});
    auto cut=w::step(2,{50,0,2604},true);
    CHECK(cut.cut && cut.room==3 && fabsf(cut.move.to.z-10416)<.1f);
    w::revolve("kc_fan",false);
    for (int i=0;i<18*hz;++i) {w::step(3,{},true); w::revolve("kc_fan",true);}
    CHECK(w::at("kc_fan")==1);
    w::close();
}
int main() {
    waiting(); permutations(); journey(); boarding(true); boarding(false); works();
    printf("All runs minimum %.3f m, 5040 orders, 61 failures, 2 replays, machinery OK\n",least);
    puts("city_closed_test OK");
}
