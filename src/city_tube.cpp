#include "city_tube.h"
#include "city_deep_air.h"
#include <limits>

namespace trmod { namespace city { namespace deep {
namespace {
constexpr float pi = 3.14159265f, half = kCars*kCar*.5f;
constexpr float never = std::numeric_limits<float>::infinity();

struct Passing {
    int line = -1;
    float since = 0, speed = 0;
    bool empty = false, runs = false;
};

// A ride takes longer than the length available for walking. Show its central
// 64 metres at line speed, with the rest of the journey beyond the mouths.
Passing passage(const Travel& t, int n, int bore) {
    if (n<1 || n>=kStops || unsigned(bore)>1) return {};
    const int line = 2*(n-1)+3*bore;
    if (t.night()) {
        if (n==1 && !bore && t.midnight>=0) return {line,t.midnight-31,3.4f,true,true};
        return {};
    }
    const Train a=run(line,t.clock);
    const float centre=kGo+.5f*stops[n-1].seconds;
    float since=a.phase-centre;
    if (since<-kEvery*.5f) since+=kEvery;
    return {line,since,Travel::ahead_of(line)*13.6f,false,t.goes[line] && t.full};
}
int find_no(const char* s) {
    return !std::strncmp(s,"tr_find",7) && s[7]>='1' && s[7]<='5' ? s[7]-'1' : -1;
}
}

int tube_number(const char* s) {
    return s && !std::strncmp(s,"kt_",3) && s[3]>='1' && s[3]<='5' && !s[4] ? s[3]-'0' : 0;
}
float tube_level(int n, float x) {
    return n==2 ? -.1f*(clamp(x+24,0,20)+clamp(x-4,0,20)) : 0;
}
TubeTrain in_tunnel(const Travel& t, int n, int bore) {
    const Passing p=passage(t,n,bore);
    if (!p.runs) return {};
    const float middle=p.since*p.speed, bow=bore ? -half : half;
    TubeTrain q;
    q.line=p.line; q.x=middle+bow; q.speed=p.speed; q.rear=middle-bow;
    q.z=bore ? -19.f : -9.f; q.empty=p.empty;
    q.there=std::fabs(middle)<=76+half;
    return q;
}
float tube_seconds(const Travel& t, int n, int bore, float x) {
    const Passing p=passage(t,n,bore);
    if (p.line<0 || !t.full) return never;
    float wait=(x+(bore ? half : -half))/p.speed-p.since;
    if (p.empty) return wait>=0 ? wait : never;
    if (wait<0) wait+=kEvery;
    if (!p.runs && run(p.line,t.clock+wait).serial==run(p.line,t.clock).serial) wait+=kEvery;
    return shut(t.hour+wait*t.rate/3600) ? never : wait;
}

// It pushes the air before it and pulls it along behind.
float tube_draught(const Travel& t, int n, const Spot& p) {
    const int bore=p.z>-14 ? 0 : 1;
    const float way=bore ? -1.f : 1.f, middle=bore ? -19.f : -9.f, wait=tube_seconds(t,n,bore,p.x);
    if (!std::isfinite(wait)) return 0;
    const TubeTrain q=in_tunnel(t,n,bore);
    float air=Warning(wait).wind;
    if (q.there && (p.x-q.rear)*way>0 && (q.x-p.x)*way>0) air=1;
    else if (q.there && (q.rear-p.x)*way>=0) air=(std::max)(air,1-ease((q.rear-p.x)*way/52));
    return way*air*ease((3.4f-std::fabs(p.z-middle))/1.6f);
}

bool TubeShelf::offers(const char* name) const {
    if (const int i=find_no(name); i>=0) return !(finds & (1u<<i));
    if (!std::strcmp(name,"tr_key")) return !key;
    if (!std::strcmp(name,"tr_lock")) return !cabin;
    if (!std::strcmp(name,"tr_points")) return !points;
    return true;
}
const char* TubeShelf::take(const char* name) {
    if (!offers(name)) return nullptr;
    if (const int i=find_no(name); i>=0) {
        if ((i==1 && !cabin) || (i==2 && !points)) return nullptr;
        finds|=1u<<i;
        return "tr_kept";
    }
    if (!std::strcmp(name,"tr_key")) { key=true; return "tr_got"; }
    if (!std::strcmp(name,"tr_lock")) {
        if (!key) return "tr_locked";
        cabin=true;
        return "tr_open";
    }
    if (!std::strcmp(name,"tr_points")) { points=true; return "tr_clear"; }
    return nullptr;
}

void tube_mood(const Travel& t,int n,float& lamps,float& day) {
    lamps=t.night() ? (n==3 ? .81f : .095f) : 1.f;
    day=n==5 ? 1.15f*ease((t.hour-5.5f)/2)*ease((21-t.hour)/3) : 0.f;
}

void dress_tube(const Travel& t,int n,const TubeShelf& shelf,std::vector<Put>& out) {
    if (n<1 || n>5) return;
    Spot step;
    const auto put=[&](const char* name,float x,float y,float z,float yaw=0,float tilt=0,float size=1) {
        out.push_back({name,{x,y,z},yaw,tilt,size,step});
    };
    for (int bore=0;bore<2;++bore) {
        const TubeTrain q=in_tunnel(t,n,bore);
        if (!q.there) continue;
        const float mid=(q.x+q.rear)*.5f;
        const auto stock=[&](const char* regular,const char* empty,const char* glad) {
            return !q.empty ? regular : t.glad ? glad : empty;
        };
        for (int i=0;i<kCars;++i) {
            const float x=mid+car(i);
            if (std::fabs(x)>84) continue;
            const float left=tube_level(n,x-kCar*.5f), right=tube_level(n,x+kCar*.5f);
            const float y=(left+right)*.5f, a=std::atan2(right-left,kCar);
            step={q.speed/30,q.speed*std::tan(a)/30,0};
            put(stock("kd_car","kd_ghost_car","kd_glad_car"),x,y,q.z,0,a);
            for (int d : {-1,1}) for (int s : {-1,1}) {
                const float u=x+d*kDoor*std::cos(a), v=y+d*kDoor*std::sin(a), z=q.z+s*1.38f;
                put(stock("kd_leaf_l","kd_ghost_l","kd_glad_l"),u,v,z,s<0 ? pi : 0,s*a);
                put(stock("kd_leaf_r","kd_ghost_r","kd_glad_r"),u,v,z,s<0 ? pi : 0,s*a);
            }
            if (i==0 || i==kCars-1)
                put(stock("kd_front","kd_ghost_front","kd_glad_front"),x,y,q.z,i ? 0 : pi,i ? a : -a);
        }
    }
    step={};
    constexpr const char* objects[]={"tr_find1","tr_find2","tr_find3","tr_find4","tr_find5"};
    constexpr Spot where[]={{-2.46f,1.984f,-1.87f},{-2.48f,-1.996f,-1.66f},{2.92f,.004f,-1.63f},
                            {2.93f,.004f,-1.64f},{-2.46f,1.984f,-1.87f}};
    const Spot& p=where[n-1];
    if (!(shelf.finds & (1u<<(n-1)))) put(objects[n-1],p.x,p.y,p.z,pi);
    const float time=float(std::fmod(t.clock,360.));
    if (n==2 && !shelf.key) put("tr_key",-5.5f,-1.27f,-6.55f,pi);
    if (n==3) {
        put(shelf.points ? "tr_clear" : "tr_stop",2.91f,0,-6.291f,pi);
        put("tr_blade",-8.5f,-.566f,-8.72f,shelf.points ? -.11f : 0);
        if (t.night()) {
            put("tr_cart",.24f,-.82f,-14.24f,-.23f);
            put("tr_rack",.32f,-.82f,-16.55f,.16f);
        }
    }
    if (n==2 || n==4) {
        for (int j=0;j<7;++j) {
            const float f=std::fmod(time*(1.3f+.07f*j)+j*.17f,1.f);
            if (n==2) put("tr_drop",-2.93f+.022f*j,-.93f-1.86f*f*f,-6.17f+.021f*j);
            else put("tr_drop",-3.16f+.83f*j,1.59f-2.41f*f*f,-6.31f);
        }
    } else {
        const float u=std::fmod(time+n*3,12.f);
        if (n==5) {
            const float peek=ease((u-2)*.71f)*ease((9-u)*.84f);
            put("tr_fox",2.84f-.84f*peek,-.82f,-4.88f,-pi*.5f+.18f*peek*std::sin(time*2),0,.84f);
        } else {
            const float f=ease(u/2.4f)*ease((8-u)/2.4f);
            put("tr_mouse",3.34f-6.68f*f,-.818f,-11.58f-.32f*std::sin(f*pi),u<4 ? -pi*.5f : pi*.5f,0,.22f);
        }
    }
}
} } }
