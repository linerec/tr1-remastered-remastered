// Inside quest.cpp. The Westborough loops have rounded corners and one
// direction of travel. A failed step must change neither heading nor route.
namespace road {
bool loop(const Npc& d) {
    return street::trafficModel(d.object) && !d.route_back && d.route.size()==28 && d.id.rfind("wb_",0)==0;
}

// Reattach to the current lane when a save or a live script edit rebinds
// the item. Its nearest initial marker can be several streets away.
void attach(size_t k,street::Pose car) {
    auto& r=g_npc[k];
    double best=1e30;
    for(size_t j=0;j<g_script.npcs.size();++j) {
        const auto& lane=g_script.npcs[j];
        if(!loop(lane))continue;
        for(int n=0;n<28;++n) {
            const auto& a=lane.route[n];
            const auto& b=lane.route[(n+1)%28];
            const double dx=(b.x-a.x)*kBlock,dz=(b.z-a.z)*kBlock;
            const double x=car.x-a.x*kBlock,z=car.z-a.z*kBlock;
            const double length=dx*dx+dz*dz;
            if(length<1)continue;
            const double t=std::fmax(0.,std::fmin(1.,(x*dx+z*dz)/length));
            const double distance=std::hypot(x-dx*t,z-dz*t);
            if(distance>=best)continue;
            best=distance;
            r.lane=int(j);
            r.route.target=(n+1)%28;
        }
    }
}

void drive(size_t k,uint8_t* lara) {
    auto& r=g_npc[k];
    auto& state=street::state();
    const auto& d=g_script.npcs[k];
    uint8_t* it=item_at(r.item);
    const auto car=street_pose(it);
    if(r.lane<0)attach(k,car);
    if(r.lane<0)return;
    const auto& lane=g_script.npcs[r.lane];
    auto& yaw=at<int16_t>(it,tr1::ITEM_ROT_Y);
    auto stop=[&](){r.motor.stop();patrol_animation(r,d,it,false);};
    if(state.wait[r.item]>0 || (g_scene.on && g_scene.npc==int(k))) {
        if(state.wait[r.item]>0)--state.wait[r.item];
        stop();
    } else {
        int lead=-1;
        for(int j=street::firstCar;j<=street::lastCar;++j) {
            // Keep following distance during the hand-off and afterwards.
            // Crossing impacts still go through the swept traffic solver.
            if(j==r.item)continue;
            auto* other=item_at(j);
            const int model=at<int16_t>(other,tr1::ITEM_OBJECT);
            if(!street::trafficModel(model))continue;
            const int gap=street::leadDistance(car,d.object,street_pose(other),model);
            if(gap>=0 && (lead<0 || gap<lead))lead=gap;
        }
        if (g_sess.rooms && junctions::installed().load(std::memory_order_relaxed)==g_sess.rooms) {
            const auto spec=street::spec(d.object);
            const int gap=junctions::gap(car.x,car.z,car.yaw,spec.front,r.motor.speed,g_sess.timer%780);
            if (gap>=0 && (lead<0 || gap<lead)) lead=gap;
        }
        const bool foot=!bike_riding();
        const int speed=r.motor.advance(car,d.object,street_pose(lara),lane.walk_speed,lead,
                                        state.yield[r.item],foot,foot && lara_free(lara));
        auto& target=r.route.target;
        const auto& p=lane.route[target];
        const double dx=p.x*kBlock-car.x,dz=p.z*kBlock-car.z;
        const double dist=std::hypot(dx,dz);
        if(dist<.5)target=(target+1)%28;
        else if(!speed)patrol_animation(r,d,it,false);
        else {
            const double t=std::fmin(1.,speed/dist);
            const int x=int(std::lround(car.x+dx*t)),z=int(std::lround(car.z+dz*t));
            const float travel=std::hypot(x-car.x,z-car.z);
            const int16_t next=street::rollingYaw(yaw,yaw_to(dx,dz),travel);
            const street::Pose to{float(x),car.y,float(z),next*street::pi/32768};
            if(patrol_occupied(k,lara,x,z) || !patrol_clear(it,d,x,z) ||
               traffic_stop(r.item,d.object,car,to,lara) || !npc_move(it,r.item,x,z)) {
                stop();
            } else {
                yaw=next;
                if(dist<=speed)target=(target+1)%28;
                contact_people(r.item,d.object,car,street_pose(it),false);
                patrol_animation(r,d,it,true);
            }
        }
    }
    // Report zero displacement on the first stopped tick, too. Otherwise
    // the door prompt can keep seeing the last moving frame's speed.
    const auto q=street_pose(it);
    if(q.x==car.x && q.z==car.z) {
        if(r.route_held<900)++r.route_held;
    } else r.route_held=0;
    veh_rt::notify_traffic_pose(r.item,d.object,q.x,q.y,q.z,q.yaw,at<int16_t>(it,tr1::ITEM_ROOM),false);
}
// A circuit is shared by two quest rows starting half a lap apart.
// attach() resolves either to the first copy. Keep the native pools intact,
// including all vehicles leased to the garage and the player's parked cars.
int roadRoom(int x,int z,int y,int clearance) {
    auto* rooms=tr1::rooms();
    const int count=at<int16_t>(g_base,tr1::RVA_ROOM_COUNT);
    if(!rooms || count>tr1::MAX_ROOMS_SANITY)return -1;
    for(int i=0;i<count;++i) {
        auto* r=rooms+i*tr1::ROOM_STRIDE;
        const int dx=x-at<int32_t>(r,tr1::ROOM_X),dz=z-at<int32_t>(r,tr1::ROOM_Z);
        if(dx<0 || dz<0 || dx>=at<int16_t>(r,tr1::ROOM_NX)*1024 ||
           dz>=at<int16_t>(r,tr1::ROOM_NZ)*1024)continue;
        int16_t room=int16_t(i);
        int ceiling=0;
        if(floor_at(x,y-256,z,&room,&ceiling)==y && ceiling!=tr1::NO_HEIGHT &&
           y-ceiling>=clearance && room>=0 && room<count)return room;
    }
    return -1;
}
void populate(uint8_t* lara) {
    auto& state=street::state();
    if(!state.ready || !state.cabinBytes || g_sess.level!=0 || g_scene.on || g_run.on ||
       !veh_rt::is_ready() || state.modernTransfer)return;
    const auto player=street_pose(lara);
    if(player.z<60*1024 || player.x<0 || player.x>195*1024 || player.z>272*1024)return;
    const auto cam=[](uint32_t offset){return float(at<int32_t>(g_base,offset));};
    const float cx=cam(tr1::RVA_CAMERA_POS_X),cz=cam(tr1::RVA_CAMERA_POS_X+8);
    const street::RoadView eye{cx,cz,cam(tr1::RVA_CAMERA_TARGET_X)-cx,cam(tr1::RVA_CAMERA_TARGET_X+8)-cz};
    if(std::hypot(player.x-cx,player.z-cz)>8192)return;
    struct Lane {int row=-1,count=0;float distance=1e9f;};
    Lane lanes[street::lastCar-street::firstCar+1];
    int count=0;
    auto laneFor=[&](int row)->Lane& {
        for(int i=0;i<count;++i)if(lanes[i].row==row)return lanes[i];
        auto& lane=lanes[count++];
        lane.row=row;
        for(const auto& p:g_script.npcs[row].route)
            lane.distance=std::fmin(lane.distance,float(std::hypot(player.x-p.x*kBlock,player.z-p.z*kBlock)));
        return lane;
    };
    for(const auto& r:g_npc) {
        if(r.lane<0 || !street::fleet(r.item))continue;
        auto& lane=laneFor(r.lane);
        if(!street::owned(r.item) && !veh_rt::is_runtime_controlled(r.item))++lane.count;
    }
    NpcRun* donor=nullptr;
    float farthest=54*1024.f;
    NpcRun* queue=nullptr;
    for(auto& r:g_npc) {
        if(r.lane<0 || !street::fleet(r.item) || street::owned(r.item) || state.wait[r.item] ||
           veh_rt::is_runtime_controlled(r.item) || street::occupant(r.item)>=0)continue;
        auto& lane=laneFor(r.lane);
        const auto p=street_pose(item_at(r.item));
        const float dist=std::hypot(p.x-player.x,p.z-player.z);
        if(!eye.hidden(p.x,p.z))continue;
        // A parked car may keep the lane closed indefinitely. Once the
        // queue is well out of sight, let its head rejoin its own circuit.
        if(r.route_held>=450 && dist>20480 && lane.distance<24576 && !queue)queue=&r;
        if(lane.count>1 && lane.distance>=36*1024 && dist>farthest){donor=&r;farthest=dist;}
    }
    if(queue)donor=queue;
    if(!donor)return;
    auto* it=item_at(donor->item);
    const int model=at<int16_t>(it,tr1::ITEM_OBJECT),y=at<int32_t>(it,tr1::ITEM_POS_Y);
    if(!street::trafficModel(model))return;
    float best=1e9f;
    int row=-1,target=0,x=0,z=0,room=-1;
    int16_t yaw=0;
    for(int i=0;i<count;++i){
        const auto& lane=lanes[i];
        if(queue) {
            if(lane.row!=queue->lane)continue;
        } else if(lane.count>=street::roadDemand(lane.distance) || lane.distance>=24576)continue;
        const auto& path=g_script.npcs[lane.row].route;
        // Join on straight segments at surveyed points, outside the local
        // action and at least six blocks from any other lane occupant.
        for(int n=0;n<28;n+=7) {
            const int px=int(std::lround(path[n].x*kBlock)),pz=int(std::lround(path[n].z*kBlock));
            const float dist=std::hypot(px-player.x,pz-player.z);
            if(dist<12288 || dist>49152 || !eye.hidden(float(px),float(pz)))continue;
            if(queue) {
                const auto old=street_pose(it);
                if(std::hypot(px-old.x,pz-old.z)<12288)continue;
            }
            const float score=lane.count*12000.f+lane.distance+dist*.25f;
            if(score>=best)continue;
            bool clear=true;
            for(const auto& other:g_npc) {
                if(other.item<0 || other.item==donor->item)continue;
                const auto p=street_pose(item_at(other.item));
                if(std::hypot(p.x-px,p.z-pz)<(street::fleet(other.item)?6144:1850)){clear=false;break;}
            }
            if(!clear)continue;
            const int dest=roadRoom(px,pz,y,int(street::spec(model).clearance));
            if(dest<0)continue;
            best=score;row=lane.row;target=n+1;x=px;z=pz;room=dest;
            yaw=yaw_to(path[target].x-path[n].x,path[target].z-path[n].z);
        }
    }
    if(row<0)return;
    const int item=donor->item;
    if(room!=at<int16_t>(it,tr1::ITEM_ROOM))
        reinterpret_cast<NewRoomFn>(g_base+tr1::RVA_ITEM_NEW_ROOM)(item,int16_t(room));
    at<int32_t>(it,tr1::ITEM_POS_X)=x;
    at<int32_t>(it,tr1::ITEM_POS_Z)=z;
    at<int16_t>(it,tr1::ITEM_ROT_Y)=yaw;
    donor->lane=row;
    donor->route.target=target;
    donor->motor={};
    donor->route_held=0;
    state.yield[item]=0;
    state.touching[item]=false;
    veh_rt::notify_traffic_pose(item,model,float(x),float(y),float(z),yaw*street::pi/32768,room,false);
    if(cfg_testing())log("traffic: car %d joined %s at %d %d, now %d on circuit",item,
        g_script.npcs[row].id.c_str(),x,z,laneFor(row).count+(queue?0:1));
}
} // namespace road
