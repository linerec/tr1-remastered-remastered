// Home traffic and the player. Keep the driver at the last valid point during braking.
bool traffic_live() {
    return street::state().ready && g_sess.level==0 && !g_scene.on && !g_run.on &&
           !menu_is_open() && !wheel_is_open() && !input_gate_active();
}
bool traffic_stop(int car,int model,street::Pose from,street::Pose to,uint8_t* lara) {
    using namespace street;
    auto& s=state();
    auto p=street_pose(lara);
    auto box=spec(model);
    if (std::fabs(p.x-from.x)>3500 || std::fabs(p.z-from.z)>3500 || std::fabs(p.y-from.y)>700) {
        s.touching[car]=false;
        return false;
    }
    if (bike_riding()) {
        const auto rider=s.rider;
        if (!rider.model) return std::hypot(p.x-to.x,p.z-to.z)<box.front+260;
        const Spec other=rideBounds(rider.model);
        if (!overlap(to,box,rider.pose,other)) {s.touching[car]=false;return false;}
        if (!s.touching[car] && !overlap(from,box,rider.pose,other)) {
            const float dx=to.x-from.x,dz=to.z-from.z;
            float speed=std::hypot(dx,dz);
            if (speed>0) speed-=rider.speed*(dx*std::sin(rider.pose.yaw)+dz*std::cos(rider.pose.yaw))/speed;
            street_crash(lara,speed,rider.model!=182 && rider.model!=118,model);
            s.wait[car]=23;
        }
        s.touching[car]=true;
        return true;
    }
    const float before=gap(box,relative(from,p.x,p.z)), after=gap(box,relative(to,p.x,p.z));
    if (before>310) s.touching[car]=false;
    if (after>152 || after>=before || std::fabs(p.y-to.y)>420) return false;
    if (!traffic_live() || !lara_free(lara) || s.touching[car]) return true;
    Contact hit{};
    if (!bumper(from,to,model,p,hit)) return after<=145;
    s.touching[car]=true;
    s.wait[car]=24;
    const int cooldown=s.impact.grace;
    street_crash(lara,hit.speed,false,model);
    if (!cooldown && s.impact.grace && at<int16_t>(lara,tr1::ITEM_HITPOINTS)>0) {
        if (fight.busy) spar_stop(lara);
        s.impact.impulse(hit);
        street_event(crowd::Collision,car);
        if (spar_ready()) {fight.recoil=hit.side<0 ? 1 : 2;fight.age=0;}
    }
    return true;
}
void traffic_tick(uint8_t* lara) {
    auto& s=street::state();
    if (!s.ready || g_sess.level!=0) return;
    if (!bike_riding()) s.rider={};
    auto& impact=s.impact;
    if (impact.grace) --impact.grace;
    if (!impact.shift) return;
    if (!traffic_live() || bike_riding() || !lara_free(lara)) {impact.shift=0;return;}
    const auto here=street_pose(lara);
    const auto start=at<int16_t>(lara,tr1::ITEM_ROOM);
    const int steps=1+int(std::hypot(impact.dx,impact.dz)/44);
    for (int step=1;step<=steps;++step) {
        int16_t room=start;
        const int x=int(std::lround(here.x+impact.dx*step/steps)), z=int(std::lround(here.z+impact.dz*step/steps));
        int ceiling=0;
        const int y=floor_at(x,int(here.y)-256,z,&room,&ceiling);
        if (y==tr1::NO_HEIGHT || std::fabs(y-here.y)>96 || ceiling==tr1::NO_HEIGHT || y-ceiling<800) {
            impact.shift=0;
            return;
        }
        at<int32_t>(lara,tr1::ITEM_POS_X)=x;
        at<int32_t>(lara,tr1::ITEM_POS_Z)=z;
        if (room!=at<int16_t>(lara,tr1::ITEM_ROOM))
            reinterpret_cast<NewRoomFn>(g_base+tr1::RVA_ITEM_NEW_ROOM)(item_index(lara),room);
    }
    --impact.shift;
    impact.dx*=.875f;
    impact.dz*=.875f;
}
