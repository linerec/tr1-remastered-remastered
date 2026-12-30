// Banded alabaster. The lit inner wall carries a diffuse occlusion in its own
// space. Only this inner surface turns. The veins and bindings stay put.
void jar_make(int part, int l, Mesh& m) {
    const int n = detail(l,54,28,9);
    const auto wall = [](float u,float v){
        float r = 48+45*std::pow(std::max(0.f,sin(v*pi)),.67f)*( .64f+.72f*v )-8*v;
        return polar(tau*u,r,23+218*v);
    };
    if (part==1) {
        patch(m,n,detail(l,28,13,6),wall,[](float u,float v,V3) {
            const float a = tau*u, x = 2*sin(.5f*std::remainder(a+.22f*sin(7*v),tau));
            const float body = bell(x/.55f)*bell((v-.44f)/.245f);
            const float head = bell((x-.17f)/.27f)*bell((v-.68f)/.115f);
            const float tail = bell((x+.28f+1.7f*(v-.37f))/.18f)*bell((v-.28f)/.145f);
            const float light = bell((v-.56f)/.43f)*(.93f+.045f*sin(v*47+sin(3*a))+.023f*sin(v*134+4*cos(a*3+v*11)));
            return Paint{mix(mix(0x783813,0xffda87,light),0x371d1a,1.02f*body+.93f*head+.69f*tail),.6f,0,kit::LAMP};
        });
        return;
    }
    if (part==2) {
        patch(m,n,detail(l,21,10,4),[&](float u,float v){
            V3 p = wall(u,v);
            return V3{p.x*1.045f,p.y,p.z*1.045f};
        },[](float u,float v,V3){
            const float a = u*tau, y = v*59+1.3f*sin(a+v*5)+.8f*sin(3*a+v*14)+.24f*sin(7*a+17*v);
            return Paint{mix(0xffecbf,0xfa9c4b,.17f+.6f*sq(sq(cos(y)))),.32f,0,kit::GLASS};
        });
        return;
    }
    const Paint clay{0xe8be87,.38f,0,WAX}, wax{0xaa3321,.31f,0,WAX}, cord{0xe8bd78,.86f,0,kit::CLOTH};
    m.with(bronze).lathe({{0,3},{51,3},{55,6},{54,11},{48,15},{48,22},{57,29},{55,31}},n);
    m.with(clay).lathe({{52,237},{43,243},{41,251},{42,271},{50,274},{51,281},{47,286},{39,286},{38,270}},n);
    m.with(wax).lathe({{50,282},{52,287},{46,291},{23,294},{0,294}},n);
    if (l==2) {
        for (int j=0;j<7;++j) {
            m.put(ry(j*tau/7));
            strip(m,cord,{{0,250,44},{0,288,53},{0,298,0},{0,288,-53},{0,250,-44}},2.7f,3);
        }
        return;
    }
    for (float y : {247.f,252.f,257.f}) ring(m,y==252?shade(cord,.64f):cord,y,43,2.6f,n/2,l?3:6);
    for (int i=0;i<7;i++) {
        const float a = tau*i/7+.07f, h=grain(i)*21;
        m.put(ry(a));
        const vector<V3> loop = {{0,249,42},{-3,256,46},{-4,272,51},{-4,284,53},{-3,291,47},{1,296,17},
            {4,296,0},{5,295,-20},{3,291,-46},{3,285,-53},{2,275,-53},{0,255,-45},{0,250,-42}};
        strip(m,shade(cord,.76f+.23f*grain(23+i)),loop,2.05f,l?4:7);
        if (!l) {
            bead(m,wax,{12,280-h*.45f,46},{5,10+h*.48f,4},9,6);
            for (int j=0;j<10;++j) {
                V3 knot=lerp(loop[1],loop[2],float(j)/10);
                m.with(shade(cord,.48f)).quad(knot+V3{-1,0,1.82f},knot+V3{1,.73f,1.82f},
                    knot+V3{1,1.3f,2.05f},knot+V3{-1,.51f,2.05f});
            }
            bead(m,cord,{-1,253,46},{4,5,4},8,5);
            strip(m,cord,{{1,253,47},{6,248,47},{6,242,51},{9,237,58}},1.5f,6);
        }
    }
    m.put({}).with(wax).lathe({{0,294},{24,295},{25,300},{22,305},{0,306}},n/2);
    if (!l) {
        for (float y : {8.f,16.f,23.f}) ring(m,gold,y,y==8?54.f:49.f,1.25f,42);
        ring(m,bronze,240,49,1.43f,44);
        ring(m,gold,305,17,.9f,36);
        for (int i=0;i<7;++i) m.put(ry(i*tau/7)).with(bronze).tube({{0,305,2},{-3,305,7},{0,305,14},{3,305,7},{0,305,2}},.93f,5);
    }
}
void jar_pose(const Look& l,Pose* p) {
    static Visit v;
    static float angle=0, speed=0;
    if (v.start(l)) { angle=-1.24f; speed=0; }
    const float d = std::remainder(std::atan2(l.her.x,l.her.z)-angle,tau);
    speed += (std::clamp(1.36f*d,-.68f,.68f)-speed)*(1-std::exp(-4*l.dt));
    angle = std::remainder(angle+l.dt*speed,tau);
    p[1].at=ry(angle);
    p[1].glow=.69f;
}
