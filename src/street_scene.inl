// Included by quest.cpp. Only named Home actors can receive a street incident.
// A witness remembers where it happened even if the car has already moved on.
void street_event(crowd::Incident event,int source,int victim,int driver) {
    if(!street::state().ready || g_sess.level!=0 || g_scene.on || g_run.on || source<0) return;
    auto origin=item_at(source);
    const auto a=street_pose(origin);
    int count=0;
    for(size_t k=0;k<g_npc.size();++k){
        auto& r=g_npc[k];
        const int i=r.item;
        if(!spar_person(i) || i==source)continue;
        if(event==crowd::Noise){
            auto observer=item_at(i);
            const auto pos=street_pose(observer);
            borough::incident(i,source,observer,origin,std::hypot(pos.x-a.x,pos.z-a.z));
        }
        if(r.walking || r.turning)continue;
        if(event==crowd::NearMiss ? i!=victim : i==victim)continue;
        auto& s=bodies[i];
        if(s.reaction.move!=spar::Rest || (s.mind.hostile() && event!=crowd::Noise))continue;
        auto it=item_at(i);
        const auto b=street_pose(it);
        const float d=std::hypot(b.x-a.x,b.z-a.z);
        // A driver has just walked this path. A portal at the kerb can put their
        // feet and the car in different rooms even though they share the doorway.
        if(std::fabs(b.y-a.y)>640 || d>6400 ||
           (i!=driver && event!=crowd::Noise && !spar_clear(origin,it)))continue;
        const auto p=social::traits(i,g_script.npcs[k]);
        auto& seen=s.attention;
        if(!seen.see(event,p,i,d/128.f,a.x,a.z,i==driver))continue;
        s.personal.interrupt();
        if(s.mind.mood==spar::Calm){
            s.mind.x=int(b.x);s.mind.z=int(b.z);s.mind.yaw=at<int16_t>(it,tr1::ITEM_ROT_Y);
        }
        s.mind.wind=0;
        s.mind.mood=spar::Calm;
        r.gesture=-1;
        if(event!=crowd::Noise)life::event(i,residents::Witness);
        if(cfg_testing())log("street: event %d witness %d response %d delay %d",int(event),i,int(seen.response),seen.delay);
        ++count;
    }
    if(event==crowd::Noise)log("spar: nearby alarm, %d witnesses",count);
}

// Walk back around the open door. Never warp to it or pursue a departing car.
bool reclaim_tick(size_t k,uint8_t* it,uint8_t* lara) {
    const int i=g_npc[k].item;
    auto& s=bodies[i];
    auto& r=s.reclaim;
    auto& seen=s.attention;
    const auto& d=street::state().drivers[i-street::firstDriver];
    auto stop=[&](){
        if(cfg_testing())log("reclaim: end %d age %d walk %.0f blocked %d",i,r.age,r.travel,r.blocked);
        r={};
        s.pace={};
        npc_set_anim(it,d.idle);
        return false;
    };
    if(!d.outside || d.car!=r.car || !spar_person(i) || seen.response==crowd::Scatter ||
       g_scene.on || g_run.on || g_npc[k].walking || g_npc[k].turning)return stop();
    float progress=0;
    auto w=veh_rt::owner_window(r.car,i,false,progress);
    if(w==owner::Window::Gone)return stop();
    const auto car=street_pose(item_at(r.car));
    const auto pos=street_pose(it);
    const auto pt=street::relative(car,pos.x,pos.z);
    const float u=owner::standX-pt.u,v=owner::standZ-pt.v;
    const float dist=std::hypot(u,v);
    if(dist>1700 || std::fabs(pos.y-car.y)>400)return stop();
    const float cs=std::cos(car.yaw),sn=std::sin(car.yaw);
    const float dx=cs*u+sn*v,dz=cs*v-sn*u;
    auto& yaw=at<int16_t>(it,tr1::ITEM_ROT_Y);
    const bool pulling=w==owner::Window::Pulling;
    const bool atDoor=dist<5;
    const int16_t face=(atDoor || pulling)?yaw_to(-325*cs+218*sn,325*sn+218*cs):yaw_to(dx,dz);
    yaw=turn_toward(yaw,face,0xac0);
    const bool facing=std::abs(int(int16_t(face-yaw)))<0x900;
    bool walking=false;
    // Keep facing the seat and step back as the rider comes over the sill.
    // Use the normal collision checks even if a witness has moved up behind us.
    const bool retreat=pulling && progress>.65f;
    const bool move=!pulling && !atDoor && facing;
    if(move){
        const float step=std::fmin(dist,12+std::fmin(25.f,r.travel*.11f));
        walking=social::step(k,it,lara,dx*step/dist,dz*step/dist);
        if(walking)r.travel+=step;
    }
    if(retreat){
        const float back=street::ramp(progress,.65f,.91f);
        const float out=std::fmin(28.f,owner::standX+235*back-pt.u);
        if(out>1){
            walking=social::step(k,it,lara,out*cs-5*sn,-out*sn-5*cs);
            if(walking)r.travel-=out;
        }
    }
    if(!r.advance(w,atDoor && facing,move && !walking))return stop();
    if(!pulling && r.latch()){
        w=veh_rt::owner_window(r.car,i,true,progress);
        if(w!=owner::Window::Pulling)return stop();
    }
    const auto& rig=street::state().rigs[street::state().slots[i].oid];
    auto& f=s.body.out;
    if(!read_pose(d.idle,-1,rig.n,f))return stop();
    spar::Mind pose{};
    pose.mood=spar::Rush; pose.travel=r.travel;
    spar_pose(rig,f,pose,walking);
    if(atDoor && !retreat){
        const auto road=veh_rt::exchange_road(r.car);
        const motionkit::ActorSpace a{{pt.u,pos.y-car.y,pt.v},yaw*street::pi/32768-car.yaw};
        const auto action=owner::sample(progress);
        const float reach=street::ramp(float(r.ready),0,12)*(1-street::ramp(progress,.46f,.63f));
        const float gap=owner::driver(f,rig,a,road,action,reach);
        if(cfg_testing() && action.hold==1)log("reclaim: owner %.2f gap %.1f",progress,gap);
    }
    update_body(it,i,s);
    return true;
}

