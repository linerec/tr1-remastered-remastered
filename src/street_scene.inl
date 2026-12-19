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

bool witness_tick(size_t k,uint8_t* it,uint8_t*) {
    auto& r=g_npc[k];
    int i=r.item;
    if(!street::person(i))return false;
    auto& s=bodies[i];
    auto& seen=s.attention;
    if(!seen.remaining){seen.tick();return false;}
    if(g_scene.on || g_run.on || r.walking || r.turning){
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
    if(flee && age>=12 && spar_ready()){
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
        const float t=spar::ease((time-6.f)/25.f);
        const float aside=spar::ease((time-23.f)/15.f);
        const float u=174+(b.door+105-174)*spar::ease((time-9.f)/21.f)+195*aside;
        const float v=b.seat-24+24*t+311*aside;
        const float x=q.x+std::cos(q.yaw)*u+std::sin(q.yaw)*v;
        const float z=q.z-std::sin(q.yaw)*u+std::cos(q.yaw)*v;
        int16_t room=at<int16_t>(car,tr1::ITEM_ROOM);
        int h=floor_at(int(x),int(q.y)-256,int(z),&room);
        if(h==tr1::NO_HEIGHT || std::fabs(h-q.y)>120)h=int(q.y);
        if(room!=at<int16_t>(it,tr1::ITEM_ROOM))
            reinterpret_cast<NewRoomFn>(g_base+tr1::RVA_ITEM_NEW_ROOM)(i,room);
        at<int32_t>(it,tr1::ITEM_POS_X)=int(std::lround(x));
        at<int32_t>(it,tr1::ITEM_POS_Y)=h;
        at<int32_t>(it,tr1::ITEM_POS_Z)=int(std::lround(z));
        auto& yaw=at<int16_t>(it,tr1::ITEM_ROT_Y);
        yaw=int16_t(at<int16_t>(car,tr1::ITEM_ROT_Y)+int(5300*std::sin(t*street::pi)));
        flags&=uint16_t(~tr1::ITEM_STATUS_MASK);
        if(time>=street::handoverTicks){
            s.passenger=s.transfer=0;
            s.occupied=false;
            d.outside=true;
            run.item=i;run.base=d.idle;run.home_yaw=yaw;
            npc_set_anim(it,d.idle);
            street_event(crowd::Takeover,d.car,-1,i);
            log("street: driver %d out of %d at %.2f %.2f",i,d.car,x/1024,z/1024);
            continue;
        }
        street::Frame idle{};
        if(!read_pose(d.idle,-1,15,idle))continue;
        auto& f=bodies[i].body.out;
        street::driverPose(f,idle,s.rigs[slot.oid],t,1);
        const float seat=id==138?406.f:id==137?316.f:254.f;
        f.root[1]=int16_t(std::lround(idle.root[1]*t-seat*(1-t)));
        update_body(it,i,bodies[i]);
    }
}
