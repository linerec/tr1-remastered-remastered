// The same small lit mesh path as the parlour. Coordinates are those of
// fit_r_school.chamber, +Z towards the player's stool.
namespace lowe_gl {
using namespace trmod::parlour;
void fittings(Work& w,const chamber::Picture& p) {
    auto& a=p.run;
    auto spoke=[](float t,float r){return Point{r*std::sin(t),r*std::cos(t),0};};
    for (int i=0;i<2;++i) {
        Point hub={i?-.09f:-.71f,1.06f,.91f};
        float start=chamber::angle(i,i?a.air:a.drain);
        w.rod(hub-Point{0,0,.1f},hub,.022f,0xb67b3d,Metal);
        for (int j=0;j<32;++j) {
            const float t=start+j*tau/32;
            auto end=hub+spoke(t,.132f);
            w.rod(end,hub+spoke(t+tau/32,.132f),.016f,0xa83423,Ice,-1,10,false);
            if (!(j%8)) w.rod(hub,end,.011f,0x872a21,Ice);
        }
        w.rod(hub-Point{0,0,.024f},hub+Point{0,0,.021f},.039f,0x912b19,Ice,-1,20);
        w.rod(hub+Point{0,0,.021f},hub+Point{0,0,.036f},.022f,0xcb8538,Metal,-1,6);
        w.ball(hub+spoke(start,.132f),.019f,0xe7c987,Metal);
    }
    const float t=(a.needle/21-.5f)*.75f*tau;
    Point o={-.40f,1.55f,.872f};
    w.rod(o-spoke(t,.077f),o+spoke(t,.257f),.013f,0x1c2227,Plain,.003f,8);
    w.rod(o,o+Point{0,0,.018f},.025f,0x543d28,Metal,-1,18);
    w.rod(o+Point{0,0,.018f},o+Point{0,0,.025f},.011f,0xbf8b48,Metal);
    if (p.seated) {
        const Point seat={-.4f,.5f,1.37f};
        w.rod(seat-Point{0,.062f,0},seat,.226f,0x74432b,Plain,-1,32);
        for (int i=0;i<4;++i) {
            Point f=spoke(i*tau/4+.7854f,.174f);
            Point q={f.x,0,f.y};
            w.rod(seat+q-Point{0,.5f,0},seat+q*.76f-Point{0,.052f,0},.023f,0x413937,Metal);
        }
    }
    // Diffuse glass. The shadow and a few highlights disappear in the mist.
    const Point port={1.18f,1.24f,.841f};
    float fog=a.mist;
    auto haze=[&](int rgb) {
        int col=0;
        for (int i=0;i<=16;i+=8) col|=int(((rgb>>i)&255)*(1-fog)+201*fog)<<i;
        return col;
    };
    w.rod(port,port+Point{0,0,.004f},.222f,haze(p.patient?0xb4cbcc:0xd8b980),Paper,-1,48);
    if (p.patient) {
        float lift=a.knock ? .037f : a.slow>=300 ? -.079f : 0;
        Point hand=port+Point{-.018f,lift-.015f,.009f};
        int shadow=haze(a.knock?0x201f26:0x4b4c4f);
        w.rod(hand+Point{-.075f,-.13f,0},hand,.042f,shadow,Plain,.037f,16);
        w.rod(hand,hand+Point{0,.012f,.003f},.056f,shadow,Plain,.058f,16);
        for (int i=0;i<4;++i) {
            Point finger=hand+Point{.024f*(i-1.5f),.038f,0};
            w.rod(finger,finger+Point{.012f*(i-1.5f),a.knock ? .016f : .082f-.009f*std::abs(i-1),0},.012f,shadow);
        }
        w.rod(hand,hand+Point{.078f,.043f,0},.017f,shadow);
    } else if (a.dummy || rig::has(rig::Up)) {
        w.rod(port+Point{0,-.16f,.01f},port+Point{0,.04f,.01f},.083f,haze(0x96683c),Cloth,-1,18);
        for (int j=-5;j<=5;++j) w.rod(port+Point{-.017f,j*.018f,.023f},port+Point{.017f,j*.018f,.023f},.003f,0x493321);
    }
    for (int i=0;i<9;++i)
        w.rod(port+spoke(-1.3f+i*.091f,.198f)+Point{0,0,.011f},
              port+spoke(-1.209f+i*.091f,.198f)+Point{0,0,.011f},.004f,haze(0xd5e8e2),Ice);
    w.opaque=w.count;
}
void paint(const View& v,const double* cam) {
    if (!st.p_ices) return;
    auto p=chamber::read();
    if (!p.set) return;
    float c=p.c,s=p.s;
    float x=float(p.origin[0]-4.2f*434*s-cam[0]),y=float(cam[1]-p.origin[1]),z=float(p.origin[2]+4.2f*434*c-cam[2]);
    if (x*x+y*y+z*z>22*22*434.f*434.f) return;
    static Work art;
    art.count=art.opaque=0;
    fittings(art,p);
    const float local[3][4]={{434*c,0,434*s,x},{0,-434,0,y},{434*s,0,-434*c,z}};
    float rows[4][4]={};
    for (int i=0;i<4;++i) {
        rows[i][3]=v.proj[12+i];
        for (int j=0;j<4;++j) for (int k=0;k<3;++k) for (int l=0;l<3;++l)
            rows[i][j]+=v.proj[k*4+i]*v.rows[k*4+l]*local[l][j];
    }
    Point eye={(-c*x-s*z)/434,y/434,(-s*x+c*z)/434};
    ice_gl::draw(gl,ice_gl::fittings,st.p_ices,st.vao[2],art,rows[0],eye,p.lamps,1-v.night,0);
}
}
