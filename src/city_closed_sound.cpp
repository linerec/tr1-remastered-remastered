#include "city_closed_sound.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace trmod { namespace city { namespace closed {
namespace {
struct Space {
    float bed, tail, wet, bright, first;
};
// Gain, decay to -60 dB, late return, top of tail, first reflection (ms). Indexed from Walk.
constexpr Space spaces[] = {
    {.149f,2.83f,.29f,2130,14}, // walk
    {.123f,2.12f,.27f,2360,17}, // halt
    {.132f,3.67f,.38f,1950,26}, // shed
    {.117f,5.38f,.47f,1520,31}, // storm
    {.125f, .29f,.04f,1300, 5}, // coats
    {.144f, .72f,.11f,2140, 8}, // clerk
    {.119f,2.29f,.23f,2110,18}, // wait
    {.132f,3.22f,.36f,1750,21}, // throat
    {.123f,4.73f,.43f,1720,29}, // bath
    {.115f,3.86f,.33f,1930,19}, // shaft
    {.187f,2.67f,.31f,1890,12}, // river
    {.112f, .52f,.09f,1810, 6}, // shelter
    {.120f, .93f,.12f,2080,11}, // home
    {}, {},                       // park and museum use the surface
    {.134f,1.14f,.19f,2730, 7}, // cable
    {.128f,1.77f,.21f,1440,10}, // pits
    {.148f,3.93f,.38f,1900,15}, // drain
    {.124f, .84f,.14f,1240, 4}, // hypocaust
    {.143f,2.56f,.29f,2310,16}  // lock
};
static_assert(sizeof spaces/sizeof *spaces==Lock-Walk+1);
struct Colour { const char *low,*high,*far[3]; };
constexpr Colour colours[] = {
    {"ud_walk","ud_draught",{"ud_bolt","ud_wire","ud_flue"}},
    {"ud_halt","ud_canopy",{"ud_porcelain","ud_drainpipe","ud_bolt"}},
    {"ud_shed","ud_girders",{"ud_chain","ud_wire","ud_bolt"}},
    {"ud_storm","ud_fall",{"ud_drainpipe","ud_chain","ud_flue"}},
    {"ud_coats","ud_hook",{"ud_wire","ud_bolt","ud_drainpipe"}},
    {"ud_clerk","ud_grille",{"ud_porcelain","ud_bolt","ud_flue"}},
    {"ud_wait","ud_tiles",{"ud_drainpipe","ud_porcelain","ud_wire"}},
    {"ud_throat","ud_scales",{"ud_bolt","ud_flue","ud_chain"}},
    {"ud_bath","ud_green",{"ud_porcelain","ud_drainpipe","ud_chain"}},
    {"ud_shaft","ud_blade",{"ud_wire","ud_flue","ud_gull"}},
    {"ud_river","ud_jet",{"ud_chain","ud_drainpipe","ud_bolt"}},
    {"ud_shelter","ud_stove",{"ud_porcelain","ud_flue","ud_bolt"}},
    {"ud_home","ud_roots",{"ud_gull","ud_wire","ud_drainpipe"}},
    {}, {},
    {"ud_cable","ud_relay",{"ud_wire","ud_porcelain","ud_bolt"}},
    {"ud_pits","ud_ash",{"ud_flue","ud_chain","ud_bolt"}},
    {"ud_drain","ud_bore",{"ud_drainpipe","ud_flue","ud_bolt"}},
    {"ud_hypo","ud_kiln",{"ud_porcelain","ud_flue","ud_drainpipe"}},
    {"ud_lock","ud_pressure",{"ud_chain","ud_drainpipe","ud_wire"}}
};
static_assert(sizeof colours/sizeof *colours==Lock-Walk+1);
float unit(float v) { return std::clamp(v,0.f,1.f); }
float distance(Point a,Point b) {
    const float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;
    return std::sqrt(x*x+y*y+z*z);
}
bool is(const char* a,const char* b) { return !std::strcmp(a,b); }
void reflections(citymix::Room& r,const Space& a) {
    r.wet=a.wet; r.tail=a.tail; r.bright=a.bright; r.cut=a.bright*1.76f;
    constexpr float path[]={1,1.53f,2.16f,3.01f,4.41f,5.17f,6.87f,8.19f};
    for (int j=0;j<citymix::kTaps;++j)
        r.tap[j]={a.first*.001f*path[j],(.83f-.071f*j)*a.wet,(j%2?1:-1)*(.86f-.061f*j)};
}
const char* floor_sound(const Story& s,const Listener& a) {
    const auto p=s.in.her;
    const float x=p.x,y=p.y,z=p.z;
    if (a.wet) return "kc_foot_wade";
    switch (s.in.here) {
    case Cable: return y<.2f && x>0?"ud_shards":"ud_grid";
    case Hypo: return "ud_dust";
    case Pits: return x>8?"ud_ballast":"ud_dust";
    case Drain: return y>3?"ud_grid":"ud_wet";
    case Lock: return y>4?"ud_grid":"ud_wet";
    case Walk:
        if (z<-9.99f && std::fabs(std::remainder(x+19.14f,12.f))<1.13f) return "ud_wet";
        if (z<-10.5f) return "ud_ballast";
        return x<-27 && z>-10?"kc_foot_dry":"kc_foot_brick";
    case Halt:
        if (y>1) return x>14?"kc_foot_plank":"ud_grid";
        for (float u:{-22.f,-8.f,6.f,21.f})
            if (std::fabs(x-u)<1.73f && std::fabs(z+11.57f)<.53f) return "ud_wet";
        break;
    case Shed:
        return y>.32f || std::hypot(x,z+24.35f)<7.15f?"ud_grid":"kc_foot_brick";
    case Storm:
        if (std::fabs(z+20.35f)<11.5f && y+.025f<a.water) return "kc_foot_wade";
        return y< -7.5f?"kc_foot_brick":"ud_grid";
    case Coats:
        if (!s.saved.has(Left) && (s.saved.pass>1 || (std::fabs(x-6.17f)<1.3f && z<-13.7f)))
            return "ud_wet";
        break;
    case Clerk: return z<-13.6f?"kc_foot_plank":"kc_foot_dry";
    case Wait:
        for (int j=-30;j<31;j+=4)
            if (std::fabs(x-j-.24f)<1.62f && std::fabs(z+13.91f-std::sin(float(j)))<.68f)
                return "ud_wet";
        break;
    case Throat: return std::fabs(z+14)<.6f?"kc_foot_plank":"ud_wet";
    case Bath:
        if (x>=-1 && x<=9 && z>=-30.35f && z<=-8.75f && y+.02f<(z<-20.53f?a.pool:a.water))
            return "kc_foot_mosaic";
        if (x<-5 && z>-23 && z<-16) return "kc_foot_plank";
        break;
    case Shaft: return y>=26 || std::hypot(x,z+13.5f)<10.5f?"ud_grid":"kc_foot_brick";
    case River:
        if (x>=-20 && x<=17.78f && std::fabs(z+5.35f)<4.9f)
            return y+.015f<a.water?"kc_foot_wade":"ud_wet";
        return "kc_foot_brick";
    case Shelter: return "kc_foot_brick";
    case Home: if (z<-10.85f || y>.2f) return "kc_foot_plank"; break;
    default: break;
    }
    return "kc_foot_dry";
}
}

