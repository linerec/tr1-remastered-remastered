// Included beside the normal launch. Its doors, carriage, hull, wash and
// contact all come from the same frame. The camera remains the player's.
void fortyTwo(Cast& c,const rescue::Scene& frame) {
    using namespace rescue;
    const Sim& sim=frame.sim;
    const Boat hull=sim.boat();
    auto place=[](Point a) {
        Point p=rescue::town(a);
        return Place{p.x,p.y,p.z};
    };
    Place at=place(hull.centre);
    c.put(RescueBoat,at,hull.yaw,hull.pitch,.82f);
    shown.launch={at.x,at.y,at.z,hull.yaw,.54f*(1-sim.brought)};
    if (fabsf(c.u-355)>65 || fabsf(c.v-121)>49) return;
    struct Company {
        unsigned look[32]{};
        Company() {
            for (int i=0;i<32;++i) {
                const char* kind=i==20?"oldwoman":i==21?"boy":i==22 || i==30?"woman":
                    i==23?"youngman":i>=24?"docker":i%5==2?"woman":i%4?"man":"docker";
                look[i]=city::people_look(kind,191142+73*i);
            }
        }
    };
    static const Company company;
    auto person=[&](int i,Point p,float yaw,city::Act act,float since,float walked=0,float lean=0) {
        if (c.folk.size()>=city::kPeople) return;
        city::Person a{};
        a.look=uint16_t(company.look[i]);
        auto& b=a.now;
        const auto q=rescue::town(p);
        b.p[0]=q.x; b.p[1]=q.y; b.p[2]=q.z;
        b.since=since; b.walked=walked; b.yaw=yaw;
        b.sway[1]=int8_t(lean*110);
        a.before=b.act=uint8_t(act); a.was=b;
        c.folk.push_back(a);
    };
    const float t=sim.time;
    const bool taken=sim.stage>=Caught && sim.stage<=Hawser;
    person(27,hull.on(-3.32f,1.02f,-.48f),-1.38f,taken?city::ActReach:city::ActWave,taken?sim.age:fmodf(t,4));
    person(28,hull.on(3.43f,1.5f),-1.67f,city::ActRail,t);
    if (sim.drill) return;

    // A pair at a time from the open apron. Form two files either side
    // of the rope as the messenger pays out. She takes the first grip.
    float a=frame.crowd;
    bool in=sim.stage>=Messenger && sim.stage<=Haul;
    float gather=sim.stage==Messenger?ease(sim.age/2.55f):sim.stage==Alongside?1-ease(sim.age/2):in?1.f:0.f;
    for (int i=0;i<19;++i) {
        float delay=.13f*(i&1);
        Point stand={-1.55f-1.05f*(i/2),0,(i&1)?1.58f:-1.58f};
        Point to=helper(i,frame.feet);
        float gap=hypotf(to.x-stand.x,to.z-stand.z);
        Point q=mix(stand,to,gather);
        float run=(std::max)(0.f,4-delay-3.38f*a);
        q.x-=run;
        float yaw=pi*.5f;
        city::Act act=city::ActWatch;
        if (run>0) act=city::ActRun;
        else if (gather>0 && gather<1) {
            float turn=in?1.f:-1.f;
            yaw=atan2f(turn*(to.x-stand.x),turn*(to.z-stand.z));
            act=city::ActWalk;
        } else if (in) {
            yaw+=(i&1)?.92f:-.92f;
            act=city::ActHandsOn;
        } else if (i%5==0) act=city::ActLookRound;
        const float lean=in && sim.pulling?-.76f*sinf(pi*fmodf(sim.age,1.4f)/1.4f):0;
        person(i,q,yaw,act,in?sim.age+.018f*i:t+i*.71f,4-run+gap*gather,lean);
    }
    // Facing the boy first, then the sea. He protests, turns and goes inland.
    person(22,{-5.1f,0,-3.3f},-1.57f+3.14f*ease((a-5)/2),a<4?city::ActMoveOn:city::ActWatch,a);
    if (a<8.8f) {
        float d=(std::max)(0.f,a-4.6f)*2.75f;
        person(21,{-6.2f-d*.85f,0,-3.3f-d*.53f},1.57f-3.7f*ease(a-3.65f),
            d>0?city::ActRun:a>3?city::ActTalk:city::ActListen,a,d);
    }
    person(20,{-1.15f,0,2.72f},1.8f,city::ActGrief,t);
    person(23,Point{-.24f,-1.56f,0}+cameraAt,1.7f,city::ActPhoto,t);
    for (int i=0;i<2;++i) {
        person(24+i,lantern(i)+Point{-.34f,-1.1f,.17f},1.6f,city::ActHandsOn,t+.73f*i);
        person(26+5*i,{-6.f+1.26f*i,0,2.84f},i?-1.57f:1.57f,
               (a<9.3f)==(i==0)?city::ActTalkAngry:city::ActHearAngry,t+.45f*i);
    }
    // ActLieBack puts the hips .90 m behind the soles. Head north,
    // directly under the coxswain's hands once the sling is down.
    const Point will=casualty(sim);
    person(29,will+Point{0,0,-.90f},pi,city::ActLieBack,t);
    const float climb=sim.stage==Ashore?1:sim.stage==Alongside?ease(sim.age/3.7f):0;
    const float arrive=sim.stage==Ashore?1:sim.stage==Alongside?ease((sim.age-3.7f)/1.25f):0;
    Point hester=mix(mix(ladderBottom(sim),ladderTop,climb),{.52f,0,2.55f},arrive);
    auto act=sim.stage==Ashore?city::ActAghast:climb>0 && arrive<1?city::ActHurry:city::ActTend;
    person(30,hester,act==city::ActHurry?-1.12f:pi*.5f,act,sim.age,10.63f*climb+1.35f*arrive);
}
