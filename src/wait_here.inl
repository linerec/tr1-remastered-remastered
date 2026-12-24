// "Wait until 22:45": where a story she has begun stands still for the hour alone (wait_hour.h finds it), the action key lets
// the time go by. It goes dark, the clock goes on, nothing else happens; she stands where she stood, or, when somebody comes who
// must not see her, out of his sight. The prompt says until when, and who will have gone by then. Not while a race or anything
// else runs that counts the seconds, and not with somebody at her heels. Inside quest.cpp, simulation thread only.
namespace waitHere {
struct State {
    int now=0,told=0;                       // told: the tick at which she heard of a guest who will be gone for days
    int guest=-1;
    waiting::Offer o;
} s;
void reset(){s=State{};}

// there: said when it has come, so with the day's name and not "tomorrow".
std::wstring clock_words(const Moment& now,double hours,bool ko,bool there=false){
    const Moment m=waiting::later(now,hours+1e-4);
    const int days=(std::max)(m.count-now.count,there && m.count!=now.count?2:0),q=int(m.hour*60+.01),h=q/60,min_=q%60;
    static const wchar_t* const en[]={L"Monday",L"Tuesday",L"Wednesday",L"Thursday",L"Friday",L"Saturday",L"Sunday"};
    static const wchar_t* const kr[]={L"\uc6d4\uc694\uc77c",L"\ud654\uc694\uc77c",L"\uc218\uc694\uc77c",L"\ubaa9\uc694\uc77c",L"\uae08\uc694\uc77c",L"\ud1a0\uc694\uc77c",L"\uc77c\uc694\uc77c"};
    const int w=year::weekday(m.day);
    wchar_t t[64];
    if(ko){
        const wchar_t* const part=h<6?L"\uc0c8\ubcbd":h<12?L"\uc624\uc804":h<18?L"\uc624\ud6c4":h<21?L"\uc800\ub141":L"\ubc24";
        const std::wstring day=days==0?L"":days==1?L"\ub0b4\uc77c ":std::wstring(kr[w])+L" ";
        const int h12=h%12?h%12:12;
        if(min_)swprintf_s(t,L"%ls%ls %d\uc2dc %d\ubd84",day.c_str(),part,h12,min_);
        else swprintf_s(t,L"%ls%ls %d\uc2dc",day.c_str(),part,h12);
    }else swprintf_s(t,L"%ls%d:%02d",days==0?L"":days==1?L"tomorrow, ":(std::wstring(en[w])+L", ").c_str(),h,min_);
    return t;
}
Moment moment(){Moment m;m.day=year::today();m.count=year::count();m.hour=year::hour();return m;}
// The talks the journal wants of people who come on certain days only (home_objectives.h, collect), and when they come next.
std::vector<std::string> wanted(const World& w){
    std::vector<std::string> out;
    if(!w.flag("campaign") || !w.flag("door_open"))return out;
    for(const char* id:{"villager_1","villager_2","villager_3","villager_4"})if(!w.seen(id)){out.push_back(id);break;}
    for(const char* id:objectives::cast)if(!w.seen(id))out.push_back(id);
    return out;
}
struct Guest { std::string npc; std::wstring words; double x=0,z=0,hours=0; };
const std::vector<Guest>& next_guests(const World& w){
    static std::vector<Guest> list;
    static int quarter=-1,passed=-1;
    static size_t heard=0;
    static bool korean=false;
    const Moment now=moment();
    const bool ko=!_wcsicmp(g_lang,L"ko");
    const int q=now.count*96+int(now.hour*4);
    if(q==quarter && passed==year::passing() && heard==g_seen.size() && korean==ko)return list;
    quarter=q;passed=year::passing();heard=g_seen.size();korean=ko;
    list.clear();
    for(const auto& id:wanted(w)){
        const auto c=waiting::coming(g_script,g_sess.level,id,w,now);
        const int k=c.talk<0?-1:g_script.npc_index(g_script.talks[size_t(c.talk)].target);
        if(k<0)continue;
        list.push_back({g_script.npcs[size_t(k)].id,g_script.npcs[size_t(k)].name+L", "+clock_words(now,c.hours,ko),c.cast->x,c.cast->z,c.hours});
    }
    std::sort(list.begin(),list.end(),[](const Guest& a,const Guest& b){return a.hours<b.hours;});
    return list;
}
// Something runs by the second, somebody goes with her, or a constable is after her: she is not free to stand about.
bool busy(){
    if(mindplay::chased())return true;                      // a leap of the clock ends a chase: nobody sleeps her way out of one
    for(size_t i=0;i<watching::runs.size() && i<g_script.watches.size();++i)if(watching::runs[i].on && g_script.watches[i].seconds>0)return true;
    for(const auto& p:folk::cast)if(p.mode==folk::Player::Behind || p.mode==folk::Player::Leads)return true;
    return captions::on() || phone::ringing();
}
// Where he does not see her: a dozen metres off, behind him if it can be had, on ground she can walk to from here.
bool hidden(uint8_t* lara,const waiting::Offer& o,Carry& c){
    if(!o.watch || !o.seer || !cityphys::ready())return false;
    const auto me=street_pose(lara);
    const errand::P3 he{float(o.seer->x*kBlock),float(guests::height_at(o.seer->x,o.seer->z)),float(o.seer->z*kBlock)};
    const float yaw=float(o.seer->yaw*kPi/180),sees=float(o.watch->metres)+3;
    const auto safe=[&](float x,float y,float z){return !errand::in_view(he,yaw,{x,y,z},sees) && std::hypot(x-he.x,z-he.z)>7*errand::kMetre;};
    if(safe(me.x,me.y,me.z))return false;                                       // she stands well
    foot::Spot a=wayOut::place(lara);
    if(a.swims)return false;
    static foot::Search round;
    round.begin(a);
    for(int k=0;k<60 && round.step(60)==foot::Search::Looking;++k){}            // it is dark: this once it may take its milliseconds
    float best=1e9f;
    for(int ring=0;ring<4;++ring)for(int t=0;t<24;++t){
        const float r=(9.f+ring*2.5f)*errand::kMetre,w=t*.2617994f,x=he.x+r*std::sin(w),z=he.z+r*std::cos(w);
        foot::Spot p;
        p.x=x-float(city::kX)*1024.f;p.z=z-float(city::kZ)*1024.f;p.y=foot::floor_of(p.x,a.y,p.z,foot::kProp);
        const float y=2560-p.y;
        if(foot::wet(p.x,p.z,p.y) || std::fabs(p.y-a.y)>700 || !safe(x,y,z) || !round.knows(p.x,p.z,700))continue;
        const float q[3]={p.x,p.y,p.z};
        const auto st=cityphys::slide(foot::step_(q,0,0,foot::kProp,foot::kTall));
        if(st.stuck || st.over<p.y+foot::kTall || std::hypot(st.pos[0]-p.x,st.pos[2]-p.z)>1)continue;
        const float back=std::fabs(std::remainder(std::atan2(x-he.x,z-he.z)-yaw,6.2831853f)),cost=std::hypot(x-me.x,z-me.z)/errand::kMetre+6*(3.1416f-back);
        if(cost<best){best=cost;c.x=x/kBlock;c.z=z/kBlock;c.y=int(y);c.yaw=float(std::atan2(he.x-x,he.z-z)*180/kPi);}
    }
    return best<1e9f;
}
void tick(uint8_t* lara,bool free,bool act,std::wstring& prompt){
    ++s.now;
    if(!free || bike_riding() || at<int16_t>(lara,tr1::ITEM_STATE)!=tr1::AS_STOP || quest_staged() || city::rooms_here()>=0 || busy()){s.o=waiting::Offer();return;}
    if(s.now%15==0 || act){
        const GameWorld w;
        s.o=waiting::offer(g_script,g_sess.level,w,moment(),block(at<int32_t>(lara,tr1::ITEM_POS_X)),block(at<int32_t>(lara,tr1::ITEM_POS_Z)),9,wanted(w));
    }
    if(!s.o.on())return;
    const int id=3000100+s.o.talk;
    actkey::claim(actkey::Story,id,3,2);            // whatever else she faces goes before
    if(!actkey::mine(actkey::Story,id))return;
    const bool ko=!_wcsicmp(g_lang,L"ko");
    const Moment now=moment();
    if(!act){
        const std::wstring t=clock_words(now,s.o.hours,ko);
        prompt=ko?t+L"\uae4c\uc9c0 \uae30\ub2e4\ub9ac\uae30":L"Wait until "+t;
        if(s.o.missed>=0){
            const int k=g_script.npc_index(g_script.errands[size_t(s.o.missed)].npc);
            const std::wstring at_=clock_words(now,s.o.gone,ko);
            // The one who goes is whom the errand's next step is with, else its giver.
            double in=-1;
            const GameWorld w;
            const int t2=waiting::next_talk(g_script,g_sess.level,g_script.errands[size_t(s.o.missed)],w,now,in);
            const int him=t2>=0?g_script.npc_index(g_script.talks[size_t(t2)].target):k;
            const std::wstring name=him>=0?g_script.npcs[size_t(him)].name:g_script.errands[size_t(s.o.missed)].title;
            prompt+=ko?L"      ("+name+L": "+at_+L"\uae4c\uc9c0\ub9cc)":L"      ("+name+L" goes at "+at_+L")";
        }
        return;
    }
    if(s.o.guest>=0 && (s.guest!=s.o.guest || s.now-s.told>30*20)){             // the first press only says it
        const auto& g=g_script.occasions[size_t(s.o.guest)];
        const int k=g.cast.empty()?-1:g_script.npc_index(g.cast[0].npc);
        const std::wstring name=k>=0?g_script.npcs[size_t(k)].name:g.title,gone=clock_words(now,s.o.guest_gone,ko);
        const std::wstring back=s.o.guest_back>0?clock_words(now,s.o.guest_back,ko):L"";
        ui_note(ko?name+L": \uc624\ub298\uc740 "+gone+L"\uae4c\uc9c0\ub9cc \uc2dc\ub0b4\uc5d0 \uc788\ub2e4."+(back.empty()?L"":L" \ub2e4\uc74c\uc5d0 \uc624\ub294 \ub0a0\uc740 "+back+L".")+L" \uadf8\ub798\ub3c4 \uae30\ub2e4\ub9ac\ub824\uba74 \ud55c \ubc88 \ub354."
                  :name+L" is in town only until "+gone+(back.empty()?L".":L", and then not before "+back+L".")+L" Press again to wait all the same.");
        s.guest=s.o.guest;s.told=s.now;
        return;
    }
    Carry c;
    c.x=block(at<int32_t>(lara,tr1::ITEM_POS_X));c.z=block(at<int32_t>(lara,tr1::ITEM_POS_Z));c.y=at<int32_t>(lara,tr1::ITEM_POS_Y);
    c.yaw=float(at<int16_t>(lara,tr1::ITEM_ROT_Y))*(180/32768.f);
    const bool aside=hidden(lara,s.o,c);
    c.minutes=(std::max)(1,int(s.o.hours*60+.999));
    c.black=1100;
    const std::wstring t=clock_words(now,s.o.hours,ko,true);
    const double h=s.o.then.hour;
    c.words=t+(ko?aside?L". \uc5ec\uae30\uc11c\ub294 \uc800\ucabd\uc774 \uc798 \ubcf4\uc774\uace0, \uc800\ucabd\uc5d0\uc11c\ub294 \uc5ec\uae30\uac00 \uc548 \ubcf4\uc778\ub2e4.":
                      h>=20 || h<5?L". \uac70\ub9ac\ub3c4 \ud1f4\uadfc\ud588\ub2e4.":h<11?L". \ub354 \ub098\uc05c \ub370\uc11c\ub3c4 \uc790 \ubd24\ub2e4.":L". \uae30\ub2e4\ub9bc\ub3c4 \ud0d0\ud5d8\uc774\ub2e4. \uc7ac\ubbf8\uc5c6\ub294 \ucabd \uc808\ubc18."
                    :aside?L". From here one sees him, and he doesn't see one.":
                      h>=20 || h<5?L". The street has gone home.":h<11?L". One has slept in worse places.":L". Waiting is part of exploring. The dull part.");
    if(quest_carry(c)){
        log("quest: she waits %d minutes for %s%s",c.minutes,g_script.talks[size_t(s.o.talk)].id.c_str(),aside?", out of sight":"");
        s.o=waiting::Offer();
    }
}
} // namespace waitHere
