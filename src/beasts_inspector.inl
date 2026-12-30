// The man seen in the distance and the one in the throat share the uniform.
// A switch must go cold or he must walk clear before the next discharge.
void inspector(Beast& b) {
    const V chest=b.p+up(2.1f), d=flat(s.her-b.p);
    const float reach=len(d);
    if (!s.finale) {
        if (!b.noticed) {
            if (!seen(chest)) return;
            b.noticed=true;
            b.ticks=0;
            glimpsed|=1u<<s.section;
        }
        if (b.ticks>=39) {
            b.play(Turn,(b.ticks-39)*dt*1.45f);
        }
        else b.play(Loom,b.age);
        if (b.ticks>84) b.set(Gone);
        return;
    }
    if (b.mode==Heap) return;
    if (b.mode==Falling) {
        b.folded=ease(b.ticks/34.f);
        b.roll=sat(b.ticks/48.f);
        if (b.ticks==34) {
            b.set(Heap);
            s.done=true;
            event("bt_fold",b.p);
        }
        return;
    }
    const bool live=at(h.rail,b.p);
    if (!live) b.charged=false;
    b.glow=lamp(chest)?sat(b.gape*3):0;
    if (b.mode==Rest) {
        if (b.ticks==13) event("bt_return_light",b.p);
        if (b.ticks<60) b.play(Down,b.ticks*dt);
        else if (s.round==3) {
            b.play(Sit,std::min(3.f,(b.ticks-60)*dt));
            if (b.ticks>=150 && h.five) {
                b.set(Offer);
                event("bt_five",s.her);
            }
        } else {
            b.play(Rise,(b.ticks-60)*dt);
            if (b.ticks>=134) {
                b.set(Hunting); b.gape=0; b.hp=12; b.cooldown=31;
            }
        }
        cloth(b,0);
        return;
    }
    if (b.mode==Offer) {
        b.play(ClipTicket,b.ticks*dt);
        b.opening=ease((b.ticks-44)/6.f)*(1-ease((b.ticks-51)/7.f));
        if (b.ticks==50) event("bt_ticket",b.p);
        if (b.ticks>=88) { b.set(Falling); b.glow=b.gape=0; }
        return;
    }
    if (live && !b.charged && s.round<3) {
        ++s.round;
        b.charged=true; b.shy=0;
        b.set(Rest);
        b.stun=0;
        event("bt_blackout",b.p);
        return;
    }
    if (b.shy) {
        // Hold the recoil at the part of the sweep where the arm crosses his face.
        b.play(Sweep,(std::min)(.64f,(91-b.shy)*.054f));
        --b.shy;
        cloth(b,0);
        return;
    }
    if (b.mode==Warning) {
        // The plate was under her nine ticks before the 21 tick warning.
        const bool punch=b.blow%2==0;
        const Clip blows[]={Punch,Sweep,Stab,Back};
        b.play(blows[b.blow%4],b.ticks*dt);
        if (b.ticks==21) {
            bool caught=false;
            if (punch) {
                auto& plate=s.hole[s.holes++%plates];
                plate.p=b.target;
                plate.p.y=ground(b.target+up(.3f));
                plate.extra=Hole;
                event("bt_plate",plate.p);
                caught=len(flat(s.her-b.target))<.91f && fabsf(s.her.y-plate.p.y)<.7f;
            } else caught=reach<2.48f && dot(front(b.yaw),d)>-.12f && fabsf(s.her.y-b.p.y)<1.8f;
            if (caught && !wall(chest,s.her+up(1))) harm(b,punch?240:165,1.02f);
        }
        if (b.ticks>=42) {
            ++b.blow;
            b.set(Hunting);
            b.cooldown=31-6*s.round;
        }
        cloth(b,0);
        return;
    }
    if (b.stun>0) { b.play(Reel,(23-b.stun--)*dt); return; }
    turn(b,d,.12f);
    if (reach<2.32f && fabsf(s.her.y-b.p.y)<1.9f && !b.cooldown && !wall(chest,s.her+up(1))) {
        b.set(Warning);
        b.target=s.track[(s.clock+23)%32];
        if (len(flat(b.target-b.p))>3.7f || wall(chest,b.target+up(.38f))) b.target=s.her;
        event(b.blow%2?"bt_sweep":"bt_punch",b.target);
        return;
    }
    const float step_=(.049f+s.round*.009f)*(1-.27f*b.gape);
    if (reach>1.48f && walk(b,d,step_,.44f,.37f)) {
        b.phase+=step_;
        b.play(Stride,b.phase);
        cloth(b,1);
    } else {
        b.play(Loom,b.age);
        cloth(b,0);
    }
}
int section(const char* name) {
    if (!name) return 0;
    for (auto key:{"kc_walk","kc_halt","kc_cable"}) if (!strcmp(name,key)) return 1;
    for (auto key:{"kc_shed","kc_pits"}) if (!strcmp(name,key)) return 2;
    for (auto key:{"kc_storm","kc_drain"}) if (!strcmp(name,key)) return 3;
    for (auto key:{"kc_bath","kc_hypo","kc_shaft"}) if (!strcmp(name,key)) return 4;
    return 5;
}
