// Part of city_deep_folk.cpp. Coach and berth are always numbered facing the engine.
// Two seats turn over at each stop. The key changes only after the old rider has gone.
void Folk::Work::carriages(int l) {
    const Travel& t=*v.travel;
    const bool ride=v.room==Ride;
    const Train train_=t.now(l);
    if (!ride && !train_.there) return;
    const int serial=ride ? v.serial : train_.serial;
    const int leg=ride && t.outside ? t.next(l) : l;
    const int stageNo=leg%2 ? kStops-1-leg/2 : leg/2;
    const float phase=ride ? (t.outside ? 0.f : kGo) : train_.phase;
    const float a=ride ? 1.f : Travel::ahead_of(l);
    const TrackBed& r=t.rail(l);
    // A fixed complement for this run, computed at its origin, independent of the observer.
    const double origin=(serial-1000)*double(kEvery)+offset(leg%2 ? kLines-1 : 0);
    const float h=float(v.hour-(v.clock-origin)*t.rate/3600.);
    const int load=4+int(15*bustle(clamp(h,5.5f,21.95f),v.weekday==0)+.5f);
    constexpr int seats[]={3,14,6,28,17,18,8,9,1,34,7,26,10,27,16,19,31,35,0};
    for (int c=0;c<4;++c) {
        if (ride && c!=v.coach) continue;
        for (int j=0;j<load;++j) {
            const int k=seats[j];
            const bool exchange=j<2;
            if (exchange && !ride) continue;                     // these are Work::changers' for as long as they are to be seen
            const bool incoming=exchange && phase>=21;
            const int section=exchange ? stageNo+int(incoming) : 0;
            const unsigned key=passenger(l%2,serial,c,k,v.seed+unsigned(section)*104729);
            const int i=1500+(l%2)*80+c*20+j;
            dress(i,key);
            Mark m;
            m.p=seat(k); m.act=seated(k); m.chair=true;
            m.yaw=coachMarks[k].yaw; m.line=l; m.trainLine=l; m.serial=serial; m.leg=Carriage;
            if (ride) m.p.z+=kRideMiddle;
            else {
                const float x=r.p.x+train_.x+a*car(c);
                m.p={x+a*m.p.x,r.p.y+kCarFloor,r.p.z+a*m.p.z};
                if (a<0) m.yaw+=pi;
                m.carry=train_.x;
            }
            add(i,m);
        }
    }
}

