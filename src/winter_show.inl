// JOY winter. On the keeper's lawn. Stage supplies the adults, trims and
// spill from the lamps. The boards and all the floors share the toy clock.
void rink(Stage& s) {
    if (!winter::open(s.day) || s.far_(winter::rinkX/B,winter::rinkZ/B)>85) return;
    const auto at=[](float x,float y,float z) {
        return V3{winter::rinkX+x*434,winter::rinkY+y*434,winter::rinkZ+z*434};
    };
    if (s.b) {
        s.soft(at(-3,0,5.8f),1900,910);
        return;
    }
    const float lit=.22f+.78f*s.lamps;
    for (int i=0;i<6;++i) {
        const V3 p=at(1.05f+(i%3)*.56f,4.62f+.49f*(i/3),5.12f);
        s.add(BULB,p,scale(2.1f),0xFFF1C2)->glow=4*lit;
        s.light(p,340,0xFFE4AD,lit);
    }
    for (int i=0;i<19;++i) {
        const float f=float(i)/18;
        const V3 p=at(-5.1f+4.2f*f,1.86f-.39f*f*(1-f),4.53f);
        const uint32_t colour=kBright[i%5];
        s.add(BULB,p,scale(.97f),colour)->glow=3*lit;
        if (i%3==0) s.light(p,99,colour,.7f*lit);
    }
    for (int i=0;i<=14;++i) {
        const V3 p=at(-6.44f+.92f*i,.84f,-4.57f);
        s.add(BULB,p,scale(.82f),0xFFE1A2)->glow=3*lit;
        if (i%2==0) s.light(p,114,0xFFE1A2,.74f*lit);
    }
    if (!s.between(8.f,22.f)) return;
    const float t=float(std::fmod(s.t,280.));
    for (int i=0;i<5;++i) {
        const float lap=t*2*kPi/14+2*kPi*i/5;
        const float a=lap-.1f*std::sin(2*lap);
        const float u=std::sin(a),v=std::cos(a);
        const float x=5.27f*u,z=3.24f*v;
        const V3 p=at(x,.014f,z);
        s.soft(p,340,170);
        s.person(i%2?"man":"woman",5260u+i,p,std::atan2(5.27f*v,-3.24f*u),
                 city::ActStand,0,0,i%3==1?city::FolkStride:city::FolkSkate);
    }
    // She lets go of the rail now and then, and is sorry.
    const float dares=float(std::fmod(s.t+7,19.));
    s.person("woman",5290,at(-6.43f,0,2.64f),-kPi*.5f,city::ActRail,0,0,dares<2.9f?city::FolkSlip:0,dares<2.9f?dares:-1.f);
    s.person("sweeper",5291,at(4.9f,0,4.06f),kPi,city::ActSweep);
    s.person("man",5292,at(-3,0,5.36f),kPi,city::ActCounter);
    s.person("woman",5293,at(-2.7f,0,4.22f),0,city::ActDrink);
    s.noise("laugh",at(-4,0,1),9,.58f,5294);
}

void thaw(Stage& s) {
    if (s.b || year::cover(s.day,s.hour)<=.18f) return;
    const auto balls=snowball::view();
    for (int i=0;i<balls.count;++i) {
        const auto& b=balls.dot[i];
        const V3 p{b.x,b.y,b.z};
        const float t=float(b.age);
        if (b.kind==0) s.add(BALL,p,scale(36),0xEDF6FF);
        if (b.kind==1) for (int j=0;j<10;++j) {
            const float a=2.4f*j;
            const V3 q=p+V3{cosf(a)*18*t,t*(20-1.45f*t+j),sinf(a)*18*t};
            s.add(BALL,q,scale(25-1.52f*t),0xE4F6FF);
        }
        if (b.kind==2) s.add(BALL,p,scale(46,39,43),0xF4F9FF);
        if (b.kind==3) s.add(BALL,p+V3{17*t,t*(34-1.9f*t),7*t},rz(.18f*t)*scale(65,36,61),0x45332C);
    }
    const auto v=winter::view();
    for (int i=0;i<v.count;++i) {
        const auto& b=v.parts[i];
        const V3 p{b.p[0],b.p[1],b.p[2]};
        if (std::hypot(p.x-s.ex,p.z-s.ez)>23000) continue;
        const Mat frame=ry(b.yaw);
        if (b.kind==1) {
            for (int j=-2;j<=2;++j) {
                const float h=179.f+87.f*roll(uint32_t(i*5+j+2))-19.f*std::abs(j);
                const V3 top=p+frame.turn({39.f*j+float(j*b.age*3),0,0});
                for (int k=0;k<5;++k)
                    s.pole(top+V3{0,-h*k*.2f,0},top+V3{0,-h*(k+1)*.2f,0},
                           15.f-k*3,k<3?0xBCDDEA:0xEEF9FF);
            }
        } else {
            for (int j=-2;j<=2;++j)
                s.add(BOX,p+frame.turn({float(j*(104+b.age*3)),float(-j*j*b.age),0}),
                      frame*rz(.027f*j*b.age)*scale(109,56,249),0xE1EFF9);
        }
    }
}
