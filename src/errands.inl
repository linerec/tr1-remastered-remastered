// Included inside habits, after the ordinary routine stop/restore helpers: a walk of somebody who has left his place, and
// what is drawn at Home beside the level's own things: the desk, the table in the cafe, the works on the hill.
namespace jobs {
struct Walker {
    int homeX=0,homeZ=0,waypoint=0,blocked=0;
    bool arrived=false,drawn=false;
    float travel=0;
};
void reset(){
    dressing::reset();
    props::channel().publish({});
    props::channel().available=false;
}
bool walk(Walker& w,size_t k,uint8_t* it,uint8_t* lara,int x,int z,int16_t face,bool via,street::Frame& frame){
    const int i=g_npc[k].item;
    const auto p=street_pose(it);
    const float dx=x-p.x,dz=z-p.z,gap=std::hypot(dx,dz);
    auto& yaw=at<int16_t>(it,tr1::ITEM_ROT_Y);
    int16_t target=gap>3?yaw_to(dx,dz):face;
    if(gap<=3 && via){++w.waypoint;return true;}
    yaw=turn_toward(yaw,target,0x590);
    if(gap<=3){
        w.arrived=yaw==face;
        bodies[i].pace={};
        return true;
    }
    if(std::abs(int(int16_t(yaw-target)))>=0x740)return true;
    const float stride=std::fmin(gap,std::fmax(1.f,bodies[i].pace.advance(24.f,via?gap+380:gap)));
    if(social::step(k,it,lara,dx*stride/gap,dz*stride/gap)){
        auto q=street_pose(it);
        w.travel+=std::hypot(q.x-p.x,q.z-p.z);
        w.blocked=0;
        stroll_pose(street::state().slots[i].oid,frame,w.travel,via?gap+380:gap);
    }else if(++w.blocked>32){
        if(cfg_testing())log("town: blocked %d at %.0f %.0f going %d %d",i,p.x,p.z,x,z);
        return false;
    }
    return true;
}
void finishTick(){
    props::Scene scene;
    if(story::state().inHome && rock_mod.on){
        const GameWorld w;
        const auto here=street_pose(tr1::lara_item());
        if(std::fabs(here.y+1280)<750 && std::hypot(here.x-furniture::kDeskX,here.z-furniture::kDeskZ)<8600){
            const auto stage=cinema_cue();
            const int ms=stage?line_clock(GetTickCount64()):0;
            const float filmed=film_live::telephone();             // a film in the study: its script says when she takes it
            const bool ink=stage && stage->body=="ink";
            float hold=0;
            if(filmed>=0)hold=filmed;
            else if(stage){
                if(stage->body=="phone" || ink)hold=1;
                if(stage->body=="lift")hold=acting::ease((ms-stage->duration+1110)/1030.f);
                if(stage->body=="hook")hold=acting::ease((1110-ms)/1030.f);
            }else if(phone::speaking_at(0))hold=1;
            auto actor=tr1::lara_item();
            const float rad=at<int16_t>(actor,tr1::ITEM_ROT_Y)*3.14159265f/32768.f;
            street::V feet{float(at<int32_t>(actor,tr1::ITEM_POS_X)),float(at<int32_t>(actor,tr1::ITEM_POS_Y)),
                           float(at<int32_t>(actor,tr1::ITEM_POS_Z))};
            street::V offset{};
            props::Fit fit{};
            const bool fitted=hold>0 && dressing::wristOffset(actor,rad,offset,&fit);
            scene.writingDesk(dressing::phone,hold,feet,rad,ink,shot_clock(ms),fitted?&offset:nullptr,fitted && filmed>=0?&fit:nullptr);
            if (filmed>=0) scene.phoneGrip=(std::max)(0.f,film_live::receiverGrip());
        }
        // The telephone in the hall, on the small table beside the front door (house_doors.h): the same one, turned round.
        if(std::fabs(here.y-2560)<900 && std::hypot(here.x-58262,here.z-42600)<11000 && !cinema_cue()){
            static propfx::Cable cord;
            auto actor=tr1::lara_item();
            const float hold=phone::speaking_at(1)?1.f:0.f, rad=at<int16_t>(actor,tr1::ITEM_ROT_Y)*3.14159265f/32768.f;
            const street::V feet{float(at<int32_t>(actor,tr1::ITEM_POS_X)),float(at<int32_t>(actor,tr1::ITEM_POS_Y)),
                                 float(at<int32_t>(actor,tr1::ITEM_POS_Z))};
            street::V offset{};
            const bool fitted=hold>0 && dressing::wristOffset(actor,rad,offset);
            scene.telephone(cord,{58262,doors::kTableTop,42600},-1.f,{doors::kTableX-.5f*doors::kTableDeep,doors::kTableTop-4,.5f*(doors::kTableZ0+doors::kTableZ1)},
                            .5f*doors::kTableDeep,.5f*(doors::kTableZ1-doors::kTableZ0),hold,feet,rad,fitted?&offset:nullptr);
        }
        // The hall table with Winston's post.
        if(std::fabs(here.y-post::kTable[1])<1300 && std::hypot(here.x-post::kTable[0],here.z-post::kTable[2])<16000){
            post::Lying q[10];
            const int n=post::lying(q,10);
            uint8_t kinds[10];bool read[10];
            for(int i=0;i<n;++i){kinds[i]=q[i].kind;read[i]=q[i].read;}
            const bool own = !dressing::tableInRoom() && props::modelsReady().load();
            scene.hallPost({post::kTable[0],post::kTable[1]-post::kHigh,post::kTable[2]},{post::kTable[0],post::kTable[1],post::kTable[2]+205},own,kinds,read,n);
        }
        // The things on the table lie there from the telephone call until she has hired somebody.
        const auto& seat=stage_set::now();
        const auto c=cinema_cue();
        if(seat.on && std::hypot(here.x-seat.x,here.z-seat.z)<16000 && w.flag("prologue") && w.flag("called") && !w.flag("hired") && !w.flag("gate_open")){
            scene.lounge(c && c->glass=="video"?(std::min)(41,line_clock(GetTickCount64())*15/1000):-1,seat);
            scene.counter(w.seen("hill_call") && !w.flag("briefed"),!w.flag("briefed"),seat);
            if(c && c->body=="cheque")scene.cheque(.36f*shot_clock(line_clock(GetTickCount64())),seat);
            else if(c && c->slate>=24 && c->slate<=31)scene.cheque(3000.f,seat);
        }
        // The builders' barrier on the terrace before the Great Wall: only where the tower's door with its own barrier is not there.
        if(!w.flag("tr1_complete") && !filmplay::live() && !home_gate::tower_stands() && std::hypot(here.x-153600,here.z-36864)<12500)scene.works(153600,36864);
        if(std::fabs(here.x-77394)<62000 && std::fabs(here.z-48077)<62000)scene.towerClock(year::hour());
    }
    dressing::update(scene);
    props::channel().publish(scene);
}
} // namespace jobs
