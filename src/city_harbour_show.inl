// The two crews and the Saturday players. Render-thread peers of rides::passengers.
#include "city_moments.h"
#include "rescue.h" // JOY rescue
#include "boat_near.h" // JOY boat
#include "seaplane.h" // JOY seaplane
#include "city_people.h"
#include "city_physics.h"
#include "city_beach.h"
namespace trmod { namespace moments {
namespace {
constexpr float metre=434, block=1024, pi=3.14159265f;
enum Object { RescueBoat, Crabber, Doors, Way, Carriage, Fish, Derrick, Wire, Hook, Badge, Gull, High, Low, Fin, Stage, Objects };
struct Stock {
    int mesh[Objects]={};
    unsigned looks[12]={};
    bool ready=false, slip=false;
    void load() {
        if (ready || !city::people_ready()) return;
        const char* keys[]={"wow_rescue","fish_crabber","wow_leaf","wow_way","wow_carriage","wow_fish",
            "wow_winch","wow_wire","wow_hook","wow_badge","wow_gull0","wow_gull1","wow_gull2","wow_porpoise","wow_stage"};
        static_assert(sizeof(keys)/sizeof(*keys)==Objects);
        for (int i=0;i<Objects;++i) mesh[i]=city::prop(keys[i]);
        for (int i=0;i<12;++i) looks[i]=city::people_look(i<5 ? "docker" : i<9 ? "busker" : "woman",32112+i*61);
        slip=city::prop("bq_slip")>=0;
        ready=true;
    }
} stock;
float ramp(float t,float start,float end) { return year::ease((t-start)/(end-start)); }
struct Place { float x,y,z; };
Place spot(float u,float v,float m=0) { return {u*block,m*metre,v*block}; }
Place local(Place p,float yaw,float x,float y,float z=0) {
    return {p.x+metre*(x*cosf(yaw)-z*sinf(yaw)),p.y+y*metre,p.z+metre*(x*sinf(yaw)+z*cosf(yaw))};
}
struct Cast {
    std::vector<city::Moving>& items;
    std::vector<city::Person>& folk;
    float u,v,sec;
    void put(int what,Place p,float yaw=0,float pitch=0,float size=1,unsigned color=~0u) {
        if (stock.mesh[what]<0 || size<.001f) return;
        const float s=sinf(-yaw*.5f), c=cosf(yaw*.5f), h=sinf(pitch*.5f), k=cosf(pitch*.5f);
        items.push_back({{p.x,p.y,p.z},{s*h,s*k,c*h,c*k},unsigned(stock.mesh[what]),color,0,0,size});
    }
    void actor(int who,Place p,float yaw,city::Act act,float walked=0,city::Beach beach=city::BeachNone) {
        if (folk.size()>=city::kPeople) return;
        city::Person a{};
        a.look=uint16_t(stock.looks[who]);
        auto& b=a.now;
        b.p[0]=p.x; b.p[1]=p.y; b.p[2]=p.z; b.yaw=yaw;
        b.since=sec+who*.73f; b.walked=walked;
        b.beach=uint8_t(beach);
        a.before=b.act=uint8_t(act); a.was=b;
        folk.push_back(a);
    }
};
#include "seaplane_load.inl" // JOY seaplane
struct Key { float t,u,v; };
// Cubic Hermite course with shared velocities. A stationary key at each
// berth gives the boat time to settle against the fenders.
template<size_t N> Place course(const Key (&k)[N],float t) {
    int i=0;
    while (i+2<int(N) && t>k[i+1].t) ++i;
    auto a=k[i], b=k[i+1], last=k[i ? i-1 : i], next=k[i+2<int(N) ? i+2 : i+1];
    float dt=b.t-a.t, f=(std::max)(0.f,(std::min)(1.f,(t-a.t)/dt));
    float s=f*f*(3-2*f), m=dt*f*(1-f)*(1-f)/(b.t-last.t), n=dt*f*f*(f-1)/(next.t-a.t);
    Place p=spot(a.u+s*(b.u-a.u)+m*(b.u-last.u)+n*(next.u-a.u),
                a.v+s*(b.v-a.v)+m*(b.v-last.v)+n*(next.v-a.v));
    p.y=tide::sea(p.x,p.z);
    return p;
}
template<size_t N> Hull sail(const Key (&k)[N],float t,float sec) {
    Place p=course(k,t), a=course(k,t-.075f), b=course(k,t+.075f);
    const float dx=b.x-a.x, dz=b.z-a.z;
    return {p.x,p.y+35+33*sinf(sec*1.5f),p.z,atan2f(dz,dx),(std::min)(1.f,hypotf(dx,dz)/390.f)};
}
#include "rescue_quay.inl" // JOY rescue
void launch(Cast& c,float t) {
    if (fabsf(c.v-122)>90 || c.u>478 || stock.mesh[RescueBoat]<0) return;
    const Place gate=spot(345.195f,124.65f);
    const float a=-pi*.05f;
    float open=(t>=-1 || (scene.show==Rescue && t<0)) && t<166 ? ramp(t,4,10) : (scene.hour>=5 && scene.hour<18 ? 1.f : 0.f);
    if (scene.day>=0 && (scene.day+2)%7==6 && scene.hour>=9.3f && scene.hour<9.5f) open=0;
    const auto rescueNow=rescue::read(); // JOY rescue
    if (rescueNow.on) { open=1; t=shown.drill=-10; } // JOY rescue
    for (int sign : {-1,1}) {
        Place hinge=local(gate,a,.21f,0,sign*2.79f);
        c.put(Doors,hinge,a-sign*(1-open)*pi*.5f);
        if (!stock.slip && sign==1) for (int i=0;i<5;++i) c.put(Way,local(gate,a,6.8f*i,-1.26f*i,0));
    }
    const float down=ramp(t,12,21), back=ramp(t,119,153);
    float trail=-5.8f+42.6f*(down-back);
    float pitch=-.183f*ramp(trail,-3,3);
    Place cradle=local(gate,a,trail,1.46f-.1853f*(std::max)(0.f,trail));
    c.put(Carriage,cradle,a,pitch);
    if (rescueNow.on) { fortyTwo(c,rescueNow); return; } // JOY rescue
    Place at=cradle;
    float yaw=a;
    if (t>=20 && t<120) {
        static constexpr Key tour[]={{20,360.6f,122.2f},{30,384,118.5f},{46,417,111},{61,433,126},
            {77,416,141},{97,380,135},{111,368,121},{120,360.6f,122.2f}};
        Hull h=sail(tour,t,c.sec);
        // Swing stern first on recovery, then come up bow out.
        const float turn=pi*ramp(t,105,116);
        const float gap=h.yaw+turn-a;
        const float release=ramp(t,20,21.25f)*(1-ramp(t,118,120));
        yaw=a+release*atan2f(sinf(gap),cosf(gap));
        float join=ramp(t,20,23)*(1-ramp(t,116,120));
        at={cradle.x+release*(h.x-cradle.x),cradle.y+join*(h.y-cradle.y),
            cradle.z+release*(h.z-cradle.z)};
        h.x=at.x; h.y=at.y; h.z=at.z; h.yaw=yaw-turn;
        pitch=pitch*(1-join)+.035f*sinf(c.sec*2)*join;
        boat::nearBoat.avoid(at.x,at.z,7); h.x=at.x; h.z=at.z; // JOY boat
        shown.launch=h;
        shown.launch.wake*=1-ramp(t,108,118);
    } else shown.launch={at.x,at.y,at.z,yaw,t<20 ? ramp(t,17,20) : 0.f};
    if (stock.mesh[RescueBoat]>=0) c.put(RescueBoat,at,yaw,pitch,.82f);
    if (t>0 && t<166 && fabsf(c.u-348)<51 && fabsf(c.v-123)<43)
        for (int i=0;i<3;++i) {
            float run=(std::max)(0.f,(std::min)(1.f,(t-.3f*i)/5)), go=ramp(t,155,160);
            Place q=local(gate,a,-.46f-.34f*i,0,(i==1 ? 1.f : -1.f)*(6.6f+i*.79f+12*(1-run+go)));
            q.x-=metre*(1-run+go)*3;
            q.y=cityphys::ground(q.x,700,q.z);
            if (q.y>-550 && go<1) c.actor(i,q,run<1 ? (i==1 ? pi : 0.f) : go>0 ? (i==1 ? 0.f : pi) : 1.73f,
                run<1 || go>0 ? city::ActRun : city::ActLookRound,(run+go)*12.37f);
        }
}
void fishing(Cast& c,float t) {
    if (c.v<44 || c.u<290) return;
    Place quay=spot(348.32f,143.52f);
    c.put(Derrick,quay);
    if (t<0 || t>280) return;
    static constexpr Key path[]={{0,456,191},{19,427,178},{31,412,163},{58,382,142},
                                {77,359,139},{86,352,141},{94,350.1f,143.5f},{98,350.1f,144}};
    Hull h=sail(path,t,c.sec);
    h.yaw+=(pi*.5f-h.yaw)*ramp(t,89,97);
    if (t>97) h.yaw=pi*.5f;
    if (t>176) {
        static constexpr Key leave[]={{176,350.1f,144},{183,350.45f,146},{192,355,151},
            {219,393,155},{242,421,167},{280,496,201}};
        h=sail(leave,t,c.sec);
    }
    boat::nearBoat.avoid(h.x,h.z,8); // JOY boat
    shown.boat=h;
    Place p={h.x,h.y,h.z};
    c.put(Crabber,p,h.yaw,0,1,0xff623715u);
    c.put(Badge,local(p,h.yaw,-.4f,4.54f),h.yaw);
    if (fabsf(c.u-h.x/block)<55 && fabsf(c.v-h.z/block)<55)
        c.actor(3,local(p,h.yaw,-1.12f,.34f,-.55f),-h.yaw,city::ActWait);
    if (t<123 && fabsf(c.u-h.x/block)<145 && fabsf(c.v-h.z/block)<145) {
        const float depart=ramp(t,97,123);
        for (int i=0;i<40;++i) {
            float r=3.6f+float(i*19%29)*.54f, phase=i*2.4f+float(i%3==1 ? -1 : 1)*c.sec*6.4f/r;
            Place q=local(p,h.yaw,r*cosf(phase)-6+depart*depart*130,
                    5.5f+1.9f*sinf(phase*1.33f+i)+i%7+depart*36,r*sinf(phase));
            const float wing=sinf(c.sec*13+i*4.32f)*sinf(phase);
            boat::nearBoat.avoid(q.x,q.z,2,&q.y); // JOY boat
            c.put(wing>.43f ? High : wing<-.43f ? Low : Gull,q,h.yaw+phase+(i%3==1 ? -1 : 1)*pi*.5f);
        }
    }
    if (t<90 || t>176 || c.u>422) return;
    if (t<160) c.actor(4,local(quay,0,-.86f,0),pi*.5f,city::ActWait,0,t<96 ? city::BeachNone : city::BeachHoist);
    const float age=(std::max)(0.f,t-96);
    for (int i=0;i<4;++i) {
        float s=age-i*16.f;
        if (s<0) continue;
        float end=1.34f+.043f*sinf(i*2.2f);
        float x=3.75f+(end-3.75f)*ramp(s,6,10);
        float y=(h.y/metre+.37f)*(1-ramp(s,0,6))+1.24f*ramp(s,0,6)*(1-ramp(s,10,14))+.26f*i*ramp(s,10,14);
        Place box=local(quay,0,x,y);
        c.put(Fish,box);
        if (s<16) {
            float lift=ramp(s,14,16)*2.8f;
            c.put(Hook,local(box,0,0,lift));
            c.put(Wire,local(quay,0,x,4.39f),0,0,3.38f-y-lift);
        }
    }
}
// Neighbours come down the same stair landings as the daytime visitors.
// Those at the rail arrive from along the open strip behind the coping.
void spectators(Cast& c) {
    if (scene.day!=241 || c.v>110 || c.u>395 || scene.hour<21+1/6.f) return;
    const float t=scene.rockets<0 ? (scene.hour-21.5f)*beach::hourSeconds : scene.rockets;
    if (t>154) return;
    for (int i=0;i<24;++i) {
        const int row=i/8, bay=i%8;
        float v=row==0 ? 26.f : row==1 ? 44.f : 58.f;
        float toe=row==0 ? 7.38f : row==1 ? 6.58f : 5.56f;
        float u=beach::wall(v), slope=(beach::wall(v+2)-beach::wall(v-2))*.25f;
        const auto at=[&](float x,float z) {
            float k=1/sqrtf(1+slope*slope);
            return beach::UV{u+k*(x+z*slope),v+k*(z-x*slope)};
        };
        const float sign=bay%2 ? 1.f : -1.f;
        bool rail=bay>=4;
        for (int j=0;j<(i%3==2 ? 2 : 3) && c.folk.size()<city::kPeople;++j) {
            int seed=3*i+j;
            float side=sign*(1.84f+(bay/2%2)*1.78f+.395f*j);
            float depth=rail ? -.47f-.09f*sinf(seed*4.f) : 3.1f+1.4f*sinf(seed*.43f)+.9f*(bay/2);
            beach::Path w{};
            w.add(at(-3.6f,0));
            w.add(at(-.86f,0));
            if (!rail) { w.add(at(0,0)); w.add(at(toe,0)); w.add(at(toe,side)); }
            else w.add(at(-.86f,side));
            w.add(at(depth,side));
            float arrive=t+60-(i*5%8)*4.4f-j*1.24f-row*.85f;
            float leave=t-81-(i*7%8)*3.5f-j*1.37f;
            float m=leave>0 ? w.length-leave*1.32f : arrive*1.32f;
            if (m<0) continue;
            bool walking=m<w.length;
            float yaw=0;
            auto point=w.walk(m,yaw);
            if (fabsf(c.v-point.v)>51 || fabsf(c.u-point.u)>53) continue;
            Place p=spot(point.u,point.v);
            bool sand=!rail && m>=w.at[3];
            p.y=cityphys::ground(p.x,sand ? -1300.f : 870.f,p.z);
            if (p.y<tide::sea(p.x,p.z) || (sand && p.y>-1120)) continue;
            bool child=j==2 && i%3==0;
            const char* who=child ? (i%2 ? "girl" : "boy") : seed%2 ? "woman" : "man";
            city::Person person{};
            person.look=uint16_t(city::people_look(who,40123+seed*79));
            auto& b=person.now;
            b.p[0]=p.x; b.p[1]=p.y; b.p[2]=p.z;
            b.yaw=walking ? yaw+(leave>0 ? pi : 0.f) : atan2f(barge-point.u,74-point.v);
            float phase=fmodf(c.sec+seed*2.68f,13.f);
            bool watching=t>0 && t<80;
            city::Act act=walking ? city::ActWalk : !watching ? city::ActWait :
                phase<2 && !child ? city::ActPoint : phase>11 && !child ? city::ActClap : city::ActLookUp;
            if (!walking && watching && !child) {               // some only look, some throw up their arms
                if (phase>11 && seed%3==1) { act=city::ActWait; b.beach=city::BeachCheer; }
                else if (phase>=2 && phase<=11 && seed%3==0) { act=city::ActWait; b.beach=city::BeachGaze; }
            }
            b.since=phase; b.walked=leave>0 ? w.length-m : m;
            if (!walking && watching) {
                b.flags=city::PersonLooks;
                b.look[0]=barge*block; b.look[1]=141*metre; b.look[2]=74*block;
            }
            person.before=b.act=uint8_t(act); person.was=b;
            c.folk.push_back(person);
        }
    }
}
void play(const city::View& view,float x,float z,kit::V3 feet,std::vector<city::Moving>& items,std::vector<city::Person>& folk) {
    scene.frame(view);
    Cast c{items,folk,x/block,z/block,float(fmod(view.seconds,3600.))};
    shown={};
    shown.at=scene.at; shown.wave=scene.wave; shown.drill=scene.rescue; shown.dawn=scene.boat;
    shown.lamps=scene.lamps; shown.rocket=scene.rockets; shown.pod=scene.porpoise; shown.sec=c.sec;
    shown.band=scene.music; shown.rides=scene.summer && view.hour>=10 && view.hour<23.5f;
    shown.bell=hypotf(feet.x-452*block,feet.z-96*block)<2.1f*metre;
    shown.fog=view.fog; shown.plankton=scene.plankton;
    if (c.u>244 && c.v<241 && c.v>-89) {
        stock.load();
        if (stock.ready) {
            spectators(c);
            load_seaplane(c); // JOY seaplane
            launch(c,scene.rescue);
            fishing(c,scene.boat);
            if (scene.music && fabsf(c.u-410)<72 && fabsf(c.v-82)<62) {
                const auto stage=spot(410.92f,81.96f,1.1f);
                c.put(Stage,stage,-.06981f);
                for (int i=-1;i<=1;++i) {
                    Place pos=local(stage,-.06981f,i ? -.07f : .03f,.18f,i*1.14f);
                    c.actor(6+i,pos,-1.501f+i*.13f,
                            i<0 ? city::ActGuitar : i==0 ? city::ActTalk : city::ActBusk);
                }
            }
            if (scene.porpoise>=0 && scene.porpoise<24 && c.u>355 && c.v<140) for (int i=0;i<4;++i) {
                float time=scene.porpoise-1.6f-.7f*i, cycle=6.28f*time/(4.1f+.15f*i);
                float y=-6.42f+.74f*cosf(cycle);
                if (time>0 && y>-6.28f) c.put(Fin,spot(443+.85f*i+time*.22f,71+1.16f*time+1.7f*i,y+tide::now()),1.38f,-.49f*sinf(cycle),1.12f);
            }
        }
    }
    const std::lock_guard<std::mutex> hold(guard);
    heard=shown;
}
}
} }