float Sound::random() {
    seed=seed*1664525u+1013904223u;
    return float(seed>>8)/16777216;
}
void Sound::cue(const char* name,Point p,float gain) {
    if (waiting<12) pending[waiting++]={name,p,gain};
}
void Sound::cues(const Output& out) {
    for (int i=0;i<out.sounds;++i) cue(out.cues[i].name,out.cues[i].p,out.cues[i].gain);
}
void Sound::event(const Story& s) {
    const auto& far=colours[s.in.here-Walk].far;
    int i=int(random()*3);
    if (lastFar && is(far[i],lastFar)) i=(i+1+int(random()*2))%3;
    lastFar=far[i];
    Point p=s.in.her;
    p.x+=(p.x>0?-1:1)*(9+random()*13);
    p.y+=1+random()*2;
    cue(far[i],p,.18f+.07f*random());
}

void Sound::step(const Story& s,const Listener& a,citymix::Scene& mix,const citymix::Bank& bank) {
    const Room r=s.in.here;
    if (r<High || r>Lock || r==Park || r==Museum) { *this=Sound(); return; }
    const bool changed=r!=previous, alone=s.failing || s.breath;
    const bool quiet=s.in.quiet;
    const auto ear=a.ear, her=s.in.her;
    const float sn=std::sin(a.yaw),cs=std::cos(a.yaw);
    const auto place=[&](citymix::Play& q,Point p,float reach) {
        const float d=distance(p,ear),x=p.x-ear.x,z=p.z-ear.z;
        // Room z is reflected relative to the street.
        q.side=.93f*(z*sn-x*cs)/(.72f+d);
        q.ahead=(x*sn+z*cs)/(.72f+d);
        return reach/(std::max)(d,reach);
    };
    if (lower!=mix.deep) {
        for (auto& v:active) if (v.play.flags&citymix::Lower) v={};
        for (auto& l:layers) if (l.play.flags&citymix::Lower) l={};
        lower=mix.deep;
    }
    if (changed) {
        seed^=unsigned(s.ticks)*2246822519u+unsigned(r)*104729u;
        before=a; man=a.inspector; feet=her;
        walked=climbed=0; rest=0;
        previous=r;
        next=(std::max)(next,int(hz*(8+12*random())));
    }
    const bool moving=std::fabs(a.crane-before.crane)+std::fabs(a.trolley-before.trolley)>.00001f;
    const bool turning=std::fabs(a.table-before.table)>.00001f;
    if (!alone && r>=Walk) {
        if (before.submerged && !a.submerged) cue("ud_gasp",her,.49f+.38f*(1-before.air));
        if (a.climbing) {
            climbed+=std::fabs(her.y-feet.y);
            if (climbed>.36f) { climbed=0; cue("ud_rung",her,.42f); }
        } else climbed=0;
        if (a.attached && !before.attached) cue(r==Shed?"ud_chain":"ud_wire",her,.41f);
        if (!quiet && a.man && r==Throat) {
            // The rail takes him down. Lamps return on tick 13 and he sits on
            // tick 60 of the last rest (beasts_inspector.inl).
            if (a.round>before.round) rest=1;
            else if (rest>0) {
                if (rest==13) cue("bt_return_light",a.inspector,.33f);
                if (rest==60 && a.round==3) cue("bt_sit",a.inspector,.54f);
                rest=rest==134?0:rest+1;
            }
            if (before.man && a.round<3 && !rest) walked+=distance(a.inspector,man);
            if (walked>1.14f) { walked=0; cue("bt_stride",a.inspector,.65f); }
        }
        if (a.threat && !before.threat) warn();
        if (r==Wait && s.phase==Waiting && s.until==2*hz) warn();
    }
    before=a; feet=her; man=a.inspector;
    hush+=((!quiet && thin>0?.24f:1.f)-hush)*(thin>0?.18f:.053f);
    if (thin>0) --thin;
    for (auto& l:layers) l.want=0;
    const int story=waiting;
    int foot=-1;
    if (r>=Walk) {
        const auto& space=spaces[r-Walk];
        const auto& colour=colours[r-Walk];
        mix.wind={};
        mix.room={};
        if (!alone) reflections(mix.room,space);
        int n=0;
        const int splash=mix.count?bank.find("hit_water"):-1;
        for (int j=0;!alone && j<mix.count;++j) {
            const auto& p=mix.play[j];
            if (p.bus==citymix::Feet || (p.flags&citymix::Lower)) mix.play[n++]=p;
            else if (splash>=0) {
                const auto& g=bank.groups()[size_t(splash)];
                if (p.clip>=g.first && p.clip<g.first+g.count) mix.play[n++]=p;
            }
        }
        mix.count=n;
        if (!alone && !thin && !s.showing() && --next<=0) {
            event(s);
            next=int(hz*(21+random()*21));
        }
        if (!alone && !a.submerged && !a.climbing && a.foot>0 && waiting<12) {
            foot=waiting;
            cue(floor_sound(s,a),her,.49f*a.foot);
        }
        const auto loop=[&](int index,const char* name,float gain,Point p={},float near_=0,float pitch=1.f) {
            if (alone || gain<=0) return;
            const auto src=mix.find(bank,name);
            if (!src) return;
            const auto& g=src.group();
            auto& l=layers[index];
            auto& q=l.play;
            q.key=0x6c000001u+unsigned(index);
            q.clip=uint16_t(g.first);
            q.bus=citymix::Beds;
            q.flags=uint8_t(g.flags|src.flag);
            q.send=near_>0?.44f:.17f;
            q.cut=near_>0?7800.f:5300.f;
            q.pitch=pitch;
            q.side=index==Detail?.27f:-.13f;
            const float atten=near_>0?place(q,p,near_)*unit((g.reach-distance(p,ear))/(.4f*g.reach)):1.f;
            // Reflected spray, fan and furnace remain audible at the far end.
            const float diffuse=index==Detail?.28f+.72f*atten:atten;
            l.want=gain*g.level*diffuse*(quiet?.45f:1);
        };
        const float level=unit((a.water+7.9f)/11);
        const bool lit=a.lamps && s.lit();
        const float base=space.bed*(lit?1:.74f);
        if (!mix.deep && r<=Home) loop(r,names[r],base);
        else {
            loop(r,colour.low,base*(r==Storm || r==Drain?.86f+.32f*level:1));
            float detail=base*(lit?.93f:.46f);
            Point src{};
            float range=0, pitch=1;
            if (r==Storm) {
                // The fall shortens as the basin fills. Follow the nearer lip of each pair.
                src={ear.x<-9?-10.93f:-7.27f,a.water,ear.z<-20?-29.72f:-10.98f};
                range=15; detail=.29f-.146f*level; pitch=1.12f-.27f*level;
            }
            if (r==Drain) { detail*=.48f+level; pitch=.89f+.18f*level; }
            if (r==Shaft) { detail*=.18f+.98f*a.fan; pitch=.58f+.46f*a.fan; src={0,29,-13.5f}; range=17; }
            if (r==River) detail*=.36f+.89f*unit(a.water);
            if (r==Bath) detail*=.41f+.87f*unit(a.water);
            if (r==Lock) detail*=.29f+.83f*unit(a.water/12);
            if (r==Pits) detail*=.8f+.44f*unit(a.water);
            if (r==Coats && !s.saved.has(Left)) detail*=.45f+.32f*s.saved.pass;
            if (r==Hypo) { src={13,1,-32}; range=10; }
            loop(Detail,colour.high,detail,src,range,pitch);
        }
        if (float x; (r==Walk || (r==Halt && !s.saved.has(Car))) && passing(s.local,s.in.hour,x)) {
            const float dx=std::clamp(ear.x-x,-27.f,27.f);
            loop(Passing,"kc_pass",.71f*unit((93.6f-std::fabs(x))/17),{x+.88f*dx,1,r==Walk?-12.6f:-8.3f},
                 4.6f,1+.044f*std::tanh((ear.x-x)/9));
        }
        if (r==Clerk && (s.atDesk || s.saved.has(Left))) loop(Clocks,"kc_seven",.42f,{0,2.2f,-16.8f},5);
        if (r==Wait && s.phase==Waiting && !quiet)
            loop(Cloth,"kc_wool",.15f*(1-.7f*unit((her.x+18)/42))*(s.in.raised?.49f:1),{her.x,1.4f,-11},4.5f);
        if (r==Cable && a.live) loop(Power,"ud_feed",.31f,{-7,1,-9},8);
        if (r==Shelter && a.record) loop(Power,"ud_spindle",.17f,{-13.6f,1,-2.06f},6);
        if (r==Shed && (turning || moving)) {
            loop(Moving,"ud_slew",.32f,moving?a.chain:Point{0,1,-24.35f},14,moving?1.17f:.79f);
            if (moving) loop(Chain,"ud_load",.31f,a.chain,10);
        }
        if (a.flow>0) loop(Current,"ud_current",.23f*unit(a.flow/1.8f),{},0,.74f+.38f*unit(a.flow/2));
        if (a.submerged) {
            loop(Heart,"ud_heart",.43f,{},0,1.6f-.6f*a.air);
            loop(Air,"ud_bubbles",.41f,{},0,1.2f-.2f*a.air);
        }
        if (a.hiss>0) loop(Fuse,"ud_pressure",a.hiss,a.flare,3,1.54f);
        if (!quiet && a.rats>0) loop(Rats,"ud_rats",.085f*std::sqrt(float(a.rats)),a.pack,5,.76f+.49f*unit(a.rats/25.f));
    }
    for (auto& l:layers) {
        auto& q=l.play;
        if (alone || r==High) q.gain=0;
        else q.gain+=(l.want-q.gain)*(&l==&layers[Passing]?.29f:.097f);
        if (q.gain>.00031f && mix.count<citymix::kPlays) {
            auto& p=mix.play[mix.count++];
            p=q;
            if (&l!=&layers[Heart] && &l!=&layers[Air] && &l!=&layers[Rats]) p.gain*=hush;
        }
        else if (l.want==0) q.gain=0;
    }
    for (auto& v:active) if (v.left>0) {
        if (changed && !(r==Walk && is(v.name,"kc_lock")) && !(r==Coats && is(v.name,"kc_breath"))) v.left=0;
        if (alone && !is(v.name,"kc_breath")) v.left=0;
        if (quiet && (is(v.name,"kc_air") || is(v.name,"kc_echo") || is(v.name,"kc_settle"))) v.left=0;
    }
    for (int i=0;i<waiting;++i) {
        const Cue& c=pending[i];
        if (!c.name || (alone && !is(c.name,"kc_breath"))) continue;
        if (s.staged && r==Halt && is(c.name,"kc_ring")) continue; // the new phone has its own rule
        // At rail_warn hear one pair of wheels hit the points. The whole
        // moving train already plays in sync with the stock above.
        const bool rail=is(c.name,"kc_pass") && r==Walk;
        if (rail && (s.in.hour<6 || s.in.hour>=22)) continue;
        // Fog signal. The report and its reflection travel separately.
        const bool echo=is(c.name,"sg_echo"), bang=is(c.name,"sg_bang");
        const bool squeak=is(c.name,"sg_squeak"), claws=is(c.name,"sg_scrabble");
        if (quiet && (squeak || claws || is(c.name,"bt_snap"))) continue;
        const char* sample=rail?"ud_points":bang || echo?"kc_bang":squeak?"pn_chirp":
            claws?"ud_ballast":is(c.name,"sg_tin")?"ud_slot":c.name;
        auto src=mix.find(bank,sample);
        if (!src && i==foot) src=mix.find(bank,"step_tile");
        if (!src && i==foot) src=mix.find(bank,"step_stone");
        if (!src) continue;
        const auto& g=src.group();
        Voice* slot=nullptr;
        for (auto& v:active) {
            if (v.left<=0 && !slot) slot=&v;
            if (v.left>0 && is(v.name,c.name) && (is(c.name,"kc_needle") || is(c.name,"kc_air"))) {
                slot=&v;
                break;
            }
        }
        if (!slot) continue;
        auto& v=*slot;
        v=Voice();
        v.name=c.name; v.at=c.p; v.level=c.gain*g.level;
        v.incident=i>=story && i!=foot;
        auto& q=v.play;
        q.key=0x6d000000u|(++serial&0xffffff);
        q.flags=src.flag;
        auto& prev=last[src.id%128];
        unsigned take=unsigned(random()*g.count);
        if (g.first+take==prev && g.count>1) take=(take+1+unsigned(random()*(g.count-1)))%g.count;
        prev=q.clip=uint16_t(g.first+take);
        q.pitch=1+g.bend*(2*random()-1);
        q.send=is(c.name,"kc_breath")?0:is(c.name,"kc_drop")?.89f:.52f;
        v.near_=v.incident?9.f:g.near_;
        v.reach=g.reach;
        if (is(c.name,"kc_doors")) v.near_=16;
        if (is(c.name,"kc_pair") || is(c.name,"kc_travel")) v.near_=10;
        if (is(c.name,"kc_depart")) v.near_=18;
        if (bang || echo) {
            q.pitch=echo?.73f:1.18f;
            q.wait=echo?.163f:0;
            q.send=echo?.92f:.52f;
            v.near_=9; v.reach=42;
        }
        if (squeak) { q.pitch*=1.36f; q.wait=.089f; v.near_=5; }
        if (claws) { q.pitch*=1.59f; v.near_=6; v.reach=24; }
        if (is(c.name,"sg_tin")) { q.pitch*=1.36f; v.near_=5; }
        if (i==foot) q.bus=citymix::Feet;
        if (is(c.name,"kc_echo")) q.wait=.119f;
        const auto& clip=src.bank->clip(q.clip);
        // Controls at x=-7 and -5.5 drive the long rail and the cross rail.
        const float length=float(clip.frames)/clip.rate;
        if (is(c.name,"kc_travel")) q.pitch=length/(c.p.x<-6.25f?8:5);
        v.left=length/q.pitch+q.wait;
    }
    waiting=0;
    for (auto& v:active) if (v.left>0) {
        auto& q=v.play;
        Point p=v.at;
        const bool close=is(v.name,"ud_gasp") || is(v.name,"kc_breath") || is(v.name,"kc_lock");
        if (is(v.name,"kc_air")) p.x=her.x+4;
        if (is(v.name,"kc_chain")) p=a.chain;
        if (is(v.name,"kc_travel")) {
            // First hear the contactor by her hand, then the moving carriage above.
            const bool longRail=v.at.x<-6.25f;
            const float f=unit(((longRail?8:5)-v.left-.08f)*2);
            p.x+=f*(-7+14*a.crane-p.x);
            p.y+=f*(12-p.y);
            p.z+=f*((longRail?-13.35f:-27.35f+11*a.trolley)-p.z);
        }
        if (is(v.name,"kc_depart"))
            p={s.offset+std::clamp(v.at.x-s.offset,-29.f,29.f),1,-17.4f};
        const float gain=close?1:place(q,p,v.near_)*unit((v.reach-distance(p,ear))/(.35f*v.reach));
        if (close) q.side=is(v.name,"kc_breath")?-.31f:.12f;
        q.gain=v.level*gain*unit(v.left*30)*(quiet && v.incident?.32f:1);
        q.cut=close?17100:14000/(1+.041f*distance(p,ear));
        if (mix.count<citymix::kPlays) mix.play[mix.count++]=q;
        v.left-=1.f/hz;
    }
    mix.submerged=a.submerged;
    if (a.submerged) {
        mix.room.bright=320; mix.room.cut=430; mix.room.wet*=.32f;
        for (int i=0;i<mix.count;++i) {
            auto& p=mix.play[i];
            const bool own=p.key==layers[Heart].play.key || p.key==layers[Air].play.key;
            p.cut=(std::min)(p.cut,own?860.f:410.f);
            p.send*=own?.08f:.43f; p.side*=.34f;
            if (!own) p.gain*=.52f;
        }
    }
}
} } }
