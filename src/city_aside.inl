// What somebody of Kingsmere says of his own accord as he meets Lara: "Excuse me, are you ...", and thanks when she has written her
// name down. Shown as any line overheard in the street is. Inside quest.cpp, after city_talk.inl; simulation thread only.
// Who, when and with what gesture is city_mind_play's business; here it only waits until nothing else has the stage.
namespace cityAside {
struct State { uint32_t who=~0u; std::wstring text; int now=0,from=0,until=0; bool car=false, street=false; };           // car: of her open car, called after it
State s;
void drop(){
    if(s.who==~0u)return;
    if(!wcscmp(g_ui.ambient,s.text.c_str())){g_ui.ambient[0]=g_ui.resident[0]=0;ui_dirty();}      // unless somebody else speaks by now
    s.who=~0u;
}
// For the test channel (town car drive|idle|park|horn|off): as if her open car were where she stands, or had been left there.
struct { int is=0,horn=0; float x=0,y=0,z=0; } pretend;                              // 1 parked, 2 driven slowly, 3 at rest with its engine running
void car(const std::string& how){
    if(how=="horn"){pretend.horn=20;return;}
    pretend.is=how=="drive"?2:how=="idle"?3:how=="park"?-1:0;                          // -1: a tick of driving first, so that she has just parked
    log("town: car %s",how.c_str());
}
bool pretended(city::HerCar& h,uint8_t* lara){
    if(!pretend.is)return false;
    const auto a=street_pose(lara);
    if(pretend.is!=1){pretend.x=float(a.x);pretend.y=float(a.y);pretend.z=float(a.z);}
    h.out=true;h.driven=pretend.is!=1;h.engine=h.driven;h.x=pretend.x;h.y=pretend.y;h.z=pretend.z;
    h.speed=pretend.is==2?60.f:0.f;h.she=std::hypot(h.x-float(a.x),h.z-float(a.z));
    if(pretend.is==-1)pretend.is=1;
    h.horn=pretend.horn>0;
    if(pretend.horn)--pretend.horn;
    return true;
}
// calm: nothing else goes on; free: and she is on her feet.
void tick(uint8_t* lara,bool calm,bool free){
    ++s.now;
    const bool rides=calm && !free && city::life_car_driven();
    if(!cityTalk::book()){drop();return;}
    const auto a=street_pose(lara);
    const auto near_=[&](uint32_t who,float reach=3300){       // 17000: called after her; and whoever is up may walk off a little
        city::Chat c;
        c.citizen=who;
        return city::life_whereabouts(c) && std::hypot(c.x-a.x,c.z-a.z)<reach && std::fabs(c.y-a.y)<900;
    };
    if(s.who!=~0u && (s.street ? (!calm || s.now>=s.until) : (!(free || (rides && s.car)) || s.now>=s.until || !near_(s.who,17000))))drop();
    mindplay::Said said;
    const bool own=calm && mindplay::says(said) && (said.description || (free && near_(said.who,said.loud?17000.f:3300.f)));
    // THOUGHT: or they have touched in passing (city::life_touched). It is taken off in any case: a late "sorry" is none.
    uint32_t bumped=~0u;
    std::wstring words;
    bool of_car=false;
    const bool stage=!cityTalk::busy() && !g_ui.ambient[0] && !g_ui.town.mode;
    if(!own){
        if(!free || !stage)city::life_touched(~0u,city::Bump::By,0);
        if(!(free || rides) || !stage)return;
        if(!(free && city::life_touch_word(bumped,words,cityTalk::korean()) && near_(bumped))){
            if(!city::life_car_word(bumped,words,cityTalk::korean()))return;
            of_car=true;
        }
        said.who=bumped;said.text=words;
    }
    // His own second sentence may take the place of the first; into anybody else's he does not break.
    const bool mine=s.who==said.who && s.now>s.from+75;
    if(!mine && !said.first && (cityTalk::busy() || g_ui.ambient[0] || g_ui.town.mode))return;
    const auto whole=said.description?std::wstring(said.description):cityTalk::label(said.who);                  // his name only if she knows it
    s.who=said.who;
    s.car=of_car;s.street=said.description!=nullptr;
    s.from=s.now;
    s.until=s.now+75+int(said.text.size())*(cityTalk::korean()?4:2);
    set_wstr(g_ui.resident,48,whole);
    set_wstr(g_ui.ambient,192,said.text);
    s.text=g_ui.ambient;
    if(s.street){
        s.until=s.now+40+int(said.english?wcslen(said.english):0);
#ifdef QUEST_SPEECH
        char bytes[512];
        if(said.voice && WideCharToMultiByte(CP_UTF8,0,said.english,-1,bytes,sizeof bytes,nullptr,nullptr)){
            const auto key=speech::key(said.voice,bytes);
            const int ms=speech::length_ms(key);
            city::Chat c{};c.citizen=said.who;
            if(ms>0 && city::life_whereabouts(c)){
                const float at[]={c.x,c.y-640.f,c.z};
                speech::say(key,at,speech::Face);
                s.until=(std::max)(s.until,s.now+(ms*30+999)/1000+5);
            }
        }
#endif
    } else if(own)s.until=(std::max)(s.until,s.now+cityTalk::train_voice(said.who,s.text));
    ui_dirty();
    if(own)mindplay::said(float(s.until-s.now)/30.f);
    if(cfg_testing())log("city: k%05u says to her: %u letters",said.who,unsigned(said.text.size()));
}
} // namespace cityAside
