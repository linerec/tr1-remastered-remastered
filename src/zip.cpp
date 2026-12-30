#define NOMINMAX
#include "zip.h"
#include "city_gl.h"
#include "city_data.h"
#include "common.h"
#include <cstring>
#include <mutex>

namespace trmod { namespace zip {
namespace {
constexpr float M=434, pi=3.14159265f;
Frame state;
// Toy transforms are published before the hook controller advances the
// rider. Publish the cable with the hands instead of losing a full tick.
std::mutex rideLock;
Frame contact;
void syncGrip() {
    const std::lock_guard<std::mutex> guard(rideLock);
    contact=state;
}
Ride rider;
bool drop=false, seek=false;
int recover=0;
void pose(Pose& p) {
    const Wire& w=state.wire;
    const double s=state.at;
    p.x=float((w.x+s*w.dx)*M); p.z=float((w.z+s*w.dz)*M);
    p.y=float((w.loaded(s)-(state.hand?0:bar))*M);
    p.yaw=std::atan2(w.dx,w.dz);
    p.pitch=float(rider.swing); p.roll=float(rider.side);
    p.grade=float(w.grade(s)); p.speed=float(rider.speed);
    p.braking=float(rider.boot); p.bar=!state.hand;
}
}
void load(const void* data,size_t bytes) {
    state={}; rider={}; recover=0; drop=seek=false;
    syncGrip();
    if (!data || bytes!=sizeof(Wire)) return;
    Wire w;
    std::memcpy(&w,data,sizeof w);
    if (w.length>20 && w.length<1500 && w.runout>0 && w.runout<w.length &&
        std::abs(std::hypot(w.dx,w.dz)-1)<.001f && std::isfinite(w.high+w.low+w.dip+w.rise+w.x+w.z))
        state.wire=w;
}
Frame frame() { return state; }
float speed() { return state.aboard && !state.hand ? float(rider.speed) : 0; }
void leave() {
    if (state.aboard && !state.hand) state.returning=state.was=state.at;
    state.aboard=state.hand=false;
    state.at=state.old=0;
    drop=seek=false;
    recover=12;
    syncGrip();
}
void interrupt() {
    if (state.aboard && !seek) leave();
}
bool step(float x,float y,float z,bool grab,bool let,bool brake,int climb,float wind,Pose& p) {
    const Wire& w=state.wire;
    if (!w.length) return false;
    state.was=state.returning;
    state.returning=(std::max)(0.,state.returning-12./30);
    if (recover) --recover;
    if (!state.aboard) {
        if (!grab || recover) return false;
        const double u=x/M-w.x,v=z/M-w.z,h=y/M;
        const double s=u*w.dx+v*w.dz;
        if (std::abs(u*w.dz-v*w.dx)>.65) return false;
        const bool start=s>=-1.25 && s<=.56 && std::abs(w.high-bar-reach-h)<.64;
        if (!start && (s<1 || s>w.length-.6 || std::abs(w.height(s)-h-1.70)>.88)) return false;
        rider={}; state.aboard=true; state.hand=!start;
        if (state.hand) { rider.at=s; rider.speed=0; }
        state.at=state.old=rider.at;
    }
    state.old=state.at;
    if (!seek && !let && !drop) {
        if (state.hand) {
            rider.speed=climb*.86;
            rider.at=std::clamp(rider.at+rider.speed/30.,1.,w.length-.6);
        } else rider.advance(w,1./30,brake,wind);
    }
    state.at=rider.at;
    pose(p);
    seek=false;
    p.arrived=rider.stopped && !state.hand && w.length-state.at<1.;
    p.release=let || drop || rider.stopped;
    if (!p.release) syncGrip();
    if (p.release) leave();
    return true;
}
bool test(const char* cmd,double seconds,double out[4]) {
    const Wire& w=state.wire;
    if (!w.length) return false;
    if (!std::strcmp(cmd,"state")) {
        log("zip: %s %.3fs %.2f/%.2fm %.2fm/s empty %.1fm",state.hand?"hands":state.aboard?"bar":"idle",
            rider.time,state.at,w.length,rider.speed,state.returning);
    } else if (!std::strcmp(cmd,"let go")) drop=state.aboard;
    else if (!std::strcmp(cmd,"start") || !std::strcmp(cmd,"at")) {
        rider={};
        if (!std::strcmp(cmd,"at")) rider.advance(w,std::clamp(seconds,0.,90.));
        state.at=state.old=rider.at;
        state.aboard=seek=true; state.hand=drop=false;
        Pose q;
        pose(q);
        out[0]=q.x+city::kX*1024; out[1]=2560-q.y+reach*M; out[2]=q.z+city::kZ*1024; out[3]=q.yaw*180/pi;
        return true;
    }
    return false;
}

// A moving kink in the 16 mm wire, exactly under the trolley. Segments are
// modelled along -z, centred, six metres long. Scale also sets the diameter.
void draw(const Frame& published,std::vector<city::Moving>& out,float share) {
    Frame f=published;
    {
        const std::lock_guard<std::mutex> guard(rideLock);
        if (contact.aboard || published.aboard) f=contact;
    }
    const auto& w=f.wire;
    if (!w.length) return;
    static const city::File* file=nullptr;
    static int wire=-1,shortWire=-1,cart=-1;
    if (file!=city::file()) {
        file=city::file(); wire=city::prop("hill_strand"); shortWire=city::prop("hill_tail"); cart=city::prop("hill_cart");
    }
    if (wire<0 || shortWire<0 || cart<0) return;
    const double s=f.old+(f.at-f.old)*share;
    const float yaw=std::atan2(w.dx,w.dz)+pi, c=std::cos(.5f*yaw), b=std::sin(.5f*yaw);
    auto put=[&](int mesh,double d,double y,float tilt,float scale,double side=0.) {
        const float sn=std::sin(.5f*tilt), cs=std::cos(.5f*tilt);
        out.push_back({{float(M*(w.x+w.dx*d+w.dz*side)),float(M*y),float(M*(w.z+w.dz*d-w.dx*side))},
                       {c*sn,b*cs,-b*sn,c*cs},uint32_t(mesh),~0u,1994,0,scale});
    };
    auto h=[&](double d){ return w.height(d)-w.sag(d,s); };
    auto run=[&](double a,double end,double spacing) {
        const int n=int(std::ceil((end-a)/spacing));
        double x=a,y=h(a);
        for (int i=1;i<=n;++i) {
            const double d=a+(end-a)*i/n, next=h(d);
            const bool tail=a>0;
            put(tail ? shortWire : wire,(x+d)*.5,(y+next)*.5,float(std::atan2(next-y,d-x)),
                float(std::hypot(next-y,d-x)/(tail ? 2 : 6)));
            x=d; y=next;
        }
    };
    const double join=w.length-w.runout;
    run(0,join,5.7);
    run(join,w.length,2.);
    if (!f.hand) put(cart,s,h(s),0,1);
    if (s>2 || f.hand) put(cart,0,w.high,0,1);
    const double back=f.was+(f.returning-f.was)*share;
    if (back>0) put(cart,back,w.height(back)+.38,0,1,.74);
}
} }
