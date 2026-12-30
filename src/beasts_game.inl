// After rooms_lara, outside the room lock. stage_game owns the marks and
// transitions. In particular we never trace through the people who wait.
namespace beasts {
namespace {
struct Bridge {
    const rooms::House* house=nullptr;
    V eye, look, push, source;
    char water[17]="kc_water";
    int room=-1, damage=0;
    const char* by=nullptr;
    bool flash=false, wet=false;
    V vector(V q) const {
        const float* a=house->along;
        return {a[0]*q.x+a[1]*q.z,q.y,a[1]*q.x-a[0]*q.z};
    }
    V world(V p) const { return read(house->o)+vector(p)*434; }
    V local(V p) const { return vector(p-read(house->o))*(1.f/434); }
} bridge;

V toCity(const int32_t* pos) {
    return {pos[0]-kX0,kY0-pos[1],pos[2]-kZ0};
}
bool obstacle(const float a[3],const float b[3]) {
    const V p=bridge.world(read(a)), q=bridge.world(read(b));
    const float from[]={p.x,p.y,p.z}, to[]={q.x,q.y,q.z};
    return cityphys::ray(from,to,cityphys::SEE_FIXED).t<.999f;
}
float floorAt(float x,float y,float z) {
    const V q=bridge.world({x,y,z});
    const auto floor=cityphys::under(q.x,q.y,q.z,0,16);
    return floor.kind==cityphys::NOTHING?-100.f:(floor.y-bridge.house->o[1])/434;
}
bool glow(const float at_[3]) {
    const V p=bridge.world(read(at_));
    float c[3]{};
    return room_glow(p.x+kX0,kY0-p.y,p.z+kZ0,c) && c[0]+c[1]+c[2]>.85f;
}
bool inFrame(const float at_[3]) {
    const V p=read(at_)-bridge.eye;
    return dot(bridge.look,p)>.64f*len(p);
}
bool contact(const float at_[3]) {
    return fabsf(at_[2]+14)<.62f && fabsf(at_[1])<.53f &&
        (wild::at("k3_west")>.5f || wild::at("k3_east")>.5f ||
         stage::flag("k3_west") || stage::flag("k3_east"));
}
bool flooded(const float at_[3]) {
#ifdef STAGE_MOVES
    return wild::wet(at_[0],at_[1],at_[2]);
#else
    const V p=bridge.world(read(at_));
    return wild::wet({p.x,p.y,p.z});
#endif
}
void struck(int points,const char* by,const float at_[3],const float push[3]) {
    if (points<=bridge.damage) return;
    bridge.by=by;
    bridge.damage=points;
    bridge.source=bridge.world(read(at_));
    bridge.push=read(push);
}
void cue(const char* name,V p) {
    const float q[]={p.x,p.y,p.z};
    if (!strcmp(name,"bt_blackout")) quest_blink();
    else if (!strcmp(name,"bt_return_light")) return;
    if (citysound::play(name,q)) return;
    if (!strcmp(name,"bt_clap")) citysound::play("flapboard",q,.96f,1.35f);
    else if (!strcmp(name,"bt_step") || !strcmp(name,"bt_wave") || !strcmp(name,"bt_bite"))
        citysound::play("hit_water",q,.59f,.76f);
    else if (!strcmp(name,"bt_button") || !strcmp(name,"bt_plate") || !strcmp(name,"bt_ticket"))
        citysound::play("hit_steel",q,.8f,!strcmp(name,"bt_plate")?.58f:1.45f);
    else citysound::play("hit_cloth",q,.85f,.83f);
}
void playCue(const char* name,const float at_[3]) {
    if (!strncmp(name,"sg_",3) || !strcmp(name,"bt_snap")) {
        charge::rack().cue(name,read(at_));
        return;
    }
    cue(name,bridge.world(read(at_)));
#ifdef STAGE_MOVES
    if (strcmp(name,"bt_plate")) return;
    const auto* file=roomgl::file();
    if (!file) return;
    size_t n=0;
    const auto* work=file->get<wild::Row>("WORK",n);
    for (size_t i=0;i<n;++i) {
        const auto& w=work[i];
        if (w.room!=bridge.room || w.kind!=4 || fabsf(at_[1]-w.a.y)>.31f) continue;
        const V d=read(at_)-V{w.a.x,w.a.y,w.a.z};
        const float x=dot(d,side(front(w.yaw))), z=dot(d,front(w.yaw));
        if (x<w.lo.x || x>w.hi.x || z<w.lo.z || z>w.hi.z) continue;
        char mark[17]{};
        memcpy(mark,w.name,16);
        wild::crumble(mark);
        break;
    }
#endif
}
void fire(const World& w) {
    auto* info=tr1::lara_info();
    const bool flash=info && at<int16_t>(info,tr1::INFO_GUN_STATUS)==4 && at<int16_t>(info,tr1::INFO_RIGHT_FLASH)>0;
    if (flash && !bridge.flash) {
        double pos[3],dir[3];
        V from=read(w.her)+up(1.3f), way=front(w.yaw);
        if (aim_ray(pos,dir)) {
            from=bridge.local({float(pos[0])-kX0,kY0-float(pos[1]),float(pos[2])-kZ0});
            way=bridge.vector({float(dir[0]),-float(dir[1]),float(dir[2])});
        } else {
            Body targets[limit];
            const int n=bodies(targets,limit);
            float best=.94f;
            for (int i=0;i<n;++i) {
                const auto& t=targets[i];
                const V d=read(t.p)+up(t.height*.53f)-from;
                const float score=dot(unit(flat(d)),front(w.yaw))-.002f*len(d);
                const float a[]={from.x,from.y,from.z}, b[]={from.x+d.x,from.y+d.y,from.z+d.z};
                if (score>best && !obstacle(a,b)) { best=score; way=unit(d); }
            }
        }
        const float a[]={from.x,from.y,from.z}, d[]={way.x,way.y,way.z};
        stage::shot(hit(a,d,33,1)?1:0);
    }
    bridge.flash=flash;
}
void repel(int32_t* pos,V her) {
    Body bodies_[limit];
    const int n=bodies(bodies_,limit);
    V shift=bridge.push;
    float jaw[3];
    if (held(jaw)) {
        const V d=flat(read(jaw)-her);
        shift=shift+unit(d)*std::clamp(len(d)-.39f,0.f,.09f);
    }
    for (int i=0;i<n;++i) {
        const Body& b=bodies_[i];
        if (!b.solid || her.y+1.6f<b.p[1] || her.y>b.p[1]+b.height) continue;
        const V d=flat(her-read(b.p));
        const float overlap=b.radius+.25f-len(d);
        if (overlap>0) shift=shift+unit(d)*overlap;
    }
    if (len(shift)<.001f) return;
    const V a=toCity(pos), b=a+bridge.vector(shift)*434;
    cityphys::Walk walk;
    walk.who=-1; walk.climb=0;
    walk.from[0]=a.x; walk.from[1]=a.y; walk.from[2]=a.z;
    walk.to[0]=b.x; walk.to[1]=a.y; walk.to[2]=b.z;
    const auto r=cityphys::slide(walk);
    pos[0]=int32_t(std::lround(kX0+r.pos[0]));
    pos[2]=int32_t(std::lround(kZ0+r.pos[2]));
}
}
void control(uint8_t* item) {
    const int room=rooms_here();
    if (room<0 || !wild::here() || !stage::open()) {
        if (bridge.room>=0) { leave(); bridge=Bridge{}; }
        return;
    }
    if (bridge.room!=room) {
        bridge=Bridge{};
        bridge.room=room;
        // Use this room's own level in the drains.
        if (const auto* file=roomgl::file()) {
            size_t n=0;
            const auto* work=file->get<wild::Row>("WORK",n);
            for (size_t i=0;i<n;++i) if (work[i].room==room && work[i].kind==wild::Level) {
                memcpy(bridge.water,work[i].name,16);
                if (!strcmp(bridge.water,"kc_water")) break;
            }
        }
    }
    bridge.house=roomgl::house(room);
    if (!bridge.house) return;
    auto* pos=&at<int32_t>(item,tr1::ITEM_POS_X);
    const V feet=toCity(pos), her=bridge.local(feet);
    bridge.eye=bridge.local(toCity(g_eye));
    const auto* target=reinterpret_cast<const int32_t*>(g_base+tr1::RVA_CAMERA_TARGET_X);
    bridge.look=unit(bridge.local(toCity(target))-bridge.eye);
    const V way=bridge.vector(front(at<int16_t>(item,tr1::ITEM_ROT_Y)*(pi/32768)));
    const auto lamp_=lamp::light(true);
    const V flame=bridge.local(read(lamp_.at));
    const bool raised=lamp::raised();
    World world{room,{her.x,her.y,her.z},atan2f(way.x,way.z),false,{flame.x,flame.y,flame.z},
                raised?5.f:0.f,wild::level(bridge.water),1.f/30,obstacle,floorAt};
    const bool wet=flooded(world.her);
    if (!bridge.wet && wet) noise(world.her);
    bridge.wet=wet;
    bridge.damage=0;
    bridge.push={};
    hooks({struck,playCue,glow,inFrame,contact,flooded,quiet_underground(),stage::flag("five")});
    step(world);
    fire(world);
    if (!quiet_underground()) repel(pos,her);
    if (bridge.damage) stage::hurt(bridge.damage,bridge.by,bridge.source.x,bridge.source.y,bridge.source.z);
}
}
