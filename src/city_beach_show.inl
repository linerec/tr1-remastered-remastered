// Inside yearshow. The clock owns the appointments. Real seconds drive the cloth,
// the individual gestures, the flight of a ball and the response to a passer-by.
namespace strand {
using beach::UV;
using beach::K;
using beach::Group;
#include "city_beach_models.inl"

constexpr uint32_t paint[]={0xA94439,0x375F8C,0x387B6A,0xDCAC4F,0x5F9BA2};
constexpr float east=1.57079633f;
V3 up(float h) { return {0,h,0}; }
V3 along(float yaw) { return {std::sin(yaw),0,std::cos(yaw)}; }
UV point(V3 p) { return {p.x/B,p.z/B}; }
float gap(V3 a,V3 b) { return std::sqrt((a.x-b.x)*(a.x-b.x)+(a.z-b.z)*(a.z-b.z)); }
#include "city_beach_room.inl"
struct Height { float x,z,h; };
Height cache[4096];
double origin[3];
float ground(float x,float z) {
    const unsigned id=mix(unsigned(x*4)+unsigned(z*4)*1301u)&4095;
    Height& h=cache[id];
    if (h.x==x && h.z==z) return h.h;
    city::Ground g;
    float y=-1e5f;
    if (city::ground(float(x+origin[0]),float(origin[1]+1450),float(z+origin[2]),g)) y=g.height;
    // A submerged SAND sample still has a height. HGHT on open water can
    // be zero, which would put a wader several metres above the sea.
    if (y<-4250 || y>-1250) y=-4260;
    h={x,z,y};
    return y;
}
V3 sand(UV a) {
    float x=a.u*B,z=a.v*B;
    return {x,ground(x,z),z};
}
V3 land(V3 p) { p.y=ground(p.x,p.z); return p; }
Mat bed(V3 p,float yaw) {
    Mat m=ry(yaw);
    for(int j:{0,2}) {
        V3 step=m.turn(j ? V3{0,0,245} : V3{245,0,0});
        m.m[1][j]=std::clamp((land(p+step).y-land(p-step).y)/490,-.19f,.19f);
    }
    return m;
}
void put(Stage& s,Model id,V3 p,const Mat& turn={},uint32_t tint=0xFFFFFF,int pic=-1) {
    s.add(BOX,p,turn,tint,pic)->mesh=model[id];
}
beach::Plan plan;
int planned=-1;
beach::Report report;
beach::Lara her;
V3 lara;
float water(V3 p) { return beach::water_at(p.x,p.z); }
#include "city_beach_steps.inl"
float second;
int left;
bool fine;
const char* why;
float retreat=-1;
// JOY tide. Plan to the still sea. The last steps feel the wash.
V3 edge_at(float v,float below,bool wash) {
    const float u=city::water_edge(beach::wall(v),below,[&](float x) {
        const auto p=sand({x,v});
        return (wash ? water(p) : tide::water(x,v))-p.y;
    });
    return sand({u,v});
}
V3 shore(UV a,float margin) { return edge_at(a.v,-margin,true); }
V3 paddle(UV a,float below) {
    V3 p=edge_at(a.v,below,true);
    if (water(p)-p.y>below+24) return shore(a,10);
    return p;
}
void follow_sea() {
    static float last=100;
    static int date=-1;
    if (planned==date && std::abs(last-tide::now())<.01f) return;
    last=tide::now(); date=planned;
    for (int i=0;i<plan.n;++i) {
        auto& path=plan.group[i].dip;
        path.end(point(edge_at(path.points[path.n-1].v,-12,false)));
    }
}
city::Person* person(Stage& s,const char* kind,uint32_t seed,V3 p,float yaw,city::Act act,
                     city::Beach mode=city::BeachNone,float walked=0,float since=-1) {
    using namespace city;
    if (s.folk.size()>=700 || gap({s.ex,0,s.ez},p)>210*M_) return nullptr;
    if(p.y<-3650) {
        auto* prior=feet::was.find(seed);
        if(!prior || !prior->shown) return nullptr;
        p=prior->p;
    }
    const bool dog=kind[0]=='d' && kind[1]=='o' && kind[2]=='g';
    if (!dog && report.n>=220) return nullptr;
    bool dipping=mode==BeachPaddle || mode==BeachSplash || mode==BeachHopWave;
#ifdef WITH_RIDES
    if (p.y<water(p)+500) boat::nearBoat.avoid(p.x,p.z,dipping?12.f:5.f); // JOY boat
#endif
    auto& foot=feet::get(seed);
    if(foot.shown) return nullptr;
    if (!foot.known && p.y<water(p)-(dipping ? 105.f : 0.f) && mode!=BeachBreast && mode!=BeachTread && mode!=BeachCrawl && mode!=BeachFloat) {
        // The wash may arrive while they are looking for shells. Back up
        // along the beach profile instead of standing on the water surface.
        for(int k=0;k<48 && p.y<water(p);k++) p=land(p-V3{81,0,0});
        if(p.y<water(p)) return nullptr;
    }
    if(mode==BeachFloat && people_beach_lasts(beach_look(kind,mix(seed)),BeachFloat)>=0) p.y+=113;
    feet::move(foot,p,yaw,act,mode,walked);
    float near=gap(lara,p);
    if (mode!=BeachAstride) {                             // (a rider takes no room but the animal's)
        using namespace room;
        Use pose=act==ActWalk || act==ActRun ? Walking : Standing;
        float back=0,front=0,radius=120;
        if (mode==BeachFloat) {pose=Reclining;back=280;front=296;}
        else if (mode==BeachKnees || mode==BeachPat || mode==BeachDig || mode==BeachScoop) {
            pose=Digging; back=104;front=46;
        } else if (seed>=15953 && seed<=15959 && act==ActWait) pose=Fishing;
        else if (mode==BeachCrawl || mode==BeachBreast) {pose=Bathing;back=310;front=300;}
        else if (act==ActChair || act==ActChairTalk || act==ActSitRead || act==ActSitFloor || act==ActGuitar) {
            pose=Sitting;front=196;back=30;
        }
        if ((seed==33181 || seed==33182) && act==ActSitFloor) pose=Couple;
        V3 line=along(yaw);
        add({p-line*back,p+line*front,radius,pose,party});
    }
    bool looks=!dog && near<4*M_ && std::abs(lara.y-p.y)<850;
    if (looks && (act==ActStand || act==ActWait) && !mode && std::abs(std::remainder(yaw-toward(p,lara),2*kPi))<1.65f)
        act=seed%4==0 ? ActShyWave : ActNod;
    size_t before=s.folk.size();
    s.person(kind,seed,p,yaw,act,looks ? PersonLooks : 0,walked);
    if(before==s.folk.size()) return nullptr;
    auto& q=s.folk.back();
    q.owner=(2ull<<32)|seed;
    auto& w=q.now;
    if (since>=0) w.since=since;
    if (act==ActShyWave || act==ActNod) w.since=std::fmod(second+float(seed%9),8.f);
    if (!dog) {
        bool paddle=dipping;
        bool swim=mode>=BeachBreast && mode<=BeachTread;
        w.beach=uint8_t(mode); w.motion[3]=paddle ? -7.25f : swim ? -7.375f : -7.f;
        if (fine || swim || paddle) {
            q.look=beach_look(kind,mix(seed));
            q.wears=people_beach_wears(q.look,seed+5);
        }
        q.outfit=fine || mode==BeachPaddle || mode==BeachBreast ? 2 : s.warm<11 ? 3 : 1;
        w.mien=uint8_t(looks ? MienPolite : (seed%3 ? MienJoy : MienThought)); w.felt=135;
        if (looks) {w.look[0]=lara.x;w.look[1]=lara.y+665;w.look[2]=lara.z;}
        const bool seated=act==ActChair || act==ActChairTalk || act==ActSitRead || act==ActSitFloor;
        report.folk[report.n++]={p.x,p.y,p.z,why,yaw,kind[0]=='b' || kind[0]=='g',seated};
    }
    q.was=w;
    return &q;
}
void contact(city::Person* q,float right,float y,float ahead,bool chair=false) {
    if (!q) return;
    auto& w=q->now;
    w.motion[0]=right; w.motion[1]=y; w.motion[2]=ahead; w.motion[3]=chair ? -7.5f : -7.f;
    q->was=w;
}
void barrier(V3 p,float angle,float half,float deep) {
    if (report.walls<144) report.fence[report.walls++]={p.x,p.y,p.z,angle,half,deep};
}
void chair(Stage& s,V3 p,float yaw,int cloth,city::Person* who) {
    Mat sling=bed(p,yaw);
    put(s,Sling,p,sling,0xFFFFFF,print[cloth%2]);
    contact(who,sling.m[1][0],164,sling.m[1][2],true);
    barrier(p,yaw+east,133,99);
    room::add(room::span(p,yaw,122,133,room::Seat));
    s.soft(p,339,486,yaw,.42f);
}
V3 hand(city::Person* q,V3 p,float yaw,float x,float y,float z) {
    if(q) { p={q->now.p[0],q->now.p[1],q->now.p[2]}; yaw=q->now.yaw; }
    float scale_=q ? city::people_height(q->look)/1.72f : 1.f;
    x*=scale_; y*=scale_; z*=scale_;
    contact(q,x,y,z);
    return p+ry(yaw)({std::max(0.f,x),y,z});
}
void carry(Stage& s,city::Person* q,V3 p,float yaw,int thing) {
    if (!q) return;
    if (thing==0) put(s,Roll,hand(q,p,yaw,157,433,37)-up(60),ry(yaw));
    else if (thing==1) put(s,Picnic,hand(q,p,yaw,175,433,24)-up(185),ry(yaw+east),0x3D7C97);
    else if (thing==4) put(s,Scoop,hand(q,p,yaw,101,502,148)+up(58),{},ivory);
    else if (thing==5) put(s,Bag,hand(q,p,yaw,145,431,38),ry(yaw));
    else put(s,Pail,hand(q,p,yaw,155,432,32)-up(144),ry(yaw),thing==2 ? 0xE9B53E : 0xB74939);
}
const char* kind(const Group& g,int i) {
    if (g.party==beach::Pensioners) return i ? "oldwoman" : "oldman";
    if (g.party==beach::Friends) return (g.seed+i)%2 ? "youngwoman" : "youngman";
    if (i<2) return i ? "woman" : "man";
    return (i+g.seed)%2 ? "girl" : "boy";
}
// At a busy crossing there may be no room at the first attempt. Try both
// shoulders of the path, then yield half a pace. Never step onto a pile.
V3 passBy(uint32_t seed,V3 p,float yaw,bool stairs,bool beachSide,float radius=120,float allowance=0,float clothGap=0) {
    auto& w=feet::get(seed);
    w.onSand=beachSide;
    w.stairs=stairs;
    // Start passing her half a second ahead. Waiting for contact would
    // demand the whole width of a shoulder in one picture.
    V3 ahead=along(yaw),side=along(yaw+east);
    float look=w.known ? std::min(620.f,length(w.speed)*.55f) : 0.f;
    auto fits=[&](V3 q) {
        if(std::abs(lara.y-q.y)<400 && room::square(lara,q,ahead*look)<298*298) return false;
        if(beachSide && (q.y<water(q)-allowance || beach::clearance(point(q))<.30f)) return false;
        if(!room::clear(room::span(q,0,0,radius,room::Walking),clothGap)) return false;
        return true;
    };
    auto remember=[&](V3 q) {
        w.aside=q-p;
        w.aside.y=0;
        w.yield=1.2f+roll(seed)*.6f;
        return q;
    };
    if(w.yield>0) {
        V3 q=p+w.aside;
        if(stairs) q.y=yearplace::floor(q.x,q.z);
        else if(beachSide) q=land(q);
        if(fits(q)) return q;
        // Yield rather than swapping shoulders on successive pictures.
        if(w.known) return w.p;
    }
    if(fits(p)) return p;
    for(int row=0;row<12;row++) {
        V3 at=p-ahead*(row*247.f);
        for(float x:{0.f,257.f,-257.f,486.f,-486.f,750.f,-750.f,1000.f,-1000.f}) {
            if(stairs && std::abs(x)>280) continue;
            V3 q=at+side*x;
            if (stairs) q.y=yearplace::floor(q.x,q.z);
            else if (beachSide) q=land(q);
            if(fits(q)) return remember(q);
        }
    }
    // At high water the shortest route round a head may already be wet.
    // Wait on the nearest dry shoulder, clear of the timber and the eddy.
    if (beachSide) for(float dz:{628.f,-628.f,927.f,-927.f,1380.f,-1380.f}) {
        V3 q=shore({p.x/B,(p.z+dz)/B},17.f);
        if(fits(q)) return remember(q);
    }
    // A new arrival with no room waits off the beach until a space opens.
    if (!w.known && beachSide) p.y=-4260;
    return w.known ? w.p : p;
}
struct OnFoot { const Group* g; int member; beach::Visitor w; };
OnFoot later[224];
int waiting;
void journey(Stage& s,const Group& g,int i,beach::Visitor w,bool run) {
    using namespace city;
    uint32_t seed=g.seed+i;
    bool bathing=w.phase==beach::Queue && w.errand==beach::Sea;
    if (bathing) {
        w.p.v+=1.25f*std::sin(float(seed%61)+w.since*.18f);
        w.p.u-=.8f+.6f*std::cos(w.since*.18f);
        w.yaw=std::cos(float(seed%61)+w.since*.18f)<0 ? kPi : 0;
    }
    UV a=w.p;
    float depth=a.u-beach::wall(a.v);
    // Query PLAT above the stair (each has a different drop) and below
    // the lookout everywhere else. All routes share the same centre line.
    constexpr float stairs[]={44,26,58};
    UV head{beach::wall(stairs[g.stair]),stairs[g.stair]};
    UV toe=g.dip.points[3];
    float side=std::abs(a.v-stairs[g.stair]-(a.u-head.u)*(toe.v-head.v)/(toe.u-head.u));
    V3 p=depth<0 || (side<.59f && a.u<=toe.u) ? s.at(a.u,a.v) : sand(a);
    if (bathing) p=paddle(a,(i>=2 ? 31.f : 71.f)+9*std::sin(w.since*.26f));
    bool flight=side<.59f && depth>=-.4f && a.u<=toe.u+.07f;
    if (!bathing && p.y<water(p) && depth>9) {
        // Cross shallow runnels, stop short of deep water.
        if (water(p)-p.y<65) p=land(p);
        else p=shore(a,8);
    }
    p=passBy(seed,p,w.yaw,flight,!flight && depth>0,120,bathing ? 100.f : 0.f);
    if (w.phase==beach::Queue) {
        if (bathing) {
            bool wet=gap(p,lara)<980 || std::fmod(w.since,11.f)<2;
            person(s,kind(g,i),seed,p,w.yaw,wet ? ActLaugh : ActWalk,wet ? BeachSplash : BeachPaddle,w.since,w.since);
        } else person(s,kind(g,i),seed,p,w.errand==beach::Ice ? -east : east,w.errand==beach::Ice ? ActPay : ActWait,BeachNone,0,w.since);
        return;
    }
    auto* q=person(s,kind(g,i),seed,p,w.yaw,run ? ActRun : ActWalk,BeachNone,w.metres,w.since);
    if(q && q->now.p[0]<325*B && q->now.p[0]>313*B && report.crossing<64) {
        const auto& foot=feet::get(seed);
        report.feet[report.crossing++]={foot.p.x,foot.p.z,foot.speed.x,foot.speed.z};
    }
    if (w.phase==beach::Arriving || w.phase==beach::Leaving) carry(s,q,p,w.yaw,i);
    if (w.phase==beach::Back && w.errand==beach::Ice) carry(s,q,p,w.yaw,4);
}
void camp(Stage& s,const Group& g,int index,beach::Day d,int limit,bool fleeing) {
    using namespace city;
    room::party=index;
    V3 c=sand(g.pitch);
    if (c.y<water(c)+35 || c.y>-1050) return;
    const uint32_t k=g.seed;
    const bool family=g.party==beach::Family, old=g.party==beach::Pensioners;
    const Mat facing=ry(g.angle);
    auto at=[&](float x,float z){return land(c+facing({x,0,z}));};
    bool gear=false;
    float age=(d.hour-g.arrive)*beach::hourSeconds-g.way.length/g.pace;
    why=g.purpose;
    float far=s.far_(g.pitch.u,g.pitch.v)/K;
    bool close=far<38;
    for (int i=0;i<g.count;++i) {
        auto w=fleeing ? beach::escape(g,i,d,limit,retreat) : beach::visit(g,i,d,limit);
        if (w.phase==beach::Away) continue;
        if (w.phase!=beach::Camp && w.phase!=beach::Spread && w.phase!=beach::Fold) {
            later[waiting++]={&g,i,w};
            continue;
        }
        gear=true;
        if (far>210) continue;
        float x=i==0 ? -234.f : i==1 ? 233.f : i==2 ? -326.f : 354.f;
        V3 p=at(x,i<2 ? -126.f : 382.f);
        float yaw=g.angle+(i%2 ? -.26f : .25f);
        if (family && i>=2) p=at(i==2 ? -439.f : 439.f,766);
        const char* who=kind(g,i);
        if (w.phase!=beach::Camp) {
            person(s,who,k+i,p,yaw,ActStoop,i ? BeachUnfold : s.wind>.42f ? BeachGust : BeachMallet,0,w.since);
        } else if (old || (family && i==0 && k%3!=0)) {
            // A deep recline clears the seat but crosses the upper canvas.
            // Keep the supported chair takes on this steeper sling.
            auto* q=person(s,who,k+i,p,yaw,i ? ActChairTalk : k%2 ? ActSitRead : ActChair);
            chair(s,p,yaw,index+i,q);
        } else if (family && i>=2) {
            float turn=toward(p,at(0,766));
            bool crab=gap(lara,p)<1350 && i==2;
            if (crab) turn=toward(p,lara);
            auto* q=person(s,who,k+i,p,turn,crab ? ActStand : i%2 ? ActKneel : ActTend,
                crab ? BeachNone : i%2 ? BeachPat : BeachDig);
            if (crab && q) {
                V3 h=hand(q,p,turn,-48,544,142);
                s.add(BALL,h,scale(31,13,24),0x973C26);
                for(int j=-1;j<=1;++j) s.pole(h+ry(turn)({-45,0,float(j*17)}),h+ry(turn)({45,0,float(j*17)}),4,0xB35F3B);
            }
        } else {
            bool sleep=i==0 && k%3==0;
            if (i==2) { yaw+=kPi; p=at(-125,801); }
            if (sleep) {
                // The back float has the chest .10 m below its reference plane.
                // Lay it out head inland on the rug, just above the cloth.
                p=at(-216,-193);
                auto* q=person(s,who,k+i,p,g.angle+kPi,ActSitFloor,BeachFloat);
                if (q && people_beach_lasts(q->look,BeachFloat)>=0) {
                    put(s,Paper,p+up(144)-along(g.angle)*289,ry(g.angle),0xFFFFFF,print[8]);
                    if (family && k%2) s.add(BALL,p+along(g.angle)*123,ry(g.angle)*scale(150,123,279),0xBB9B70);
                }
            } else if (i==1 && std::fmod(second+float(k%79),79.f)<5) {
                person(s,who,k+i,p,yaw,ActTuckHair);
            } else if (i==1 && k%4==2) {
                auto* q=person(s,who,k+i,p,yaw,ActWringCloth,BeachTowel);
                if(q) {
                    float lift=550.f+34*std::sin(second*4.5f+index);
                    float h=people_height(q->look)/1.72f;
                    V3 hands=hand(q,p,yaw,-129,lift,123);
                    auto* linen=s.add(CLOTH_,hands,ry(yaw)*scale(258*h,382*h,226),0xFFFFFF,print[5+index%3]);
                    linen->move=yeargl::HANG;
                    linen->loose=.7f;
                    linen->seed=float(index);
                }
            } else person(s,who,k+i,p,yaw,ActSitFloor,i==2 ? BeachKnees : BeachSitBack);
        }
    }
    if (!gear || far>140) return;
    if (!old) {
        V3 p=at(13,-192);
        unsigned swatch=(k>>7)%8;
        for(float x:{-305.f,0.f,305.f}) room::add(room::span(at(x+13,-192),g.angle,244,154,room::Cloth));
        put(s,Rug,p,bed(p,g.angle)*scale(1.46f,1,.985f),0xFFFFFF,print[swatch]);
        if (k%3==0) {
            V3 towel=at(-220,-199)+up(10);
            room::add(room::span(towel,g.angle-.04f,223,200,room::Cloth));
            if (close) put(s,Rug,towel,bed(towel,g.angle-.04f)*scale(.64f,1,1.042f),0xFFFFFF,print[5+index%3]);
        }
    }
    if (k%4==0 || (family && index%5==0)) {
        V3 p=at(0,-705);
        barrier(p,g.angle,750,48);
        room::add(room::span(p,g.angle+east,750,48,room::ScreenPost));
        put(s,Screen,p,bed(p,g.angle),0xFFFFFF,print[2+(k>>4)%2]);
    }
    if (s.wind<.5f && !old && k%3==1) {
        V3 p=at(-578,-235);
        barrier(p,g.angle,5,16);
        room::add(room::span(p,g.angle,5,45,room::ScreenPost));
        put(s,Brolly,p,facing*rz(.105f),paint[(k>>5)%5]);
    }
    if (family) {
        V3 p=at(0,766);
        float growth=std::clamp(age/130,.19f,1.f)*(.52f+.33f*roll(k));
        Model build=k%4==1 ? Mounds : k%4==2 ? Keep : Fort;
        room::add(room::span(p,0,0,growth*297,room::Tower));
        if (far>60) return;
        put(s,build,p,bed(p,g.angle+roll(k+3)*4)*scale(growth));
        put(s,Pail,at(512,275),facing,paint[k%5]);
        put(s,Spade,at(490,385)+up(76),facing*rz(.28f),paint[(k+1)%5]);
    }
    if (far>60) return;
    if (k%3!=0) put(s,Picnic,at(545,-256),ry(g.angle+.18f),paint[(k>>1)%5]);
    if (!close) return;
    for(int j=0;j<(old ? 2 : 4);j++)
        put(s,Shoe,at(-538,float(j)*62-25),ry(g.angle+.16f*std::sin(float(j+index)))*scale(j<2 ? 1.f : .81f),paint[(index+j/2)%5]);
    put(s,Flask,at(460,-433));
    if (k%5==1) put(s,Radio,at(540,-15),facing);
}
#include "city_beach_days.inl"
#include "shore_people.inl" // JOY flats

void dayTrips(Stage& s,beach::Day d,int room) {
    using namespace city;
    for(int j=0;j<24 && room>0;j++) {
        Group g=beach::excursion(plan,j,d.date);
        g.pitch=point(edge_at(g.pitch.v,-24,false));
        g.way.end(g.pitch);
        if (g.count>room) continue;
        room-=g.count;
        why=g.purpose;
        for(int i=0;i<g.count;i++) {
            float t=(d.hour-g.arrive)*beach::hourSeconds-.94f*i;
            float end=(d.hour-g.pack)*beach::hourSeconds-.94f*i;
            if (t<0 || end*g.pace>=g.way.length) continue;
            if (retreat>=0) {
                beach::Visitor w{};
                w.phase=beach::Leaving;
                w.metres=std::max(0.f,retreat-i*.74f)*2.92f+std::max(0.f,end*g.pace)+std::max(0.f,g.way.length-t*g.pace);
                if (w.metres>=g.way.length) continue;
                w.p=g.way.walk(g.way.length-w.metres,w.yaw);
                w.yaw+=kPi;w.since=retreat;
                journey(s,g,i,w,true);
                continue;
            }
            if (t*g.pace<g.way.length || end>=0) {
                beach::Visitor w={};
                w.phase=end>=0 ? beach::Leaving : beach::Arriving;
                w.metres=(end>=0 ? end : t)*g.pace;
                w.p=g.way.walk(end>=0 ? g.way.length-w.metres : w.metres,w.yaw);
                if (end>=0) w.yaw+=kPi;
                w.since=w.metres/g.pace;
                journey(s,g,i,w,false);
                continue;
            }
            if(j>=4) {
                float r=t*.143f+float(g.seed%17);
                float v=g.pitch.v+1.47f*std::sin(r)+.36f*i;
                V3 p=shore({beach::wall(v)+19.1f,v},13.f+28*i+float(g.seed%37));
                float yaw=std::cos(r)<0 ? kPi : 0;
                if (p.y<water(p) || beach::clearance(point(p))<.51f) {
                    v=g.pitch.v+.38f*i;
                    p=shore({beach::wall(v)+18.9f,v},8.f+31*i);
                    if (p.y<water(p) || beach::clearance(point(p))<.4f) {
                        auto* prior=feet::was.find(g.seed+i);
                        if(!prior || !prior->shown) continue;
                        p=prior->p;
                    }
                }
                // Keep the outside path clear of the landward hollows by the posts.
                p=passBy(g.seed+i,p,yaw,false,true);
                person(s,kind(g,i),g.seed+i,p,yaw,ActWalk,BeachNone,t*.96f);
                continue;
            }
            float phase=t*.44f+float(j*3);
            UV a=g.pitch+UV{-.45f*float(i%2),.36f*(i-1.5f)};
            if (g.stair!=1) a.v+=.23f*std::sin(phase);
            bool digging=i==2 && j%3!=0;
            bool dipping=i!=1 && !digging;
            V3 p=dipping ? paddle(a,i>1 ? 29.f : 67.f) : shore(a,i>1 ? 45.f : 13.f);
            p=passBy(g.seed+i,p,east,false,true,digging ? 225.f : 120.f,dipping ? 96.f : 0.f,digging ? 1.2f*M_+46 : 0.f);
            bool splash=dipping && (std::fmod(t,18.f)<2.7f || gap(lara,p)<875);
            person(s,kind(g,i),g.seed+i,p,i%2 ? 2.65f : .52f,digging ? ActKneel : splash ? ActLaugh : ActStand,
                   digging ? BeachScoop : splash ? BeachSplash : i==1 ? BeachShade : BeachPaddle);
            if (digging && p.y>water(p)+20) {
                V3 site=land(p+along(.52f)*339);
                auto mound=room::span(site,0,0,152,room::Tower);
                if(site.y>water(site)+6 && room::clear(mound,1.2f*M_)) {
                    room::add(mound);
                    put(s,Pail,land(p-V3{123,0,32}),{},paint[j%5]);
                    float rise=std::clamp((site.y-water(site))/92,.08f,.76f);
                    put(s,Fort,site,bed(site,east)*scale(.51f,rise,.51f));
                }
            }
        }
    }
}
// The nights of the sea sparkle bring people down to the water in the dark: grown-ups who stand and look, one who
// stirs it with a hand, two who go along the edge and leave a shining track. Nobody has a torch.
void sparkle(Stage& s) {
    using namespace city;
    static int kept=-1; static float thick=0;
    const int evening=seaglow::evening_of(s.day,s.hour); if (evening!=kept) { kept=evening; thick=seaglow::bred(evening); }
    const float since=s.hour<12 ? s.hour+24 : s.hour;
    if (since<21.7f || since>26.6f || seaglow::now()<.22f || (thick<.45f && seaglow::forced.load()<.45f)) return;
    fine=false;
    struct Spot { float v; int n, how; };                       // how: 0 look, 1 one of them stirs the water, 2 one stands in it
    static constexpr Spot spots[]={{37.4f,2,0},{43.2f,3,1},{48.6f,1,0},{58.9f,2,2},{64.3f,4,0},{70.1f,2,1}};
    static const char* const folk[]={"woman","man","youngwoman","youngman","oldwoman","oldman"};
    int k=0;
    for (const auto& at : spots) for (int i=0;i<at.n;++i,++k) {
        const uint32_t seed=13620+k; const bool stir=at.how==1 && i==0, stands=at.how==2 && i==0;
        why=stir ? "Look, it lights up when you touch it!" : stands ? "It's all round my feet. Like standing in stars." : k%3==1 ? "It only comes on nights like this. No moon and a warm sea." : "We came down to see the sea sparkle.";
        const UV a{beach::wall(at.v)+20.f,at.v+.42f*(i-.5f*(at.n-1))};
        V3 p=stands ? paddle(a,62.f) : shore(a,stir ? 9.f : 26.f+31.f*float((k*7)%3));
        p=passBy(seed,p,east,false,true,stir ? 200.f : 120.f,stands ? 96.f : 0.f);
        const float turn=east+.34f*std::sin(float(seed)*2.1f);
        const char* who=folk[at.n==2 ? (k%2 ? i : 2+i) : at.n==1 ? 5 : (seed+i)%6];
        person(s,who,seed,p,turn,stir ? ActKneel : i==1 && k%2 ? ActPoint : i==2 ? ActTalk : ActStand,stir ? BeachScoop : stands ? BeachPaddle : BeachNone);
    }
    // two along the edge, slowly, there and back
    why="We've walked the whole beach. You can see where we've been.";
    for (int i=0;i<2;++i) {
        const float way=34.f, r=std::fmod(second*.021f,2.f), v=38.f+way*(r<1 ? r : 2-r)+.31f*i, yaw=r<1 ? 0.f : kPi;
        V3 p=shore({beach::wall(v)+20.f,v},4.f+38.f*float(i)); p=passBy(13640+i,p,yaw,false,true,120.f,40.f);
        person(s,i ? "youngman" : "youngwoman",13640+i,p,yaw,ActWalk,BeachNone,second*.021f*way*2.36f);
    }
}
void show(Stage& s) {
    if (s.b) return;
    if (s.far_(345,65)>155) {
        if (report.n || report.walls) { report.n=report.crossing=report.walls=0; beach::publish(report); }
        return;
    }
    if (planned!=s.day) { plan.make(s.day,stops); planned=s.day; }
    city::origin(origin);
    report.n=report.crossing=report.walls=0;
    her=beach::eye(); lara={her.x,her.y,her.z};
    feet::begin(s);
    seaglow::step(s.day,s.hour,s.wind,s.rain);
    follow_sea();
    second=float(std::fmod(s.t,12000.));
    beach::Day d{s.day,s.hour,s.warm,s.rain,s.wind,s.week>4 || year::holiday(s.day) || !year::school(s.day)};
    int total=beach::capacity(d);
    if (s.day==236 && s.between(10.f,16.f)) total=std::max(0,total-6);
    fine=total>=40;
    left=total;
    flying={-1e6f,0,0};
    room::reset();
    lowWater(s); // JOY flats
    regulars(s,d);
    int places=std::max(0,total-report.n);
    static beach::Day lastDay{};
    static int fairCount=0;
    static double rainAt=-1000;
    retreat=-1;
    if (places) {
        lastDay=d; fairCount=places; rainAt=-1000;
    } else if (s.rain>.09f && fairCount && d.date==lastDay.date && std::abs(d.hour-lastDay.hour)<.65f) {
        if (rainAt<0 && std::abs(d.hour-lastDay.hour)<.04f) rainAt=s.t;
        if (rainAt>=0 && s.t>=rainAt && s.t-rainAt<84) {
            retreat=float(s.t-rainAt);
            d=lastDay; places=fairCount;
        }
    }
    if (places && s.between(8.5f,19.f)) {
        waiting=0;
        for (int i=0;i<plan.n && plan.group[i].first<places;++i) camp(s,plan.group[i],i,d,places,retreat>=0);
        room::party=-2;
        for(int i=0;i<waiting;i++) {
            const auto& a=later[i];
            why=a.g->purpose;
            journey(s,*a.g,a.member,a.w,retreat>=0);
        }
        dayTrips(s,d,places-plan.people);
        s.noise("child_call",s.at(341,45),6,.75f,131);
        s.noise("ices",s.at(stops.counter.u,stops.counter.v),45,1,133);
    }
    sparkle(s);
    gulls(s);
    beach::publish(report);
}
}