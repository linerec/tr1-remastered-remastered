// JOY beacon. One set of moving parts shared by contact, drawing and the offline walk.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "beacon.h"
#include "city_gl.h"
#include "city_physics.h"
#include "city_walls.h"
#include <mutex>
#include <sstream>
#ifndef TOYS_OFFLINE
#include "common.h"
#include "game_tr1.h"
#include "city_sound.h"
#include "machine_hooks.h"
#endif

namespace trmod { namespace beacon {
namespace {
Plan site{};
Ride now{},was{};
struct Picture { Plan p; Ride a,b; Colour light; };
Picture picture{};
std::mutex lock;
Colour manual=Auto;
float factor=1;
P last{},residual{};
bool settled=true,pressed=false;
int eye=-1;
float yaw=0,pitch=0,zoom=4;
P local(P p) {
    return {(p.x-site.centre.x)/M,(p.y-site.centre.y)/M,(p.z-site.centre.z)/M};
}
P city_at(P q) {
    return {site.centre.x+q.x*M,site.centre.y+q.y*M,site.centre.z+q.z*M};
}
P polar(float a,float r,float y) { return {r*sinf(a),y,r*cosf(a)}; }
void sound(const char* name,P p) {
#ifndef TOYS_OFFLINE
    const float at[]={p.x,p.y,p.z};
    citysound::play(name,at,.52f);
#else
    (void)name; (void)p;
#endif
}
void scope(int i) {
    if (eye==i) return;
    eye=i;
    wheel()=0;
    if (i>=0) {
        yaw=site.lens[i].bearing; pitch=-.245f; zoom=4;
        sound("monitor_beep",city_at(polar(yaw,site.lens[i].r,site.lens[i].y+1.4f)));
    }
    scope_open()=i>=0;
#ifndef TOYS_OFFLINE
    input_gate_set(0x20000,i>=0);
    wheel_camera_mouse(i>=0);
    if (i>=0) input_gate_take_shut();
    int dx,dy;
    input_gate_mouse(&dx,&dy);
    machines::hooks().lens=i>=0?zoom:1.f;
#endif
}
void aim(P p,bool action) {
    const Scope s=site.lens[eye];
    P c=polar(s.bearing,s.r,s.y);
    if (action || std::hypot(c.x-p.x,c.z-p.z)>2 || fabsf(c.y-p.y)>1) { scope(-1); return; }
#ifndef TOYS_OFFLINE
    if (!game_focused() || (GetAsyncKeyState(VK_ESCAPE)&0x8000)) { scope(-1); return; }
    int dx,dy;
    input_gate_mouse(&dx,&dy);
    wheel_camera_mouse(true);
    zoom=std::clamp(zoom+float(wheel().exchange(0)),1.5f,14.f);
    yaw=std::clamp(yaw+float(dx)*.003f/zoom,s.bearing-1.44f,s.bearing+1.44f);
    pitch=std::clamp(pitch-float(dy)*.003f/zoom,-1.25f,.71f);
    machines::hooks().lens=zoom;
#endif
}
constexpr unsigned colours[]={0xffdcfbff,0xff2499ff,0xffff892b,0xff1828ff,0xffff4fb5};
bool level(float a,float b) { return fabsf(a-b)<.001f; }
const Ride& under() { return settled?now:was; }
}
void ring(Colour c) { manual=c; }
void lights(std::vector<city::GuestLamp>& out,const float* view) {
    Picture f;
    { const std::lock_guard<std::mutex> guard(lock); f=picture; }
    if (!f.p.w || out.size()>46) return;
    P p=f.p.centre;
    float x=p.x-180*1024,z=p.z+488*1024;
    float a=atan2f(view[0]-x,view[2]-z);
    if (hypotf(view[0]-x,view[2]-z)<60*M) return;
    city::GuestLamp l{};
    l.at[0]=x+4.15f*M*sinf(a); l.at[1]=2560-p.y-111*M; l.at[2]=z+4.15f*M*cosf(a);
    l.reach=1500; l.power=2.3f;
    for (int j=0;j<3;++j) {
        float v=float((colours[f.light]>>(8*j))&255u)/255;
        l.rgb[j]=v*v;
    }
    out.push_back(l);
    l.at[0]=x; l.at[1]=2560-p.y-150*M; l.at[2]=z;
    l.rgb[0]=1; l.rgb[1]=.018f; l.rgb[2]=.008f; l.reach=690;
    out.push_back(l);
}
void load(toys::Sections get) {
    scope(-1);
    site={}; factor=1; manual=Auto; now={}; settled=true; pressed=false;
    last=residual={};
    size_t n=0;
    const void* data=get?get("BCN1",n):nullptr;
    if (data && n==sizeof(Plan)) {
        std::memcpy(&site,data,n);
        now.y=site.level[0];
        now.cradle=tau*.25f;
    }
    was=now;
    const std::lock_guard<std::mutex> guard(lock);
    picture={site,was,now,White};
}
void advance(P focus,int day) {
    if (!site.w) return;
    P q=local(focus);
    if (eye>=0) {
        bool leave=false;
#ifndef TOYS_OFFLINE
        const unsigned keys=raw_input_flags()|input_gate_take_shut();
        const bool down=(keys&(tr1::IN_ACTION_CLASSIC|tr1::IN_ACTION_MODERN))!=0 || (GetAsyncKeyState('E')&0x8000);
        leave=down && !pressed;
        pressed=down;
#endif
        aim(q,leave);
    }
    const float step=std::hypot(last.x-q.x,last.z-q.z);
    const bool push=q.y<2 && std::hypot(q.x,q.z-site.door)<site.vane+.36f && step<.38f;
    if (push && step>.006f && std::hypot(last.x,last.z-site.door)>=site.vane+.36f)
        sound("lift_doors",focus);
    if (fabsf(q.x)<1.5f && q.z<site.z-site.d && q.z>site.z-site.d-2 && level(now.y,site.level[now.goal])) {
        for (int i=0;i<4;++i) if (fabsf(q.y-site.level[i])<.12f) {
            now.goal=i;
            now.y=site.level[i];
        }
    }
    last=q;
    was=now;
    // Each user pushes the nearest leaf, walking either way. Keep the centre of the
    // sector on her side of the spindle and let the leaves coast as she lets go.
    if (push && step>.002f) {
        const float gap=tau/3;
        const float off=remainderf(atan2f(q.x,q.z-site.door)-now.door-gap*.5f,gap);
        now.swing=std::clamp(off,-step*2.8f,step*2.8f);
    } else if (push) now.swing*=.28f;
    now.tick(site,factor,0);
    if (!level(was.y,now.y) && level(now.y,site.level[now.goal]))
        sound("lift_bell",city_at({0,now.y+2,site.z}));
    settled=false;
    const std::lock_guard<std::mutex> guard(lock);
    picture={site,was,now,manual==Auto?forecast(day):manual};
}
bool carry(P& feet) {
    if (!site.w) return false;
    P p=local(feet);
    if (!was.carry(site,now,p)) return false;
    feet=city_at(p);
    return true;
}
bool contact(P& feet,bool action,bool free,bool air,bool down) {
    if (!site.w || eye>=0) return false;
    settled=true;
    bool use=action && !pressed;
    pressed=action;
    if (!free || air) { residual={}; return false; }
    P q=local(feet);
    if (use) {
        if (now.inside(site,q) && level(now.y,site.level[now.goal]) && fabsf(q.y-now.y)<.1f) {
            now.goal+=down?(now.goal>0?-1:3):(now.goal<3?1:-3);
            sound("lift_doors",feet);
        } else if (fabsf(q.y-site.level[1])<.13f && now.basket(site,q)) {
            now.running=!now.running;
            sound("clank",feet);
        } else for (int i=0;i<8;++i) {
            const Scope& s=site.lens[i];
            P c=polar(s.bearing,s.r,s.y);
            if (fabsf(q.y-s.y)<.18f && hypotf(q.x-c.x,q.z-c.z)<1.13f) { scope(i); break; }
        }
    }
    if (!beacon::carry(feet)) { residual={}; return false; }
    // Level item positions are integers. Keep the fractions at 5 cm/s.
    feet.x+=residual.x; feet.z+=residual.z;
    residual={feet.x-roundf(feet.x),0,feet.z-roundf(feet.z)};
    return true;
}
bool carries(float x,float y,float z) {
    if (!site.w) return false;
    P q=local({x,y,z});
    return under().carry(site,under(),q);
}
void floor(float x,float y,float z,bool air,float& best) {
    if (!site.w) return;
    P q=local({x,y,z});
    const Ride& state=under();
    float h=state.inside(site,q)?state.y:state.basket(site,q)?site.level[1]:-1e8f;
    if (h<=q.y+(air?.39f:.25f)) best=(std::max)(best,h*M+site.centre.y);
}
void nearby(float x0,float z0,float x1,float z1,float low,float high,void* ctx,toys::Visit fn) {
    if (!site.w || x0>site.centre.x+15*M || x1<site.centre.x-15*M ||
        z0>site.centre.z+15*M || z1<site.centre.z-15*M) return;
    using namespace cityphys;
    int index=-350000;
    auto box=[&](P c,float angle,float w,float d,float height,bool glass=false) {
        c=city_at(c);
        const float r=(w+d)*M;
        if (c.x-r>x1 || c.x+r<x0 || c.z-r>z1 || c.z+r<z0 || c.y>high || c.y+height*M<low) return;
        walls::Outline o{};
        o.low=c.y; o.high=c.y+height*M; o.kind=glass?WALL:BUILDING;
        o.index=index--; o.matter=glass?GLASS:STEEL;
        float cs=cosf(angle)*M,sn=sinf(angle)*M;
        for (int j=0;j<4;++j) {
            float a=(j==0 || j==3)?-w:w,b=j<2?-d:d;
            o.x[j]=c.x+a*cs+b*sn; o.z[j]=c.z-a*sn+b*cs; o.cover[j]=-1e9f;
        }
        o.n=4; walls::normals(o); fn(ctx,o);
    };
    const Ride& state=under();
    float face=site.z-site.d;
    box({0,state.y-.14f,site.z},0,site.w,site.d,.14f);
    box({0,state.y+2.44f,site.z},0,site.w,site.d,.12f);
    for (float h:site.level) if (!level(h,state.y) || !level(h,site.level[state.goal]))
        box({0,h,face},0,site.w,.031f,2.5f,true);
    if (!level(state.y,site.level[state.goal])) box({0,state.y,face+.06f},0,site.w,.025f,2.42f,true);
    box({0,site.level[0],site.door},0,.082f,.082f,3.33f);
    float h=site.level[1],a=state.cradle;
    if (site.centre.y+(h-1)*M>high || site.centre.y+(h+2)*M<low) return;
    box(polar(a,site.track,h-.17f),a,site.half,site.depth,.17f);
    box(polar(a,site.track+site.depth,h),a,site.half,.03f,1.14f);
    for (float s:{-1.f,1.f}) {
        P c=polar(a,site.track,h);
        c.x+=s*(site.half-.08f)*cosf(a); c.z-=s*(site.half-.08f)*sinf(a);
        box(c,a,.03f,site.depth,1.14f);
    }
    for (int i=0;i<16;++i) {
        a=state.turn+tau*float(i)/16;
        P c=polar(a,site.table,h);
        box(c,a,.47f,.47f,.82f);
        for (float s:{-1.f,1.f}) box({c.x+s*.971f*cosf(a),h,c.z-s*.971f*sinf(a)},a,.23f,.23f,.51f);
    }
}
void draw(std::vector<city::Moving>& out,float share) {
    Picture f;
    { const std::lock_guard<std::mutex> guard(lock); f=picture; }
    const Plan& p=f.p;
    if (!p.w) return;
    auto add=[&](int id,P at,float a=0,unsigned tint=0xffffffff) {
        city::Moving m{};
        m.p[0]=p.centre.x+M*at.x; m.p[1]=p.centre.y+M*at.y; m.p[2]=p.centre.z+M*at.z;
        m.scale=1; m.mesh=unsigned(p.id[id]); m.q[1]=sinf(a*.5f); m.q[3]=cosf(a*.5f);
        m.tint=tint; m.seed=id>=5?0x50524f4du:1966u; // existing coloured lantern material
        out.push_back(m);
    };
    auto angle=[&](float a,float b) { return a+share*remainderf(b-a,tau); };
    const float y=f.a.y+share*(f.b.y-f.a.y);
    add(0,{0,p.level[0],p.door},angle(f.a.door,f.b.door));
    add(1,{0,y,p.z});
    for (float h:p.level) if (!level(h,f.b.y) || !level(h,p.level[f.b.goal])) add(2,{0,h,p.z-p.d});
    if (!level(f.b.y,p.level[f.b.goal])) add(2,{0,y,p.z-p.d+.06f});
    add(3,{0,p.level[1],0},angle(f.a.turn,f.b.turn));
    float a=angle(f.a.cradle,f.b.cradle);
    add(4,polar(a,p.track,p.level[1]),a);
    add(5+int(f.light),{},0,colours[f.light]);
}
bool camera(int& x,int& y,int& z,int& tx,int& ty,int& tz) {
    if (eye<0) return false;
    Scope s=site.lens[eye];
    P p=city_at(polar(s.bearing,s.r+.49f,s.y+1.52f));
    x=int(roundf(p.x))-180*1024; y=2560-int(roundf(p.y)); z=int(roundf(p.z))+488*1024;
    tx=x+int(4096*sinf(yaw)*cosf(pitch)); ty=y-int(4096*sinf(pitch)); tz=z+int(4096*cosf(yaw)*cosf(pitch));
    return true;
}
bool test(std::istream& in,double* warp) {
    if (!site.w) return false;
    std::string op,arg;
    int i=-1;
    in>>op;
    if (op=="turn") {
        float v;
        if (in>>v && v>=0 && v<=300) factor=v;
    } else if (op=="lift") {
        in>>arg;
        if (arg=="floor") in>>i;
        else if (arg=="up") i=(std::min)(3,now.goal+1);
        else if (arg=="down") i=(std::max)(0,now.goal-1);
        if (i>=0 && i<=3) now.goal=i;
    } else if (op=="ring") {
        in>>arg;
        const char* names[]={"white","amber","blue","red","violet","auto"};
        for (int n=0;n<6;++n) if (arg==names[n]) ring(Colour(n));
    } else if (op=="cradle") now.running=!now.running;
    else if (op=="scope" || op=="mast") {
        P p={0,site.mast,-1};
        float a=tau*.5f;
        if (op=="scope") {
            if (!(in>>i) || i<0 || i>=8) { scope(-1); return false; }
            const Scope& s=site.lens[i];
            a=s.bearing; p=polar(a,s.r-.69f,s.y);
        }
        p=city_at(p);
        warp[0]=p.x-180*1024; warp[1]=2560-p.y; warp[2]=p.z+488*1024; warp[3]=a*360/tau;
        scope(i);
        return true;
    }
    return false;
}
} }
