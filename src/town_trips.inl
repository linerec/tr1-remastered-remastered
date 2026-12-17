// Fixed-post characters may leave briefly on foot. Only the two hall
// visitors pass inside, through the east doors at 44.5 and 45.5.
struct Visit {
    const char* id;
    int room,stop;
    float x,z;
    int yaw,start,period,stay;
};
constexpr Visit visits[]={
    {"clerk",103,5,9.39f,44.5f,-16384,38,25,320},
    {"mayor",103,5,9.39f,45.5f,-16384,815,34,418},
    {"punk",103,6,20.81f,38.12f,-24576,190,29,132},
    {"tourist",103,7,16.8f,43.1f,-12288,415,21,172},
    {"musician",103,8,14.1f,40.55f,0,240,22,194},
    {"businesswoman",103,9,20.7f,49.5f,-16384,60,30,147},
    {"constable",103,9,22.6f,43.6f,-16384,460,23,150},
    {"colonel",103,7,16.2f,45.65f,-16384,615,37,138},
    {"clerk",103,10,11.25f,46.77f,0,1110,25,139},
    {"plumber",102,11,12.6f,30.5f,0,216,27,181},
    {"mountaineer",102,11,8.8f,30.5f,-16384,545,20,129},
    {"explorer",104,12,13.2f,58.6f,-16384,460,24,105},
    {"sergeant",104,12,10.1f,59.15f,16384,172,22,170}
};
struct VisitState {
    jobs::Walker feet;
    const Visit* trip=nullptr;
    int began=0;
} trips[street::capacity];
void abandon(int i){
    if(!street::person(i) || !trips[i].trip || borough::inside(i))return;
    auto& c=borough::day.people[i];
    auto& s=bodies[i];
    if(s.mind.mood==spar::Calm){
        s.personal.homeX=float(c.tripHomeX);s.personal.homeZ=float(c.tripHomeZ);
        s.personal.displaced=true;
    }
    if(cfg_testing())log("town: outing interrupted item %d",i);
    trips[i]={};c.phase=0;c.stop=0;
}
bool commute(size_t k,uint8_t* it,uint8_t* lara){
    auto& npc=g_npc[k];
    const int i=npc.item;
    if(!street::person(i) || !street::state().cabinBytes || i>=66 || i<25 || g_sess.level!=0)return false;
    auto& c=borough::day.people[i];
    auto& state=trips[i];
    auto& s=bodies[i];
    const auto& d=g_script.npcs[k];
    const int now=borough::day.ticks;
    const auto current=street_pose(it),player=street_pose(lara);
    const float range=std::hypot(player.x-current.x,player.z-current.z);
    if(!freeActor(npc) || g_scene.on || g_run.on || s.routine.active || life::live.speaker==i){
        if(state.trip)abandon(i);
        return false;
    }
    if(!state.trip){
        if(ledger::due(i) || borough::shaken(i) || range<1200 || s.personal.displaced || !peaceful() || c.today.duty==town::Night ||
           life::rest(i,range<2350) || !d.has_near || std::hypot(current.x-d.x*1024,current.z-d.z*1024)>340)return false;
        for(const auto& v:visits){
            if(d.id!=v.id || now<v.start || (now-v.start)%(v.period*90)>=178 ||
               at<int16_t>(it,tr1::ITEM_ROOM)!=v.room)continue;
            int away=0;bool busy=false;
            for(auto& t:trips)if(t.trip){++away;if(v.stop==5 && t.trip->stop==5)busy=true;}
            if(away>=5 || busy)continue;
            if(v.stop==5 && (c.today.minute/60%24<7 || c.today.minute/60%24>=18))continue;
            c.tripHomeX=int(current.x);c.tripHomeZ=int(current.z);
            c.phase=1;c.stop=v.stop;
            state.trip=&v;state.began=now;state.feet={};s.pace={};
            if(cfg_testing())log("town: %s left post for %d",v.id,v.stop);
            break;
        }
        if(!state.trip)return false;
    }
    const auto& v=*state.trip;
    const auto slot=street::state().slots[i];
    auto& frame=s.body.out;
    street::Frame rest{};
    if(!read_pose(npc.base+(std::max)(0,d.anim_idle),-1,street::state().rigs[slot.oid].n,rest)){
        abandon(i);return false;
    }
    npc.route_moving=false;npc.route_anim=0;
    frame=rest;
    if(c.phase==2 && now>=c.until)c.phase=4;
    if(c.phase==2){
        if(auto clip=poses::bank().find(slot.oid,"daily.listen")){
            auto f=clip->sample((1-float(c.until-now)/v.stay)*(clip->size()-1));
            const float mix=errands::ease(float((std::min)(c.until-now,now+v.stay-c.until))/15);
            street::blend(frame,rest,f,mix);
        }
    }else{
        const bool back=c.phase==4;
        if(!jobs::walk(state.feet,k,it,lara,back?c.tripHomeX:int(v.x*1024),back?c.tripHomeZ:int(v.z*1024),
                       back?npc.home_yaw:int16_t(v.yaw),false,frame) || now-state.began>v.stay+780){
            abandon(i);return false;
        }
        if(state.feet.arrived){
            if(back){
                if(cfg_testing())log("town: %s returned to post",v.id);
                c.phase=c.stop=0;state={};
                npc_set_anim(it,npc.base+(std::max)(0,d.anim_idle));
                return true;
            }
            c.phase=2;c.until=now+v.stay;state.feet={};
            if(v.stop==5){
                auto& flags=at<uint16_t>(it,tr1::ITEM_FLAGS);
                c.doorFlags=flags&tr1::ITEM_STATUS_MASK;
                flags|=tr1::ITEM_STATUS_MASK;
                c.indoors=true;c.phase=3;
                if(cfg_testing())log("town: %s entered town hall",v.id);
                return true;
            }
        }
    }
    std::memcpy(frame.bounds,rest.bounds,sizeof(rest.bounds));
    update_body(it,i,s);
    return true;
}
