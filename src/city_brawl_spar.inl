// The old sequence keeps its rhythm, wind-up, parry and hit stop. In town
// there is no paired root motion. Lara can miss and has to close the gap.
spar::Target city_opponent(uint8_t* lara) {
    const auto a=street_pose(lara);
    spar::Target t;
    if (a.z<city::kZ*1024.f) return t;
    t.item=brawl::nearest(a.x-city::kX*1024.f,2560-a.y,a.z-city::kZ*1024.f,a.yaw,
                          fight.defence.reply?fight.defence.attacker:fight.seq.hits?fight.seq.locked:-1,t.distance,t.bearing);
    return t;
}
namespace performance {
extern street::Rig wholeRig;
bool skeleton();
bool sample(int,float,int,street::Frame&);
}
static street::V end_of_blow(const street::Frame& f,int j) {
    const auto p=motionkit::joint(f,performance::wholeRig,j);
    return p+street::unit(p-motionkit::joint(f,performance::wholeRig,j-1))*39.f;
}
bool city_approach(uint8_t* lara,int id,const spar::Sequence& q) {
    float x,y,z;
    if (!brawl::target(id,x,y,z)) return false;
    const auto a=street_pose(lara);
    auto& yaw=at<int16_t>(lara,tr1::ITEM_ROT_Y);
    yaw=turn_toward(yaw,yaw_to(x+city::kX*1024.f-a.x,z+city::kZ*1024.f-a.z),0x0800);
    if (q.tick==0 && performance::skeleton()) {
        auto move=q.weaving()?q.pending:q.move;
        int anim=q.weaving() || fight.style==spar::Original?spar::first+move:spar::firstStyle+int(fight.style)-1;
        street::Frame f{};
        int j=move==spar::Kick?3:9;
        if (performance::sample(anim,float(spar::contact[move]),15,f))
            brawl::meet(id,(std::max)(end_of_blow(f,j).z,end_of_blow(f,j+3).z)+62);
    }
    return true;
}
bool city_contact(const spar::Sequence& q) {
    const bool low=q.move==spar::Body && fight.style!=spar::Uppercut;
    const int anim=fight.style==spar::Original?spar::first+q.move:spar::firstStyle+int(fight.style)-1;
    street::Frame f{};
    if (!performance::skeleton() || !performance::sample(anim,float(q.tick),15,f)) return false;
    const auto a=street_pose(tr1::lara_item());
    const float sn=std::sin(a.yaw),cs=std::cos(a.yaw);
    const bool kick=q.move==spar::Kick;
    const auto right=end_of_blow(f,kick?3:9), left=end_of_blow(f,kick?6:12);
    const auto p=right.z>left.z?right:left;
    float xyz[]={a.x-city::kX*1024.f+cs*p.x+sn*p.z,2560-a.y-p.y,a.z-city::kZ*1024.f+cs*p.z-sn*p.x};
    if (p.z<=105 || !brawl::hit(q.locked,kick,spar::slap(q.move),low,fight.answering,q.hits,xyz)) return false;
    sound::play(q.move==spar::Kick?"spar_kick":low?"spar_body":spar::slap(q.move)?"spar_slap":"spar_jab");
    return true;
}
void city_incoming(uint8_t* lara) {
    brawl::Incoming b;
    if (!brawl::incoming(b) || !lara || g_scene.on || g_run.on || bike_riding()) return;
    if (b.id<0) { sound::play(b.id==-1?"spar_slap":"spar_body"); return; }
    if (fight.grace) return;
    if (b.ticks>0) {
        if (b.front && !fight.defence.recovery) fight.defence.warn(b.ticks,b.span);
        if (b.ticks==3) sound::play("spar_swish");
        return;
    }
    auto& hp=at<int16_t>(lara,tr1::ITEM_HITPOINTS);
    if (hp<=0 || !lara_free(lara)) return;
    const bool guard=b.front && fight.seq.move==spar::Guard;
    fight.grace=16;
    if (guard && fight.defence.parry(b.id,true)) { sound::play("spar_step"); return; }
    if (!god_mod.on) hp=int16_t((std::max)(1,int(hp)-(guard?4:b.damage)));
    if (guard) fight.notice=10;
    else {
        fight.seq.break_chain();
        const int clip=b.damage>=50?2:b.damage<=14?1:0;
        if (fight.busy || fight.swing.active() || !lara_still(lara)) fight.flinch=clip;
        else { fight.recoil=clip; fight.age=0; }
    }
    sound::play(guard?"spar_jab":"spar_body");
}
void city_flinch(street::Frame& f) {
    if (fight.flinch<0 || f.n!=15) return;
    const char* names[]={"recoil.jab","recoil.cross","recoil.hook"};
    const auto* clip=poses::bank().find(0,names[fight.flinch]);
    if (!clip || !clip->size()) return;
    const int t=16-fight.grace;
    const float w=(std::min)(1.f,(std::min)((t+1)*.55f,fight.grace*.18f));
    crowdpose::upper(f,clip->at(t),w);
}
void city_hands(street::Frame& f,const street::Rig& rig,street::Pose a,const brawl::Reach& r) {
    if (rig.n!=15 || fight.busy) return;
    const auto p=street::relative(a,r.x+city::kX*1024.f,r.z+city::kZ*1024.f);
    if (p.v<-115 || std::hypot(p.u,p.v)>560) return;
    motionkit::Goals goals;
    for (int i=0;i<2;++i) {
        float x=p.u,y=2560.f-r.y-a.y,z=p.v,pole[3];
        if (!brawl::arm_goal(r.kind,i,x,y,z,pole)) continue;
        const street::V shoulder=motionkit::joint(f,rig,7+3*i);
        auto& arm=goals.arm[i];
        arm.target={x,y,z};
        arm.pole=shoulder+street::V{pole[0],pole[1],pole[2]};
        arm.weight=r.weight;
    }
    motionkit::solve(f,rig,goals);
}
