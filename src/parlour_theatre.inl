// Work in the frame of the tray. The spoon, pin rail and strings are in
// front of the proscenium, within reach from the near edge of the marble.
static constexpr int tin=0xb8af9c, brass=0xf8bd59, red=0xc31d31, blue=0x369fc6, gold=0xffbc26;
void wire(Point a,Point b,float r=.0016f,int col=brass) { rod(a,b,r,col,Metal,-1,8,false); }
void thread(Point a,Point b,float loose,int col) {
    Point prev=a;
    for(int i=1;i<=9;++i) {
        const float t=i/9.f;
        Point q=a+(b-a)*t;
        q.y-=loose*4*t*(1-t);
        rod(prev,q,.00123f,col,Plain,-1,5,false);
        prev=q;
    }
}
void lady(Point a) {
    ball(a,.018f,0xc10b21,Ice,1.05f,20);
    ball(a+Point{.009f,.011f,.009f},.0029f,0xffbda4,Ice,.65f,8);
    Point b=a+Point{-.006f,.036f,0};
    rod(a,b,.0014f,0x553620);
    rod(b,b+Point{.012f,.015f,0},.0013f,0x674327);
    face(b,b+Point{-.012f,.014f,0},b+Point{-.026f,.014f,.004f},b+Point{-.014f,.004f,.006f},0x47843a);
}
void houses() {
    for(int i : {-1,1}) {
        Point o={.251f*i,.039f,-.035f};
        rod(o,o+Point{0,.011f,0},.077f,tin,Metal,.079f,32);
        rod(o+Point{0,.009f,0},o+Point{0,.019f,0},.078f,brass,Metal,.068f,32);
        rod(o+Point{0,.016f,0},o+Point{.009f*i,.317f,0},.067f,0xe89c4c,Wafer,.008f,36);
        for(int j=0;j<3;++j) {
            float y=.02f+j*.006f;
            rod(o+Point{0,y,0},o+Point{0,y+.004f,0},.069f-.0013f*j,0xffc26a,Wafer,-1,28);
        }
        for(int j=0;j<10;++j) {
            float a=tau*j/10;
            ball(o+Point{.024f*std::cos(a)+.007f*i,.245f,.024f*std::sin(a)},.009f,0xffe1aa,Ice,1,8);
        }
        ball(o+Point{.009f*i,.32f,0},.012f,0xb71929,Ice);
        float x=.164f*i;
        box({x-.015f,.126f,-.115f},{x+.015f,.32f,.07f},0xffcb72,Wafer);
        for(float d : {-.006f,.006f})
            box({x+d-.001f,.126f,.069f},{x+d+.001f,.32f,.072f},0xffe8cf);
        box({x-.024f,.302f,-.121f},{x+.024f,.316f,.074f},0xe9a75c,Wafer);
    }
}
void fabric(const Stage& t) {
    // A folded red napkin, two hems of yellow stitching.
    const float lift=t.curtain();
    for(int side : {-1,1}) {
        Point old{},edge{};
        for(int i=0;i<=42;++i) {
            float f=i/42.f,x=side*(.153f-f*(.154f-.122f*lift));
            float pleat=.011f*std::cos(tau*f*7);
            Point a={x,.137f+.011f*f+lift*(.032f+.086f*f)+pleat*.44f,.021f+pleat};
            Point b={side*(.154f-f*(.155f-.076f*lift)),.349f,.02f+pleat*.62f};
            if(i) {
                face(old,a,b,edge,0xa41528,Cloth);
                wire(old,a,.0027f,brass);
                if (i%2==0) wire(a,a+Point{0,-.009f,0},.0012f);
            }
            old=a; edge=b;
        }
    }
}
void deck(const Stage& t) {
    box({-.33f,.011f,-.216f},{.33f,.017f,.216f},tin,Metal);
    for(float i : {-1.f,1.f}) {
        const float x=.325f*i,z=.211f*i;
        box({x-.006f,.015f,-.215f},{x+.006f,.05f,.215f},tin,Metal);
        box({-.329f,.013f,z-.004f},{.329f,.05f,z+.004f},tin,Metal);
        wire({x,.05f,-.212f},{x,.05f,.212f},.004f,tin);
        wire({-.325f,.05f,z},{.325f,.05f,z},.004f,tin);
        for(float side : {-1.f,1.f}) {
            ball({.298f*i,.009f,.186f*side},.015f,brass,Metal,.58f);
            wire({x,.036f,.06f*side},{i*.362f,.061f,.06f*side},.005f,tin);
            box({i*.163f-.015f,.017f,.079f*side-.014f},{i*.163f+.015f,.112f,.079f*side+.014f},0xe0a04c,Wafer);
        }
        wire({i*.362f,.061f,-.06f},{i*.362f,.061f,.06f},.005f,tin);
    }
    auto sweet=[&](float x,float z,float u,float w) {
        box({x,.10f,z},{u,.126f,w},0xfbd8a4,Nougat);
    };
    sweet(-.19f,-.138f,-.046f,.104f); sweet(.046f,-.138f,.19f,.104f);
    sweet(-.046f,-.138f,.046f,-.067f); sweet(-.046f,.025f,.046f,.104f);
    for(int i=0;i<20;++i) {
        float x=.017f*i-.167f;
        ball({x,.108f+.01f*std::sin(i*3.6f),.104f},.003f+(i%3)*.001f,i%3 ? 0x964828:0x818c42,Plain,.84f,8);
    }
    const float split=t.trap || t.act>=3 ? .047f : .038f*(t.act==2?t.rise(0):0);
    for(float sign : {-1.f,1.f}) {
        float x=sign*(split+.023f);
        box({x-.0228f,.12f,-.067f},{x+.0228f,.127f,.025f},0xe59f52,Wafer);
        wire({x,.126f,-.058f},{x,.126f,.015f},.001f);
    }
    const float floor=.035f+.082f*t.lift();
    box({-.041f,floor-.006f,-.061f},{.041f,floor,.019f},0xc49c70,Metal);
    for(float sign : {-1.f,1.f}) {
        float x=sign*.041f;
        wire({x,.027f,-.057f},{x,.10f,-.057f});
        wire({x,.027f,.019f},{x,.10f,.019f});
    }
    if (t.act==2) {
        const float catchX=.071f*(t.latched?1:t.rise(2));
        rod({catchX-.055f,.115f,.025f},{catchX+.055f,.115f,.025f},.005f,brass,Metal);
        ball({catchX+.055f,.115f,.032f},.007f,0xd43528,Ice);
    }
    const float route=t.act>=3?t.cherry:0;
    lady({route*.174f,(t.trap || t.act>=3 ? floor:.127f)+.018f,-.022f-.042f*route});
}
void canal(const Stage& t,float time) {
    const bool low=t.act>=3;
    const float depth=low?t.basin:t.water;
    for(int i=0;i<24;++i) {
        const float x=-.317f+i*.0264f;
        auto level=[&](float u) {
            return .017f+(u<-.18f?t.water:depth)+t.ripple*std::cos(u*55)+.001f*std::sin(7*time+65*u);
        };
        face({x,level(x),.204f},{x+.0264f,level(x+.0264f),.204f},
             {x+.0264f,level(x+.0264f),-.204f},{x,level(x),-.204f},0x267e89,Water);
    }
    if (t.rescue>32) for(int j=0;j<12;++j) {
        float s=(51-t.rescue)/30.f,a=tau*j/12;
        float h=.045f+s*(.88f+.09f*(j%3))-4.9f*s*s;
        if(h>.043f) ball({-.125f+.36f*s*std::cos(a),h,.145f+.24f*s*std::sin(a)},.003f,0x67cbdd,Water,1.5f,8);
    }
    if (!low) return;
    const float latch=t.linked?1.f:t.rise(1);
    for (int i=0;i<2;++i) {
        float x=.045f+.052f*i,y=.02f+.061f*(i?(t.linked?t.rise(0)*t.wet:0):latch);
        if (t.act==4) y=.081f;
        box({x,y,-.107f},{x+.009f,y+.069f,.034f},i ? 0xd98d3e:0xffc475,Wafer);
        wire({x,y+.062f,.032f},{x,y+.062f,.085f},.004f,i?red:blue);
    }
    float bend=t.wet*.045f;
    for(int i=0;i<12;++i) {
        float a=i/12.f,b=(i+1)/12.f;
        auto edge=[&](float f,float z){return Point{.126f+f*f*bend,.021f+f*(.065f-bend),z};};
        face(edge(a,.039f),edge(a,-.086f),edge(b,-.086f),edge(b,.039f),0xcca26a,Wafer);
    }
    if (t.rise(2)>.13f) {
        wire({-.22f,.121f,.115f},{-.146f,.09f,.119f},.007f,tin);
        for(int i=0;i<8;++i) {
            float u=std::fmod(time*2.8f+i/8.f,1.f);
            ball({-.146f+.034f*u,.09f-u*u*.057f,.119f},.0037f,0x98eeff,Water,1.45f,8);
        }
    }
    if (t.linked && t.rise(0)>.2f) for(int i=0;i<11;++i) {
        float u=std::fmod(time*.76f+i/11.f,1.f);
        ball({u*.19f,.018f+depth,-.052f+.015f*std::sin(i*6.8f)},.0023f,0xa5dce8,Water,1,8);
    }
}
void rig(const Stage& t) {
    // The two arms of the sugar tongs clasp the tray and support the spoon.
    for(float side : {-1.f,1.f}) {
        float x=side*.287f;
        for(float d : {-.006f,.006f}) {
            wire({x+d,.007f,.228f},{x+d,.042f,.231f},.004f,tin);
            wire({x+d,.042f,.231f},{x+d,.338f,.048f},.004f,tin);
            wire({x+d,.338f,.048f},{x+d,.388f,.042f},.007f,tin);
        }
        ball({x,.345f,.046f},.009f,brass,Metal);
    }
    rod({-.308f,.368f,.041f},{.301f,.368f,.041f},.006f,0xd8d7cb,Metal,.004f,18);
    for(int i=0;i<10;++i) {
        float a=i/10.f,b=(i+1)/10.f;
        auto bowl=[](float f,float side) {
            return Point{.297f+.078f*f,.368f+.016f*std::sin(f*3.14159f)*side,.041f+.017f*std::sin(f*3.14159f)};
        };
        face(bowl(a,-1),bowl(b,-1),bowl(b,1),bowl(a,1),0xd7d2bd,Metal);
    }
    const float bob=std::sin(t.line[2].swing)*.12f;
    const Point stopper={.129f+bob,.294f-.149f*t.stop(),.10f};
    const Point moon={-.125f+.12f*std::sin(t.line[1].swing),t.moon(),.148f};
    ball(moon,.028f,0xffdf50,Ice,.97f,24);
    if(t.rescue) {
        const float f=clamp01((51-t.rescue)/14.f);
        const Point spoon=moon+Point{0,-.021f,-.11f*(1-f)};
        ball(spoon,.036f,0xc6d8dd,Metal,.28f);
        wire(spoon,{-.094f,.199f,-.325f},.006f,tin);
    }
    rod(stopper+Point{0,-.034f,0},stopper,.004f,0x98c6c1,Ice,.025f,8);
    rod(stopper,stopper+Point{0,.022f,0},.025f,0xc5e6da,Metal,.009f,8);
    for(int i=0;i<6;++i) {
        float a=tau*i/6;
        ball(stopper+Point{.024f*std::cos(a),-.008f,.024f*std::sin(a)},.004f,0xffefb3,Metal,1.7f,8);
    }
    for(int i=0;i<3;++i) {
        int col=i==0?red:i==1?blue:gold;
        float x=(i-1)*.079f;
        float slack=.011f*clamp01(1-t.line[i].tension/.12f);
        Point handle={x,t.grip(i),.274f},pin={x,.368f,.041f};
        Point end=i==0?Point{-.146f,.15f+.15f*t.curtain(),.019f}:i==1?moon:stopper;
        if(t.act==2) end=i==0?Point{-.033f,.126f,.025f}:i==1?Point{.041f,.035f+.082f*t.lift(),.019f}:stopper;
        if(t.act>=3) end=i==0?Point{.097f,.08f+.062f*(t.linked?t.rise(0):0),.083f}:
                               i==1?Point{.045f,.08f+.06f*t.rise(1),.085f}:Point{-.22f,.121f,.115f};
        Point guide={end.x,.368f,.041f};
        thread(handle,pin,slack,col);
        if(std::fabs(x-end.x)>.0002f) thread(pin,guide,.002f,col);
        thread(guide,end,slack,col);
        ball(pin,.008f,col,Ice,1,10);
        ball(handle,.0085f,col,Ice,1.15f,12);
        wire(handle,handle+Point{0,-.019f,0},.002f,col);
        if (t.active && i==t.chosen) {
            for(int j=0;j<16;++j) {
                auto loop=[&](int k){float a=tau*k/16;return handle+Point{.014f*std::cos(a),.014f*std::sin(a),0};};
                wire(loop(j),loop(j+1),.002f,0xfff4ac);
            }
        }
    }
    if (t.act==1) {
        wire({.146f,.217f,.08f},{.162f,.217f,.102f},.003f);
        wire({.162f,.217f,.102f},{.143f,.217f,.116f},.003f);
    }
}
void plan() {
    // On the reverse of the torn plan, the route runs below a pencilled 14.
    box({-.188f,.05f,-.157f},{.188f,.329f,-.153f},0xf5dcac,Paper);
    // A night drop painted on the front of the plan.
    box({-.187f,.051f,-.153f},{.187f,.328f,-.152f},0x234472,Sky);
    for(int i=0;i<33;++i) {
        float x=.14f*std::sin(7.31f*i),y=.21f+.105f*std::cos(4.3f*i);
        if(y<.171f) continue;
        float d=i%4==0?.007f:.003f;
        wire({x-d,y,-.151f},{x+d,y,-.151f},.00085f,0xffebaa);
        wire({x,y-d,-.151f},{x,y+d,-.151f},.00085f,0xffebaa);
    }
    for(int i=0;i<13;++i) {
        float x=-.149f+.023f*i,y=.153f+.009f*std::sin(i*4.7f);
        if(i==3 || i==10) y+=.045f;
        box({x,.115f,-.151f},{x+.023f,y,-.148f},0x363654);
        face({x,y,-.148f},{x+.011f,y+.018f,-.148f},{x+.012f,y+.018f,-.148f},{x+.023f,y,-.148f},0x32273d);
        for(int j=0;j<2;++j) box({x+.005f+.009f*j,y-.012f,-.148f},{x+.008f+.009f*j,y-.005f,-.147f},0xffc360);
    }
    auto pen=[&](float x,float y,float a,float b,int ink=0x643b24,float r=.0014f) {
        rod({-x,y,-.159f},{-a,b,-.159f},r,ink,Plain,-1,6);
    };
    for(int i=0;i<7;++i) {
        float x=-.161f+i*.046f;
        if(i!=6) pen(x,.145f,x,.211f); pen(x,.211f,x+.022f,.23f); pen(x+.022f,.23f,x+.046f,.211f);
        pen(x,.145f,x+.045f,.145f);
    }
    pen(-.17f,.135f,.17f,.135f);
    for(int i=0;i<8;++i) pen(-.17f+i*.026f,.072f,-.146f+i*.026f,.135f,0x996e45,.0007f);
    pen(.094f,.19f,.106f,.201f); pen(.106f,.201f,.106f,.154f);
    pen(-.166f,.249f,.166f,.249f); pen(-.166f,.255f,.166f,.255f);
    for(int i=0;i<12;++i) {
        float x=-.16f+.028f*i;
        pen(x,.305f,x+.026f,.305f); pen(x,.305f,x,.26f);
        pen(x+.007f,.295f,x+.019f,.295f,0x86502d,.0008f);
        pen(x+.007f,.285f,x+.019f,.285f,0x86502d,.0008f);
    }
    pen(.176f,.305f,.176f,.26f);
    pen(.142f,.203f,.124f,.171f); pen(.124f,.171f,.153f,.171f); pen(.146f,.201f,.146f,.154f);
    auto line=[&](float a,float b,float x,float y){pen(a,b,x,y,0xc41218,.0033f);};
    line(-.165f,.161f,-.047f,.159f); line(-.047f,.159f,-.047f,.084f);
    line(-.047f,.084f,.127f,.092f); line(.127f,.092f,.127f,.126f);
    for(int i=0;i<24;++i) {
        float a=tau*i/24,b=tau*(i+1)/24;
        line(.127f+.045f*std::cos(a),.18f+.052f*std::sin(a),.127f+.045f*std::cos(b),.18f+.052f*std::sin(b));
    }
}
void theatre(const Stage& t,float time) {
    angle=ease(t.turn)*tau*.5f;
    deck(t); houses(); fabric(t); rig(t); plan(); canal(t,time);
    angle=0;
}
