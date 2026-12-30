// Street side of the minds. Nothing here depends on the player executable.
double next_focus = 0;
focus::Person faces_[kNear+42];
struct KeptWatch { uint32_t id=~0u; odd::Watch watch; };
KeptWatch sights[kNear*2];
focus::Frame street_frame(const Now& n) {
    focus::Frame f;
    f.now=n.seconds; f.world=&g.world; f.day=int(n.minute/1440); f.hour=int(n.minute/60)%24;
    f.her={n.x/kM,n.z/kM}; f.eye={n.ex/kM,n.ez/kM}; f.y=n.y/kM; f.speed=std::hypot(n.vx,n.vz)/kM;
    f.busy=n.busy; f.riding=n.riding; f.gun=n.armed; f.dark=n.dark; f.rain=n.rain;
    const auto& view=focus::street();
    f.under=view.under; f.high=view.high; f.submerged=view.submerged; f.killing=view.killing;
    f.people=faces_;
    f.wake=[](int i){ if(there(i)) call_[size_t(i)]=1; };
    f.learn=pass_word;
    f.kin=[](uint32_t id,uint32_t to) {
        const Tie* a=nullptr;
        for(int i=0,n_=ties(id,&a);i<n_;++i)
            if(a[i].who==to && ((a[i].kind>=TMate && a[i].kind<=TKin) || a[i].kind==TLove)) return true;
        return false;
    };
    f.ground=[](int i,focus::Point p) {
        if(!there(i) || !g.world.net) return false;
        float x=p.x*kM,z=p.z*kM;
        int at=g.world.net->lies(x,z);
        if(at<0 || (at&24) || !same_side(px[size_t(i)],pz[size_t(i)],x,z)) return false;
        auto can=focus::street().can;
        return !can || can(i,x,z);
    };
    f.phone=[](int i,focus::Point& p) {
        if(!g.world.net) return -1;
        auto q=alarm_near(px[size_t(i)],pz[size_t(i)],40);
        Alarm here;
        if(!q) {here.x=g.now.x;here.z=g.now.z;q=&here;}
        float d;
        int k=telephone(*q,i,d);
        if(k>=0) {auto& o=g.world.net->places[size_t(k)];p={o.x/kM,o.z/kM};}
        return k;
    };
    f.ring=[](uint32_t deed_){if(auto q=alarm_of(deed_)) q->rang=true;};
    return f;
}
void street_deed(uint32_t number,const Deed& d) {
    if(!g.on || g.now.room>=0 || !g.world.folk || std::abs(g.now.minute-d.minute)>1 ||
       metres(d.x,d.z,g.now.x,g.now.z)>48) return;
    const uint32_t target=d.to==kLara || d.to==kNobody?kNobody:as_citizen(d.to);
    auto& stage=focus::town();
    if(d.kind==Kindness || d.kind==Help || d.kind==Rescue) {
        for(auto& c:stage.groups) if(c.type && target!=kNobody && c.event.subject==target) {
            c.tended=true;c.turn(g.now.seconds);return;
        }
        return;
    }
    if(d.kind==Shove || d.kind==Stared || d.kind==Gift || d.kind==Returned || d.kind==Paid) return;
    const char* key=d.kind==OnTheCar?"stands_on_it":d.kind==Barged?"behaves_oddly":nullptr;
    if(!key) for(const auto& e:world::kEvents) if(world::has(e.deeds,deed_name(d.kind))) {key=e.name;break;}
    if(!key) return;
    focus::Event e={key,{d.x/kM,d.z/kM},number};
    if(d.kind==OnTheCar) e.owner=target;
    if(d.kind==KnockedDown || d.kind==Killed || d.kind==Collapse || d.kind==Tears || d.kind==Quarrel)
        e.subject=target==kNobody && d.who!=kNobody && d.who!=kLara?as_citizen(d.who):target;
    if(d.who==kLara) e.facts|=odd::Hers;
    else if(d.who<g.n+1u && !(person(as_citizen(d.who)).flags&Woman)) e.facts|=odd::His;
    if(e.subject<g.n && (d.kind==Killed || d.kind==KnockedDown || d.kind==Collapse))
        e.facts|=person(e.subject).flags&Woman?odd::SheFell:odd::HeFell;
    // Crash with no target is a collision between vehicles. Only a fallen
    // pedestrian licenses remarks about a person being struck.
    if(d.kind==KnockedDown || (d.kind==Killed && g.now.riding)) e.facts|=odd::CrashHit;
    if(d.kind==NearMiss && target<g.n && person(target).age>=18) e.subject=target;
    if(d.kind==NearMiss) e.facts|=odd::NearMissed;
    if(d.kind==WildDrive) e.facts|=odd::WildDriving;
    if(d.kind==OverPavement) e.facts|=odd::OnPavement;
    if(d.kind==KnockedDown || d.kind==Crash || d.kind==OverPavement) e.facts|=odd::ByCar;
    e.y=g.world.net?g.world.net->height(d.x,d.z)/kM:g.now.y/kM;
    stage.open(e,street_frame(g.now));
    next_focus=0;
}
void observe(const focus::Person& p,const walkers::Walker& w,const Slot& a,const focus::Frame& f) {
    auto* pick=sights;
    for(auto& k:sights) {
        if(k.id==p.id) {pick=&k;break;}
        if(k.watch.prev<pick->watch.prev) pick=&k;
    }
    if(pick->id!=p.id) {pick->watch={};pick->id=p.id;}
    odd::Sample b;
    b.time=f.now; b.citizen=true; b.rain=f.rain; b.speed=w.speed/kM;
    const char* card=card_name(w.card);
    b.faint=p.age>=18 && (w.act==city::ActSlump || std::strstr(card,"faint"));
    b.cries=w.act==city::ActWeep || w.act==city::ActGrief || std::strstr(card,"cries");
    b.mutters=std::strstr(card,"talks_to_himself")!=nullptr;
    b.drunk=p.age>=18 && (a.s.seems==Tipsy || std::strstr(card,"drunk_"));
    b.quarrel=std::strstr(card,"couple_row") || std::strstr(card,"words_in_the_street");
    b.lost=std::strstr(card,"map_")!=nullptr;
    b.dropped=p.id==focus::street().lost;
    b.alone=p.age<11 && p.with==kNobody;
    const auto list=pick->watch.read(b);
    for(int j=0;j<list.n;++j) {
        auto& o=list.item[j];
        int at;
        if(focus::town().member(p.id,at)) continue;
        if(o.deed) {
            if(o.kind==odd::Row && p.with==kNobody) continue;
            deed({o.kind==odd::Row?as_who(p.with):kNobody,as_who(p.id),o.deed,w.now.x,w.now.z,g.now.minute,0});
        } else focus::town().open({o.event,p.p,0,p.id,kNobody,o.facts,false,p.y},f);
    }
}
void street_step(const Now& n) {
    if(n.room>=0) {for(auto& c:focus::town().groups) c.type=nullptr;return;}
    if(n.seconds<next_focus && n.seconds>next_focus-1 && n.armed==focus::town().now.gun) return;
    next_focus=n.seconds+.18;
    focus::Frame f=street_frame(n);
    auto collect=[&](int i,bool watch) {
        if(!there(i) || inside(i)) return;
        auto& a=slot[size_t(i)]; const auto& w=body(i);
        if(a.who!=w.id || gone(w)) return;
        const auto b=person(a.who);
        focus::Person p;
        p.id=a.who;p.slot=i;p.p={w.now.x/kM,w.now.z/kM};p.y=w.now.y/kM;
        p.age=b.age;p.courage=b.cou;p.warmth=b.war;p.humour=b.hum;p.talk=b.tal;p.worry=b.wor;
        p.admire=a.b.admiration;p.woman=(b.flags&Woman)!=0;p.police=(b.flags&Police)!=0;
        p.parent=(b.flags&(HasKids|HasSmall|HasBaby))!=0;
        p.trained=p.police || (b.flags&Medic);
        p.trade=p.police?"constable":b.standing==Studies?"student":b.standing==Retired_?"retired":"";
        p.hurry=(a.is&Is_late)!=0;
        p.visitor=b.standing==Visits;p.working=w.purpose==walkers::ToWork;
        if(g.world.book && (b.flags&Medic)) {
            const char* job=g.world.book->ways(p.id); // FEEL: the trade is in the diary, not the clothes
            if(g.world.book->post(p.id)==6 || std::strstr(job,"title=nurse")) p.trade="nurse";
            else if(g.world.book->post(p.id)==7 || std::strstr(job,"title=doctor")) p.trade="doctor";
        }
        int other=w.with>=0?w.with:follower[size_t(i)];
        if(there(other)) p.with=body(other).id;
        if(watch && (w.doing==walkers::Walk || w.doing==walkers::Stand || w.card || p.id==focus::street().lost))
            observe(p,w,a,f);
        if(!focus::town().active()) return;
        p.dx=std::sin(w.now.yaw);p.dz=std::cos(w.now.yaw);
        p.available=!on_duty(p.id) && w.doing!=walkers::Board && w.doing!=walkers::Lie;
        if(!p.trained && b.age>=18 && g.world.book) {
            int count=0;auto facts=g.world.book->facts(p.id,count);
            for(int j=0;j<count;++j) if(citizens::fact(facts[j]).rel==citizens::RServedWith) {p.trained=true;break;}
        }
        faces_[f.count++]=p;
    };
    bool active=focus::town().active();
    for(int j=0;j<nnear;++j) collect(near_[j],true);
    if(!active && focus::town().active()) {f.count=0;for(int j=0;j<nnear;++j) collect(near_[j],false);}
    for(auto& c:focus::town().groups) if(c.type) for(int j=0;j<c.n;++j) {
        auto& p=c.m[j].human;
        int k=0;while(k<f.count && faces_[k].id!=p.id) ++k;
        if(k==f.count && !c.m[j].gone) collect(p.slot,false);
    }
    focus::town().step(f);
    will::events();
}