bool witness_tick(size_t k,uint8_t* it,uint8_t* lara) {
    auto& r=g_npc[k];
    int i=r.item;
    if(!street::person(i))return false;
    auto& s=bodies[i];
    auto& seen=s.attention;
    if(street::driver(i) && s.reclaim.car && (!seen.remaining || seen.response==crowd::Scatter)){
        if(reclaim_tick(k,it,lara))return true;
    }
    if(!seen.remaining){seen.tick();return false;}
    if(g_scene.on || g_run.on || r.walking || r.turning){
        s.reclaim={};
        seen={};
        npc_set_anim(it,r.base+(std::max)(0,g_script.npcs[k].anim_idle));
        return false;
    }
    const auto slot=street::state().slots[i];
    const auto& rig=street::state().rigs[slot.oid];
    auto& def=g_script.npcs[k];
    const int idle=r.base+(std::max)(0,def.anim_idle);
    street::Frame stand{};
    if(!read_pose(idle,-1,rig.n,stand)){seen={};return false;}
    const auto a=street_pose(it);
    auto& yaw=at<int16_t>(it,tr1::ITEM_ROT_Y);
    const int age=seen.span-seen.remaining;
    if(seen.delay){seen.tick();return true;}
    const int16_t aim=yaw_to(seen.x-a.x,seen.z-a.z);
    const bool flee=seen.response==crowd::Scatter;
    if(age==0) {
        s.mind.yaw=yaw;
        s.pace={};
        r.route_moving=false;r.route_anim=0;
        npc_set_anim(it,idle);
    }
    if(!flee && seen.response!=crowd::Glance)yaw=turn_toward(yaw,aim,0x760);
    const auto gesture=seen.response==crowd::Object?street::Protest:
        seen.response==crowd::CheckOn?street::Attend:flee?street::Shield:
        seen.response==crowd::Startle?street::Flinch:street::LookBack;
    const int duration=flee?15:seen.span;
    const int turnSide=int16_t(aim-s.mind.yaw)<0?-1:1;
    street::gesturePose(s.body.out,stand,rig,gesture,float(age)/duration,turnSide,street::carriesTray(slot.oid));
    std::memcpy(s.body.out.bounds,stand.bounds,sizeof(stand.bounds));
    update_body(it,i,s);
    seen.tick();
    if(flee && age>=12 && (spar_ready() || street::driver(i))){
        if(cfg_testing() && street::driver(i))log("reclaim: driver %d running away",i);
        auto& m=s.mind;
        m.mood=spar::Flee;m.life=seen.remaining;m.wind=m.blocked=0;
        m.fromIncident=true;m.dangerX=seen.x;m.dangerZ=seen.z;
        seen.remaining=0;seen.response=crowd::Ignore;
    }else if(!seen.remaining){
        npc_set_anim(it,idle);
        r.route_moving=false;r.route_anim=0;
    }
    return true;
}

