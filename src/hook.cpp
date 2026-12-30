// Lifeboat gear. Only the control thread touches the level or her item.
#define NOMINMAX
#include "engine.h"
#include "hook.h"
#include "rescue.h" // JOY rescue
#include "zip.h" // JOY hill
#include "ropeway.h"
#include "winter.h" // JOY winter
#include "hook_core.h"
#include "hook_trigger.h"
#include "city_physics.h"
#include "city_loose.h"
#include "city_gl.h"
#include "city_data.h"
#include "year.h"
#include "sound.h"
#include "city_bus.h"
#include "city_rooms.h"
#include "vehicle_rt.h"
#include "action_key.h"
#include "keys.h"
#include "editor.h"
#include "hook_draw.h"
#include "city_climb.h"
#include "city_wild_detail.h"
#include <cstdio>
#include <initializer_list>
#if __has_include("hook_kept.h")
#include "hook_kept.h"
#include "own_things.h" // JOY account
#endif
#if __has_include("hook_model.h")
#include "hook_model.h"
#endif
#if __has_include("lara_moves.h")
#include "lara_moves.h"
#else
#include "hook_motion.h"
#endif

namespace trmod {
namespace cityphys {
void hook_edges(float,float,float,float,void*,void (*)(void*,float,float,float,float,float,float,float,int,int,bool));
}
namespace hook {
namespace {
#include "hook_world.inl"
constexpr float rad=.00009587379924f;
V facing(float yaw) { return {sinf(yaw),0,cosf(yaw)}; }
float bearing(V v) { return atan2f(v.x,v.z); }
V position(uint8_t* it) {
    return {float(read<int>(it,game::ITEM_POS_X)),float(read<int>(it,game::ITEM_POS_Y)),float(read<int>(it,game::ITEM_POS_Z))};
}
V speed(uint8_t* it) {
    return facing(field<int16_t>(game::RVA_MOVE_ANGLE)*rad)*float(read<int16_t>(it,game::ITEM_SPEED))+
        down*float(read<int16_t>(it,game::ITEM_FALL_SPEED));
}
bool airborne(uint8_t* it) { return (read<uint16_t>(it,game::ITEM_FLAGS)&game::ITEM_AIRBORNE)!=0; }
struct Gear {
    bool given=false,have=false,quick=false,felt=false,ties=false;
    float range=22*metre;
    unsigned key='J';
    bool allowed() {
        bool home=game::level()==0;
        bool ok=have || given;
#if __has_include("hook_kept.h")
        ok|=hook_kept::allowed(home);
        range=metre*account::line(hook_kept::metres()); // JOY account
        quick=hook_kept::winch(); felt=hook_kept::felt(); ties=given || hook_kept::tied();
#endif
        return ok && (home || hook_mod.on);
    }
} gear;
struct Command { int ticks=0; uint32_t flags=0; bool best=false,at=false; V p{}; } command;
struct Session {
    uint8_t* roomsAt=nullptr;
    int level=-1,clock=-1;
    Rope rope{},tail{};
    Target anchor{},lock{};
    Shot shot{};
    V aim{},last{},eye{},look{},launch{},mantle{};
    float spin=0, yaw=0,pitch=0, blend=0, high=0, off=0;
    int16_t mouseX=0,mouseY=0;
    uint32_t previous=0;
    int loose=0,up=0,ride=-1,breath=0,wait=0,beats=0;
    float along=0,travel=0;
    bool selected=false,aiming=false,spent=false,save=false,pressed=false,seen=false,holding=false;
    bool balance=false;
    int lastRescue=0;
    int chain=-1, letGo=0;
    bool attached() const { return rope.n || ride>=0 || up; }
    bool showing() const { return attached() || aiming || selected || shot.state!=Flight::Idle || loose; }
} s;
struct Input {
    bool fire=false,let=false,jump=false,tie=false;
    float across=0,ahead=0;
};
int pace(int ticks) {
    if (s.breath<=0 || ticks<=0) return ticks;
    int slow=ticks<s.breath?ticks:s.breath;
    int before=s.breath; s.breath-=slow;
    return ticks-slow+before/2-s.breath/2;
}
bool canPlay(uint8_t* it) {
    if (!game::on_land() || game::in_vehicle() || read<int16_t>(it,game::ITEM_HITPOINTS)<=0 ||
        capture_mode() || demo_running() || menu_is_open() || wheel_is_open() || map_is_open()) return false;
    return eng::two() || !(quest_scene_on() || quest_staged() || quest_carrying() || bike_riding() ||
        veh_rt::is_riding() || veh_rt::is_bailing() || city::bus_aboard() || (city::rooms_here()>=0 && !city::wild::here()) || editor_active());
}
Input controls(uint8_t* it) {
    Input k;
    uint32_t f=raw_input_flags();
    if (command.ticks>0) { f=command.flags; --command.ticks; }
    uint32_t fresh=f&~s.previous;
    s.previous=f;
    bool chord=keys::pad_down(keys::PadBack) && keys::pad_down(keys::PadRT);
    if (chord) keys::taken();
    bool pressed=chord || (game_focused() && (GetAsyncKeyState(int(gear.key))&0x8000)!=0);
    bool quick=pressed && !s.pressed;
    s.pressed=pressed;
    if (link().equip.exchange(false)) s.selected=!s.selected;
    bool looking=(s.selected || s.attached()) && (keys::down(keys::Look) ||
        (game_focused() && (GetAsyncKeyState(VK_RBUTTON)&0x8000)));
    bool draw=(fresh&32)!=0 && !looking;
    if (draw) s.selected=false;
    k.let=draw || (fresh&4096)!=0;
    k.jump=(fresh&game::IN_JUMP)!=0;
    k.tie=(fresh&game::IN_SLOW)!=0;
    k.across=float(bool(f&(8|game::IN_STEP_RIGHT)))-float(bool(f&(4|game::IN_STEP_LEFT)));
    k.ahead=float(bool(f&1))-float(bool(f&2));
    float x=0,y=0;
    if (keys::stick(false,&x,&y) && (x*x+y*y)>.01f) { k.across=x; k.ahead=y; }
    const uint32_t action=game::IN_ACTION_CLASSIC|game::IN_ACTION_MODERN;
    bool click=(fresh&action)!=0;
    if (!eng::two() && actkey::holder().who!=actkey::Nobody && !looking && !s.attached()) click=false;
    k.fire=quick || ((s.selected || s.attached()) && click) || command.best || command.at;
    if (s.attached() && !looking && k.fire && !command.best && !command.at) { k.let=true; k.fire=false; }
    auto& flags=field<uint32_t>(game::RVA_INPUT_FLAGS);
    int gun=read<int16_t>(game::lara_info(),game::INFO_GUN_STATUS);
    if (gun==4 || gun==2 || gun==3) {
        if (k.fire) s.wait=36;
        if ((s.wait || s.selected) && gun==4) eng::guns_away(flags);
        k.fire=false; looking=false;
        if (s.wait) --s.wait;
    } else if (s.wait) { k.fire=true; s.wait=0; }
    int16_t mx=field<int16_t>(game::RVA_CAMERA_INPUT);
    int16_t my=field<int16_t>(game::RVA_CAMERA_INPUT+game::CAMERA_INPUT_PITCH);
    float yaw=read<int16_t>(it,game::ITEM_ROT_Y)*rad;
    if (!s.aiming) {
        s.yaw=yaw; s.pitch=.43f;
        if (looking && airborne(it) && !s.spent) { s.breath=8; s.spent=true; }
    } else {
        s.yaw+=int16_t(mx-s.mouseX)*rad; s.pitch+=int16_t(my-s.mouseY)*rad;
        float rx=0,ry=0;
        if (keys::stick(true,&rx,&ry)) { s.yaw+=rx*.055f; s.pitch+=ry*.045f; }
        if (f&game::IN_SLOW) { s.yaw+=k.across*.044f; s.pitch+=k.ahead*.035f; k.across=k.ahead=0; }
    }
    s.aiming=looking; s.mouseX=mx; s.mouseY=my;
    s.pitch=clamp(s.pitch,-1.38f,1.48f);
    V forward=facing(s.yaw);
    if (!looking) forward=unit(forward+unit(flat(speed(it)))*.35f);
    s.aim=forward*cosf(s.pitch)-down*sinf(s.pitch);
    if (looking || k.fire || s.attached()) flags&=~(action|game::IN_LOOK);
    if (looking) read<uint32_t>(game::lara_info(),game::INFO_LOOK)&=~1u;
    if (looking && gun==0) flags&=~32u;
    if (looking && (f&game::IN_SLOW)) { flags&=~15u; field<int32_t>(game::RVA_INPUT_AXES)=0; }
    return k;
}
Target pick(World& w,V hand,bool quick) {
    V dir=s.aim;
    if (command.at) { dir=unit(command.p-hand); quick=false; }
    Search search{hand,dir,gear.range,quick};
    w.edges(hand,search);
    for (int i=0;i<search.count;++i) {
        Target t=search.list[i];
        // Bars and pipes are marked on their axes. Bite at the skin of
        // the iron, without shooting through a grille in front of it.
        if (w.town && city::wild::limited() && t.edge.id>=0) {
            Hit h=w.ray(hand,t.p);
            if (h.hit && len(h.p-t.p)<=40) t.p=h.p+unit(hand-h.p)*5;
        }
        if (w.valid(hand,t)) return t;
    }
    return {};
}

// A quiet hang when we own motion. Release gives both components back
// to AnimateLara; its ordinary landing then measures the real fall.
void pose(uint8_t* it,int16_t state,int16_t anim) {
    auto* data=field<uint8_t*>(game::RVA_ANIMS_PTR);
    if (!data) return;
    read<int16_t>(it,game::ITEM_STATE)=read<int16_t>(it,game::ITEM_GOAL)=state;
    read<int16_t>(it,game::ITEM_ANIM)=anim;
    read<int16_t>(it,game::ITEM_FRAME)=read<int16_t>(data,size_t(anim)*game::ANIM_STRIDE+game::ANIM_FIRST_FRAME);
    read<int16_t>(it,game::ITEM_SPEED)=read<int16_t>(it,game::ITEM_FALL_SPEED)=0;
    read<uint16_t>(it,game::ITEM_FLAGS)&=uint16_t(~game::ITEM_AIRBORNE);
    read<int16_t>(game::lara_info(),game::INFO_GUN_STATUS)=state==game::ST_HANG ? 1:0;
}
void fall(uint8_t* it,V velocity) {
    pose(it,game::ST_FORWARD_JUMP,game::ANIM_FALL_FORWARD);
    read<uint16_t>(it,game::ITEM_FLAGS)|=game::ITEM_AIRBORNE;
    read<int16_t>(it,game::ITEM_SPEED)=int16_t(lroundf(len(flat(velocity))));
    read<int16_t>(it,game::ITEM_FALL_SPEED)=int16_t(lroundf(velocity.y));
    if (len(flat(velocity))>1) read<int16_t>(it,game::ITEM_ROT_Y)=field<int16_t>(game::RVA_MOVE_ANGLE)=int16_t(bearing(velocity)/rad);
    s.holding=false;
}
void crossed(World& w,V p);
void landed();
void resetLevel(World& w);
void levelStart(World& w);
bool place(World& w,uint8_t* it,V p) {
    Space q=probe(p-down*380,w.room);
    if (q.room<0 || (!w.town && !q.fits(p,762))) return false;
    crossed(w,p);
    read<int>(it,game::ITEM_POS_X)=int(lroundf(p.x));
    read<int>(it,game::ITEM_POS_Y)=int(lroundf(p.y));
    read<int>(it,game::ITEM_POS_Z)=int(lroundf(p.z));
    if (w.room!=q.room) {
        auto* items=field<uint8_t*>(game::RVA_ITEMS_PTR);
        if (items) reinterpret_cast<void(__fastcall*)(int16_t,int16_t)>(game::RVA_ITEM_NEW_ROOM.at())(
            int16_t((it-items)/game::ITEM_STRIDE),q.room);
        w.room=q.room;
    }
    w.feet=p;
    return true;
}
enum Noise { Bang, Whirr, Bite, Creak, Winch, Whip, Step, Thump, Clink };
void noise(Noise what,V point,int matter=0);
void want(World& w,moves::Move m,V grip,V normal={},float across=0);
void publish(World& w);
void camera(int&,int&,int&,int&,int&,int&);
void test(const char*);
void resetLines();
bool line(World& w,uint8_t* it,Input k);
bool rescue(World& w,uint8_t* it);
bool tug(Target t);
void release(uint8_t* it,bool leap=true) {
    V velocity=s.launch;
    // Boots on masonry when she lets go: she may take the wall itself (city_climb_wall.inl).
    if (leap && s.rope.n && len(s.rope.wall)>.5f) from_rope();
    if (s.rope.n) {
        s.tail=s.rope;
        s.loose=s.chain==-1 ? 22 : 0;
        velocity=s.rope.release();
        s.tail.v=s.tail.v*.35f+s.tail.wall*20;
        noise(Whip,s.tail.hand);
    }
    if (s.chain!=-1) s.letGo=10;
    s.up=0; s.ride=-1; s.chain=-1;
    if (leap) fall(it,velocity);
}
bool climbOver(World& w,uint8_t* it) {
    // Lift vertically clear before crossing the lip. The body passes
    // the same tests at every step, including the final standing place.
    V n=s.anchor.edge.normal;
    V top=s.anchor.p+down*9;
    V outside=top+n*116,inside=top-n*206;
    int t=++s.up;
    V p=t<=14 ? mix(s.mantle,outside-down*16,float(t)/14) :
        mix(outside-down*16,inside-down*16,float(t-14)/7);
    if (t==21) {
        float y=w.floor(inside);
        if (fabsf(y-inside.y)>48) { s.up=0; return true; }
        p.y=y;
    }
    V normal{};
    V safe=w.solid(w.feet,p,radius,normal);
    if (len(safe-p)>5 || w.ray(w.feet-down*400,p-down*400).hit ||
        w.ray(s.anchor.p,p-down*reach).hit || !place(w,it,safe)) { s.up=0; return true; }
    s.rope.hand=w.feet-down*reach;
    s.rope.length=s.rope.span();
    want(w,moves::Mantle,s.anchor.p,n);
    if (t>=21) {
        s.rope={}; s.up=0; s.holding=false;
        pose(it,game::ST_STOP,game::ANIM_STOP);
        landed();
    }
    return true;
}
bool swing(World& w,uint8_t* it,Input k) {
    if (s.up) return climbOver(w,it);
    Rope& r=s.rope;
    V wall=r.wall;
    if (len(wall)<.5f) {
        V n=s.anchor.edge.normal;
        float gap=dot(r.hand-s.anchor.p,n);
        if (len(n)>.5f && gap<165 && gap>=0 && r.hand.y>s.anchor.p.y) {
            V chest=w.feet-down*330;
            Hit hit=w.ray(chest,chest-n*200);
            if (hit.hit) wall=r.wall=n;
        }
    }
    V towards=unit(flat(r.pivot()-r.hand));
    if (len(wall)>.5f) towards=wall*-1;
    if (len(towards)<.1f) towards=facing(s.yaw);
    V right=cross(down,towards);
    if (len(wall)>.5f || !s.aiming) read<int16_t>(it,game::ITEM_ROT_Y)=int16_t(bearing(towards)/rad);
    if (k.ahead>0 && r.n==1 && r.span()<215 && s.anchor.edge.top && len(s.anchor.edge.normal)>.5f) {
        s.mantle=w.feet;
        return climbOver(w,it);
    }
    Keys keys;
    keys.drive=right*k.across;
    if (s.chain!=-1 || ((s.previous&game::IN_SLOW) && !s.aiming)) keys.drive=keys.drive+towards*k.ahead;
    else keys.reel=k.ahead*metre*(gear.quick?5.6f:4.f)/30;
    keys.push=k.jump;
    if (k.jump && len(wall)<.5f) { release(it); return true; }
    if (k.jump) noise(Thump,w.feet,s.anchor.edge.matter);
    if (!r.step(w,keys) || !place(w,it,r.hand+down*reach)) { release(it); return true; }
    if (s.chain!=-1) {
        V p=cityPoint(r.hand);
        city::wild::swing(s.chain,{p.x,p.y,p.z});
    }
    const V centre=cityPoint(r.hand+down*(reach-390));
    if (city::wild::here() ? city::wild::wet({centre.x,centre.y,centre.z}) :
        ((read<uint16_t>(roomAt(w.room),game::ROOM_FLAGS)&1) || (w.town && w.feet.y>5050))) {
        release(it); return true;
    }
    if (r.grounded && (r.impact>110 || keys.reel<0 || (r.ticks>6 && r.length-r.span()>60))) {
        // Hand the impact to the engine before it resolves ground contact.
        V v=r.v; v.y=hi(0,r.impact-gravity);
        release(it,false); fall(it,v); return true;
    }
    s.spin+=keys.reel/33;
    if (keys.reel && r.ticks%4==1) noise(Winch,r.hand);
    if (r.load>1 && (r.ticks%18)==0) noise(Creak,r.hand);
    if (len(wall)>.5f && fabsf(k.across)>.1f && r.ticks%8==0) noise(Step,w.feet,s.anchor.edge.matter);
    moves::Move m=k.jump?moves::WallPush:keys.reel>0?moves::RopeClimb:keys.reel<0?moves::RopeDown:
        len(wall)>.5f ? k.across<-.1f?moves::WallRunL:k.across>.1f?moves::WallRunR:moves::WallStand :
        len(r.v)>12?moves::RopeSwing:moves::RopeHang;
    want(w,m,r.hand,wall,k.across);
    return true;
}
void fire(V hand,V way,Target t) {
    s.shot.fire(hand,way,gear.range,t);
    s.breath=0; noise(Bang,hand);
#if __has_include("hook_model.h")
    hook_model::fired();
#endif
}
void flight(World& w,uint8_t* it,V hand) {
    Shot& b=s.shot;
    if (b.state==Flight::Idle) return;
    Flight old=b.state;
    const V start=cityPoint(b.head);
    Flight state=b.step(w,hand,gear.range);
    if (w.town && old==Flight::Out) { const V end=cityPoint(b.head); if (winter::strike(start.x,start.y,start.z,end.x,end.y,end.z) || // JOY winter
        loose::hook(start.x,start.y,start.z,end.x,end.y,end.z)) { b.state=Flight::Return; return; } }
    if (state==Flight::Bite) {
        // An open portal or a moving block may have changed in flight.
        Target t=b.target;
        if (!w.valid(hand,t)) {
            if (w.town && city::wild::limited()) noise(Clink,b.head);
            b.state=Flight::Return; return;
        }
        noise(Bite,b.head,t.edge.matter);
#if __has_include("hook_model.h")
        hook_model::bite({b.head.x,b.head.y,b.head.z});
#endif
        if (w.town && link().bite) link().bite(t.edge.pull,t.edge.id,t.p.x,t.p.y,t.p.z);
        if (tug(t)) { b.state=Flight::Return; return; }
        V v=s.rope.n ? s.rope.speed() : s.ride>=0 ? s.launch : speed(it);
        if (s.attached()) release(it,false);
        s.anchor=t; s.rope.attach(t.p,hand,v,gear.range);
        s.holding=true; b={};
        pose(it,game::ST_HANG,96);
    } else if (old==Flight::Out && state==Flight::Fall) noise(w.town && city::wild::limited()?Clink:Thump,b.head,b.matter);
    else if (state==Flight::Out && b.age%3==1) noise(Whirr,b.head);
}
void updateRoutes(World& w);
void clearOffers();
void checkLevel(World& w,bool inAir);
V moved(V a,const city::wild::Motion& m) {
    V p=cityPoint(a);
    auto q=m.point({p.x,p.y,p.z});
    return levelPoint({q.x,q.y,q.z});
}
V turned(V a,const city::wild::Motion& m) {
    auto q=m.vector({a.x,a.y,a.z});
    return {q.x,q.y,q.z};
}
void follow(Target& t,bool attached) {
    city::wild::Motion m;
    if (!t || t.edge.id>=-1 || t.edge.pull || !city::wild::follow(t.edge.id,m)) return;
    t.p=moved(t.p,m);
    t.edge.normal=turned(t.edge.normal,m);
    if (attached) {
        s.rope.point[0]=t.p;
        if (s.up) s.mantle=moved(s.mantle,m);
    } else s.shot.end=t.p;
}
#include "rescue_hook.inl" // JOY rescue
#include "zip_hook.inl" // JOY hill
bool control() {
    auto* it=game::lara_item();
    if (!it || !game::rooms() || rooms()<=0 || rooms()>game::MAX_ROOMS_SANITY) return false;
    Probes preserve;
    V p=position(it);
    World w{p,read<int16_t>(it,game::ITEM_ROOM),game::level()==0 && p.z>=488*1024 && cityphys::ready()};
    if (w.room<0 || w.room>=rooms()) return false;
    int now=field<int>(game::RVA_LEVEL_TIMER);
    if (s.roomsAt!=game::rooms() || s.level!=game::level() || now<s.clock || len(p-s.last)>1400) {
        if (s.roomsAt!=game::rooms() || s.level!=game::level() || now<s.clock) resetLines();
        zip::interrupt(); // JOY hill
        s={}; s.roomsAt=game::rooms(); s.level=game::level(); s.high=p.y;
        resetLevel(w); picture({});
    }
    s.clock=now; s.last=p;
    bool allowed=gear.allowed();
    rescueWorld(it,p); // JOY rescue
    if (!allowed && station::loan && w.town) { borrowed(w,it); return false; } // JOY rescue
    link().metres=allowed?int(gear.range/metre):0;
    // One can take the low end of a crane chain even before finding the hook.
    city::wild::P pivot{};
    float span=0;
    const V palmAt=cityPoint(p-down*reach);
    if (s.letGo>0) --s.letGo;
    if (on_wire(w,it)) return true; // JOY hill
    const bool grasp=w.town && city::wild::here() && !s.letGo && !s.attached() && !s.selected && s.shot.state==Flight::Idle &&
        (raw_input_flags()&(game::IN_ACTION_CLASSIC|game::IN_ACTION_MODERN)) && actkey::holder().who==actkey::Nobody;
    const int chain=grasp ? city::wild::chain({palmAt.x,palmAt.y,palmAt.z},pivot,span) : -1;
    if ((!allowed && s.chain==-1 && chain==-1) || !canPlay(it)) {
        clearOffers();
        if (s.showing() || s.blend>0) {
            if (s.holding && game::on_land() && !game::in_vehicle() && read<int16_t>(it,game::ITEM_HITPOINTS)>0)
                fall(it,s.rope.n?s.rope.speed():s.launch);
            s={}; link().selected=false; link().lens=1; picture({});
#if __has_include("hook_model.h")
            hook_model::publish({});
#endif
        }
        return false;
    }
    if (!s.seen) { levelStart(w); s.seen=true; }
    if (s.lastRescue>0) --s.lastRescue;
    checkLevel(w,airborne(it));
    updateRoutes(w);
    if (!airborne(it) && !s.attached()) {
        s.spent=s.save=false; s.high=p.y; landed();
    } else s.high=lo(s.high,p.y);
    Input k=controls(it);
    link().selected=s.selected;
    V hand=p-down*reach;
    if (w.town && city::wild::here()) {
        if (s.rope.n && s.anchor.edge.id<-1 && !city::wild::sound(s.anchor.edge.id)) release(it);
        if (s.shot.target && s.shot.target.edge.id<-1 && !city::wild::sound(s.shot.target.edge.id)) s.shot.target={};
        if (s.rope.n) follow(s.anchor,true);
        if (s.shot.state==Flight::Out) follow(s.shot.target,false);
        if (chain!=-1 && !k.let) {
            const V top=levelPoint({pivot.x,pivot.y,pivot.z});
            if (!w.ray(hand,top).hit) {
                s.chain=chain; s.holding=true;
                s.anchor={{top,top,{},cityphys::STEEL,chain,0,false},top,0};
                s.rope.attach(top,hand,speed(it),span);
                s.rope.length=span;
                pose(it,game::ST_HANG,96);
                k.jump=k.fire=false;
            }
        }
    }
    if (!allowed) { k.fire=false; s.aiming=s.selected=false; }
    if (s.loose>0) {
        --s.loose;
        if (!s.tail.step(w,{})) s.loose=0;
    }
    if (s.aiming || k.fire) s.lock=pick(w,hand,!s.aiming);
    if (k.let && s.attached()) {
        release(it); s.shot={};
        want(w,moves::RopeLeap,hand); publish(w); return true;
    }
    if (!s.attached() && !airborne(it)) {
        int state=read<int16_t>(it,game::ITEM_STATE);
        if (state>32 && (state<59 || state>64)) k.fire=false;
    }
    if (w.town && !s.attached() && s.shot.state==Flight::Idle &&
        rescueHands(w,k,hand)) return false; // JOY rescue
    if (k.fire && !s.up && s.shot.state==Flight::Idle) {
        fire(hand,command.at?unit(command.p-hand):s.aim,s.lock);
        command.best=command.at=false;
    }
    if (allowed && s.shot.state==Flight::Idle && !s.attached() && airborne(it)) rescue(w,it);
    flight(w,it,hand);
    bool owned=s.chain==-1 && line(w,it,k);
    if (!owned && s.rope.n) owned=swing(w,it,k);
    if (!owned && (s.aiming || s.shot.state==Flight::Out))
        want(w,s.shot.state==Flight::Out ? moves::FireHook:moves::AimHook,hand);
    publish(w);
    return owned;
}

void showLines(World& w,Picture& p);
V palm(World& w) {
    int32_t point[3]={0,34,0};
    using Joint=void(__fastcall*)(uint8_t*,int32_t*,int);
    reinterpret_cast<Joint>(game::RVA_JOINT_ABS_POS.at())(game::lara_item(),point,game::JOINT_HAND_R);
    V last{float(point[0]),float(point[1]),float(point[2])};
    return len(last-w.feet)<1050 ? last : w.feet-down*reach;
}
void publish(World& w) {
    s.blend=clamp(s.blend+((s.attached() || s.aiming)?.2f:-.16667f),0,1);
    clearOffers();
    Picture p;
    p.room=w.room;
    showLines(w,p);
    p.aiming=s.aiming; p.locked=bool(s.lock); p.mark=s.lock.p;
    p.weapon=s.ride!=runway && s.chain==-1 && s.showing() && (!s.loose || s.selected || s.attached() || s.shot.state!=Flight::Idle);
    if (station::working() && station::read().sim.stage!=station::Flying)
        p.weapon=p.aiming=false; // JOY rescue
    p.spin=s.spin;
    V hand=w.feet-down*reach;
    p.palm=p.weapon?palm(w):hand;
    p.aim=s.aim;
    if (s.rope.n && !s.aiming) p.aim=unit(s.rope.pivot()-p.palm);
    V up=unit(cross(cross(down,p.aim),p.aim));
    V mouth=p.palm+p.aim*175+up*37;
    p.way=p.aim; p.head=mouth; p.hook=p.weapon;
    auto rope=[&](const Rope& r,V end) {
        for (int i=1;i<r.n;++i) p.line(r.point[i-1],r.point[i]);
        if (w.ray(r.pivot(),end).hit) end=r.hand;
        if (!w.ray(r.pivot(),end).hit) p.line(r.pivot(),end,sag(w,r.pivot(),end,r.length-r.used()-len(end-r.pivot())));
    };
    if (s.loose) rope(s.tail,s.tail.hand);
    if (s.rope.n && s.chain==-1) {
        rope(s.rope,hand); p.head=s.anchor.p;
        p.way=unit(s.anchor.p-(s.rope.n>1?s.rope.point[1]:hand)); p.open=true;
    }
    if (s.shot.state!=Flight::Idle) {
        p.head=s.shot.head; p.open=s.shot.age>=2;
        p.way=unit(s.shot.end-hand);
        if (w.ray(mouth,p.head).hit) mouth=hand;
        if (!w.ray(mouth,p.head).hit)
            p.line(mouth,p.head,sag(w,mouth,p.head,s.shot.state==Flight::Out ? 6.f:50.f));
        else p.hook=false;
    }
#if __has_include("hook_model.h")
    hook_model::Pose model;
    model.held=p.weapon; model.away=s.rope.n || s.shot.state!=Flight::Idle; model.open=p.open;
    model.palm={p.palm.x,p.palm.y,p.palm.z}; model.aim={p.aim.x,p.aim.y,p.aim.z};
    model.up={up.x,up.y,up.z}; model.eye={p.head.x,p.head.y,p.head.z};
    model.flight={p.way.x,p.way.y,p.way.z}; model.spin=p.spin;
    hook_model::publish(model);
    p.weapon=p.hook=false;
#endif
    picture(p);
}

// LookAt, after the chase camera and before the world builds its matrices.
void camera(int& x,int& y,int& z,int& tx,int& ty,int& tz) {
    if (s.ride==runway) {
        link().lens=1;
        const auto cable=zip::frame();
        if (!cable.aboard || cable.hand) return;
        // Follow the wire tangent, never the pendulum or the head. A
        // chase-camera obstruction near the railway must not collapse
        // the follow distance. Ease out of the dive before dismount.
        const auto& rail=cable.wire;
        const float dist=float(cable.at);
        const float nearEnd=clamp((rail.length-dist)/42.f,0,1);
        const float fast=clamp(zip::speed()/34.f,0,1);
        const V axis={rail.dx,0,rail.dz}, across={rail.dz,0,-rail.dx};
        const V railPoint=levelPoint({(rail.x+dist*rail.dx)*metre,
            float(rail.loaded(dist)-zip::bar)*metre,(rail.z+dist*rail.dz)*metre});
        const V ahead=unit(axis+down*(.085f+.19f*nearEnd));
        const V centre=railPoint+down*380;
        const V eye=centre-ahead*(1880+860*fast)-down*305+across*(255+180*fast);
        const V target=centre+ahead*(310+990*fast);
        x=int(eye.x); y=int(eye.y); z=int(eye.z);
        tx=int(target.x); ty=int(target.y); tz=int(target.z);
        return;
    }
    if (!s.aiming && !s.attached() && s.blend<=0) { link().lens=1; return; }
    uint8_t* it=game::lara_item();
    if (!it || s.roomsAt!=game::rooms() || s.level!=game::level()) { link().lens=1; return; }
    Probes keep;
    V p=position(it);
    World w{p,read<int16_t>(it,game::ITEM_ROOM),s.level==0 && p.z>=488*1024 && cityphys::ready()};
    V hand=p-down*reach, focus=p-down*520;
    V v=s.rope.n?s.rope.speed():s.launch;
    float speedK=clamp(len(v)/165,0,1), blend=s.blend;
    const V eye0{float(x),float(y),float(z)}, look0{float(tx),float(ty),float(tz)};
    V eye,look;
    if (s.aiming) {
        eye=hand-s.aim*915+unit(cross(down,s.aim))*265-down*75; look=hand+s.aim*4600;
        if (blend<=.2f || len(s.eye-focus)>5000) { s.eye=eye; s.look=look; }
        s.eye=mix(s.eye,eye,.78f); s.look=mix(s.look,look,.78f);
        eye=mix(eye0,s.eye,blend); look=mix(look0,s.look,blend);
    } else {
        // On the rope the lens stands farther off, the more the faster she goes. Which way it looks stays with the mouse.
        const V d=unit(look0-eye0);
        const float far_=len(look0-eye0);
        s.off=blend<=.2f || s.off<1 ? 1730.f : s.off+(1730+speedK*750-s.off)*.12f;
        eye=mix(eye0,focus-d*s.off,blend); look=eye+d*far_;
        s.eye=eye; s.look=look;
    }
    const V was=eye;
    V side=unit(cross(down,eye-focus))*54;
    for (V offset : {V{},side,side*-1,down*-56,down*56}) {
        Hit h=w.ray(focus,eye+offset);
        if (h.hit) eye=focus+unit(eye-focus)*hi(0,len(h.p-focus)-110);
    }
    if (!s.aiming) look=look+eye-was;
    x=int(eye.x); y=int(eye.y); z=int(eye.z);
    tx=int(look.x); ty=int(look.y); tz=int(look.z);
    float tanV=field<float>(game::RVA_FOV_TAN);
    link().lens=tanV>.1f && tanV<2 ? tanV/tanf(atanf(tanV)+blend*speedK*.06981317f):1.f;
}
#include "hook_sound.inl"

// One contact order per game tick. Coordinates are level units throughout.
void want(World& w,moves::Move move,V grip,V normal,float across) {
    moves::Want poseWant;
    poseWant.move=move;
    poseWant.yaw=read<int16_t>(game::lara_item(),game::ITEM_ROT_Y)*rad;
    V side=facing(poseWant.yaw+1.57079633f);
    (w.feet-down*382).put(poseWant.body);
    normal.put(poseWant.normal);
    poseWant.dir[0]=across;
    poseWant.dir[1]=move==moves::RopeClimb?1.f:move==moves::RopeDown?-1.f:0.f;
    if (move==moves::Mantle) poseWant.phase=s.up/21.f;
    if (move==moves::RopeSwing) poseWant.phase=.5f+.5f*dot(unit(s.rope.hand-s.rope.pivot()),side);
    if (move==moves::AimHook || move==moves::FireHook) {
        poseWant.yaw=s.yaw; poseWant.pitch=s.pitch;
        V right=facing(s.yaw+1.57079633f);
        V palmAt=grip+right*108+s.aim*145+down*55;
        palmAt.put(poseWant.hand[1]);
        (palmAt+s.aim*124-down*13).put(poseWant.hand[0]);
        poseWant.held=3;
    } else if (move!=moves::RopeLeap && move!=moves::Land) {
        V lineUp=s.rope.n?unit(s.rope.pivot()-grip):down*-1;
        for (int i=0;i<2;++i) {
            V mark=move==moves::Mantle || move==moves::SlideLine ? grip+side*(i?100.f:-100.f) :
                grip+lineUp*(i?6.f:68.f);
            mark.put(poseWant.hand[i]);
            if (len(normal)>.5f && !s.up && move!=moves::WallPush) {
                V sole=w.feet+side*(i?78.f:-78.f)-down*(i?96.f:166.f);
                Hit h=w.ray(sole,sole-normal*204);
                if (h.hit) { h.p.put(poseWant.foot[i]); poseWant.held|=uint8_t(4<<i); }
            }
        }
        poseWant.held|=3;
    }
    moves::want(poseWant);
}
void test(const char* cmd) {
    if (!strncmp(cmd,"rescue ",7)) { ::trmod::rescue::test(cmd+7); return; } // JOY rescue
    char word[24]={};
    int ticks=1;
    if (sscanf_s(cmd,"%23s %d",word,unsigned(sizeof word),&ticks)<1) return;
    if (!strcmp(word,"give")) { gear.given=true; gear.ties=true; log("hook: lent for this test"); }
    else if (!strcmp(word,"state")) {
        V v=s.rope.n?s.rope.speed():s.launch;
        log("hook: level %d, flight %d, attached %d, hand %.1f %.1f %.1f, v %.2f %.2f %.2f, bends %d, length %.1f, edge %.1f %.1f %.1f, mantle %d, ride %d",
            s.level,int(s.shot.state),int(s.attached()),s.rope.hand.x,s.rope.hand.y,s.rope.hand.z,v.x,v.y,v.z,
            s.rope.n?s.rope.n-1:0,s.rope.length,s.anchor.p.x,s.anchor.p.y,s.anchor.p.z,s.up,s.ride);
    } else if (!strcmp(word,"best")) command.best=true;
    else if (!strcmp(word,"at")) {
        V p;
        if (sscanf_s(cmd,"at %f %f %f",&p.x,&p.y,&p.z)==3 && len(p)<3000000) { command.p=p; command.at=true; }
    } else {
        command.ticks=ticks<1?1:ticks>7200?7200:ticks;
        command.flags=!strcmp(word,"up")?1:!strcmp(word,"down")?2:!strcmp(word,"left")?4:
            !strcmp(word,"right")?8:!strcmp(word,"let")?4096:!strcmp(word,"push")?16:!strcmp(word,"tie")?128:0;
    }
}
#include "hook_levels.inl"
#include "hook_lines.inl"
void clearOffers() { routes.added=0; }
void updateRoutes(World& w) { routes.update(w); }
void checkLevel(World& w,bool inAir) {
    if (level.number>=0 && level.flip!=field<int>(game::RVA_FLIP_STATUS)) levelStart(w);
    if (inAir && level.tracking && !s.attached()) crossed(w,w.feet);
}
bool init() {
    gear.have=cfg_int(L"hook",L"have",0)!=0;
    gear.key=cfg_vk(L"hook",L"key",L"J");
    gear.ties=cfg_int(L"hook",L"tied",0)!=0;
    gear.felt=cfg_int(L"hook",L"felt",0)!=0;
    gear.quick=cfg_int(L"hook",L"winch",0)!=0;
    gear.range=metre*(cfg_int(L"hook",L"rope",0)?30.f:22.f);
    hook_mod.on=cfg_int(L"hook",L"default_on",1)!=0;
    Link& l=link();
    l.control=control; l.camera=camera; l.test=test; l.pace=pace; l.audio=audio;
    wall_link().attached=busy;
#if __has_include("hook_kept.h")
    wall_link().chalk=hook_kept::chalk;
#endif
    return true;
}
}
bool busy() { return s.attached(); }
void through(const city::wild::Motion& m,bool reset) {
    if (reset) {
        if (s.holding) pose(game::lara_item(),game::ST_STOP,game::ANIM_STOP);
        zip::interrupt(); // JOY hill
        s={}; picture({}); link().lens=1; link().selected=false;
        return;
    }
    // The next control tick must not mistake this for a level change.
    s.last=moved(s.last,m); s.eye=moved(s.eye,m); s.look=moved(s.look,m);
    s.launch=turned(s.launch,m); s.aim=turned(s.aim,m); s.yaw+=m.yaw;
    s.mantle=moved(s.mantle,m); s.high+=m.from.y-m.to.y;
    for (auto* r : {&s.rope,&s.tail}) if (r->n) {
        for (int i=0;i<r->n;++i) r->point[i]=moved(r->point[i],m);
        r->hand=moved(r->hand,m); r->v=turned(r->v,m);
        r->wall=turned(r->wall,m); r->motor=turned(r->motor,m);
    }
    for (auto* t : {&s.anchor,&s.lock,&s.shot.target}) if (*t) {
        t->p=moved(t->p,m);
        t->edge.normal=turned(t->edge.normal,m);
        t->edge.id=-1;
    }
    if (s.shot.state!=Flight::Idle) {
        s.shot.head=moved(s.shot.head,m); s.shot.end=moved(s.shot.end,m);
        s.shot.speed=turned(s.shot.speed,m);
    }
}
void fitting(int kind,int id,float x,float y,float z) {
    if (routes.added<128) routes.extra[routes.added++]={kind,id,{x,y,z}};
}
bool pulled(int kind,int id) {
    if (routes.pullTime<=0 || routes.tug.kind!=kind || routes.tug.id!=id) return false;
    routes.pullTime=0; return true;
}
} // hook
Mod hook_mod={"hook","Line thrower everywhere",hook::init,nullptr,nullptr,nullptr,true,false,BOTH_GAMES};
} // trmod
