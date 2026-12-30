// One copy of the machinery, on the control thread. The same poses make the
// collision outlines, the rides, the hook anchors and the drawing records.
#include "city_wild_detail.h"
#include "city_physics.h"
#include <atomic>

namespace trmod { namespace city { namespace wild {
P Motion::vector(P p) const {
    const float c = cosf(yaw), s = sinf(yaw);
    return {c*p.x+s*p.z, p.y, c*p.z-s*p.x};
}
namespace {
using cityphys::walls::Outline;
constexpr float M = rooms::kMetre, pi = 3.14159265359f;
P xyz(const float* p) { return {p[0],p[1],p[2]}; }
void put(float* p, P a) { p[0]=a.x; p[1]=a.y; p[2]=a.z; }
float dot(P a, P b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
P cross(P a, P b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
float length(P a) { return sqrtf(dot(a,a)); }
P unit(P a) { return a*(1.f/(std::max)(.00001f,length(a))); }
struct Q {
    P v{};
    float w = 1;
    Q operator*(Q q) const { return {q.v*w+v*q.w+cross(v,q.v),w*q.w-dot(v,q.v)}; }
    P apply(P p) const { return p+cross(v,cross(v,p)+p*w)*2; }
    P undo(P p) const { return Q{v*(-1),w}.apply(p); }
};
Q rotation(P axis, float angle) { return {unit(axis)*sinf(.5f*angle),cosf(.5f*angle)}; }
struct Frame {
    P o;
    float x, z;
    P axes(P p) const { return {x*p.x+z*p.z,p.y,z*p.x-x*p.z}; }
    P world(P p) const { return o+axes(p)*M; }
    P local(P p) const { return axes(p-o)*(1/M); }
};
struct Neck { int room, other, mate, number; P centre, forward; };
struct Work {
    Row r{};
    int model = -1, age = -1;
    int warning() const { return int(lroundf(r.seconds*30)); }
    bool broken() const { return r.kind==Crumble && age>=warning(); }
    void break_away() {
        if (age<0) return;
        if (++age>=warning()+40*30) age=-1;
        if (age>=warning()+72) return;  // out of sight until it resets
        moving=false;
        delta={};
        pose();
        if (broken()) {
            const float time=(age-warning())/30.f;
            p.y-=4.9f*time*time;
            q=q*rotation({1,0,0},time*.74f);
        }
    }
    double t = 0, goal = 0;
    float roll = 0;
    P p{};
    Q q;
    Motion delta;
    bool held = false, moving = false;
    P bob{0,-1,0}, velocity{}, parent{};
    int rail=-1, trolley=-1;
    P local(P a) const { return q.undo(a-p); }
    void pose() {
        p = r.a+(r.b-r.a)*float(t);
        q = rotation({0,1,0},r.yaw);
        if (r.kind == Turn) q = q*rotation(r.axis,r.angle*float(t));
        if (roll) q = q*rotation({0,0,1},roll);
        if (r.kind == Swing) {
            const P down{0,-1,0};
            q = rotation(cross(down,bob),acosf(std::clamp(-bob.y,-1.f,1.f)))*q;
        }
    }
    void advance(const Frame& f, P shift) {
        if (r.kind==Crumble) { break_away(); return; }
        delta.from = f.world(p);
        moving=t!=goal || length(shift-parent)>.00001f;
        parent=shift;
        if (!moving && r.kind!=Swing) { delta.to=delta.from; delta.yaw=0; return; }
        const float back=r.kind==Swing ? r.axis.x : r.length;
        const double old = t, speed = 1.0/(30*(goal<t && back>0 ? back : r.seconds));
        t += std::clamp(goal-t,-speed,speed);
        if (fabs(goal-t)<1.e-8) t = goal;
        if (r.kind == Swing && !held) {
            velocity.y -= 6/(M*r.length);
            const P next = unit(bob+velocity);
            velocity = (next-bob)*.991f;
            bob = next;
        }
        held = false;
        pose();
        p=p+parent;
        delta.to = f.world(p);
        // The room frame reverses handedness.
        delta.yaw = r.kind == Turn ? -r.angle*unit(r.axis).y*float(t-old) : 0;
    }
    Outline box(const Frame& f, int id) const {
        Outline o{};
        o.low = 1.e9f; o.high = -1.e9f;
        o.index = id; o.kind = cityphys::BUILDING; o.matter = cityphys::STEEL;
        float x[8], z[8];
        for (int i=0; i<8; ++i) {
            P b = f.world(p+q.apply({i&1?r.hi.x:r.lo.x,i&2?r.hi.y:r.lo.y,i&4?r.hi.z:r.lo.z}));
            x[i]=b.x; z[i]=b.z;
            o.low=(std::min)(o.low,b.y); o.high=(std::max)(o.high,b.y);
        }
        if (!cityphys::walls::hull(x,z,8,o)) o.n=0;
        return o;
    }
};
struct State {
    int room = -1, ride = -1, ring = 0;
    P last{}, offset{}, printed{};
    bool strict[rooms::kMostRooms]{};
    int status=0, air=1800, full=1800;
    float depth = 0, walked = 0;
    Frame frame[rooms::kMostRooms]{};
    float low[rooms::kMostRooms]{}, high[rooms::kMostRooms]{};
    bool closed[rooms::kMostRooms]{}, tube[rooms::kMostRooms]{}, platform[rooms::kMostRooms]{};
    Passage pass=nullptr;
    std::vector<Neck> neck;
    std::vector<Work> works;
    std::vector<Outline> boxes;
    std::vector<std::pair<int,P>> falls;
    float ripple[2][4] = {};
} g;
std::atomic<bool> active{false};
Work* find(const char* name) {
    Work* first=nullptr;
    for (auto& w:g.works) if (name && !strncmp(name,w.r.name,16)) {
        if (w.r.room==g.room) return &w;
        if (!first) first=&w;
    }
    return first;
}
Work* by_id(int id) {
    if (id > -2 || id < -1-int(g.works.size())) return nullptr;
    Work& w=g.works[size_t(-id-2)];
    return w.r.room==g.room ? &w : nullptr;
}
void enter(int room, P p) {
    for (auto& w:g.works) if (w.r.room==g.room && w.r.kind==Crumble) { w.age=-1; w.pose(); }
    g.room=room; g.ride=-1; g.last=p; g.status=0; g.air=g.full;
    g.depth=g.walked=0;
    g.ripple[0][3]=g.ripple[1][3]=0;
    active=room>=0 && !g.platform[room];
}
void outlines() {
    g.boxes.clear();
    for (size_t i=0; i<g.works.size(); ++i) {
        const Work& w=g.works[i];
        if (w.r.room!=g.room || (w.r.kind>=Swing && w.r.kind!=Crumble) || w.broken() || !strncmp(w.r.name,"ka_",3)) continue;     // a lever is no wall
        Outline o=w.box(g.frame[g.room],-2-int(i));
        if (o.n>=3) g.boxes.push_back(o);
    }
}
bool inside(const Work& w, P p, float pad=0) {
    const P a=w.local(p), lo=w.r.lo, hi=w.r.hi;
    return a.x>=lo.x-pad && a.x<=hi.x+pad && a.z>=lo.z-pad && a.z<=hi.z+pad &&
        a.y>=lo.y-pad && a.y<=hi.y+pad;
}
}
bool water(P feet, Water& out) {
    out={};
    if (g.room<0) return false;
    const Frame& f=g.frame[g.room];
    const P p=f.local(feet);
    for (const Work& w:g.works) if (w.r.room==g.room && w.r.kind==Level) {
        const P d=w.local(p);
        const float bed=w.r.lo.y;
        if (d.x<w.r.lo.x || d.x>w.r.hi.x || d.z<w.r.lo.z || d.z>w.r.hi.z ||
            p.y<bed-.02f || w.p.y<=bed || f.o.y+M*w.p.y<=out.surface) continue;
        out.surface=f.o.y+M*w.p.y;
        out.bed=f.o.y+M*bed;
    }
    if (out.surface<=-1.e9f) return false;
    for (const Work& w:g.works) if (w.r.room==g.room && w.r.kind==Flow && inside(w,p))
        out.drift=out.drift+f.axes(w.q.apply(w.r.axis))*(M/30);
    return true;
}
bool wet(P feet) { Water a; return water(feet,a) && feet.y<a.surface; }
bool wet(float x,float y,float z) { return g.room>=0 && wet(g.frame[g.room].world({x,y,z})); }
void swimmer(int status,int air) {
    g.status=status; g.air=air; g.full=(std::max)(g.full,air);
}
bool diving() { return g.room>=0 && g.status==1; }
float breath() { return std::clamp(float(g.air)/g.full,0.f,1.f); }
bool limited() { return g.room>=0 && g.strict[g.room]; }
bool hookable(unsigned k) { return !limited() || (k>0 && k<=7 && k!=5); }
bool rough(P p) {
    if (!limited()) return true;
    const P q=g.frame[g.room].local(p);
    for (const auto& w:g.works) if (w.r.room==g.room && w.r.kind==Rough && inside(w,q,.045f)) return true;
    return false;
}
bool slope(P p,int8_t& tx,int8_t& tz) {
    if (g.room<0) return false;
    const Frame& f=g.frame[g.room];
    for (const auto& w:g.works) if (w.r.room==g.room && w.r.kind==Slope) {
        const P a=f.world(w.r.a), d=f.world(w.r.b)-a, v=p-a;
        const float l=hypotf(d.x,d.z);
        if (l<1) continue;
        const float t=(v.x*d.x+v.z*d.z)/(l*l);
        if (t<0 || t>1 || fabsf(cross(v,d).y)>w.r.length*M*l || fabsf(v.y-t*d.y)>120) continue;
        const float scale=(d.y>0 ? 4.f : -4.f)/(std::max)(fabsf(d.x),fabsf(d.z));
        tx=int8_t(lroundf(d.x*scale)); tz=int8_t(lroundf(d.z*scale));
        return true;
    }
    return false;
}
void crumble(const char* name) {
    Work* w=find(name);
    if (w && w->r.kind==Crumble && w->age<0) w->age=0;
}
bool gone(P lip) {
    if (g.room<0) return false;
    for (const auto& w:g.works) if (w.r.room==g.room && w.broken()) {
        Work rest=w; rest.pose();
        if (inside(rest,g.frame[g.room].local(lip),.035f)) return true;
    }
    return false;
}
void weight(P lip) {
    if (g.room<0) return;
    for (auto& w:g.works) if (w.r.room==g.room && w.r.kind==Crumble && w.age<0 &&
        inside(w,g.frame[g.room].local(lip),.035f)) w.age=0;
}
void cables(void* context,Cable visit) {
    if (g.room<0) return;
    const auto& f=g.frame[g.room];
    for (size_t i=0;i<g.works.size();++i) {
        const auto& w=g.works[i];
        if (w.r.room==g.room && w.r.kind==Swing)
            visit(context,f.world(w.p),f.world(w.p+w.bob*w.r.length),-2-int(i));
    }
}
bool sound(int id) { const Work* w=by_id(id); return w && !w->broken(); }
void report(const char* what,void (*print)(const char*,...)) {
    if (!strcmp(what,"water")) {
        Water a;
        const bool found=water(g.last,a);
        print("wild water room %d status %d air %d/%d depth %.3f surface %.1f bed %.1f flow %.2f %.2f",g.room,g.status,g.air,g.full,g.depth,
              found?a.surface:0,found?a.bed:0,a.drift.x*30/M,a.drift.z*30/M);
    } else if (!strcmp(what,"crumble")) {
        print("wild crumble room %d ride %d",g.room,g.ride);
        for (const auto& w:g.works) if (w.r.room==g.room && w.r.kind==Crumble)
            print("  %.16s %s tick %d break %d return %d",w.r.name,w.age<0?"ready":w.broken()?"fallen":"shaking",w.age,w.warning(),w.warning()+1200);
    }
}
bool here() { return active.load(); }
void limits(float& low, float& high) {
    low=g.room<0 ? -1.e9f : g.low[g.room];
    high=g.room<0 ? 1.e9f : g.high[g.room];
}
void close() { g=State(); active=false; }
void set(const char* name, float target) {
    if (Work* w=find(name)) w->goal=std::clamp(target,0.f,1.f);
}
void roll(const char* name, float angle) {
    if (Work* w=find(name)) { w->roll=angle; w->pose(); w->p=w->p+w->parent; }
}
void push(const char* name) {
    if (Work* w=find(name)) w->goal=(std::min)(1.,w->t+1./(30*w->r.seconds));
}
float at(const char* name) { const Work* w=find(name); return w ? float(w->t) : 0; }
float level(const char* name) { const Work* w=find(name); return w ? w->p.y : 0; }
float pace() { return 1-.55f*std::clamp(g.depth/.9f,0.f,1.f); }
const std::vector<Outline>& boxes() { return g.boxes; }
bool follow(int id, Motion& m) {
    if (auto* w=by_id(id); w && !w->broken()) { m=w->delta; return true; }
    return false;
}
bool contains(const rooms::Plan& plan, float x, float y, float z) {
    const float end=!strncmp(plan.name,"kt_",3) ? 1.1f : .2f;
    return x>plan.lo[0]-end && x<plan.hi[0]+end && z>plan.lo[2]-.2f && z<plan.hi[2]+.2f &&
        y>plan.lo[1]-.6f && y<plan.hi[1]+.3f;
}
void passages(Passage pass) { g.pass=pass; }
void restore(int room,const char* name,float position) {
    for (auto& w:g.works) if (w.r.room==room && !strncmp(w.r.name,name,16)) {
        w.t=w.goal=std::clamp(position,0.f,1.f);
        w.pose();
        w.p=w.p+w.parent;
    }
}
bool tip(const char* name,P& local) {
    Work* w=find(name);
    if (!w || w->r.kind!=Swing) return false;
    local=w->p+w->bob*w->r.length;
    return true;
}
void revolve(const char* name,bool stop) {
    Work* w=find(name);
    if (!w || w->r.kind!=Turn) return;
    if (!stop && w->t==1) w->t=0;
    w->goal=stop && w->t==0 ? 0 : 1;
}
void open(const rooms::File& file, HouseAt house, Missing absent) {
    close();
    size_t np,nu,nm,nw;
    const auto* plan=file.get<rooms::Plan>("PLAN",np);
    const auto* uses=file.get<rooms::Use>("USES",nu);
    const auto* models=file.get<rooms::Model>("MODL",nm);
    const auto* rows=file.get<Row>("WORK",nw);
    if (np>rooms::kMostRooms) return;
    for (int i=0; i<int(np); ++i) {
        const auto* h=house(i);
        if (!h || plan[i].uses[0]>nu || plan[i].uses[1]>nu-plan[i].uses[0]) continue;
        g.tube[i]=!strncmp(plan[i].name,"kt_",3);
        g.platform[i]=!strncmp(plan[i].name,"kd_",3);
        if (!g.platform[i] && !g.tube[i] && strncmp(plan[i].name,"kc_",3)) continue;
        g.closed[i]=!g.platform[i];
        g.strict[i]=!g.platform[i] && strncmp(plan[i].name,"kc_home",16) && strncmp(plan[i].name,"kc_walk",16);
        Frame& f=g.frame[i];
        f={xyz(h->o),h->along[0],h->along[1]};
        g.low[i]=f.o.y+M*(plan[i].lo[1]-.35f);
        g.high[i]=f.o.y+M*(plan[i].hi[1]+.35f);
        for (unsigned k=0; k<plan[i].uses[1]; ++k) {
            const auto& u=uses[plan[i].uses[0]+k];
            if (!strncmp(u.name,"fall_",5)) g.falls.emplace_back(i,xyz(u.p));
            if (u.reach>-800) continue;
            char name[17]={};
            int number=1;
            if (!strncmp(u.name,"neck_",5)) {
                memcpy(name,u.name+5,11);
                if (char* suffix=strchr(name,'#')) { *suffix=0; number=suffix[1]-'0'; }
            } else if (u.name[0]=='n' && u.name[2]=='_' && u.name[1]>='1' && u.name[1]<='6') {
                number=u.name[1]-'0'; memcpy(name,u.name+3,13);
            } else continue;
            if (g.platform[i] && strncmp(name,"kt_",3)) continue;
            const float a=(-1000-u.reach)*pi/180;
            int other=-1;
            for (int j=0; j<int(np); ++j) if (!strncmp(plan[j].name,name,16) && house(j)) { other=j; break; }
            if (other<0 && absent) other=absent(i,name);
            if (other>=0) g.neck.push_back({i,other,-1,number,f.world(xyz(u.p)),f.axes({sinf(a),0,cosf(a)})});
        }
    }
    // First unmatched reciprocal, including adjacent pairs of self marks.
    for (int i=0; i<int(g.neck.size()); ++i) {
        Neck& a=g.neck[i];
        if (a.mate>=0) continue;
        for (int j=i+1; j<int(g.neck.size()); ++j) {
            Neck& b=g.neck[j];
            if (b.mate<0 && a.number==b.number && a.room==b.other && b.room==a.other) { a.mate=j; b.mate=i; break; }
        }
        if (a.mate<0 && a.room==a.other) a.mate=i;
    }
    for (size_t i=0; i<nw; ++i) {
        const Row& r=rows[i];
        if (unsigned(r.room)>=np || !g.closed[r.room] || unsigned(r.kind)>Slope || !(r.seconds>0)) continue;
        Work w;
        w.r=r; w.pose();
        for (size_t j=0; r.name[0] && j<nm; ++j) if (!strncmp(r.name,models[j].name,16)) {
            w.model=int(j);
            if (models[j].near_&2) break;
        }
        g.works.push_back(w);
    }
    // Work rows are independently usable, even when the shed is absent.
    for (auto& w:g.works) {
        const bool chain=!strncmp(w.r.name,"kc_chain",16);
        if (!chain && strncmp(w.r.name,"kc_trolley",16)) continue;
        for (int i=0;i<int(g.works.size());++i) if (g.works[i].r.room==w.r.room) {
            if (!strncmp(g.works[i].r.name,"kc_crane",16)) w.rail=i;
            if (chain && !strncmp(g.works[i].r.name,"kc_trolley",16)) w.trolley=i;
        }
    }
    g.boxes.reserve(nw);
}

Step step(int room, P feet, bool grounded, int grip) {
    Step s;
    if (unsigned(room)>=rooms::kMostRooms || (!g.closed[room] &&
        !(g.platform[room] && std::fabs(g.frame[room].local(feet).x)>38))) room=-1;
    if (g.room!=room) { enter(room,feet); outlines(); }
    int ride=grip;
    if (grounded && ride==-1) for (const auto& o:g.boxes) {
        float x,z;
        if (fabsf(feet.y-o.high)<12 && cityphys::walls::sunk(o,feet.x,feet.z,38,cityphys::walls::kHidden,x,z)>0) {
            ride=o.index; break;
        }
    }
    // Keep the contact in model metres. Quantising the player's location each
    // frame and rotating that rounded result again would walk her off a turntable.
    Work* carrier=by_id(ride);
    if (carrier && (ride!=g.ride || length(feet-g.printed)>.91f))
        g.offset=carrier->local(g.frame[room].local(feet));
    for (Work& w:g.works) {
        if (w.r.kind>Crumble) continue;
        P shift{};
        for (int i:{w.rail,w.trolley}) if (i>=0) {
            const auto& rail=g.works[i];
            shift=shift+(rail.r.b-rail.r.a)*float(rail.t);
        }
        w.advance(g.frame[w.r.room],shift);
        if (room>=0 && w.r.room==room && w.r.kind==Crumble && s.sounds<4 &&
            (w.age==1 || w.age==w.warning()))
            s.noise[s.sounds++]={w.p,w.age==1,!strncmp(w.r.name,"k3_plate",8)};
    }
    if (room<0) return s;
    s.room=room;
    g.ride=ride;
    if (carrier && carrier->r.kind==Crumble && !carrier->broken() && carrier->age<0) carrier->age=0;
    if (carrier && carrier->moving) {
        s.carried=true;
        s.move={feet,g.frame[room].world(carrier->p+carrier->q.apply(g.offset)),carrier->delta.yaw};
        feet=g.printed=s.move.to;
    } else if (carrier) g.printed=feet;
    for (const Neck& a:g.neck) {
        if (a.room!=room || a.mate<0) continue;
        const P d=feet-a.centre;
        const float u=dot(d,a.forward);
        const bool running=g.tube[room] || g.platform[room];
        if (u<0 || u>M || d.y<-.3f*M || d.y>2.7f*M || fabsf(cross(d,a.forward).y)>(running?1.92f:1.1f)*M ||
            dot(g.last-a.centre,a.forward)>=0 || length(feet-g.last)>M) continue;
        const int next=!running && g.pass ? g.pass(room,a.other,&a<=&g.neck[a.mate]) : a.other;
        int mate=next==a.other?a.mate:-1;
        if (next>=0 && mate<0) for (int j=0;j<int(g.neck.size());++j) {
            const Neck& r=g.neck[j];
            if (r.room==next && r.other==room && r.number==a.number) mate=j;
        }
        if (mate<0) {
            s.reset=true;
            s.move={feet,feet-a.forward*(u+.22f*M),0};
            g.last=s.move.to;
            outlines();
            return s;
        }
        const Neck& b=g.neck[mate];
        s.move={a.centre,b.centre,atan2f(-b.forward.x,-b.forward.z)-atan2f(a.forward.x,a.forward.z)};
        s.cut=true;
        s.room=b.room;
        // Round-off at zero must not send her straight back through the same plane.
        if (running && u<2) s.move.to=s.move.to-b.forward*(2-u);
        enter(b.room,s.move.point(feet));
        outlines();
        return s;
    }
    outlines();
    const P p=g.frame[room].local(feet);
    Water a;
    const float depth=water(feet,a) ? (std::max)(0.f,(a.surface-feet.y)/M) : 0.f;
    for (auto& r:g.ripple) if (r[3]>0 && (r[2]+=1.f/30)>1.1f) r[3]=0;
    if (depth>0 && (g.status!=1 || !g.depth)) {
        g.walked+=hypotf(feet.x-g.last.x,feet.z-g.last.z)/M;
        if (!g.depth || g.walked>.62f) {
            float* r=g.ripple[g.ring++%2];
            r[0]=p.x; r[1]=p.z; r[2]=0; r[3]=g.depth ? .55f : 1;
            g.walked=0; s.splash=true; s.speed=length(feet-g.last)*30/M;
        }
    }
    g.depth=depth; g.last=feet;
    return s;
}
int chain(P hand, P& pivot, float& len) {
    if (g.room<0) return -1;
    const Frame& f=g.frame[g.room];
    for (size_t i=0; i<g.works.size(); ++i) {
        const auto& w=g.works[i];
        if (w.r.room!=g.room || w.r.kind!=Swing) continue;
        const P tip=f.world(w.p+w.bob*w.r.length);
        if (length(tip-hand)>.35f*M) continue;
        pivot=f.world(w.p); len=M*w.r.length;
        return -2-int(i);
    }
    return -1;
}
void swing(int id, P hand) {
    Work* w=by_id(id);
    if (!w || w->r.kind!=Swing) return;
    P dir=unit(g.frame[g.room].local(hand)-w->p);
    w->velocity=dir-w->bob; w->bob=dir; w->held=true;
}
void dress(std::vector<roomgl::Extra>& extras, std::vector<roomgl::Screen>& screens) {
    for (const auto& w:g.works) if (w.r.room==g.room) {
        if (w.r.kind==Level) {
            roomgl::Screen c{};
            c.room=g.room; c.picture=-2;
            c.bed=w.r.lo.y;
            const P d=w.r.hi-w.r.lo;
            put(c.o,w.p+w.q.apply({w.r.lo.x,0,w.r.hi.z}));
            put(c.u,w.q.apply({d.x,0,0})); put(c.v,w.q.apply({0,0,-d.z}));
            memcpy(c.water,g.ripple,sizeof g.ripple);
            int j=2;
            for (const auto& a:g.falls) if (a.first==g.room && j<6) {
                float* r=c.water[j++];
                r[0]=a.second.x; r[1]=a.second.z; r[3]=1;
            }
            screens.push_back(c);
        } else if (w.model>=0 && (!w.broken() || w.age-w.warning()<72)) {
            roomgl::Extra e{};
            e.room=g.room; e.model=w.model;
            put(e.p,w.p);
            if (w.r.kind==Crumble && w.age>=0 && !w.broken()) {
                e.p[0]+=.018f*sinf(2.3f*w.age);
                e.p[1]+=.012f*cosf(2.6f*w.age);
            }
            put(e.q,w.q.v); e.q[3]=w.q.w;
            extras.push_back(e);
        }
    }
}
} } }
