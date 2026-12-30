// Inside the hook controls. Keep the ordinary shoulder view and mouse input.
namespace station = ::trmod::rescue;
void rescueWorld(uint8_t* it,V p) {
    bool home=!eng::two() && game::level()==0;
    uint32_t keys=raw_input_flags();
    bool pull=(keys&(game::IN_ACTION_CLASSIC|game::IN_ACTION_MODERN))!=0;
    bool leave=(keys&(15u|32u|4096u|game::IN_JUMP|game::IN_STEP_LEFT|game::IN_STEP_RIGHT))!=0;
    station::world(home,station::local(p.x,p.y,p.z),home && canPlay(it) && !airborne(it),pull,leave);
}
bool rescueHands(World& w,Input& k,V hand) {
    if (!station::active) return false;
    bool hit=false;
    if (!station::working()) {
        if (!s.aiming) return false;
        V tip=hand+facing(s.yaw+1.57079633f)*108+s.aim*320+down*18;
        if (!station::aim(station::local(tip.x,tip.y,tip.z),{s.aim.x,-s.aim.y,s.aim.z},k.fire,hit)) return false;
        if (k.fire) {
            noise(Bang,hand);
            if (!station::loan) hook_model::fired();
            command.best=command.at=false;
        }
    }
    // The sight closes only when the falling line will actually reach a
    // hand. No correction of the shot, even by one degree.
    s.lock={};
    if (hit) { s.lock.cost=0; s.lock.p=hand+s.aim*4600; }
    if (station::working()) {
        field<uint32_t>(game::RVA_INPUT_FLAGS)&=~(game::IN_ACTION_CLASSIC|game::IN_ACTION_MODERN);
        if (station::read().sim.stage==station::Flying) want(w,moves::FireHook,hand);
        else station::pose();
    } else want(w,moves::AimHook,hand);
    publish(w);
    return true;
}
// A guest can try the station's gear before opening the museum. There is
// no climbing shot, kit award or entry on the museum card in this path.
void borrowed(World& w,uint8_t* it) {
    s.selected=true;
    Input k=controls(it);
    if (!rescueHands(w,k,w.feet-down*reach)) {
        s.lock={};
        if (s.aiming) want(w,moves::AimHook,w.feet-down*reach);
        publish(w);
    }
}
