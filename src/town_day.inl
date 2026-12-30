// Game thread only. A resident's notes survive the companion being closed.
namespace life { std::wstring displayName(int i); }
namespace borough {
#include "town_store.inl"
struct Card {
    town::Slot today{};
    int stop=0,until=0,phase=0,trip=0,shakenUntil=0;
    int tripHomeX=0,tripHomeZ=0,doorFlags=0;
    bool indoors=false,checkedIn=false;
};
struct Tag { const char* name;int style;const wchar_t* ko; };
Tag tag(const Npc& d){
    static const std::map<std::string,Tag> names{
#include "../build/resident_names.inc"
    };
    auto it=names.find(d.id);
    return it==names.end()?Tag{"Local",daily::Transport,L"\uc8fc\ubbfc"}:it->second;
}
struct Town {
    int ticks=0;
    uint32_t serial=0;
    Card people[street::capacity]{};
    residents::HeardLine lines[residents::history]{};
    int expiry[3]{};
};
Town day;
bool inside(int i){return i>=0 && i<street::capacity && day.people[i].indoors;}
bool shaken(int i){
    return i>=0 && i<street::capacity && day.ticks<day.people[i].shakenUntil;
}
bool doorwayClear(int i,uint8_t* player){
    const auto p=street_pose(item_at(i));
    auto close=[&](uint8_t* it){
        const auto q=street_pose(it);
        return std::fabs(p.y-q.y)<640 && std::hypot(q.x-p.x,q.z-p.z)<590;
    };
    if(close(player))return false;
    for(const auto& r:g_npc)if(r.item>=0 && i!=r.item && !grounded_npc(r.item) && close(item_at(r.item)))return false;
    return true;
}
void restore(int i){
    auto& c=day.people[i];
    auto& f=at<uint16_t>(item_at(i),tr1::ITEM_FLAGS);
    f=uint16_t((f & ~tr1::ITEM_STATUS_MASK)|c.doorFlags);
    c.indoors=false;
}
weather::Track tracks[street::lastCar - street::firstCar + 1];
void vehicle_lamps(){
    const auto& s=street::state();
    if(g_sess.level!=0 || !s.ready)return;
    weather::Fleet lights{};
    if (veh_rt::publish_weather_fleet(lights)) return;
    if(!s.cabinBytes)return;
    for(int i=street::firstCar;i<=street::lastCar && lights.count < weather::capacity;++i){
        auto& track=tracks[i-street::firstCar];
        auto it=item_at(i);
        const int model=at<int16_t>(it,tr1::ITEM_OBJECT);
        if(!street::trafficModel(model) || (s.parked[i] && s.active!=i) || at<int16_t>(it,tr1::ITEM_ROOM)<0){
            track={};
            continue;
        }
        const auto p=street_pose(it);
        auto c=track.update(model,p.x,p.y,p.z,p.yaw);
        c.item_idx=static_cast<int16_t>(i);
        lights.car[lights.count++]=c;
    }
    weather::channel().publish(lights);
}
void reset(bool sameLevel){
    for(auto& track:tracks)track={};
    weather::channel().publish({});
    weather::override_mode().store(weather::Mode::Auto);
    journal::reset();
    if(sameLevel)for(int i=0;i<street::capacity;++i)if(inside(i))restore(i);
    static_assert(std::is_trivially_copyable<Town>::value,"plain clock state");
    std::memset(&day,0,sizeof(day));
    daylight::publish(0);
    for(auto& h:g_ui.heard)h={};
    ui_dirty();
}
void begin(uint8_t* lara){
    if(g_sess.level!=0 || !street::state().ready)return;
    const bool start=!day.ticks;
    if(start){
        journal::load();
        day.ticks=int(journal::clock()-480)*90;
        journal::flushAt=day.ticks+150;
    }
    if(!machines::holds_clock())day.ticks+=year::step();
    day.ticks+=year::leap();
    year::tick(day.ticks);
    daylight::publish(year::show(day.ticks));
    tide::tick(year::today(),year::hour()); // JOY tide
    journal::world.minute=town::minutes(day.ticks);
    if(day.ticks>=journal::flushAt){journal::save();journal::flushAt=day.ticks+150;}
    for(int j=0;j<3;++j)if(g_ui.heard[j].serial && day.ticks>=day.expiry[j]){
        g_ui.heard[j]={};ui_dirty();
    }
    for(size_t k=0;k<g_npc.size();++k){
        int i=g_npc[k].item;
        if(!street::person(i) || g_script.npcs[k].guest)continue;      // a guest keeps no diary here
        auto& c=day.people[i];
        if(!journal::key(i))journal::bind(i,g_script.npcs[k].id);
        if(start || (day.ticks+i)%15==0)journal::update(i,lara);
        if(c.today.until==0 || day.ticks%90==0)c.today=town::schedule(day.ticks,i,tag(g_script.npcs[k]).style);
    }
}
std::wstring name(int i){
    auto personalised=life::displayName(i);
    if(!personalised.empty())return personalised;
    for(size_t k=0;k<g_npc.size();++k)
        if(g_npc[k].item==i){
            if(g_script.npcs[k].guest)return g_script.npcs[k].name;
            auto label=tag(g_script.npcs[k]);
            return !_wcsicmp(g_lang,L"ko")?std::wstring(label.ko):widen(label.name);
        }
    return L"Local";
}
bool record(int i,const std::wstring& who,const std::wstring& text){
    if(g_sess.level!=0 || !street::person(i) || inside(i) || text.empty() || g_scene.on || g_run.on ||
       g_ui.bicycle || g_ui.box || !tr1::lara_item())return false;
    auto it=item_at(i),lara=tr1::lara_item();
    auto p=street_pose(it),a=street_pose(lara);
    const float distance=std::hypot(p.x-a.x,p.z-a.z);
    if(distance>2900 || std::fabs(p.y-a.y)>420 || !spar_clear(lara,it))return false;
    // Do not print a second copy just because another speaker interjected.
    for(unsigned n=0;n<8 && n<day.serial;++n){
        const auto& recent=day.lines[(day.serial-1-n)%residents::history];
        if(town::minutes(day.ticks)-recent.minute>9)break;
        if(who==recent.name && text==recent.text)return false;
    }
    for(int k=2;k>0;--k){
        g_ui.heard[k]=g_ui.heard[k-1];
        day.expiry[k]=day.expiry[k-1];
    }
    auto& line=day.lines[day.serial%residents::history];
    line.serial=++day.serial;line.minute=town::minutes(day.ticks);
    set_wstr(line.name,48,who);
    set_wstr(line.text,192,text);
    auto& latest=g_ui.heard[0];
    latest.minute=line.minute;latest.serial=line.serial;
    set_wstr(latest.name,48,line.name);
    set_wstr(latest.text,192,line.text);
    day.expiry[0]=day.ticks+300;
    ui_dirty();
    if(cfg_testing())log("town: overheard %u item %d at %.0f",line.serial,i,distance);
    return true;
}
void incident(int i,int source,uint8_t* it,uint8_t* origin,float distance){
    if(distance>6400 || inside(i) || bodies[i].down)return;
    auto a=street_pose(origin),b=street_pose(it);
    if(std::fabs(b.y-a.y)>640)return;
    const auto rel=street::relative(b,a.x,a.z);
    bool seen=residents::sees(distance,rel.v,distance<3550 && spar_clear(it,origin));
    std::string id;
    if(seen){
        if(origin==tr1::lara_item())id="lara";
        else for(size_t k=0;k<g_npc.size();++k)if(g_npc[k].item==source){id=g_script.npcs[k].id;break;}
    }
    day.people[i].checkedIn=false;
    day.people[i].shakenUntil=day.ticks+780+(i*41)%360;
    journal::update(i,tr1::lara_item());
    if(!journal::active[i])return;
    const auto who=origin==tr1::lara_item()?neighbours::player:journal::key(source);
    if(journal::bound[i]->observe(journal::clock(),seen,who,journal::options)){
        journal::dirty=true;
        life::event(i,residents::Alarm);
        if(cfg_testing())log("town: memory %d %s %s",i,seen?"saw":"heard",id.c_str());
    }
}
} // namespace borough
