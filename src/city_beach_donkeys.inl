// A walk parallel to the spring wrack at v 13..20. Measure progress along
// the track so that even on the bends a planted hoof stays on one grain.
namespace drove {
constexpr float bend=935, straight=4410, circuit=2*(straight+kPi*bend), stride=circuit/34;
struct Track { V3 p; float yaw; };
Track track(float metres) {
    float d=std::fmod(metres+circuit*2,circuit);
    float side=d>=circuit*.5f ? -1.f : 1.f;
    if(side<0) d-=circuit*.5f;
    float a=std::max(0.f,d-straight)/bend;
    V3 centre{336.75f*B,0,16.36f*B};
    float z=(d<=straight ? d : straight+bend*std::sin(a))-.5f*straight;
    return {centre+V3{-side*bend*std::cos(a),0,side*z},a+(side<0 ? kPi : 0)};
}
V3 sole(int foot,float height) {
    // Actual low vertex of each hoof in beach.cloth. The bind stance
    // is staggered by 44 units between the left and right feet.
    constexpr V3 base[]={{-56.70f,.045f,148.94f},{61.50f,0,193.43f},
                         {-56.34f,1.351f,-249.74f},{61.11f,.132f,-205.28f}};
    return base[foot]*height;
}
struct Step { V3 target; float fraction; };
Step plant(int foot,float height,float at) {
    // Left hind, left front, right hind, right front. The offset along
    // the path is constant from touchdown to the end of support.
    constexpr float order[]={.25f,.75f,0,.5f}, support=.64f;
    float cycles=at/stride-order[foot];
    float last=std::floor(cycles), f=cycles-last;
    auto mark=[&](float step) {
        Track t=track((step+order[foot]+support*.5f)*stride);
        return land(t.p+ry(t.yaw)(sole(foot,height)));
    };
    V3 p=mark(last);
    if (f>support) {
        float t=(f-support)/(1-support);
        p=lerp(p,mark(last+1),t*t*(3-2*t))+up(53*std::sin(t*kPi));
    }
    return {p,f};
}
unsigned packed(V3 v) {
    auto part=[](float f) {return unsigned(int(std::round(std::clamp(f,-511.f,511.f))))&1023u;};
    return part(v.x)|(part(v.y)<<10)|(part(v.z)<<20);
}
void rope(Stage& s,V3 nose,V3 tie) {
    V3 low=lerp(nose,tie,.5f)-up(gap(nose,tie)*.145f);
    s.pole(nose,low,4,0x634C2D); s.pole(low,tie,4,0x634C2D);
}
void parade(Stage& s) {
    using namespace city;
    if(donkey<0 || !s.between(10.5f,17.f) || s.far_(335,19)>78) return;
    // With the sea up over their round they have their rest at the rail.
    const V3 round_=land(V3{336.75f*B,0,16.36f*B});
    const bool rest=tide::water(336.75f,16.36f)>round_.y+40;
    const int walking=rest ? 0 : s.day%3 ? 3 : 2;
    why=rest ? "Sea's up over our track, so they're having their rest." : "We've come down to walk the donkeys.";
    V3 post=sand({333.43f,22.9f});
    for(float z:{-740.f,740.f}) {
        V3 foot=land(post+V3{0,0,z});
        s.pole(foot-up(15),foot+up(491),24,ash);
    }
    s.pole(post+V3{0,447,-740},post+V3{0,447,740},18,ash);
    constexpr uint32_t coats[]={0xFAFDFD,0xB69179,0xE4E6EC,0xBEB1A4};
    float d=float(std::fmod(s.t*402.,double(circuit)*3));
    Track leader=track(d+768);
    V3 man=land(rest ? post+V3{-190,0,-300} : leader.p+along(leader.yaw+east)*-113);
    auto* q=person(s,"man",551321,man,rest ? east : leader.yaw,rest ? ActWait : ActWalk,BeachNone,rest ? 0 : d/M_);
    V3 tie=hand(q,man,leader.yaw,143,427,46);
    for(int j=0;j<4;j++) {
        float z=(j-3.f)*550+188, size=1-.041f*float(j%3);
        bool moving=j<walking;
        float at=d-j*1064.f;
        Track t=moving ? track(at) : Track{post+V3{575+53*std::sin(float(j*3)),0,z},-east+.14f*std::cos(float(j*4+2))};
        V3 base=land(t.p);
        Mat m=bed(base,t.yaw)*scale(size);
        barrier(base,t.yaw+east,318,136);
        room::add(room::span(base,t.yaw,301,142,room::Pony));
        auto* body=s.add(BOX,base,m,coats[j]);
        body->mesh=donkey;
        body->move=yeargl::HOOF;
        body->seed=second+j*2.25f;
        body->loose=moving ? 1+2*kPi*(at/stride-std::floor(at/stride)) : .5f;
        for(int i=0;i<4;i++) {
            V3 bind=base+m(sole(i,1.f));
            V3 groundFoot=moving ? plant(i,size,at).target : land(bind);
            body->sole[i]=packed(groundFoot-bind);
        }
        float phase=body->loose, clock=body->seed;
        auto* tack=s.add(BOX,base,m,paint[(j+1)%5]);
        tack->mesh=model[Saddle]; tack->move=yeargl::HOOF;
        tack->seed=clock; tack->loose=-phase;
        s.soft(base,318,841,t.yaw,.51f);
        // Follow the nose band through the same nod as the head in year_gl.
        float idle=std::sin(clock*1.9f);
        float nod=(moving ? .073f*std::sin((phase-1)*2+.83f) : .026f*idle)*.947f;
        float sway=moving ? 7*std::sin(phase-1) : 5*idle;
        float lift=moving ? -5*std::cos(2*(phase-1)) : idle*1.7f;
        V3 nose=base+m(V3{sway,443+lift,132}+rx(nod)({0,55,254}));
        rope(s,nose,moving ? tie : post+V3{0,447,z});
        tie=base+m({-87,473,-128});
        if (moving) {                                     // a child in the saddle, carried by the same sway and lift
            why=j ? "I'm having a donkey ride!" : "Mine is called Biscuit and he goes first!";
            const uint32_t who=551341+uint32_t(s.day%7)*11+uint32_t(j);
            person(s,who%2 ? "girl" : "boy",who,base+m(V3{sway,514+lift,-46}),t.yaw,ActSit,BeachAstride);
        }
    }
    why="We're keeping the little grey company.";
    if (!rest) {                                          // the first rider's mother keeps beside them all the way
        Track escort=track(d-920);
        V3 beside=land(escort.p-along(escort.yaw+east)*458);
        person(s,"woman",551327,beside,escort.yaw,ActWalk,BeachNone,d/M_);
    }
    why="I'm minding the donkeys till the next ride.";
    person(s,"oldman",551329,sand({333,23.63f}),east,ActWait);
}
}
