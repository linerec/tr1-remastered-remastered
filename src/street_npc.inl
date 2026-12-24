// Inside quest.cpp. NPC indices are the level's item indices, independent of
// quest ordering and language. Collision tests run on the game thread only.
struct PhysicalNpc {
    int hp=100,age=0,guard=0,source=-1;
    bool down=false;
    street::Body body;
    street::Frame target;
    motion::Pace pace;
    spar::Reaction reaction;
    spar::Mind mind;
    crowd::Reaction attention;
    owner::Attempt reclaim;
    encounter::Memory personal;
    daily::Routine routine;
    float shiftX=0,shiftZ=0;
};
PhysicalNpc bodies[street::capacity];
namespace borough { bool inside(int i); }
bool grounded_npc(int i){return street::person(i)&&(bodies[i].down || borough::inside(i));}
street::Pose street_pose(uint8_t* it){
    return {float(at<int32_t>(it,tr1::ITEM_POS_X)),float(at<int32_t>(it,tr1::ITEM_POS_Y)),
            float(at<int32_t>(it,tr1::ITEM_POS_Z)),at<int16_t>(it,tr1::ITEM_ROT_Y)*street::pi/32768};
}
bool read_pose(int an,int key,int n,street::Frame& frame){
    if(an<0||an>=1216)return false;
    uint8_t* a=anim_at(an);
    auto data=at<uint8_t*>(a,0);
    if(!data||!a[8])return false;
    const int first=at<int16_t>(a,tr1::ANIM_FIRST_FRAME),last=at<int16_t>(a,tr1::ANIM_FRAME_END);
    int k=key<first||key>last?0:(key-first)/a[8];
    data+=k*street::bytes(n);
    if(at<int16_t>(data,18)!=n)return false;
    std::memcpy(&frame,data,street::bytes(n));
    return true;
}
void update_body(uint8_t* it,int item,PhysicalNpc& s){
    const auto slot=street::state().slots[item];
    const auto& rig=street::state().rigs[slot.oid];
    auto frame=at<uint8_t*>(anim_at(slot.anim),0);
    const int size=street::bytes(rig.n);
    std::memcpy(frame,&s.body.out,size);
    // Every private pose has a duplicate key for the renderer's next-frame read.
    std::memcpy(frame+size,&s.body.out,size);
    npc_set_anim(it,slot.anim);
}
void contact_people(int vehicle,int model,street::Pose from,street::Pose to,bool player){
    if(!street::state().ready||g_sess.level!=0||g_scene.on||g_run.on)return;
    if(std::fabs(to.x-from.x)+std::fabs(to.z-from.z)<1)return;
    const bool alert=std::hypot(to.x-from.x,to.z-from.z)>38 &&
        (player || std::hypot(to.x-street_pose(tr1::lara_item()).x,to.z-street_pose(tr1::lara_item()).z)<5400);
    for(size_t k=0;k<g_npc.size();k++){
        auto& npc=g_npc[k];
        const int item=npc.item;
        if(!street::person(item))continue;
        auto& s=bodies[item];
        if(s.hp<=0 || s.guard>0)continue;
        auto it=item_at(item);
        const auto slot=street::state().slots[item];
        if(at<int16_t>(it,tr1::ITEM_OBJECT)!=slot.oid)continue;
        const auto pos=street_pose(it);
        street::Contact h;
        if(!street::bumper(from,to,model,pos,h,12.f)){
            if(alert && !s.down && !s.attention.cooldown && std::fabs(pos.y-to.y)<310 &&
                std::fabs(pos.x-to.x)<2200 && std::fabs(pos.z-to.z)<2200){
                const auto box=street::spec(model);
                const auto pt=street::relative(to,pos.x,pos.z);
                if(pt.v>box.front-85 && pt.v<box.front+560 &&
                   std::fabs(pt.u)<box.width+492 && std::fabs(pt.u)>box.width+145)
                    street_event(crowd::NearMiss,vehicle,item);
            }
            continue;
        }
        // Creeping past a mirror must not launch someone already alongside.
        if((s.down && s.source==vehicle) || borough::inside(item))continue;
        h.speed=speeds::old(h.speed);
        const int loss=street::damage(h.speed,model);
        if(model==118)h.speed*=.67f;
        else if(model==182)h.speed*=.86f;
        const auto& rig=street::state().rigs[slot.oid];
        const int n=rig.n;
        auto output=at<uint8_t*>(anim_at(slot.anim),0);
        if(!output||at<int16_t>(output,18)!=n)continue;
        if(!s.down){
            int idle=npc.base;
            if(g_script.npcs[k].anim_idle>=0)idle+=g_script.npcs[k].anim_idle;
            if(!read_pose(idle,-1,n,s.target))continue;
            street::Frame start=s.target;
            read_pose(at<int16_t>(it,tr1::ITEM_ANIM),at<int16_t>(it,tr1::ITEM_FRAME),n,start);
            s.body.startPose(rig,start,h,pos.yaw);
        }else s.body.impulse(h,pos.yaw);
        s.hp-=loss;
        if(s.hp<0)s.hp=0;
        s.reaction = {};
        s.mind = {};
        s.attention={};
        s.personal.interrupt();
        street_event(crowd::Collision,item,item);
        s.source=vehicle;s.down=true;s.age=0;s.guard=20;
        at<int16_t>(it,tr1::ITEM_HITPOINTS)=int16_t(s.hp);
        npc.gesture=-1;npc.route_moving=false;npc.route_anim=0;
        npc.walking=npc.turning=false;
        update_body(it,item,s);
        if(player){
            ui_note((_wcsicmp(g_lang,L"ko")?L"Hit somebody. Health left: ":L"\uc0ac\ub78c\uc744 \ucce4\ub2e4. \ub0a8\uc740 \uccb4\ub825 ")+std::to_wstring(s.hp));
            camera_kick(std::fmin(1.65,double(h.speed)/92));
            const float drag=model==118?.24f:model==138?.04f:model==182?.17f:.085f;
            street::state().drag=std::fmin(.25f,street::state().drag+drag);
        }
        log("Westborough: contact item %d -> NPC %d speed %.1f HP %d",vehicle,item,h.speed,s.hp);
    }
}
bool body_tick(NpcRun& npc,const Npc& d,uint8_t* it){
    int i=npc.item;
    if(!street::person(i))return false;
    auto& s=bodies[i];
    at<int16_t>(it,tr1::ITEM_HITPOINTS)=int16_t(s.hp);
    if(s.guard>0)--s.guard;
    if(!s.down)return false;
    s.reclaim={};
    s.pace={};
    const auto slot=street::state().slots[i];
    if(at<int16_t>(it,tr1::ITEM_OBJECT)!=slot.oid)return false;
    auto& b=s.body;
    if(s.age<100){
        const auto origin=street_pose(it);
        float c=std::cos(origin.yaw),a=std::sin(origin.yaw);
        const int16_t room=at<int16_t>(it,tr1::ITEM_ROOM);
        auto floor=[&](street::V& p,const street::V& prev){
            int16_t r=room;
            int x=int(std::lround(origin.x+p.x*c+p.z*a)),z=int(std::lround(origin.z+p.z*c-p.x*a));
            int ceiling=0;
            int y=floor_at(x,int(origin.y)-256,z,&r,&ceiling);
            if(y==tr1::NO_HEIGHT||std::fabs(float(y)-origin.y)>290||
               (ceiling!=tr1::NO_HEIGHT&&y-ceiling<460)){
                p.x=prev.x;p.z=prev.z;
                return 0.f;
            }
            if(ceiling!=tr1::NO_HEIGHT)p.y=std::fmax(p.y,ceiling-origin.y+83);
            return y-origin.y;
        };
        b.step(floor);
        // Re-anchor at the pelvis on the floor, following portals. Leave the
        // ballistic height in the animation so AI and sector lookup see a valid cell.
        int nx=int(std::lround(origin.x+b.p[0].x*c+b.p[0].z*a));
        int nz=int(std::lround(origin.z+b.p[0].z*c-b.p[0].x*a));
        if(npc_move(it,i,nx,nz)){
            auto pos=street_pose(it);
            auto q=street::relative(origin,pos.x,pos.z);
            b.rebase({q.u,pos.y-origin.y,q.v});
        }
        b.pose(street::state().rigs[slot.oid]);
        if (s.source < 0 && s.mind.mood == spar::Return) {
            // The broad traffic draw bounds are also used for native player collision.
            // Keep the normal footprint throughout a close-range knockdown and get-up.
            std::memcpy(b.out.bounds,s.target.bounds,sizeof(b.out.bounds));
        }
        b.down=b.out;
    }else if(s.hp==0){
        if(at<int16_t>(it,tr1::ITEM_ANIM)!=slot.anim)update_body(it,i,s);
        return true;
    }else if(s.age>=111){
        // Keep a survivor on the ground while a vehicle is directly overhead.
        if(s.age==111){
            const auto pos=street_pose(it);
            for(int j=street::firstCar;j<=street::lastCar+1;j++){
                auto car=item_at(j>street::lastCar?street::wagon:j);
                auto p=street_pose(car);
                if(std::fabs(p.y-pos.y)>440||std::fabs(p.x-pos.x)>1700||std::fabs(p.z-pos.z)>1700)continue;
                if(street::gap(street::spec(at<int16_t>(car,tr1::ITEM_OBJECT)),street::relative(p,pos.x,pos.z))<165)return true;
            }
        }
        if(s.age>=145){
            s.down=false;s.guard=20;s.source=-1;
            npc_set_anim(it,npc.base+(d.anim_idle>=0?d.anim_idle:0));
            life::event(i,residents::Recovered);
            log("Westborough: NPC %d recovered, HP %d",i,s.hp);
            return true;
        }
        float t=(s.age-110)/35.f;
        street::get_up(b.out,b.down,s.target,street::state().rigs[slot.oid],t);
    }
    ++s.age;
    update_body(it,i,s);
    return true;
}
