// People who know this stretch by heart, even in January.
void swim(Stage& s,int i,bool cold) {
    using namespace city;
    float phase=second*(i%2 ? .147f : .215f)+i*2.04f;
    float v=(cold ? 58.f : 44.f)+2.5f*std::sin(phase);
    // Keep the lanes parallel for the whole crossing, even where the
    // bank ends in a steep step. Leave the raft to landward at ebb.
    const float mid=cold ? 58.f : 44.f;
    float lane=cold ? 358.2f : 357.6f;
    for (float dv:{-2.5f,0.f,2.5f}) lane=std::max(lane,edge_at(mid+dv,460,false).x/B);
    if (!cold && lane>364 && lane<371) lane=371;
    V3 p=sand({lane+.81f*i,v});
    p.y=water(p)+9*std::sin(phase*4);
    float yaw=std::cos(phase)>0 ? 0.f : kPi;
    why=cold ? "We're in every morning before breakfast." : "I'm swimming across to the other flag.";
    auto* q=person(s,i%2 ? cold ? "oldwoman" : "youngwoman" : cold ? "oldman" : "youngman",
        198321+i,p,yaw,ActStand,i%2 ? BeachBreast : BeachCrawl);
    if (q) {
        q->outfit=2;
        if (people_beach_lasts(q->look,BeachBreast)<0) { q->now.p[1]-=498; q->was=q->now; }
    }
}
void locals(Stage& s) {
    using namespace city;
    for (int i=0;i<2;i++) {
        float r=second*.21f+i*2.1f;
        float v=i ? 35+1.78f*std::sin(r) : 55+4.78f*std::sin(r);
        V3 p=sand({i ? 342.f : 347.f,v});
        float yaw=std::cos(r)>0 ? 0.f : kPi;
        p=passBy(9201+i,p,yaw,false,true);
        why=i ? "We're giving the dog a run." : "I'm doing my morning run.";
        person(s,i ? "oldman" : "youngwoman",9201+i,p,yaw,i ? ActWalk : ActRun,BeachNone,second*(i ? 1.f : 2.6f));
        if (i) {
            V3 dog=sand({344+1.4f*std::sin(2*r),35+2.26f*std::sin(r+.6f)});
            if (dog.y<water(dog)-30) dog=paddle(point(dog),25);
            feet::get(9827).onSand=true;
            person(s,"dog",9827,dog,std::atan2(2.8f*std::cos(2*r),2.26f*std::cos(r+.6f)),ActRun,BeachNone,second*2.5f);
        }
    }
    why="Somebody lost a wedding ring down here.";
    float t=second*.113f;
    V3 p=sand({346.6f+.45f*std::cos(t),58.3f+2.4f*std::sin(t)});
    float yaw=std::atan2(-.45f*std::sin(t),2.4f*std::cos(t));
    p=passBy(82819,p,yaw,false,true);
    auto* q=person(s,"oldman",82819,p,yaw,ActWalk,BeachDetector,second*.68f);
    if(q) { p={q->now.p[0],q->now.p[1],q->now.p[2]}; yaw=q->now.yaw; }
    V3 h=hand(q,p,yaw,138,423,125);
    V3 disc=land(p+ry(yaw)({190*std::sin(second*2),0,410}))+up(28);
    s.pole(h,disc,7,0x333336);
    s.add(BALL,disc,scale(53,7,53),0x353338);
    s.add(BOX,h+up(25),ry(yaw)*scale(47,49,31),0x193039);
}
void kite(Stage& s,int i) {
    using namespace city;
    if (s.wind<.19f || s.wind>.62f || !s.between(10.f,17.3f)) return;
    why="I'm trying to get it above the huts.";
    V3 p=sand(i ? UV{345,36} : UV{346,46.3f});
    float t=second*.54f+float(i)*2;
    V3 k=p+V3{-s.from[0],0,-s.from[1]}*(5700+770*std::sin(t))
        +V3{700*std::sin(t*1.3f),5050+520*std::sin(t*.7f),710*std::cos(t)};
    float yaw=toward(p,k);
    auto* q=person(s,i ? "man" : "teenboy",2931+i,p,yaw,ActLookUp,BeachKite);
    V3 h=hand(q,p,yaw,-53,547,153), axle=ry(yaw)({54,0,0});
    s.pole(h-axle,h+axle,8,ash); s.pole(h-axle*.52f,h+axle*.52f,15,ivory);
    auto cord=[&](float f){return lerp(h,k,f)-up(700*f*(1-f));};
    for(int j=0;j<9;++j) s.pole(cord(j/9.f),cord((j+1)/9.f),2.1f,0xE9DFC3);
    Mat face_=ry(yaw)*rx(.51f)*rz(.27f*std::sin(2*t));
    s.add(KITE,k,face_*scale(380),i ? 0xD95C39 : 0xF1B636);
    V3 end=k+face_({0,-380,0});
    for(int j=0;j<8;++j) {
        V3 to=end+V3{-36*s.from[0]+44*std::sin(t*4-j),-136,-38*s.from[1]+38*std::cos(t*4-j)};
        s.pole(end,to,2,ivory);
        if(j>1) put(s,Bow,to,face_*rz(.56f*std::cos(t+j)),paint[j%5]);
        end=to;
    }
}
V3 flying;
float kicked=-10;
V3 kickAt;
void play(Stage& s,bool cricket) {
    using namespace city;
    why=cricket ? "We need somebody out at square leg." : "Give us a kick back, will you?";
    V3 a=sand(cricket ? UV{341.4f,60} : UV{341,35.8f}), b=sand(cricket ? UV{345.3f,60} : UV{344,35});
    float turn=toward(a,b), cycle=cricket ? 1.68f : 1.46f;
    float phase=std::fmod(second,cycle*2)/cycle;
    float t=phase<1 ? phase : 2-phase;
    auto* q=person(s,"teenboy",2512+unsigned(cricket),a,turn,ActStand,cricket ? BeachBat : BeachKick,0,std::fmod(second+(cricket ? 1.3f : 1.2f),cycle*2));
    person(s,"man",2832+unsigned(cricket),b,turn+kPi,ActStand,cricket ? BeachBowl : BeachKick,0,std::fmod(second+cycle+(cricket ? 1.4f : 1.2f),cycle*2));
    float hit=std::remainder(second,cycle*2);
    float cut=.52f*std::sin(hit*4.4f)*std::exp(-hit*hit*3.f);
    if (cricket) {
        put(s,Wicket,land(a-along(turn)*255),ry(turn));
        put(s,Bat,hand(q,a,turn,-21,438,115),ry(turn)*rx(-.19f-cut)*rz(.12f));
        person(s,"girl",28341,land(b+V3{20,0,510}),turn+kPi,ActClap);
    }
    V3 dir=along(turn);
    float radius=cricket ? 19.f : 48.f;
    V3 ball=lerp(a+dir*148,b-dir*148,t)+up(radius+4*t*(1-t)*(cricket ? 571.f : 305.f));
    if (cricket) ball=ball+up(139*(1-t)+t*553);
    if (!cricket) {
        if (gap(lara,ball)<376 && std::abs(lara.y-ball.y)<315 && second-kicked>2.5f) {
            kicked=second; kickAt=ball;
            if (ears) {float at_[3]={ball.x,ball.y,ball.z}; ears("ball",at_,.68f);}
        }
        float f=second-kicked;
        if(f>=0 && f<1) ball=lerp(kickAt,b-dir*148+up(radius),f)+up(f*(1-f)*1630);
        flying=ball;
    }
    s.add(BALL,ball,scale(radius),cricket ? 0xEBBD29 : 0xE56D40);
}
void stack(Stage& s,V3 depot) {
    for(int i=0;i<7;++i) {
        V3 p=land(depot+V3{float(i)*65-170,0,13*std::cos(i*2.f)});
        put(s,Folded,p,ry(east+.054f*std::sin(4.f*i))*rx(-.35f+.018f*i),0xFFFFFF,print[i%2]);
    }
    barrier(depot,0,193,157);
    room::add(room::span(depot,east,151,169,room::Rack));
    for(int j=0;j<2;j++) {
        float y=250.f+15*j;
        V3 a=depot+V3{-297,y,-147}, b=a+V3{483,7,0}, offset{0,0,294};
        for(float u:{0.f,1.f}) {
            V3 p=a+offset*u, q=b+offset*u;
            V3 mid=lerp(p,q,.51f)-up(15);
            s.pole(p,mid,7,0xC7A565); s.pole(mid,q,7,0xB2915A);
        }
        s.pole(a,a+offset,7,ash);s.pole(b,b+offset,7,ash);
        if(!j) {
            V3 knot=b+offset*.45f;
            s.add(BALL,knot,scale(19,14,22),0xB48F5C);
            s.pole(knot,knot+V3{32,-99,24},6,ash);
            s.pole(knot,knot+V3{41,-79,-22},6,ash);
        }
    }
}
#include "city_beach_donkeys.inl"
void showmen(Stage& s) {
    using namespace city;
    why="I've got to get the chairs back by six.";
    V3 depot=sand({334.1f,46.8f});
    stack(s,depot);
    V3 p=land(depot+V3{462,0,328*std::sin(.39f*second)});
    float yaw=std::cos(.39f*second)<0 ? kPi : 0.f;
    carry(s,person(s,"oldman",922311,p,yaw,ActWalk,BeachNone,second*.77f),p,yaw,5);
    why="I want the towers finished before high water.";
    p=sand({339,54});
    room::add(room::span(p,0,0,529,room::Tower));
    put(s,Fort,p,bed(p,.4f)*scale(2.16f,1+std::clamp((s.hour-10)*.63f,0.f,4.5f),2.16f));
    person(s,"man",42833,land(p+V3{822,0,0}),-east,ActTend,BeachPat);
    put(s,Pail,land(p+V3{788,0,248}),{},0xDDA835);
    why="We're getting the boats up the beach.";
    person(s,"docker",42837,sand({338,68}),east,ActHandsOn,BeachHaul);
    drove::parade(s);
    V3 booth=sand({332.8f,34.8f});
    barrier(booth,east,136,308);
    put(s,Theatre,booth,ry(east));
    float showTime=std::fmod(s.hour-11.5f,2.f);
    if (s.hour<11.5f || s.hour>15.78f || showTime>.25f) return;
    why="We've come for the puppet show.";
    for(int i=0;i<2;++i) {
        V3 head=booth+V3{263,856+66*std::sin(second*4+i*3),i ? 132.f : -132.f};
        s.add(BALL,head,scale(50),i ? 0xC6A47A : 0x78A560);
        s.add(BALL,head-up(115),scale(56,107,73),i ? red : 0x507441);
        s.add(BALL,head+V3{32,41,0},scale(55,26,59),i ? navy : 0x648340);
        s.add(BALL,head+V3{48,1,0},scale(14,14,14),0x222024);
    }
    for(int i=0;i<14;++i) {
        float angle=.51f+float(i%7)*.35f;
        V3 child=land(booth+along(angle)*(1010+float(i/7)*417));
        person(s,i%2 ? "boy" : "girl",39533+i,child,toward(child,booth),i<7 ? ActSitFloor : i%3 ? ActLaugh : ActClap,i<7 ? BeachKnees : BeachNone);
    }
}
void night(Stage& s) {
    using namespace city;
    why="We're staying to see the pier light up.";
    for(int i=0;i<2;i++) person(s,i ? "youngman" : "youngwoman",33181+i,sand({337.62f,46.43f+.28f*i}),east,ActSitFloor,BeachKnees);
    V3 p=sand({337,16.5f});
    why="We've got time for one more before the last bus.";
    for(int i=0;i<4;i++) {
        V3 a=land(p+along(float(i)*1.42f+.29f)*677);
        person(s,i%2 ? "youngman" : "youngwoman",18261+i,a,toward(a,p),i==1 ? ActGuitar : ActSitFloor,i==1 ? BeachStrum : BeachSitBack);
    }
    for(int i=0;i<8;++i) {
        V3 d=along(i*1.81f);
        s.pole(p+d*208,p+up(97)-d*51,20,0x654732);
        auto* q=s.add(FLAME,p+d*72,ry(second*.7f+i)*scale(166,177+57*std::sin(6*second+i),150),0xFF9C3A);
        q->glow=1.4f;
    }
    for (int i=0;i<16;i++) {
        float t=std::fmod(second*.51f+float(i)*.327f,1.f);
        V3 mote=p+up(112+456*t)+along(i*2.6f)*(69+26*std::sin(t*8))-V3{s.from[0],0,s.from[1]}*(177*t*t);
        s.add(BALL,mote,scale(5*(1-t),9*(1-t),5*(1-t)),0xFFB444)->glow=2;
    }
    for(int i=0;i<3;i++) {
        V3 spot=land(p+along(.99f+.172f*i)*608);
        s.add(BALL,spot+up(51),scale(19,53,19),0x416343);
        s.pole(spot+up(73),spot+up(123),9,0x354C35);
        s.pole(spot+up(28),spot+up(68),19,ivory);
    }
    s.light(p+up(134),207,0xFF9642,.83f);
}
void fishing(Stage& s) {
    using namespace city;
    why=tide::now()<-1.25f ? "At low water you can see the worm casts all the way out to the pier." : "The bass come in with the flood.";
    for(int j:{0,4,6}) {
        UV site=beach::groyne(j,.86f);
        V3 p=s.at(site.u,site.v);
        if (p.y>-700 || p.y<water(p)) continue;
        float yaw=east-.35f+.4f*std::sin(float(j)*4.f);
        auto* q=person(s,j==4 ? "man" : "oldman",15953+j,p,yaw,ActWait);
        if(!q) continue;
        V3 h=hand(q,p,yaw,-43,507,127);
        V3 rod=along(yaw)*.68f+up(.73f);
        V3 last=h-rod*201;
        for(int i=0;i<5;i++) {
            V3 to=h+rod*(258.f*(i+1))-up(6.f*i*i);
            s.pole(last,to,7.f-i,0x403C34);
            last=to;
        }
        V3 end=p+along(yaw)*5290; end.y=water(end);
        s.pole(last,end,1.1f,0xCCCCB6);
        s.add(BALL,h-up(42),scale(23),0xBAC1BE);
        put(s,Pail,p-along(yaw)*181,{},navy);
    }
}
void regulars(Stage& s,beach::Day d) {
    using namespace city;
    if (d.wind>.74f || d.rain>.09f) {
        if (s.between(7.f,19.f)) {
            // Two chairs locked to the hire rack for the winter.
            V3 rack=sand({334.1f,46.8f});
            stack(s,land(rack+V3{-272,0,-117}));
            for (int j=0;j<2;j++) {
                V3 foot=land(rack+V3{0,0,269.f*j});
                put(s,Folded,foot,bed(foot,east)*rx(-.14f),0xFFFFFF,print[j]);
                s.pole(foot+V3{-88,316,0},foot+V3{-77,-27,0},14,ash);
                barrier(foot,east,137,48);
            }
            V3 prev=rack+V3{0,343,-118};
            for(int j=1;j<=16;j++) {
                float u=j/16.f;
                V3 next=rack+V3{-2,343-218*u*(1-u),-118+505*u};
                s.pole(prev,next,5,j%2 ? 0x8A8580 : 0x444741);
                if (j==8) s.add(BOX,next-up(22),scale(19,29,31),0xC89646);
                prev=next;
            }
            why="We're waiting for the squall to pass.";
            for(int i=0;i<3;++i) person(s,i ? "woman" : "oldman",13482+i,s.at(326.39f,17.19f+i*.45f),east,ActWarmHands);
        }
        return;
    }
    if (s.between(20.f,23.35f) && s.day>=120 && s.day<265) night(s);
    if (left>=20 && s.between(6.75f,18.25f)) fishing(s);
    bool early=s.between(6.6f,9.13f);
    if (early || (left<20 && s.between(10.f,16.7f))) locals(s);
    if (s.between(8.42f,9.15f) || (s.between(7.1f,7.77f) && left>20))
        for(int i=0;i<4;i++) swim(s,i,true);
    if (!s.between(9.55f,17.52f) || left<20) return;
    showmen(s);
    if (s.between(10.5f,16.75f)) {
        kite(s,0); play(s,false);
        if (left>=56) { kite(s,1); play(s,true); }
        if (left>=100) for(int i=0;i<5;++i) swim(s,i,false);
    }
}
void gull(Stage& s,V3 p,float yaw,float beat,float bank=0) {
#ifdef WITH_RIDES
    boat::nearBoat.avoid(p.x,p.z,2,&p.y); // JOY boat
#endif
    if (gap(p,{s.ex,0,s.ez})>128*M_) return;
    if (beat<0) p.y=std::max(p.y,water(p)-10);
    if (p.y<water(p)-12) return;
    Mat m=ry(yaw)*rz(bank);
    put(s,Gull,p,m);
    if (beat>=0) {
        float flap=std::sin(10*beat)*(.08f+.52f*std::max(0.f,std::cos(beat*2)));
        for(float x:{-1.f,1.f}) put(s,Wing,p+m({0,102,0}),m*scale(x,1,1)*rz(flap+.12f));
    }
}
V3 perch(Stage& s,int site,int i,bool other) {
    if (site==7) {
        float v=(other ? 39.8f : 51.8f)+.32f*i;
        V3 p=s.at(beach::wall(v)-.18f,v);
        p.x=(beach::wall(v)-.059f)*B;
        return p+up(447);
    }
    if (site==8) {
        V3 p=sand({342,26});
        // Ridge of the shore worker's lookout, 3.62 m deck + 3.19 m roof.
        p.z+=float(i-2)*289;
        return p+up(6.81f*M_);
    }
    float f=(other ? .16f : .546f)+.025f*i+.006f*std::sin(3.6f*i+site);
    UV a=beach::groyne(site,f);
    // The top is a PLAT, the piles are north of its centre line.
    city::Ground g;
    V3 p=sand(a);
    if (city::ground(float(origin[0]+a.u*B),float(origin[1]+890),float(origin[2]+a.v*B),g)
        && !g.water && g.height<-740) p.y=std::max(p.y,g.height);
    // A high bank can crest against one side of the boards.
    V3 feet=along(std::atan2(s.from[0],s.from[1])+east)*19;
    p.y=std::max(p.y,std::max(land(p+feet).y,land(p-feet).y))+3;
    return p;
}
void gulls(Stage& s) {
    float wind=std::atan2(s.from[0],s.from[1]);
    struct Flock { double since=-100; bool other=false,disturbed=false; };
    static Flock flock[9];
    static int day=-1;
    if (day!=s.day) { for(auto& f:flock) f=Flock{};day=s.day; }
    for (int j=0;j<9;j++) {
        int n=j==7 ? 6 : j==8 ? 4 : j==2 || j==3 ? 11 : 4+j%4;
        auto& f=flock[j];
        V3 centre=perch(s,j,n/2,f.other);
        if (s.far_(centre.x/B,centre.z/B)>55) continue;
        if (s.t-f.since>13.8 && f.since>=0) { f.other=!f.other; f.since=-100; }
        V3 first=perch(s,j,0,f.other),span=perch(s,j,n-1,f.other)-first;
        auto near=[&](V3 p){
            float u=std::clamp(dot(p-first,span)/std::max(1.f,dot(span,span)),0.f,1.f);
            return length(p-first-span*u)<6*M_;
        };
        bool startled=near(lara) || near(flying);
        for(int k=0;!startled && k<report.n;k++) {
            const auto& q=report.folk[k];
            if (!q.sits && std::abs(centre.z-q.z)<4700 && std::abs(centre.x-q.x)<4700)
                startled=near({q.x,q.y,q.z});
        }
        if(f.since<0 && startled && !f.disturbed) {
            f.since=s.t;
            s.noise("gull_long",centre,5,.94f,574+j);
        }
        f.disturbed=startled;
        for(int i=0;i<n;i++) {
            V3 p=perch(s,j,i,f.other);
            float t=float(s.t-f.since)-.49f*roll(unsigned(j*353+i));
            if (f.since<0 || t<=0) {gull(s,p,wind,-1);continue;}
            V3 away=perch(s,j,i,!f.other);
            if (t>=13) {gull(s,away,wind,-1);continue;}
            float u=t/13,a=2*kPi*u;
            auto arc=[&](float angle) {
                uint32_t h=unsigned(j*97+i)*37;
                return V3{(3600+1820*roll(h))*std::sin(angle), (2560+2390*roll(h+1))*std::sin(angle*.5f),
                          (1820+1420*roll(h+2))*(1-std::cos(angle))};
            };
            V3 v=arc(a+.014f)-arc(a)+(away-p)*.00223f;
            gull(s,lerp(p,away,u)+arc(a),std::atan2(v.x,v.z),t+i,.35f*std::sin(a*.5f));
        }
    }
    // The sound and the first birds reach the bus stop before the sea is visible.
    if (s.between(5.45f,20.65f)) for(int i=0;i<14;i++) {
        float a=i*2.4f+second*(.21f+.019f*(i%4));
        float u=318.f+float((i*11)%29), v=22.f+float((i*19)%64);
        V3 p{B*(u+7*std::sin(a)),5780+178.f*i+642*std::sin(1.5f*a),B*(v+5*std::cos(a))};
        gull(s,p,std::atan2(7*std::cos(a),-5*std::sin(a)),second+i,.24f);
    }
    if (s.between(11.5f,16.f) && s.far_(335,86)<31 && s.rain<.09f) {
        float t=std::fmod(s.hour*beach::hourSeconds+float(s.day%45),289.f);
        V3 chips=s.at(335,86)+up(7), post=s.at(337,84)+up(452);
        float take=std::clamp((t-1)*.6f,0.f,1.f), escape=std::clamp((t-2.67f)*.21f,0.f,1.f);
        V3 p=lerp(post,chips,take)+V3{4950,3690,2380}*escape;
        if (t<7.44f) {
            float yaw=t<2.67f ? toward(post,chips) : 1.12f;
            gull(s,p,yaw,t>=1 ? t : -1);
            V3 chip=t<2.67f ? chips : p+ry(yaw)({0,144,147});
            s.add(BOX,chip,ry(.7f)*scale(52,13,11),0xECBA64);
        }
    }
    s.noise("gull_laugh",s.at(338,46),7,.86f,132);
}