// Included under the rooms lock. Reflected room axes are their own inverse.
using SignalPoint=beasts::V;
SignalPoint vector62(SignalPoint d,int room) {
    const auto* a=g.room[room].house->along;
    return {a[0]*d.x+a[1]*d.z,d.y,a[1]*d.x-a[0]*d.z};
}
charge::Contact trace62(SignalPoint a,SignalPoint b,int room) {
    const auto& h=*g.room[room].house;
    const auto x=outside(h,{a.x,a.y,a.z}),y=outside(h,{b.x,b.y,b.z});
    const float from[]={x.x,x.y,x.z}, to[]={y.x,y.y,y.z};
    const auto hit=cityphys::ray(from,to,cityphys::SEE_FIXED);
    return {hit.t,vector62(beasts::read(hit.normal),room)};
}
void clearSignals62(int room=-1) {
    charge::arm=0;
    charge::holster=false;
    game62.readyIn=game62.putBack=0;
    auto& rack=charge::rack();
    if (room<0) rack={};
    rack.here=room;
    rack.waiting=0;
    charge::publish({});
}
void signals62() {
    charge::Lights lights;
    for (auto& t:charge::rack().tins) {
        if (t.age<0) continue;
        const int before=t.strikes;
        // Keep the fuse and burn clock across a doorway. No effects reach another room.
        const bool flash=t.step([&](SignalPoint a,SignalPoint b) { return trace62(a,b,t.room); });
        if (t.room!=g.here) continue;
        const auto p=t.p;
        if (flash) {
            cue62("sg_bang",{p.x,p.y,p.z},1.f);
            cue62("sg_echo",{p.x,p.y,p.z},.47f);
#ifdef STAGE_BEASTS
            const float at_[]={p.x,p.y,p.z};
            if (!quiet_underground()) beasts::signal(at_);
#endif
        } else if (t.strikes!=before && t.strikes<=2) cue62("sg_tin",{p.x,p.y,p.z},.38f/t.strikes);
        if (!t.red()) continue;
        auto& row=lights.at[lights.count++];
        const auto city=outside(*g.room[g.here].house,{p.x,p.y,p.z});
        row[0]=city.x; row[1]=city.y; row[2]=city.z; row[3]=(t.age-charge::fuse)*kTick;
    }
    auto& rack=charge::rack();
    if (!quiet_underground()) for (int i=0;i<rack.waiting;++i) {
        const auto& q=rack.pending[i];
        cue62(q.name,{q.p.x,q.p.y,q.p.z},.74f);
    }
    rack.waiting=0;
    charge::publish(lights);
}

// Use the last drawn palm relative to the current feet. This follows a
// moving shoulder as well as the borrowed throw, without changing her stride.
SignalPoint palm62(uint8_t* item) {
    const auto* pos=&at<int32_t>(item,tr1::ITEM_POS_X);
    const auto feet=inside(*g.room[g.here].house,pos[0]-kX0,kY0-pos[1],pos[2]-kZ0);
    SignalPoint p{feet.x,feet.y,feet.z};
    posture::Joint pose[posture::Pieces];
    if (posture::read(item,pose)) {
        const auto q=pose[10].p+pose[10].r.y*28;
        return p+vector62({q.x,-q.y,q.z},g.here)*(1.f/M);
    }
    return p+beasts::up(1.2f)+beasts::front(g.yaw)*.39f;
}
void throw62(uint8_t* item,st::Run& r) {
    auto& m=game62;
    if (m.lesson && !r.safeRoom()) --m.lesson;
    const bool down=keys::down(keys::Signal) || m.testKey>0;
    if (m.testKey>0) --m.testKey;
    const bool press=down && !m.pressed;
    m.pressed=down;
    const int gun=at<int16_t>(tr1::lara_info(),tr1::INFO_GUN_STATUS);
    int tick=charge::arm;
    if (press && !tick && !m.readyIn && r.p.charges) {
        if (r.safeRoom()) {
            if (!gun && m.reach<0 && !hook::busy() && !posture::holds(at<int16_t>(item,tr1::ITEM_STATE)))
                m.putBack=charge::ready*2;
            tell(ko()?L"\uc5ec\uae34 \uc0ac\ub78c\uc774 \uc788\uc5b4.":L"There are people here.",2);
            return;
        }
        m.readyIn=60;
        m.aimed=false;
    }
    if (m.putBack) {
        // She checks her hand and slips it away before the release frame.
        if (gun || m.reach>=0 || hook::busy()) m.putBack=0;
        else --m.putBack;
        charge::arm=(std::min)(m.putBack,2*charge::ready-m.putBack);
        m.palm=palm62(item);
        return;
    }
    if (!tick && !m.readyIn) return;
    if (m.reach>=0 || gun==1 || hook::busy() || posture::holds(at<int16_t>(item,tr1::ITEM_STATE)) ||
        menu_is_open() || map_is_open() || capture_mode() || quest_staged() || r.safeRoom()) {
        m.readyIn=0;
        charge::arm=0;
        charge::holster=false;
        return;
    }
    if (tick<charge::release) {
        double origin[3],dir[3];
        if (aim_crosshair_wanted() && aim_ray(origin,dir)) {
            const auto q=inside(*g.room[g.here].house,float(origin[0])-kX0,kY0-float(origin[1]),float(origin[2])-kZ0);
            const SignalPoint eye{q.x,q.y,q.z};
            const auto ray=vector62({float(dir[0]),-float(dir[1]),float(dir[2])},g.here)*14.f;
            m.aim=eye+ray*trace62(eye,eye+ray,g.here).t;
            m.aimed=true;
        }
    }
    if (m.readyIn) {
        --m.readyIn;
        charge::holster=gun==4 && m.readyIn;
        if (gun) return;
        m.readyIn=0;
    }
    if (gun) { charge::arm=0; return; }
    if (!down || tick!=charge::ready) ++tick;
    m.palm=palm62(item);
    if (tick==charge::release) {
        auto* tin=charge::rack().freeTin();
        if (tin && r.spendSignal()) {
            const SignalPoint feet{g.lara.x,g.lara.y,g.lara.z};
            const auto chest=feet+beasts::up(1.24f);
            const auto reach=m.palm-chest;
            const auto hit=trace62(chest,m.palm,g.here);
            const auto from=hit.t<1?chest+reach*hit.t+hit.normal*.025f:m.palm;
            const auto target=m.aimed?m.aim:feet+beasts::front(g.yaw)*7;
            tin->room=g.here;
            tin->cast(from,target);
            m.lesson=0;
        }
    }
    charge::arm=tick>=charge::finish?0:tick;
}

