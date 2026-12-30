// The platform is still on its timetable. Change a waiter's attention,
// never the progress of someone crossing a sill or riding the stairs.
void Folk::Work::platform() {
    if (first) alarm={};
    if (!v.travel || v.room==Ride || v.room==Hall || shut(v.hour)) { alarm={}; return; }
    const Travel& t=*v.travel;
    const double now=v.clock;
    auto& a=alarm;
    const int lo=firstLine(v.room), hi=lastLine(v.room);
    // The older rooms have no guard marks. Give the same railway staff
    // a standing duty beside the strip board, even between trains.
    for (int l=lo;l<hi;++l) {
        const auto& r=t.rail(l);
        bool staffed=false;
        for (int i=0;i<n;++i) {
            const auto& c=stage[i];
            if (walkers[c.slot].guard && c.mark.leg==Pause && std::fabs(c.mark.p.y-r.p.y)<.2f &&
                std::fabs(c.mark.p.z-r.p.z)<5) { staffed=true; break; }
        }
        if (!staffed && n<cap) {
            Mark m;
            m.p={r.p.x+(l%2 ? 3.f : -3.f),r.p.y,r.p.z+r.side*(r.gap+1.46f)};
            m.yaw=r.side>0 ? pi : 0; m.act=ActWatch;
            dress(1870+l,mix(751+l),l%2 ? "railway.f" : "railway.m");
            ++left[v.room]; add(1870+l,m);
        }
    }
    if (t.bed>=lo && t.bed<hi && (!a.below || t.bed!=a.line)) {
        a.line=t.bed; a.below=true; a.began=now; a.guard=-1;
        a.spoke=a.answered=false; a.impact=a.back=-100;
    }
    if (t.struck) {
        a.line=t.bed>=0 ? t.bed : t.near_;
        a.impact=now; a.spot=v.lara; a.below=true;
    }
    if (a.below && (t.risen || (t.bed<0 && !t.struck && !t.down))) {
        a.below=false;
        a.back=t.aboard ? -100 : now;
    }
    const bool start=t.down>0 || now-a.impact<1.58, returned=!a.below && now-a.back<10;
    const bool alarmed=a.below || start || returned;
    const int line=alarmed ? a.line : t.near_;
    const bool valid=line>=lo && line<hi && !t.aboard;
    const auto& rail=t.rail(valid ? line : lo);
    const Point focus=start ? a.spot : v.lara;
    const float elapsed=float(now-a.began);
    const bool urgent=a.below && t.coming>=0 && t.coming<4;
    const bool edge=valid && !alarmed && t.coming>0 && t.coming<=6 &&
        std::fabs(v.lara.z-rail.p.z)<rail.gap+.51f && std::fabs(v.lara.y-rail.p.y)<.42f;
    int best[6]={-1,-1,-1,-1,-1,-1}, guard=-1;
    float nearest[6]={401,401,401,401,401,401}, stationDistance=1.e6f;
    const auto waiting=[](const Mark& m){return m.leg==Pause && !m.chair && !m.ladder;};
    for (int i=0;i<n;++i) {
        auto& c=stage[i];
        auto& w=walkers[c.slot];
        auto& m=c.mark;
        if (w.child && !m.chair && (m.leg==Pause || m.leg==Open)) for (int l=lo;l<hi;++l) {
            const auto& r=t.rail(l);
            if (std::fabs(m.p.y-r.p.y)>.28f) continue;
            const float z=m.p.z-r.p.z;
            if (std::fabs(z)<r.gap+1.35f) m.p.z=r.p.z+std::copysign(r.gap+1.35f,z);
        }
        if (!valid || !waiting(m) || w.dog || w.child || std::fabs(m.p.y-rail.p.y)>.42f) continue;
        const float d=dist2(m.p-focus);
        if (w.guard) {
            if (std::fabs(m.p.z-rail.p.z)<5.5f && d<stationDistance) { guard=i; stationDistance=d; }
            continue;
        }
        if (!a.below || d>=nearest[5]) continue;
        int k=5;
        while (k>0 && d<nearest[k-1]) { best[k]=best[k-1]; nearest[k]=nearest[k-1]; --k; }
        nearest[k]=d; best[k]=i;
    }
    const auto cue=[&](const char* sound,const char* strip,Point p) { f.cues.push_back({sound,strip,p,now}); };
    if (edge && guard>=0 && now-a.call>12) {
        constexpr const char* lines[]={"ub_line1","ub_line2","ub_line3","ub_line4"};
        cue(nullptr,lines[t.now(line).serial%4],stage[guard].mark.p);
        a.call=now;
    }
    if (valid && guard>=0) {
        const Point p=stage[guard].mark.p;
        if (a.below && a.guard<0 && !start) { cue("whistle_guard",nullptr,p); a.guard=stage[guard].slot; }
        if (a.below && elapsed>.87f && !a.spoke && !start && !urgent) {
            // Two of the passengers' lines are a man's voice, two a woman's.
            constexpr const char* lines[]={"ub_hand","ub_up","ub_arm","ub_step","ub_coat","ub_room"};
            unsigned j=best[0]<0 ? 0 : mix(unsigned(a.began*10))%6;
            if (j>=2) j=2+j%2+(walkers[stage[best[0]].slot].she ? 2 : 0);
            cue(nullptr,lines[j],j<2 ? p : stage[best[0]].mark.p);
            a.spoke=true;
        }
        if (returned && now-a.back>.81 && !a.answered) {
            cue(nullptr,t.now(line).serial%2 ? "ub_back" : "ub_book",p);
            a.answered=true;
        }
    }
    // If she climbed clear just before it arrived, a second, quieter
    // answer from the cab, only when its window is actually beside her.
    if (valid && returned && now-a.back>4.9 && !a.spoke) {
        const Train train_=t.now(line);
        const float cab=rail.p.x+train_.x+t.ahead_of(line)*30.2f;
        if (train_.there && train_.speed<1 && std::fabs(cab-v.lara.x)<7) {
            cue(nullptr,train_.serial%2 ? "ub_cab" : "ub_stop",{cab,rail.p.y+1.46f,rail.p.z+rail.side*1.32f});
            a.spoke=true;
        }
    }
    // A companion turns the children back before other people step in.
    int escort=-1;
    if (valid && a.below) {
        float least=100;
        for (int i=0;i<n;++i) if (walkers[stage[i].slot].child && waiting(stage[i].mark) &&
                dist2(stage[i].mark.p-focus)<256) {
            for (int j=0;j<n;++j) {
                const auto& w=walkers[stage[j].slot];
                const auto& m=stage[j].mark;
                const float d=dist2(m.p-stage[i].mark.p);
                if (d<least && !w.guard && !w.child && !w.dog && waiting(m) && std::fabs(m.p.y-rail.p.y)<.3f &&
                    j!=best[0] && j!=best[1] && j!=best[2]) { escort=j; least=d; }
            }
            break;
        }
    }
    for (int i=0;i<n;++i) {
        auto& c=stage[i];
        auto& m=c.mark;
        auto& w=walkers[c.slot];
        if (m.leg==Carriage || m.leg==Threshold || m.leg==Belt || m.ladder || w.dog) continue;
        const float d=dist2(m.p-focus);
        const bool lead=i==escort || w.child;
        const bool same=valid && std::fabs(m.p.y-rail.p.y)<.52f;
        if (waiting(m)) {
            float goal=0;
            if (same && a.below && !start) {
                const float z=m.p.z-rail.p.z;
                if (lead && d<256 && std::fabs(z)<5.6f)
                    goal=std::copysign((std::min)(1.35f,5.6f-std::fabs(z)),z);
                else if (i==guard && elapsed>.58f && std::fabs(z)<5.5f)
                    goal=std::copysign(rail.gap+.43f,z)-z;
            }
            const float step=urgent ? .063f : .042f;
            w.aside+=clamp(goal-w.aside,-step,step);
            m.p.z+=w.aside;
            if (goal || w.aside) m.leg=Open;
        } else w.aside=0;
        if (!same || lead || (!alarmed && !(edge && i==guard))) continue;
        if (d>400 && i!=guard) continue;
        int rank=6;
        for (int j=0;j<6;++j) if (best[j]==i) rank=j;
        const float delay=rank<6 ? .11f+.134f*rank : .59f+unit(w.key)*.75f;
        if (a.below && !start && elapsed<delay*(urgent ? .45f : 1.f) && i!=guard) continue;
        const bool away=start && now-a.impact>.34 && w.key%3==0;
        Point target=focus+Point{0,1.19f,0};
        if (away) target=m.p+(m.p-target);
        m.flags|=PersonLooks; m.look=target;
        m.expression=start || urgent ? MienFear : MienSurprise;
        if (m.chair) { m.reaction=start ? ActChairNervous : ActChairHear; continue; }
        if (m.leg!=Pause && i!=guard) continue;
        // The back rows hear the whistle and look over shoulders. Only
        // a ripple of them turn right round as the car gets near.
        if (a.below && !start && rank==6 && i!=guard &&
            (!urgent || d>144 || w.key%3 || t.coming>3.8f-unit(w.key)*1.6f)) continue;
        m.yaw=std::atan2(target.x-m.p.x,target.z-m.p.z);
        if (start) m.reaction=away ? ActStepBack : now-a.impact<.62 ? ActFright : ActFrozen;
        else if (returned) m.reaction=ActWatch;
        else if (i==guard) m.reaction=a.below && elapsed<.58f ? ActWhistle : ActHalt;
        else if (rank<6) {
            constexpr Act reactions[]={ActPoint,ActAghast,ActHalt,ActFrozen,ActFright,ActStepBack};
            m.reaction=elapsed>2.8f && !urgent ? ActWatch : reactions[rank];
        } else if (urgent) m.reaction=w.key%3 ? ActFrozen : ActAghast;
        if (m.reaction>=0) { m.prop=m.reaction==ActWhistle ? "df_whistle" : nullptr; m.flags&=uint8_t(~PersonMug); }
    }
}
