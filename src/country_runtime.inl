// Use existing townspeople and their animation slots, chat identity and
// memory. No extra PHD items or writes to the game's save format.
namespace rounds {
struct Binding {
    int row=-1,other=-1;
    Npc old;
    int said=-1;
};
Binding cast[country::count];
bool checked=false;
size_t talks=0,zones=0,topics=0;

void reset(){
    if(!checked)return;
    for(auto& b:cast){
        if(b.row>=0){
            std::swap(g_script.npcs[b.row].id,g_script.npcs[b.other].id);
            g_script.npcs[b.row]=b.old;
        }
        b=Binding();
    }
    g_script.talks.resize(talks);
    g_script.zones.resize(zones);
    g_script.topics.resize(topics);
    checked=false;
}

void start(){
    if(checked || !story::state().inHome || g_sess.level!=0 || !street::state().ready)return;
    checked=true;
    talks=g_script.talks.size();
    zones=g_script.zones.size();
    topics=g_script.topics.size();
    if(*reinterpret_cast<int16_t*>(g_base+tr1::RVA_ROOM_COUNT)!=253)return;
    int16_t room=230;
    if(floor_at(150*1024+512,-6200,322*1024+512,&room)!=-5888 || room!=230)return;
    const bool ko=!_wcsicmp(g_lang,L"ko");
    for(int n=0;n<country::count;++n){
        const auto& a=country::rounds[n];
        // A scenery recipe can put a gunman or warrior under an arbitrary
        // ambient ID. Cast a complete civilian rig, including the original
        // PHY2 slot and all walk/idle clips. Swap the two script identities
        // before journal binding so nobody shares a name or memory.
        constexpr int wanted[]={7,148,16,7};
        const int other=g_script.npc_index(a.resident);
        if(other<0 || g_script.talk_index(country::key(a,0))>=0)continue;
        int k=-1;
        for(int j=int(g_npc.size())-1;j>=0;--j){
            const auto& candidate=g_script.npcs[j];
            const int item=g_npc[j].item;
            if(candidate.object!=wanted[n] || g_npc[j].site>=0 || candidate.id.rfind("wb_pedestrian_",0)!=0 ||
               candidate.reach!=0 || candidate.anim_walk<0 || !street::person(item) ||
               street::state().slots[item].oid!=wanted[n] || street::owned(item) ||
               veh_rt::is_runtime_controlled(item))continue;
            bool reserved=false;
            for(const auto& role:country::rounds)if(candidate.id==role.resident)reserved=true;
            if(reserved)continue;
            k=j;break;
        }
        if(k<0)continue;
        auto& r=g_npc[k];
        auto& d=g_script.npcs[k];
        if(!street::person(r.item) || street::owned(r.item) || d.anim_walk<0 ||
           veh_rt::is_runtime_controlled(r.item))continue;
        auto it=item_at(r.item);
        const auto& initial=a.stops[0];
        room=int16_t(a.room);
        int x=int(initial.x*kBlock),z=int(initial.z*kBlock),ceiling=0;
        int y=floor_at(x,0,z,&room,&ceiling);
        if(room!=a.room || y==tr1::NO_HEIGHT || ceiling==tr1::NO_HEIGHT || y-ceiling<960)continue;
        auto& b=cast[n];
        b.row=k;
        b.old=d;
        b.other=other;
        std::swap(d.id,g_script.npcs[other].id);
        r.site=n;
        d.name=a.name.get(ko);
        d.look=1.79;
        d.reach=1.7;
        d.route.assign(a.stops,a.stops+3);
        d.route_back=true;
        if(at<int16_t>(it,tr1::ITEM_ROOM)!=a.room){
            at<int32_t>(it,tr1::ITEM_POS_X)=x;
            at<int32_t>(it,tr1::ITEM_POS_Z)=z;
            at<int32_t>(it,tr1::ITEM_POS_Y)=y;
            at<int16_t>(it,tr1::ITEM_ROT_Y)=yaw_of(initial.deg);
            reinterpret_cast<NewRoomFn>(g_base+tr1::RVA_ITEM_NEW_ROOM)(r.item,room);
        }
        country::append(g_script,a,ko);
        if(cfg_testing())log("downs: %s bound item %d in room %d rig %d",a.id,r.item,a.room,d.object);
    }
    g_zone_armed.resize(g_script.zones.size(),1);
}

// Never change destination halfway along a leg. Adjust dwell and the next
// round on arrival. Each person favours a different stopping place by shift.
void arrive(NpcRun& r){
    if(r.site<0)return;
    const int shift=country::shift(town::minutes(borough::day.ticks));
    if(r.route.target==shift)r.route.wait_ticks+=shift==2?390:150;
    if(cfg_testing())log("downs: item %d at stop %d shift %d",r.item,r.route.target,shift);
}

void nearby(){
    if(!checked)return;
    const int shift=country::shift(town::minutes(borough::day.ticks));
    for(int n=0;n<country::count;++n){
        auto& b=cast[n];
        if(b.row<0 || b.said==shift)continue;
        const auto& r=g_npc[b.row];
        if(!r.route.waiting || !r.route.advance || grounded_npc(r.item) || borough::shaken(r.item))continue;
        const auto& a=country::rounds[n];
        const bool ko=!_wcsicmp(g_lang,L"ko");
        if(borough::record(r.item,a.name.get(ko),a.overheard[shift].get(ko)))b.said=shift;
    }
}
void publish(objectives::Page& page,uint8_t* lara,bool show,const World& world){
    if(!checked)return;
    for(int n=0;n<country::count && page.count<objectives::capacity;++n){
        auto& b=cast[n];
        if(b.row<0)continue;
        const auto& a=country::rounds[n];
        const int step=country::progress(a,world);
        if(step==4){++page.errands;continue;}
        objectives::Pin pin;
        pin.goal=objectives::Goal::Errand;
        if(step==1 || step==2){
            const auto& c=a.clues[step-1];
            pin.x=int(c.x*kBlock);
            pin.z=int(c.z*kBlock);
            pin.y=c.y-540;
            set_wstr(pin.name,40,c.action.get(page.ko));
        }else{
            const auto& r=g_npc[b.row];
            if(r.item<0 || grounded_npc(r.item))continue;
            auto it=item_at(r.item);
            pin.x=at<int32_t>(it,tr1::ITEM_POS_X);
            pin.z=at<int32_t>(it,tr1::ITEM_POS_Z);
            pin.y=at<int32_t>(it,tr1::ITEM_POS_Y)-g_script.npcs[b.row].eye-220;
            if(step==0)set_wstr(pin.name,40,a.title.get(page.ko));
            else set_wstr(pin.name,40,std::wstring(page.ko?L"\ubcf4\uace0 \u00b7 ":L"Report to ")+a.name.get(page.ko));
        }
        const double distance=std::hypot(pin.x-at<int32_t>(lara,tr1::ITEM_POS_X),pin.z-at<int32_t>(lara,tr1::ITEM_POS_Z));
        if(!step && distance>12288)continue; // discover locally, track accepted work anywhere
        pin.visible=show && distance<6800 && std::abs(pin.y-at<int32_t>(lara,tr1::ITEM_POS_Y))<4000;
        page.pins[page.count++]=pin;
    }
}
bool focused(int item){
    if(item<0 || !checked)return false;
    for(const auto& b:cast)if(b.row>=0 && g_npc[b.row].item==item)return true;
    return false;
}

// Reuse the resident motion catalogue. The same hand and alarm checks
// that govern the rest of town also apply on a working round.
unsigned task(int site,int stop,uint64_t available){
    constexpr const char* jobs[country::count][3]={
        {"inspect_ground","study_sign","check_time"},
        {"brush_sleeve","wipe_brow","inspect_ground"},
        {"check_time","study_sign","look_for_landmark"},
        {"study_sign","scan_street","take_in_view"}
    };
    if(site<0 || site>=country::count || stop<0 || stop>=3)return 0;
    for(const auto& a:daily::library)
        if((available&daily::bit(a.id)) && !std::strcmp(a.name,jobs[site][stop]))return a.id;
    return 0;
}
void inspect(){
    for(int n=0;n<country::count;++n){
        const int k=cast[n].row;
        if(k<0)continue;
        const auto& a=country::rounds[n];
        const auto& r=g_npc[k];
        const auto p=street_pose(item_at(r.item));
        log("downs: %s item %d at %.0f %.0f %.0f room %d step %d stop %d",a.id,r.item,p.x,p.y,p.z,
            int(at<int16_t>(item_at(r.item),tr1::ITEM_ROOM)),country::progress(a,GameWorld{}),r.route.target);
    }
}
} // rounds
