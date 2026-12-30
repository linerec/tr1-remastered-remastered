// Inside city_watch. A report puts a uniform on the street. Only his eyes
// can keep a search alive, and he only knows her last corner.
void report_crime(uint32_t deed,const minds::Deed& d) {
    if (d.who!=minds::kLara || law.state==Taken) return;
    const int level=d.kind==minds::Killed?5:d.kind==minds::Shot?4:d.kind==minds::KnockedDown?3:
        d.kind==minds::Fight?2:d.kind==minds::Shove || d.kind==minds::Threat || d.kind==minds::Theft ||
        d.kind==minds::WildDrive || d.kind==minds::OverPavement?1:0;
    if (!level || (!brawl::eyes && (d.to==minds::kNobody || d.kind==minds::Killed))) return;
    const bool worse=level>=2 && law.level>=level && g.now.seconds>law.report+.25;
    law.level=(std::min)(5,(std::max)(level,law.level+int(worse)));
    law.report=law.seen=g.now.seconds;
    law.lx=d.x; law.lz=d.z;
    law.quiet_until=0;
    if (law.level>=3) {
        begin(deed,d.kind,d.x,d.z);
        if (auto* c=case_near(d.x,d.z,45)) c->called=g.now.seconds-10;
    }
    if (law.state==Asked) { enter(Approached); stay(g.crew[law.officer],Follows,1e6); }
}
void search() {
    if (!law.level || law.state==Taken) return;
    const double now=g.now.seconds;
    if (now-law.seen>14 && now>=law.fade && law.state<=Sought) {
        law.fade=now+9;
        if (!--law.level) { minds::settled(g.now.minute,0); calm_down(45); return; }
    }
    if (law.level==5 && g.w.cars && now>law.block_at && now-law.seen<3) {
        const float v=std::hypot(g.now.vx,g.now.vz);
        const float sn=v>kM?g.now.vx/v:std::sin(g.now.yaw), cs=v>kM?g.now.vz/v:std::cos(g.now.yaw);
        const float ahead=(std::max)(46*kM,(std::min)(120*kM,12*v));
        law.block=g.w.cars->summon(traffic::Police,law.lx+sn*ahead,law.lz+cs*ahead);
        law.block_at=now+(law.block<0?5:65);
        if (law.block>=0) {
            law.car=(*g.w.cars)[law.block].id;
            g.w.cars->hold(law.block,46);
        }
    }
    if (law.state>Sought || now<law.send || now<law.quiet_until || g.now.room>=0) return;
    law.send=now+12;
    for (const auto& o:g.crew) if (o.who!=~0u && o.role==Beat) return;
    const uint32_t c=somebody(g.police,uint32_t(now*31));
    auto* o=place_for();
    if (!o || c==~0u) return;
    // Come round a corner on foot. Never put him down in sight.
    for (int i=0;i<30;++i) {
        const float a=i*2.4f, r=(10+i*.87f)*kM;
        float x=law.lx+std::sin(a)*r,z=law.lz+std::cos(a)*r;
        const int l=g.w.net->lies(x,z);
        if (l<0 || l&24 || g.w.net->sees(g.now.x,g.now.z,x,z)) continue;
        if (g.w.folk->set_down(c,x,z,a+3.14159f)<0) continue;
        o->who=c; o->role=Beat; o->sent=true;
        order(*o,law.lx,law.lz,1.4f,law.level==1?1.8f:3.6f,Searches);
        return;
    }
}
const traffic::Vehicle* block() {
    if (law.level!=5 || !g.w.cars || law.block<0 || !g.w.cars->there(law.block,law.car)) return nullptr;
    return &(*g.w.cars)[law.block];
}
