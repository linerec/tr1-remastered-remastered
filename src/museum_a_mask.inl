// The back of a bent carving. The eyes go through both faces of the wood.
// The thin end grain in the cuts and around the rim catches the light.
V3 hollow(float u,float v,float outside) {
    const float a=u*1.39f, w=56*std::sqrt(1-.95f*sq(v))*(1+.22f*v);
    const float x=w*std::sin(a), y=143+95*v;
    const float nose=std::exp(-sq(x/11)-sq((v+.025f)/.27f));
    const float brow=std::exp(-sq((v-.29f+.09f*std::abs(u))/.066f));
    const float cheek=std::exp(-sq((std::abs(x)-26)/15)-sq((v+.06f)/.18f));
    const float lips=std::exp(-sq(x/19)-sq((v+.43f)/.07f));
    const float z=22-(47-13*v*v)*std::cos(a)-nose*20-brow*6-cheek*6-lips*7;
    return {x+outside*7*std::sin(a),y,z-outside*(8*std::cos(a)+nose*8)};
}
void shell(Mesh& m,int lod) {
    const int w=detail(lod,36,20,8), h=detail(lod,32,18,6);
    const auto hole=[&](int i,int j) {
        if (i<0 || j<0 || i>=w || j>=h) return true;
        const float u=std::abs((2*float(i)+1)/float(w)-1),v=(2*float(j)+1)/float(h)-1;
        return lod<2 && sq((u-.315f)/.17f)+sq((v-.13f-.12f*(u-.31f))/.066f)<1;
    };
    const auto at=[&](int i,int j,float side) {
        return hollow(2*float(i)/float(w)-1,2*float(j)/float(h)-1,side);
    };
    for (float side : {0.f,1.f}) {
        const uint32_t first=uint32_t(m.v.size());
        for (int j=0;j<=h;++j) for (int i=0;i<=w;++i) {
            const float u=2*float(i)/float(w)-1,v=2*float(j)/float(h)-1;
            V3 p=at(i,j,side);
            // Ease the sawn corners into eyelids without closing the holes.
            const float du=(std::abs(u)-.31f)/.19f, dv=(v-.13f)/.087f;
            if (!lod && sq(du)+sq(dv)<2.9f) p.y-=2.2f*dv*sq(du)+1.4f*du;
            V3 n=unit(cross(at(std::min(i+1,w),j,side)-at(std::max(i-1,0),j,side),
                at(i,std::min(j+1,h),side)-at(i,std::max(j-1,0),side)));
            const float chip=grain(float(i+93*j));
            const float edge=std::max(std::abs(u),std::abs(v));
            const float stripe=std::cos(54*u+8*std::sin(v*7))*.5f+.5f;
            p=p+n*(.65f*chip+.68f*stripe);
            const uint32_t dark=stain(0x67321b,0xe49b4e,.2f+.32f*stripe+.27f*chip);
            const uint32_t tint=(edge>.86f || (side && v<.18f)) ? 0xaf301b : 0x29685f;
            const float colour=edge>.78f || side ? .55f+.44f*chip : 0;
            m.with({stain(dark,tint,colour),.62f,0,WOOD,.49f+.5f*edge}).vertex(p,n*(1-2*side));
        }
        for (int j=0;j<h;++j) for (int i=0;i<w;++i) if (!hole(i,j)) {
            const uint32_t a=first+j*(w+1)+i,b=a+w+1;
            if (side) m.face(a,b,b+1,a+1);
            else m.face(a,a+1,b+1,b);
        }
    }
    const int count=(w+1)*(h+1);
    const auto point=[&](int k) {
        const auto& v=m.v[k];
        return V3{v.p[0],v.p[1],v.p[2]};
    };
    const auto cut=[&](int a,int b) {
        m.with({0xd48b48,.54f,0,WOOD}).quad(point(a),point(a+count),point(b+count),point(b));
    };
    for (int j=0;j<h;++j) for (int i=0;i<w;++i) if (!hole(i,j)) {
        const int a=j*(w+1)+i,b=a+w+1;
        if (hole(i-1,j)) cut(b,a);
        if (hole(i+1,j)) cut(a+1,b+1);
        if (hole(i,j-1)) cut(a,a+1);
        if (hole(i,j+1)) cut(b+1,b);
    }
}
void line(Mesh& m,const std::vector<V3>& path,float radius,int lod) {
    const Paint hemp{0xffce8b,.92f,0,CLOTH};
    if (lod) { m.with(hemp).tube(path,radius,lod==1 ? 5:3); return; }
    // Lay three strands around a fair lead, keeping the pitch in arc length.
    for (int k=0;k<3;++k) {
        std::vector<V3> strand;
        float run=0;
        for (size_t i=0;i+1<path.size();++i) {
            const V3 d=path[i+1]-path[i], u=unit(cross(d,{0,1,0})),v=cross(unit(d),u);
            const float l=length(d);
            const int steps=int(l/9.5f)+1;
            for (int j=0;j<steps+(i+2==path.size());++j) {
                const float t=float(j)/float(steps),a=(run+t*l)*.26f+float(k)*tau/3;
                strand.push_back(lerp(path[i],path[i+1],t)+(u*std::sin(a)+v*std::cos(a))*(radius*.49f));
            }
            run+=l;
        }
        Paint p=hemp;
        if (k==1) p.rgb=0xb4783b;
        if (k==2) p.rgb=0xe8a95b;
        m.with(p).tube(strand,radius*.59f,4);
    }
}
void mask_make(int part,int lod,Mesh& m) {
    if (!part) {
        m.with(ebony).lathe({{0,3},{77,3},{79,6},{79,11},{74,16},{0,16}},detail(lod,48,23,8));
        if (lod<2) m.with(antique).lathe({{79.2f,7},{79.2f,9}},32);
        return;
    }
    if (part==1) {
        shell(m,lod);
        if (!lod) for (float a : {-1.f,1.f}) {
            // Paired drill holes with old stitches across a split in the rim.
            std::vector<V3> split;
            for (int j=0;j<13;++j) {
                const float v=.37f+.046f*float(j);
                split.push_back(hollow(a*(.695f+.019f*std::sin(float(j)*1.9f)),v,0)+V3{0,0,.7f});
            }
            m.with({0x301c14,.96f,0,WOOD,.36f}).tube(split,.88f,4);
            for (int j=0;j<3;++j) {
                const float v=.64f+.081f*float(j);
                const V3 left=hollow(a*.565f,v,0),right=hollow(a*.805f,v+.02f,0);
                m.with(antique).tube({left+V3{0,0,-2},left+V3{0,0,2.1f},(left+right)*.5f+V3{0,0,2.7f},
                    right+V3{0,0,2},right+V3{0,0,-2}},1.1f,6);
            }
            // A worn saw-tooth border just inside the lip.
            for (int j=0;j<22;++j) {
                std::vector<V3> teethLine;
                for (int k=0;k<3;++k) {
                    const float v=-.86f+.078f*float(j)+.039f*float(k);
                    teethLine.push_back(hollow(a*(k==1 ? .82f:.955f),v,0)+V3{-a*1.1f,0,1});
                }
                m.with({j%3 ? 0xe9bb75U:0x361d17U,.8f,0,WOOD}).tube(teethLine,.82f,3);
            }
        }
        m.with({0x60311c,.59f,0,WOOD});
        if (lod<2) m.round({-12,16,17},{12,255,42},2,1);
        else m.box({-12,16,17},{12,255,42});
        m.put(move({0,16,29})).with(antique).lathe({{22,0},{22,6},{18,10},{18,16}},lod ? 8:24);
        m.put({});
        return;
    }
    const int k=part-2;
    // Once the first hank is full the next turns work down from the top
    // hitch and then away from the bottom. Leave both eye slits clear.
    if (k>=6) {
        const float y=k<9 ? 195-9*float(k-5) : 98-8*float(k-8);
        const float v=(y-143)/95;
        const float r=12+56*std::sqrt(1-.95f*v*v)*(1+.22f*v);
        const float b=hollow(0,v,1).z-3;
        m.with({k%2 ? 0xc28954U:0xd19d64U,.92f,0,CLOTH});
        if (lod==2) m.tube({{0,y,46},{r,y,13},{0,y,b},{-r,y,13},{0,y,46}},4,3);
        else m.tube({{0,y,46},{15,y,45},{r,y,17},{r-4,y,-4},{r*.59f,y,-26},{0,y,b},
            {-r*.59f,y,-26},{4-r,y,-4},{-r,y,17},{-15,y,45},{0,y,46}},4,lod ? 4:6);
        return;
    }
    const float y=k==0 ? 195 : 98+float(k-1)*9;
    const float r=k==0 ? 58 : 49+float(k-1)*3;
    const float back=k==0 ? -33.f : -41.f;
    const float s=k==0 ? 5.f:-3.f;
    const std::vector<V3> path={{0,y,46},{15,y+s*.25f,45},{r,y+s,20},{r+5,y+s,14},{r-1,y+s,1},
        {r*.57f,y+s,-27},{0,y,back},{-r*.57f,y-s,-27},{-r+1,y-s,1},{-r-5,y-s,14},{-r,y-s,20},{-15,y-s*.25f,45},{0,y,46}};
    if (lod==2) {
        line(m,{path[0],path[3],path[5],path[6],path[7],path[9],path[12]},4,lod);
    } else line(m,path,4,lod);
    if (!k && lod<2) {
        line(m,{{12,y,42},{18,y+7,47},{12,y+12,53},{3,y+8,52},{7,y-6,50},{18,y-5,45},{24,y+2,40},
            {22,y+8,45},{15,y+2,55},{14,y-12,53},{18,y-32,49},{16,y-48,47}},3.7f,lod);
    }
}
void mask_pose(const Look& l,Pose* p) {
    static Absence memory;
    static float yaw;
    if (memory.begin(l)) yaw=0;
    if (memory.looked && memory.passed(l,.24f)) {
        const float sign=yaw>.42f ? -1.f : yaw<-.42f || grain(l.time)<.64f ? 1.f:-1.f;
        yaw+=sign*(.069f+.071f*grain(l.time+4));
    }
    for (int j=1;j<16;++j) {
        p[j].at=ry(yaw);
        p[j].shown=j<=3+std::clamp(l.visits-1,0,12);
    }
}