// Two of every car get out at a stop and two others get in. Nobody comes from nowhere: who gets out goes to the street, however
// long that takes, and who gets in came down from there and waited beside the door. All of it by the clock of the line.
void Folk::Work::changers(int l) {
    const Travel& t=*v.travel;
    const Train here=t.now(l);
    const TrackBed& r=t.rail(l);
    const float a=Travel::ahead_of(l);
    const int stageNo=l%2 ? kStops-1-l/2 : l/2;
    const bool longWay=l>2;
    const Layout& plan=t.layout[v.room];
    constexpr int seats[]={3,14};
    constexpr float kOut=19.8f, kIn=22.2f;                          // when the one stands on the platform, when the other leaves it
    constexpr Act idle[]={ActWait,ActWatch,ActPapers,ActLookRound,ActListen,ActHoldsBag,ActTicket,ActBrushSleeve};
    for (int next=-1;next<2;++next) for (int c=0;c<4;++c) for (int j=0;j<2;++j) for (int in=0;in<2;++in) {
        const int serial=here.serial+next, d=c*2+j;
        const float phase=here.phase-next*kEvery;
        if (in ? next<0 || phase>=kGone : next>0) continue;
        const bool inTrain=in ? phase>=kIn : phase<kOut;
        if (inTrain && !here.there) continue;
        if (!in && phase<0) continue;
        const int k=seats[j], id=firstChanger+(l%2)*64+c*8+j*4+in*2+(serial&1);
        const unsigned key=passenger(l%2,serial,c,k,v.seed+unsigned(stageNo+in)*104729);
        const bool made=dress(id,key);
        const float pace=clamp(walkers[id].pace,1.2f,1.62f);
        const float carX=r.p.x+here.x+a*car(c), doorX=carX+a*(j ? kDoor : -kDoor);
        Mark m;
        m.act=ActWalk; m.leg=Open; m.trainLine=l; m.serial=serial;
        Point spot;                                                  // before the door: where he comes to, or waits
        float gone=0, all=0;                                         // of his way, seconds
        const WayRow way=longWay ? ways[l-3][d][in] : WayRow{0,0};
        Path& path=paths[id];
        float& behind=late[id-firstChanger];
        Point& waited=stood[id-firstChanger];
        if (longWay) {
            if (way.count<2) continue;
            const WayPoint& p=wayPoints[in ? way.first+way.count-1 : way.first];
            spot={p.x,p.y,p.z};
            all=hops(way,pace,plan);
            gone=in ? phase-(kIn-(std::min)(5+31*unit(key+3),kIn+kEvery-1.5f-all)-all) : phase-kOut;
        } else {
            const Walker& w=walkers[id];
            if (made || !path.n) {
                behind=0; waited={0,900,0};
                path={}; path.pace=pace; path.line=l; path.serial=serial;
                const int g=a>0 ? d : 7-d;
                if (in) arrive(path,l,g,0,v.hour<14,key,true); else depart(path,l,g,0,v.hour<14,key,true);
            }
            spot=in ? path.end().p : path.a[0].p;
            all=path.end().at;
            // The square is full of people. Whoever is held up walks on from where he is instead of being put where he should be.
            if (!made && w.tick+1==tick && !inTrain && w.leg!=Belt && w.leg!=Threshold && w.leg!=Carriage && behind<40 && dist2(w.at-w.aim)>.16f) behind+=dt;
            gone=path.zero+phase-behind;
            if (in && !inTrain && w.tick+1==tick) waited=w.at;
            if (in && inTrain && dist2(waited-spot)<9 && std::fabs(waited.y-spot.y)<.3f) spot=waited;
        }
        if (inTrain) {
            // On his seat, from there to the door and out of it; the other way round for who gets in.
            m.p=seat(k); m.act=seated(k); m.chair=true; m.leg=Carriage; m.line=l; m.carry=here.x;
            m.yaw=coachMarks[k].yaw+(a<0 ? pi : 0);
            m.p={carX+a*m.p.x,r.p.y+kCarFloor,r.p.z+a*m.p.z};
            const float u=in ? 28-phase : phase-14;
            if (u>0) {
                const float fromSeat=clamp((u-.95f)/1.75f), out=clamp((u-2.7f)/3.1f), wide=clamp(out*2-1);
                m.p.x+=(doorX-m.p.x)*fromSeat; m.p.z+=(r.p.z-m.p.z)*fromSeat;
                m.p.x+=(spot.x-doorX)*wide; m.p.z+=(spot.z-r.p.z)*out;
                m.p.y-=kCarFloor*clamp((out-.34f)*5);
                m.act=u<.95f ? (in ? ActSitDown : ActStandUp) : ActWalk;
                m.chair=u<.95f;
                if (out>0) { m.leg=Threshold; m.line=-1; }
            }
            add(id,m);
            continue;
        }
        if (gone<0 || (!in && gone>=all)) continue;
        if (in && gone>=all) {
            // His own spot, his eyes on the tunnel or on whatever he has with him.
            m.p=spot; m.leg=Pause; m.yaw=spot.z>r.p.z ? pi : 0.f;
            m.act=phase>kStop-4 ? ActWatch : idle[(key+int((v.clock+unit(key)*9)/7))%8];
        } else if (longWay) {
            const Walk w=along(way,gone,pace,plan,v.clock,v.lara);
            m.p=w.p; m.yaw=w.yaw;
            if (w.belt) { m.leg=Belt; m.act=ActRail; m.tow=w.tow; m.ascending=w.tow.y>0; }
        } else {
            m=sample(path,phase,{});
            m.trainLine=l; m.serial=serial;
        }
        // Only at the door to the street is anybody lost to sight.
        m.fade=clamp(1-1.5f*(in ? gone : all-gone));
        add(id,m);
    }
}

