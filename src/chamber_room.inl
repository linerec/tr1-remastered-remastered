// Inside city_rooms.cpp, under the room gate. Only the moving fittings
// cross to the town renderer. No camera requests.
namespace lowe {
using chamber::Run;
chamber::Book book;
Run visit;
bool visiting=false, rehearsal=false, loaded=false, warned=false, dirty=false;
std::wstring file;
int retry=0;
uint32_t voice=0;
bool here(const Room& r) { return !strncmp(r.plan->name,"lowe",16); }
bool guest() { return rig::visiting(rig::Sick) && (!quest_flag("rig_school") || quest_flag("rig_up")); }
bool sick() { return (rig::is(rig::Sick) || rig::visiting(rig::Sick)) && !rig::has(rig::Up); }
Run& run() { return visiting ? visit : book.run; }
void warn() {
    if (warned) return;
    warned=true;
    tell(ko()?L"\uc7a0\uc218 \ud559\uad50 \uae30\ub85d\uc744 \uc800\uc7a5\ud560 \uc218 \uc5c6\uc2b5\ub2c8\ub2e4.":L"Cannot save the diving school log.");
}
void load() {
    if (loaded) return;
    loaded=true;
    if (cfg_testing()) return;
    wchar_t root[MAX_PATH];
    DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH);
    if (!n || n>=MAX_PATH-24 || kept::second()) { warn(); return; }
    std::wstring dir=std::wstring(root)+L"\\TRR";
    if (!CreateDirectoryW(dir.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS) { warn(); return; }
    file=dir+L"\\Lowe.bin";
    std::vector<uint8_t> bytes;
    int was=0;
    auto found=kept::read(file,bytes,4096,chamber::Book::inspect,&was);
    if (found==kept::NotOurs || was==2) { file.clear(); warn(); return; }
    if (found==kept::Good) {
        std::memcpy(&book,bytes.data(),sizeof book);
        if (was) tell(ko()?L"\uc774\uc804 \uc7a0\uc218 \ud559\uad50 \uae30\ub85d\uc744 \ubcf5\uad6c\ud588\uc2b5\ub2c8\ub2e4.":L"Recovered the previous diving school log.");
    }
}
void save() {
    if (file.empty()) return;
    book.check=book.sum();
    dirty=!kept::write(file,&book,sizeof book);
    if (dirty) { warn(); retry=150; }
}
bool evening() { return g.scene.hour>=18 && year::today()!=book.evening; }
bool show(const Use& u) {
    if (!strncmp(u.name,"low_",4)) {
        if (chamber::playing) return false;
        if (!strcmp(u.name,"low_air")) return (sick() || rig::has(rig::Up)) && g.lara.z> -3.32f;
        if (!strcmp(u.name,"low_tale")) return rig::has(rig::Up) && !sick() && evening();
    }
    return true;
}
int speak(const Room& r,int n) {
    const auto& l=chamber::lines[n];
    const auto key=speech::key(l.who,l.english);
    const bool hers=!strcmp(l.who,"lara");
    const auto p=outside(*r.house,hers ? V3{-.4f,1.27f,-2.83f} : V3{1.08f,1.28f,-3.31f});
    const float at_[]={p.x+kX0,kY0-p.y,p.z+kZ0};
    voice=speech::say(key,at_,speech::Face);
    int time=(std::max)(34+int(strlen(l.english))*2,speech::length_ms(key)*30/1000+8);
    tell(ko() ? std::wstring(l.korean) : std::wstring(l.english,l.english+strlen(l.english)),time/30.f);
    return (std::min)(time,18000);
}
void leave() {
    if (!chamber::playing.exchange(false)) return;
    if (voice) speech::stop(voice,80);
    voice=0;
    if (!visiting) save();
    rehearsal=false;
    g.pressed=true;
    rig::stop=0;
}
void begin(const Room& r,bool test) {
    visiting=test || guest();
    rehearsal=test;
    Run& a=run();
    if (!test && (a.phase==chamber::Out || a.dummy!=int(!sick()))) {
        a=Run{};
        a.dummy=!sick();
    }
    a.pressed=1;
    chamber::axis=0; chamber::keysDown=0;
    chamber::playing=true;
    g.offered.clear(); g.offer=-1;
    if (!a.ticks && !a.dummy && (visiting || !quest_flag("rig_valves_told"))) speak(r,24);
    if (a.phase==chamber::Reply && (!a.speaking || a.choice!=a.lead() || visiting))
        a.left=speak(r,a.detail*6+a.choice*2+a.speaking);
}
void take(const Room& r,const Use& u) {
    load();
    if (!strcmp(u.name,"low_air")) begin(r,false);
    if (!strcmp(u.name,"low_tale") && evening()) {
        speak(r,32+book.story);
        book.story=(book.story+1)%4; book.evening=year::today(); save();
    }
    if (!strcmp(u.name,"low_book")) {
        if (!book.drills) tell(ko()?L"\ub9c8\uc9c0\ub9c9 \uc218\uc5c5\uc740 1986\ub144. \ub2e4\uc74c \uc7a5\uc740 \ube44\uc5b4 \uc788\ub2e4.":L"Last class, 1986. The next page is blank.");
        else {
            wchar_t text[128];
            swprintf_s(text,ko()?L"\ucd5c\uace0 %02d:%02d.%d     \ucd5c\uadfc %02d:%02d.%d":L"Best %02d:%02d.%d     Last %02d:%02d.%d",
                book.best/1800,book.best/30%60,book.best/3%10,book.last/1800,book.last/30%60,book.last/3%10);
            tell(text);
        }
    }
}
// Named lodgers use the same bodies and collision as regular customers.
// Until the seal opens there is only a shadow of Will behind the acrylic.
void crew(Room& r) {
    load();
    if (dirty && --retry<=0) save();
    if (book.run.phase==chamber::Out && !book.run.dummy && sick() && !guest() && !rig::has(rig::Up))
        rig::happened(rig::Up);
    bool patient=(sick() || rehearsal) && run().phase!=chamber::Out && !run().dummy;
    bool released=rig::has(rig::Up) && !patient && !quest_flag("rig_pier");
    r.guests.resize(patient ? 3 : released ? 4 : rig::has(rig::Up) ? 1 : 0);
    for (int i=0;i<int(r.guests.size());++i) {
        Guest& e=r.guests[i];
        const char* kinds[]={"oldman","woman","doctor","man"};
        const V3 places[]={{.86f,0,-2.87f},{-1.61f,0,-1.18f},{2.35f,0,-2.20f},{-2.52f,0,-3.69f}};
        const float yaw[]={kPi,2.18f,-2.13f,1.06f};
        e.id=0x42000000u+uint32_t(i); e.lodger=true; e.phase=Settled;
        e.look=uint16_t(people_look(kinds[i],1997u-(i==0?71:i==1?44:i==2?52:39)));
        e.p=e.was=places[i]; e.wyaw=e.yaw=yaw[i];
        e.wsince=e.since;
        e.since+=kTick;
        uint8_t pose=i==0 ? (patient ? (run().phase==chamber::Travel ? ActHigh : ActListenDoor) : ActTalkRelaxed) :
                     i==1 ? ActListen : i==2 ? ActThink : ActStand;
        act(e,pose);
        if (!i && pose==ActListenDoor && e.since>2) e.since=1;
    }
}
void faces(Person& person,const Guest& e) {
    auto& p=person.now;
    switch (e.id-0x42000000u) {
    case 0:
        p.manner=MannerOld; p.mien=MienThought;
        if (p.act!=ActHigh) p.sway[0]=int8_t(3*std::sin(float(g.steps%600)*1.7f));
        break;
    case 1: p.mien=MienFear; break;
    case 2: p.manner=MannerTired; p.mien=MienTired; break;
    default: p.mien=MienPain; break;
    }
    p.felt=204;
    person.was.mien=p.mien; person.before_manner=person.was.manner=p.manner;
}
// Trial states never write a book or set a quest mark.
void trial(const Room& r) {
    leave();
    auto& a=visit;
    a=Run{};
    int n=chamber::part;
    if (n==12) a.dummy=1;
    if (n==1 || n==2 || n==13) {
        a.phase=chamber::Travel; a.depth=7;
        if (n==2) a.ears=64;
        if (n==13) a.slow=310;
    }
    if ((n>=3 && n<=11) || n==14) {
        a.depth=n<=5 || n==14 ? 18.f : n<8 ? 14.f : n==8 ? 9.f : n==9 ? 4.f : 0.f;
        a.detail=n==3 || n==14 ? 0 : n==4 ? 1 : n<=8 ? 2 : 3;
        a.stop=n<=4 || n==14 ? 0 : n<=8 ? 1 : 2;
        a.phase=n==5 ? chamber::Signal : n==6 || n==9 ? chamber::Travel :
                n==7 ? chamber::Ease : n==11 ? chamber::Out : n==14 ? chamber::Reply : chamber::Ask;
        if (n==7) { a.back=16; a.mist=1; }
        if (n==14) { a.speaking=1; a.choice=a.lead(); a.left=120; }
    }
    a.needle=a.depth;
    a.ticks=1800;
    chamber::trial=0;
    begin(r,true);
}
void hands(uint8_t* item,const House& h,const Run& a) {
    moves::Want w;
    const auto p=outside(h,{-.4f,.562f,-2.83f});
    w.move=moves::SitIdle;
    w.yaw=street_yaw(h,kPi);
    w.body[0]=p.x+kX0; w.body[1]=kY0-p.y; w.body[2]=p.z+kZ0;
    w.held=3;
    for (int i=0;i<2;++i) {
        const float t=chamber::angle(i,i ? a.air : a.drain);
        V3 grip={(i?-.09f:-.71f)+.132f*std::sin(t),1.06f+.132f*std::cos(t),-3.29f};
        if (i && a.palm) grip={-.159f,1.323f,-3.391f};
        const auto q=outside(h,grip);
        w.hand[i][0]=q.x+kX0; w.hand[i][1]=kY0-q.y; w.hand[i][2]=q.z+kZ0;
    }
    moves::want(w);
    at<int32_t>(item,tr1::ITEM_POS_X)=int32_t(std::lround(w.body[0]));
    at<int32_t>(item,tr1::ITEM_POS_Z)=int32_t(std::lround(w.body[2]));
    at<int16_t>(item,tr1::ITEM_ROT_Y)=int16_t(w.yaw*10430.378f);
    at<int16_t>(item,tr1::ITEM_SPEED)=0;
    at<int16_t>(item,tr1::ITEM_GOAL)=tr1::AS_STOP;
}

bool mainReply(const Run& a) {
    return !visiting && !a.dummy && a.phase==chamber::Reply && a.speaking &&
           a.choice==a.lead() && quest_flag("rig_school");
}
bool play(uint8_t* item) {
    bool near_=g.here>=0 && here(g.room[g.here]) && std::fabs(g.lara.y)<.35f &&
               std::hypot(g.lara.x+.4f,g.lara.z+2.83f)<1.49f;
    if (chamber::trial>0) {
        --chamber::trial;
        if (near_) trial(g.room[g.here]);
    }
    if (!chamber::playing) return false;
    auto& a=run();
    if (!near_ || (!rehearsal && (a.dummy ? !rig::has(rig::Up) : !sick())) || at<int16_t>(item,tr1::ITEM_HITPOINTS)<=0 ||
        at<int16_t>(tr1::lara_info(),tr1::INFO_GUN_STATUS)) { leave(); return false; }
    const auto& r=g.room[g.here];
    bool back=false;
    auto k=chamber::controls(back);
    if (back) { if (!cfg_testing()) keys::taken(); leave(); return true; }
    hands(item,*r.house,a);
    actkey::within(actkey::Thing);
    const char* told[]={"rig_told_1","rig_told_2","rig_told_3","rig_told_4"};
    // A story exchange owns its own action key. If the quest is absent a
    // visitor hears the shorter exchange here, and can still finish.
    if (mainReply(a)) rig::stop=a.detail+1;
    if (quest_scene_on() || input_gate_active()) { a.pressed=1; return true; }
    if (mainReply(a) && quest_flag(told[a.detail])) a.left=1;
    else if (mainReply(a) && a.age<15) k.action=false;
    const int before=a.phase;
    auto sound=a.step(k);
    if (sound==chamber::Question) {
        int n=a.detail*6+a.choice*2;
        const auto& reply=chamber::lines[n+1];
        speech::ready(speech::key(reply.who,reply.english));
        a.left=speak(r,n);
    }
    if (sound==chamber::Answer) {
        if (mainReply(a)) {
            rig::stop=a.detail+1;
            a.left=18; a.age=0;
        } else a.left=speak(r,a.detail*6+a.choice*2+1);
    }
    if (mainReply(a) && a.age==15 && !quest_flag(told[a.detail]))
        a.left=speak(r,a.detail*6+a.choice*2+1)+1;
    if (!a.dummy) {
        if (sound==chamber::Bang) speak(r,26);
        if (sound==chamber::Fog) speak(r,27);
        if (sound==chamber::Drowsy) speak(r,28);
        if (sound==chamber::Repeat) speak(r,29);
        if (before==chamber::Signal && a.phase==chamber::Travel && !a.stop) speak(r,25);
    }
    const char* cue=sound==chamber::Inside?"low_steel":sound==chamber::Outside?"low_reply":
        sound==chamber::Bang?"low_pain":sound==chamber::Fog?"low_mist":sound==chamber::Bell?"low_free":nullptr;
    if (cue) {
        auto p=outside(*r.house,{sound==chamber::Outside?-.15f:1.18f,1.24f,-3.36f});
        float ear[]={p.x,p.y,p.z};
        if (!citysound::play(cue,ear,.77f)) citysound::play(sound==chamber::Fog?"bassi_dip":"room_latch",ear,.62f);
    }
    if (!visiting && (a.phase!=before || sound==chamber::Answer || !(a.ticks%300)) && a.phase!=chamber::Out) save();
    if (a.phase==chamber::Out && (!rehearsal || chamber::part!=11)) {
        bool rescue=!a.dummy, preview=rehearsal;
        if (!visiting) book.finish();
        leave();
        if (rescue) {
            if (visiting || !quest_flag("rig_school")) speak(r,30+int(a.faults>0));
            if (!preview) rig::happened(rig::Up);
        }
    }
    return true;
}
void picture(const Room& r,int index,Shared& s) {
    auto& a=run();
    chamber::Picture p;
    p.set=true; p.patient=(sick() || rehearsal) && !a.dummy && a.phase!=chamber::Out;
    p.seated=chamber::playing;
    p.run=a; p.lamps=r.lamps;
    for (int i=0;i<3;++i) p.origin[i]=r.house->o[i];
    p.c=r.house->along[0]; p.s=r.house->along[1];
    chamber::publish(p);
    int id=chamber::slate(a,p.seated,ko(),mainReply(a));
    if (id>=0) s.screens.push_back({index,id,{.015f,1.326f,-3.365f},{.668f,0,0},{0,.539f,0},0,0,1,1,.38f});
    id=chamber::logbook(book.best,book.last,book.drills,ko());
    if (id>=0) s.screens.push_back({index,id,{3.738f,1.152f,-1.94f},{0,0,1.10f},{0,.786f,0},0,0,1,1,.18f});
}
template<class Loop> void hiss(Loop loop,const citymix::Bank& bank) {
    if (!chamber::playing) return;
    const auto& a=run();
    loop(bank.find("low_in")>=0?"low_in":"bassi_flow",7,.68f*a.air,-.09f,-3.29f);
    loop(bank.find("low_out")>=0?"low_out":"bassi_flow",8,.82f*a.drain,-.71f,-3.29f);
}
}
