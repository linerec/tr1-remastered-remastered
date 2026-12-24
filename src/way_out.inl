// Shut in: a back yard behind four rows of houses that she dropped into from a roof, a gap between two parked lorries, the
// wrong side of a wall. Nobody has listed these places and with every new house there are others, so the game looks for itself
// (foot_search.h): when she has pushed against things for a while and got nowhere, it walks out from her feet in thought, a
// few steps a tick. Only if no way leads out she is offered one, and only if she faces nothing else. Kingsmere on foot.
// The rooms of the level do not change; what a search over them found (jobs' level_stuck.py) stands in kPits.
// Inside quest.cpp, simulation thread only.
namespace wayOut {
// Down a slope too steep to climb, and no other way up: the ravine and the building site under the Great Wall.
struct Pit { int first,last; double x,z; int y; float yaw; };
constexpr Pit kPits[]={{106,116,162.5,12.5,-19456,0}};
struct State {
    float x=0,z=0;                      // where she has been about since `since`
    int now=0,since=0,pushes=0,rest=0;
    foot::Search yard,street;
    foot::Spot at,out;                  // where she stood when it began; where it leads
    enum { Idle, Looking, Leaving, Found } phase=Idle;
    int ring=0,turn=0;
    bool trying=false;
} s;
void reset(){s=State{};}
foot::Spot place(const uint8_t* lara){
    const auto p=[&](uint32_t off){return *reinterpret_cast<const int32_t*>(lara+off);};
    foot::Spot a;
    a.x=float(p(tr1::ITEM_POS_X))-city::kX*1024.f;a.y=2560.f-float(p(tr1::ITEM_POS_Y));a.z=float(p(tr1::ITEM_POS_Z))-city::kZ*1024.f;
    a.swims=*reinterpret_cast<const int16_t*>(tr1::lara_info()+tr1::INFO_WATER_STATUS)!=0;
    return a;
}
// The next place round her where she could stand, not of this yard; false: none any more.
bool next(foot::Spot& c){
    while(s.ring<46){
        const float r=1024.f*(1.5f+s.ring),a=(s.turn+.5f*(s.ring&1))*.3926991f;
        if(++s.turn==16){s.turn=0;++s.ring;}
        c.x=s.at.x+r*std::sin(a);c.z=s.at.z+r*std::cos(a);
        c.y=foot::floor_of(c.x,s.at.y,c.z,foot::kProp);c.swims=false;
        const float p[3]={c.x,c.y,c.z};
        if(foot::wet(c.x,c.z,c.y) || std::fabs(c.y-s.at.y)>6000)continue;
        const auto t=cityphys::slide(foot::step_(p,0,0,foot::kProp,foot::kTall));
        if(t.stuck || t.over<c.y+foot::kTall || std::hypot(t.pos[0]-c.x,t.pos[2]-c.z)>1 || s.yard.knows(c.x,c.z,700))continue;
        return true;
    }
    return false;
}
void tick(uint8_t* lara,bool free,bool act,std::wstring& prompt){
    ++s.now;
    const foot::Spot a=place(lara);
    const int room=*reinterpret_cast<const int16_t*>(lara+tr1::ITEM_ROOM);
    const Pit* pit=nullptr;
    for(const auto& p:kPits)if(room>=p.first && room<=p.last)pit=&p;
    const bool here=!pit && cityphys::ready() && a.z>0 && city::rooms_here()<0 && !bike_riding() && !veh_rt::is_riding() && !quest_staged();
    if(!here && !pit){if(s.phase!=State::Idle || s.pushes)reset();return;}
    const float moved=std::hypot(a.x-s.x,a.z-s.z);
    if(moved>9*1024.f){s.x=a.x;s.z=a.z;s.since=s.now;s.pushes=0;if(s.phase!=State::Idle){s.phase=State::Idle;}}
    static float lx=0,lz=0;
    const bool wants=(raw_input_flags()&15u) || std::abs(int(raw_input_axis(0)))>9000 || std::abs(int(raw_input_axis(1)))>9000;
    if(wants && std::hypot(a.x-lx,a.z-lz)<9.f)++s.pushes;      // she wants to go and does not get on
    lx=a.x;lz=a.z;
    if(pit){
        // She slides back again and again; or she has looked about here for half a minute.
        if(at<int16_t>(lara,tr1::ITEM_STATE)==24 || at<int16_t>(lara,tr1::ITEM_STATE)==32)s.rest+=1;
        if(++s.ring<900 && s.rest<75)return;
        if(!free || at<int16_t>(lara,tr1::ITEM_STATE)!=tr1::AS_STOP)return;       // only when she stands and wonders
        actkey::claim(actkey::Story,3000000,3,2);
        if(!actkey::mine(actkey::Story,3000000))return;
        const bool ko=!_wcsicmp(g_lang,L"ko");
        if(!act){prompt=ko?L"\ub2e4\uc2dc \uc62c\ub77c\uac00\uae30":L"Get back up";return;}
        Carry c;
        c.x=pit->x;c.z=pit->z;c.y=pit->y;c.yaw=pit->yaw;
        c.words=ko?L"\ubc27\uc904 \ud558\ub098, \uc0ac\ub2e4\ub9ac \ud558\ub098, \ubaa9\uaca9\uc790\ub294 \uc5c6\uc74c.":L"One rope, one ladder, no witnesses.";
        if(quest_carry(c))reset();
        return;
    }
    switch(s.phase){
    case State::Idle:
        if((!free && !a.swims) || s.now<s.rest || s.pushes<60 || s.now-s.since<360)return;     // two seconds of pushing in twelve
        s.at=a;s.yard.begin(a);s.phase=State::Looking;
        return;
    case State::Looking:
        switch(s.yard.step(60)){
        case foot::Search::Free:s.phase=State::Idle;s.pushes=0;s.rest=s.now+900;return;
        case foot::Search::ShutIn:s.phase=State::Leaving;s.ring=s.turn=0;s.trying=false;return;
        default:return;
        }
    case State::Leaving:
        if(!s.trying){
            if(!next(s.out)){s.phase=State::Idle;s.rest=s.now+900;log("quest: she is shut in at %.1f %.1f and nothing free is near",a.x/1024,a.z/1024);return;}
            s.street.begin(s.out,700);s.trying=true;
        }
        if(const auto v=s.street.step(60);v==foot::Search::ShutIn)s.trying=false;
        else if(v==foot::Search::Free){
            s.phase=State::Found;
            log("quest: she is shut in at %.1f %.1f (%zu places); the way out is %.1f %.1f",a.x/1024,a.z/1024,s.yard.places(),s.out.x/1024,s.out.z/1024);
        }
        return;
    case State::Found:
        if(!s.yard.knows(a.x,a.z,900)){s.phase=State::Idle;s.pushes=0;return;}   // she has got out by herself
        if(!free && !a.swims)return;
        actkey::claim(actkey::Story,3000000,3,2);                               // whatever else she faces goes before
        if(!actkey::mine(actkey::Story,3000000))return;
        const bool ko=!_wcsicmp(g_lang,L"ko");
        if(!act){prompt=ko?L"\ub098\uac08 \uae38 \ucc3e\uae30":L"Find a way out";return;}
        Carry c;
        c.x=s.out.x/1024+city::kX;c.z=s.out.z/1024+city::kZ;c.y=int(2560-s.out.y);
        c.yaw=float(std::atan2(s.out.x-a.x,s.out.z-a.z)*180/kPi);
        c.words=a.swims?ko?L"\ub204\uad70\uac00 \uc7a5\ub300\ub97c \ub0b4\ubc00\uc5c8\ub2e4. \uc774\ub984\uc740 \ubb3b\uc9c0 \uc54a\uc558\ub2e4.":L"Somebody held out a boathook. He did not ask her name.":
                s.yard.places()<14?ko?L"\uc606\uac78\uc74c\uc73c\ub85c \uaca8\uc6b0 \ube60\uc838\ub098\uc654\ub2e4. \ubcf8 \uc0ac\ub78c\uc740 \uc5c6\ub2e4.":L"Out sideways, holding her breath. Nobody was watching.":
                ko?L"\uc5b4\ub290 \uc9d1 \ub4b7\ubb38\uc774 \uc5f4\ub824 \uc788\uc5c8\ub2e4. \ubd80\uc5cc\uc5d0\uc11c\ub294 \uc544\ubb34\ub3c4 \uace0\uac1c\ub97c \ub4e4\uc9c0 \uc54a\uc558\ub2e4.":
                   L"Somebody's back door was open. Nobody in the kitchen looked up.";
        if(quest_carry(c))reset();
        return;
    }
}
} // namespace wayOut
