// Control thread only. Included from city_mind_play.cpp, where the citizen book and the local street coordinates live.
namespace episode {
using namespace outbreak;
struct Corner { float x, y, z, face; };
constexpr const char* sites[] = {"victory_video", "casualty", "radio_971", "police_desk"};
struct Run : Bag {
    Game g;
    Corner stop[4] = {};
    int scan=0, hold=0, sound=0, news=0;
    Swing blow;
    RunSheet score;
    int noticeUntil=0, recovery=0, echo=0, nextStreet=0;
    bool power=false, nearRadio=false;
    std::wstring notice;
    std::vector<int> guests;
    int newsAt = 0, clue = 0, exact = 0, afterGrip = 0, extra = -1, nextAlarm = 0;
    int cop[2] = {-1,-1};
    std::vector<int> used;
    bool ready = false, b = false, v = false, z = false, button = false, paid = false, announce = false;
    bool simZ = false, simV = false, simB = false, simTap = false;
    std::wstring bulletin;
    int bark=0, pin=0;
} e;
int beat = 1;
std::vector<reaction::Wound> wounds;
const reaction::Wound& injury(uint32_t id) {
    static const reaction::Wound none;
    return id<wounds.size()?wounds[id]:none;
}
float mobility(uint32_t id) { return injury(id).pace(beat); }
void stow() { grip::tool().store(0,std::memory_order_relaxed); }
bool ko() { return quest_in_korean(); }
bool sites_ready() {
    if (e.ready) return true;
    for (int i = 0; i < 4; ++i) {
        float p[3] = {}, a = 0;
        if (!city::rooms_mark(sites[i], "episode_kerb", p, a)) return false;
        e.stop[i] = {p[0] - city::kX*1024, 2560 - p[1], p[2] - city::kZ*1024, a};
    }
    return e.ready = true;
}
float range(const Corner& p) { return std::hypot(t.now.x-p.x, t.now.z-p.z) / kM; }
void unhook() {
    if (t.folk) {
        t.folk->diverted = nullptr;
        for(int id:e.guests)t.folk->release(uint32_t(id));
        if (e.extra >= 0) t.folk->release(uint32_t(e.extra));
        for (int id : e.cop) if (id >= 0) t.folk->release(uint32_t(id));
    }
    e.cop[0]=e.cop[1]=-1;
    e.used.clear();
    hud::say(hud::Emergency, {});
}
void reset() {
    city::crowd_release();
    if (e.g.active()) unhook();
    stow();
    if (t.folk && t.on) t.folk->injury=nullptr;
    wounds.clear(); beat=1;
    e = Run{};
}
void sound(const char* clip, float x, float y, float z, float gain = .65f, float pitch = 1.f) {
    const float p[3] = {x, y + 520, z};
    const bool ok = citysound::play(clip, p, gain, pitch);
    if (cfg_testing()) log("rewind: %s sound=%d", clip, int(ok));
}
void say(const wchar_t* en, const wchar_t* kr, int duration = 110) {
    e.bulletin = ko() ? kr : en; e.newsAt = e.g.ticks + duration;
    sound("radio_police",t.now.x,t.now.y,t.now.z,.32f);
}
bool inside(float x,float z,float y,float tx,float tz,float ty) {
    if (std::fabs(y-ty) > 580) return false;
    float origin[3] = {x,y+470,z}, end[3] = {tx,ty+470,tz};
    return !wall(origin,end);
}
bool seen(const walkers::Walker& w) { return inside(t.now.x,t.now.z,t.now.y,w.now.x,w.now.z,w.now.y); }
bool local(const walkers::Walker& w) {
    if (!e.g.active() || !e.g.valid(int(w.id))) return false;
    const Case& c = e.g.people[w.id];
    return (c.state == Turned || c.state == Down || (c.officer && (c.prey>=0 || int(w.id)==e.cop[0] || int(w.id)==e.cop[1]))) && !w.hid &&
           std::hypot(w.now.x-t.now.x,w.now.z-t.now.z) < 45*kM;
}
int nearest(bool patient, float reach, bool onlyAhead, bool cure = false, bool strike = false) {
    float score = reach + 1.f;
    int best = -1;
    for (int i=0;i<t.folk->size();++i) {
        const auto& w = (*t.folk)[i];
        if (w.doing == walkers::Away || w.hid || w.struck) continue;
        const float dx = (w.now.x-t.now.x)/kM, dz = (w.now.z-t.now.z)/kM, dist = std::hypot(dx,dz);
        if (dist > reach || dist < .05f) continue;
        if (patient) {
            if (t.world.book->age(w.id) < 18 || watch::busy_with(w.id)) continue;
        } else if (!e.g.hostile(int(w.id)) && !(cure && e.g.valid(int(w.id)) && e.g.people[w.id].state == Bitten)) continue;
        const float facing = (dx*std::sin(t.now.yaw)+dz*std::cos(t.now.yaw))/dist;
        if (onlyAhead && facing < (patient ? .88f : .18f)) continue;
        if (strike) {
            // Half the exposed torso plus the swept width of the tool. No side hits.
            const float cross=(dx*std::cos(t.now.yaw)-dz*std::sin(t.now.yaw))/kM;
            if (facing<.65f || std::fabs(cross-.06f)>(e.type==Lid?.51f:.36f)) continue;
        }
        const float cost = dist + (onlyAhead ? (1-facing)*reach : 0);
        if (cost < score && seen(w)) { score = cost; best = i; }
    }
    return best;
}
void arrive(int site) {
    const Corner& p = e.stop[site];
    put_her(int(p.x)+city::kX*1024,int(2560-p.y)-8,int(p.z)+city::kZ*1024,253,p.face);
}
bool deploy(int id, float x, float z, float face) {
    const int l = t.world.net->lies(x,z);
    if (l < 0 || (l&16) || !city::open_spot(x+city::kX*1024,2560-t.world.net->height(x,z),z+city::kZ*1024)) return false;
    return t.folk->set_down(uint32_t(id),x,z,face) >= 0;
}
bool start(bool specified) {
    if (t.now.riding || t.now.room >= 0 || e.g.stage != Quiet || !sites_ready() || !t.world.book->ready()) return false;
    const int s = nearest(true,specified?10.f:20.f,specified);
    if (s < 0 && specified) { e.clue = 65; return false; }
    auto& g = e.g;
    const auto& book = *t.world.book;
    int id = s < 0 ? -1 : int((*t.folk)[s].id);
    g.people.resize(size_t(book.citizens()));
    for (int i=0;i<book.citizens();++i) {
        Case& c = g.people[i];
        if (book.age(i) < 18) continue;
        c.adult = true;
        c.officer = std::strncmp(book.look(i,true),"police",6) == 0;
        g.streets.push_back(i);
    }
    if (id < 0) {
        for (int i : g.streets) if (!g.people[i].officer && t.folk->slot_of(i)<0) {
            for (int j=0;j<16;++j) {
                const float a = float(j)*.392699f;
                if (deploy(i,t.now.x+std::sin(a)*4*kM,t.now.z+std::cos(a)*4*kM,a+3.14159f)) { id=i; break; }
            }
            break;
        }
    }
    if (!g.start(id)) { reset(); e.clue=65; return false; }
    if (s < 0) e.extra = id;
    e.score.start(!specified);
    if(!specified)e.take(Bat);
    e.nextStreet=900;
    std::stable_sort(g.streets.begin(),g.streets.end(),[&](int a,int b){return book.home(a)<book.home(b);});
    g.cursor = int(std::find(g.streets.begin(),g.streets.end(),id)-g.streets.begin());
    t.folk->diverted = &local;
    // Two copies were already loaned out. The owner's single-target sandbox does not do this.
    if (!specified) {
        int copies=2;
        for (int other:g.streets) if (other!=id && !g.people[other].officer &&
            t.folk->slot_of(other)<0 && g.bite(other) && --copies==0) break;
    }
    sound("tape_pull",t.now.x,t.now.y,t.now.z);
    if (specified) say(L"97.1   /   First attack reported in Kingsmere.",L"97.1   /   \ud0b9\uc2a4\ubbf8\uc5b4\uc5d0\uc11c \uccab \uc2b5\uaca9 \uc2e0\uace0\uac00 \ub4e4\uc5b4\uc654\uc2b5\ub2c8\ub2e4.");
    else say(L"Two other copies went out on Tuesday. Both customers have called in sick.",
        L"\ud654\uc694\uc77c\uc5d0 \uac19\uc740 \ud14c\uc774\ud504\uac00 \ub450 \uac1c \ub354 \ub098\uac14\uc2b5\ub2c8\ub2e4. \ub450 \uc190\ub2d8 \ubaa8\ub450 \uc553\uc544\ub204\uc6e0\ub300\uc694.",160);
    log("rewind: started id=%d adults=%d",id,int(g.streets.size()));
    return true;
}
void police() {
    auto& g=e.g;
    const float a = t.now.yaw;
    for (int i : g.streets) if (g.people[i].officer && g.people[i].state==Well && t.folk->slot_of(i)<0 && !watch::busy_with(i)) {
        int k = e.cop[0] < 0 ? 0 : 1;
        if (e.cop[k] >= 0) break;
        for (int j=0;j<12;++j) {
            const float b = a + 1.7f + float(j)*.24f, d = (10.f + 3.f*k)*kM;
            if (deploy(i,t.now.x+std::sin(b)*d,t.now.z+std::cos(b)*d,b+3.14159f)) {
                e.cop[k] = i; break;
            }
        }
        if (e.cop[k]<0) break;
    }
    say(L"Police: Keep clear of bites. Emergency equipment at the station. Casualty has serum.",
        L"\uacbd\ucc30 \uc18d\ubcf4   /   \ubb3c\ub9ac\uc9c0 \ub9c8\uc138\uc694. \uacbd\ucc30\uc11c\uc5d0\uc11c \uc7a5\ube44\ub97c, \uc2dc\ub9bd \ubcd1\uc6d0\uc5d0\uc11c \ud608\uccad\uc744 \ubc1b\uc73c\uc138\uc694.",150);
    log("rewind: patrol %d %d",e.cop[0],e.cop[1]);
}
void harm(int hp) {
    auto* it = tr1::lara_item();
    if (!it) return;
    auto& life = at<int16_t>(it,tr1::ITEM_HITPOINTS);
    if (life>0) life = int16_t((std::max)(0,int(life)-hp));
}
void clock_step() {
    city::crowd_release();
    auto& g=e.g;
    if (quest_staged() || menu_is_open() || map_is_open() || stage() || !tr1::lara_item()) { stow(); return; }
    ++beat;
    if (!g.active()) return;
    if (at<int16_t>(tr1::lara_item(),tr1::ITEM_HITPOINTS)<=0) { reset(); return; }
    const int grip = g.grip;
    if(g.stage==Broadcast && e.score.campaign && (!e.nearRadio || t.now.busy || g.grip>=0))++g.pulse;
    if(g.stage==Broadcast){
        e.score.finalDown=g.down;
        e.score.finalSaved=g.saved;
    }
    g.advance();
    if (g.stage == Clear) { stow(); unhook(); e.clue=255;
        if(cfg_testing())log("orders: clear doors=%d saved=%d score=%d best=%d",e.score.cleared,e.score.finalSaved,e.score.points,e.score.best);
        return; }
    if (grip>=0) e.afterGrip=g.ticks+15;
    if (grip>=0 && g.grip<0 && g.stage==Alert) {
        harm(40); camera_kick(.55);
        say(L"Bitten. Get to Casualty.",L"\ubb3c\ub838\ub2e4. \uc2dc\ub9bd \ubcd1\uc6d0\uc73c\ub85c \uac00\uc57c \ud574.");
    }
    if (!g.alive) { harm(32767); reset(); return; }
    g.district([](int who){return t.folk->slot_of(who)>=0;});
    if (g.deadline && g.ticks%150==0 && g.deadline-g.ticks<=9000)
        sound("catch_step",t.now.x,t.now.y,t.now.z,.45f);
}
bool defence() { return e.g.active() && e.exact > e.g.ticks; }
void effect(const char* name,const char* fallback,const walkers::Walker& w,float vol,float rate=1) {
    const auto& q=w.now;
    const float p[3]={q.x,q.y+1.38f*kM,q.z};
    const bool ok=citysound::play(name,p,vol,rate);
    if (!ok && fallback) sound(fallback,q.x,q.y,q.z,vol*.72f,rate);
    if (cfg_testing()) log("rewind: fx %s bank=%d id=%u",name,int(ok),w.id);
}
void impact(int slot,reaction::Zone part,float dx,float dz,float x,float z) {
    const auto w=(*t.folk)[slot];
    const int id=int(w.id);
    if (t.world.book->age(id)<18 || part==reaction::Miss) return;
    const bool zombie=e.g.hostile(id);
    if(wounds.empty()) wounds.resize(t.world.book->citizens());
    if(w.id>=wounds.size()) return;
    t.folk->injury=&mobility;
    auto& a=wounds[w.id];
    const float sn=std::sin(w.now.yaw),cs=std::cos(w.now.yaw);
    const bool critical=part==reaction::Head, second=beat<a.coreEnd;
    a.hit(part,beat,dx*cs-dz*sn,-dx*sn-dz*cs,zombie);
    if(const auto* traits=t.world.book->temper(w.id)) {
        // Courage and worry from the citizen's existing history, not a random roll per shot.
        a.resolve=reaction::unit(.5f+(float(traits[1])-float(traits[9]))*.005f);
    }
    if (zombie) {
        const bool down=e.g.strike(id,reaction::leg(part)||reaction::arm(part)?1:2,critical,
                                   std::fabs(a.sidePush)>.64f||reaction::leg(part));
        if(down && !critical && !reaction::leg(part) && std::fabs(a.sidePush)<=.64f) e.g.people[id].fall=a.back<0?1:0;
        e.exact=e.g.ticks+20;
        effect(t.world.book->woman(w.id)?(down?"rw_fdown":"rw_fpain"):(down?"rw_down":"rw_pain"),"hit_cloth",w,.61f,.89f+.035f*(id%6));
    } else {
        e.exact=0;
        t.folk->alarm(w.now.x,w.now.z,10*kM);
        if(critical || (second && (part==reaction::Chest || part==reaction::Belly))) {
            if(falls(slot,1,x,z)) a={};
        }
    }
    sound(critical?"hit_post":"hit_cloth",w.now.x,w.now.y,w.now.z,.46f);
    if(cfg_testing()) log("rewind: impact id=%d zone=%d hostile=%d arm=%d leg=%d",id,int(part),int(zombie),a.arms(beat),a.legs(beat));
}
// The first one a ray meets nearer than best metres, or -1.
int ahead(float x,float y,float z,float dx,float dy,float dz,float& best,reaction::Zone& part) {
    int slot=-1;
    part=reaction::Miss;
    for (int i=0;i<t.folk->size();++i) {
        const auto& w=(*t.folk)[i];
        if(w.hid || w.doing==walkers::Away || w.doing==walkers::Lie ||
           (e.g.valid(int(w.id)) && e.g.people[w.id].state==Down)) continue;
        const reaction::V p={(x-w.now.x)/kM,(y-w.now.y)/kM,(z-w.now.z)/kM};
        if(reaction::dot(p,p)>(best+2)*(best+2)) continue;
        reaction::Shape shape;
        shape.height=city::people_height(city::life_look(w));
        if(w.speed>20) shape.stride=.27f*std::sin(6.28318f*w.phase);
        if (e.g.hostile(int(w.id))) {
            const auto& c=e.g.people[w.id];
            shape.lean=.12f+.035f*c.speed;
            shape.bend=.035f+.015f*c.speed;
            shape.stride=.073f*c.speed*std::sin(c.gait+float(w.id%7));
            if(injury(w.id).legs(beat)) shape.bend+=.074f;
            for(int k=0;k<2;++k) shape.reach[k]=injury(w.id).arms(beat)==2*k-1?0.f:
                c.committed(e.g.ticks)?.9f:.31f;
        }
        const auto hit=reaction::trace(p,{dx,dy,dz},w.now.yaw,shape);
        if(hit.zone!=reaction::Miss && hit.distance<best && seen(w)) {
            const float from[3]={x,y,z}, to[3]={x+dx*hit.distance*kM,y+dy*hit.distance*kM,z+dz*hit.distance*kM};
            if (wall(from,to)) continue;
            best=hit.distance; slot=i; part=hit.zone;
        }
    }
    return slot;
}
void fire(const Her& h,float x,float y,float z,float dx,float dy,float dz) {
    const float len=std::sqrt(dx*dx+dy*dy+dz*dz);
    if(!(len>.0001f)) return;
    dx/=len; dy/=len; dz/=len;
    float best=33;
    reaction::Zone part;
    const int slot=ahead(x,y,z,dx,dy,dz,best,part);
    if(slot>=0) impact(slot,part,dx,dz,h.x,h.z);
}
void shoot(const Her& h) {
    if (t.now.room >= 0) return;
    double o[3]={},v[3]={};
    const bool aimed = aim_ray(o,v);
    float x = h.x, y=h.y+1.3f*kM, z=h.z, dx=std::sin(h.yaw), dy=0, dz=std::cos(h.yaw);
    if (aimed) { x=float(o[0])-city::kX*1024; y=2560-float(o[1]); z=float(o[2])-city::kZ*1024; dx=float(v[0]); dy=-float(v[1]); dz=float(v[2]); }
    fire(h,x,y,z,dx,dy,dz);
}
bool dress(const walkers::Walker& w, city::PersonState& s) {
    const auto& a=injury(w.id);
    const bool infected=e.g.active() && e.g.hostile(int(w.id));
    if(a.active(beat) && w.doing!=walkers::Lie && !(e.g.valid(int(w.id)) && e.g.people[w.id].state==Down)) {
        const float f=a.force(beat);
        s.injury[0]=a.arms(beat)*reaction::ease((a.armEnd-beat)/32.f)*reaction::ease((beat-a.armAt+1)/6.f);
        s.injury[1]=a.legs(beat)*reaction::ease((a.legEnd-beat)/46.f);
        s.injury[2]=(a.part==reaction::Belly?.45f:a.part==reaction::Head?-.51f:
                    reaction::leg(a.part)?.23f:-a.back*.31f)*f;
        s.injury[2]+=.14f*a.folded(beat)*(1.f-f);
        s.injury[3]=f*(a.sidePush*.31f+.23f*reaction::side(a.part));
        if(!infected) {
            s.mien=city::MienPain; s.felt=uint8_t(135+115*f);
            s.manner=a.legs(beat)?city::MannerLimping:city::MannerTired;
            s.act=a.recent(beat) && beat-a.at<18-int(a.resolve*9)?city::ActStaggered:
                w.speed>850?city::ActRun:w.speed>50?city::ActWalk:
                a.resolve<.38f?city::ActCower:city::ActWinded;
            return true;
        }
    }
    if (!e.g.active() || !e.g.valid(int(w.id))) return false;
    const Case& c=e.g.people[w.id];
    const int now=e.g.ticks;
    using namespace city;
    if(c.pauseTo>now){
        s.act=ActStaggered; s.mien=MienPain; s.felt=245;
    } else if (c.state==Down) {
        s.act=uint8_t(c.fall==2?ActHitSide:c.fall==3?ActHitWall:ActHitBack+c.fall);
        s.mien=MienPain; s.felt=240;
    } else if (c.state==Turned) {
        s.mien=MienHatred; s.felt=255; s.bears=255;
        s.manner=a.legs(beat)?MannerLimping:MannerTired;
        s.act=w.speed>850?ActRun:w.speed>40?ActWalk:ActWinded;
        s.motion[0]=.62f+.38f*reaction::unit(c.speed/4.f);
        s.motion[1]=c.gait+.13f*std::sin(now*.099f+float(w.id)) + float(w.id%7);
        const int to=c.until-now;
        const float load=reaction::ease((now-c.began)/5.f), fire=reaction::ease(1.f-to/5.f);
        if(e.g.grip==int(w.id)) s.motion[2]=.84f+.09f*std::sin(.47f*now);
        else if(c.committed(now)) s.motion[2]=(1.5f*fire-.50f*load)*reaction::ease(1.f+to/12.f);
        s.motion[3]=c.move==Grab?0.f:float(c.hand);
    } else if (c.state==Bitten) {
        s.mien=MienPain; s.felt=uint8_t(245-(c.due-now)*130/incubation);
        s.manner=c.due-now<incubation/2?MannerLimping:MannerTired;
        s.act=w.speed>80 ? ActWalk : ((now+int(w.id))%190 < 55 ? ActCough : ActWinded);
    } else if (c.officer && c.prey>=0 && local(w)) {
        s.mien=MienTight; s.felt=225;
        s.act=c.until>now?ActHalt:w.speed>60?ActRun:ActWatch;
    } else return false;
    return true;
}
void travel(walkers::Walker& w, float yaw, float speed) {
    const float d=speed*kM/30, a=std::atan2(std::sin(yaw-w.now.yaw),std::cos(yaw-w.now.yaw));
    w.now.yaw+=(std::max)(-.23f,(std::min)(.23f,a));
    w.speed=0;
    if (speed==0 || (speed>0 && std::fabs(a)>1.45f)) return;
    const float x=w.now.x+std::sin(w.now.yaw)*d,z=w.now.z+std::cos(w.now.yaw)*d;
    if (t.world.net->lies(x,z)&16) return;
    cityphys::Walk step;
    step.from[0]=w.now.x; step.from[1]=w.now.y; step.from[2]=w.now.z;
    step.to[0]=x; step.to[1]=t.world.net->height(x,z); step.to[2]=z;
    step.who=-1;
    if (std::fabs(step.to[1]-w.now.y)>120.f) return;
    const auto pos=cityphys::slide(step);
    if (pos.stuck || std::hypot(pos.pos[0]-x,pos.pos[2]-z)>65) return;
    w.now.x=pos.pos[0]; w.now.z=pos.pos[2]; w.now.y=t.world.net->height(w.now.x,w.now.z);
    w.speed=std::fabs(speed)*kM;
}
// Push in the direction of the strike. Resolve every short step against the
// same walls, street furniture and height changes as a normal pedestrian.
void shove(walkers::Walker& w,Case& c,int now) {
    w.speed=0;
    if(now<c.pauseTo || now>=c.thrustTo)return;
    const float dx=c.pushX, dz=c.pushZ;
    const float keep=w.now.yaw;
    w.now.yaw=std::atan2(dx,dz);
    travel(w,w.now.yaw,std::hypot(dx,dz));
    w.now.yaw=keep;
    if(!w.speed) {
        c.thrustTo=now;
        if(c.state==Down)c.fall=3;
        if(std::hypot(dx,dz)>2.f)sound("hit_post",w.now.x,w.now.y,w.now.z,.45f);
    }
    c.pushX*=.86f; c.pushZ*=.86f;
}
void streets(const Her& h) {
    auto& g=e.g;
    const int now=g.ticks;
    auto& folk=*t.folk;
    static std::vector<int> near_;
    near_.clear();
    for (int i=0;i<folk.size();++i) {
        const auto& w=folk[i];
        if (w.doing!=walkers::Away && !w.hid && g.valid(int(w.id)) &&
            std::hypot(w.now.x-h.x,w.now.z-h.z)<45*kM) near_.push_back(i);
    }
    if(g.grip>=0){
        const int carrier=folk.slot_of(g.grip);
        if(carrier<0 || h.riding || t.now.room>=0 || folk[carrier].hid ||
            folk[carrier].doing==walkers::Away || !seen(folk[carrier]) ||
            std::hypot(folk[carrier].now.x-h.x,folk[carrier].now.z-h.z)>1.95f*kM)g.release();
    }
    bool danger=false;
    int alarm=-1;
    for (int i : near_) {
        auto w=folk[i];
        const int id=int(w.id);
        Case& c=g.people[id];
        if (!local(w) && !(c.officer && c.state==Well && c.next<=now)) continue;
        if(e.pin && g.patient==id && c.state==Turned && cfg_testing()){
            w.speed=0; w.doing=walkers::Stand; folk.divert(i,w); continue;
        }
        const auto& injury_=injury(w.id);
        const int limp=injury_.legs(beat), weak=injury_.arms(beat);
        const bool cop=c.officer && c.state!=Turned;
        w.extra &= uint8_t(~(walkers::Umbrella|walkers::Bag)); w.smiles=w.glances=false;
        w.turned=0; w.sway[0]=w.sway[1]=0; w.speed=0; w.react=0xff;
        if(c.state==Down || (c.move==Reel && c.thrustTo>now)) {
            shove(w,c,now);
            w.doing=c.state==Down?walkers::Lie:walkers::Stand;
            folk.divert(i,w); continue;
        }
        const bool player=!cop && (g.stage!=Broadcast || e.score.campaign) && !h.riding && t.now.room<0 && !t.now.talking && g.safe<=now;
        const float toHer=std::hypot(h.x-w.now.x,h.z-w.now.z)/kM;
        bool grapple=g.grip==id;
        if (!cop && toHer<7.f) danger=true;
        if (grapple) c.prey=-1;
        else if (c.next<=now && !c.committed(now)) {
            c.next=now+7+id%5; c.prey=-2;
            float least=cop?(e.score.campaign?9.f:18.f):21.f;
            if (player && toHer<least && seen(w)) { c.prey=-1; least=c.drawnTo>now?0.f:toHer; }
            for (int j : near_) if (j!=i) {
                const auto& u=folk[j];
                if (g.people[u.id].state!=(cop?Turned:Well)) continue;
                const float d=std::hypot(u.now.x-w.now.x,u.now.z-w.now.z)/kM;
                if (d>=least || !inside(w.now.x,w.now.z,w.now.y,u.now.x,u.now.z,u.now.y)) continue;
                least=d; c.prey=int(u.id);
            }
        }
        const int slot=c.prey<0?-1:folk.slot_of(uint32_t(c.prey));
        const bool lara=c.prey==-1 && player;
        const bool found=lara || (slot>=0 && folk[slot].doing!=walkers::Away &&
            g.people[folk[slot].id].state==(cop?Turned:Well));
        const auto target=slot>=0?folk[slot].now:walkers::Pose{h.x,h.y,h.z,h.yaw};
        const float dx=target.x-w.now.x,dz=target.z-w.now.z,dist=found?std::hypot(dx,dz)/kM:1000.f;
        const float yaw=std::atan2(dx,dz);
        const float sway=std::sin(.116f*now+float(id));
        if (!cop && toHer<16 && now>=e.sound && now>=c.voice && !c.committed(now) && !grapple) {
            e.sound=now+40; c.voice=now+122+id%62;
            effect(t.world.book->woman(w.id)?"rw_fhunt":"rw_hunt","creak",w,dist<6?.42f:.31f,.88f+.043f*(id%6));
        }
        if (grapple && (!player || dist>1.95f || !seen(w))) {
            g.release(); c.rest=now+45; c.until=now; grapple=false;
        }
        const auto before=w.now;
        if (cop) {
            if(!found && id!=e.cop[0] && id!=e.cop[1]) {
                // A local constable resumes their beat when the threat has left.
                c.prey=-2; continue;
            }
            if (found && dist<(weak?1.4f:1.9f) && c.rest<=now && std::cos(yaw-w.now.yaw)>.66f && inside(w.now.x,w.now.z,w.now.y,target.x,target.z,target.y)) {
                g.strike(c.prey,1); c.rest=now+(weak?98:60); c.until=now+19;
                sound("hit_post",w.now.x,w.now.y,w.now.z);
            }
            if (found) {
                float side=0, stop=weak?1.24f:1.53f;
                for(int j:near_) if(j!=i && g.people[folk[j].id].officer && g.people[folk[j].id].prey==c.prey){
                    const float rx=folk[j].now.x-w.now.x, rz=folk[j].now.z-w.now.z;
                    if(rx*rx+rz*rz<.75f*.75f*kM*kM) side=rx*std::cos(yaw)>rz*std::sin(yaw)?-.72f:.72f;
                }
                travel(w,yaw+side,dist>stop?3.8f*injury_.pace(beat):0);
            }
        } else if (c.move==Reel && now<c.until) {
            c.speed=0;
            travel(w,w.now.yaw,c.thrustTo>0?0.f:-.84f*reaction::unit((c.until-now)/14.f));
        } else if (grapple) {
            c.move=Grab; travel(w,yaw,dist>.8f?1.3f:0.f);
            if (auto* it=tr1::lara_item()) {
                auto& facing=at<int16_t>(it,tr1::ITEM_ROT_Y);
                const int delta=int16_t(int(std::atan2(-dx,-dz)*10430.378f)-int(facing));
                facing=int16_t(int(facing)+(std::min)(2900,(std::max)(-2900,delta)));
            }
        } else if (c.committed(now)) {
            // Lock the target through anticipation, contact and recovery. A sidestep can dodge.
            const int left=c.until-now;
            c.speed=0;
            if (c.move==Spring && found && now-c.began>5 && left>=0 && dist>.86f)
                c.speed=(std::min)(6.6f,(dist-.8f)*30.f)*reaction::ease((now-c.began-5)/3.f);
            else if(c.move!=Spring && left>0 && left<5 && dist>.96f) c.speed=.79f;
            travel(w,c.direction,c.speed);
            if (left==0 && found && dist<1.48f && std::cos(yaw-w.now.yaw)>.51f &&
                inside(w.now.x,w.now.z,w.now.y,target.x,target.z,target.y)) {
                alarm=i;
                sound("slap",w.now.x,w.now.y,w.now.z);
                if (lara && g.grip<0 && g.safe<=now) {
                    if (c.move!=Grab) { harm(c.move==Spring?75:60); g.safe=now+24; camera_kick(.35); }
                    else if (g.stage==Serum) { harm(35); g.safe=now+45; }
                    else if (g.seize(id) && cfg_testing()) log("rewind: grapple id=%d",id);
                } else if (!lara && c.move!=Claw && g.bite(c.prey)) {
                    if (cfg_testing()) log("rewind: bite %d -> %d",id,c.prey);
                }
            }
        } else if (found && now>=c.rest && std::cos(yaw-w.now.yaw)>.72f &&
                   (dist<1.27f || (!limp && dist>1.7f && dist<3.5f))) {
            c.move=dist>=1.27f?Spring:weak?Claw:attack(dist,c.hits++);
            c.hand=weak?-weak:((id+c.hits)%2?1:-1);
            c.began=now; c.speed=0; c.direction=yaw;
            c.until=now+(c.move==Spring?17:c.move==Claw?10:14);
            c.rest=c.until+(weak?34:26)+id%7;
            if(toHer<16 && now>=e.bark) {
                effect(t.world.book->woman(w.id)?"rw_frush":"rw_rush","catch_step",w,.64f,.9f+.04f*(id%5));
                e.bark=now+15; c.voice=now+84;
            }
            travel(w,yaw,0);
        } else {
            const bool charge=found && dist<9 && now>c.rest-20 && !limp;
            c.move=charge?Rush:Drift;
            const float pulse=std::sin(c.gait+float(id%7));
            const float step=(charge?4.15f:.91f+.19f*sway)*(1+(limp?.39f*limp:.13f)*pulse);
            const float want=dist<.89f?0:step*injury_.pace(beat);
            c.speed+=(std::max)(-.51f,(std::min)(.29f,want-c.speed));
            travel(w,found?yaw+sway*(charge?.03f:.17f):w.now.yaw+.017f*sway,c.speed);
        }
        if(!cop) {
            c.gait+=std::hypot(w.now.x-before.x,w.now.z-before.z)/kM*(limp?6.8f:5.3f-.69f*c.speed);
        }
        w.doing=w.speed>900?walkers::Run:w.speed>0?walkers::Walk:walkers::Stand;
        folk.divert(i,w);
    }
    if (alarm>=0 && now>=e.nextAlarm) {
        // One shock reaches a whole street. Limit reprisals from a crowd to one per five seconds.
        const auto& at_=folk[alarm].now;
        folk.alarm(at_.x,at_.z,10*kM);
        e.nextAlarm=now+150;
    }
    if (danger) e.exact=now+12;
}
void licence() {
    if (e.paid) return;
    const auto has=reinterpret_cast<int(__fastcall*)(int)>(g_base+tr1::RVA_INV_REQUEST);
    const auto give=reinterpret_cast<int(__fastcall*)(int)>(g_base+tr1::RVA_INV_ADD_ITEM);
    if (!has(tr1::O_SHOTGUN)) give(tr1::O_SHOTGUN);
    if (has(tr1::O_SHOTGUN)) {
        give(tr1::O_SG_AMMO); e.paid=true;
        say(L"Police issue: shotgun and one box. Make them count.",L"\uacbd\ucc30\uc11c \uc9c0\uae09\ud488   /   \uc0b0\ud0c4\ucd1d\uacfc \ud0c4\uc57d \ud55c \uc0c1\uc790. \uc544\uaef4 \uc368\uc694.");
    } else {
        e.paid=true; e.take(Lid); e.wears=12;
        say(L"Only riot shields left. V to strike.",L"\ubc29\ud328\ub9cc \ub0a8\uc558\uc2b5\ub2c8\ub2e4. V\ub85c \ubc00\uccd0\ub0b4\uc138\uc694.");
    }
}
#include "city_last_orders.inl"
std::wstring guidance(int i) {
    const auto& p=e.stop[i];
    const float diff=std::atan2(p.x-t.now.x,p.z-t.now.z)-t.now.yaw;
    const float a=std::atan2(std::sin(diff),std::cos(diff));
    const wchar_t* arrow=std::fabs(a)<.4f?L"^":std::fabs(a)>2.65f?L"v":a>0?L">":L"<";
    const wchar_t* en[]={L"Victory Video",L"Casualty",L"Radio 97.1",L"Police"};
    const wchar_t* kr[]={L"\ube45\ud1a0\ub9ac \ube44\ub514\uc624",L"\uc2dc\ub9bd \ubcd1\uc6d0",L"\ubc29\uc1a1\uad6d",L"\uacbd\ucc30\uc11c"};
    std::wstring out=(ko()?kr:en)[i];
    return out+L" "+arrow+L" "+std::to_wstring(int(range(p)))+L"m";
}
#include "city_orders_play.inl"
bool held(int vk) { return !cfg_testing() && game_focused() && (GetAsyncKeyState(vk)&0x8000)!=0; }
void prompt(const std::wstring& msg, const std::wstring& label = L"REWIND   /   97.1 FM") {
    hud::say(hud::Emergency,{label,msg,1,0});
}
void play(const Her& h) {
    auto& g=e.g;
    if (quest_staged() || menu_is_open() || map_is_open() || stage() || t.now.busy) { stow(); e.hold=0; return; }
    if (g.stage==Clear) {
        if (--e.clue>0 && e.score.campaign) prompt(results(),L"LAST ORDERS   /   97.1 FM");
        else if(e.clue>0) prompt(ko()?L"\ubc29\uc1a1\uc774 \uc815\uc0c1\ud654\ub410\uc2b5\ub2c8\ub2e4. \ub300\uc5ec \uae30\uac04\uc740 \ud558\ub8e8 \uc5f0\uc7a5\ud574 \ub4dc\ub9bd\ub2c8\ub2e4.":L"Normal service has resumed. All tapes are due back tomorrow.");
        else reset();
        return;
    }
    const bool foot=!h.riding && t.now.room<0;
    const bool z=foot && (held('Z') || e.simZ), fresh=z && !e.z;
    e.z=z;
    const bool force=e.simZ; e.simZ=false;
    if (!z) e.hold=0;
    if (!e.ready && (++e.scan%60==1 || z)) sites_ready();
    if (!e.ready) return;
    const auto atSite=[&](int i){return foot && range(e.stop[i])<4.75f && std::fabs(h.y-e.stop[i].y)<650;};
    if (g.stage==Quiet) {
        if (e.clue>0) { --e.clue; prompt(ko()?L"\uac00\uae4c\uc6b4 \uc131\uc778 \uc8fc\ubbfc\uc744 \ubc14\ub77c\ubcf4\uc138\uc694.":L"Face an adult within ten metres."); }
        const bool direct=held(VK_SHIFT) && !held(VK_CONTROL);
        if (atSite(0) && !direct) prompt(ko()?L"3\uc6d4 30\uc77c \uac1c\uad6d \ub179\ud654 / \uac10\ub3c5\ud310. Z\ub97c \uae38\uac8c \ub20c\ub7ec \uc7ac\uc0dd":L"30 MAR 97   /   Launch night, Director's Cut. Hold Z to play.");
        if (z && (direct || atSite(0))) {
            if (++e.hold==45 || force) { start(direct); e.hold=0; }
        } else e.hold=0;
        return;
    }
    if (held(VK_SHIFT) && held(VK_CONTROL) && z) {
        if (++e.hold>=60) { reset(); return; }
    } else e.hold=0;
    const int now=g.ticks;
    if (now>=240 && !e.announce && t.now.room<0 && !h.riding && g.stage==Alert) { e.announce=true; police(); }
    if (g.roaming>=10 && e.news<1) { e.news=1; say(L"97.1   /   More streets report attacks. Do not approach the sick.",L"97.1 \uc18d\ubcf4   /   \uc5ec\ub7ec \uac70\ub9ac\uc5d0\uc11c \uc2b5\uaca9 \uc2e0\uace0\uac00 \ub4e4\uc5b4\uc635\ub2c8\ub2e4. \ud658\uc790\uc5d0\uac8c \uc811\uadfc\ud558\uc9c0 \ub9c8\uc138\uc694."); }
    if (g.roaming>int(g.streets.size())/2 && e.news<2) { e.news=2; say(L"97.1   /   Half the town has turned. Stay indoors.",L"97.1 \uc18d\ubcf4   /   \ub9c8\uc744 \uc808\ubc18\uc774 \ubcc0\ud588\uc2b5\ub2c8\ub2e4. \uc678\ucd9c\ud558\uc9c0 \ub9c8\uc138\uc694."); }
    const bool act=e.simTap || (cfg_testing() ? (raw_input_flags() & (tr1::IN_ACTION_CLASSIC | tr1::IN_ACTION_MODERN))!=0 :
        game_focused() && (keys::down(keys::Use) || held('E')));
    const bool tap=act && !e.button; e.button=act; e.simTap=false;
    const bool b=held('B') || e.simB, v=held('V') || e.simV;
    const bool pick=b&&!e.b, hit=v&&!e.v;
    const bool power=held(VK_SHIFT) || e.power; e.power=false;
    e.simB=e.simV=false; e.b=b; e.v=v;
    if (g.grip>=0 && tap && g.tap()) {
        e.recovery=now+10; e.blow.cancel(); camera_kick(.36); sound("slap",h.x,h.y,h.z); }
    if (foot && g.grip<0) {
        if ((fresh || force) && atSite(1) && g.stage==Alert) {
            g.dose();
            say(L"Serum administered. Send the batch code from Radio Kingsmere.",L"\ud608\uccad \ud22c\uc5ec \uc644\ub8cc. \ubc29\uc1a1\uad6d\uc5d0\uc11c \uce58\ub8cc\uc81c \uacf5\uae09 \ucf54\ub4dc\ub97c \uc1a1\ucd9c\ud558\uc138\uc694.");
        } else if ((fresh || force) && atSite(2) && g.stage==Serum) {
            g.broadcast(); say(L"All districts: dispatching treatment. Stay on this frequency.",L"\ubaa8\ub4e0 \uad6c\uc5ed\uc5d0 \uce58\ub8cc\uc81c\ub97c \ubcf4\ub0c5\ub2c8\ub2e4. \uc8fc\ud30c\uc218\ub97c \uc720\uc9c0\ud558\uc138\uc694.");
        } else if ((fresh || force) && atSite(3) && !e.paid) licence();
        else if (fresh && g.stage==Serum) {
            const int i=nearest(false,2.3f,true,true);
            if (i>=0 && g.save(int((*t.folk)[i].id))) {
                const auto id=(*t.folk)[i].id; if(id<wounds.size()) wounds[id]={};
                say(L"Patient stabilised.",L"\uce58\ub8cc \uc644\ub8cc.",50);
            }
        }
    }
    combat(foot,pick,hit,power);
    lastOrders(h,foot);
    streets(h);
    if (g.grip>=0) {
        e.afterGrip=now+15;
        prompt((ko()?L"E \uc5f0\ud0c0\ub85c \ubc00\uccd0\ub0b4\uae30    ":L"Mash E to break free    ")+std::to_wstring(g.taps)+L" / 5",L"!");
        return;
    }
    std::wstring label=(ko()?L"97.1 FM    \ubcc0\uc774 ":L"97.1 FM    Turned ")+std::to_wstring(g.roaming)+(ko()?L"  \uc7a0\ubcf5 ":L"  Bitten ")+std::to_wstring(g.ill);
    if (g.deadline) {
        const int left=(g.deadline-now+29)/30;
        label+=(ko()?L"     \uac10\uc5fc ":L"     BITE ")+std::to_wstring(left/60)+L":"+(left%60<10?L"0":L"")+std::to_wstring(left%60);
    }
    const auto &score=e.score;
    if(!g.deadline && score.campaign){
        label=L"LAST ORDERS   "+std::to_wstring(score.cleared)+L"/2   "+weapon();
        if(score.streak && now<score.comboUntil)label+=L"   x"+std::to_wstring(score.streak);
    }
    std::wstring msg;
    const auto door=doorHint();
    if(g.stage==Broadcast && score.campaign){
        msg=e.nearRadio?((ko()?L"\uc1a1\uc2e0\uc18c \uc0ac\uc218   ":L"Defend transmitter   ")+std::to_wstring(score.finalWave)+L"/3    "+
            std::to_wstring((g.pulse-now+29)/30)+L"s"):((ko()?L"\uc1a1\uc2e0 \uc911\ub2e8   ":L"Paused   ")+guidance(2));
    }
    else if (g.stage==Broadcast) msg=(ko()?L"\uae34\uae09 \uc1a1\ucd9c \uc911   ":L"Emergency broadcast   ")+std::to_wstring((g.pulse-now+29)/30)+L"s";
    else if (now<e.noticeUntil) msg=e.notice;
    else if (atSite(1) && g.stage==Alert) msg=ko()?L"Z   \ud608\uccad \ubc1b\uae30":L"Z   Take serum";
    else if (atSite(2) && g.stage==Serum) msg=ko()?L"Z   \uce58\ub8cc\uc81c \uacf5\uae09 \ucf54\ub4dc \uc1a1\ucd9c":L"Z   Broadcast the batch code";
    else if (foot && now%165<42 && !t.now.armed && stockPoint()>=0)
        msg=(ko()?L"B  \ud655\ubcf4   ":L"B  Collect   ")+std::wstring(title(suppliesAt(stockPoint())))+(ko()?L"    Shift+B \uc870\ud569":L"    Shift+B combine");
    else if (!door.empty() && (now%180<125 || (!e.paid && !atSite(3) && now>=e.newsAt))) msg=door;
    else if (atSite(3) && !e.paid) msg=ko()?L"Z   \uacbd\ucc30 \uc7a5\ube44 \ubc1b\uae30":L"Z   Collect police equipment";
    else if (now<e.newsAt) msg=e.bulletin;
    else if (g.deadline && g.deadline-now<1800 && now%150<60)
        msg=ko()?L"\uc704\ub3c5   /   \uc9c0\uae08 \ud608\uccad\uc774 \ud544\uc694\ud574.":L"Critical. Get the serum now.";
    else {
        msg=guidance(g.stage==Alert?1:2);
        if (score.campaign && score.door[1].status==Call::Open && now%300<125)
            msg+=(ko()?L"    \uad6c\uc870  ":L"    Rescue  ")+guidance(3)+L"  "+std::to_wstring((score.door[1].end-now+29)/30)+L"s";
        else if (recipe(e.type,e.spare) && now%300>=200)msg+=std::wstring(L"    Shift+B  ")+title(recipe(e.type,e.spare));
        else if (!e.paid && now%300<135) msg+=L"    /    "+guidance(3);
        else if (g.stage==Serum && now%300<210) msg+=ko()?L"    Z   \uc8fc\ubbfc \uce58\ub8cc":L"    Z   Treat neighbour";
        else msg+=L"    V "+weapon()+(ko()?L"    B \uc90d\uae30":L"    B Salvage");
    }
    prompt(msg,label);
}
void test(std::istringstream& in) {
    if (!cfg_testing() || !t.folk) return;
    std::string cmd; in>>cmd;
    if (cmd=="reset") {
        contactpose::channel(0,true).set();
        contactpose::channel(1,true).set();
        reset();
    }
    if(cmd=="hand") {
        std::string side,name; float phase=0; int attached=1;
        if(in>>side>>name>>phase && (side=="right" || side=="left")){
            in>>attached;
            contactpose::channel(side=="right",true).set({contactpose::id(name.c_str()),phase,attached!=0});
        }
    }
    if (cmd=="start") start(true);
    if(cmd=="pose" && e.g.active()) {
        float metres=0; in>>metres;
        const int i=t.folk->slot_of(e.g.patient);
        if(i>=0 && e.g.hostile(e.g.patient) && metres>=0 && metres<=9){
            e.pin=metres>0?1:0;
            if(metres) {
                auto w=(*t.folk)[i];
                const float a=t.now.yaw;
                w.now.x=t.now.x+std::sin(a)*metres*kM; w.now.z=t.now.z+std::cos(a)*metres*kM;
                w.now.y=t.world.net->height(w.now.x,w.now.z);
                w.now.yaw=a+3.141593f; w.was=w.now;
                t.folk->divert(i,w);
                auto& c=e.g.people[w.id]; c.move=Drift; c.next=0; c.speed=0;
                if(e.g.grip>=0) e.g.release();
            }
        }
    }
    // Stage existing attackers in front of the test actor for a repeatable
    // width, contact and exit check. Never add threats, damage or rescue credit.
    if(cmd=="line" && e.g.active() && e.g.grip<0){
        int count=0, ids[3]{};
        for(int i=0;i<t.folk->size() && count<3;++i) {
            const auto& w=(*t.folk)[i];
            if(!e.g.hostile(int(w.id)) || w.hid || w.doing==walkers::Away ||
               std::hypot(w.now.x-t.now.x,w.now.z-t.now.z)>14*kM)continue;
            ids[count++]=i;
        }
        const float sn=std::sin(t.now.yaw), cs=std::cos(t.now.yaw);
        for(int j=0;j<count;++j) {
            const int i=ids[j]; auto w=(*t.folk)[i];
            const float dx=(j-.5f*(count-1))*.57f, dz=1.03f;
            const float x=t.now.x+(cs*dx+sn*dz)*kM,z=t.now.z+(cs*dz-sn*dx)*kM;
            if(t.world.net->lies(x,z)<0 || !inside(t.now.x,t.now.z,t.now.y,x,z,t.world.net->height(x,z)))continue;
            w.now.x=x;w.now.z=z;w.now.y=t.world.net->height(x,z);
            w.now.yaw=t.now.yaw+3.14159f;w.was=w.now;
            t.folk->divert(i,w);
            Case& c=e.g.people[w.id];c.move=Reel;c.speed=0;c.thrustTo=e.g.ticks;
            c.until=e.g.ticks+23;c.rest=e.g.ticks+28;
        }
    }
    if(cmd=="gear" && e.g.active()) { int k=0; in>>k; if(k>=0 && k<Tools){ static_cast<Bag&>(e)=Bag{}; e.take(k); e.blow.cancel(); } }
    // Fire from shoulder height through an offset on the live actor. This deliberately
    // shares the shipping ray, including intervening bodies, walls and the age check.
    if(cmd=="ray" || cmd=="civil") {
        float lateral=0, up=0; in>>lateral>>up;
        const int i=cmd=="civil"?nearest(true,8,true):(e.g.active()?t.folk->slot_of(e.g.patient):-1);
        if(i>=0) {
            const auto w=(*t.folk)[i];
            const float x=t.now.x,y=t.now.y+1.38f*kM,z=t.now.z;
            const float scale=kM*city::people_height(city::life_look(w))/1.74f;
            Her observer{}; observer.x=x; observer.y=t.now.y; observer.z=z;
            log("rewind: ray to id=%u x=%.2f y=%.2f",w.id,lateral,up);
            fire(observer,x,y,z,w.now.x-x+lateral*scale*std::cos(w.now.yaw),
                 w.now.y-y+up*scale,w.now.z-z-lateral*scale*std::sin(w.now.yaw));
        }
    }
    if(cmd=="hit" && e.g.active()) {
        int k=0; in>>k;
        const int i=t.folk->slot_of(e.g.patient);
        if(i>=0 && k>=1 && k<=7 && e.g.hostile(e.g.patient))
            impact(i,reaction::Zone(k),std::sin(t.now.yaw),std::cos(t.now.yaw),t.now.x,t.now.z);
    }
    if (cmd=="face" && e.g.active() && e.g.patient>=0) {
        const int i=t.folk->slot_of(e.g.patient);
        if (i>=0) {
            const auto& p=(*t.folk)[i].now;
            log("rewind: patient %d at %.2f %.2f %.2f",i,p.x,p.y,p.z);
        }
    }
    if (cmd=="use") e.simZ=true;
    if (cmd=="tap") e.simTap=true;
    if (cmd=="swing") e.simV=true;
    if (cmd=="heavy") e.power=e.simV=true;
    if (cmd=="join") e.power=e.simB=true;
    if (cmd=="pick") e.simB=true;
    if (cmd=="to" && sites_ready()) { int n=-1; in>>n; if(n>=0 && n<4) arrive(n); }
    if (cmd=="skip" && e.g.active()) { int m=0; in>>m; for(int j=0;j<m && j<36000 && e.g.active();++j) clock_step(); }
    if (cmd=="grab" && e.g.hostile(e.g.patient)) e.g.seize(e.g.patient);
    if (cmd=="bin") {
        float q[3]={t.now.x,t.now.y,t.now.z},p[3]={}; int kind=0;
        const int id=cityphys::salvage(q,kind,p);
        log("rewind: source %d kind %d",id,kind);
    }
    if (cmd=="sites") for(int i=0;i<4;++i) {
        float p[3]={},a=0;
        const bool ok=city::rooms_mark(sites[i],"episode_kerb",p,a);
        log("rewind: %s ok=%d tp %d %d %d 253 %d",sites[i],int(ok),int(p[0]),int(p[1]),int(p[2]),int(a*57.29578f));
    }
    const auto& g=e.g;
    const auto& a=e.score;
    log("orders: score=%d cleared=%d doors=%d,%d progress=%d,%d wave=%d remain=%d near=%d uses=%d spare=%d",
        a.points,a.cleared,int(a.door[0].status),int(a.door[1].status),a.door[0].progress,a.door[1].progress,
        a.finalWave,g.pulse-g.ticks,int(e.nearRadio),e.wears,e.spare);
    log("rewind: stage=%d ticks=%d turned=%d latent=%d fallen=%d grip=%d taps=%d left=%d tool=%d police=%d hp=%d",int(g.stage),g.ticks,g.roaming,g.ill,g.down,g.grip,g.taps,g.deadline?g.deadline-g.ticks:0,e.type,int(e.paid),int(at<int16_t>(tr1::lara_item(),tr1::ITEM_HITPOINTS)));
}
} // namespace episode
