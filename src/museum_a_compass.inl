// A card printed on cream stock under the pivot. The lower strip of the
// same sheet is the inside of the silver cover.
void compass_paint(paint::Canvas& c,bool) {
    constexpr uint32_t ink=0xff261f1a, blue=0xff153b50, red=0xff982b18;
    c.disc(512,400,400,400,0xffefd5a1);
    for (int i=0;i<820;++i) {
        const float k=float(i);
        c.disc(512+grain(k)*790-395,10+grain(k+3)*780,grain(k+4)*5,grain(k+7)*3,0x307d4b23);
    }
    for (float r : {392.f,375.f,336.f,329.f,272.f,269.f,160.f,150.f,72.f,67.f})
        c.ring(512,400,r,ink,r==336 ? 4.f:2.f);
    for (int i=0;i<360;++i) {
        c.line(512,25,512,i%5 ? 40.f:64.f,ink,i%5 ? 1.7f:3.6f);
        c.turn(float(i+1),512,400);
    }
    const wchar_t* letter[]={L"N",L"NE",L"E",L"SE",L"S",L"SW",L"W",L"NW"};
    for (int i=0;i<32;++i) {
        const uint32_t dark=i==0 ? red : i%4==0 ? blue:ink;
        const float tip=i%2 ? 216.f:i%4 ? 178.f:137.f,w=i%2 ? 11.f:i%4 ? 18.f:29.f;
        if (!(i%4)) c.text(letter[i/4],L"Georgia",i%8 ? 34.f:47.f,dark,460,73,104,paint::Canvas::CENTRE,true);
        c.shape({512,tip,512+w,360,512,400,512-w,360},dark);
        c.shape({511,tip+18,511,385,515-w,357},0xfff4e6bd);
        c.turn(11.25f*float(i+1),512,400);
    }
    for (int j=0;j<2;++j) {
        c.turn(-12,510,910);
        c.text(L"L C",L"Georgia",161,j ? 0xb8332620:0xeafff9e5,272,805+float(j)*5,465,paint::Canvas::CENTRE,false,true);
        c.turn(0,510,910);
    }
    for (int j=0;j<27;++j) {
        const float f=float(j),x=341+grain(f)*125,y=885+grain(f+33)*110,b=556+101*grain(f+7),v=823+grain(f+64)*115;
        c.line(x,y,b,v,0xe4362b23,3+grain(f)*4);
        c.line(x,y-3,b,v-4,0xe2fff8ef,2.7f);
    }
}
void compass_make(int part,int lod,Mesh& m) {
    const int n=detail(lod,64,30,12);
    constexpr float y=32;
    if (part==2) {
        m.with(plainGlass).lathe({{20,y+6},{0,y+6}},n);
        return;
    }
    if (part==1) {
        for (int j=0;j<2;++j) {
            m.put(ry(float(j)*pi)*move({0,y+3,0})).with(j ? silver:Paint{0xe12e1a,.26f,.28f});
            const V3 a{-2.4f,0,0},b{0,.73f,0},d{2.4f,0,0},e{0,0,18.7f};
            const auto blade=[&](V3 u,V3 v) {
                const V3 nrm=cross(e-u,v-u);
                const uint32_t first=m.vertex(u,nrm);
                m.vertex(e,nrm); m.vertex(v,nrm);
                m.tri(first,first+1,first+2);
            };
            blade(a,b); blade(b,d);
            m.with(j ? antique:brass);
            blade(d,a);
        }
        m.put(move({0,y+3,0})).with(brass).lathe({{2.6f,-1},{2.6f,1},{2,2},{0,2}},n/2);
        return;
    }
    const Paint wood{0x924620,.37f,0,WOOD},hide{0x163d37,.87f,0,CLOTH};
    const auto board=[&](V3 a,V3 b,float r) { if (lod) m.box(a,b); else m.round(a,b,r,1); };
    m.with(wood);
    board({-42,3,-42},{42,10,42},1.7f);
    for (float a : {-1.f,1.f}) {
        board({-42,9,a*39-3},{42,33,a*39+3},1);
        board({a*39-3,9,-36},{a*39+3,33,36},1);
    }
    if (lod<2) {
        m.put({}).with(hide).box({-36,10,-36},{36,12,36});
        for (float a : {-1.f,1.f}) {
            m.put(move({a*26,33,-40})*rz(pi*.5f)).with(brass).lathe({{0,-6},{2,-6},{2,6},{0,6}},12);
            m.put({}).with(antique).box({a*40-2.3f,5,33},{a*40+2.3f,31,42.3f});
            m.with(brass).box({a*36-6,5,41.8f},{a*36+6,31,42.6f});
            if (!lod) for (float h : {9.f,27.f}) screw(m,move({a*34,h,42.66f})*rx(pi*.5f),1.35f,a*h);
        }
        m.put({}).with(brass).plate(-7,10,7,28,42,43,4,.5f);
        m.with(ebony).plate(-1.7f,14,1.7f,23,43,43.3f,1.6f);
    }
    const Mat lid=move({0,33,-40})*rx(-.25f);
    m.put(lid).with(wood);
    board({-42,0,-6},{42,84,1},1.8f);
    m.with(hide).plate(-37,5,37,79,1,2,4,0,lod ? 1:4);
    const Mat cover=lid*move({0,42,2})*rx(pi*.5f);
    m.put(cover).with(silver).lathe({{26,0},{26,2},{24,3},{0,3}},n);
    if (lod<2) {
        m.with(antique).lathe({{22,3},{22,3.4f},{21,3.4f},{21,3}},n);
        m.with(brass).lathe({{18,3},{18,3.25f},{17.7f,3.25f}},n);
        m.put(lid).with({0xe2ddd2,.28f,.96f,PRINT}).sheet(-16,35,16,49,5.15f,.21f,.785f,.79f,1);
        if (!lod) for (int j=0;j<48;++j) {
            m.put(cover*ry(float(j)*tau/48)).with(silver);
            oval(m,{0,3,23.5f},{.94f,.48f,.94f},7,4);
        }
    }
    m.put({}).with(antique);
    if (lod==2) {
        m.lathe({{14,12},{24,26},{24,34},{0,31}},n);
        return;
    }
    m.lathe({{13,13},{19,17},{23,24},{23,35},{20,31},{0,30}},n);
    m.with(brass).lathe({{22,33},{24,35},{24,38},{23,40},{20,40},{20,33}},n);
    m.with(shadow).lathe({{24.15f,36},{24.15f,37}},n);
    m.with(brass).lathe({{28,30},{30,30},{30,34},{28,34},{28,30}},n);
    for (int j=0;j<4;++j) {
        const Mat hinge=ry(float(j)*pi*.5f)*move({0,y,0})*rx(pi*.5f);
        m.put(hinge).with(antique).lathe({{2,j%2 ? 29.f:22.f},{2,j%2 ? 37.f:29.f}},12);
        if (!lod) screw(m,ry(float(j)*pi*.5f)*move({0,34,29}),1.5f,float(j));
    }
    m.put({}).with({0xf1dead,.65f,0,PRINT});
    const auto card=[&](V3 p) { return m.vertex(p,{0,1,0},.5f+p.x/54,(400+19*p.z)/1024); };
    const uint32_t centre=card({0,y,0});
    for (int j=0;j<=n;++j) {
        const uint32_t k=card(radial(tau*float(j)/float(n),21,y));
        if (j) m.tri(centre,k-1,k);
    }
    m.with(brass).lathe({{1.4f,y},{1,y+3}},16);
}
void compass_pose(const Look& l,Pose* p) {
    static Absence memory;
    static float from,target,since,period;
    static int used;
    const float want=bearing(l.next);
    if (memory.begin(l)) { target=want; from=want+1.85f; since=l.time; period=1; used=l.uses; }
    const auto angle=[&]() {
        const float t=std::max(0.f,l.time-since)*period;
        const float pause=ease((t-.27f)*8)-ease((t-.59f)*8);
        const float run=t-.25f*(ease((t-.26f)/.48f));
        return target+wave(from-target)*(std::cos(run*6.2f)*std::exp(-run*2.35f)*(1-ease((t-2.25f)/.7f))+.08f*pause);
    };
    if ((std::abs(wave(want-target))>.001f || used!=l.uses) && l.away<750) l.ear("pivot",.24f);
    used=l.uses;
    if (std::abs(wave(want-target))>.001f) {
        from=angle();
        target=want;
        period=.86f+.28f*grain(l.time);
        since=l.time;
    }
    const float tap=l.used<1.7f ? std::sin(l.used*11)*std::exp(-3*l.used)*.38f : 0;
    p[1].at=ry(angle()+tap);
}
