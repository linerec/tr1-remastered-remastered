// A brush catches the low edge of a sign. A landing drives a harder stroke.
// The THNG remains the whole rest picture. JANS gives the moving part and
// the support, in the very same model coordinates, for the time it moves.
void spray(V3 p, int age, float amount);
namespace replies {
enum Way : unsigned { Board, Basket, Lantern, SeatSwing, Wash, Rotor, Pennant, Canopy, Chime, Buoy,
    Basin, Grate, Tile, Sack, Bottles, Leaves, Tyre, Timber, Metal, Rock, Wire, Spinner, Cycle, Ways };
struct Row {
    unsigned mesh;
    int fixed, moving;
    Way kind;
    V3 mid, half;
    float slope, height, spare;
};
static_assert(sizeof(Row)==52, "JANS");
struct Site {
    const Row* row;
    int id, next, seen = -100, struck = -100;
    V3 p;
    float c, s, scale;
    V3 local(V3 v) const { return {c*v.x+s*v.z,v.y,s*v.x-c*v.z}; }
    V3 at(V3 v) const { return p+local(v)*scale; }
};
struct Stroke {
    int site = -1, start = 0;
    float angle = 0, speed = 0, wet = 0, power = 0;
    V3 at;
} strokes[5];
int head[side*side], lastSound = -100;
float reach;
std::vector<Site> sites;
void open(const File& f) {
    sites.clear();
    std::fill_n(head,side*side,-1);
    std::fill_n(strokes,5,Stroke{});
    reach=0; lastSound=-100;
    size_t n;
    const auto* rows=f.get<Row>("JANS",n);
    if (!rows || !n || f.first_chunk<=f.first_prop) return;
    const unsigned count=f.first_chunk-f.first_prop;
    std::vector<const Row*> byMesh(count);
    for (size_t i=0;i<n;++i) {
        const auto& r=rows[i];
        if (r.mesh<count && r.kind<Ways && ((r.moving==-1 && r.fixed==-1) ||
            (unsigned(r.fixed)<count && unsigned(r.moving)<count))) byMesh[r.mesh]=&r;
    }
    const auto* all=f.get<Thing>("THNG",n);
    for (size_t i=0;i<n;++i) {
        const Thing& t=all[i];
        unsigned m=t.mesh-f.first_prop;
        if (m>=count || !byMesh[m] || !t.scale || t.reach<=0 || (t.flags&8192)) continue;
        const Row& r=*byMesh[m];
        float a=t.yaw*(pi/32768), size=t.scale/4096.f;
        Site q{&r,int(i),-1,-100,-100,{t.p[0],t.p[1],t.p[2]},std::cos(a),std::sin(a),size};
        V3 p=q.at(r.mid);
        int& link=head[cell(p.x)+side*cell(p.z)];
        q.next=link; link=int(sites.size()); sites.push_back(q);
        reach=(std::max)(reach,size*std::sqrt(span(r.half))+280);
    }
}
constexpr const char* voices[Ways]={
    "creak","rope","clank","swing","hit_cloth","creak","hit_cloth","hit_cloth","bell_cycle","hit_water",
    "hit_water","clank","hit_stone","hit_bags","bottles","hit_leaves","hit_rubber","hit_wood","hit_steel",
    "hit_stone","chain","creak","bell_cycle"
};
void impulse(int index,V3 at,V3 travel,float force) {
    Site& q=sites[index];
    auto& r=*q.row;
    Way k=r.kind;
    if (g.tick>=q.struck && g.tick-q.struck<10) return;
    q.struck=g.tick;
    bool hard=k==Rock || k==Metal || k==Timber;
    if (g.tick<lastSound || g.tick-lastSound>3 || k==Chime || k==Cycle) {
        float pitch=.90f+float(mix(unsigned(q.id))%19)*.012f;
#ifdef PLAY_GAME // JOY sound
        const float site[]={at.x,at.y,at.z}; // JOY sound
        if (!feelsound::reply(voices[k],force,site)) // JOY sound
#endif // JOY sound
            sound(voices[k],at,(.13f+.56f*force)*(hard ? .45f : 1.f),pitch);
        lastSound=g.tick;
    }
    if (hard || k==Cycle || k==Wire || k==Bottles || k==Tyre) return;
    bool wet=k==Basin || k==Buoy || ((k==Grate || k==Canopy || k==Basket) && g.her.wet>.22f);
    if (k==Grate && !wet) return;
    Stroke* hit=nullptr;
    for (auto& b:strokes) {
        if (b.site==index) { hit=&b; break; }
        if (b.site<0) hit=&b;
    }
    if (!hit) return;
    Stroke& b=*hit;
    if (b.site!=index) { b={}; b.site=index; }
    b.at=at; b.power=force; b.start=g.tick;
    b.wet=wet ? (.45f+force)*(k==Grate ? .6f : 1.f) : 0;
    V3 d=q.local(travel);
    float along=k<=Lantern ? d.x : d.z;
    if (k==Rotor || k==Spinner) {
        V3 arm=q.local(at-q.p);
        along=arm.x*d.z-arm.z*d.x;
    }
    float sign=along<0 ? -1.f : 1.f;
    if (k==Canopy || k==Buoy || k==Sack) sign=-1;
    float push=k==SeatSwing ? .039f : k==Lantern || k==Tile ? .031f : k==Canopy ? .057f :
        k==Buoy ? 7.f : k==Sack ? 6.f : k==Spinner || k==Rotor ? .125f : .095f;
    b.speed+=sign*push*force;
}
float outside(float x,float h) { return x-std::clamp(x,-h,h); }
void contact(V3 foot,V3 travel,bool hookHit,bool land) {
    // Check the nearest point on an oriented box, never the origin at the
    // wall. A passing sleeve should not strike the far side of a doorway.
    float radius=hookHit ? 110.f : 146.f;
    float height=hookHit ? 0.f : 746.f;
    for (int z=cell(foot.z-reach);z<=cell(foot.z+reach);++z)
        for (int x=cell(foot.x-reach);x<=cell(foot.x+reach);++x)
            for (int i=head[x+side*z];i>=0;i=sites[i].next) {
                Site& q=sites[i];
                auto& r=*q.row;
                V3 h=r.half*q.scale, d=q.local(foot-q.p)-r.mid*q.scale;
                float dx=outside(d.x,h.x), dz=outside(d.z,h.z);
                if (sq(dx)+sq(dz)>sq(radius)) continue;
                float slack=hookHit ? radius : 39.f;
                if (d.y>h.y+slack || d.y+height<-h.y-slack) continue;
                if (r.kind==Pennant) {
                    float wire=(d.x+r.mid.x*q.scale)*r.slope+(r.height-r.mid.y)*q.scale;
                    if (d.y>wire+slack || d.y+height<wire-235*q.scale-slack) continue;
                }
                if (r.kind==SeatSwing && std::abs(d.x)<102*q.scale) continue;
                bool on=land && d.y>=h.y-145;
                if (!hookHit && !on) {
                    int since=g.tick-q.seen;
                    q.seen=g.tick;
                    if ((since>=0 && since<5) || (g.speed<4 && std::abs(travel.y)<7)) continue;
                    if (r.kind==Timber || r.kind==Metal || r.kind==Rock) {
                        V3 v=q.local(travel);
                        if (dx*v.x+dz*v.z>=-17.f*std::sqrt(sq(dx)+sq(dz))) continue;
                    }
                }
                float y=std::clamp(d.y+height*.55f,-h.y,h.y);
                if (r.kind==Basin) y=h.y-14;
                V3 p=foot-q.local({dx,d.y-y,dz});
#ifdef PLAY_GAME
                if (!hookHit && sq(dx)+sq(dz)>sq(55)) {
                    float a[]={foot.x,(std::max)(foot.y+38,p.y),foot.z}, b[]={p.x,p.y,p.z};
                    if (cityphys::ray(a,b,cityphys::SEE_FIXED).t<.66f) continue;
                }
#endif
                float power=hookHit ? .93f : on ? .95f : .19f+.81f*sat((g.speed+.44f*std::abs(travel.y))/73);
                if (on) q.seen=g.tick;
                impulse(i,p,travel,power);
            }
}
void strike(V3 at) { contact(at,at-g.her.p,true,false); }

// Turn about a line through (0,height,0). The roof wire may climb a slope.
// Moving uses right-handed coordinates after the shader flips model Z.
void draw(const Site& q,float a) {
#ifndef CITY_PLAY_TEST
    const Row& r=*q.row;
    if (art.props>10 || art.covered==5) return;
    Moving m{};
    if (!thing(unsigned(q.id),m)) return;
    art.covers[art.covered++]=q.id;
    float yaw=-.5f*std::atan2(q.s,q.c), c=std::cos(yaw), s=std::sin(yaw);
    m.p[0]=q.p.x; m.p[1]=q.p.y; m.p[2]=q.p.z;
    if (r.fixed>=0) {
        m.mesh=unsigned(r.fixed); m.q[1]=s; m.q[3]=c;
        art.prop[art.props++]=m;
        m.mesh=unsigned(r.moving);
    }
    bool down=r.kind==Sack || r.kind==Buoy;
    float h=down ? 0 : a*.5f;
    float x=1/std::sqrt(1+r.slope*r.slope), y=r.slope*x, z=0;
    if (r.kind<=Lantern) { x=0; z=1; }
    if (r.kind==Rotor || r.kind==Spinner) { x=0; y=1; }
    float sn=std::sin(h), cs=std::cos(h);
    m.q[0]=(c*x+s*z)*sn; m.q[1]=s*cs+c*y*sn;
    m.q[2]=(c*z-s*x)*sn; m.q[3]=c*cs-s*y*sn;
    float arm=2*r.height*q.scale*sn;
    V3 off=q.local({arm*(z*cs-x*y*sn),arm*sn*(1-y*y),arm*(x*cs+y*z*sn)});
    m.p[0]+=off.x; m.p[1]+=off.y+(down ? a : 0); m.p[2]+=off.z;
    art.prop[art.props++]=m;
#else
    (void)q; (void)a;
#endif
}
void step() {
    V3 travel=g.her.p-g.was.p;
    static Splash ripple;
    static int fell=-100;
    auto& event=water_entry();
    float line=tide::sea(g.her.p.x,g.her.p.z);
#ifdef PLAY_GAME
    auto water=swash::at(g.her.p.x,g.her.p.z); // JOY swash
    if (water.valid) line=water.depth>.005f ? water.surface : -1e6f;
#endif
    if (g.tick<=1) { fell=-100; event={}; }
    else if (g.was.p.y>line && g.her.p.y<=line && std::abs(travel.y)<580 &&
             span(travel)<sq(320) && (town.lies(g.her.p)&7)==6)
        event.offer(g.her.p.x,g.her.p.z,.6f+sat(-travel.y/90));
    float level=tide::sea(event.x,event.z);
#ifdef PLAY_GAME
    if (event.power>0) {
        auto w=swash::at(event.x,event.z);
        if (w.valid && w.depth<.003f) event={};
        else if (w.valid) { level=w.surface; swash::push(event.x,event.z,0,0,event.power); }
    }
#endif
    static float height=0;
    if (event.power>0 && g.tick-fell>4 && sq(event.x-g.her.p.x)+sq(event.z-g.her.p.z)<sq(12000)) {
        ripple=event; fell=g.tick;
        height=level;
        sound("hit_water",{event.x,height,event.z},.53f*event.power);
    }
    event={};
    spray({ripple.x,height,ripple.z},g.tick-fell,ripple.power);
    if (g.tick>1 && span(travel)<sq(320) && std::abs(travel.y)<580)
        contact(g.her.p,travel,false,g.was.air && !g.her.air);
    for (auto& b:strokes) {
        if (b.site<0) continue;
        int age=g.tick-b.start;
        if (age<0 || age>185) { b={}; continue; }
        auto& q=sites[b.site];
        Way k=q.row->kind;
        if (b.wet>0) spray(b.at,age,b.wet);
        if (k==Basin || k==Grate || k==Leaves) {
            if (k==Leaves && age<19) {
                for (int j=0;j<6;++j) {
                    float t=float(age)/(14+j), a=2.4f*j;
                    if (t<1) put(BOX,b.at+V3{std::sin(a)*t*175,420*t*(1-t)*b.power,std::cos(a)*t*175},
                        ry(a)*rx(8*t)*scale(12,2,7),j%2 ? 0x718345 : 0x516333);
                }
            }
            if (age>=25) b={};
            continue;
        }
        float spring=k==SeatSwing ? .006f : k==Tile ? .34f : k==Sack ? .21f :
            k==Rotor || k==Spinner ? .009f : k==Wash || k==Pennant ? .058f : .031f;
        float drag=k==SeatSwing ? .961f : k==Tile || k==Sack ? .68f :
            k==Board || k==Basket || k==Rotor ? .94f : .89f;
        float limit=k==Buoy ? 33.f : k==Sack ? 16.f : k==Tile ? .083f :
            k==Lantern ? .17f : k==Spinner || k==Rotor ? 1.2f : .46f;
        b.speed=(b.speed-spring*b.angle)*drag;
        b.angle+=b.speed;
        if (std::abs(b.angle)>limit) {
            b.angle=std::copysign(limit,b.angle);
            b.speed*=-.25f;
        }
        if (age>26 && std::abs(b.angle)+std::abs(b.speed)*5<limit*.009f) { b={}; continue; }
        draw(q,b.angle);
    }
}
} // namespace replies
