// Included by lara_moves.cpp. The reach of the line thrower, sampled
// relative to the chest. Leave both running legs and the lamp arm alone.
bool signalArm(uint8_t* item,int tick_) {
    using namespace detail;
    Want w;
    w.move=FireHook;
    const auto* clip=choose(w).a;
    Pose pose;
    Rig rig;
    if (!clip || !skeleton(rig) || !posture::read(item,pose.j)) return false;
    constexpr float duration=float(city::charge::finish);
    const float weight=posture::soft((std::min)({1.f,tick_/7.f,(duration-tick_)/7.f}));
    Turns r;
    sample(*clip,tick_/duration,r);
    const Mat chest=pose.j[7].r*r.r[7].inv();
    for (int i=8;i<=10;++i) {
        pose.j[i].r=mix(pose.j[i].r,chest*r.r[i],weight);
        if (i>8) fk(pose,rig,i);
    }
    posture::write(item,pose.j);
    return true;
}
