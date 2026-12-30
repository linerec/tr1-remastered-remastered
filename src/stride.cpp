#include "stride.h"
#include "litter.h" // JOY leaves
#include "winter.h" // JOY winter
#include "feelsound.h" // JOY sound
#include "toys.h"
#include "ropeway.h"
#include "stride_core.h"
#include "stride_path.inl"
#include "stride_weight.inl"
#include "city_crowd.h"

#include "common.h"
#include "game_tr1.h"
#include "city_bus.h"
#include "city_game.h"
#include "city_crowd_play.h"
#include "city_tops.h"
#include "joint_limits.h"
#include "posture_play.h"
#include "city_gl.h"
#include "country_floor.h"
#include "home_daylight.h"
#include "testctl.h"
#include "weather.h"
#include "city_climb.h"
#include "city_fight.h"
#include "city_mind_play.h"
#include "city_physics.h"
#include "city_rides.h"
#include "city_rooms.h"
#include "film_play.h"
#include "hook.h"
#include "lara_moves.h"
#include "vehicle_rt.h"

namespace trmod::cityphys { bool roof_pitch(float x,float y,float z); } // JOY try
namespace trmod { namespace stride {
namespace {
constexpr float rad=6.283185307f/65536.f;
template<class T> T& at(uint8_t* p,uint32_t offset) { return *reinterpret_cast<T*>(p+offset); }
int16_t& word(uint8_t* it,uint32_t off) { return at<int16_t>(it,off); }
bool air(uint8_t* it) { return (at<uint16_t>(it,tr1::ITEM_FLAGS)&tr1::ITEM_AIRBORNE)!=0; }
float pos(uint8_t* it,uint32_t off) { return float(at<int32_t>(it,off)); }
uint8_t* anim(int a) { return at<uint8_t*>(g_base,tr1::RVA_ANIMS_PTR)+a*tr1::ANIM_STRIDE; }
int first(int a) { return word(anim(a),tr1::ANIM_FIRST_FRAME); }
int end(int a) { return word(anim(a),tr1::ANIM_FRAME_END); }
void pose(uint8_t* it,int a,int frame) {
    word(it,tr1::ITEM_ANIM)=int16_t(a);
    word(it,tr1::ITEM_FRAME)=int16_t(frame);
    word(it,tr1::ITEM_STATE)=word(it,tr1::ITEM_GOAL)=word(anim(a),tr1::ANIM_STATE);
}
struct Tick {
    uint8_t* item=nullptr;
    int level=-1;
    State s;
    Path path;
    Weight weight;
    struct Boot { float x=0,z=0; bool down=false; float behind[2]={}; } boot[2];     // behind: how far it stays back from the step it follows
    float around=0;
    Input i;
    Wish w;
    float x=0,z=0;
    bool move=false, own=false, town=false, cabin=false;
    float stairs=0;
    float cycle=0, leftX=0, leftZ=0;
    int gait=-1;
    float plantYaw=0;
    bool braking=false,right=false;
} tick;
constexpr float west=city::kX*1024.f,south=city::kZ*1024.f;
void surface(Input& i) {
    const float x=tick.x,z=tick.z;
    float ahead=i.y;
    if (tick.town) {
        if (tick.cabin) {
            i.matter=cityphys::STEEL;
            tick.stairs=0;
            return;
        }
        i.matter=cityphys::under(x-west,i.y,z-south,60,30).matter;
        // JOY try: the street far below a lift or roof cannot supply the braking surface.
        if (std::fabs(toys::carried())>.1f) i.matter=cityphys::STEEL;
        else if (!tick.move && !tick.s.stopping && cityphys::roof_pitch(x-west,i.y,z-south)) {
            i.roof=true;
            i.matter=cityphys::STONE;
        }
        if (tick.move) {
            const float ax=x-west+170*i.x,az=z-south+170*i.z;
            ahead=cityphys::under(ax,i.y,az,195,25).y;
            float step=-1e9f;
            cityphys::treads(ax,i.y,az,195,step);
            const bool up=step-i.y>28 && step-i.y<190;
            if (up) ahead=step;
            tick.stairs+=bound((up ? 1.f : 0.f)-tick.stairs,-.13f,.28f);
        } else tick.stairs=0;
    } else if (!tick.level) {
        const auto& f=country::field();
        float h;
        if (country::height(f,x,z,h)) {
            const int a=int((x/1024-f.x0)*f.sub),b=int((z/1024-f.z0)*f.sub);
            const int k=f.kind[size_t(a)*f.nz+b];
            if (k==country::Sand) i.matter=cityphys::SAND;
            if (k==country::Grass) i.matter=cityphys::GRASS;
            country::height(f,x+170*i.x,z+170*i.z,ahead);
        }
    }
    if (std::fabs(ahead-i.y)<=195) i.slope=(ahead-i.y)/170;
    Hill::Grade g; // JOY grid
    if (tick.town && cityphys::incline(x-west,i.y,z-south,g)) {
        i.hillside=true;
        i.slope=g.x*i.x+g.z*i.z;
    }
    const int groundMatter=i.matter; // JOY winter
    if (!tick.level && city::shelter()<.5f) {
        const auto sky=weather::effective(daylight::clock_ticks().load());
        i.wet=sky.rate>.05f || sky.wet>.25f;
        if (weather::snow_cover()>.25f) i.matter=cityphys::SNOW;
    }
    if (tick.town && winter::ice(x-west,i.y,z-south,groundMatter,city::shelter()<.5f,i.wet)) i.matter=ice; // JOY winter
}
bool ground(int st) { return st==tr1::ST_STOP || st==tr1::ST_WALK || st==tr1::ST_RUN; }
bool free_to_move(uint8_t* it) {
    if (!it || word(it,tr1::ITEM_HITPOINTS)<=0 || !at<uint8_t*>(g_base,tr1::RVA_ANIMS_PTR)) return false;
    auto* info=tr1::lara_info();
    if (word(info,tr1::INFO_WATER_STATUS) || word(info,tr1::INFO_GUN_STATUS) ||
        (at<uint16_t>(info,tr1::INFO_FLAGS_3C)&0x2000)) return false;
    if (city::crowd_guard().kind>=0 || town_editing() || menu_is_open() || input_gate_active() || filmplay::live() || quest_staged() ||
        bike_riding() || veh_rt::is_riding() || veh_rt::is_bailing() || city::bus_aboard() || city::rooms_aboard() ||
        rides::aboard() || hook::busy() || city::climb::busy() || toys::busy() || mindplay::stage() || mindplay::struggling() ||
        fight::against_her()>0) return false;
    const int st=word(it,tr1::ITEM_STATE),a=word(it,tr1::ITEM_ANIM);
    if (st==45 && a==151 && tick.w.roll) return true;
    if (st==tr1::ST_STOP) return a==11 || a==103 || a==31 || a==82 || a==24 || (a>=162 && a<=165);
    if (st==tr1::ST_RUN) return a==0 || a==6 || a==8 || a==10 || a==92 || a==55 || a==56;
    if (st==tr1::ST_WALK) return a<=9 || a==20 || a==21 || (a>=57 && a<=60);
    return st==tr1::ST_FAST_FALL || st==tr1::ST_UP_JUMP ||
           (st==tr1::ST_FORWARD_JUMP && a!=tr1::ANIM_TURN_GRAB && a!=tr1::ANIM_TURN_GRAB_SPIN);
}
}

namespace { void lay(uint8_t*); }
void before() {
    link().lay=nullptr;
    static const bool enabled=cfg_int(L"stride",L"enabled",1)!=0;
    static const bool everywhere=cfg_int(L"stride",L"everywhere",0)!=0;
    static const bool help=cfg_int(L"stride",L"jump_help",1)!=0;
    link().posts=enabled;
    link().single=false;
    uint8_t* it=tr1::lara_item();
    const int level=at<int32_t>(g_base,tr1::RVA_LEVEL_NUMBER);
    const bool full=level==0 || everywhere;
    static bool previous=false;
    const bool held=previous;
    previous=(raw_input_flags()&tr1::IN_JUMP)!=0;
    if (!enabled || (!full && !help) || !free_to_move(it)) { tick={}; return; }
    const float x=pos(it,tr1::ITEM_POS_X),z=pos(it,tr1::ITEM_POS_Z),y=2560-pos(it,tr1::ITEM_POS_Y);
    if (it!=tick.item || tick.level!=level || std::hypot(x-tick.x,z-tick.z)>700 || std::fabs(y-tick.i.y)>900) tick={};
    const bool fresh=!tick.item;
    if (fresh) tick.s.held=held;
    tick.item=it; tick.level=level; tick.x=x; tick.z=z;
    Input& i=tick.i;
    i={}; i.full=full; i.help=help; i.y=y; i.air=air(it); i.speed=float(word(it,tr1::ITEM_SPEED));
    if (i.air && word(it,tr1::ITEM_FALL_SPEED)<0) tick.s.ground=false;
    if (full && !level && i.air && word(it,tr1::ITEM_FALL_SPEED)>127) word(it,tr1::ITEM_FALL_SPEED)=127;
    if (full && !i.air && tick.s.flying && !ground(word(it,tr1::ITEM_STATE))) pose(it,11,first(11));
    auto& bits=at<uint32_t>(g_base,tr1::RVA_INPUT_FLAGS);
    i.jump=(bits&tr1::IN_JUMP)!=0;
    i.walk=(bits&tr1::IN_SLOW)!=0;
    auto* iface=at<uint8_t*>(g_base,tr1::RVA_IFACE_PTR);
    const bool modern=iface && (iface[tr1::IFACE_FLAGS]&2) && at<int32_t>(iface,tr1::IFACE_SCHEME)!=3;
    int16_t yaw=word(it,tr1::ITEM_ROT_Y);
    const int16_t ax=raw_input_axis(0),az=raw_input_axis(1);
    const bool pushed=(raw_input_flags()&0xc0f) || std::hypot(float(ax),float(az))>48;
    tick.move=modern ? pushed && push_direction(raw_input_flags(),ax,az,&yaw) : (bits&1)!=0;
    if (tick.move) { i.x=std::sin(yaw*rad); i.z=std::cos(yaw*rad); }
    if (fresh) {
        if (!i.air) tick.s.v=std::fmax(i.speed,0.f);
        const int16_t heading=i.air ? word(g_base,tr1::RVA_MOVE_ANGLE) : yaw;
        tick.s.x=std::sin(heading*rad); tick.s.z=std::cos(heading*rad);
    }
    tick.town=level==0 && z>south-24*1024 && cityphys::ready();
    tick.cabin=tick.town && rope::line().aboard>=0 && !i.air;
    if (tick.cabin) {
        // The carrier translates every tick, even through a turn where
        // there is no vertical travel. Do not lock a sole to the street.
        tick.boot[0]=tick.boot[1]={};
        tick.stairs=0;
    }
    if (!modern && i.air && (bits&2) && !(bits&1)) { i.x=-tick.s.x; i.z=-tick.s.z; }
    const bool classicOther=!modern && !(bits&1) && (bits&0xc0e);
    const bool coasting=tick.s.glide.on && tick.s.v>0 && !(bits&2); // JOY winter
    if ((bits&0x1000) || (classicOther && !i.air && !coasting)) { tick={}; return; }
    tick.own=full && !i.air && (tick.move || tick.s.v>0 || tick.s.flying || tick.w.roll || tick.w.recovery) &&
        (ground(word(it,tr1::ITEM_STATE)) || tick.w.roll);
    if (tick.own) {
        link().single=true;
        const bool v=testctl::background_window() ? testctl::dash_key()==testctl::DashKey::V :
            game_focused() && (GetAsyncKeyState('V')&0x8000);
        i.dash=dash_mod.on && !i.walk && (link().dash>1 || v);
        if (link().dash>1) i.factor=link().dash;
        surface(i);
        if (!modern && i.matter==ice) { // JOY winter. Steer the boots even while coasting.
            const float turn=.126f*(int((bits&0x808)!=0)-int((bits&0x404)!=0));
            const float face=yaw*rad+turn;
            if (tick.move) { i.x=std::sin(face); i.z=std::cos(face); }
            else if (tick.s.glide.on) tick.s.glide.face=face;
        }
    }
    if (word(it,tr1::ITEM_ANIM)==0) tick.s.phase=float(word(it,tr1::ITEM_FRAME)-first(0));
    // A powered air jump has already spent this press.
    if (i.air && word(it,tr1::ITEM_FALL_SPEED)<0 && (jump_mod.on || infjump_mod.on)) tick.s.held=i.jump;
    const float priorYaw=std::atan2(tick.s.x,tick.s.z);
    const bool stopping=tick.s.stopping>0;
    if (tick.town && !i.air && tick.s.flying && litter::soft(x-west,y,z-south)) tick.s.peak=y+500; // JOY leaves
    tick.w=step(tick.s,i);
    if (tick.town && tick.w.launch) feelsound::jump(); // JOY sound
    if (tick.town && tick.w.land && tick.w.roll) feelsound::roll(); // JOY sound
    if (i.air && !tick.w.launch && tick.w.speed!=i.speed) // JOY try: include the dash carry
        word(it,tr1::ITEM_SPEED)=int16_t(std::lround(tick.w.speed));
    if (tick.s.pivot==7 || (!stopping && tick.s.stopping)) {
        if (tick.town) feelsound::brake(i.matter,i.speed/cityphys::kPerStep); // JOY sound
        tick.plantYaw=priorYaw;
        posture::Joint j[15];
        const street::V along{tick.s.x,0,tick.s.z};
        tick.right=posture::read(it,j) && street::dot(j[6].p-j[3].p,along)>0;
    }
    tick.braking=!tick.move && (stopping || tick.s.stopping) && !tick.w.launch;
    if (tick.w.launch) {
        tick.path={}; tick.around=0;
        // Let AnimateLara run the take-off command, gravity and ceiling check.
        const int a=tick.w.takeoff;
        pose(it,a,end(a));
        if (tick.move && modern) word(it,tr1::ITEM_ROT_Y)=yaw;
        word(g_base,tr1::RVA_MOVE_ANGLE)=word(it,tr1::ITEM_ROT_Y);
        at<uint16_t>(it,tr1::ITEM_FLAGS)&=uint16_t(~tr1::ITEM_AIRBORNE);
        word(it,tr1::ITEM_FALL_SPEED)=0;
        bits&=~tr1::IN_JUMP;
    } else if (full && !i.air) {
        bits&=~tr1::IN_JUMP;
        if (!tick.own) return;
        if (tick.w.roll && word(anim(151),tr1::ANIM_STATE)==45) {
            // This is the forward landing roll. The standing roll spins her.
            pose(it,151,(std::min)(end(151),first(151)+22*(kTumble-1-tick.s.tumble)/(kTumble-1)));
            bits&=~0xc0fu;
            word(it,tr1::ITEM_ROT_Y)=int16_t(std::lround(std::atan2(tick.s.x,tick.s.z)/rad));
            word(g_base,tr1::RVA_MOVE_ANGLE)=word(it,tr1::ITEM_ROT_Y);
            return;
        }
        if (tick.w.speed<=0) {
            if (modern) word(g_base,tr1::RVA_INPUT_AXES)=word(g_base,tr1::RVA_INPUT_AXES+2)=0;
            pose(it,11,first(11)); word(it,tr1::ITEM_SPEED)=0;
            bits&=~0xc0fu;
            return;
        }
        // Run the engine's normal forward collision pass, even during
        // braking. Let classic steering keep turning in that pass.
        if (modern || !tick.move || tick.s.glide.on) { // JOY winter
            word(it,tr1::ITEM_ROT_Y)=int16_t(std::lround(std::atan2(tick.s.x,tick.s.z)/rad));
            word(g_base,tr1::RVA_INPUT_AXES)=word(g_base,tr1::RVA_INPUT_AXES+2)=0;
            bits&=~0xc0fu;
        }
        bits|=1;
        const int a=i.walk || (!tick.move && tick.gait==1) ? 1 : 0;
        if (a!=tick.gait) {
            tick.cycle=word(it,tr1::ITEM_ANIM)==a ? float(word(it,tr1::ITEM_FRAME)-first(a)) : 0.f;
            tick.gait=a;
        }
        word(g_base,tr1::RVA_MOVE_ANGLE)=word(it,tr1::ITEM_ROT_Y);
        if (a) bits|=tr1::IN_SLOW; else bits&=~tr1::IN_SLOW;
        pose(it,a,first(a)+int(tick.cycle));
    }
}

// Aim for a tangent ahead of the existing shoulder/contact solver. It
// still owns the final say, including hands, pairs and people who step out.
void pass(crowd::Going& g,const crowd::Body* all,int n) {
    if (!tick.item || !tick.own || tick.i.air || !n || g.armed) { tick.around=0; return; }
    const float dx=g.x1-g.x0,dz=g.z1-g.z0,v=std::hypot(dx,dz);
    if (v<6) { tick.around=0; return; }
    const float x=dx/v,z=dz/v;
    float nearest=550,side=0;
    for (int j=0;j<n;++j) {
        const auto& b=all[j];
        const float t=bound(((b.x-g.x0)*x+(b.z-g.z0)*z)/(30*v),0,.28f);
        const float bx=b.x-g.x0+b.vx*t,bz=b.z-g.z0+b.vz*t;
        const float along=bx*x+bz*z,off=bx*z-bz*x;
        const float room=96+crowd::reach_along(b,{z,-x});
        if (along<0 || along>=nearest || std::fabs(off)>=room || room>255) continue;
        float dir=std::fabs(off)<24 && tick.around ? tick.around>0 ? 1.f : -1.f : off>0 ? -1.f : 1.f;
        if ((dir>0 ? g.right : g.left)<room+90-std::fabs(off)) dir=-dir;
        if ((dir>0 ? g.right : g.left)<room+90+dir*off) continue;
        nearest=along;
        side=dir*bound((room+dir*off)/(along+1),0,.9f);
    }
    tick.around+=bound(side-tick.around,-.22f,.22f);
    if (!tick.around) return;
    const float f=std::sqrt(1-tick.around*tick.around);
    g.x1=g.x0+v*(x*f+z*tick.around);
    g.z1=g.z0+v*(z*f-x*tick.around);
}
bool walk(uint8_t* it,cityphys::Walk& w) {
    if (it!=tick.item || !tick.i.full || air(it) || !free_to_move(it) || (!ground(word(it,tr1::ITEM_STATE)) && !tick.w.roll)) return false;
    w.climb=195.3f;
    guide(tick.path,w);
    return true;
}
void touch(uint8_t* it,const cityphys::Walk& w,const cityphys::Stand& hit) {
    const float d=std::hypot(hit.pos[0]-w.from[0],hit.pos[2]-w.from[2]);
    if (hit.stuck || tick.path.wall>=5 || (d<3 && hit.kind!=cityphys::NOTHING)) {
        tick.s.v=0;
        tick.s.stopping=tick.s.pivot=tick.s.tumble=0;
        tick.s.push=0; tick.w.roll=false;
        tick.braking=false;
        word(it,tr1::ITEM_SPEED)=0;
        if (word(it,tr1::ITEM_STATE)!=tr1::ST_STOP) pose(it,11,first(11));
    }
}

void after() {
    auto* it=tick.item;
    if (!it || it!=tr1::lara_item() || !tick.own || tick.w.launch || air(it) || !free_to_move(it)) return;
    const float dx=pos(it,tr1::ITEM_POS_X)-tick.x,dz=pos(it,tr1::ITEM_POS_Z)-tick.z;
    const float native=std::hypot(dx,dz);
    if ((!ground(word(it,tr1::ITEM_STATE)) && !tick.w.roll) || native>155) return;
    // A native collision or shift must win. Scale only a free step.
    if (native<2 || tick.w.speed<=0 || native+2<word(it,tr1::ITEM_SPEED)) {
        if (native<2 && tick.move) {
            tick.s.v=0;
            if (ground(word(it,tr1::ITEM_STATE)) && tick.w.speed>4) {
                word(it,tr1::ITEM_SPEED)=0;
                pose(it,11,first(11));
            }
        }
        return;
    }
    const float vx=dx*tick.w.speed/native+tick.leftX,vz=dz*tick.w.speed/native+tick.leftZ;
    const float mx=std::round(vx),mz=std::round(vz);
    tick.leftX=vx-mx; tick.leftZ=vz-mz;
    at<int32_t>(it,tr1::ITEM_POS_X)=int32_t(tick.x+mx);
    at<int32_t>(it,tr1::ITEM_POS_Z)=int32_t(tick.z+mz);
    word(it,tr1::ITEM_SPEED)=int16_t(std::lround(tick.w.speed));
}
void finish() {
    auto* it=tick.item;
    if (!it || it!=tr1::lara_item() || !tick.i.full || !free_to_move(it)) return;
    // JOY winter. Collision has had its forward step. Show the quiet,
    // two-foot native stance with a separate heading while she coasts.
    if (tick.own && tick.s.glide.on && !air(it) && ground(word(it,tr1::ITEM_STATE)) && !tick.w.launch && !tick.path.wall) {
        pose(it,11,first(11));
        word(it,tr1::ITEM_ROT_Y)=int16_t(std::lround(std::remainder(tick.s.glide.face,6.2831853f)/rad));
        feelsound::glide(tick.s.v/cityphys::kPerStep); // JOY winter
        winter::skate(pos(it,tr1::ITEM_POS_X),pos(it,tr1::ITEM_POS_Y),pos(it,tr1::ITEM_POS_Z),tick.s); // JOY winter
    } else if (!air(it) && !tick.w.roll && !tick.w.launch && !tick.path.wall &&
        (tick.w.recovery || tick.s.pivot || tick.braking || tick.w.bend>0)) {
        moves::Want land;
        land.yaw=word(it,tr1::ITEM_ROT_Y)*rad;
        if (tick.w.recovery) {
            land.move=moves::Land; land.phase=(15-tick.w.recovery)/14.f;
        } else if (tick.s.pivot) {
            land.move=moves::RunTurn; land.yaw=tick.plantYaw; land.phase=(8-tick.s.pivot)/8.f;
        } else if (tick.braking) {
            land.move=tick.s.brake>54 ? moves::DashStop : moves::RunStop;
            land.yaw=tick.plantYaw; land.phase=1-float(tick.s.stopping)/tick.s.duration;
        } else {
            land.move=tick.move ? moves::LandRun : moves::LandBend;
            land.phase=(7-tick.s.knees)/7.f;
            land.yaw=std::atan2(tick.s.x,tick.s.z);
        }
        if (tick.right && (land.move==moves::RunStop || land.move==moves::RunTurn)) land.dir[0]=1;
        land.body[0]=pos(it,tr1::ITEM_POS_X);
        land.body[1]=pos(it,tr1::ITEM_POS_Y)-382;
        land.body[2]=pos(it,tr1::ITEM_POS_Z);
        moves::want(land);
    }
    const float height=2560-pos(it,tr1::ITEM_POS_Y);
    const float ahead=height+bound(tick.i.slope*170,-140,140);
    if (tick.cabin) {
        tick.weight.road={height,0};
        tick.weight.last=tick.weight.body=height;
        tick.weight.live=false;
    }
    tick.weight.follow(tick.s,tick.w,air(it) || tick.w.roll || tick.w.recovery,height,ahead,
                       bound(tick.path.shoulder+tick.around,-1,1),tick.path.narrow,tick.path.wall>0,toys::carried(),tick.i.hillside ? tick.i.slope : 0);
    if (tick.s.glide.shake>0) tick.weight.bank.at+=tick.s.glide.shake*2.5f*std::sin(daylight::clock_ticks().load()*.91f); // JOY winter
    if (!tick.weight.live) tick.boot[0]=tick.boot[1]={};
    link().lay=lay;
    const float distance=std::hypot(pos(it,tr1::ITEM_POS_X)-tick.x,pos(it,tr1::ITEM_POS_Z)-tick.z);
    const int a=tick.gait;
    if (tick.own && !air(it) && !tick.w.launch && a>=0 && word(it,tr1::ITEM_ANIM)==a) {
        const float frames=float(end(a)-first(a)+1);
        // A climbing stride covers less ground. Keep the cadence tied to
        // distance travelled rather than playing a full run up each riser.
        const float travel=tick.cabin ? tick.own && tick.move ? tick.s.v : 0.f : distance;
        tick.cycle=std::fmod(tick.cycle+travel*(1.f+.26f*tick.stairs)/(a ? 15.f : 47.f),frames);
        word(it,tr1::ITEM_FRAME)=int16_t(first(a)+int(tick.cycle));
    } else tick.gait=-1;
}
} }

#include "stride_draw.inl"
