// Control thread, after beds(). Keep each play alive only while its owner is sounding.
if(outcry_audio::feed.live) {
    using namespace outcry;
    using namespace outcry_audio;
    feed.choose(loaded==g.bank?take:silent);
    static uint32_t lastPop,lastFall;
    for(const Shot& s:g.shot) if(s.key && s.wait<=kStep) {
        if(s.snd==firework && s.key>lastPop) {
            lastPop=s.key;
            feed.notice(outcry::Pop,w.ear[0],w.ear[2],~0u,0);
        }
        if(s.snd==landing && s.gain>=1.78f && s.key>lastFall) {
            lastFall=s.key;
            feed.notice(outcry::Fall,s.p[0],s.p[2],~0u,0);
        }
    }
    const Cry* list;
    int total=feed.live(list);
    for(int j=0;loaded && j<total && out.count<citymix::kPlays;++j) {
        const auto& c=list[j];
        if(c.line>=GetDown || size_t(c.clip)>=loaded->count()) continue;
        int h=table[c.voice][c.kind+c.line];
        if(h<0) continue;
        Play v;
        v.clip=uint16_t(c.clip);
        place(v,0xce000000u|(c.key&0xffffff),step_stone,loaded->groups()[h],c.p,c.gain,120,20000);
        v.send*=1.5f;                                   // recorded close and dry: the houses have to answer
        const float dx=c.p[0]-w.ear[0],dz=c.p[2]-w.ear[2],d=std::sqrt(dx*dx+dz*dz)/kM;
        if(d<5) v.gain*=.80f+.04f*d;                   // nobody screams into her ear
        static uint32_t newest;
        if(c.key>newest) {                              // which of them was heard, for whoever is asked about it later
            newest=c.key;
            trmod::log("city: cry %s %.0f m",loaded->groups()[h].name,d);
        }
        out.play[out.count++]=v;
    }
    const auto& b=feed.beds();
    float levels[]={.46f*b.near_,.21f*b.far_,.24f*b.shaken,.37f,.31f};
    for(int i=0;loaded && i<5 && out.count<citymix::kPlays;++i) {
        if(crowds[i]<0 || levels[i]<=.001f) continue;
        const auto& q=loaded->groups()[crowds[i]];
        Play v;
        v.key=0xcd100000u+i; v.clip=uint16_t(q.first); v.bus=citymix::Beds;
        v.gain=levels[i];v.send=.62f;v.cut=i==1?2400.f:13500.f;
        if(i<3) v.flags=citymix::Loop;
        else {
            double t=b.seconds-(i==3?b.gasp:b.scream);
            const auto& c=loaded->clip(v.clip);
            if(t<0 || t>=double(c.frames)/c.rate) continue;
        }
        out.play[out.count++]=v;
    }
}