void Folk::Work::marked() {
    const auto& layout=v.travel->layout[v.room];
    constexpr const char* jobs[][6]={
        {"woman","schoolgirl","schoolboy","man","girl","oldwoman"},
        {"oldman","youngwoman","man","youngman","woman","oldwoman"},
        {"porter","woman","hotel.m","officeman","railway.f","youngwoman"},
        {"docker","officeman","officewoman","docker","builder","docker"},
        {"woman","officewoman","man","youngwoman","oldman","youngman"}
    };
    constexpr Act acts[]={ActWait,ActWatch,ActStreetMap,ActPapers,ActNecktie,ActListen,ActTicket,ActLookRound,
                          ActWarmCup,ActFan,ActWatch,ActBrushSleeve};
    constexpr const char* scenes[][3]={{"kl_roll","kl_nap","kl_home"},{"kl_dog","kl_tide","kl_chair"},
        {"kl_wave","kl_case","kl_ship"},{"kl_shift","kl_boot","kl_tie"}};
    const int town=v.room-South;
    const double time=v.clock;
    int slot=900;
    for (int group=0;group<Queues;++group) {
        const auto& q=layout.places[group];
        for (int j=0;j<int(q.size()) && slot<1480;++j,++slot) {
            const auto& mark=q[j];
            const unsigned key=mix(week+slot*19+town*641);
            const bool feature=town<4 && j==0 && (group==Stand || group==Sit || group==Stall);
            const bool school=v.room==South && group==Stand && j<6 && v.weekday && v.hour>=7 && v.hour<18;
            const bool farewell=v.room==Ocean && group==Stand && j<2 && q.size()>=2;
            if (!school && !farewell && !feature && group!=Guard && unit(slot*677+town)>density) continue;
            Mark m;
            m.p={mark.p.x,mark.p.y,mark.p.z}; m.yaw=mark.yaw;
            const char* kind=jobs[town][key%6];
            const int beat=int((time+unit(key)*12)/6);
            m.act=acts[(key+beat)%12];
            if (group==Sit) { m.chair=true; m.act=seated(int((key+beat)%36)); }
            if (group==Lean) m.act=beat%3 ? ActLean : ActWatch;
            if (group==Stall) { kind="porter"; m.act=beat%2 ? ActCounter : ActHandOver; }
            if (group==Sweep) { kind="sweeper"; m.act=beat%3 ? ActSweep : ActWringCloth; }
            if (group==Guard || group==Barrier) { kind="railway.m"; m.act=beat%3 ? ActWatch : ActWhistle; }
            if (group==Busk) { kind="busker"; m.act=beat%4 ? ActBusk : ActLiftCap; }
            if (v.room==Dock && group==Stand && (v.hour>=19 || v.hour<7)) {
                kind="docker"; m.act=beat%2 ? ActBrushSleeve : ActWarmCup;
            }
            if (school && j>0) {
                kind=j%2 ? "schoolboy" : "schoolgirl"; m.act=beat%2 ? ActListen : ActTalk;
            }
            if (v.room==Sea && group==Sit && j%6==0) {
                f.things.push_back({"kd_creel",m.p+Point{.38f*std::cos(m.yaw)+.55f*std::sin(m.yaw),0,
                                    .55f*std::cos(m.yaw)-.38f*std::sin(m.yaw)},m.yaw,-1});
            }
            if (v.room==Ocean && group==Stand && j%9==3)
                f.things.push_back({"kd_belt_case_3",m.p+Point{.47f,0,.12f},m.yaw,-1});
            if (v.room==Ocean && group==Stand && j%4==2) { m.act=ActSuitcase; m.prop="df_case_b"; }
            if (farewell) {
                const Spot& other=q[1-j].p;
                m.yaw=std::atan2(other.x-m.p.x,other.z-m.p.z);
                if (j) {
                    const float seconds=(v.hour-int(v.hour))*3600;
                    kind="youngman";
                    m.act=seconds<100 ? ActListen : seconds<240 ? ActWave : ActSuitcase;
                    if (seconds>=240) m.prop="df_case_b";
                }
            }
            if (feature) {
                const int event=group==Stand ? 0 : group==Sit ? 1 : 2;
                const char* note=scenes[town][event];
                const bool hourly=v.room==Ocean && !event;
                const double stamp=hourly ? (v.hour-int(v.hour))*3600 : time+event*29;
                const float phase=float(std::fmod(stamp,hourly ? 3600. : 87.));
                const bool active=hourly ? phase<240 : phase<17;
                const bool reply=hourly ? phase>100 : phase>8;
                if (active) {
                    m.note=note; f.scene[event]=note;
                    const double previous=hourly ? (previousHour-int(previousHour))*3600 : std::fmod(last+event*29,87.);
                    if (!first && phase<previous) f.cues.push_back({nullptr,note,m.p,time});
                }
                if (v.room==South) {
                    if (!event) { kind="woman"; m.act=active ? ActCountHeads : ActWatch; }
                    if (event==1) { kind="oldman"; m.act=active ? ActCrossword : ActDrowse; }
                    if (event==2) { kind="woman"; m.act=active ? ActWave : ActWatch; }
                } else if (v.room==Sea) {
                    if (!event) {
                        kind="man"; m.act=active ? ActStoop : ActWait;
                        Mark dog=m; dog.act=active && !reply ? ActLookRound : ActStand;
                        dog.p=dog.p+Point{.42f*std::cos(m.yaw)+.67f*std::sin(m.yaw),0,.67f*std::cos(m.yaw)-.42f*std::sin(m.yaw)};
                        dress(1499,key+1,"dog"); add(1499,dog);
                        f.things.push_back({"kd_drips",dog.p,m.yaw,-1});
                        if (!active) m.flags|=PersonDog;
                    }
                    if (event==1) { kind="oldman"; m.act=active ? ActChairTalk : ActKnit; }
                    if (event==2) { kind="youngwoman"; m.act=active ? ActHandOver : ActCountHeads; }
                } else if (v.room==Ocean) {
                    if (!event) { kind="woman"; m.act=active ? (reply ? ActShyWave : ActWave) : ActFlowers; if (!active) m.prop="df_flowers"; }
                    if (event==1) { kind="man"; m.act=active ? ActChairNervous : ActSitRead; }
                    if (event==2) { kind="railway.f"; m.act=active ? ActSortKeys : ActCounter; }
                } else {
                    if (!event) { kind="docker"; m.act=active ? ActLiftCap : ActWarmCup; }
                    if (event==1) { kind="docker"; m.act=active ? ActInspectBoot : ActChairStill; }
                    if (event==2) { kind="officeman"; m.act=active ? ActNecktie : ActPapers; }
                }
            }
            dress(slot,key,kind);
            add(slot,m);
        }
    }
}
