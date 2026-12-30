// Build with city_mix, city_closed, city_closed_sound, city_deep, city_deep_folk and city_deep_sound.
// Arguments city.snd deep.snd [listen/ marks.txt]. The bank test works with either timetable.
#include "city_closed_sound.h"
#include "city_deep_mix.h"
#include "city_deep_folk.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <set>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

namespace trmod::city {
unsigned people_look(const char*,uint32_t key) { return key%32767; }
uint16_t people_wears(unsigned,uint32_t key) { return uint16_t(key); }
float people_pace(unsigned, Act, Manner, uint8_t) { return 1.35f; }
}
namespace m=trmod::citymix;
namespace kc=trmod::city::closed;
namespace kd=trmod::city::deep;
#define CHECK(x) do { if (!(x)) { std::printf("failed %d %s\n",__LINE__,#x); std::exit(1); } } while (0)
using Clock=std::chrono::steady_clock;

static void load(m::Bank& bank,const char* path) {
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    CHECK(f && f.tellg()>32);
    std::vector<uint8_t> bytes(size_t(f.tellg()));
    f.seekg(0);
    CHECK(f.read(reinterpret_cast<char*>(bytes.data()),bytes.size()));
    std::string why;
    CHECK(!bank.load(bytes.data(),29,why));
    CHECK(bank.load(bytes.data(),bytes.size(),why));
    std::printf("Loaded %zu groups %zu clips %zu bytes\n",bank.groups().size(),bank.count(),bank.bytes());
}

static void lifetime(const m::Bank& city,const char* path) {
    auto pack=std::make_unique<m::Bank>();
    load(*pack,path);
    m::Scene s;
    CHECK(!s.find(city,"ud_plate"));
    CHECK(s.find(city,"air_brake").bank==&city);
    s.deep=pack.get();
    CHECK(s.find(city,"air_brake").bank==s.deep);
    CHECK(s.find(city,"kc_foot_wade").bank==&city);
    CHECK(!s.find(city,"no_such_cue"));
    CHECK(pack->bytes()<60000000);
    m::Mixer mixer;
    s.master=1;
    for (const char* name:{"ud_cable","kc_foot_wade"}) {
        const auto sel=s.find(city,name);
        CHECK(sel);
        auto& p=s.play[s.count++];
        p.key=s.count; p.gain=.62f;
        p.flags=uint8_t(sel.flag|sel.group().flags);
        p.clip=uint16_t(sel.group().first);
    }
    int16_t out[512]{};
    ++s.stamp;
    for (int i=0;i<55;++i) mixer.render(out,256,city,s,true);
    CHECK(mixer.below());
    // Change bank on the same key. The retiring voice must retain its original PCM.
    s.deep=nullptr;
    auto& p=s.play[0];
    const auto bed=s.find(city,"kc_walk");
    CHECK(bed);
    p.clip=uint16_t(bed.group().first); p.flags=m::Loop;
    ++s.stamp;
    std::memset(out,0,sizeof out);
    mixer.render(out,256,city,s,true);
    CHECK(mixer.below());
    CHECK(std::any_of(std::begin(out),std::end(out),[](int v){return v!=0;}));
    int n=1;
    while (mixer.below() && n<50) { mixer.render(out,256,city,s,true); ++n; }
    CHECK(!mixer.below() && n>15);
    pack.reset();
    for (int i=0;i<50;++i) mixer.render(out,256,city,s,true);
    CHECK(mixer.meter().peak>-80);
    std::printf("Retired after %d buffers, city still playing\n",n);
}

static void rooms(const m::Bank& city,const m::Bank& pack) {
    for (int i=kc::Walk;i<=kc::Lock;++i) {
        if (i==kc::Park || i==kc::Museum) continue;
        kc::Sound sound;
        kc::Story st;
        kc::Listener at;
        st.in.here=kc::Room(i);
        st.in.hour=1;
        at.ear={0,1.5f,-14};
        m::Scene s;
        s.deep=&pack;
        int last=-9999, previous=-1, incidents=0;
        for (int j=0;j<30*145;++j) {
            s.count=0;
            sound.step(st,at,s,city);
            if (s.count<2) std::printf("room %s tick %d layers %d\n",kc::names[i],j,s.count);
            CHECK(s.count>=2);
            for (int a=0;a<s.count;++a) {
                const auto& p=s.play[a];
                if (p.bus==m::Beds || j-last<100) continue;
                CHECK(j-last>=600);
                int id=-1;
                for (const auto& g:pack.groups()) if (p.clip>=g.first && p.clip<g.first+g.count) id=int(g.first);
                CHECK(id>=0 && previous!=id);
                previous=id; last=j; ++incidents;
            }
        }
        CHECK(incidents>=3);
        at.submerged=true;
        s.count=0;
        sound.step(st,at,s,city);
        CHECK(s.count>=4);
        for (int a=0;a<s.count;++a) CHECK(s.play[a].cut<=860);
    }
    std::puts("18 rooms, rare events and immersion passed");
}