void signalCount62(int width,int height,std::vector<machgl::Sprite>& list) {
    int n;
    bool lampOn;
    {
        const std::lock_guard<std::mutex> hold(gate);
        const auto& r=st::current();
        if (!r.running() || r.dark || !r.p.charges || shared.away || shared.reads) return;
        n=r.p.charges;
        lampOn=r.has(st::Lamp);
    }
    static int id=-1,was=0,oil=-1;
    if (was!=n || id<0) {
        paint::Canvas c(106,52);
        c.box(3,4,98,44,0xae101916,19);
        c.disc(29,26,17,17,0xffbb402c);
        c.ring(29,26,14,0xfff2d497,2);
        c.line(19,26,39,26,0xfff2d497,3);
        c.text(std::to_wstring(n),L"Georgia",30,0xfff6e4c1,48,6,42,paint::Canvas::CENTRE,true);
        if (id<0) id=machgl::picture(106,52,c.rgba().data(),true);
        else machgl::repaint(id,c.rgba().data());
        was=n;
    }
    const float s=height/1350.f,x=width-s*138,y=height-s*105;
    if (id>=0) list.push_back({id,x,y,106*s,52*s,.95f});
    if (lampOn) {
        if (oil<0) {
            paint::Canvas c(32,4,0xffe5ae58);
            oil=machgl::picture(32,4,c.rgba().data(),true);
        }
        if (oil>=0) list.push_back({oil,x+14*s,y+51*s,s*78*lamp::link().oil.load()/3600.f,s*3,.85f});
    }
}

template<class Put> void dressSignals62(Put put) {
    if (charge::arm>0 && charge::arm<charge::release) {
        const auto p=game62.palm;
        put(game62.handTin,{p.x,p.y,p.z,g.yaw},.6f);
    }
    for (const auto& t:charge::rack().tins) {
        if (t.age<0 || t.room!=g.here) continue;
        const auto p=t.p;
        put(game62.tin,{p.x,p.y,p.z,t.age*.45f},t.still?0:t.age*.32f);
        if (!t.red()) continue;
        const float time=(t.age-charge::fuse)*kTick;
        for (int j=0;j<6;++j) {
            const float a=time*(2.4f+j*.23f)+j*.38197f;
            const float u=a-floorf(a),yaw=j*2.4f+floorf(a)*3.55f;
            const float reach=(time<.32f?.62f:.16f)*u;
            const float y=.04f+u*(1-u)*(time<.32f?2.2f:.84f);
            put(game62.spark,{p.x+reach*sinf(yaw),p.y+y,p.z+reach*cosf(yaw),yaw},u*3.14f);
        }
    }
}
