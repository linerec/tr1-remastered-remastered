// The east wall, between the last painting and the library. Datum at the floor.
void cabinet(Mesh& m,Part part){
    const Paint oak{0x44211b,.44f},velvet{0x163b3e,.86f,0,WALLS},paper{0xe1d6ad,.7f};
    if(part==Glass){
        m.with({0x87bbc0,.12f,0,GLASS}).sheet(-194,500,194,782,189);
        for(float x:{-194.f,194.f})m.quad({x,500,43},{x,500,189},{x,782,189},{x,782,43});
        return;
    }
    if(part==Note){
        m.put(move({0,631,151})*rz(-.086f)).with(paper).plate(-83,-74,83,74,0,2,2);
        label(m,0,0,3,162,144,1544,798,496,442);
        m.with(red).lathe({{2,70},{4,73},{0,75}},10);
        return;
    }
    // A shallow, wall hung display. Marble skirt and brass lip on the shelf.
    m.with(oak).round({-610,330,0},{610,924,28},11,2);
    m.with(velvet).plate(-592,350,592,907,28,33,8);
    // Two brass wires round the baize and a fluted edge under the cornice.
    for(int n=0;n<3;++n){
        float x=(n-1)*398.f;
        m.with(bronze).tube({{x-182,365,35},{x-182,893,35},{x+182,893,35},{x+182,365,35}},2,6);
    }
    for(int i=0;i<47;++i){
        float x=-575.f+25*i;
        m.with(bronze).box({x-8,902,32},{x+8,914,50});
    }
    for(int j=0;j<3;++j){
        float b=j*7.f;
        m.with(j==1?bronze:brass).plate(-610+b,912+b,610-b,921+b,22,52+b,3,2);
        m.with(j==1?edge:oak).plate(-611+b,317+b,611-b,331+b,0,201-b,3,2);
    }
    m.with(oak).box({-605,343,25},{605,351,194});
    for(float x:{-595.f,-207.f,207.f,595.f}){
        m.with(oak).box({x-12,345,30},{x+12,915,48});
        m.with(brass).tube({{x,345,49},{x,910,49}},3,8);
    }
    for(float x:{-198.f,198.f}){
        for(float z:{45.f,188.f}){
            m.with(brass).box({x-5,493,z-5},{x+5,790,z+5});
            m.with(black).box({x-4,502,z-6},{x+4,781,z-5});
        }
        m.with(edge).tube({{x,500,194},{x,782,194}},2,8);
    }
    for(float y:{492.f,784.f}){
        m.with(oak).box({-203,y-8,35},{203,y+8,194});
        m.with(brass).box({-203,y-4,191},{203,y+4,197});
    }
    m.with(oak).box({-202,482,30},{202,494,193});
    m.with(velvet).box({-194,494,35},{194,500,187});
    for(float x:{-117.f,75.f}){
        m.put(move({x,500,111})).with(brass).lathe({{17,0},{17,5},{8,8},{4,13},{4,103},{7,111},{0,111}},16);
        m.with(leather).tube({{0,135,-22},{0,116,-17},{0,110,0},{0,116,17},{0,135,22}},4);
    }
    m.put({}).with(brass).plate(-25,470,25,522,194,203,12,3);
    m.put(move({0,502,203})*faceOn).with(black).lathe({{7,0},{7,2},{0,2}},18);
    m.put({}).with(black).plate(-4,482,4,501,203,205,2);
    for(float x:{-80.f,80.f}){
        m.put(move({x,495,194})).with(brass).plate(-22,-15,22,15,0,9,7,2);
        for(int j=0;j<(x<0?6:7);++j){
            float a=2*pi*j/(x<0?6:7);
            m.put(move({x+11*std::cos(a),495+10*std::sin(a),203})*faceOn).with(black).lathe({{2,0},{2,1},{0,1}},8);
        }
    }
    m.put(move({0,410,140})*rx(-.35f)).with(brass).plate(-170,-64,170,64,-7,1,6,2);
    label(m,0,0,2,330,120,7,654,998,361);
    m.put({}).with(black).plate(-569,541,-233,783,32,41,6);
    m.with(edge).plate(-561,549,-241,775,41,45,2);
    label(m,-401,661,46,311,219,1025,1,1022,720);
    m.with(brass).plate(231,422,574,810,33,41,6,2);
    label(m,402,616,42,331,376,1030,795,499,443);
    // The double-ended pulling boat. Waterline, clinker strakes, thwarts, oars and lifebuoy.
    m.put(move({-398,395,120}));
    const auto hull=[](float u,float v,float side){
        const float q=1-u*u;
        return V3{u*(132+20*v),v*59+u*u*25,side*(4+q*(13+33*v))};
    };
    for(float side:{-1.f,1.f}){
        std::vector<V3> rail;
        for(int j=0;j<=22;++j){
            float a=j/11.f-1,b=a-1.f/11;
            rail.push_back(hull(a,1,side));
            if(j)for(int k=0;k<8;++k){
                float v=k/8.f;
                m.with(k<2?red:k==6?paper:k==7?bronze:green).quad(hull(b,v,side),hull(a,v,side),
                    hull(a,v+.125f,side),hull(b,v+.125f,side));
            }
        }
        m.with(edge).tube(rail,2,5);
        m.with(bronze).tube({{side*130,-41,0},{side*104,0,0},{side*155,91,0}},4);
        m.with(brass).tube({{side*76,-43,0},{side*76,16,0}},6);
    }
    for(int j=-3;j<=3;++j){
        float x=j*31.f,z=hull(x/150,1,1).z;
        m.with(oak).box({x-7,52,-z},{x+7,55,z});
        m.with(flax).tube({{x-6,55,-z},{x+4,55,z}},1.5f);
    }
    for(float z:{-15.f,15.f})m.with(brass).tube({{-114,79,z},{112,75,z+6}},1.7f);
    m.with(red);ellipse(m,{0,39,51},17,17,4,22);
    for(int i=0;i<4;++i)m.put(move({-398,434,171})*rz(i*pi/2)).with(paper).box({-3,13,-4},{3,21,4});
    // A hooded cabinet lamp above each bay.
    for(float x:{-400.f,0.f,400.f}){
        m.put(move({x,869,122})).with(brass).tube({{0,0,-92},{0,0,0},{0,-16,0}},6);
        m.with(bronze).lathe({{47,-40},{47,-34},{14,-10},{0,-10}},24);
        m.with({0xffe1a1,.3f,0,LAMP}).lathe({{0,-46},{21,-43},{29,-39},{0,-39}},18);
        m.with(edge).lathe({{45,-42},{49,-40},{47,-36}},24);
    }
}
void pictures(trmod::paint::Canvas& c,bool ko){
    using trmod::paint::Canvas;
    constexpr uint32_t ink=0xff30241c,cream=0xffefe2be,brown=0xff815334;
    const auto font=ko?L"Malgun Gothic":L"Georgia";
    c.box(0,649,1014,375,cream);
    c.frame(13,661,988,349,brown,4);
    c.frame(21,669,972,333,brown,2);
    c.text(ko?L"\uad6c\uc870\uc904 \ubc1c\uc0ac\uae30":L"LINE THROWER",font,71,ink,0,692,1014,Canvas::CENTRE,true);
    if (rescue::board>=0) corrected(c,ko); // JOY rescue
    else c.text(ko?L"\ud0b9\uc2a4\ubbf8\uc5b4 \uad6c\uba85\uc815   1911\ub144   41\uba85 \uad6c\uc870":L"Kingsmere lifeboat, 1911. Saved forty-one.",font,43,ink,0,802,1014,Canvas::CENTRE);
    c.line(202,883,812,883,brown,3);
    c.text(ko?L"\uc791\ub3d9\ud569\ub2c8\ub2e4. \uc81c\ubc1c \uc190\ub300\uc9c0 \ub9c8\uc138\uc694.":L"In working order. Please do not.",font,46,0xff80281c,0,907,1014,Canvas::CENTRE,false,true);
    const wchar_t* names[]={L"R. Dace",L"A. Brook",L"H. Furse",L"M. Wren",L"I. Lind",L"D. Arle",L"F. Pitt",L"B. Mow",L"N. Dale",L"T. Tew",
        L"C. Bell",L"A. Row",L"S. Hall",L"K. Yeat",L"P. Lye",L"B. Venn",L"J. Kell",L"J. Reed",L"J. Ness",L"O. Salt",L"E. Jar",
        L"M. Holt",L"A. Peake",L"Nell Fenn",L"R. Wheat",L"F. Foal",L"T. Finn",L"A. Levin",L"C. Yeo",L"S. March",L"E. Keel",L"B. May",
        L"G. Nott",L"R. Vale",L"L. Rill",L"R. Hake",L"L. Mill",L"W. Shale",L"S. Hart",L"D. Prior",L"E. Till"};
    static_assert(sizeof(names)/sizeof(*names)==41,"survivors");
    c.box(1024,789,512,459,cream);
    c.frame(1037,803,484,425,brown,3);
    c.text(ko?L"\uad6c\uc870\uc790 \uba85\ub2e8    1911":L"BROUGHT ASHORE    1911",font,25,ink,1024,818,512,Canvas::CENTRE,true);
    c.line(1055,859,1505,859,brown,2);
    for(int i=0;i<41;++i){
        float x=1056.f+154*(i/14),y=870.f+24*(i%14);
        c.text(names[i],L"Georgia",18,ink,x,y,149);
        if(i==23)for(int j=0;j<6;++j)c.line(x-2,y+6+j*2,x+93,y+17-j*2,0xbf321e11,1.8f);
    }
    if (rescue::board>=0) c.text(L"W. Rudd",L"Segoe Print",18,0xff254051,1364,1182,149); // JOY rescue
    c.box(1538,790,510,458,0xfff2e9ce);
    c.line(1550,870,2036,870,0xffbba270,2);
    for(int i=0;i<5;++i)c.line(1550,924.f+61*i,2036,924.f+61*i,0xffb8bfb5,1);
    c.text(ko?L"\uad6c\uc870 \ucd9c\ub3d9 \uc911":L"Out on service.",ko?font:L"Segoe Print",44,0xff254051,1542,840,500,Canvas::CENTRE,true);
    c.text(ko?L"\ud544\uc694\ud558\uc2dc\uba74 \uc885\uc744 \ud55c \ubc88 \uccd0 \uc8fc\uc138\uc694.\n\ucd94\uc2e0. \ub12c \ud39c\uc740 \uc591\ucabd \uba85\ub2e8\uc5d0 \ub2e4\n\uc62c\ub824 \uc8fc\uc138\uc694.":L"If required, ring once.\nP.S. Nell Fenn goes\non both lists.",ko?font:L"Segoe Print",ko?25.f:33.f,0xff254051,1550,950,485,Canvas::CENTRE);
    c.text(L"L. C.",L"Segoe Print",41,0xff234258,1820,1133,180,Canvas::RIGHT,true);
    // White mount. The photograph is laid down after the paper grain.
    c.box(1024,0,1024,728,0xfffaf8f2);
    c.box(1044,20,984,615,0xff928f88);
    c.text(L"K I N G S M E R E     /     No. 7                             N. Fenn     1911",L"Georgia",30,ink,1050,652,970,Canvas::CENTRE,false,true);
}
