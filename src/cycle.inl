// Inside bike.cpp. The roadster has its own state, no motor sound or motorbike animation IDs.
namespace road {
constexpr int object=118, item=240, chassis=1407, rider=1408;
struct Session {
    bool ready=false, request=false, stop=false, seen=false;
    int frame=0, side=1, missed=0, intro=0, still=0;
    float dx=0, dz=0, angle=0, crank=0, floor=0;
    int16_t mouse=0;
    Phase phase=PARKED;
    bike::State s;
    cycle::Hop hop;
    bool active() const { return ready && (request || phase!=PARKED); }
};
Session ride;
void reset(){
    if (ride.active()) vehicle_field(0);
    if (ride.seen) sound::stop("cycle_again");
    ride=Session{};
    poses::bank().clips.clear();
}
void __fastcall parked(int16_t number,uint8_t* lara,uint8_t* coll) {
    if (ride.ready && number==item && !ride.active() && !drive.active()) collision(number,lara,coll);
}
void put(int16_t seed=-1){
    auto it=item_at(item);
    auto& s=ride.s;
    at<int32_t>(it,tr1::ITEM_POS_X)=whole(s.x);
    at<int32_t>(it,tr1::ITEM_POS_Y)=whole(s.y());
    at<int32_t>(it,tr1::ITEM_POS_Z)=whole(s.z);
    at<int16_t>(it,tr1::ITEM_ROT_Y)=units(s.yaw);
    at<int16_t>(it,tr1::ITEM_ROT_X)=units(s.pitch());
    at<int16_t>(it,ITEM_ROT_Z)=units(s.lean);
    int16_t room=seed>=0 ? seed : at<int16_t>(it,tr1::ITEM_ROOM);
    GameWorld::sector(whole(s.x),whole(s.y())-280,whole(s.z),&room);
    new_room(item,room);
    uint8_t* data=at<uint8_t*>(anim_rec(chassis),0);
    const float axis[3]={0,-.95106f,-.30902f};
    float m[3][3];
    turn_about(axis,-.35f*s.steer,m);
    street::Mat turn{{m[0][0],m[1][0],m[2][0]}, {m[0][1],m[1][1],m[2][1]}, {m[0][2],m[1][2],m[2][2]}};
    auto rot=[](float x){return (uint32_t(std::lround(x*512/kPi))&1023)<<20;};
    at<uint32_t>(data,24)=street::encode(turn);
    at<uint32_t>(data,28)=rot(-s.spin_f/146);
    at<uint32_t>(data,32)=rot(-s.spin_r/146);
    at<uint32_t>(data,36)=rot(-ride.crank);
    at<uint32_t>(data,40)=at<uint32_t>(data,44)=rot(ride.crank);
    std::memcpy(data+48,data,48);
}
void load(){
    if (!street::state().ready || !street::state().sparring) return;
    wchar_t path[MAX_PATH];
    FILE* f=nullptr;
    swprintf_s(path,L"%ls\\DATA\\GYM.PDP",module_dir());
    if (_wfopen_s(&f,path,L"rb") || !f) return;
    std::fseek(f,0,SEEK_END);
    long size=std::ftell(f);
    std::fclose(f);
    swprintf_s(path,L"%ls\\DATA\\GYM.MOT",module_dir());
    if (_wfopen_s(&f,path,L"rb") || !f) return;
    bool ok=poses::bank().read(f,size);
    std::fclose(f);
    if (!ok) { log("motion: mismatched bank, ignoring"); return; }
    auto o=g_base+tr1::RVA_OBJECTS+object*tr1::OBJECT_STRIDE;
    if (!(at<uint16_t>(o,tr1::OBJECT_FLAGS)&1) || at<int16_t>(o,tr1::OBJECT_NMESHES)!=7 ||
        at<int16_t>(o,tr1::OBJECT_ANIM_INDEX)!=chassis || at<int16_t>(item_at(item),tr1::ITEM_OBJECT)!=object ||
        at<int16_t>(anim_rec(rider),ANIM_STATE)!=85) return;
    for (int a:{chassis,rider}) {
        auto p=at<uint8_t*>(anim_rec(a),0);
        if (!p || at<int16_t>(p,18)!=(a==chassis ? 7 : 15) || at<int16_t>(anim_rec(a),tr1::ANIM_FRAME_END)!=first_frame(a)) return;
    }
    for (auto name:{"cycle.mount.left","cycle.mount.right","cycle.dismount.left","cycle.dismount.right",
                    "cycle.pedal","cycle.compress","cycle.air"}) {
        auto k=poses::bank().find(0,name);
        if (!k || k->at(0).n!=15 || (k->loop ? k->size()!=40 : k->size()<2)) return;
    }
    at<void*>(o,tr1::OBJECT_CONTROL)=reinterpret_cast<void*>(&control_none);
    at<void*>(o,tr1::OBJECT_COLLISION)=reinterpret_cast<void*>(&parked);
    at<int16_t>(o,OBJECT_SHADOW)=122;
    auto it=item_at(item);
    const float x=float(at<int32_t>(it,tr1::ITEM_POS_X)), y=float(at<int32_t>(it,tr1::ITEM_POS_Y)),
                z=float(at<int32_t>(it,tr1::ITEM_POS_Z));
    GameWorld w(at<int16_t>(it,tr1::ITEM_ROOM),x,y,z,875);
    bike::place(ride.s,w,x,y,z,radians(at<int16_t>(it,tr1::ITEM_ROT_Y)),cycle::axle);
    ride.ready=true;
    put();
    log("cycle: roadster ready at %.2f %.2f with %zu named motions",x/1024,z/1024,poses::bank().clips.size());
}
bool close_to(uint8_t* lara,float distance){
    if (!ride.ready || !lara || lara!=g_loaded_item || drive.active() || g_ride.phase!=PARKED ||
        ride.phase!=PARKED || at<int16_t>(tr1::lara_info(),tr1::INFO_WATER_STATUS)!=0 ||
        at<int16_t>(lara,tr1::ITEM_ROOM)!=at<int16_t>(item_at(item),tr1::ITEM_ROOM)) return false;
    auto& s=ride.s;
    float dx=at<int32_t>(lara,tr1::ITEM_POS_X)-s.x, dz=at<int32_t>(lara,tr1::ITEM_POS_Z)-s.z;
    if (std::fabs(at<int32_t>(lara,tr1::ITEM_POS_Y)-s.y())>220 || std::hypot(dx,dz)>distance) return false;
    GameWorld w(at<int16_t>(item_at(item),tr1::ITEM_ROOM),s.x,s.y(),s.z,810);
    for(int j=1;j<=8;++j) {
        auto g=w.at(s.x+dx*j/8,s.y(),s.z+dz*j/8);
        if(g.wall || std::fabs(g.floor-s.y())>230) return false;
    }
    return true;
}
int offer(){
    if (!ride.ready || ride.request) return 0;
    if (ride.phase==RIDING) return ride.stop ? 0 : ride.s.ground() && std::fabs(ride.s.speed)<18 ? 2 : 3;
    auto lara=tr1::lara_item();
    if (!close_to(lara,800) || at<int16_t>(tr1::lara_info(),tr1::INFO_GUN_STATUS)!=0 ||
        (at<uint16_t>(lara,tr1::ITEM_FLAGS)&tr1::ITEM_AIRBORNE)) return 0;
    return 1;
}
void vehicle(bool on){
    vehicle_field(on?1:0);
    if (!modern()) return;
    auto& yaw=global<int16_t>(tr1::RVA_MOVE_REF_YAW);
    ride.mouse=(&yaw)[1]=yaw=int16_t(yaw+(on?-1:1)*units(ride.s.yaw));
}
void leave(uint8_t* lara){
    street::state().rider={};
    ride.phase=PARKED;
    ride.request=ride.stop=false;
    ride.s.speed=ride.s.lean=ride.s.steer=0;
    ride.hop={};
    vehicle(false);
    stand_up(lara);
    update_her_room(lara);
    put();
    veh_rt::rest_boarding();
    log("cycle: dismounted");
}
void pose(uint8_t* lara,const street::Frame& key,float dx,float dz,float angle) {
    auto& s=ride.s;
    at<int32_t>(lara,tr1::ITEM_POS_X)=whole(s.x+dx);
    at<int32_t>(lara,tr1::ITEM_POS_Y)=whole(s.y());
    at<int32_t>(lara,tr1::ITEM_POS_Z)=whole(s.z+dz);
    at<int16_t>(lara,tr1::ITEM_ROT_X)=units(s.pitch());
    at<int16_t>(lara,tr1::ITEM_ROT_Y)=units(s.yaw+angle);
    at<int16_t>(lara,ITEM_ROT_Z)=units(s.lean);
    at<int16_t>(lara,tr1::ITEM_SPEED)=int16_t(whole(s.speed));
    at<int16_t>(lara,tr1::ITEM_FALL_SPEED)=0;
    at<uint16_t>(lara,tr1::ITEM_FLAGS)&=uint16_t(~tr1::ITEM_AIRBORNE);
    global<int16_t>(tr1::RVA_MOVE_ANGLE)=units(s.dir);
    auto data=at<uint8_t*>(anim_rec(rider),0);
    std::memcpy(data,&key,80);
    std::memcpy(data+80,&key,80);
    at<int16_t>(lara,tr1::ITEM_ANIM)=rider;
    at<int16_t>(lara,tr1::ITEM_FRAME)=first_frame(rider);
    at<int16_t>(lara,tr1::ITEM_STATE)=at<int16_t>(lara,tr1::ITEM_GOAL)=85;
    update_her_room(lara);
    global<int32_t>(RVA_CAMERA_DISTANCE)=1480;
    if (modern()) {
        auto& yaw=global<int16_t>(tr1::RVA_MOVE_REF_YAW);
        ride.still=yaw==ride.mouse ? ride.still+1 : 0;
        if (ride.phase==GETTING_ON || (ride.still>32 && std::fabs(s.speed)>8))
            (&yaw)[1]=yaw=int16_t(yaw-yaw/10);
        ride.mouse=yaw;
    }
}
bool tick(uint8_t* lara){
    auto& r=ride;
    r.missed=0;
    auto& s=r.s;
    if (at<int16_t>(lara,tr1::ITEM_HITPOINTS)<=0) { leave(lara);return false; }
    if (r.request) {
        r.request=false;
        if (offer()!=1) return false;
        r.dx=at<int32_t>(lara,tr1::ITEM_POS_X)-s.x;
        r.dz=at<int32_t>(lara,tr1::ITEM_POS_Z)-s.z;
        r.angle=bike::wrap(radians(at<int16_t>(lara,tr1::ITEM_ROT_Y))-s.yaw);
        r.side=r.dx*std::cos(s.yaw)-r.dz*std::sin(s.yaw)<0 ? -1 : 1;
        r.phase=GETTING_ON;
        r.frame=0;
        at<int16_t>(tr1::lara_info(),tr1::INFO_GUN_STATUS)=1;
        std::memset(tr1::lara_info()+INFO_HEAD_Y,0,12);
        vehicle(true);
        sound::play("cycle_bell");
        log("cycle: mounting, side %d",r.side);
    }
    if (r.phase==GETTING_ON || r.phase==GETTING_OFF) {
        bool on=r.phase==GETTING_ON;
        const char* name=on ? (r.side<0?"cycle.mount.left":"cycle.mount.right") :
                              (r.side<0?"cycle.dismount.left":"cycle.dismount.right");
        const auto& clip=*poses::bank().find(0,name);
        float u=ease(float(r.frame),0,float(clip.size()-1));
        float away=on?1-u:u;
        pose(lara,clip.at(r.frame),r.dx*away,r.dz*away,r.angle*away);
        if (++r.frame>=clip.size()) {
            if (on) { r.phase=RIDING; log("cycle: riding"); }
            else {
                at<int32_t>(lara,tr1::ITEM_POS_Y)=whole(r.floor);
                leave(lara);
            }
        }
        return true;
    }
    const bool enabled=!menu_is_open() && !input_gate_active() && !quest_scene_on() && !r.stop;
    auto in=enabled?read_controls():bike::halt(s);
    bool down=in.hand || (game_focused() && (GetAsyncKeyState(VK_SPACE)&0x8000));
    in.hand=false;
    int16_t room=at<int16_t>(lara,tr1::ITEM_ROOM);
    GameWorld w(room,s.x,s.y(),s.z,890);
    w.vehicleItem=item;
    w.motion=true;
    const street::Pose before{s.x,s.y(),s.z,s.yaw};
    bool takeoff=r.hop.update(s,down,enabled);
    if (takeoff) {
        log("cycle: jump %.1f at y %.1f",-s.vf,s.y());
        sound::play("cycle_lift");
    }
    float roll=s.spin_f;
    static const bike::Tuning tune=[]{auto t=cycle::tuning();speeds::quicken(t);return t;}();
    bike::step(s,in,w,tune,0);
    auto& traffic=street::state();
    traffic.drag=0;
    street_contact(item,object,before,{s.x,s.y(),s.z,s.yaw},true);
    s.speed*=1-traffic.drag;
    traffic.rider={{s.x,s.y(),s.z,s.yaw},s.speed,object};
    if (s.crash>0 && w.contactedCar) street_crash(lara,s.crash,false,w.contactedCar);
    if (!s.ground()) {
        int16_t ceilingRoom=room;
        auto sec=GameWorld::sector(whole(s.x),whole(s.y())-360,whole(s.z),&ceilingRoom);
        int top=reinterpret_cast<int(__fastcall*)(void*,int,int,int)>(g_base+tr1::RVA_GET_CEILING)(
            sec,whole(s.x),whole(s.y())-360,whole(s.z));
        if (top!=tr1::NO_HEIGHT && s.y()<top+874 && s.vf<0) {
            s.vf=s.vr=0;
        }
    }
    if (s.landed>16 && !r.hop.landing) {
        r.hop.landing=6;
        sound::play("cycle_land");
        log("cycle: landed at y %.1f",s.y());
    }
    if(in.gas>.08f && s.ground() && !r.hop.charge)
        r.crank=std::fmod(r.crank+(s.spin_f-roll)/335.f+2*kPi,2*kPi);
    if (r.stop && s.ground() && std::fabs(s.speed)<1) {
        if (!bike::room_beside(s,w,r.side,338,&r.floor)) r.side=-r.side;
        if (bike::room_beside(s,w,r.side,338,&r.floor)) {
            r.dx=338*r.side*std::cos(s.yaw);
            r.dz=-338*r.side*std::sin(s.yaw);
            r.angle=0;
            r.phase=GETTING_OFF;
            r.frame=0;
            r.crank=s.speed=s.lean=s.steer=0;
        } else {
            r.stop=false;
            if(!off_in_the_dark(s.x,s.y(),s.z,at<int16_t>(lara,tr1::ITEM_ROOM),[]{if(tr1::lara_item())leave(tr1::lara_item());veh_rt::rest_boarding();}))street::state().blocked=1;
        }
    }
    float phase=r.crank*40/(2*kPi);
    auto f=poses::bank().find(0,"cycle.pedal")->sample(phase);
    const float tuck=r.hop.tuck();
    if (!s.ground() || tuck>0) {
        auto b=poses::bank().find(0,s.ground()?"cycle.compress":"cycle.air")->sample(phase);
        street::blend(f,f,b,s.ground()?tuck:1.f);
    }
    put(room);
    pose(lara,f,0,0,0);
    if (cfg_testing() && (r.hop.charge==cycle::compress || !s.ground()) && (++r.frame%4==0))
        log("cycle: y %.0f charge %d v %.0f crank %.2f",s.y(),r.hop.charge,s.speed,r.crank);
    return true;
}
} // namespace road
