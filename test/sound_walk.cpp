// No host, no device. Pass the path to a folder containing paths.txt for the full walk.
// Without a bank this is still a mixer regression test.
#include "../src/city_data.h"
#include "../src/city_climb.h"
#include "../src/city_hum_audio.h"
#include "../src/feelsound.h"
#include "../src/toys.h"
#include "../src/feelsound.cpp" // Snapshot the bound controller between independent trials.
#include "../src/city_deep_folk.h"
#include "../src/city_deep_mix.h"
#include "../src/city_sound.h"
#include "../src/sound_mix.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <stdexcept>

namespace fs = std::filesystem;
using namespace trmod;
namespace m = citymix;
namespace d = city::deep;
namespace {
constexpr int frames = m::kRate/30;
city::File file;
const void* section(const char* tag, size_t& n) { return ::file.get<uint8_t>(tag,n); }
void require(bool ok, const std::string& why) { if (!ok) throw std::runtime_error(why); }

bool once() {
    // A 20 ms tick requested for 200 ms must ring just once.
    uint32_t head[8] = {0,0,1,1};
    memcpy(head,"TRCSND01",8);
    m::Group g{"tick",0,1,1,2,10,0,0,0};
    struct Row { uint32_t rate,n,code,bytes; uint64_t at; float gain; uint32_t cycles; };
    Row r{44100,882,0,1764,120,1,0};
    std::vector<uint8_t> bytes(120+1764);
    memcpy(bytes.data(),head,32); memcpy(bytes.data()+32,&g,56); memcpy(bytes.data()+88,&r,32);
    for (int i=0;i<882;++i) {
        const int16_t value=int16_t(9000*sin(i*.1));
        memcpy(bytes.data()+120+2*i,&value,2);
    }
    m::Bank b;
    std::string why;
    require(b.load(bytes.data(),bytes.size(),why),why);
    m::Mixer mix;
    m::Scene s;
    s.master=1; s.count=1; s.play[0].key=100; s.play[0].gain=1;
    int heard=0;
    for (int j=0;j<8;++j) {
        if (j==6) s.count=0;
        if (j==7) { s.count=1; ++s.play[0].key; }
        int16_t out[2*frames]={};
        ++s.stamp;
        mix.render(out,frames,b,s,true);
        if (*std::max_element(out,out+frames*2)>80) heard|=1<<j;
    }
    printf("One sustained order, then a fresh one. Heard mask %02x (expected 81)\n",heard);
    return heard==129;
}

std::vector<uint8_t> read(const fs::path& p) {
    std::ifstream f(p,std::ios::binary|std::ios::ate);
    require(bool(f),p.string());
    std::vector<uint8_t> data(size_t(f.tellg()));
    f.seekg(0); f.read(reinterpret_cast<char*>(data.data()),data.size());
    require(bool(f),p.string());
    return data;
}

struct Stop { const char* name; float x,z,dx,dz; };
constexpr Stop stops[]={
    {"market",195,293,6,0},{"High_Street",202,306,0,6},{"beach",359,79,6,0},
    {"pier",399,63,0,-6},{"station",260,404,6,0},{"park",311,396,6,0},
    {"platform",0,0,0,0},{"museum",292,-405,4,0},{"Home",248,-417,4,0},{"harbour",320,178,6,0}
};
// Stimulate the production contact controller on every authored row. The clip is
// recorded by name because optional footsteps replace groups in the combined bank.
void contacts(const m::Bank& bank,const fs::path& out) {
    std::vector<std::string> names(bank.count());
    for(auto& g:bank.groups()) for(unsigned j=0;j<g.count;++j) names[g.first+j]=g.name;
    std::ofstream log(out/"contacts.tsv");
    log<<"event\trow\tkind\tkey\tgain\tflags\n";
    auto collect=[&](const char* event,size_t row,int kind) {
        m::Scene s;
        feelsound::mix(s);
        if (!s.count) log<<event<<'\t'<<row<<'\t'<<kind<<"\t-\t0\t0\n";
        for(int j=0;j<s.count;++j) {
            auto& v=s.play[j];
            log<<event<<'\t'<<row<<'\t'<<kind<<'\t'<<names[v.clip]<<'\t'<<v.gain<<'\t'<<int(v.flags)<<'\n';
        }
    };
    feelsound::bind(&bank);
    const auto initial=feelsound::s;
    auto reset=[&] { feelsound::s=initial; };
    reset(); require(feelsound::active(),"contact bank");
    const char* materials[]={"asphalt","cobbles","gravel","grass","sand","snow","water","",
        "stone","brick","wood","steel","plastic","glass","paper","leaves","cloth","rubber","earth"};
    for(int i=0;i<=cityphys::EARTH;++i) if(*materials[i]) {
        for(int j=0;j<5;++j) {
            reset();
            const char* action[]={"walk","run","land","slide","palm"};
            // False delegates to the town ground sampler, covered by the soles below.
            if(j<2 && !feelsound::foot(i,j?.98f:.7f)) continue;
            if(j==2 && !feelsound::land(i,2)) continue;
            if(j==3) feelsound::brake(i,4);
            if(j==4) feelsound::palm(i,.8f);
            collect((std::string("material ")+materials[i]+" "+action[j]).c_str(),i,i);
        }
    }
    using namespace city::climb;
    size_t n=0;
    auto holds=file.get<Hold>("HOLD",n);
    require(holds && n,"no holds");
    for(size_t i=0;i<n;++i) {
        Motion v;
        v.grip.h=holds[i]; v.ring=bool(holds[i].flags&Sound);
        int kind=holds[i].kind;
        v.move=kind==Line?Riding:kind==Bar?Swing:kind==Awning?Spring:
               kind==Rope || kind==Pipe || kind==Ladder?Clinging:Hang;
        reset();
        feelsound::climb(v,Free,cityphys::STONE,true);
        collect("take",i,kind);
        auto old=v.move;
        v.move=Free; v.ring=false;
        reset();
        feelsound::climb(v,old,cityphys::STONE,false);
        collect("release",i,kind);
    }
    toys::Table toys;
    require(toys.bind(section),"no toys");
    for(size_t i=0;i<toys.count;++i) {
        auto& t=toys.row[i];
        std::string name=t.name;
        for(int j:{0,2}) {
            reset();
            feelsound::toy(t,j,.8f);
            collect((name+(j?" leave":" take")).c_str(),i,t.kind);
        }
        if(t.flags&toys::CABLE) {
            // The cable deck delegates its running sound to ropeway.cpp.
            log<<name<<" cable\t"<<i<<"\t"<<t.kind<<"\trope_ride\t"<<(name.find("roof")!=std::string::npos?.30f:.62f)<<"\t1\n";
            continue;
        }
        if(t.kind==toys::CHUTE || t.kind==toys::BELT || t.kind==toys::LIFT || t.kind==toys::SPIN || t.kind==toys::WIND) {
            reset();
            feelsound::ride(t,6,false);
            collect((name+" ride").c_str(),i,t.kind);
        }
    }
    feelsound::bind(nullptr);
    std::string why;
    require(citysound::open(section,why),why);
    citysound::bank(&bank);
    citysound::World world;
    world.ear[0]=195*1024; world.ear[2]=293*1024;
    const float p[]={world.ear[0],cityphys::ground(world.ear[0],3000,world.ear[2]),world.ear[2]};
    world.ear[1]=p[1]+716;
    cityphys::step(world.ear);
    m::Scene scene;
    std::set<uint32_t> seen;
    const char* sole[]={"natural","bodywork","deck","plate","pane","boards","slabs","tiles",
        "carpet","gravel","turf","mud","straw","sand","water","snow"};
    for(int i=1;i<=citysound::Snow;++i) for(int j=0;j<3;++j) {
        world.barefoot=j==1;
        for(int k=0;k<6;++k) citysound::step(world,scene);
        citysound::sole(citysound::Sole(i));
        if(j==2) citysound::land(p,4);
        else citysound::foot(p,.7f);
        citysound::step(world,scene);
        int count=0;
        for(int k=0;k<scene.count;++k) {
            auto& v=scene.play[k];
            if(v.bus!=m::Feet || !seen.insert(v.key).second) continue;
            ++count;
            log<<"sole "<<sole[i]<<(j==0?" boot":j==1?" bare":" land")<<'\t'<<i<<'\t'<<i<<'\t'
               <<names[v.clip]<<'\t'<<v.gain<<'\t'<<int(v.flags)<<'\n';
        }
        require(count>0,std::string("silent sole ")+sole[i]);
    }
    // Probe the actual fixed-wall callback. Spread rays over ticks to obey its budget.
    std::ofstream rays(out/"walls.tsv");
    rays<<"metres\tangle\tgain\tcut\n";
    int open=0,closed=0;
    for(int distance:{2,10,50}) for(int i=0;i<32;++i) {
        citysound::step(world,scene);
        require(scene.cover!=nullptr,"no wall callback");
        const float angle=i*.19634954f, d0=distance*434.f;
        const float source[]={p[0]+d0*std::sin(angle),world.ear[1],p[2]+d0*std::cos(angle)};
        m::Play v; v.key=0x53010000u+32*distance+i; v.gain=1;
        scene.cover(v,source);
        rays<<distance<<'\t'<<angle<<'\t'<<v.gain<<'\t'<<v.cut<<'\n';
        if(v.gain>.99f) ++open;
        if(v.gain<.65f && v.cut<4000) ++closed;
    }
    printf("Market wall probes: %d clear, %d muffled\n",open,closed);
    require(open && closed && rays,"wall response");
    citysound::close();
    require(bool(log),"contact log");
    printf("%zu holds, %zu toys\n",n,toys.count);
}
hum::Person people[24];
bool find_person(uint32_t id,hum::Person& p) {
    if(id>=24) return false;
    p=people[id]; return true;
}
void walk(int k,int night,const m::Bank& bank,const sound::Bank& home,const fs::path& out,const m::Bank* lower=nullptr) {
    const Stop q=stops[k];
    std::string why;
    require(citysound::open(section,why),why);
    citysound::bank(&bank);
    hum::reset(24,1997,find_person);
    hum_audio::feed={hum::recordings,hum::sounding,hum::groups,hum::master,nullptr,nullptr};
    hum::recordings(hum_audio::pick);
    uint32_t ids[24]={};
    for(int i=0;i<24;++i) {
        ids[i]=i;
        auto& person=people[i];
        person.x=q.x*1024+float(i%6)*950; person.z=q.z*1024+float(i/6)*650+500;
        person.y=cityphys::ground(person.x,3000,person.z); person.age=25+i;
        person.woman=(i%3==0); person.walking=i%2==1;
        person.company=i/2; person.vendor=k==0 && i==3;
    }
    citysound::World w;
    w.hour=night?1.25f:12.25f; w.day=172; w.minutes=w.hour*60;
    const bool house=k==7 || k==8;
    if (house) {w.indoors=1; w.tail=k==7?2.1f:.78f; w.echo=.19f; w.barefoot=k==8;}
    d::Travel t;
    d::StationMix station;
    d::Sound trains;
    if (k==6) {
        std::ifstream marks("test/deep_marks.txt");
        int room; std::string key; d::Spot at; float yaw;
        while(marks>>room>>key>>at.x>>at.y>>at.z>>yaw) t.layout[room].read(key.c_str(),at,yaw);
        for(int i=d::South;i<d::kRooms;++i) require(t.layout[i].finish(i==d::Back?2:3),"platform");
        t.line=2; t.room=d::platform(t.line); t.clock=d::offset(t.line)+957;
        auto rail=t.rail(t.line);
        t.her={-12,rail.p.y,rail.p.z+rail.side*4};
    }
    m::Mixer mixer;
    m::Scene scene;
    sound::Mixer room;
    sound::State state;
    state.bank=&home; state.level=0; state.active=true; state.outside=!house && k!=6; state.own=!house; // No GYM.LND in the standalone pack. Use the declared stand-in.
    if (house) state.region=sound::fallback_space(home,0);
    constexpr int warm=60, ticks=360;
    const auto name=std::string(q.name)+(night?"_night":"_day")+(lower?"_private":"");
    std::ofstream log(out/(name+".tsv"));
    log<<"tick\tkey\tclip\tgain\tcut\tflags\n";
    std::vector<int16_t> audio(ticks*frames*2);
    std::set<uint32_t> seen;
    int repeated=0;
    for (int j=-warm;j<ticks;++j) {
        float u=float(std::max(j,0))/ticks;
        const float x=(q.x+u*q.dx)*1024,z=(q.z+u*q.dz)*1024;
        float p[]={x,house||k==6?0:cityphys::ground(x,3000,z),z};
        w.ear[0]=x; w.ear[1]=p[1]+716; w.ear[2]=z;
        w.look[0]=std::sin(.009f*j); w.look[1]=std::cos(.009f*j);
        w.minutes+=1.f/90; w.hour=w.minutes/60;
        if (!house && k!=6) cityphys::step(w.ear);
        if (house || k==6) citysound::sole(k==8?citysound::Boards:citysound::Tiles,.45f);
        if (j>=0 && j%17==0) citysound::foot(p,.64f);
        hum::Context context;
        context.x=x; context.z=z; context.hour=w.hour; context.day=w.day;
        context.place=hum::bit(k==0?hum::Market:k==1?hum::High:k==4?hum::Station:k==5?hum::Park:k==9?hum::Quay:hum::Beach);
        const int crowd=house || k==6 ? 0 : night ? 2 : k==0 || k==1 || k==4 ? 24 : 8;
        const bool talking=j>=150 && j<255;
        hum::duck(talking);
        hum::step(1.f/30,context,ids,crowd);
        citysound::step(w,scene);
        if (k==6) {
            // Use only the public city fallback. No private deep samples in listening files.
            t.hour=w.hour; t.her.x+=.034f; t.step(1.f/30);
            d::Spot ear=t.her; ear.y+=1.57f;
            int kept=0;
            for(int i=0;i<scene.count;++i) if(scene.play[i].bus==m::Feet) scene.play[kept++]=scene.play[i];
            scene.count=kept; scene.deep=lower;
            trains.step(t,night?.04f:.55f,ear,2.82f,1.f/30);
            station.add(trains,t,ear,2.82f,1.f/30,scene,bank);
        }
        state.speech+=(float(talking)-state.speech)*(talking?.55f:.055f);
        scene.under_voice(state.speech);
        state.tick=1+uint64_t(j+warm)*1000/30;
        state.eye={x/1024-180,0,z/1024+488};
        if(k==7 && (j==40 || j==210)) {
            int id=j==40?0:1;
            state.controls[id]={uint32_t(j),0,true,1};
            log<<j<<"\t0\t"<<-1-id<<"\t1\t20000\t0\n";
        }
        std::set<uint32_t> keys;
        for(int i=0;i<scene.count;++i) {
            auto& v=scene.play[i];
            if(!keys.insert(v.key).second) ++repeated;
            if(seen.insert(v.key).second)
                log<<j<<'\t'<<v.key<<'\t'<<v.clip<<'\t'<<v.gain<<'\t'<<v.cut<<'\t'<<int(v.flags)<<'\n';
        }
        int16_t scratch[frames*2]={};
        int16_t* block=j<0?scratch:audio.data()+j*frames*2;
        mixer.render(block,frames,bank,scene,true);
        room.render(block,frames,state,state.tick);
        if (k==7 && (j==41 || j==211)) require(room.cursor(j==41?0:1,uint32_t(j-1))>0,"museum cue did not advance");
    }
    auto meter=mixer.meter();
    printf("%s %d voices, peak %.2f reduction %.2f, %d duplicate keys\n",name.c_str(),meter.voices,meter.peak,meter.reduced,repeated);
    require(!repeated,"duplicate keys");
    if(lower) {
        // Private samples stay in memory. Save only 50 ms energy and peak readings.
        std::ofstream energy(out/(name+".meter"));
        for(size_t i=0;i<audio.size();i+=4410) {
            double sum=0; int peak=0;
            for(size_t j=i;j<i+4410;++j) {
                int a=audio[j];
                sum+=double(a)*a; peak=std::max(peak,std::abs(a));
            }
            energy<<sum/4410<<' '<<peak<<'\n';
        }
        citysound::close();
        return;
    }
    std::ofstream wav(out/(name+".wav"),std::ios::binary);
    constexpr uint32_t size=ticks*frames*4;
    const uint32_t header[]={0x46464952,size+36,0x45564157,0x20746d66,16,131073,m::kRate,m::kRate*4,1048580,0x61746164,size};
    wav.write(reinterpret_cast<const char*>(header),sizeof header);
    wav.write(reinterpret_cast<const char*>(audio.data()),size);
    require(bool(wav)&&bool(log),"write");
    citysound::close();
}
void render(fs::path out) {
    std::ifstream paths(out/"paths.txt");
    std::string root,library,patch,generated,why;
    std::getline(paths,root); std::getline(paths,library); std::getline(paths,patch); std::getline(paths,generated);
    auto load=[&](const std::string& name,bool wav=false) {
        fs::path p=fs::path(patch)/name;
        return read(!patch.empty()&&fs::exists(p)?p:fs::path(wav?library:root)/name);
    };
    m::Bank bank;
    for(std::string name:{"city","footsteps","rewind","fight","joy","venice","ropeway","cry","street"}) {
        auto data=load(name+".snd");
        auto* p=data.data(); size_t n=data.size();
        bool ok=name=="city"?bank.load(p,n,why):name=="footsteps"||name=="rewind"?bank.footsteps(p,n,why,name=="rewind"):
            name=="fight"?bank.fight(p,n,why):name=="joy"?bank.joy(p,n,why):name=="cry"?bank.cries(p,n,why):
            name=="street"?bank.street(data):bank.tale(p,n,why);
        require(ok,name+" "+why);
    }
    sound::Bank home;
    auto text=read("laras_home/sounds/home.sound");
    sound::Bank all;
    sound::parse(std::string(text.begin(),text.end()),"home.sound",all);
    for (std::string name:{"museum_pivot","museum_lay"}) {
        for(auto& e:all.entries) if(e.id==name) {
            sound::Clip c;
            require(sound::decode_wav(load(name+"_a.wav",true),c,why),why);
            e.clips.push_back(std::move(c));
            home.entries.push_back(std::move(e));
        }
    }
    require(home.entries.size()==2,"museum cues");
    home.spaces=all.spaces;
    for(auto& e:all.entries) if(e.id=="country") {
        sound::Clip c;
        require(sound::decode_wav(read(fs::path(generated.empty()?library:generated)/"wind.wav"),c,why),why);
        e.clips.push_back(std::move(c));
        home.entries.push_back(std::move(e));
    }
    require(home.entries.size()==3,"Home fallback");
    require(file.load((fs::path(root)/"city.trc").c_str(),why),why);
    require(cityphys::load(section,why),why);
    contacts(bank,out);
    hum_audio::bind(bank);
    for(int k=0;k<10;++k) for(int night=0;night<2;++night) walk(k,night,bank,home,out);
    m::Bank lower;
    auto deep=read(fs::path(root)/"deep.snd");
    require(lower.load(deep.data(),deep.size(),why),why);
    for(int night=0;night<2;++night) walk(6,night,bank,home,out,&lower);
    cityphys::close();
}
}
namespace trmod {
void log(const char*,...) {}
namespace city {
const void* section(const char* tag,size_t& n) { return ::file.get<uint8_t>(tag,n); }
unsigned people_look(const char*,uint32_t k) { return k%32767; }
uint16_t people_wears(unsigned,uint32_t k) { return uint16_t(k); }
float people_pace(unsigned,Act,Manner,uint8_t) { return 1.35f; }
}
}
int main(int argc,char** argv) {
    try {
        bool ok=once();
        if(argc==2) render(argv[1]);
        return !ok;
    } catch(const std::exception& e) { fprintf(stderr,"%s\n",e.what()); return 1; }
}