#if __has_include("city_deep_layout.h")
// Repeat a full block from the busiest order, without I/O or population simulation.
// Thread CPU excludes descheduling by another job. Wall figures include it.
#ifdef _WIN32
static double cpu() {
    FILETIME created,exited,kernel,user;
    CHECK(GetThreadTimes(GetCurrentThread(),&created,&exited,&kernel,&user));
    return (kernel.dwHighDateTime*4294967296.+kernel.dwLowDateTime+
            user.dwHighDateTime*4294967296.+user.dwLowDateTime)*.0001;
}
static void benchmark(m::Scene s,const m::Bank& city) {
    m::Mixer mix;
    constexpr int passes=4096;
    int16_t block[512];
    const double start=cpu();
    for (int i=0;i<passes;++i) {
        std::memset(block,0,sizeof block);
        ++s.stamp;
        mix.render(block,256,city,s,true);
    }
    const double elapsed=(cpu()-start)/passes;
    std::printf("  densest order %d voices, thread CPU %.4f ms/256\n",s.count,elapsed);
    CHECK(elapsed<.25);
}
#endif
static constexpr int ticks=52*30;
static constexpr float dt=1.f/30;
static float ramp(float v) { return std::clamp(v,0.f,1.f); }
static void scene(int index,int frame,kc::Story& st,kc::Sound& sound,kc::Listener& a) {
    const float t=frame*dt;
    constexpr kc::Room here[]={kc::Storm,kc::Cable,kc::Shed,kc::Throat,kc::Halt,kc::River};
    st.in.here=here[index]; st.staged=true; st.in.hour=8;
    ++st.local;
    auto& p=st.in.her;
    p={-19.f+38.f*ramp(t/46),0,-12+1.4f*std::sin(t*.28f)};
    a.yaw=1.2f+.62f*std::sin(.28f*t);
    a.foot=frame%15==0 && t<46?.78f:0;
    const auto cue=[&](int sec,const char* name,float gain=.58f,float offset=0) {
        if (frame==sec*30) sound.cue(name,{p.x+offset,p.y+1,p.z},gain);
    };
    switch (index) {
    case 0:
        a.water=-7.9f+11*ramp((t-5)/40);
        a.submerged=t>=19 && t<32;
        a.air=1-.41f*ramp((t-19)/13);
        a.flow=a.submerged?1.2f+.7f*std::sin(t):0;
        p.y=a.submerged?a.water-2:4;
        cue(4,"ud_valve"); cue(6,"ud_paddle"); cue(13,"ud_chain");
        cue(19,"ud_splash",.84f); cue(23,"bt_wave",.7f,4); cue(29,"bt_withdraw");
        cue(32,"ud_splash"); cue(42,"ud_slot"); cue(43,"ud_gate");
        break;
    case 1:
        p.y=4.8f*(1-ramp((t-7)/6)+ramp((t-33)/6));
        a.climbing=(t>7 && t<13) || (t>33 && t<39);
        a.lamps=a.live=t>16 && t<45;
        cue(6,"ud_wire"); cue(16,"ud_knife"); cue(19,"kc_spark",.48f,3);
        cue(29,"ud_lever"); cue(42,"ud_crunch"); cue(43,"ud_break"); cue(45,"ud_knife");
        break;
    case 2:
        p.y=5; p.z=-21;
        a.table=ramp((t-4)/9); a.crane=ramp((t-17)/8); a.trolley=ramp((t-26)/5);
        a.chain={-7+14*a.crane,8,-27+11*a.trolley};
        a.lamps=t<36;
        cue(4,"ud_table"); cue(17,"ud_crane"); cue(26,"ud_crane"); cue(32,"ud_chain");
        if (frame==34*30) sound.warn();
        cue(36,"bt_clap",.53f,3); cue(39,"bt_sweep"); cue(41,"bt_snap");
        cue(46,"ud_slot");
        break;
    case 3:
        p.z=-14; a.man=true;
        a.inspector={p.x+5+4*std::cos(t*.37f),0,-14};
        a.round=(t>=11)+(t>=24)+(t>=36);
        if (frame==5*30 || frame==18*30 || frame==30*30) sound.warn();
        for (int sec:{7,20,32}) {
            cue(sec,"bt_punch"); cue(sec+1,"bt_plate"); cue(sec+1,"ud_crunch",.34f);
            cue(sec+2,"ud_plate",.53f,-2); cue(sec+3,"ud_knife"); cue(sec+4,"bt_blackout");
        }
        cue(40,"bt_five"); cue(42,"bt_ticket"); cue(45,"bt_fold"); cue(47,"ud_five");
        break;
    case 4:
        p.z=-11; a.pack={p.x+3,0,-11}; a.lamps=t<28;
        if (frame==14*30 || frame==26*30) sound.warn();
        a.rats=t<16?0:t<25?9:t<28?0:t<36?17:0;
        cue(16,"kc_phone"); cue(25,"ud_slot"); cue(28,"bt_sleeve");
        cue(31,"bt_step"); cue(34,"bt_button"); cue(41,"ud_gate");
        break;
    case 5:
        p.z=-5; a.water=t<17?.49f:t<31?.87f:.06f; a.wet=t<31;
        a.flow=.8f+.75f*std::sin(t*.53f);
        for (int sec:{5,17,30}) cue(sec,"ud_valve");
        cue(11,"ud_splash"); cue(20,"bt_sleeve",.43f,-4); cue(31,"ud_gate");
        cue(39,"ud_chain"); cue(45,"ud_slot");
        break;
    }
    a.ear={p.x-.9f,p.y+1.54f,p.z+.32f};
}

