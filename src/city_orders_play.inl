// Last Orders runs only when the shop tape starts the episode. Nobody is
// permanently moved. All borrowed adult slots return on clear, restart or death.
int reinforcements(const Her& h,int request) {
    int addedHere=0;
    auto& g=e.g;
    if(e.guests.size()>=24)return 0;
    for(int id:g.streets){
        Case& c=g.people[id];
        if(c.officer || c.state!=Well || t.folk->slot_of(id)>=0 || watch::busy_with(id))continue;
        bool placed=false;
        for(int j=0;j<18;++j){
            const float a=t.now.yaw+2.18f+1.24f*addedHere+j*2.399963f;
            const float d=(6.8f+.85f*((j+addedHere)%5))*kM;
            const float x=h.x+std::sin(a)*d,z=h.z+std::cos(a)*d;
            if(t.world.net->lies(x,z)<0 || !inside(h.x,h.z,h.y,x,z,t.world.net->height(x,z)))continue;
            bool occupied=false;
            for(int i=0;i<t.folk->size();++i){
                const auto& w=(*t.folk)[i];
                if(w.doing!=walkers::Away && !w.hid && std::hypot(w.now.x-x,w.now.z-z)<1.35f*kM){occupied=true;break;}
            }
            if(occupied || !deploy(id,x,z,a+3.14159f))continue;
            c.state=Turned; c.prey=-1; c.rest=g.ticks+24; c.next=g.ticks+45; c.drawnTo=g.ticks+110;
            ++g.roaming; ++addedHere; e.guests.push_back(id); placed=true; break;
        }
        if(!placed || addedHere>=request || e.guests.size()>=24)break;
    }
    if(cfg_testing())log("orders: reinforcements %d/%d guests=%d",addedHere,request,int(e.guests.size()));
    return addedHere;
}
bool contested(const Corner& p) {
    for(int i=0;i<t.folk->size();++i){
        const auto& w=(*t.folk)[i];
        if(!w.hid && w.doing!=walkers::Away && e.g.hostile(int(w.id)) &&
            std::hypot(w.now.x-p.x,w.now.z-p.z)<5*kM && inside(p.x,p.z,p.y,w.now.x,w.now.z,w.now.y))return true;
    }
    return false;
}
void lastOrders(const Her& h,bool foot) {
    auto& sheet=e.score; auto& g=e.g;
    e.nearRadio=foot && range(e.stop[2])<9 && std::fabs(e.stop[2].y-h.y)<650;
    if(!sheet.campaign)return;
    const int now=g.ticks;
    if(g.stage==Broadcast){
        if(!e.nearRadio || g.grip>=0)return;
        if(sheet.finalWave<3 && g.pulse-now<=(15-5*sheet.finalWave)*fps){
            ++sheet.finalWave;
            reinforcements(h,sheet.finaleCount());
            sound("radio_police",h.x,h.y,h.z,.34f);
        }
        return;
    }
    bool atDoor=false;
    for(int i=0;i<2;++i) {
        auto& call=sheet.door[i];
        if(call.status!=Call::Open)continue;
        const Corner& p=e.stop[i?3:0];
        const bool nearDoor=foot && range(p)<9 && std::fabs(h.y-p.y)<650;
        if(nearDoor){
            atDoor=true;
            if(now<call.end && now>=call.next && call.wave<2) {
                ++call.wave; call.next=now+5*fps;
                reinforcements(h,call.wave);
            }
        }
        const bool here=nearDoor && range(p)<5;
        if(!call.update(now,here,here && (g.grip>=0 || contested(p))))continue;
        if(call.status==Call::Rescued) {
            ++sheet.cleared; sheet.points+=500;
            notice(i?(ko()?L"\uacbd\ucc30\uc11c \ub300\ud53c \uc644\ub8cc   +500":L"Desk sergeant out.   +500"):
                     (ko()?L"\ube44\ub514\uc624 \uac00\uac8c \ub300\ud53c \uc644\ub8cc   +500":L"Video clerk out.   +500"),95);
            sound("radio_police",h.x,h.y,h.z,.52f);
        } else notice(i?(ko()?L"\uacbd\ucc30\uc11c \ubb34\uc804 \ub450\uc808":L"Police desk off air."):
                         (ko()?L"\ube44\ub514\uc624 \uac00\uac8c \uc5f0\ub77d \ub450\uc808":L"Video shop off air."),75);
        if(cfg_testing())log("orders: door=%d status=%d score=%d",i,int(call.status),sheet.points);
    }
    if(now>=e.nextStreet && foot && !atDoor && g.grip<0 && !e.nearRadio){
        e.nextStreet=now+45*fps;
        // Keep nine slots for the transmitter and three for each outstanding door.
        if(e.guests.size()<9 && e.exact<=now && !t.now.talking)reinforcements(h,1);
    }
}
std::wstring doorHint() {
    if(!e.score.campaign)return {};
    for(int i=0;i<2;++i){
        const auto& call=e.score.door[i];
        const int site=i?3:0;
        if(call.status!=Call::Open || range(e.stop[site])>=9 || t.now.room>=0 || t.now.riding)continue;
        auto hint=(ko()?L"\uad6c\uc870  ":L"Rescue  ")+std::to_wstring((call.end-e.g.ticks+29)/30)+L"s   ";
        if(range(e.stop[site])>=5)return hint+guidance(site);
        if(call.progress>0)return hint+(ko()?L"\uc785\uad6c \uc0ac\uc218  ":L"Hold door  ")+std::to_wstring((90-call.progress+29)/30)+L"s";
        return hint+(ko()?L"\uc785\uad6c \ud655\ubcf4   V \uacf5\uaca9   Shift+V \uac15\ud0c0":L"Clear door   V strike   Shift+V heavy");
    }
    return {};
}
std::wstring results() {
    const auto& sheet=e.score;
    const wchar_t grade[]=L"CBAS";
    return std::wstring(1,grade[sheet.grade()])+L"    "+std::to_wstring(sheet.points)+L" pts   "+
        (ko()?L"\uad6c\uc870 ":L"Out ")+std::to_wstring(sheet.cleared)+L"/2   "+
        (ko()?L"\uce58\ub8cc ":L"Treated ")+std::to_wstring(sheet.finalSaved)+
        (ko()?L"   \ucd5c\uc7a5 \uc5f0\uc18d ":L"   Best x")+std::to_wstring(sheet.best);
}
