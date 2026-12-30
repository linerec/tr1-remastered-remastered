// One driving arbor behind the hollow ones. Each pair has the same sum
// of teeth, hence the same centre distance. Small pinion at the bottom.
constexpr float moduleSize=2.1f, centres=15*moduleSize;
int teeth(int stage) { return 24-2*stage; }
void wheel(Mesh& m,float y,int count,int lod) {
    const float r=.5f*moduleSize*float(count);
    if (lod) {
        m.with(antique).lathe({{r,y},{r,y+2},{0,y+2}},lod==1 ? 10:5);
        return;
    }
    const float root=r-1.75f;
    // A thin wheel with shoulders. Cut four flat facets for each tooth.
    const auto edge=[&](int k) {
        constexpr float phase[]={-.285f,-.155f,.155f,.285f};
        return radial(tau*(float(k/4)+phase[k%4])/float(count),k%4==1 || k%4==2 ? r+1.52f:root,y);
    };
    const V3 up{0,2.35f,0};
    const uint32_t b=m.with(antique).vertex({0,y,0},{0,-1,0}),t=m.vertex({0,y+2.35f,0},{0,1,0});
    for (int j=0;j<4*count;++j) {
        const V3 a=edge(j),c=edge(j+1);
        m.with(j%4==3 ? shadow:brass).quad(a,c,c+up,a+up);
        m.with(antique);
        m.tri(b,m.vertex(c,{0,-1,0}),m.vertex(a,{0,-1,0}));
        m.tri(t,m.vertex(a+up,{0,1,0}),m.vertex(c+up,{0,1,0}));
    }
}
void clock_paint(paint::Canvas& c,bool) {
    c.ring(512,512,499,0xff3a1f0f,4);
    c.ring(512,512,409,0xff3a1f0f,3);
    c.ring(512,512,417,0xc32d1809,2);
    for (int i=0;i<360;++i) {
        c.turn(float(i),512,512);
        c.line(512,14,512,i%5 ? 29.f:42.f,0xee301701,i%5 ? 2.4f:4);
        if (i%30==0) {
            c.text(std::to_wstring(i),L"Georgia",32,0xff2d1809,452,42,120,paint::Canvas::CENTRE,true);
            c.shape({512,82,517,92,512,100,507,92},0xff371803);
        }
    }
}
void orrery_make(int part,int lod,Mesh& m) {
    const int n=detail(lod,56,26,12);
    if (!part) {
        if (lod<2) for (int k=0;k<4;++k) {
            m.put(ry(.25f*pi+.5f*pi*float(k))*move({0,0,76})).with(antique)
                .lathe({{0,3},{11,3},{12,6},{8,11},{8,14}},lod ? 5:13);
        }
        m.put({}).with({0x8a3921,.32f,0,WOOD});
        if (lod==2) m.lathe({{104,3},{104,33},{0,33}},n);
        else {
            m.lathe({{0,12},{100,12},{105,16},{105,20},{100,24},{101,29},{105,32},{104,36},{0,36}},n);
            m.with(brass).lathe({{105.4f,18},{105.4f,20}},n);
            if (!lod) {
                m.with(ebony).lathe({{101.4f,25},{101.5f,27}},n);
                m.with(brass).lathe({{66,36.1f},{63,36.1f}},n);
            }
            m.lathe({{105,34},{105,37},{103,38},{81,38},{79,36}},n);
            m.with({0xeac171,.38f,.85f,PRINT});
            for (int i=0;i<n;++i) {
                const V3 a=radial(tau*float(i)/float(n),103,38.15f),b=radial(tau*float(i+1)/float(n),103,38.15f);
                uint32_t first=uint32_t(m.v.size());
                for (V3 p : {a,b,V3{b.x*.79f,b.y,b.z*.79f},V3{a.x*.79f,a.y,a.z*.79f}})
                    m.vertex(p,{0,1,0},.5f+p.x/208,.5f+p.z/208);
                m.face(first,first+1,first+2,first+3);
            }
            for (int i=0;i<4;++i) {
                m.put(ry(.25f*pi+float(i)*pi*.5f)*move({0,36,64})).with(antique)
                    .lathe({{9,0},{9,4},{5,7},{4,40},{7,43},{7,46},{0,46}},lod ? 6:12);
            }
            if (!lod) for (int k=0;k<4;++k) {
                const Mat column=ry(.25f*pi+float(k)*pi*.5f)*move({0,36,64});
                screw(m,column*move({0,46,0}),2.72f,float(k));
                m.put(column).with(brass).lathe({{6,8},{6,10},{4,12}},12);
                m.with(shadow).lathe({{5,37},{5,39}},12);
            }
            m.put({}).with(brass).lathe({{61,79},{67,79},{67,82},{61,82},{61,79}},n);
        }
        m.put({}).with(antique).lathe({{7,34},{5,80},{2.7f,155}},n/2);
        m.with({0xffba46,.28f,.62f,CAST});
        oval(m,{0,155,0},{19,19,19},n/2,n/3);
        if (!lod) m.with(brass).lathe({{19.2f,154},{19.2f,156}},36);
        return;
    }
    if (part==1) {
        m.with(brass).lathe({{2.8f,36},{2.8f,85},{0,85}},n/2);
        if (lod<2) for (int k=0;k<8;++k) {
            const int small=30-teeth(k);
            m.put(ry(pi/float(small)));
            wheel(m,40+4.5f*float(k),small,lod);
        }
        return;
    }
    const int k=part-2;
    // Leave radial clearance even at conjunction, including the ring.
    constexpr float orbit[]={140,125,104,79,63,52,42,34,25.5f};
    const float y=87+6*float(k),d=orbit[k];
    constexpr float radii[]={6.5f,6,8.7f,9.25f,4.25f,5,4,2.9f,6.25f};
    constexpr uint32_t colours[]={0x3a87bb,0x79c9ba,0xe3b063,0xf39c59,0xbb4025,0x398aba,0xf6d591,0xa69b86,0x0b0914};
    const float r=radii[k],top=120+6*float(k)+7*std::sin(3.7f*float(k));
    if (k<8 && lod<2) {
        wheel(m,40+4.5f*float(k),teeth(k),lod);
        m.with(brass).lathe({{9-.65f*float(k),y-3},{9-.65f*float(k),y+3},{0,y+3}},lod ? 7:14);
    }
    m.put(ry(float(k)*2.38f));
    m.with(k==8 ? shadow:brass);
    const float start=k==8 ? 16.f:0.f;
    m.tube({{0,y,start},{0,y,d},{0,top,d}},1.6f,detail(lod,9,5,3));
    if (!lod) {
        m.with(antique).tube({{0,y+1,start},{0,y+1,d*.78f+start*.22f},{0,y+8,d}},.77f,6);
        m.put(m.at*move({0,y,d})).with(brass).lathe({{0,-3},{3.3f,-3},{3.3f,4},{2,6}},10);
    } else m.put(m.at*move({0,y,d}));
    m.put(m.at*move({0,top-y,0})*rz(.19f*float(k-1)));
    m.with({colours[k],k==8 ? .09f:.26f,.16f});
    oval(m,{},{r,r,r},detail(lod,16,10,5),detail(lod,10,6,3));
    if (k==2) m.with(brass).lathe({{8,-.4f},{13.7f,0},{8,.4f}},n/2);
    if (!lod && k==5) {
        const Mat globe=m.at;
        for (int j=0;j<7;++j) {
            m.put(globe*ry(float(j)*1.84f)*rx(.76f*std::sin(float(j)*2))).with({0x80a978,.6f});
            oval(m,{0,0,4.71f},{1.69f,2,.51f},6,3);
        }
        m.put(globe);
    }
    if (!lod && k==3) for (float t : {-5.f,1.f,4.f}) {
        m.with({0xf4c88a,.42f}).lathe({{std::sqrt(sq(r)-sq(t))+ .2f,t},{std::sqrt(sq(r)-sq(t+2))+.2f,t+2}},24);
    }
}
void orrery_pose(const Look& l,Pose* p) {
    const float drive=l.time*.83f;
    p[1].at=move({0,0,-centres})*ry(drive);
    for (int k=0;k<8;++k) p[k+2].at=ry(-drive*float(30-teeth(k))/float(teeth(k)));
    p[10].at=ry(bearing(l.her)-8*2.38f);
    static int tick=-1;
    const int next=int(l.time*1.58f);
    if (tick!=next && tick+1==next && l.away<870) l.ear("brass_step",.15f,.94f+.12f*grain(float(next)));
    tick=next;
}
