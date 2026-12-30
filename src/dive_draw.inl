// Render thread. All models, including the pieces without a THNG, are in city.trc.
void draw(std::vector<city::Moving>& list,float x,float z,double seconds) {
    if (hypotf(x-X,z-Z)>94*metre) return;
    static const int leaf=city::prop("rd_leaf"), rod=city::prop("rd_bar"), steel=city::prop("rd_hatch"),
        ring=city::prop("rd_ring"), out=city::prop("rd_exit"), sack=city::prop("rd_bag"), bubble=city::prop("rd_air"),
        seal=city::prop("rd_seal"), fish=city::prop("rd_fish"), kelp=city::prop("rd_kelp"), crab=city::prop("rd_crab"),
        lamp=city::prop("rd_lamp"), number=city::prop("rd_num0"), tag=city::prop("rd_tag7");
    if (leaf<0) return;
    Scene scene;
    { std::lock_guard<std::mutex> lock(gate); scene=front; }
    const auto& d=scene.dive;
    const auto& b=scene.book;
    const float t=float(seconds);
    if (b.depth && hypotf(x-bx,z-bz)<24*metre) {
        const auto digit=[&](unsigned n,float along) {
            list.push_back({{bx+metre*(-.069756f*along-.08f),1.1f*metre+.98f*metre,bz+metre*(-.99756f*along+.006f)},
                            {0,-.681998f,0,.731354f},unsigned(number)+n%10,~0u,0,0,1});
        };
        digit(b.depth/100,-.8f); digit(b.depth/10,-.61f); digit(b.depth,-.35f);
        digit(b.ticks/18000,.015f); digit(b.ticks/1800,.202f); digit(b.ticks/300%6,.48f); digit(b.ticks/30,.67f);
    }
    if (hypotf(x-X,z-Z)>54*metre) return;
    const auto put=[&](int mesh,P a,float yaw=0,float tilt=0,float size=1.f) {
        if (mesh<0) return;
        const P p=city_at(a);
        const float l=.06108652f+.5f*tilt, m=.5f*yaw;
        list.push_back({{p.x,p.y,p.z},{sinf(l)*cosf(m),cosf(l)*sinf(m),sinf(l)*sinf(m),cosf(l)*cosf(m)},
                        unsigned(mesh),~0u,0,0,size});
    };
    for (int side:{-1,1}) put(leaf,{4,1,-3+side*(.65f+1.34f*d.doors())});
    if (d.lift<42) put(rod,bar+P{.04f,.42f*d.lift/42.f,0});
    else if (d.lift<72) put(rod,bar+P{.12f,.42f-.006f*(d.lift-42)*(d.lift-42),0},0,(d.lift-42)*.022f);
    else put(rod,{4.46f,-4.86f,-3});
    put(steel,{-7,-2.3f+d.panel*.09f,-3});
    if (d.found) put(ring,{-7,-2.3f+d.panel*.09f,-3});
    put(out,{-11.5f-.1f*d.skylight,5.085f,-3});
    if (scene.offered) put(sack,bag,.035f*sinf(t));
    for (int i=0;i<3;++i) if (!d.cooldown[i])
        put(bubble,pockets[i]+P{0,.30f+.016f*sinf(t*2+i),0},0,-.122f);
    for (float a:{-4.f,2.f,9.f,13.f}) put(lamp,{a,-.34f,4.84f},.054f*sinf(.68f*t+.1f*a),-.064f+.045f*cosf(.86f*t));
    if (scene.later) for (int i=0;i<9;++i) if (!(b.tags>>i&1))
        put(tag+i,tags[i],.6f*sinf(.91f*t+i)+(i<2?3.14f:0));
    for (int i=0;i<23;++i) {
        const float a=-13.6f+1.23f*i;
        put(kelp,{a,-4.98f,3.97f+.68f*cosf(i*34.f)},i*2.4f,.26f*sinf(.6f*t+a*.19f),.87f+.36f*sinf(i*1.45f));
        if (i%5==0) put(crab,{a+.54f*sinf(.64f*t+i),-4.86f,1.f+.75f*cosf(i*5.f)},i*.77f);
    }
    // A shoal wheels between the two rows of columns, splitting around her.
    for (int i=0;i<36;++i) {
        const float a=t*.28f+i*.043f;
        P p={9.f*sinf(a)+.46f*cosf(i*43.f),-.75f+.58f*sinf(1.45f*i+.8f*t),1.78f+1.36f*cosf(a)+.32f*cosf(34.f*i)};
        const P r=p-scene.here;
        const float avoid=(std::max)(0.f,1.55f-length(r));
        p.y+=avoid*(r.y>0?1:-1)*.68f;
        p.z+=avoid*(r.z>0?1:-1)*.68f;
        put(fish,p,atan2f(1.36f*sinf(a),9*cosf(a))+.15f*sinf(t*6+i),0,.83f+.28f*cosf(i*11.f));
    }
    // The same seal comes back along the route, turning at the last closed leaf.
    constexpr P way[]={{-10,0,9},{-10,0,5},{-10,0,2},{-3,.85f,3},{3,.5f,2},{8,1,1},
                       {10,2,-3},{7.5f,3,-3},{5.6f,1,-3},{1,1,-3},{-4,1,-3},{-5,-2.3f,-3},
                       {-9,-2.3f,-3},{-11,-1,-3}};
    const int end=d.panel==30 ? 13 : d.lift==72 ? 11 : 8;
    const float phase=fmodf(t*.45f,2.f*end);
    const float u=end-fabsf(phase-end);
    const int i=(std::min)(int(u),end-1);
    P delta=way[i+1]-way[i], p=way[i]+delta*(u-i);
    if (phase>end) delta=delta*(-1);
    put(seal,p+P{0,.09f*sinf(2*t),0},atan2f(-delta.z,delta.x)+.12f*sinf(2.6f*t));
}
