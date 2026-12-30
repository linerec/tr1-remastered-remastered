void lowWater(Stage& s) {
    using namespace city;
    V3 hull=land({362*B,0,67*B});
    if(gap({s.ex,0,s.ez},hull)<86*M_ && hull.y>=tide::water(362,67)-94) {
        barrier(hull,.31f+east,737,260);
        s.soft(hull,530,1480,.31f,.76f);
    }
    if(s.rain>.48f || s.wind>.82f) return;
    // Each day's work goes down the sand between the families, not through their rugs.
    static int laid=-1;
    static float lane[std::size(shore::shifts)];
    if(laid!=planned) {
        laid=planned;
        for(auto& q:lane) {
            const float v=shore::shifts[&q-lane].v;
            float best=-1;
            for(float d:{0.f,.8f,-.8f,1.6f,-1.6f,2.4f,-2.4f,3.2f,-3.2f,4.f,-4.f,4.8f,-4.8f}) {
                float room_=4;
                for(float u=6;u<16;u+=.5f) room_=std::min(room_,beach::clearance({beach::wall(v+d)+u,v+d})*1.7f);
                for(int i=0;i<plan.n;i++) {
                    const auto& p=plan.group[i].pitch;
                    if(p.u>beach::wall(v)+5) room_=std::min(room_,std::abs(p.v-v-d));
                }
                for(auto* o=lane;o<&q;o++) room_=std::min(room_,std::abs(*o-v-d));
                for(float game:{35.4f,60.f}) room_=std::min(room_,std::abs(v+d-game));       // the ball and the bat (play)
                if(room_>best+.05f) {best=room_; q=v+d;}
                if(best>2.3f) break;
            }
        }
    }
    for(const auto& daily:shore::shifts) {
        shore::Shift row=daily;
        row.v=lane[&daily-shore::shifts];
        shore::Work w;
        unsigned seed=87950+unsigned(&daily-shore::shifts);
        if(!shore::position(w,row,beach::wall(row.v)*B,s.day,s.hour,second,tide::now(),ground)) continue;
        V3 p=land({w.x,0,w.z});
        if(p.y<-3650 || gap({s.ex,0,s.ez},p)>130*M_) continue;
        const float yaw=w.yaw;
        Mat m=ry(yaw);
        float walked=second*1.14f;
        why=row.what;
        if(row.job==shore::Ride) {
            if(donkey<0) continue;
            Mat frame=bed(p,yaw)*scale(1.19f);
            float phase=1+2*kPi*std::fmod(walked*M_/drove::stride,1.f);
            auto* pony=s.add(BOX,p,frame,0x784D39);
            pony->mesh=donkey; pony->move=yeargl::HOOF; pony->loose=phase; pony->seed=second;
            for(int i=0;i<4;i++) {
                V3 at=p+frame(drove::sole(i,1.f));
                pony->sole[i]=drove::packed(land(at)-at);
            }
            auto* tack=s.add(BOX,p,frame,0x463225);
            tack->mesh=model[Saddle]; tack->move=yeargl::HOOF; tack->loose=-phase; tack->seed=second;
            s.person("woman",seed,p+frame({0,514,-46}),yaw,ActSit,0,walked,BeachAstride);
            s.soft(p,344,852,yaw,.57f);
            barrier(p,yaw+east,351,156);
            continue;
        }
        bool drawing=row.job==shore::Draw;
        bool work=!w.walking;
        auto act=!work || row.job==shore::Push ? ActWalk :
                 drawing ? ActKneel : row.job==shore::Search ? ActStand : ActStoop;
        auto before=s.folk.size();
        s.person(seed%2 ? "woman" : "man",seed,p,yaw,act,0,walked,drawing && work ? BeachDig : BeachNone);
        if(s.folk.size()==before) continue;
        room::add({p,p+m({0,0,work ? 300.f : 90.f}),150,work ? room::Digging : room::Walking,room::party});     // the others keep clear of the work
        auto* q=&s.folk.back();
        q->owner=(2ull<<32)|seed;
        if(report.n<220) report.folk[report.n++]={p.x,p.y,p.z,why,yaw,false,false};
        s.soft(p,136,246,yaw,.55f);
        if(drawing) {
            if(work) for(int j=0;j<25;j++) {
                auto mark=[&](int i) {
                    float a=i*.2513f;
                    return land(p+m({157*std::cos(a),0,272+82*std::sin(a)+37*std::sin(3*a)}))+up(3);
                };
                s.pole(mark(j),mark(j+1),4,0x392A1D);
            }
            continue;
        }
        const bool fork=row.job==shore::Fork;
        V3 grip=hand(q,p,yaw,133,work && act==ActStoop ? 302.f : 425.f,work ? 182.f : 31.f);
        V3 tip=land(p+m({136,0,work ? 355.f : 114.f}))+up(work ? 16.f : 138.f);
        V3 side=m({1,0,0}),forward=m({0,0,1});
        s.pole(grip+up(61),tip,9,ash);
        if(row.job==shore::Search) {
            for(int j=0;j<12;j++) {
                auto loop=[&](float a){return tip+side*(58*std::cos(a))+forward*(58*std::sin(a));};
                s.pole(loop(j*kPi/6),loop((j+1)*kPi/6),5,0x262627);
            }
        } else if(row.job==shore::Push) {
            s.pole(tip-side*254,tip+side*254,10,ash);
            for(int j=-8;j<=8;j++) {
                V3 root=tip+side*(j*31.f);
                s.pole(root,tip-forward*238+up(78),1.7f,0xADA996);
                if(j%2==0) s.pole(root,grip,2,0x85897D);
            }
        } else {
            float wide=fork ? 38.f : 112.f;
            s.pole(tip-side*wide,tip+side*wide,7,0x484643);
            for(int i=-3;i<=3;i++) {
                V3 a=tip+side*(wide*i/3);
                s.pole(a,a-up(fork ? 86.f : 31.f),3,0x4C4E48);
            }
            put(s,Pail,work ? land(p-side*238) : grip-side*294-up(152),{},0x4C776E);
            if(work) for(int i=0;i<3;i++) {
                V3 a=land(p-forward*(211.f+i*186)+side*111);
                put(s,Mounds,a,scale(.4f),0x392B23);
                s.soft(a+side*109,53,94,yaw,.93f);
            }
        }
    }
}
