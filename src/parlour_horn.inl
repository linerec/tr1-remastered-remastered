// The case stands on the back shelf. Local Z points down the shop aisle.
void gramophone(const Disc& disc) {
    constexpr int oak=0x6b3021, trim=0x411d18, bronze=0xc58032;
    auto band=[&](float y,float x,float z,float h,int colour,int mat=Plain) {
        box({-x,y,-z},{x,y+h,z},colour,mat);
    };
    for(float x:{-.18f,.18f}) for(float z:{-.161f,.161f}) {
        ball({x,.016f,z},.026f,trim,Plain,.59f);
        rod({x,.041f,z},{x,.145f,z},.026f,oak,Plain,.024f);
    }
    band(.022f,.233f,.213f,.017f,trim);
    band(.039f,.225f,.201f,.007f,bronze,Metal);
    band(.046f,.214f,.193f,.098f,oak);
    band(.061f,.155f,.194f,.066f,trim);
    band(.065f,.149f,.195f,.058f,0x8b492c);
    band(.144f,.223f,.202f,.006f,bronze,Metal);
    band(.150f,.232f,.211f,.016f,trim);
    for(float x:{-.185f,.185f}) {
        rod({x,.046f,.19f},{x,.142f,.19f},.016f,0x833f2d);
        for(float y:{.055f,.132f}) ball({x,y,.19f},.019f,bronze,Metal,.35f);
    }
    ball({0,.094f,.199f},.033f,bronze,Metal,.52f);
    wire({.206f,.093f,.023f},{.298f,.093f,.023f},.006f,bronze);
    wire({.298f,.093f,.023f},{.298f,.042f,.098f},.006f,bronze);
    rod({.291f,.042f,.098f},{.371f,.042f,.098f},.014f,trim);
    auto discAt=[&](float y,float radius,int colour,int mat) {
        rod({0,y,.026f},{0,y+.003f,.026f},radius,colour,mat,-1,56);
    };
    discAt(.17f,.157f,tin,Metal);
    discAt(.173f,.154f,0x31453a,Cloth);
    discAt(.176f,.15f,0x16131a,Shellac);
    discAt(.179f,.047f,0x88251d,Plain);
    discAt(.182f,.017f,brass,Metal);
    rod({0,.181f,.026f},{0,.193f,.026f},.004f,tin,Metal);
    const float a=disc.phase()*tau;
    Point marker={.032f*std::sin(a),.182f,.026f+.032f*std::cos(a)};
    Point dash={.015f*std::cos(a),0,-.015f*std::sin(a)};
    wire(marker-dash,marker+dash,.0026f,0xffd284);
    wire(marker+dash*.3f,marker+dash*.3f+Point{0,.001f,0},.004f);
    // Pivot and reproducer. The needle follows the groove towards the label.
    const float r=disc.spinning()?.143f-.087f*disc.across():.177f;
    Point foot={.164f,.164f,-.145f},pivot=foot+Point{0,.083f,0};
    Point stylus={r,.18f,.032f},head=stylus+Point{.006f,.033f,0};
    rod(foot,pivot,.018f,bronze,Metal,.013f);
    wire(pivot,{r,.245f,.008f},.009f,tin);
    wire({r,.245f,.008f},head,.011f,tin);
    rod(head-Point{.009f,0,0},head+Point{.009f,0,0},.026f,bronze,Metal);
    wire(head,stylus,.0017f,tin);
    // Bend of the pipe and twelve fluted petals, brightest at the turned lip.
    Point start={-.147f,.164f,-.158f};
    rod(start,start+Point{0,.111f,0},.032f,bronze,Metal,.019f);
    auto centre=[](float t) {
        return Point{-.147f+.207f*t,.275f+.322f*t-.077f*t*t,-.158f+.453f*t*t};
    };
    auto petal=[&](float t,int j) {
        const float f=j*tau/48;
        Point axis=unit(Point{.207f,.322f-.154f*t,.906f*t});
        Point ex=unit(cross({0,1,0},axis)),ey=cross(axis,ex);
        const float radius=.019f+.045f*t+.152f*std::pow(t,4.f);
        return centre(t)+(ex*std::cos(f)+ey*std::sin(f))*(radius*(j%4==0?1.04f:1.f));
    };
    for(int i=0;i<22;++i) for(int j=0;j<48;++j) {
        float u=i/22.f,next=(i+1)/22.f;
        Point a0=petal(u,j),a1=petal(next,j),b1=petal(next,j+1);
        face(a0,a1,b1,petal(u,j+1),i<9?0x733a10:i<16?0xba6820:0xe79e3c,Metal);
        if (j%4==0 && i>=13) wire(a0,a1,.0021f,brass);
        if (i==21) wire(a1,b1,.005f,brass);
    }
}
