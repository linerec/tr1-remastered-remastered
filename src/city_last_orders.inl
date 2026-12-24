// Included inside episode. Input, simulation and the HUD all use the same
// inventory and control clock. No campaign objects survive a level change.
const wchar_t* title(int kind) {
    static const wchar_t* const names[]={L"Fists",L"Lid",L"Plank",L"Brick",L"Cricket bat",L"Last Bell",L"Maul",L"Scrum"};
    static const wchar_t* const kr[]={L"\ub9e8\uc190",L"\ub69c\uaed1",L"\uac01\ubaa9",L"\ubcbd\ub3cc",L"\ud06c\ub9ac\ucf13 \ubc30\ud2b8",L"\ud3d0\uc810 \uc885",L"\ubcbd\ub3cc \ub9dd\uce58",L"\ub3cc\uaca9 \ubc29\ud328"};
    return (ko()?kr:names)[kind];
}
std::wstring weapon() {
    std::wstring name=title(e.type);
    if(e.type)name+=L" "+std::to_wstring(e.wears);
    return name;
}
void notice(std::wstring text,int ticks=60) {
    e.notice=std::move(text); e.noticeUntil=e.g.ticks+ticks;
}
int stockPoint() {
    for(int site=0;site<4;++site)if(e.score.stock(site) && range(e.stop[site])<4.75f &&
        std::fabs(t.now.y-e.stop[site].y)<650)return site;
    return -1;
}
void scavenge(bool join) {
    const float at_[3]={t.now.x,t.now.y,t.now.z};
    if(join) {
        if(!e.join()){notice(ko()?L"\ub69c\uaed1, \uac01\ubaa9, \ubcbd\ub3cc \uc911 \uc11c\ub85c \ub2e4\ub978 \ub450 \uac1c \ud544\uc694":L"Pair two different items from lid, plank and brick.");return;}
        sound("clank",t.now.x,t.now.y,t.now.z,.68f);
        notice((ko()?L"\uc870\ud569 \uc644\ub8cc   ":L"Assembled   ")+weapon(),78);
    } else {
        float p[3]={};
        const int site=stockPoint();
        int kind=e.score.crates(site);
        if(!kind) {
            const int prop=cityphys::salvage(at_,kind,p);
            if(prop<0 || kind<1 || kind>Brick || std::find(e.used.begin(),e.used.end(),prop)!=e.used.end() ||
               !inside(t.now.x,t.now.z,t.now.y,p[0],p[2],p[1])) {
                if(e.swap())notice((ko()?L"\uad50\uccb4   ":L"Swapped   ")+weapon());
                else notice(ko()?L"\uac70\ub9ac\uc758 \uc4f0\ub808\uae30\ud1b5, \uc0c1\uc790, \ubcbd\ub3cc \ub354\ubbf8\ub97c \ucc3e\uc544\ubcf4\uc790.":L"Try a bin, a crate or a stack of bricks.");
                return;
            }
            e.used.push_back(prop);
            const float push[3]={std::sin(t.now.yaw)*12,3,std::cos(t.now.yaw)*12};
            cityphys::impulse(prop,p,push);
        }
        e.take(kind);
        sound(rack[kind].contact,t.now.x,t.now.y,t.now.z,.46f);
        std::wstring msg=(ko()?L"\ud655\ubcf4   ":L"Taken   ")+weapon();
        const int pair=recipe(e.type,e.spare);
        if(pair)msg+=std::wstring(L"   Shift+B   ")+title(pair);
        else if(e.spare)msg+=std::wstring(L"   /   ")+title(e.spare);
        notice(msg,74);
    }
    if(cfg_testing())log("orders: equipment %d uses=%d spare=%d",e.type,e.wears,e.spare);
}
void contact() {
    auto& g=e.g;
    auto& move=e.blow;
    const int now=g.ticks, tool=move.tool;
    const auto& stats=rack[tool];
    const float sn=std::sin(t.now.yaw),cs=std::cos(t.now.yaw);
    struct Candidate { int slot; float cost; };
    Candidate closest[6]{};
    int count=0;
    for(int i=0;i<t.folk->size();++i) {
        const auto& w=(*t.folk)[i];
        if(w.hid || w.doing==walkers::Away || !g.hostile(int(w.id)))continue;
        const float dx=(w.now.x-t.now.x)/kM,dz=(w.now.z-t.now.z)/kM;
        const float x=dx*cs-dz*sn,z=dx*sn+dz*cs;
        if(!move.covers(x,z) || !seen(w))continue;
        const float cost=x*x+z*z+.22f*std::fabs(x);
        int at=count;
        while(at>0 && cost<closest[at-1].cost){ closest[at]=closest[at-1]; --at; }
        closest[at]={i,cost};
        count=(std::min)(move.limit(),count+1);
    }
    move.resolve(now,count);
    if(cfg_testing())log("orders: swing=%d link=%d power=%d targets=%d pause=%d",tool,move.link,move.power(),count,move.stop);
    if(!count)return;
    int fallen=0, counters=0;
    for(int j=0;j<count;++j) {
        const auto& w=(*t.folk)[closest[j].slot];
        Case& c=g.people[w.id];
        const float dx=w.now.x-t.now.x,dz=w.now.z-t.now.z;
        const float length=(std::max)(1.f,std::hypot(dx,dz));
        const bool counter=intercept(c,now);
        if(counter)++counters;
        const int power=(std::max)(1,move.power()-(j>0?1:0))+(counter?2:0);
        const bool down=g.strike(int(w.id),power,false,move.finisher()||tool==Bat||tool==Maul);
        const float force=stats.push*(move.heavy || counter?1.32f:1.f)*(j? .81f:1.f);
        c.pushX=force*(.57f*sn+.43f*dx/length); c.pushZ=force*(.57f*cs+.43f*dz/length);
        c.speed=0; c.pauseTo=now+move.stop; c.thrustTo=c.pauseTo+(move.heavy?11:8);
        if(!down){
            if(wounds.empty())wounds.resize(t.world.book->citizens());
            t.folk->injury=&mobility;
            wounds[w.id].hit(tool==Brick || tool==Maul?reaction::Belly:reaction::Chest,beat,
                std::sin(t.now.yaw-w.now.yaw),-std::cos(t.now.yaw-w.now.yaw),true);
            if(shield(tool) || tool==Gong){c.until=now+37; c.rest=now+48;}
        } else ++fallen;
        if(j==0) {
            const bool woman=t.world.book->woman(w.id);
            effect(woman?(down?"rw_fdown":"rw_fpain"):(down?"rw_down":"rw_pain"),nullptr,w,.51f,.89f+.04f*(w.id%5));
            sound(stats.contact,w.now.x,w.now.y,w.now.z,.73f,move.heavy?.85f:1.02f);
            if(tool!=Hands)sound("hit_cloth",w.now.x,w.now.y,w.now.z,.42f,.86f);
        }
    }
    if(shield(tool) || counters)g.safe=(std::max)(g.safe,now+21);
    if(tool==Gong) {
        // Loud enough to draw a street away from someone else.
        for(int i=0;i<t.folk->size();++i){
            const auto& w=(*t.folk)[i];
            if(w.doing!=walkers::Away && !w.hid && g.hostile(int(w.id)) &&
               std::hypot(w.now.x-t.now.x,w.now.z-t.now.z)<16*kM){
                auto& c=g.people[w.id]; c.drawnTo=now+120;c.next=now;
            }
        }
    }
    if(fallen)e.echo=now+9;
    e.score.tally(now,count,fallen,move.finisher());
    if(counters) {
        e.score.points+=75*counters;
        sound("hit_post",t.now.x,t.now.y,t.now.z,.51f,.76f);
    }
    camera_kick(move.heavy || counters?.31:.13);
    const bool broke=e.spend();
    if(broke) sound(tool==Bat || tool==Plank?"break_wood":"break_steel",t.now.x,t.now.y,t.now.z,.49f);
    const std::wstring lead=broke?(ko()?L"\ud30c\uc190":L"Broken"):
        counters?(ko()?L"\ubc18\uaca9":L"Counter"):move.finisher()?(ko()?L"\ub9c8\ubb34\ub9ac":L"Finisher"):
        move.heavy?(ko()?L"\uac15\ud0c0":L"Heavy"):(ko()?L"\uba85\uc911":L"Hit");
    notice(lead+L"  x"+std::to_wstring(count)+L"     "+weapon()+L"     "+std::to_wstring(e.score.points)+L" pts",29);
}
void combat(bool free,bool pick,bool hit,bool power) {
    auto& g=e.g; auto& move=e.blow;
    const int now=g.ticks;
    if(e.echo && now>=e.echo){sound("cs_thump",t.now.x,t.now.y,t.now.z,.38f,.8f);e.echo=0;}
    if(!free || g.grip>=0 || t.now.armed){
        if(free && pick && t.now.armed && g.grip<0)
            notice(ko()?L"\ucd1d\uc744 \uba3c\uc800 \uc9d1\uc5b4\ub123\uc5b4 \uc8fc\uc138\uc694.":L"Holster firearms first.");
        move.cancel();stow();
        if(g.grip>=0)city::crowd_press(2,now,true);
        return;
    }
    if(e.recovery>now){city::crowd_press(2,14-(e.recovery-now),false);stow();return;}
    if(pick && !move.moving(now)) {move.cancel();scavenge(power);}
    move.press(now,e.type,hit,power);
    if(move.moving(now) && now-move.at==move.wind-4){
        sound("swing",t.now.x,t.now.y,t.now.z,e.type?.44f:.24f,move.heavy?.79f:1.13f);
    }
    if(move.impact(now))contact();
    const int phase=move.phase(now);
    grip::tool().store(phase>=0?move.tool:e.type,std::memory_order_relaxed);
    if(phase>=0)city::crowd_press(move.heavy && move.tool?2:move.link,phase,false);
}
