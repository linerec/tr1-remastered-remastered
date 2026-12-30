// Soft smoke uses the same material as the year's chimneys. Each puff expands, thins and
// takes the wind a little more quickly the farther it rises from the source.
void plume(V3 p, float size, float amount, int count, float period, V3 push = {}, uint32_t ink = 0xFFFFFF) {
    if (amount<=0 || fade(p)<=0 || outside(p,1700+size*5)) return;
    const float seed = p.x*.0011f+p.z*.002f;
    for (int i=0;i<count;++i) {
        const float k = phase(st.last+seed+double(i)*period/count,period)/period;
        const float r = (.14f+.83f*k)*size;
        Mat m;
        const V3 a = st.right*r, b = st.up*(1.21f*r);
        m.m[0][0]=a.x; m.m[1][0]=a.y; m.m[2][0]=a.z;
        m.m[0][1]=b.x; m.m[1][1]=b.y; m.m[2][1]=b.z;
        const V3 at = p+push*ease(k)+st.breeze*(st.wind*k*k*size*2.7f)
            + V3{size*.07f*k*std::sin(7*k+seed),k*size*1.28f,0};
        auto& q = put(Puff,at,m,ink,amount*(1-k)*ease(k*7));
        q.seed = seed+i*.3f;
    }
}
void spray(V3 p, float t) {
    if (t>.22f || fade(p)<=0) return;
    const float k = t/.22f;
    for (int j=0;j<3;++j) {
        const V3 d = forward(2.1f*j+p.x*.07f);
        put(Drip,p+d*(k*66)+V3{0,128*k*(1-k),0},scale(4,7,4),0xD1EEFF,1-k);
    }
}
void drip(V3 p, float rate, float seed) {
    const float t = phase(st.last+seed,1.16f/(rate+.17f));
    const V3 end = ground(p,6);
    const float fall = std::sqrt(std::max(0.f,(p.y-end.y)/2128));
    if (t<fall) put(Drip,p+V3{0,-2128*t*t,0},scale(4,7+69*t,4),0xD6ECFF,.84f);
    else {
        spray(end,t-fall);
        if (beat(t-fall) && seed<2) noise("drip",end,.24f);
    }
}
void water(const city::View& v, float warm, const std::vector<city::Person>& crowd, const std::vector<city::Moving>& props) {
    const float rain = clip(v.rain), wet = clip(v.wet);
    if (rain+wet>.02f) {
        for (const Hook& h : hooks) if (h.kind==Fringe) {
            const V3 p = hook(h);
            if (fade(p)<=0) continue;
            for (int j=0;j<7;++j) drip(p+forward(h.yaw*kDeg+pi*.5f)*((j-3)*h.width*.157f),
                rain+.22f*wet,j*1.618f+h.v-267);
            drip(p+V3{0,2530,0}-forward(h.yaw*kDeg)*590,rain+.34f*wet,3.8f);
        }
        // A broken line of reflected sky running downhill just below the kerbstone.
        for (int i=0;i<54;++i) {
            const float k = 13.77f-phase(st.last*.38+i*.51,13.77f);
            const float z = 266+k;
            const float u = 200.57f-.147f*k-.024f*sq(std::max(0.f,k-3));
            V3 q = ground(uv(u,z),6);
            if (fade(q)<=0) continue;
            q.y = float(q.y-((city::lies(q.x+st.ox,q.z+st.oz)&8) ? 0 : 48));
            put(Drip,q,ry(-.15f-.066f*std::max(0.f,k-3))*rx(-.085f)*scale(12+29*wet,2,134+74*std::sin(i*2.f)),
                0x90B2C2,.32f*wet);
        }
        if (rain>.01f) for (const auto& m : props) {
            if (m.mesh>=st.roof.size() || !st.roof[m.mesh] || flat(point(m.p)-st.eye)>sq(26*M)) continue;
            for (int j=0;j<4;++j) spray(point(m.p)+V3{0,st.roof[m.mesh],0}+forward(j*2.4f)*180,
                phase(st.last+j*.21+m.seed%11,.29f/(rain+.1f)));
        }
    }
    {
        const V3 vent{206.24f*B,2210,271.58f*B};
        const Mat m = ry(-99.8f*kDeg);
        put(Block,vent,m*scale(225,138,93),0x504941);
        for (int i=-2;i<=2;++i) put(Block,vent,m*move({0,23.f*i,49})*scale(214,7,14),0xACA79B);
        plume(vent,423,.49f*ease(v.hour-5)*ease(18-v.hour),8,2.4f,{-295,0,0});
    }
    if (warm<8) plume(ground(uv(200.21f,268.3f)),535,.33f,8,3);
    if (v.hour>16 && v.hour<24) {
        const float smoke = ease(v.hour-16)*clip((23-warm)/14);
        plume({195.708f*B,6846,272.996f*B},1024,.38f*smoke,10,5,{},0x97918A);
        plume({209.793f*B,10182,270.362f*B},1350,.41f*smoke,11,6,{},0xABA599);
    }
    if (warm>=6 && rain<=.01f) return;
    int left = 22;
    const auto near_people = [&](const std::vector<city::Person>& folk) {
        for (const auto& q : folk) {
            const auto& s = q.now;
            const V3 feet = point(s.p);
            if (left<=0 || flat(feet-st.eye)>sq(17*M)) continue;
            --left;
            const float h = city::people_height(q.look)*M, offset = (q.look%169)*.11f;
            if (rain>.01f && (s.flags&city::PersonUmbrella))
                spray(feet+V3{0,h+131,0}+forward(offset+st.t)*133,phase(st.last+offset,.25f/(rain+.11f)));
            if (warm>=6 || h<420) continue;
            const bool sat = (s.act>=city::ActTable && s.act<=city::ActChairLaugh) || s.act==city::ActSit;
            const float t = phase(st.last+offset,3.55f);
            const V3 face = forward(s.yaw);
            plume(feet+V3{0,h-(sat ? 291.f : 87.f),0}+face*65,87,.38f*clip((6-warm)/4)*ease(std::sin(t*1.77f)),3,1,face*123);
        }
    };
    near_people(st.folk); near_people(crowd);
}
