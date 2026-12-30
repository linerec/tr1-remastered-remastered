// The guests of Kingsmere (docs/QUESTS.md, "Special occasions"). Inside quest.cpp, control thread only. The people of the
// three games who once stood about in a small town wait out of sight; one of them gets a place in the street when an
// occasion wants him, and gives it back. He comes and goes only where Lara cannot see it.
namespace carriedOff { int room_at(int x,int y,int z); bool put(uint8_t* lara,const Carry& c); }       // carried.inl
namespace guests {
using occasions::Role;
struct Player { int item, object, base; uint16_t status; int row; };       // row: who plays him now, -1 nobody
std::vector<Player> players;
std::vector<Role> roles;                    // parallel to g_script.npcs: where he is now
std::vector<int> own;                       // the player who already stands in his place (the church), -1 any of his object
std::vector<Role> wanted;
bool gathered=false;
int beat=0,passed=0,blind=0;                // blind: evaluations in which nothing has been seen yet

int player_of(int item){
    for(size_t i=0;i<players.size();++i)if(players[i].item==item)return int(i);
    return -1;
}
void show(const Player& p,bool on){
    auto& f=at<uint16_t>(item_at(p.item),tr1::ITEM_FLAGS);
    f=uint16_t((f&~tr1::ITEM_STATUS_MASK)|(on?p.status:tr1::ITEM_STATUS_MASK));
}
// touch: the level's items are still the ones that were gathered.
void drop(bool touch){
    if(touch)for(auto& p:players)show(p,true);
    for(size_t k=0;k<g_npc.size() && k<roles.size();++k)if(roles[k].on()){g_npc[k]=NpcRun();folk::leave(k);}
    players.clear();roles.clear();own.clear();wanted.clear();
    city::life_guests(nullptr,0);
    city::life_occasions(nullptr,0);
    gathered=false;beat=0;blind=2;passed=year::passing();
}
void gather(){
    gathered=true;
    roles.assign(g_script.npcs.size(),Role());
    own.assign(g_script.npcs.size(),-1);
    std::set<int> taken,objects;
    for(const auto& r:g_npc)if(r.item>=0)taken.insert(r.item);
    auto add=[&](int item){
        auto it=item_at(item);
        const uint16_t status=at<uint16_t>(it,tr1::ITEM_FLAGS)&tr1::ITEM_STATUS_MASK;
        auto b=g_item_base.emplace(item,at<int16_t>(it,tr1::ITEM_ANIM)).first;
        players.push_back({item,at<int16_t>(it,tr1::ITEM_OBJECT),b->second,status==tr1::ITEM_STATUS_MASK?uint16_t(0):status,-1});
        taken.insert(item);
    };
    for(size_t k=0;k<g_script.npcs.size();++k){
        const Npc& d=g_script.npcs[k];
        if(!d.guest || d.townsman() || (d.level>=0 && d.level!=g_sess.level))continue;
        if(!d.has_near){objects.insert(d.object);continue;}
        const int item=item_nearest(d.object,true,d.x,d.z,taken);
        if(item<0)continue;
        add(item);
        own[k]=item;
    }
    uint8_t* rooms=tr1::rooms();
    const int n=*reinterpret_cast<int16_t*>(g_base+tr1::RVA_ROOM_COUNT);
    for(int ri=0;ri<n && ri<tr1::MAX_ROOMS_SANITY;++ri){
        int16_t i=at<int16_t>(rooms+size_t(ri)*tr1::ROOM_STRIDE,tr1::ROOM_ITEM_LIST);
        for(int guard=0;i>=0 && guard<1024;++guard){
            auto it=item_at(i);
            const int16_t next=at<int16_t>(it,tr1::ITEM_NEXT_ITEM);
            if(objects.count(at<int16_t>(it,tr1::ITEM_OBJECT)) && !taken.count(i) && !street::driver(i) && !street::fleet(i))add(i);
            i=next;
        }
    }
    for(auto& p:players)show(p,false);
    log("quest: %zu people wait for %zu occasions",players.size(),g_script.occasions.size());
}
int height_at(double x,double z){           // what he stands on: the floor of a staged house, else the pavement
    for(const auto& s:g_script.stages)
        if(s.level==g_sess.level && s.contains(x,z))return s.floor;
    return 2560-int(std::lround(city::height(float(x*kBlock),float(z*kBlock))));
}
// South of Kingsmere it is the level's own ground: there a cast says how high (its sixth number, about).
bool country(const Cast& c){return c.placed && c.has_y && c.z<city::kZ;}
int16_t country_room(const Cast& c,int& y){
    const int x=int(std::lround(c.x*kBlock)),z=int(std::lround(c.z*kBlock)),r=carriedOff::room_at(x,c.y,z);
    int16_t room=int16_t(r);
    if(r<0 || (y=floor_at(x,c.y-256,z,&room))==tr1::NO_HEIGHT || std::abs(y-c.y)>700)return -1;
    return room;
}
bool indoors(double x,double z){
    for(const auto& s:g_script.stages)if(s.level==g_sess.level && s.contains(x,z))return true;
    return false;
}
bool unseen(double x,double y,double z){
    if(blind>0 || quest_ui_fade(g_ui,GetTickCount64())>.97f)return true;        // or the screen is black
    const auto* eye=reinterpret_cast<const int32_t*>(g_base+tr1::RVA_CAMERA_POS_X);
    const auto* to=reinterpret_cast<const int32_t*>(g_base+tr1::RVA_CAMERA_TARGET_X);
    auto lara=tr1::lara_item();
    occasions::View v;
    v.ex=eye[0];v.ez=eye[2];v.lx=double(to[0])-eye[0];v.lz=double(to[2])-eye[2];
    v.px=at<int32_t>(lara,tr1::ITEM_POS_X);v.pz=at<int32_t>(lara,tr1::ITEM_POS_Z);
    const auto s=occasions::sight(v,x,z);
    if(s!=occasions::Sight::Walls)return s==occasions::Sight::Never;
    if(!cityphys::ready() || indoors(x/kBlock,z/kBlock))return false;    // she might look in at the window
    double o[3]{};
    city::origin(o);
    const float from[3]={float(eye[0]-o[0]),float(o[1]-eye[1]),float(eye[2]-o[2])};
    for(float up:{120.f,480.f,860.f})for(float side:{-170.f,170.f}){
        const double d=std::hypot(x-eye[0],z-eye[2]),nx=(z-eye[2])/d,nz=-(x-eye[0])/d;
        const float goal[3]={float(x+nx*side-o[0]),float(o[1]-y)+up,float(z+nz*side-o[2])};
        if(!cityphys::ray(from,goal,cityphys::SEE_FIXED&~(1u<<cityphys::PROP)).hit)return false;
    }
    return true;
}
void fresh(int item){                       // he is somebody else now: nothing of the last one clings to him
    if(item<0 || item>=street::capacity)return;
    bodies[item]=PhysicalNpc{};
    stageWait[item]=0;
    borough::day.people[item]=borough::Card{};
}
bool enter(size_t k,const Role& r){
    const Npc& d=g_script.npcs[k];
    const Cast& c=g_script.occasions[r.occasion].cast[r.cast];
    if(d.townsman()){folk::enter(k,c);roles[k]=r;return true;}
    int16_t room=253;
    int y=0;
    if(country(c) && (room=country_room(c,y))<0){
        static std::set<std::string> said;
        if(said.insert(d.id).second)log("quest: no ground for %s at %.2f %d %.2f",d.id.c_str(),c.x,c.y,c.z);
        return false;
    }
    // Larson's own clips lie in the slots of one item, who is no passer-by (npcs_tick has him).
    const bool host=d.object==27 && d.anim_idle==1214;
    int who=-1;
    for(size_t i=0;i<players.size();++i){
        const auto& p=players[i];
        if(p.row>=0 || p.object!=d.object || (own[k]>=0?p.item!=own[k]:std::find(own.begin(),own.end(),p.item)!=own.end()))continue;
        const bool walker=street::person(p.item);
        if(host?walker:d.object==27 && !walker)continue;
        who=int(i);                                                 // rather one who can fall and be helped up
        if(host || walker)break;
    }
    if(who<0 || (host && !poses::bank().find(0,"inn.cheque")))return false;
    auto& p=players[who];
    auto it=item_at(p.item);
    if(c.placed){
        const int x=int(std::lround(c.x*kBlock)),z=int(std::lround(c.z*kBlock));
        at<int32_t>(it,tr1::ITEM_POS_X)=x;
        at<int32_t>(it,tr1::ITEM_POS_Y)=room==253?height_at(c.x,c.z):y;
        at<int32_t>(it,tr1::ITEM_POS_Z)=z;
        at<int16_t>(it,tr1::ITEM_ROT_Y)=yaw_of(c.yaw);
        if(at<int16_t>(it,tr1::ITEM_ROOM)!=room)reinterpret_cast<NewRoomFn>(g_base+tr1::RVA_ITEM_NEW_ROOM)(p.item,room);
    }else if(d.has_angle)at<int16_t>(it,tr1::ITEM_ROT_Y)=yaw_of(d.angle);
    fresh(p.item);
    show(p,true);
    p.row=int(k);
    NpcRun n;
    n.item=p.item;
    n.base=host?214:p.base;
    n.home_yaw=at<int16_t>(it,tr1::ITEM_ROT_Y);
    g_npc[k]=n;
    npc_set_anim(it,n.base+(std::max)(0,d.anim_idle));
    roles[k]=r;
    log("quest: %s is here (item %d, %s)",d.id.c_str(),p.item,g_script.occasions[r.occasion].id.c_str());
    return true;
}
void leave(size_t k){
    if(folk::is_townsman(k)){folk::leave(k);roles[k]=Role();return;}
    const int i=player_of(g_npc[k].item);
    if(i>=0){
        auto it=item_at(players[i].item);
        npc_set_anim(it,players[i].base);
        fresh(players[i].item);
        show(players[i],false);
        players[i].row=-1;
    }
    log("quest: %s has gone",g_script.npcs[k].id.c_str());
    g_npc[k]=NpcRun();
    roles[k]=Role();
}
bool here(size_t k){return k<roles.size() && roles[k].on();}
bool busy(size_t k);                        // she is talking to him (guest_talk.inl)
void forget(size_t k){if(k<roles.size())roles[k]=Role();}
void tick(){
    if(g_script.occasions.empty())return;
    if(g_sess.level!=0 || !story::state().inHome){if(gathered)drop(true);return;}
    if(!gathered)gather();
    if(beat++%15)return;
    if(year::passing()!=passed){passed=year::passing();blind=(std::max)(blind,1);}   // the clock was put on by hand: the town has moved on with it
    // Set down somewhere else at one stroke (a warp, a lift, a way home): whoever belongs there has been there all along.
    if(const uint8_t* she=tr1::lara_item()){
        static int32_t was[2];
        const auto* p=reinterpret_cast<const int32_t*>(she+tr1::ITEM_POS_X);
        if(std::hypot(double(p[0])-was[0],double(p[2])-was[1])>12*1024.)blind=(std::max)(blind,2);      // (a car makes seven blocks in a beat)
        was[0]=p[0];was[1]=p[2];
    }
    Moment now;
    now.day=year::today();now.count=year::count();now.hour=year::hour();
    const GameWorld w;
    wanted=occasions::today(g_script,g_sess.level,now,w);
    const bool town=city::ready();
    for(size_t k=0;k<wanted.size();++k){
        if(!here(k))continue;
        const Role& r=wanted[k];
        if(r.occasion==roles[k].occasion && r.cast==roles[k].cast)continue;
        if(folk::is_townsman(k) && folk::here(k) && folk::cast[k].mode!=folk::Player::Cast){roles[k]=Role();continue;}     // the story has him
        if(folk::is_townsman(k) && r.on()){         // the same place, and something else to do there: before everybody's eyes
            const Cast &a=g_script.occasions[r.occasion].cast[r.cast],&b=g_script.occasions[roles[k].occasion].cast[roles[k].cast];
            if(a.placed && b.placed && std::hypot(a.x-b.x,a.z-b.z)<.05){folk::enter(k,a);roles[k]=r;continue;}
        }
        if(g_script.npcs[k].vanishes && !r.on()){leave(k);continue;}
        street::Pose p{};
        if(!folk::pose(k,p)){roles[k]=Role();continue;}
        if((g_scene.on && g_scene.npc==int(k)) || g_run.on || busy(k) || !unseen(p.x,p.y,p.z))continue;
        leave(k);
    }
    for(size_t k=0;k<wanted.size();++k){
        const Role& r=wanted[k];
        if(!r.on() || here(k))continue;
        const Cast& c=g_script.occasions[r.occasion].cast[r.cast];
        if(c.placed && !town && !country(c))continue;
        if(folk::is_townsman(k) && (k>=folk::cast.size() || !folk::cast[k].known || folk::cast[k].mode>folk::Player::Cast))continue;
        double x=c.x,z=c.z,y=0;
        if(c.placed)y=c.has_y?c.y:height_at(x,z);
        else if(own[k]<0)continue;
        else{const auto p=street_pose(item_at(own[k]));x=p.x/kBlock;z=p.z/kBlock;y=p.y;}
        if(unseen(x*kBlock,y,z*kBlock))enter(k,r);
    }
    if(blind>0)--blind;
    float at_[city::kGuestsAbout][2];
    int n=0;
    for(size_t k=0;k<wanted.size() && n<city::kGuestsAbout;++k)if(here(k) || folk::here(k)){
        street::Pose p{};
        if(!folk::pose(k,p) || (folk::here(k) && folk::cast[k].rides))continue;
        at_[n][0]=p.x;at_[n++][1]=p.z;
    }
    city::life_guests(at_,n);
    {   // THOUGHT: what the people of the town can tell her of them; not of somebody whose favour she has taken on
        std::vector<city::Occasion> on;
        for(size_t k=0;k<wanted.size();++k)if(here(k)){
            const char* id=g_script.occasions[roles[k].occasion].id.c_str();
            const bool taken=std::any_of(g_script.errands.begin(),g_script.errands.end(),[&](const Errand& e){return e.npc==g_script.npcs[k].id && w.seen(e.steps.front());});
            street::Pose p{};                       // the stories' people have no item
            if(!taken && folk::pose(k,p) && std::none_of(on.begin(),on.end(),[&](const city::Occasion& o){return o.id==id;}))on.push_back({id,p.x,p.z});
        }
        city::life_occasions(on.data(),int(on.size()));
    }
    {   // whose staff is it
        const auto a=street_pose(tr1::lara_item());
        float near_=1e12f;bool keeper=false;
        for(size_t k=0;k<wanted.size();++k)if(here(k) && g_script.npcs[k].object==16){
            const auto p=street_pose(item_at(g_npc[k].item));
            const float d=std::hypot(p.x-a.x,p.z-a.z);
            if(d<near_){near_=d;keeper=g_script.npcs[k].id=="amina";}
        }
        stage_set::empty_hands().store(keeper,std::memory_order_relaxed);
    }
}
bool plays(int item){
    if(item<0)return false;
    for(const auto& p:players)if(p.item==item)return p.row>=0;
    return false;
}
// Of these people, how many are not in town now (home_objectives.h, Page::absent).
bool away(const char* id){
    const int k=g_script.npc_index(id);
    return k>=0 && g_script.npcs[k].guest && !here(size_t(k));
}
void inspect(){
    log("quest: day %d, %.2f o'clock, %zu people",year::today(),year::hour(),players.size());
    folk::inspect();
    for(size_t k=0;k<roles.size();++k)if(here(k) && !folk::is_townsman(k)){
        const auto p=street_pose(item_at(g_npc[k].item));
        log("quest: %s item %d at %.2f %.0f %.2f (%s)",g_script.npcs[k].id.c_str(),g_npc[k].item,p.x/kBlock,p.y,p.z/kBlock,g_script.occasions[roles[k].occasion].id.c_str());
    }
}
} // namespace guests
