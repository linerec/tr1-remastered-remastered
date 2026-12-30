// Part of city_play.cpp. One place per object, competing for the same
// action key as doors and benches. The harbour clock is in tide_tables.h.
namespace parade {
constexpr Words plates[] = {
    {L"For Nell, who always packed a spare cup.",L"\ub298 \uc5ec\ubd84\uc758 \ucc3b\uc794\uc744 \ucc59\uae30\ub358 \ub12c\uc5d0\uac8c."},
    {L"Arthur sat here. His dog sat everywhere.",L"\uc544\uc11c\uc758 \uc790\ub9ac\ub294 \uc5ec\uae30. \uadf8 \uc9d1 \uac1c\ub294 \uc544\ubb34 \ub370\ub098."},
    {L"June and May. Sisters in all weathers.",L"\uc900\uacfc \uba54\uc774. \ube44\uac00 \uc624\ub098 \ub208\uc774 \uc624\ub098 \ud568\uaed8\uc600\ub358 \uc790\ub9e4."},
    {L"For Sid, still five minutes from a bite.",L"\uc2dc\ub4dc\uc5d0\uac8c. \uc624 \ubd84\ub9cc \ub354 \uc788\uc73c\uba74 \uc785\uc9c8\uc774 \uc62c \uac70\uc57c."},
    {L"Rose taught us the names of the ships.",L"\ubc30\ub4e4\uc758 \uc774\ub984\uc744 \uac00\ub974\uccd0 \uc900 \ub85c\uc988."},
    {L"Edie said yes here. Eventually.",L"\uc774\ub514\uac00 \uc5ec\uae30\uc11c \uccad\ud63c\uc744 \ubc1b\uc544 \uc92c\ub2e4. \ud55c\ucc38 \ub9cc\uc5d0."},
    {L"For Bill. The tide never beat him home.",L"\ubc00\ubb3c\ubcf4\ub2e4 \ub298 \ud55c\ubc1c \uba3c\uc800 \uc9d1\uc5d0 \uc624\ub358 \ube4c\uc5d0\uac8c."},
    {L"Ada kept this end for the sun.",L"\uc5d0\uc774\ub2e4\ub294 \ud587\ubcd5 \uc798 \ub4dc\ub294 \uc774\ucabd \ub05d\uc744 \uc88b\uc544\ud588\ub2e4."},
    {L"For Tom, who let the small ones go.",L"\uc791\uc740 \ubb3c\uace0\uae30\ub294 \ub193\uc544 \uc8fc\ub358 \ud1b0\uc5d0\uac8c."},
    {L"Our Nan could peel an apple in one go.",L"\uc6b0\ub9ac \ud560\uba38\ub2c8\ub294 \uc0ac\uacfc \uaecd\uc9c8\uc744 \ud55c \ubc88\uc5d0 \uae4e\uc73c\uc168\ub2e4."},
    {L"Elsie and Len. One paper, two pairs of specs.",L"\uc5d8\uc2dc\uc640 \ub80c. \uc2e0\ubb38 \ud55c \ubd80\uc5d0 \uc548\uacbd \ub450 \uac1c."},
    {L"For Dad. We've saved you the corner.",L"\uc544\ube60\uc5d0\uac8c. \ub05d\uc790\ub9ac\ub294 \uc544\ube60 \uac70\uc608\uc694."}
};
struct Telescope { int id=-1, since=0; float yaw=0, pitch=0; bool released=false; } glass;
constexpr int gateBit = 256;    // separate from menus, machines and town conversations
void stop() {
#ifdef PLAY_GAME
    if (glass.id>=0) {
        machines::hooks().lens = 1.f;
        input_gate_set(gateBit,false);
    }
#endif
    glass={};
}
void places(const File& f) {
    size_t count=0;
    const auto* rows=f.get<prom::Fixture>("PRMD",count);
    if (!rows) return;
    for (size_t i=0; i<count; ++i) {
        const auto& a=rows[i];
        if (a.kind==prom::Ices || a.kind==prom::Beacon || (a.kind==prom::Signal && a.number!=5)) continue;
        Place q{Parade,{a.x,a.y,a.z},std::cos(a.angle),std::sin(a.angle),a.kind,int(a.number)};
        if (a.kind==prom::Hut) q.p=q.at(0,0,1.47f*M);
        if (a.kind==prom::Floral) q.p=q.at(0,0,2.85f*M);
        town.add(q);
    }
}
Words label(const Place& q) {
    switch (q.seed) {
        case prom::Plate: return {L"Read the brass plate",L"\ud669\ub3d9 \uba85\ud310 \uc77d\uae30"};
        case prom::Scope: return {L"Look out to sea, 10p",L"\ub9dd\uc6d0\uacbd \ubcf4\uae30, 10\ud39c\uc2a4"};
        case prom::Signal: return {L"Press for the crossing",L"\ud6a1\ub2e8\ubcf4\ub3c4 \ubc84\ud2bc \ub204\ub974\uae30"};
        case prom::Tide: return {L"Read the tides",L"\ubb3c\ub54c\ud45c \ubcf4\uae30"};
        case prom::Hut: return {L"Knock on the hut",L"\uc624\ub450\ub9c9 \ub450\ub4dc\ub9ac\uae30"};
        case prom::Tea: return {L"Read the menu",L"\uba54\ub274 \uc77d\uae30"};
        case prom::Phone: return {L"Lift the receiver",L"\uc218\ud654\uae30 \ub4e4\uae30"};
        case prom::Post: return {L"Check the last post",L"\uc6b0\ud3b8 \uc218\uac70 \uc2dc\uac04 \ubcf4\uae30"};
        case prom::WC: return {L"Read the notice",L"\uc548\ub0b4\ubb38 \uc77d\uae30"};
        case prom::Floral: return {L"Check the time",L"\uc2dc\uac04 \ud655\uc778\ud558\uae30"};
        default: return {L"Check the lifebelt",L"\uad6c\uba85\ud658 \uc0b4\ud3b4\ubcf4\uae30"};
    }
}
void use(int i, const Place& q) {
    switch (q.seed) {
        case prom::Plate:
            if (unsigned(q.row)<12) say(plates[q.row],137);
            return;
        case prom::Tide: {
            const auto turn=tide::next(g.her.day,g.her.hour);
            const int m=turn.minute%1440;
            const float h=tide::printed(tide::now());
            std::swprintf(g.en,192,L"%.2f m. %ls water %02d.%02d, %.2f m.",h,turn.high ? L"High" : L"Low",m/60,m%60,turn.metres);
            std::swprintf(g.ko,192,L"\ud604\uc7ac %.2f m. %ls %02d\uc2dc %02d\ubd84, %.2f m.",h,turn.high ? L"\ub9cc\uc870" : L"\uac04\uc870",m/60,m%60,turn.metres);
            if (account::tables) {
                const int left=tide::next(g.her.day,g.her.hour,true).minute-int(g.her.hour*60);
                const size_t a=std::wcslen(g.en), b=std::wcslen(g.ko);
                std::swprintf(g.en+a,192-a,L" Low water in %d h %02d.",left/60,left%60);
                std::swprintf(g.ko+b,192-b,L" \uac04\uc870\uae4c\uc9c0 %d\uc2dc\uac04 %02d\ubd84.",left/60,left%60);
            }
            say({g.en,g.ko},210);
            return;
        }
        case prom::Signal:
            if (!(prom::lamps.load()&4u)) prom::button.store(true);
            sound("clank",q.p,.19f,1.5f);
            return;
        case prom::Scope: {
#ifdef PLAY_GAME
            if (!machines::pay(10)) { say({L"Ten pence short.",L"10\ud39c\uc2a4\uac00 \ud544\uc694\ud558\ub2e4."}); return; }
            input_gate_set(gateBit,true);
            int x,y;
            input_gate_mouse(&x,&y);
#endif
            glass={i,g.tick,std::atan2(q.s,-q.c),-.054f,false};
            sound("scope_brass",q.p);
            say({L"Move the mouse to turn. E to step back.",L"\ub9c8\uc6b0\uc2a4\ub85c \ubc29\ud5a5 \uc870\uc808. E\ub85c \ub4a4\ub85c \ubb3c\ub7ec\ub098\uae30."},92);
            return;
        }
        case prom::Hut:
            sound("step_wood",q.p,.68f,1.45f);
            if (q.row==37) say({L"Kingsmere Dippers. First swim at eight.",L"\ud0b9\uc2a4\ubbf8\uc5b4 \uc218\uc601\ud68c. \uccab \uc218\uc601\uc740 \uc5ec\ub35f \uc2dc."});
            else if (q.row==9) say({L"Sea Thrift. Please put the kettle on.",L"\uac2f\uc9c8\uacbd\uc774\uc9d1. \ubb3c \uc880 \ub053\uc5ec \uc8fc\uc138\uc694."});
            else if (q.row%5==0) say({L"Mind the runnels on your way back. The flood fills them first.",L"\ub3cc\uc544\uc62c \ub54c\ub294 \ubb3c\uace8\uc744 \uc870\uc2ec\ud574\uc694. \ubc00\ubb3c\uc740 \uac70\uae30\ubd80\ud130 \ucc28\uc624\ub974\uac70\ub4e0\uc694."},167);
            else say({L"Back when the tide turns.",L"\ubb3c\ub54c\uac00 \ubc14\ub00c\uba74 \ub3cc\uc544\uc635\ub2c8\ub2e4."});
            return;
        case prom::Floral: {
            const int t=int(g.her.hour*60);
            std::swprintf(g.en,192,L"Kingsmere, 1937.  %02d.%02d",t/60,t%60);
            std::swprintf(g.ko,192,L"\ud0b9\uc2a4\ubbf8\uc5b4, 1937\ub144.  %02d.%02d",t/60,t%60);
            say({g.en,g.ko}); return;
        }
        case prom::Tea: say({L"Tea for one, \u00a31.10. Toasted teacake, 85p.",L"1\uc778\uc6a9 \ucc28 1.10\ud30c\uc6b4\ub4dc. \uad6c\uc6b4 \ud2f0\ucf00\uc774\ud06c 85\ud39c\uc2a4."}); return;
        case prom::Phone: sound("monitor_beep",q.p,.45f,.55f); say({L"There's a dial tone.",L"\ubc1c\uc2e0\uc74c\uc774 \ub4e4\ub9b0\ub2e4."}); return;
        case prom::Post: say({L"Last collection at five. Noon on Saturdays.",L"\ub9c8\uc9c0\ub9c9 \uc218\uac70\ub294 \ub2e4\uc12f \uc2dc. \ud1a0\uc694\uc77c\uc740 \uc815\uc624."}); return;
        case prom::WC: say({L"Baby changing and accessible toilet in the middle.",L"\uac00\uc6b4\ub370\ub294 \uae30\uc800\uadc0 \uad50\ud658\ub300\uac00 \uc788\ub294 \uc7a5\uc560\uc778 \ud654\uc7a5\uc2e4."}); return;
        default: sound("clank",q.p,.21f); say({L"The line is dry. Ready to throw.",L"\ubc27\uc904\uc774 \ub9d0\ub77c \uc788\ub2e4. \ubc14\ub85c \ub358\uc9c8 \uc218 \uc788\uaca0\ub2e4."}); return;
    }
}
void step() {
    if ((prom::lamps.load()&4u) && g.tick%5==0 && std::abs(g.her.p.z-44*B)<25*M) {
        int best=-1;
        float limit=sq(24*M);
        town.around(g.her.p,24*M,[&](int i,const Place& q) {
            if (q.kind!=Parade || q.seed!=prom::Signal) return;
            const float d=span(q.p-g.her.p);
            if (d<limit) { best=i; limit=d; }
        });
        if (best>=0) sound("monitor_beep",town.all[best].p,.91f,1.1f);
    }
    if (glass.id<0) return;
    const auto& q=town.all[glass.id];
    if (g.her.air || span(q.p-g.her.p)>sq(1100) || g.tick-glass.since>1800) { stop(); return; }
#ifdef PLAY_GAME
    const bool held=(GetAsyncKeyState('E')&0x8000)!=0;
    if (!held) glass.released=true;
    if (!game_focused() || (glass.released && held) || (GetAsyncKeyState(VK_ESCAPE)&0x8000)) { stop(); return; }
    int dx,dy;
    input_gate_mouse(&dx,&dy);
    const float base=std::atan2(q.s,-q.c);
    glass.yaw=base+std::clamp(glass.yaw-base+float(dx)*.0011f,-1.34f,1.34f);
    glass.pitch=std::clamp(glass.pitch-float(dy)*.0011f,-.62f,.47f);
    machines::hooks().lens=1.f+6.f*ease(float(g.tick-glass.since)/12.f);
#endif
    lens.eye=q.at(0,1.473f*M,.535f*M);
    lens.to=lens.eye+V3{std::sin(glass.yaw)*std::cos(glass.pitch),std::sin(glass.pitch),std::cos(glass.yaw)*std::cos(glass.pitch)}*4096.f;
    lens.showing=true;
}
}