// Driver items are reserved by the CAB2 build. A seated driver has no
// independent collision, patrol or talk target. A displaced driver is a
// regular pedestrian, with the same joint solver, hit and crowd rules.
size_t driver_rows() {
    const size_t n=street::driverCount;
    if(g_npc.size()>=n && g_script.npcs[g_npc.size()-n].id=="__wb_driver_0")return g_npc.size()-n;
    const size_t first=g_npc.size();
    for(int k=0;k<street::driverCount;++k){
        Npc def;
        def.level=0;def.id="__wb_driver_"+std::to_string(k);
        def.name=L"Driver";def.look=3;def.reach=0;def.solid=.225;
        // The roster binds by item number. Leave object=-1 so proximity searches skip it.
        g_script.npcs.push_back(def);
        g_npc.emplace_back();
    }
    return first;
}

void drivers_tick(uint8_t* lara) {
    auto& s=street::state();
    if(!s.ready || !s.cabinBytes || g_sess.level!=0)return;
    const auto player=street_pose(lara);
    const size_t first=driver_rows();
    int preferred=0;
    float best=8100;
    for(int j=street::firstCar;j<=street::lastCar;++j){
        if(street::owned(j) || veh_rt::is_leased_or_owned(j))continue;
        auto q=street_pose(item_at(j));
        const float dist=std::hypot(q.x-player.x,q.z-player.z);
        if(dist<best && std::fabs(q.y-player.y)<1800){best=dist;preferred=j%street::driverCount;}
    }
    for(int step=0;step<street::driverCount;++step){
        const int k=(preferred+step)%street::driverCount;
        auto& d=s.drivers[k];
        int i=street::firstDriver+k;
        auto it=item_at(i);
        auto& run=g_npc[first+k];
        auto& flags=at<uint16_t>(it,tr1::ITEM_FLAGS);
        const auto p=street_pose(it);
        const auto slot=s.slots[i];
        if(d.outside){
            if(run.item!=i){
                run.item=i;run.base=d.idle;
                run.home_yaw=at<int16_t>(it,tr1::ITEM_ROT_Y);
            }
            if(std::hypot(p.x-player.x,p.z-player.z)<13500 || bodies[i].down ||
                bodies[i].mind.hostile() || fight.seq.locked==i)continue;
            run=NpcRun{};
            bodies[i]=PhysicalNpc{};
            life::recycle_driver(i);
            at<int16_t>(it,tr1::ITEM_HITPOINTS)=100;
            d.outside=false;d.car=0;
        }
        if(d.car && d.car!=s.active) {
            auto car=street_pose(item_at(d.car));
            if(street::owned(d.car) || veh_rt::is_leased_or_owned(d.car) || std::hypot(car.x-player.x,car.z-player.z)>9300)d.car=0;
        }
        if(!d.car) {
            flags|=tr1::ITEM_STATUS_MASK;
            float nearest=8100;
            for(int j=street::firstCar;j<=street::lastCar;++j){
                if(street::owned(j) || veh_rt::is_leased_or_owned(j) || street::occupant(j)>=0)continue;
                auto q=street_pose(item_at(j));
                if(std::fabs(q.y-player.y)>1800)continue;
                const float dist=std::hypot(q.x-player.x,q.z-player.z);
                if(dist<nearest){nearest=dist;d.car=j;}
            }
        }
        if(!d.car)continue;
        auto car=item_at(d.car);
        auto q=street_pose(car);
        const int id=at<int16_t>(car,tr1::ITEM_OBJECT);
        const auto b=street::spec(id);
        const int time=s.passenger==i && d.car==s.active?s.transfer:0;
        const bool paired=time>0 && s.paired;
        const auto key=paired?motionkit::sampleExchange(float(time),id):motionkit::ExchangeKey{};
        const float t=paired?.3f*street::ramp(float(time),4,16)+.38f*key.rise+
            .32f*street::ramp(float(time),31,46):spar::ease((time-6.f)/25.f);
        const float aside=spar::ease((time-23.f)/15.f);
        const float seatU=id==138?174.f:156.f, seatV=id==138?b.seat-24:52.f;
        const float u=paired?key.driver.origin.x:seatU+(b.door+105-seatU)*spar::ease((time-9.f)/21.f)+195*aside;
        const float v=paired?key.driver.origin.z:seatV+(b.seat-seatV)*t+311*aside;
        const float x=q.x+std::cos(q.yaw)*u+std::sin(q.yaw)*v;
        const float z=q.z-std::sin(q.yaw)*u+std::cos(q.yaw)*v;
        int16_t room=at<int16_t>(car,tr1::ITEM_ROOM);
        int h=floor_at(int(x),int(q.y)-256,int(z),&room);
        const auto road=s.paired && s.passenger==i?veh_rt::exchange_road(d.car):motionkit::RoadGrade{};
        if(h==tr1::NO_HEIGHT || std::fabs(h-q.y)>(road.valid?400:120)){
            h=int(q.y);
            room=at<int16_t>(car,tr1::ITEM_ROOM);
        }
        if(room!=at<int16_t>(it,tr1::ITEM_ROOM))
            reinterpret_cast<NewRoomFn>(g_base+tr1::RVA_ITEM_NEW_ROOM)(i,room);
        at<int32_t>(it,tr1::ITEM_POS_X)=int(std::lround(x));
        at<int32_t>(it,tr1::ITEM_POS_Y)=h;
        at<int32_t>(it,tr1::ITEM_POS_Z)=int(std::lround(z));
        auto& yaw=at<int16_t>(it,tr1::ITEM_ROT_Y);
        yaw=int16_t(at<int16_t>(car,tr1::ITEM_ROT_Y)+int(paired?key.driver.yaw*32768/street::pi:5300*std::sin(t*street::pi)));
        flags&=uint16_t(~tr1::ITEM_STATUS_MASK);
        if(time>=(paired?motionkit::exchangeEnd:street::handoverTicks)){
            s.passenger=s.transfer=0;
            s.occupied=false;
            if(s.modernTransfer){
                s.parked[d.car]=true;
                s.active=-1;
                s.modernTransfer=s.paired=false;
            }
            d.outside=true;
            run.item=i;run.base=d.idle;run.home_yaw=yaw;
            npc_set_anim(it,d.idle);
            street_event(crowd::Takeover,d.car,-1,i);
            auto& npc=bodies[i];
            const auto traits=social::traits(i,g_script.npcs[first+k]);
            const auto intent=owner::decide(traits);
            if(paired && intent==owner::Intent::Return && npc.attention.response==crowd::Object){
                npc.reclaim={d.car};
                npc.attention.remaining=npc.attention.span=18+(100-traits.aggression)/4;
            }
            if(cfg_testing())log("reclaim: driver %d courage %d aggression %d intent %d attempt %d",
                i,traits.courage,traits.aggression,int(intent),npc.reclaim.car);
            log("street: driver %d out of %d at %.2f %.2f",i,d.car,x/1024,z/1024);
            continue;
        }
        street::Frame idle{};
        if(!read_pose(d.idle,-1,15,idle))continue;
        auto& f=bodies[i].body.out;
        street::driverPose(f,idle,s.rigs[slot.oid],t,1);
        const bool seatedIK=time==0 && motionkit::pairedModel(id);
        const float seat=id==138?406.f:(paired || seatedIK?151.f:162.f);
        const float lift=paired?key.rise:t;
        f.root[1]=int16_t(std::lround(idle.root[1]*lift-seat*(1-lift)+key.balance.drop));
        if(paired || seatedIK){
            auto local=paired?key:motionkit::sampleExchange(0,id);
            local.driver.origin.y=float(h)-q.y;
            const float gap=motionkit::leaveSeat(f,s.rigs[slot.oid],local,road);
            if(paired && cfg_testing())log("pair: driver %d weight %.2f gap %.1f root %.0f %d %.0f",time,
                key.hold,gap,u,int(f.root[1]),v);
        }
        update_body(it,i,bodies[i]);
    }
}
