// Included in city_rooms.cpp inside ices. The mouse keeps both of its angles.
bool rehearsal=false;
const char* const words[]={"That's the second moon today.","She never took the stairs.","Fourteen. I used to hang their coats there."};
const wchar_t* const korean[]={L"\uc624\ub298 \ubc8c\uc368 \ub450 \ubc88\uc9f8 \ub2ec\uc774\ub124.",L"\uadf8\ubd84\uc740 \uacc4\ub2e8\uc744 \uc4f0\uc2e0 \uc801\uc774 \uc5c6\uc5b4.",L"14\ubc88. \uac70\uae30 \uc190\ub2d8\ub4e4 \uc678\ud22c\ub97c \uac78\uc5b4 \ub450\uace4 \ud588\uc9c0."};
int talking=0, caption=0;
uint32_t voice=0;
void speak(const House& h,int n) {
    const auto key=speech::key("bassi",words[n]);
    const auto p=outside(h,{-2.19f,1.5f,-2.6f});
    const float at_[]={p.x+kX0,kY0-p.y,p.z+kZ0};
    voice=speech::say(key,at_,speech::Face);
    caption=n;
    talking=(std::max)(int(36+strlen(words[n])*2),speech::length_ms(key)*30/1000+12);
}
void help(Person& p,const Room& r) {
    const auto& t=parlour::stage;
    const bool reach=t.rescue || t.act==4;
    const uint8_t pose=reach ? ActServe : ActHandsOn;
    p.before=p.now.act=p.was.act=pose;
    p.was.yaw=p.now.yaw=street_yaw(*r.house,kPi*.5f);
    if (reach) {
        p.now.since=t.rescue ? (51-t.rescue)/30.f : t.turn*1.45f;
        p.was.since=(std::max)(0.f,p.now.since-kTick);
    }
}
bool offered() { return rehearsal || (venice::is(venice::Tray) && !venice::has(venice::Stage)); }
void begin() {
    if (holding) { palm::hold({},0); holding=false; }
    { const std::lock_guard<std::mutex> lock(parlour::gate); parlour::picture.visible=false; }
    for(const auto* text:words) speech::ready(speech::key("bassi",text));
    parlour::pad={};
    parlour::stage.start();
    parlour::playing=true;
    g.offered.clear();
    g.offer=-1;
}
void end() {
    if (voice) speech::stop(voice,100);
    voice=0; talking=0;
    parlour::stage.leave();
    parlour::playing=false;
    g.pressed=true;
    if (parlour::stage.finished) rehearsal=false;
}
static moves::Move ours() { return moves::ThreadPull; }
void hands(uint8_t* it,const Room& r,const parlour::Stage& t) {
    const auto& h=*r.house;
    auto p=outside(h,{-.85f,0,-2.6f});
    moves::Want w;
    w.move=ours();
    const float pull=t.line[t.chosen].pull;
    w.phase=.1f+.8f*pull;
    w.pitch=.12f;
    w.stand=true;
    w.yaw=street_yaw(h,-kPi*.5f);
    w.ground=kY0-p.y;
    w.body[0]=p.x+kX0; w.body[1]=w.ground-392; w.body[2]=p.z+kZ0;
    w.held=3;
    for (int i=0;i<2;++i) {
        V3 touch=i ? V3{-1.286f,1+t.grip(t.chosen),-2.6f-(t.hand-1)*.079f} :
                     V3{-1.226f,1.032f,-2.37f};
        if (t.linked) touch=i ? V3{-1.286f,1+t.grip(1),-2.60f} : V3{-1.286f,1+t.grip(0),-2.521f};
        if (t.act==4) touch={-1.226f,1.032f,i?-2.83f:-2.37f};
        const auto goal=outside(h,touch);
        w.hand[i][0]=goal.x+kX0; w.hand[i][1]=kY0-goal.y; w.hand[i][2]=goal.z+kZ0;
    }
    moves::want(w);
    at<int32_t>(it,tr1::ITEM_POS_X)=int32_t(std::lround(w.body[0]));
    at<int32_t>(it,tr1::ITEM_POS_Z)=int32_t(std::lround(w.body[2]));
    at<int16_t>(it,tr1::ITEM_ROT_Y)=int16_t(w.yaw*10430.378f);
    at<int16_t>(it,tr1::ITEM_SPEED)=0;
    at<int16_t>(it,tr1::ITEM_GOAL)=tr1::AS_STOP;
}
bool play(uint8_t* it) {
    auto& t=parlour::stage;
    const bool inside=g.here>=0 && here(g.room[g.here]) && std::fabs(g.lara.y)<.46f &&
                      std::hypot(g.lara.x+.85f,g.lara.z+2.6f)<1.35f;
    if (parlour::trial>0) {
        --parlour::trial;
        if (inside && !bench::busy()) {
            rehearsal=true;
            if (parlour::command || t.finished) t={};
            if (parlour::command) t.next(parlour::command);
            parlour::trial=0;
            begin();
        }
    }
    if (!t.active) return false;
    if (!inside || (!offered() && !t.finished) || at<int16_t>(it,tr1::ITEM_HITPOINTS)<=0 ||
        at<int16_t>(tr1::lara_info(),tr1::INFO_GUN_STATUS) || input_gate_active() || quest_scene_on()) {
        end(); return false;
    }
    const auto& h=g.room[g.here];
    const auto pad=parlour::pad;
    unsigned bits=pad.bits;
    if (!cfg_testing()) {
        if (keys::down(keys::Use)) bits|=64;
        if (keys::down(keys::Left)) bits|=4;
        if (keys::down(keys::Right)) bits|=8;
        if (keys::down(keys::Up)) bits|=1;
    }
    auto key=parlour::controls(bits,pad.x,pad.y,!cfg_testing() && keys::down(keys::Back));
    if (key.leave && !cfg_testing()) keys::taken();
    const bool done=t.finished;
    const int act=t.act;
    const auto sound=t.step(key);
    if (talking) --talking;
    if (sound==parlour::Plop && act==1) speak(*h.house,0);
    if (act==2 && t.act==3) speak(*h.house,1);
    if (sound==parlour::Bow) speak(*h.house,2);
    if (!t.active || (done && key.pull && t.released)) { end(); return true; }
    if (done && !key.pull) t.released=true;
    if (sound!=parlour::Quiet && sound!=parlour::Drip) {
        const auto p=outside(*h.house,{-1.56f,1.14f,-2.6f});
        const float ear[]={p.x,p.y,p.z};
        static const char* const cue[]={"","bassi_line","bassi_dip","bassi_catch","","shop_bell"};
        static const char* const old[]={"","brush_wool","tea_sip","mug_down","tea_sip","shop_bell"};
        if (!citysound::play(cue[sound],ear,.54f)) citysound::play(old[sound],ear,.37f);
    }
    if (sound==parlour::Bow) {
        t.released=false;
        venice::happened(venice::Stage);
    }
    hands(it,h,t);
    actkey::within(actkey::Thing);
    return true;
}
void hints(Shared& s) {
    const auto& t=parlour::stage;
    auto word=[&](const wchar_t* a,const wchar_t* b){ return s.ko?b:a; };
    if (talking) {
        const char* a=words[caption];
        s.line=s.ko ? std::wstring(korean[caption]) : std::wstring(a,a+strlen(a));
        s.line_left=talking/30.f;
    }
    if (t.act==4) {
        if (!t.finished) return;
        s.hint.push_back({L"{back}",word(L"Under box fourteen",L"14\ubc88 \ud2b9\ubcc4\uc11d \uc544\ub798")});
        return;
    }
    static const wchar_t* const en[][3]={{L"Curtain",L"Moon",L"Balance"},{L"Trap",L"Lift",L"Catch"},{L"Outlet",L"Inner gate",L"Water"}};
    static const wchar_t* const ko_[][3]={{L"\ub9c9",L"\ub2ec",L"\uade0\ud615\ucd94"},{L"\ub367\ubb38",L"\uc2b9\uac15\uae30",L"\uac78\uc1e0"},{L"\ubc30\uc218\ubb38",L"\uc548\ucabd \uc218\ubb38",L"\ubb3c"}};
    s.hint.push_back({L"{leftright}",(s.ko?ko_:en)[t.act-1][t.chosen]});
    s.hint.push_back({L"{use}",word(L"Pull",L"\ub2f9\uae30\uae30")});
    s.hint.push_back({L"{up}{use}",word(L"Ease",L"\ub2a6\ucd94\uae30")});
    s.hint.push_back({L"{back}",word(L"Leave",L"\uadf8\ub9cc\ub450\uae30")});
    if (talking) return;
    const wchar_t* note=nullptr;
    if (t.rescue) note=word(L"A lemon moon. Now with water.",L"\ub808\ubaac \ub2ec\uc5d0 \ubb3c\uae4c\uc9c0 \ud0d4\ub2e4.");
    else if (t.mistake==2) note=word(L"The fork is halfway down.",L"\ubc1b\uce68\uc740 \uc911\uac04\uc5d0 \uc788\ub2e4.");
    else if (t.mistake==3 || t.mistake==4) note=word(L"The boards are taking her weight.",L"\uc544\uc9c1 \ub9c8\ub8fb\uc7a5\uc774 \ubb34\uac8c\ub97c \ubc1b\uce58\uace0 \uc788\ub2e4.");
    else if (t.mistake==5) note=word(L"No pin. Keep hold between ropes.",L"\uace0\uc815\ud540\uc774 \uc5c6\ub2e4. \uc904\uc744 \ubc14\uafc0 \ub54c \uc190\uc744 \ub193\uc9c0 \ub9d0\uc790.");
    else if (t.mistake==6) note=word(L"The wafer is still stiff.",L"\uc6e8\uc774\ud37c\uac00 \uc544\uc9c1 \ub2e8\ub2e8\ud558\ub2e4.");
    else if (t.act==1) note=word(L"I    Moonrise",L"1\ub9c9    \ub2ec\uc774 \ub728\ub2e4");
    else if (t.act==2) note=word(L"II    The vanishing lady",L"2\ub9c9    \uc0ac\ub77c\uc9c4 \uc5ec\uc778");
    else note=word(L"III    Below the boards",L"3\ub9c9    \ubb34\ub300 \uc544\ub798");
    s.line=note;
    s.line_left=1;
}
bool orbit(const House& h,int* x,int* y,int* z,int* tx,int* ty,int* tz) {
    if (!parlour::stage.active) return false;
    auto centre=outside(h,{-1.56f,1.19f,-2.60f});
    const float dx=float(*x-*tx),dy=float(*y-*ty),dz=float(*z-*tz);
    const float d=std::hypot(dx,dy,dz);
    if (d<1) return false;
    const float scale=(std::min)(.61f*M/d,dy>0?.16f*M/dy:1e6f);
    *tx=int(std::lround(kX0+centre.x)); *ty=int(std::lround(kY0-centre.y)); *tz=int(std::lround(kZ0+centre.z));
    *x=*tx+int(std::lround(dx*scale)); *y=*ty+int(std::lround(dy*scale)); *z=*tz+int(std::lround(dz*scale));
    return true;
}