static void render(int index,const m::Bank& city,const m::Bank& pack,const char* out,const char* marks) {
    constexpr const char* names[]={"01_storm","02_cable","03_shed","04_inspector","05_beacon","06_river",
        "07_station_square","08_high_street","09_south_side","10_seafront","11_ocean_terminal","12_docklands"};
    m::Mixer mixer;
    kc::Story st;
    kc::Sound closed;
    kd::Travel t;
    kd::Sound station;
    kd::StationMix mix;
    kd::Folk folk;
    int few=10000,many=0;
    if (index>=6) {
        std::ifstream input(marks);
        int room;
        kd::Spot p;
        std::string key;
        float yaw;
        while (input>>room>>key>>p.x>>p.y>>p.z>>yaw) t.layout[room].read(key.c_str(),p,yaw);
        for (int i=kd::South;i<kd::kRooms;++i) CHECK(t.layout[i].finish(i==kd::Back?2:3));
        t.line=(index-6)*2; t.room=kd::platform(t.line);
        t.hour=8; t.rate=0; t.clock=kd::offset(t.line)+96*10-6;
    }
    std::vector<int16_t> audio(ticks*2940);
    std::vector<double> times;
    m::Scene s, busiest;
    s.deep=&pack;
    std::set<std::string> edges;
    for (int j=0;j<ticks;++j) {
        s.count=0; ++s.stamp; s.master=ramp((ticks-j)/45.f);
        if (index<6) {
            kc::Listener a;
            scene(index,j,st,closed,a);
            closed.step(st,a,s,city);
        } else {
            const auto& r=t.rail(t.line);
            t.her={-13.f+26*j/ticks,r.p.y,r.p.z+r.side*4.6f};
            t.step(dt);
            CHECK(!t.aboard && t.room==kd::platform(t.line));
            kd::Visit v;
            v.travel=&t; v.room=kd::Room(t.room); v.hour=t.hour; v.clock=t.clock;
            v.lara={t.her.x,t.her.y,t.her.z};
            folk.step(v);
            few=(std::min)(few,int(folk.people.size())); many=(std::max)(many,int(folk.people.size()));
            kd::Spot ear=t.her;
            ear.y+=1.59f;
            const float yaw=std::sin(j*.006f);
            station.step(t,0,ear,yaw,dt,&folk);
            // Audition the effects in isolation from speech, buskers and optional recordings.
            int n=0;
            for (int i=0;i<station.hits;++i) {
                const auto& a=station.starts[i];
                if (!std::strncmp(a.name,"kd_pa_",6) || std::strstr(a.name,"guitar") ||
                    std::strstr(a.name,"fiddle") || std::strstr(a.name,"kd_box")) continue;
                edges.insert(a.name);
                station.starts[n++]=a;
            }
            station.hits=n;
            mix.add(station,t,ear,yaw,dt,s,city);
        }
        if (s.count>busiest.count) busiest=s;
        for (int k=0;k<1470;k+=256) {
            const auto start=Clock::now();
            mixer.render(audio.data()+j*2940+k*2,(std::min)(256,1470-k),city,s,true);
            if (k<1280) times.push_back(std::chrono::duration<double,std::milli>(Clock::now()-start).count());
        }
    }
    if (index>=6) {
        CHECK(many>0);
        CHECK(edges.count("air_brake") && edges.count("lift_doors") && edges.count("slam_train"));
    }
    const auto meter=mixer.meter();
    std::sort(times.begin(),times.end());
    double total=0;
    for (double us:times) total+=us;
    std::printf("%s people %d-%d voices %d rms %.2f peak %.2f reduction %.2f ms/256 mean %.4f p99 %.4f max %.4f\n",
        names[index],index<6?0:few,many,meter.voices,meter.rms[m::Buses+2],meter.peak,meter.reduced,
        total/times.size(),times[times.size()*99/100],times.back());
#ifdef _WIN32
    benchmark(busiest,city);
#endif
    const uint32_t size=uint32_t(audio.size()*2);
    const uint32_t header[]={0x46464952,36+size,0x45564157,0x20746d66,16,1|(2<<16),44100,176400,4|(16<<16),0x61746164,size};
    std::ofstream file(std::string(out)+"/"+names[index]+".wav",std::ios::binary);
    file.write(reinterpret_cast<const char*>(header),44);
    file.write(reinterpret_cast<const char*>(audio.data()),size);
    CHECK(file.good() && meter.peak>-70);
    if (index>=6) {
        for (float hour:{8.f,12.f,17.4f,22.5f}) {
            kd::Visit v;
            v.travel=&t; v.room=kd::Room(t.room); v.hour=t.hour=hour; v.clock=t.clock+=96;
            v.lara={t.her.x,t.her.y,t.her.z};
            t.step(dt);
            kd::Folk visitors;
            visitors.step(v);
            kd::Sound sample;
            sample.step(t,1,t.her,0,dt,&visitors);
            bool heard=false;
            for (int i=0;i<sample.count;++i) if (!std::strcmp(sample.loops[i].name,"ud_crowd")) heard=true;
            CHECK(heard==(!visitors.trace.empty() && !t.night()));
            std::printf("  hour %.1f visible %zu crowd %s\n",hour,visitors.trace.size(),heard?"on":"off");
        }
    }
    if (index==6) {
        t.hour=0; t.room=kd::Hall;
        kd::Sound night;
        kd::StationMix silent;
        m::Mixer empty;
        for (int j=0;j<104*30;++j) {
            t.midnight=j*dt;
            night.step(t,1,{},0,dt);
            s.count=0; s.master=1; ++s.stamp;
            silent.add(night,t,{},0,dt,s,city);
            int16_t block[2940]{};
            empty.render(block,1470,city,s,true);
        }
        const auto level=empty.meter();
        std::printf("  midnight rms %.2f peak %.2f\n",level.rms[m::Buses+2],level.peak);
        CHECK(level.rms[m::Buses+2]<-49);
    }
}
#endif

int main(int argc,char** argv) {
    CHECK(argc>=3);
    m::Bank city, pack;
    city.real_people(false);
    load(city,argv[1]);
    lifetime(city,argv[2]);
    load(pack,argv[2]);
    rooms(city,pack);
#if __has_include("city_deep_layout.h")
    if (argc>=5) for (int i=0;i<12;++i) render(i,city,pack,argv[3],argv[4]);
#endif
    std::puts("PASS");
}
