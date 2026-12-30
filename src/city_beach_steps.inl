// The diary says where they want to go. Only the owner of this footprint
// takes a step. Keep the full seed: two visitors can wear the same face.
namespace feet {
struct Walker {
    city::Course course;
    city::Buoyancy heave;
    V3 p{}, speed{}, aside{}, start{};
    float yaw=0, walked=0, yield=0, wait=0, dry=0;
    bool known=false, shown=false, wet=false, stairs=false, onSand=false;
    unsigned seed=0;
    int next=0;
};
struct Crowd {
    // At most four per party (72 pitches and 24 outings) and 128 locals.
    Walker people[4*(72+24)+128];
    int n=0, head[256]{};
    Walker* find(unsigned seed) {
        for(int i=head[seed&255];i;i=people[i-1].next)
            if(people[i-1].seed==seed) return &people[i-1];
        return nullptr;
    }
};
Crowd now,was;
float dt;
double last=-1;
int date=-1;
void begin(const Stage& s) {
    double elapsed=s.t-last;
    static float lastSea=0;
    bool same=std::abs(lastSea-tide::now())<.15f && date==s.day && elapsed>=0 && elapsed<=.5;
    if(same) {
        was.n=now.n;
        std::copy_n(now.head,256,was.head);
        std::copy_n(now.people,now.n,was.people);
    } else std::fill_n(was.head,256,0);
    std::fill_n(now.head,256,0);
    now.n=0;
    last=s.t;
    date=s.day; lastSea=tide::now();
    dt=same ? float(std::min(elapsed,.15)) : 0.f;
}
Walker& get(unsigned seed) {
    if(auto* q=now.find(seed)) return *q;
    auto* prior=was.find(seed);
    auto& w=now.people[now.n++];
    w=prior && prior->shown ? *prior : Walker{};
    w.known=prior && prior->shown;
    w.shown=w.onSand=w.stairs=false;
    w.seed=seed;
    w.next=now.head[seed&255];
    now.head[seed&255]=now.n;
    w.yield=std::max(0.f,w.yield-dt);
    w.wait=std::max(0.f,w.wait-dt);
    return w;
}
// A wave is one event until it drains away. A second look at the same
// advancing edge must not send them back another step.
void wash(Walker& w,V3& goal,bool paddle) {
    float depth=beach::water_at(w.p.x,w.p.z)-w.p.y;
    float edge=paddle ? 21.f : 0.f;
    w.dry=depth<edge-12 ? w.dry+dt : 0.f;
    if(w.dry>1) w.wet=false;
    if(!w.wet && depth>=edge && !w.wait) {
        w.wet=true;
        w.start=w.p;
        w.wait=1.25f+roll(w.seed)*.65f;
    }
    if(!w.wait) return;
    switch(mix(w.seed)%3) {
    case 0: goal=w.start; break;
    case 1: goal=land(w.start-V3{218,0,0}); break;
    default: break; // let the wash run over the feet
    }
}
void move(Walker& w,V3& goal,float& yaw,city::Act& act,city::Beach& mode,float& walked) {
    using namespace city;
    w.shown=true;
    if(!w.known) {
        w.p=goal; w.yaw=yaw; w.walked=walked;
        return;
    }
    if(dt==0) { goal=w.p; yaw=w.yaw; walked=w.walked; return; }
    const bool swims=mode>=BeachBreast && mode<=BeachTread;
    const bool rider=mode==BeachAstride;
    const bool dips=mode==BeachPaddle || mode==BeachSplash || mode==BeachHopWave;
    if(w.onSand && (dips || act==ActRun || act==ActWalk)) wash(w,goal,dips);
    else w.wait=0;
    const bool pause=w.wait && mix(w.seed)%3==0;
    const float pace=act==ActRun && !pause ? 2.96f : swims ? 1.32f : rider ? 1.18f : 1.62f;
    V3 delta=goal-w.p;
    delta.y=0;
    float d=length(delta);
    // Filter the 30 Hz appointments and the small differences between two
    // soundings. Limit acceleration as well as stride when a passage clears.
    V3 step=delta;
    if(!rider && !swims) {
        V3 want=delta*std::min(10.f,pace*M_/std::max(d,1.f));
        V3 change=want-w.speed;
        w.speed=w.speed+change*std::min(1.f,dt*6*M_/std::max(1.f,length(change)));
        step=w.speed*dt;
        if(!w.course.take(step.x,step.z,dt)) step=w.speed={};
        if(d<.35f && length(step)<.35f) { step={}; w.speed={}; }
    }
    step=step*std::min(1.f,pace*M_*dt/std::max(.001f,length(step)));
    V3 p=w.p+step;
    float y=goal.y;
    if(w.onSand || w.stairs) {
        // A clear destination may be on the other side of a windbreak.
        // Test this step too, leaving room to walk out of an overlap.
        auto clear=[](V3 at){ return room::clear(room::span(at,0,0,120,room::Walking)); };
        if(!clear(p) && clear(w.p)) { p=w.p; w.speed={}; }
        float under=w.stairs ? yearplace::floor(p.x,p.z) : ground(p.x,p.z);
        if(under>-3650) y=under;
    }
    float rise=.89f*M_*dt;
    if (swims) p.y+=w.heave.step(y-p.y,dt,rise);
    else { w.heave={}; p.y+=std::clamp(y-p.y,-rise,rise); }
    // Finish the return to a chair or rug before taking up the pose.
    if(!rider && !swims && !dips && d>145 && act!=ActRun && act!=ActWalk) {
        act=ActWalk; mode=BeachNone;
        yaw=toward(w.p,goal);
    }
    if(pause && (act==ActWalk || act==ActRun)) act=ActWait;
    if(w.wait && mix(w.seed)%3==1 && dips && d>35) mode=BeachHopWave;
    float turn=std::remainder(yaw-w.yaw,2*kPi);
    float rate=swims ? 2.9f : 4.4f;
    w.yaw+=std::clamp(turn,-rate*dt,rate*dt);
    yaw=w.yaw;
    w.walked+=gap(p,w.p)/M_;
    walked=w.walked;
    goal=w.p=p;
}
}
