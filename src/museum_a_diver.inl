const Paint copper{0xe8884c,.29f,.62f,CAST}, salt{0x39766b,.7f,.29f,CAST}, rubber{0x241d19,.77f},
    wet{0x133438,.13f,.26f}, sea{0x9ad6df,.1f,0,WATER};
constexpr float portY=148;
void bonnet(Mesh& m,int lod) {
    const int w=detail(lod,56,32,16),h=detail(lod,25,13,8);
    const auto dome=[&](int i,int j) {
        const float a=tau*float(i)/float(w),b=-1.02f+2.5907963f*float(j)/float(h);
        return radial(a,71*std::cos(b),74*std::sin(b));
    };
    const uint32_t first=uint32_t(m.v.size());
    for (int j=0;j<=h;++j) for (int i=0;i<=w;++i) {
        const V3 d=dome(i,j);
        const float spots=grain(float((i%w)+j*w)), run=std::sin(d.x*.22f+d.z*.41f+.04f*d.y);
        const float green=sat(.69f*spots+.34f*run+.7f*sat(-d.y/50)-.79f);
        Paint p=copper;
        p.rgb=stain(stain(0xc75b2d,0xffb274,.45f+.37f*spots),salt.rgb,green*1.55f);
        p.metal-=green*.56f;
        p.open=.63f+.36f*sat((d.y+62)/24);
        m.with(p).vertex(d+V3{0,portY,0},unit(d)+V3{.018f*run,.014f*spots,0});
    }
    for (int j=0;j<h;++j) for (int i=0;i<w;++i) {
        const V3 d=(dome(i,j)+dome(i+1,j+1))*.5f;
        if ((d.z>0 && sq(d.x)+sq(d.y)<sq(36)) || sq(d.z)+sq(d.y)<sq(25)) continue;
        const uint32_t a=first+j*(w+1)+i;
        m.face(a,a+1,a+w+2,a+w+1);
    }
}
void corselet(Mesh& m,int lod) {
    const int n=detail(lod,48,22,12);
    // The bib rises over the shoulders. The twelve studs follow that saddle.
    const auto rim=[](float a,float f) {
        const float high=sq(std::sin(a));
        return V3{(114-54*f)*std::sin(a),9+34*high+(74-34*high)*f,(94-34*f)*std::cos(a)};
    };
    const int h=lod ? 2:6;
    const uint32_t base=uint32_t(m.v.size());
    for (int j=0;j<=h;++j) for (int i=0;i<=n;++i) {
        const float a=tau*float(i)/float(n),t=float(j)/float(h),f=std::sin(t*pi*.5f);
        V3 p=rim(a,f);
        p.y=rim(a,1-std::cos(t*pi*.5f)).y;
        Paint c=copper;
        c.open=.59f+.41f*std::sin(pi*t);
        c.rgb=stain(copper.rgb,salt.rgb,sat(grain(float(i+j*12))-.67f)*2);
        m.with(c).vertex(p,radial(a,t,1-t));
    }
    for (int j=0;j<h;++j) for (int i=0;i<n;++i) {
        const uint32_t a=base+j*(n+1)+i; m.face(a,a+1,a+n+2,a+n+1);
    }
    std::vector<V3> bead;
    for (int i=0;i<=n;++i) bead.push_back(rim(tau*float(i)/float(n),0));
    m.with(antique).tube(bead,6,detail(lod,8,5,3));
    m.with(antique).lathe({{60,74},{64,77},{65,84},{60,91},{51,98},{48,102}},n);
    if (lod==2) return;
    m.with(rubber).lathe({{65.5f,81},{65.5f,84}},n);
    for (int k=0;k<12;++k) {
        const float a=tau*float(k)/12;
        m.put(move(rim(a,0))*ry(a)*rz(.3f*std::sin(2*a)));
        m.with(brass).lathe({{5,4},{5,10},{0,10}},6,true);
        if (!lod) {
            m.with(shadow).lathe({{6,3},{6,6},{3,6}},10);
            m.with(antique).lathe({{2.9f,10},{2.7f,12},{0,12}},8);
        }
    }
    m.put({});
}
// Looking through a port. The lit undersurface is compressed at the top
// of the field, above the dim green of the opposite wall.
void depth(Mesh& m,float r,int n,int lod) {
    if (lod) {
        m.with(wet).lathe({{r+2,-19},{r,0},{0,-9}},n);
        return;
    }
    const int rings=3;
    const uint32_t start=uint32_t(m.v.size());
    for (int j=0;j<=rings;++j) for (int i=0;i<=n;++i) {
        const float f=float(j)/rings,a=tau*float(i)/float(n);
        const V3 p=radial(a,r*f,-10+10*f*f);
        const float light=sat(.52f-.48f*p.z/r);
        Paint c=wet;
        c.rgb=stain(0x010909,0x54a191,sq(light)*(.94f-.66f*sq(f)));
        c.open=.28f+.62f*(1-f*f);
        m.with(c).vertex(p,unit({-.026f*p.x,1,-.026f*p.z}));
        if (i && j) {
            const uint32_t b=start+j*(n+1)+i;
            m.face(b-n-2,b-n-1,b,b-1);
        }
    }
    // The meniscus, with the silver return at the gasket.
    for (int j=0;j<14;++j) {
        const float a=float(j)/14,b=float(j+1)/14;
        const auto edge=[&](float t,float depth) {
            const float x=(t-.5f)*1.18f;
            return V3{x*r,1.8f,-r*(.75f+.05f*sq(2*t-1)+depth)};
        };
        m.with({0x91d8c2,.14f,.18f,PLAIN,.84f}).quad(edge(a,0),edge(b,0),edge(b,.027f),edge(a,.027f));
        const auto arc=[&](float t) { return radial((t-.5f)*1.26f+pi,r,2); };
        m.with({0x528b82,.21f,.05f}).quad(edge(a,.027f),edge(b,.027f),arc(b),arc(a));
    }
    m.with(shadow).lathe({{r+1,-1},{r+1,6},{r-1,6},{r-1,0}},n);
}
void helmet_make(int part,int lod,Mesh& m) {
    const int n=detail(lod,36,17,9);
    if (part>=4) {
        if (lod<2) {
            m.with({0xb3f3ff,.11f,.48f});
            oval(m,{},{1,1.18f,1},lod ? 5:8,lod ? 3:5);
        }
        return;
    }
    if (part==3) {
        // Thin film of condensation thinning towards the edge.
        if (lod) return;
        for (int j=0;j<5;++j) for (int i=0;i<=24;++i) {
            const float t=.25f*float(j),a=tau*float(i)/24,r=t*(1+.09f*std::sin(5*a)+.05f*std::sin(9*a+.6f));
            m.with({stain(0x83d8e3,0xffffff,t*t),.8f,0,GLASS}).vertex({20*r*std::cos(a),12*r*std::sin(a),0},{0,0,1});
            const uint32_t b=uint32_t(m.v.size()-1);
            if (i && j) m.face(b-26,b-25,b,b-1);
        }
        return;
    }
    if (!part) { bonnet(m,lod); corselet(m,lod); }
    for (int j=-1;j<=1;++j) {
        const float r=j ? 21.f:31.f;
        const Mat at=ry(float(j)*pi*.5f)*move({0,portY,71})*rx(pi*.5f);
        m.put(at);
        if (part==1) {
            m.with(plainGlass).lathe({{r,8},{0,8}},n);
            continue;
        }
        if (part==2) {
            m.with(sea).lathe({{r,5},{0,5}},n);
            continue;
        }
        const int q=j ? n*2/3:n;
        if (lod==2) m.with(brass).lathe({{r+8,-12},{r+8,10},{r,10}},q);
        else {
            m.with(antique).lathe({{r+9,-17},{r+9,-5},{r+6,-2},{r+6,3},{r,4},{r,-16}},q);
            m.with(brass).lathe({{r+6,3},{r+7,6},{r+6,11},{r+4,13},{r,12},{r,3}},q);
            m.with(rubber).lathe({{r+7,2},{r+7,4}},q);
        }
        depth(m,r,lod ? q:q*3/4,lod);
        if (lod==2) continue;
        if (j) {
            for (int k=0;k<2;++k)
                m.put(at*ry(.5f*pi*float(k))).with(brass).tube({{-r-4,12,0},{0,17,0},{r+4,12,0}},1.65f,lod ? 4:8);
        } else {
            for (float a : {-1.f,1.f}) {
                m.with(brass).tube({{a*17,12,-28},{a*17,17,0},{a*17,12,28}},1.55f,lod ? 4:8);
                m.tube({{-31,12,a*12},{0,19,a*12},{31,12,a*12}},1.55f,lod ? 4:8);
            }
            m.put(at*move({-38,4,-12})*rx(pi*.5f)).with(antique).lathe({{0,0},{5,0},{5,24},{0,24}},10);
            m.put(at*move({39,0,0})).with(brass).lathe({{5,-6},{5,15},{7,16},{7,20},{0,20}},10);
            if (!lod) {
                m.with(shadow).lathe({{7.2f,17},{7.2f,18}},12);
                screw(m,at*move({39,20,0}),4.1f,.82f);
                m.put(at).with(brass).lathe({{35.5f,12.5f},{34.7f,13.5f},{34,13}},40);
            }
        }
        if (!lod) for (int k=0;k<8;++k) {
            const float a=tau*(float(k)+.5f)/8;
            screw(m,at*move(radial(a,r+3.4f,12.8f)),1.6f,3*a);
        }
    }
    if (part==2) {
        m.put(move({0,portY+66,0})).with(sea).lathe({{31,0},{0,0}},n);
        return;
    }
    if (part || lod==2) return;
    for (float a : {-1.f,1.f}) {
        const Mat at=move({a*33,169,-50})*ry(pi-a*.56f)*rx(pi*.38f);
        m.put(at).with(antique).lathe({{16,-7},{16,7},{10,10},{10,28},{7,28},{7,12},{0,12}},lod ? 9:20);
        if (!lod) for (float y : {16.f,20.f,24.f}) m.with(brass).lathe({{11,y},{11,y+2}},16);
        m.put(ry(.63f*a)*move({0,110,51})*rx(pi*.5f)).with(antique).lathe({{9,-6},{9,8},{7,11},{0,11}},lod ? 8:18);
    }
    if (!lod) {
        // Number tablet riveted under the neck ring.
        const Mat tag=move({0,42,67})*rx(-.7f);
        m.put(tag).with(brass).plate(-20,-8,20,8,-4,1.5f,3,.6f,2);
        m.with(shadow).plate(-15,-5,15,5,1.5f,1.7f,1,0,1);
        for (float x : {-17.f,17.f}) screw(m,tag*move({x,0,1.6f})*rx(pi*.5f),1.6f,x);
        m.put(tag).with(brass);
        for (int i=0;i<7;++i) {
            const float x=float(i-3)*3.2f;
            m.sheet(x,-2,x+.9f,1+2*grain(x),1.9f);
        }
    }
    m.put({}).with(antique).tube({{-20,216,0},{-20,227,0},{-14,232,0},{14,232,0},{20,227,0},{20,216,0}},3.65f,lod ? 5:10);
}
void helmet_pose(const Look& l,Pose* p) {
    static Absence memory;
    static float fog,burst;
    if (memory.begin(l)) { fog=0; burst=l.time+3.2f; }
    if (memory.passed(l,9+4*grain(float(memory.turns)))) fog=1;
    if (l.seen) fog=std::max(0.f,fog-l.dt*(.021f+.7f*ease((830-l.away)/520)));
    p[3].shown=fog>.02f;
    p[3].at=move({-3,portY-3,78})*scale(ease(fog));
    if (l.time>burst+2.5f) burst=l.time+7+14*grain(burst);
    const float age=l.time-burst;
    if (age>=0 && age<l.dt && l.away<1400) l.ear("port_air",.27f,.88f+.23f*grain(burst));
    for (int k=0;k<4;++k) {
        const float seed=grain(burst+float(k)),t=age-float(k)*(.18f+.06f*seed);
        const float r=(1.1f+1.2f*seed)*ease(t*8)*ease((1.45f-t)*6);
        p[4+k].shown=r>0;
        p[4+k].at=move({-11+9*seed+2*std::sin(9*t+seed),portY-27+38*t,73})*scale(r);
    }
}
