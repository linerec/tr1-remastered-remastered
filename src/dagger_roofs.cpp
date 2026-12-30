// DAGGER roofs. The carrier trusts a narrow board. His friend wants paving.
#include "dagger_roofs.h"
#include "city_physics.h"
#include "city_people_pose.h"
#include "city_sound.h"
#include <algorithm>
#include <cmath>
#include <mutex>

namespace trmod::roofs {
namespace {
using namespace city;
namespace cp = cityphys;
constexpr float m = 434, block = 1024, pi = 3.14159265f;
Point operator+(Point a, Point b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
Point operator-(Point a, Point b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
Point operator*(Point a, float s) { return {a.x*s,a.y*s,a.z*s}; }
float dot(Point a, Point b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
float length(Point a) { return std::sqrt(dot(a,a)); }
float flat(Point a) { return std::hypot(a.x,a.z); }
float limit(float x, float lo, float hi) { return (std::min)(hi,(std::max)(lo,x)); }
Point unit(Point a) { return a*(1/(std::max)(1.f,length(a))); }
Point ahead(float a) { return {std::sin(a),0,std::cos(a)}; }
float yaw(Point a) { return std::atan2(a.x,a.z); }
void copy(float* p, Point a) { p[0]=a.x; p[1]=a.y; p[2]=a.z; }
Point at(float u,float v,float h=0) { return {u*block,h,v*block}; }

enum Move { Run, Boards, Up, Vault, Leap, Slide };
struct Mark {
    float u,v,h;
    Move how;
    int part;
    Point p() const { return at(u,v,h); }
};
#include "dagger_roofs_way.inl"

struct Route {
    const Mark* way;
    int n;
    float metres[96]{};
    int start[7]{};
    template<int N> explicit Route(const Mark (&path)[N]) : way(path), n(N) {
        static_assert(N<=96);
        for (int i=1;i<n;++i) {
            metres[i]=metres[i-1]+length(way[i].p()-way[i-1].p())/m;
            if (way[i].part!=way[i-1].part) start[way[i].part]=i-1;
        }
        start[6]=n-1;
    }
    // The two routes have different lengths. Compare places between the same two landmarks.
    float progress(int i, Point p) const {
        const int part=way[i].part;
        float from=metres[start[part]], to=metres[start[part+1]];
        return part+limit((metres[i]-length(p-way[i].p())/m-from)/(to-from),0,1);
    }
    float distance(float part) const {
        int a=(std::min)(5,int(part));
        return metres[start[a]]+(metres[start[a+1]]-metres[start[a]])*(part-a);
    }
    void nearest(Point p,float& best,float& place) const {
        for (int i=1;i<n;++i) {
            Point a=way[i-1].p(), b=way[i].p()-a;
            Point q=a+b*limit(dot(p-a,b)/dot(b,b),0,1);
            float d=length(q-p);
            if (d<best) { best=d; place=progress(i,q); }
        }
    }
};
const Route routes[]={Route(high),Route(low)};
const Point coat=at(405.68f,183.85f), home=at(404.56f,183.72f);

struct Actor {
    Person body{};
    Point pos{};
    float speed=0;
    void begin(Point p,const char* kind,unsigned seed,float turn) {
        body.look=uint16_t(people_look(kind,seed));
        body.outfit=3;
        pos=p;
        body.now.yaw=turn;
        copy(body.now.p,p);
        body.was=body.now;
    }
    void play(Point p,float facing,Act act,Beach beach=BeachNone) {
        PersonState& s=body.now;
        body.was=s;
        if (s.act!=act || s.beach!=beach) {
            body.before=s.act; body.before_manner=s.manner;
            s.act=act; s.beach=beach; s.since=0;
        } else s.since+=1/30.f;
        s.walked+=flat(pos-p)/m;
        s.yaw+=limit(std::remainder(facing-s.yaw,2*pi),-.32f,.32f);
        copy(s.p,pos=p);
    }
};
struct Runner : Actor {
    int goal=0, flight=0, duration=0, blocked=0;
    bool there(const Route& r) const { return goal>=r.n; }
    void run(const Route& r,int who,const Input& in,float chase,bool away) {
        if (there(r)) { play(pos,who?-1.57f:1.57f,who?ActWinded:ActLookRound); return; }
        const Mark& next=r.way[goal];
        Point to=next.p(), d=to-pos, from=r.way[goal-1].p();
        const float gap=r.metres[goal]-length(d)/m-r.distance(chase);
        const float near=flat(pos-in.feet)/m;
        const bool hurry=away || gap<0 || near<4;
        const float want=hurry ? (who?5.65f:6.25f) :
            limit(3.48f+((who?7.f:12.f)-gap)*.29f,0,5.65f)*(1-in.wet*.06f);
        speed+=limit(want-speed,-.24f,.31f);
        if (speed<.1f && !flight && next.how!=Slide) {
            play(pos,yaw(in.feet-pos),who?ActBreath:ActLookRound,who?FolkLookDown:BeachNone);
            return;
        }
        Point p=pos;
        Beach pose=BeachNone;
        const float turn=yaw(groundDirection(d));
        if (next.how==Leap || next.how==Vault || next.how==Up) {
            // Commit at the lip. The landing decides the take-off velocity, gravity the arc.
            bool climb=next.how==Up;
            if (!flight) duration=int(limit((climb?std::fabs(d.y)/32:flat(d)/73)+7,16,49));
            float t=float(++flight)/duration;
            p=from+(to-from)*t;
            if (!climb) p.y+=.5f*4.73f*flight*(duration-flight);
            pose=FolkVault;
        } else {
            bool chute=next.how==Slide;
            if (chute) { speed=limit(speed+1,5,8); pose=FolkChute; }
            float stride=speed*m/30;
            p=pos+unit(d)*(std::min)(length(d),stride);
            if (next.how==Run) {
                // A passer-by or a loose crate may have moved into the lane.
                cp::Walk w;
                copy(w.from,pos); copy(w.to,p);
                w.radius=97; w.who=-1; w.climb=186;
                auto hit=cp::slide(w);
                Point q{hit.pos[0],p.y,hit.pos[2]};
                if (hit.kind!=cp::NOTHING && flat(to-q)>flat(d)-stride*.25f) ++blocked;
                else blocked=0;
                if (blocked<5) p=q;
                else { pose=FolkVault; p.y+=limit(hit.top-p.y,0,95); }
                float y=cp::under(p.x,pos.y,p.z,186,20).y;
                if (std::fabs(y-p.y)<190) p.y=y;
            }
        }
        if (flight?flight>=duration:length(p-to)<48) {
            p=to; ++goal; flight=blocked=0;
        }
        play(p,turn,speed>2.36f?ActRun:ActHurry,pose);
    }
    static Point groundDirection(Point p) { return {p.x,0,p.z}; }
};

struct Chase {
    bool active=false,grounded=false,taken=false,coatTaken=false,shot=false,scared=false,down=false;
    int age=0,ticks=0,highTicks=0,ground=0,part=0,miss=0,ending=0,flash=0,touch=0;
    float chase=1;
    Point drop=home;
    Runner man[2];
    Point tail[13]{}, velocity[13]{};
    void begin(int stage) {
        active=true; part=stage; chase=float(stage);
        for (int i=0;i<2;++i) {
            auto& a=man[i];
            const auto& r=routes[i];
            int at_=r.start[stage];
            a.goal=at_+1;
            Point p=r.way[at_].p();
            a.begin(p,"officeman",i?83:47,yaw(r.way[a.goal].p()-p));
            a.body.winter=3; // Both hands free, even in a winter coat.
            a.body.now.manner=i?MannerNervous:MannerBrisk;
            a.body.now.mien=i?MienFear:MienTight; a.body.now.felt=195;
        }
    }
    void pursue(const Input& in) {
        const Point p=in.feet;
        float near=1e9f,place=1;
        for (const auto& r:routes) r.nearest(p,near,place);
        if (near<16*m) chase=(std::max)(chase,place);
        if (!ending && near<24*m && ticks<30000000) {
            ++ticks;
            if (p.y>630) ++highTicks;
            const bool street=in.standing && p.y<605 && std::fabs(cp::ground(p.x,p.y,p.z)-p.y)<75;
            if (street && !grounded && ticks>1) ++ground;
            grounded=street;
        }
        bool lost=near>13*m || (length(p-man[0].pos)>25*m && length(p-man[1].pos)>21*m);
        miss=lost?miss+1:0;
        if (flash) --flash;
        if (!ending && !scared && in.armed && length(p-man[0].pos)<32*m) {
            scared=shot=down=true; flash=5;
            // Catch it on the last firm footing, even if the gun came out mid-vault.
            const auto& a=man[0];
            drop=a.flight?high[a.goal-1].p():a.pos;
            if (high[a.goal-1].how==Slide || (!a.there(routes[0]) && high[a.goal].how==Slide)) drop=at(347,137.8f);
        }
        if (!ending) {
            for (int i=0;i<2;++i) man[i].run(routes[i],i,in,chase,scared);
            part=(std::max)(part,(std::min)(5,int(chase)));
            if (man[0].there(routes[0]) && man[1].there(routes[1]) && flat(p-home)<18*m) {
                ending=1;
                if (!taken) drop=home;
            }
        } else if (ending<620) {
            ++ending;
            if (in.armed && !down) { scared=true; ending=72; }
            if (ending==72 && !shot) { shot=true; flash=5; }
            if (ending>=72 && (scared || ending>=88)) down=true;
            for (int i=0;i<2;++i) {
                auto& a=man[i];
                if (ending<100+8*i) {
                    Act act=scared?ActCower:i?(ending<23?ActWinded:ActHigh):ActPhoto;
                    a.play(a.pos,i?-1.57f:1.57f,act);
                } else {
                    float t=limit((ending-99-8*i)/39.f,0,1);
                    Point q=routes[i].way[routes[i].n-1].p();
                    q.z+=t*2320; q.y+=t*(1060-3100*t);
                    q.x+=(i?230:-210)*t;
                    q.z+=sail();
                    a.play(q,0,t<1?ActRun:ActSit,t<1?FolkVault:BeachNone);
                }
            }
        }
        if (flash==5) citysound::play("clank",man[0].body.now.p,.63f,1.6f);
        if (ending==152) citysound::play("eng_petrol",man[0].body.now.p,1.35f,1.27f);
        if (touch) touch+=touch>0?-1:1;
        if (in.taken && !taken) { taken=true; touch=42; }
        if (in.coat && !coatTaken) { coatTaken=true; touch=-38; }
        if (touch==42 || touch==-38) {
            float spot[3];
            copy(spot,p);
            citysound::play("flag",spot,.68f,1.3f);
        }
    }
    float sail() const { float t=limit((ending-151)/30.f,0,16); return 434*t*limit(t*1.8f,0,8); }
};
Chase scene;
#include "dagger_roofs_picture.inl"
} // namespace

Result step(const Input& in) {
    if (!scene.active) {
        scene.begin(in.part);
        scene.scared=in.frightened;
        scene.shot=scene.down=in.escaped || in.frightened;
        scene.taken=in.taken;
        scene.ending=in.escaped?620:0;
        scene.ticks=in.ticks; scene.ground=in.ground;
        scene.grounded=in.ticks!=0;
    }
    ++scene.age;
    scene.pursue(in);
    show(scene,in);
    // A fixed place beyond the last corner on her paper map, even if she
    // took the lower lane. Never give the player a moving target to lock on.
    const Route& r=routes[1];
    int k=r.start[scene.part]+1;
    float aheadOfHer=r.distance(scene.chase)+17;
    while (k<r.start[scene.part+1] && r.metres[k]<aheadOfHer) ++k;
    Point landmark=scene.ending?home:low[k].p();
    return {scene.drop,landmark,scene.part,scene.ticks,scene.ground,scene.down,scene.shot,scene.scared,
            scene.miss>125,scene.ending>=150,scene.ending>0 && !scene.shot,scene.highTicks>=300,scene.touch};
}
void keeper(Point feet,bool armed) {
    static Actor man;
    static bool here=false;
    const auto& w=witness[5];
    Point p=at(w.u,w.v);
    bool near=length(p-feet)<36*m;
    if (!near && !here) return;
    if (near) {
        if (!here) man.begin(p,w.kind,116,w.turn);
        man.play(p,w.turn,armed?ActCower:ActLookRound);
    }
    here=near;
    std::lock_guard<std::mutex> guard(lock);
    shown.count=near?1:0;
    if (near) shown.cast[0]=man.body;
}
void reset() {
    scene=Chase{};
    std::lock_guard<std::mutex> guard(lock);
    last=shown=Picture{};
}
void draw(std::vector<city::Person>& people, std::vector<city::Moving>& things, float f) {
    std::lock_guard<std::mutex> guard(lock);
    for (int i=0;i<shown.count && people.size()<city::kPeople;++i) people.push_back(shown.cast[i]);
    for (int i=0;i<shown.n;++i) {
        auto t=shown.prop[i];
        if (i<last.n && last.prop[i].mesh==t.mesh && std::fabs(last.prop[i].p[0]-t.p[0])<2*m &&
            std::fabs(last.prop[i].p[2]-t.p[2])<2*m)
            for (int j=0;j<3;++j) t.p[j]=last.prop[i].p[j]+f*(t.p[j]-last.prop[i].p[j]);
        things.push_back(t);
    }
}
void light(std::vector<city::GuestLamp>& out) {
    std::lock_guard<std::mutex> guard(lock);
    if (shown.lamp.power) out.push_back(shown.lamp);
}
} // namespace trmod::roofs
