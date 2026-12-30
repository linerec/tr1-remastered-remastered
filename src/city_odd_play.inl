// The only place which knows about ITEM and INFO.
odd::Kind support(const Her& h,const cityphys::Under& u) {
    const auto foot=city::footing().on;
    if(foot==city::Footing::Parked || foot==city::Footing::InTraffic || foot==city::Footing::Home) return odd::Car;
    if(u.kind!=cityphys::PROP || u.index<0 || std::abs(u.y-h.y)>90) return odd::Kinds;
    static int row=-1;
    static odd::Kind last=odd::Kinds;
    if(row==u.index) return last;
    row=u.index;
    city::Moving prop;
    if(!city::thing(unsigned(row),prop)) return last=odd::Kinds;
    size_t bytes=0;
    const char* s=static_cast<const char*>(city::section("PNAM",bytes));
    for(unsigned i=0;s && bytes;++i) {
        size_t len=strnlen(s,bytes);
        if(len==bytes) break;
        if(i==prop.mesh) {
            if(std::strstr(s,"bench")) return last=odd::Bench;
            if(std::strstr(s,"stall")) return last=odd::Stall;
            if(std::strstr(s,"statue") || std::strstr(s,"monument") || std::strstr(s,"plinth")) return last=odd::Statue;
            break;
        }
        s+=len+1;bytes-=len+1;
    }
    return last=odd::Kinds;
}
void oddities(const Her& h,uint8_t* it,uint8_t* info,int state,int gun,int neighbour,bool bump) {
    if(t.now.room>=0) {bool bell;odd::doorstep(bell);return;}
    odd::Sample b;
    b.time=t.now.seconds;b.x=h.x/kM;b.z=h.z/kM;b.speed=std::hypot(h.vx,h.vz)/kM;
    b.state=state;b.gun=episode::defence()?0:gun;b.riding=h.riding;
    b.crouch=state==15 || state==71;b.bump=bump;
    b.down=at<int16_t>(it,tr1::ITEM_FALL_SPEED)*30/kM;
    b.water=at<int16_t>(info,tr1::INFO_WATER_STATUS);
    b.life=at<int16_t>(it,tr1::ITEM_HITPOINTS);
    b.door=odd::doorstep(b.bell);
    b.rain=will::shelter() || city::shelter()>.5f?0:t.now.rain;
    b.above=(h.y-t.world.net->height(h.x,h.z))/kM;
    const int surface=t.world.net->lies(h.x,h.z);
    b.road=surface>=0 && (surface&8);b.pave=surface>=0 && !(surface&24);
    auto grip=city::climb::now();
    b.climbing=city::climb::busy();
    if(grip.kind==city::climb::Pipe) b.facts|=odd::Pipe;
    if(grip.kind==city::climb::Ladder) b.facts|=odd::Ladder;
    if(grip.slipping) b.facts|=odd::Slip;
    b.rope=grip.kind==city::climb::Rope || hook::busy();
    auto floor=cityphys::under(h.x,h.y,h.z);
    b.ground=std::abs(h.y-floor.y)<96 && std::abs(b.down)<1;
    b.roof=grip.roof>=0 || (b.ground && floor.kind==cityphys::BUILDING && b.above>2);
    if(b.roof && b.speed<.35f) {
        auto ahead=cityphys::under(h.x+std::sin(h.yaw)*300,h.y,h.z+std::cos(h.yaw)*300);
        b.edge=h.y-ahead.y>2*kM;
    }
    if(b.ground && !b.riding && b.above>.25f) b.on=support(h,floor);
    if(neighbour>=0) {
        auto& w=minds::body(neighbour);
        float x=w.now.x-h.x,z=w.now.z-h.z,d=(std::max)(1.f,std::hypot(x,z));
        b.near_id=w.id;b.range=d/kM;b.bearing=std::atan2(z,x);
        b.facing=(std::sin(h.yaw)*x+std::cos(h.yaw)*z)/d;
        float dx=std::sin(w.now.yaw),dz=std::cos(w.now.yaw);
        b.behind=(dx*x+dz*z)/d;
        if(w.speed>100) b.along=(dx*h.vx+dz*h.vz)/(std::max)(b.speed*kM,1.f);
    }
    // Qualify a passing incident while its witness is still beside her.
    static uint32_t watching=~0u;
    static double stare=-1,trail=-1,previous=-1,blocked=-1; // JOY q_folk
    static bool climbed=false,flipped=false,air=false;
    static float top=0;
    bool flip=state==45 || state==52 || state==53 || state==54;
    bool landed=air && b.ground && top-h.y>2.5f*kM;
    if(b.ground || !air) top=h.y;
    else top=(std::max)(top,h.y);
    air=!b.ground;
    if(neighbour<0 || watching!=b.near_id || b.time<previous || b.time-previous>.25) stare=trail=blocked=-1;
    previous=b.time;
    if(neighbour>=0 && !bump && !t.now.armed) {
        watching=b.near_id;
        const auto& witness=minds::body(neighbour);
        bool stands=b.speed<.22f && b.range<2.8f && b.facing>.89f && b.behind<-.2f;
        bool behind=b.behind>.72f && b.along>.5f && b.range<5;
        if(!stands) stare=-1;else if(stare<0) stare=b.time;
        if(!behind) trail=-1;else if(trail<0) trail=b.time;
        // A stranger looking in her direction may simply be passing.
        if (b.range>1.28f || b.behind>-.84f || witness.speed>65 || !witness.gives) blocked=-1;
        else if (blocked<0) blocked=b.time;
        hum::Kind k=hum::Noise;
        if(b.riding) {if(b.range<1 || witness.leapt) k=hum::Car;}
        else if(landed && b.range<3) k=hum::Lands;
        else if(flip && !flipped && b.range<3) k=hum::Flip;
        else if(b.climbing && !climbed && b.range<3) k=hum::Climbs;
        else if(blocked>=0 && b.time-blocked>.85) k=hum::Way;
        else if(stare>=0 && b.time-stare>=4) k=hum::Stares;
        else if(trail>=0 && b.time-trail>=20) k=hum::Follows;
        else if(b.range<2.5f && b.life>0 && (b.life<400 || fight::on_her>.1f)) k=hum::Hurts;
        else if(b.range<2.1f && h.wet>.6f && !b.water) k=hum::Wet;
        if(k!=hum::Noise) hum::answer(watching,k);
    } else stare=trail=blocked=-1;
    climbed=b.climbing;flipped=flip;
    auto& v=focus::street();
    v.high=b.roof || b.climbing || b.rope;v.under=b.water==1;v.submerged=b.water==1 || b.water==2;
    auto& stage=focus::town();
    if(auto c=stage.about("up_a_front")) {
        if(!c->slipped && grip.slipping) {c->slipped=true;c->turn(b.time);c->pause=b.time+2;}
        if(v.high) {c->event.p={b.x,b.z};c->event.y=h.y/kM;}
    }
    if(auto c=stage.about("stands_on_it"); c && !c->out && b.ground && b.on==odd::Kinds && b.above<.3f) {
        c->out=true;c->turn(b.time);
    }
    static double stood=-1e9;                               // where she last had firm ground under her
    static focus::Point rim;
    static float rim_y=0;
    if(b.ground && !b.water) {stood=b.time;rim={b.x,b.z};rim_y=h.y/kM;}
    auto list=t.watch.read(b);
    for(int i=0;i<list.n;++i) {
        auto& o=list.item[i];
        if(o.kind==odd::Out) continue;                    // turn of the same incident
        uint32_t number=0;
        if(o.count>1) o.facts|=odd::Repeated;
        if(o.kind==odd::In) {
            t.swim=b.time;
            if(city::climb::near_ladder({h.x,h.y,h.z})) o.facts|=odd::Ladder;
            for(const auto& stairs:t.world.net->decks) {
                if(std::abs(stairs.a[1]-stairs.b[1])<150) continue;
                for(auto end:{stairs.a,stairs.b}) if(std::hypot(h.x-end[0],h.z-end[2])<4*kM &&
                    std::abs(h.y-end[1])<2*kM) o.facts|=odd::Steps;
            }
        }
        // Trifle supplies the owner's identity and tests the pavement for witnesses.
        if(o.deed && o.kind!=odd::Car && o.kind!=odd::Pavement && o.kind!=odd::Bump) {
            does(o.deed,o.kind==odd::In?minds::kLara:o.kind==odd::Stare?minds::as_who(b.near_id):minds::kNobody,h.x,h.z);
            number=minds::latest();
        }
        focus::Event e{o.event,{b.x,b.z},number,~0u,~0u,o.facts,o.look,h.y/kM};
        const double since=b.time-stood;
        if(o.kind==odd::In && since>=0 && since<6 && std::hypot(rim.x-b.x,rim.z-b.z)<16) {e.leapt=true;e.rim=rim;e.rim_y=rim_y;}
        stage.open(e,stage.now);
    }
}
void neighbours() {
    auto& stage=focus::town();
    for(auto& c:stage.groups) if(c.type) {
        if(c.down && !c.tended && (watch::attending(c.event.subject) || watch::fetched(c.event.subject))) {
            c.tended=true;c.turn(t.now.seconds);
        }
        if(c.waiting && !c.offered && !t.now.armed && !t.now.busy && c.lead>=0) {
            c.offered=ground::invite(c.m[c.lead].human.id,c.type->name,c.purpose(),c.event.deed,
                [](uint32_t id,const char* key,const char* answer){
                    const bool face=!std::strcmp(key,"famous_face"),yes=!std::strcmp(answer,"signed");
                    if(face)signed_answer(id,key,answer);
                    focus::town().settle(id,key,face && yes?"fine":answer);
                });
        }
    }
}
