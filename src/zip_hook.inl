// JOY hill. The ninth line is permanent and needs no line thrower.
// Share the hang, placement, velocity handoff and ordinary line release.
constexpr int runway=8;
bool on_wire(World& w,uint8_t* it) {
    const bool riding=s.ride==runway;
    if (!w.town || !canPlay(it) || (!riding && (s.attached() || s.shot.state!=Flight::Idle))) {
        if (riding) { zip::leave(); release(it); }
        return false;
    }
    const uint32_t action=game::IN_ACTION_CLASSIC|game::IN_ACTION_MODERN;
    const uint32_t flags=raw_input_flags(), fresh=flags&~s.previous;
    const bool grab=!s.selected && !s.letGo && (flags&action) && actkey::holder().who==actkey::Nobody;
    const bool let=riding && (fresh&(action|game::IN_JUMP|4096|32));
    const V p=cityPoint(w.feet);
    const auto& weather=rope::line();
    const auto wire=zip::frame().wire;
    const float wind=weather.wind*(weather.from[1]*wire.dx-weather.from[0]*wire.dz);
    zip::Pose q;
    if (!zip::step(p.x,p.y,p.z,grab,let,(flags&2)!=0,int(bool(flags&1))-int(bool(flags&2)),wind,q)) return false;
    s.previous=flags;
    s.selected=s.aiming=false;
    link().selected=false;
    s.ride=runway; s.holding=true;
    const V grip=levelPoint({q.x,q.y,q.z}), forward=facing(q.yaw), side=facing(q.yaw+1.57079633f);
    // Let the boots swing underneath the grip as the brake takes up.
    const float settle=q.bar ? clamp(float((zip::frame().wire.length-zip::frame().at)/20.),0,1) : 1.f;
    const V hang=unit(down+forward*(sinf(q.pitch)*settle)+side*(sinf(q.roll)*settle));
    const V feet=grip+hang*(q.bar?float(zip::reach*metre):reach);
    s.launch=unit(forward-down*q.grade)*(q.speed*metre/30);
    if (q.arrived) {
        s.launch=forward*12+down*6;
        place(w,it,feet);
        s.letGo=18; release(it); publish(w); return true;
    }
    if (!place(w,it,feet) || q.release) {
        zip::leave(); s.letGo=12; release(it); publish(w); return true;
    }
    if (!riding) pose(it,game::ST_HANG,96);
    read<int16_t>(it,game::ITEM_ROT_Y)=int16_t(q.yaw/rad);
    field<uint32_t>(game::RVA_INPUT_FLAGS)&=~(action|game::IN_JUMP);
    if (q.bar) {
        moves::Want b;
        b.move=moves::ToyBar; b.grip=moves::Rung; b.held=3;
        b.yaw=q.yaw; b.pitch=-q.pitch*settle; b.roll=q.roll*settle;
        b.phase=clamp(.5f+.35f*q.pitch+.33f*q.braking,0,1);
        (feet-hang*382).put(b.body);
        for (int i=0;i<2;++i) {
            const V across=side*(i?1.f:-1.f);
            (grip+across*103).put(b.hand[i]);
            if (q.braking>.02f) {
                (feet+across*60+(forward*283-down*244)*q.braking).put(b.foot[i]);
                b.held|=uint8_t(4<<i);
            }
        }
        moves::want(b);
    } else want(w,moves::SlideLine,grip);
    publish(w);
    return true;
}
