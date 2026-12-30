Mat dial() { return move({4,62,5})*rx(-.36f)*rz(-.23f); }
void amber_make(int part,int l,Mesh& m) {
    const int n=detail(l,40,22,11);
    const Paint leather{0x643723,.57f,0,kit::CLOTH}, dark{0x271812,.35f,.36f};
    if (part>0 && part<4) {
        const float len=part==1?4.3f:part==2?6.1f:6.7f, w=part==1?.57f:part==2?.37f:.19f;
        const Paint c=part==3?Paint{0xd12c17,.32f,.14f}:dark;
        const float z=2.12f+.18f*part;
        m.with(c).quad({-w,-1,z},{w,-1,z},{w*.52f,len*.77f,z},{-w*.52f,len*.77f,z});
        m.quad({-w*.52f,len*.77f,z},{w*.52f,len*.77f,z},{.06f,len,z},{-.06f,len,z});
        if (part==3 && !l) {
            bead(m,c,{0,-1.2f,z},{.38f,.55f,.13f});
            bead(m,gold,{0,0,z},{.46f,.46f,.35f});
        }
        return;
    }
    const auto lump=[](float u,float v){
        float a=tau*u,h=(v-.5f)*pi;
        float r=cos(h)*(1+.09f*sin(3*a+v*6)+.041f*sin(7*a-11*v)+.019f*cos(11*a+24*v));
        return V3{32*r*sin(a)+4*sin(h),59+38*sin(h)+2*r*cos(a*4),21*r*cos(a)};
    };
    if (part==4) {
        patch(m,n,detail(l,21,11,6),lump,[](float u,float v,V3){
            const float f=.6f+.31f*sin(u*tau*3+v*5)+.1f*sin(9*u*tau-12*v);
            return Paint{mix(0xffe6ab,0xff8b27,f),.14f,0,kit::GLASS};
        });
        return;
    }
    patch(m,n/2,detail(l,17,8,4),[&](float u,float v){
        V3 p=lump(.25f+.5f*u,.03f+.94f*v);
        return V3{p.x*.9f,p.y,p.z*.83f};
    },[](float u,float v,V3){
        const float g=.5f+.36f*sin(6*u+2*v)+.12f*sin(43*v+sin(u*13)*3);
        return Paint{mix(0x972c04,0xffb822,g),.39f,0,kit::LAMP};
    },false);
    m.with(bronze).lathe({{0,3},{35,3},{35,6},{30,9},{18,10},{12,16},{17,22},{0,25}},n);
    if (l<2) {
        for (float y:{5.f,8.f}) ring(m,gold,y,y==5?35.f:31.f,.68f,n);
        ring(m,soot,11,17,1.4f,n,4);
        if (!l) {
            ring(m,gold,16,12,.8f,n);
            for (int i=0;i<32;++i) {
                m.put(ry(tau*i/32));
                m.with(shade(gold,.85f)).tube({{0,9.7f,18},{1.3f,10,23},{1.9f,9.4f,29}},.52f,5);
            }
        }
    }
    for (int k=0;k<3;++k) {
        m.put(ry(pi+tau*k/3));
        strip(m,gold,{{6,13,6},{4,17,17},{2,26,24},{1,37,28},{0,44,26},{0,48,21}},2.05f,detail(l,9,6,4));
        if (l<2) {
            bead(m,bronze,{0,45,24},{3,5,3},l?6:12,l?3:6);
            if (!l) {
                strip(m,bronze,{{8,12,9},{6,15,18},{4,23,26},{3,36,28},{0,45,26}},.98f,7);
                strip(m,gold,{{0,43,27},{0,48,25},{0,51,20},{0,50,16}},1.37f,7);
                bead(m,{0x34716e,.16f,.48f},{0,44,26.6f},{1.48f,2.23f,1.12f},10,6);
            }
        }
    }
    if (l==2) return;
    m.put(dial()*rx(pi*.5f)).with(gold).lathe({{0,-2},{8.1f,-2},{9,-1},{9,1.3f},{8.5f,2.2f},{7.6f,2.2f},{7.5f,1.9f},{0,1.9f}},n);
    m.with({0xfff9d8,.48f,0,kit::LAMP}).lathe({{7.6f,2},{0,2}},n);
    for (int k=0;k<60;++k) {
        if (l && k%5) continue;
        float w=k%5?.075f:.20f;
        m.put(dial()*rz(tau*k/60)).with(dark).sheet(-w,k%5?6.81f:5.72f,w,7.25f,2.05f);
    }
    if (!l) {
        m.put(dial()*rx(pi*.5f));
        ring(m,bronze,2.13f,7.73f,.21f,n);
        for (int j=0;j<4;++j) {
            m.put(dial()*rz(pi*.5f*j));
            m.with(dark).quad({0,4.22f,2.08f},{-.54f,5.41f,2.08f},{0,5.74f,2.08f},{.54f,5.41f,2.08f});
        }
    }
    m.put(dial());
    for (float s:{-1.f,1.f}) {
        float len=s<0?19.f:16.f;
        block(m,leather,{-4,s*8-std::max(0.f,-s*len),-1},{4,s*8+std::max(0.f,s*len),.45f},l?0:.48f);
        for (float x:{-4.25f,4.25f}) {
            strip(m,gold,{{x,s*7,0},{x,s*10,0},{0,s*10,0}},.63f,6);
            if (!l) for (int j=0;j<8;++j) strip(m,silk,{{x*.8f,s*(10.5f+1.7f*j),.48f},{x*.8f,s*(11.4f+1.7f*j),.48f}},.09f,4);
        }
    }
    m.put(dial()*move({8.7f,0,0})*rz(-pi*.5f)).with(gold).lathe({{.6f,0},{1.2f,.6f},{1.2f,1.4f},{0,1.5f}},12);
    // A folded frond, with opposite pinnae.
    m.put({});
    const Paint leaf{0x4f4919,.63f};
    vector<V3> stem;
    for (int j=0;j<=16;++j) {
        const float f=j/16.f, span=6*sin(f*2.8f+.32f);
        const V3 a{-8-12*sin(2.3f*f),34+44*f,8+2*sin(f*4)};
        stem.push_back(a);
        for (float s:{-1.f,1.f}) {
            V3 b=a+V3{s*span-1,4,1}, mid=lerp(a,b,.52f);
            m.with(leaf).quad(a,mid+V3{0,-1,.3f},b,mid+V3{0,1,0});
        }
    }
    strip(m,leaf,stem,.32f,5);
    if (l) return;
    m.put(move({20,57,11})*rz(-.71f));
    bead(m,dark,{0,0,0},{.93f,1.91f,.9f});
    bead(m,dark,{0,1.92f,0},{.82f,.78f,.8f});
    for (float s:{-1.f,1.f}) {
        for (int i=0;i<3;i++) strip(m,dark,{{0,.5f,0},{1.46f*s,1.55f-1.27f*i,.4f},{2.31f*s,2.07f-2.12f*i,0}},.12f,4);
        m.put(move({20,57,11})*rz(-.71f)*rz(s*.63f));
        bead(m,{0xdeba68,.25f, .36f},{0,-1.7f,.81f},{.89f,2.77f,.15f});
        m.put(move({20,57,11})*rz(-.71f));
    }
    m.put({});
    // Flakes and the small, round air pockets along a flow boundary.
    for (int i=0;i<38;++i) {
        float t=grain(i+263), f=grain(i+384);
        V3 a=lump(.645f+.13f*t+.035f*f,.11f+.73f*t);
        a=lerp(a,{0,59,0},.13f);
        bead(m,i%2?gold:bronze,a,{.42f,.49f,.38f},6,3);
    }
    for (int i=0;i<66;++i) {
        V3 p=lump(grain(i+73),grain(i+211));
        p=lerp(p,{0,59,0},.09f+.17f*grain(i));
        const float r=.13f+.47f*sq(grain(i+31));
        bead(m,i%3?gold:dark,p,{r,r*1.3f,r},5,3);
    }
}
void amber_pose(const Look& l,Pose* p) {
    static Visit v;
    static float clock=0, hour=0, set=0;
    const bool fresh=v.start(l);
    // Interpolate a stationary minute clock, resync at each town update.
    const int old=int(clock);
    if (fresh || hour!=l.hour) set=l.time;
    clock=l.hour*3600+(l.time-set);
    hour=l.hour;
    const float seconds=std::floor(clock);
    const Mat a=dial();
    p[1].at=a*rz(-tau*clock/43200);
    p[2].at=a*rz(-tau*clock/3600);
    p[3].at=a*rz(-tau*std::fmod(seconds+ease((clock-seconds)*14)-1,60.f)/60);
    p[0].glow=.58f;
    if (!fresh && old!=int(clock) && l.away<620) l.ear("amber_tick",.22f*sat(1-l.away/700));
}
