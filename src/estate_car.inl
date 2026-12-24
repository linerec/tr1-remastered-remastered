// Included once, inside bike.cpp. Uses the Home mod's vehicle input and world interface.
struct EstateSession {
    bool ready=false, request=false, stop=false;
    int item=-1, object=-1, anim=-1, frame=0, missed=0;
    Phase phase=PARKED;
    estate::Car car,homeCar;
    int candidate=239,side=1,requested=-1;
    bool transfer=false;
    float offsetX=0, offsetZ=0, angle=0;
    int16_t cameraYaw=0;
    int still=0;
    bool active() const {return ready && (request || phase!=PARKED);}
};
EstateSession drive;
constexpr int climbTicks=36;
uint8_t* estateObject(){return g_base+tr1::RVA_OBJECTS+drive.object*tr1::OBJECT_STRIDE;}
void estate_pose(float door){
    if(drive.item!=street::wagon)return; // Only the estate car has wheel joints.
    // Root, two steered wheels, rear pair, driver's door on the A pillar.
    uint8_t* const frame=*reinterpret_cast<uint8_t**>(anim_rec(at<int16_t>(estateObject(),tr1::OBJECT_ANIM_INDEX)));
    auto pack=[](float a){return static_cast<uint32_t>(std::lround(a*512.f/kPi))&1023u;};
    for(int i=1;i<=5;++i){
        const float x=i==5?0:drive.car.spin;
        const float yaw=i==5?-door*1.22f:i<=2?drive.car.steer*.512f:0.f;
        at<uint32_t>(frame,20+4*i)=(pack(x)<<20)|(pack(yaw)<<10);
    }
}
void __fastcall estate_collision(int16_t num,uint8_t* lara,uint8_t* coll){
    if(!drive.ready||num!=street::wagon||drive.active())return;
    // The common collision path checks the bike's phase. Parked car is solid on foot.
    collision(num,lara,coll);
}
void estate_reset(){
    resident_skin::clear();
    if(drive.active())vehicle_field(0);
    street::reset();
    drive=EstateSession();
}
void estate_load(int level){
    if(level!=0)return;
    wchar_t path[MAX_PATH];
    swprintf_s(path,L"%ls\\DATA\\GYM.DRV",module_dir());
    FILE* f=nullptr;
    if(_wfopen_s(&f,path,L"rb")!=0||!f){
        veh_rt::on_level_load(level, nullptr, 0, g_data.ready ? g_data.anim : -1);
        return;
    }
    // Capture full GYM.DRV bytes for VEH2 trailer validation before closing
    std::vector<uint8_t> drv_all;
    {
        std::fseek(f, 0, SEEK_END);
        const long drv_sz = std::ftell(f);
        std::fseek(f, 0, SEEK_SET);
        if (drv_sz > 0 && drv_sz < 8 * 1024 * 1024) {
            drv_all.resize(static_cast<size_t>(drv_sz));
            std::fread(drv_all.data(), 1, drv_all.size(), f);
            std::fseek(f, 0, SEEK_SET);
        }
    }
    int object=-1, item=-1, anim=-1;
    const int n=fscanf_s(f,"WEST90v1 %d %d %d",&object,&item,&anim);
    char endline[8];
    bool have=false;
    if(n==3&&fgets(endline,sizeof(endline),f)){
        wchar_t pdp[MAX_PATH];
        swprintf_s(pdp,L"%ls\\DATA\\GYM.PDP",module_dir());
        FILE* data=nullptr;
        if(!_wfopen_s(&data,pdp,L"rb")&&data){
            fseek(data,0,SEEK_END);
            have=street::read(f,ftell(data));
            fclose(data);
        }
    }
    fclose(f);
    veh_rt::Veh2Trailer veh2_probe{};
    const bool has_veh2 = !drv_all.empty() && veh_rt::parse_veh2_trailer(drv_all.data(), drv_all.size(), veh2_probe);
    if(n!=3||object!=140||item!=239||anim!=1214){
        veh_rt::on_level_load(level, drv_all.empty() ? nullptr : drv_all.data(), drv_all.size(), g_data.ready ? g_data.anim : -1);
        return;
    }
    drive.item=item;drive.object=object;drive.anim=anim;
    auto o=estateObject();
    const int m90_meshes = at<int16_t>(o,tr1::OBJECT_NMESHES);
    const bool m90_ok = (at<uint16_t>(o,tr1::OBJECT_FLAGS)&1) && (m90_meshes==6 || (has_veh2 && m90_meshes==29)) &&
                        (m90_meshes==29 || at<int16_t>(o,tr1::OBJECT_ANIM_INDEX)==anim-1);
    if(!m90_ok){
        veh_rt::on_level_load(level, drv_all.empty() ? nullptr : drv_all.data(), drv_all.size(), g_data.ready ? g_data.anim : -1);
        return;
    }
    auto it=item_at(item);
    if(at<int16_t>(it,tr1::ITEM_OBJECT)!=object||at<int16_t>(anim_rec(anim),ANIM_STATE)!=85||
       at<int16_t>(anim_rec(anim),tr1::ANIM_FRAME_END)-first_frame(anim)!=climbTicks||
       at<int16_t>(anim_rec(anim+1),tr1::ANIM_FRAME_END)-first_frame(anim+1)!=16){
        veh_rt::on_level_load(level, drv_all.empty() ? nullptr : drv_all.data(), drv_all.size(), g_data.ready ? g_data.anim : -1);
        return;
    }
    auto& c=drive.car;
    c.x=float(at<int32_t>(it,tr1::ITEM_POS_X));c.y=float(at<int32_t>(it,tr1::ITEM_POS_Y));c.z=float(at<int32_t>(it,tr1::ITEM_POS_Z));
    c.yaw=radians(at<int16_t>(it,tr1::ITEM_ROT_Y));
    at<void*>(o,tr1::OBJECT_CONTROL)=reinterpret_cast<void*>(&control_none);
    at<void*>(o,tr1::OBJECT_COLLISION)=reinterpret_cast<void*>(&estate_collision);
    at<int16_t>(o,OBJECT_SHADOW)=380;
    if(m90_meshes==6) estate_pose(0);
    drive.ready=true;
    drive.homeCar=c;
    if(have && street::state().cabinBytes){
        auto& s=street::state();
        wchar_t phd[MAX_PATH];
        swprintf_s(phd,L"%ls\\DATA\\GYM.PHD",module_dir());
        WIN32_FILE_ATTRIBUTE_DATA info{};
        have=GetFileAttributesExW(phd,GetFileExInfoStandard,&info) && !info.nFileSizeHigh &&
             info.nFileSizeLow==s.cabinBytes;
        for(int i=street::firstDriver;have && i<street::capacity;i++){
            const auto slot=s.slots[i];
            auto obj=g_base+tr1::RVA_OBJECTS+slot.oid*tr1::OBJECT_STRIDE;
            auto record=anim_rec(slot.anim);
            auto data=at<uint8_t*>(record,0);
            have=at<int16_t>(item_at(i),tr1::ITEM_OBJECT)==slot.oid &&
                 at<int16_t>(obj,tr1::OBJECT_ANIM_INDEX)==s.drivers[i-street::firstDriver].idle &&
                 data && at<int16_t>(data,18)==15 && at<int16_t>(data,98)==15 &&
                 at<uint8_t*>(anim_rec(slot.anim+1),0)==data+160 && !first_frame(slot.anim) &&
                 !at<int16_t>(record,tr1::ANIM_FRAME_END);
        }
        // Dual-profile check: accept legacy 3-mesh CAB2 OR upgraded 32-mesh VEH2 slots 137/139.
        for(int id=137;id<=139 && have;++id){
            const int nm=at<int16_t>(g_base+tr1::RVA_OBJECTS+id*tr1::OBJECT_STRIDE,tr1::OBJECT_NMESHES);
            if(has_veh2 && (id==137 || id==139) && nm==32) continue;
            const int animId=1418+id-137;
            auto data=at<uint8_t*>(anim_rec(animId),0);
            have=nm==3 && data && at<uint8_t*>(anim_rec(animId+1),0)==data+64 &&
                 at<int16_t>(data,18)==3 && at<int16_t>(data,50)==3;
        }
        for(int j=0;j<5 && have;++j){
            const auto move=spar::styledMoves[j];
            auto a=anim_rec(spar::firstStyle+j);
            auto data=at<uint8_t*>(a,0);
            have=data && a[8]==1 && first_frame(spar::firstStyle+j)==0 &&
                at<int16_t>(a,tr1::ANIM_FRAME_END)==spar::length[move]-1;
            for(int tick=0;have && tick<spar::length[move];++tick)
                have=at<int16_t>(data+tick*80,18)==15;
        }
        log("Westborough: cabins %s (%s)",have?"active":"mismatch", has_veh2 ? "VEH2" : "CAB2");
    }
    if(have){
        for(int i=0;i<240;i++){
            const auto slot=street::state().slots[i];
            if(!slot.anim&&!street::fleet(i))continue;
            const int id=at<int16_t>(item_at(i),tr1::ITEM_OBJECT);
            if(street::fleet(i)){if(!street::trafficModel(id))have=false;}
            else if(id!=slot.oid)have=false;
        }
        if(have){
            for(int j=1216;j<1228;j++)if(at<int16_t>(anim_rec(j),tr1::ANIM_FRAME_END)!=(j%2?16:36))have=false;
        }
        street::state().ready=have;
        log("Westborough: Traffic v2 %s, 46 road vehicles, 168 physical NPCs",have?"active":"data mismatch");
    }
    veh_rt::on_level_load(level, drv_all.empty() ? nullptr : drv_all.data(), drv_all.size(), g_data.ready ? g_data.anim : -1);
    log("Westborough: 90 in room %d, %.2f %.2f; driver animations %d and %d",at<int16_t>(it,tr1::ITEM_ROOM),
           c.x/1024,c.z/1024,anim,anim+1);
}
estate::Car estate_from_item(int item){
    auto it=item_at(item);
    estate::Car c;
    c.model=at<int16_t>(it,tr1::ITEM_OBJECT);
    c.x=float(at<int32_t>(it,tr1::ITEM_POS_X));c.y=float(at<int32_t>(it,tr1::ITEM_POS_Y));c.z=float(at<int32_t>(it,tr1::ITEM_POS_Z));
    c.yaw=radians(at<int16_t>(it,tr1::ITEM_ROT_Y));
    return c;
}
void door_pose(int item,int model,float right,float left) {
    if(!street::state().ready || !street::state().cabinBytes || !street::trafficModel(model))return;
    auto car=item_at(item);
    const int a=1418+model-137;
    auto data=at<uint8_t*>(anim_rec(a),0);
    if(!data || at<int16_t>(data,18)!=3)return;
    for(int k:{0,32}){
        at<uint32_t>(data,k+24)=(uint32_t(whole(-right*188))&1023u)<<10;
        at<uint32_t>(data,k+28)=(uint32_t(whole(left*188))&1023u)<<10;
    }
    at<int16_t>(car,tr1::ITEM_ANIM)=int16_t(a);
    at<int16_t>(car,tr1::ITEM_FRAME)=0;
}
void estate_unselect(){
    if(street::fleet(drive.item)){
        const int a=at<int16_t>(estateObject(),tr1::OBJECT_ANIM_INDEX);
        at<int16_t>(item_at(drive.item),tr1::ITEM_ANIM)=int16_t(a);
        at<int16_t>(item_at(drive.item),tr1::ITEM_FRAME)=first_frame(a);
    }
    street::doorsShut();
    drive.transfer=false;
    if(drive.item==street::wagon)drive.homeCar=drive.car;
    drive.item=street::wagon;drive.object=140;drive.anim=1214;
    drive.car=drive.homeCar;
    street::state().active=-1;street::state().model=0;
}
int estate_offer(){
    if(!drive.ready||g_ride.phase!=PARKED)return 0;
    if(drive.phase==RIDING)return drive.stop?0:(std::fabs(drive.car.speed)<20?2:3);
    if(drive.phase!=PARKED||drive.request)return 0;
    auto lara=tr1::lara_item();
    if(!lara||lara!=g_loaded_item||at<int16_t>(tr1::lara_info(),tr1::INFO_GUN_STATUS)!=0||
       at<int16_t>(tr1::lara_info(),tr1::INFO_WATER_STATUS)!=0||(at<uint16_t>(lara,tr1::ITEM_FLAGS)&tr1::ITEM_AIRBORNE))return 0;
    const float x=float(at<int32_t>(lara,tr1::ITEM_POS_X)),y=float(at<int32_t>(lara,tr1::ITEM_POS_Y)),z=float(at<int32_t>(lara,tr1::ITEM_POS_Z));
    float best=1e9f;
    drive.candidate=-1;
    auto consider=[&](int item,estate::Car c){
        // Do not offer ghost legacy drive prompts for vehicles managed by veh_rt (item 239 or VEH2 slots).
        if(veh_rt::is_ready() && (item==street::wagon || veh_rt::is_leased_or_owned(item) || veh_rt::owns_object_slot(c.model)))
            return;
        if(street::fleet(item) && street::state().cabinBytes && !street::owned(item) &&
           street::occupant(item)<0)return;
        int sign=1;
        if(!street::reachable(estate::pose(c),c.model,x,y,z,&sign))return;
        c.side=sign;
        const auto p=estate::doorway(c);
        const float dist=std::hypot(x-p.x,z-p.z);
        if(dist<best){best=dist;drive.candidate=item;drive.side=sign;}
    };
    consider(street::wagon,drive.car);
    if(street::state().ready)
        for(int i=street::firstCar;i<=street::lastCar;i++)consider(i,estate_from_item(i));
    if(drive.candidate<0)return 0;
    street::state().offer=drive.candidate==street::wagon?140:at<int16_t>(item_at(drive.candidate),tr1::ITEM_OBJECT);
    auto& s=street::state();
    s.occupied=s.cabinBytes && street::fleet(drive.candidate) && !s.parked[drive.candidate];
    return 1;
}
int16_t estate_room(){return at<int16_t>(item_at(drive.item),tr1::ITEM_ROOM);}
struct EstateWorld:GameWorld {
    explicit EstateWorld(const estate::Car& c):GameWorld(estate_room(),c.x,c.y,c.z,int(street::spec(c.model).clearance)){vehicleItem=drive.item;}
    bool solid(float x,float y,float z,float* dx,float* dz)override{
        if(GameWorld::solid(x,y,z,dx,dz))return true;
        if(drive.item!=street::wagon&&std::fabs(y-drive.homeCar.y)<850&&estate::distance(drive.homeCar,x,z)<60){contactedCar=140;return true;}
        if(std::fabs(y-g_ride.s.y())<680 && std::hypot(x-g_ride.s.x,z-g_ride.s.z)<400)return true;
        if(x<12*1024||x>=210*1024||z<80*1024||z>=248*1024||(z<128*1024&&x>=100*1024))return false;
        if(z<102*1024 && std::fabs(std::fabs(x/1024-23.5f)-2.27f)<.21f)
            for(float lamp:{83.12f,88.87f,95.12f,100.8f})
                if(std::fabs(z/1024-lamp)<.21f)return true;
        const int i=int((x/1024-12)/22),j=int((z/1024-80)/24);
        const int room=(i<4&&j<4)?120+j*4+i:136+(j<4?(j-2)*5+i-4:10+(j-4)*9+i);
        const float a=x/1024-12-i*22,b=z/1024-80-j*24;
        const bool square=(i==1&&j==1)||(i==5&&j==3)||(i==7&&j==5);
        if(std::hypot(a-2.6f,b-5.2f)<.24f||std::hypot(a-19.4f,b-18.8f)<.24f)return true;
        if(square||room%3==0)
            return std::fabs(a-(square?4.5f:8.55f))<.42f&&std::fabs(b-(square?5.5f:9.48f))<.42f;
        return false;
    }
};
void estate_camera(bool on){
    vehicle_field(on?1:0);
    if(!modern())return;
    int16_t* yaw=&global<int16_t>(tr1::RVA_MOVE_REF_YAW);
    yaw[0]=yaw[1]=on?0:units(drive.car.yaw+radians(yaw[0]));
    drive.cameraYaw=yaw[0];drive.still=0;
}
void estate_leave(uint8_t* lara){
    if(at<int16_t>(lara,tr1::ITEM_HITPOINTS)<=0){
        EstateWorld w(drive.car);
        if(!estate::exitClear(drive.car,w))drive.car.side=-drive.car.side;
        if(!estate::exitClear(drive.car,w))drive.car.side=0;
    }
    const auto p=estate::doorway(drive.car);
    at<int32_t>(lara,tr1::ITEM_POS_X)=whole(p.x);
    at<int32_t>(lara,tr1::ITEM_POS_Z)=whole(p.z);
    at<int32_t>(lara,tr1::ITEM_POS_Y)=whole(drive.car.y);
    at<int16_t>(lara,tr1::ITEM_ROT_Y)=units(drive.car.yaw-drive.car.side*kPi*.5f);
    if(!drive.car.side)drive.car.side=1;
    stand_up(lara);
    update_her_room(lara);
    drive.phase=PARKED;drive.request=drive.stop=false;
    veh_rt::rest_boarding();
    drive.car.speed=drive.car.steer=0;
    estate_camera(false);estate_pose(0);estate_unselect();
    sound::engine(EngineSound(),0,0,0);
    log("Westborough: driver out at %.2f %.2f",p.x/1024,p.z/1024);
}
void estate_put(uint8_t* item,const estate::Car& c){
    at<int32_t>(item,tr1::ITEM_POS_X)=whole(c.x);at<int32_t>(item,tr1::ITEM_POS_Z)=whole(c.z);
    at<int32_t>(item,tr1::ITEM_POS_Y)=whole(c.y);at<int16_t>(item,tr1::ITEM_ROT_Y)=units(c.yaw);
    at<int16_t>(item,tr1::ITEM_ROT_X)=units(c.pitch);at<int16_t>(item,ITEM_ROT_Z)=units(c.roll);
}
bool estate_tick(uint8_t* lara){
    auto& r=drive;auto& c=r.car;
    r.missed=0;
    if(r.request){
        r.request=false;
        if(estate_offer()!=1 || r.candidate!=r.requested)return false;
        auto& s=street::state();
        const int occupant=s.occupied?street::occupant(r.candidate):-1;
        if(s.occupied && occupant<0){s.blocked=2;return false;}
        if(street::fleet(r.candidate)){
            r.homeCar=c;
            r.item=r.candidate;
            c=estate_from_item(r.item);
            c.side=r.side;
            r.object=c.model;
            r.anim=1216+(r.object-137)*4+(c.side<0?2:0);
        }
        EstateWorld w(c);
        estate::Car right=c;
        right.side=1;
        if(!estate::exitClear(c,w) || (s.occupied && !estate::transferClear(right,w,c.side>0))){
            if(cfg_testing())log("Westborough: door path blocked on item %d",r.item);
            s.blocked=1;estate_unselect();return false;
        }
        r.transfer=s.occupied;
        s.passenger=occupant;
        s.transfer=0;
        if(r.transfer) log("street: transfer from driver %d vehicle %d",occupant,r.item);
        street::state().active=r.item;street::state().model=c.model;
        if(street::fleet(r.item) && !r.transfer)s.parked[r.item]=true;
        s.rider={estate::pose(c),0,c.model};
        const auto p=estate::doorway(c);
        r.offsetX=at<int32_t>(lara,tr1::ITEM_POS_X)-p.x;
        r.offsetZ=at<int32_t>(lara,tr1::ITEM_POS_Z)-p.z;
        r.angle=bike::wrap(radians(at<int16_t>(lara,tr1::ITEM_ROT_Y))-c.yaw);
        r.phase=GETTING_ON;r.frame=0;r.stop=false;
        at<int16_t>(tr1::lara_info(),tr1::INFO_GUN_STATUS)=1;
        memset(tr1::lara_info()+INFO_HEAD_Y,0,12);
        estate_camera(true);
        log("Westborough: entering item %d model %d side %d",r.item,c.model,c.side);
    }
    if(at<int16_t>(lara,tr1::ITEM_HITPOINTS)<=0){estate_leave(lara);return false;}
    bike::Input input{};
    if(r.phase==RIDING){
        if(menu_is_open()||input_gate_active()||quest_scene_on())input.hand=true;
        else input=read_controls();
        EstateWorld w(c);
        const auto before=estate::pose(c);
        w.motion=true;
        const float incoming=std::fabs(c.speed);
        estate::tick(c,w,input,r.stop);
        street::state().rider={estate::pose(c),c.speed,c.model};
        if (c.blocked && incoming>14.f)
            veh_audio::push_cue_3d(veh::impact_sound(incoming,false),std::fmin(1.f,.25f+incoming/125.f),
                                   c.x/1024,c.y/1024,c.z/1024);
        if (c.blocked && w.contactedCar) street_crash(lara,incoming,true,w.contactedCar);
        w.motion=false;
        if(street::state().ready){
            street::state().drag=0;
            street_contact(r.item,c.model,before,estate::pose(c),true);
            c.speed*=1-street::state().drag;
        }
        if(r.stop&&c.speed==0){
            r.stop=false;
            if(!estate::exitClear(c,w)&&street::fleet(r.item)){
                c.side=-c.side;
                if(estate::exitClear(c,w))r.anim=1216+(r.object-137)*4+(c.side<0?2:0);
                else c.side=-c.side;
            }
            if(estate::exitClear(c,w)){r.phase=GETTING_OFF;r.frame=climbTicks;}
            else {street::state().blocked=1;log("Westborough: move clear of the driver door before exiting");}
        }
    }
    uint8_t* it=item_at(r.item);
    estate_put(it,c);
    int16_t room=at<int16_t>(it,tr1::ITEM_ROOM);
    GameWorld::sector(whole(c.x),whole(c.y)-300,whole(c.z),&room);
    new_room(r.item,room);
    estate_put(lara,c);
    int anim=r.anim+1,frame=8+whole(8*c.steer);
    float door=0;
    if(r.phase!=RIDING){
        anim=r.anim;frame=r.frame;
        const float f=float(frame);
        door=ease(f,1,9)*(1-ease(f,25,36));
        const float away=1-ease(f,0,10);
        if(r.phase==GETTING_ON){
            // Keep the driver's feet anchored while rotating the entry clip's lateral offset.
            const float angle=c.yaw+away*r.angle;
            const auto b=street::spec(c.model);
            const float co=std::cos(c.yaw)-std::cos(angle),si=std::sin(c.yaw)-std::sin(angle);
            at<int32_t>(lara,tr1::ITEM_POS_X)+=whole(away*r.offsetX+c.side*b.door*co+b.seat*si);
            at<int32_t>(lara,tr1::ITEM_POS_Z)+=whole(away*r.offsetZ-c.side*b.door*si+b.seat*co);
            at<int16_t>(lara,tr1::ITEM_ROT_Y)=units(angle);
        }
    }
    auto& s=street::state();
    if(r.phase==GETTING_ON && r.transfer){
        // Open the driver's door first. Pause the reach while the driver steps clear.
        const float t=float(s.transfer);
        s.driverDoor=ease(t,1,10)*(c.side>0?1.f:1.f-ease(t,28,38));
        if(c.side>0){
            const float step=ease(t,0,10)*(1-ease(t,28,38));
            at<int32_t>(lara,tr1::ITEM_POS_X)-=whole(318*step*std::sin(c.yaw));
            at<int32_t>(lara,tr1::ITEM_POS_Z)-=whole(318*step*std::cos(c.yaw));
        }
    }
    s.door=door;s.doorSide=c.side;
    door_pose(r.item,r.object,std::fmax(s.driverDoor,c.side>0?door:0.f),c.side<0?door:0.f);
    estate_pose(door);
    at<int16_t>(lara,tr1::ITEM_ANIM)=static_cast<int16_t>(anim);
    at<int16_t>(lara,tr1::ITEM_FRAME)=static_cast<int16_t>(first_frame(anim)+frame);
    at<int16_t>(lara,tr1::ITEM_STATE)=at<int16_t>(lara,tr1::ITEM_GOAL)=85;
    at<int16_t>(lara,tr1::ITEM_SPEED)=static_cast<int16_t>(whole(c.speed));
    at<int16_t>(lara,tr1::ITEM_FALL_SPEED)=0;
    at<uint16_t>(lara,tr1::ITEM_FLAGS)&=static_cast<uint16_t>(~tr1::ITEM_AIRBORNE);
    if (veh_rt::is_ready()) {
        veh_rt::notify_traffic_pose(r.item, r.object, c.x, c.y, c.z, c.yaw,
                                    at<int16_t>(item_at(r.item), tr1::ITEM_ROOM), false);
    }
    global<int16_t>(tr1::RVA_MOVE_ANGLE)=units(c.yaw);
    update_her_room(lara);
    global<int32_t>(RVA_CAMERA_DISTANCE)=whole(street::spec(c.model).camera-.9f*std::fabs(c.speed));
    if(modern()){
        int16_t* yaw=&global<int16_t>(tr1::RVA_MOVE_REF_YAW);
        r.still=yaw[0]!=r.cameraYaw?0:r.still+1;
        if(r.still>38&&std::fabs(c.speed)>16)yaw[0]=yaw[1]=static_cast<int16_t>(yaw[0]*.90f);
        r.cameraYaw=yaw[0];
    }
    EngineSound e;
    e.on=r.phase==RIDING;e.load=r.stop?0:input.gas;e.rpm=c.rpm;e.gain=g_engine_volume*.82f;
    e.car_model=c.model;e.speed=c.speed;e.top_speed=street::spec(c.model).top;
    e.gear=c.gear+1;e.redline=c.redline();e.shifting=c.shiftTicks>0;
    e.slip=input.hand?estate::clip(std::fabs(c.speed)/120.f,0,1):0.f;
    sound::engine(e,c.x/1024,c.y/1024,c.z/1024);
    if(r.phase==GETTING_ON && r.transfer) {
        if(r.frame<8)++r.frame;
        if(++s.transfer>=street::handoverTicks) {
            r.transfer=false;
            s.parked[r.item]=true;
            s.driverDoor=0;
        }
    } else if(r.phase==GETTING_ON&&++r.frame>climbTicks){r.phase=RIDING;log("Westborough: driving");}
    else if(r.phase==GETTING_OFF && --r.frame<0) {
        EstateWorld w(c);
        if(estate::exitClear(c,w)) estate_leave(lara);
        else {r.phase=GETTING_ON;r.frame=0;r.angle=r.offsetX=r.offsetZ=0;s.blocked=1;}
    }
    return true;
}
