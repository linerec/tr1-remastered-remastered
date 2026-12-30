// Use the same pivots for the canvas and the drips.
V3 hook(const Hook& h) {
    V3 p = ground(uv(h.u,h.v),h.height);
    if (h.kind==Fringe) p.y = h.u<200 ? 1078.f : h.u<206 ? 1159.f : 1210.f;
    return p;
}
void hanging(const city::View& v) {
    for (const Hook& h : hooks) {
        const V3 p = hook(h);
        if (fade(p)<=0) continue;
        const float yaw = h.yaw*kDeg;
        if (h.kind==Fringe) {
            if (h.u>206) {
                const Mat m = ry(yaw);
                put(Block,p,m*move({0,108,-355})*rx(.29f)*scale(h.width,25,755),0x314340);
                for (float x : {-480.f,480.f}) rod(p+m.turn({x,0,0}),p+m.turn({x,-153,-704}),12,0x23282B);
            }
            auto& hem = put(Hem,p,ry(yaw)*scale(h.width,1,1));
            hem.move = yeargl::HANG; hem.loose = 1.25f;
        } else if (h.kind==Pennants) {
            if (v.day<92 || v.day>309) continue;
            constexpr uint32_t dye[] = {0xB63038,0xF7DD96,0x2F7984,0xE4E3CF};
            V3 last;
            for (int j=0;j<=22;++j) {
                const float f = j/22.f;
                const V3 q = p+V3{(f-.5f)*h.width,1190*f*(f-1),0};
                if (j) rod(last,q,6,0x453733);
                if (j && j<22) {
                    auto& flag = put(Flag,q,rz(.14f*(2*f-1)),dye[j%4]);
                    flag.move = yeargl::HANG; flag.seed = f*5;
                }
                last = q;
            }
        } else {
            const bool sign = h.kind==Board;
            const V3 d = forward(yaw+(sign ? pi*.5f : 0));
            rod(p-d*h.width,p+d*178,16,0x383332);
            const V3 sw = sway(p.x,p.y,p.z);
            put(sign ? Sign : Flowers,p,ry(yaw)*rz(-sw.x*.0013f)*rx(-sw.z*.0012f));
        }
    }
}
void wind(const city::View& v, const std::vector<city::Person>& crowd) {
    hanging(v);
    const V3 side{st.breeze.z,0,-st.breeze.x};
    const float force = st.wind*st.dry;
    const int n = v.day>255 && v.day<332 ? 41 : 11;
    for (int i=0;i<n;++i) {
        const bool page = i==0, bag = i==1;
        const float s = float(i), a = phase(st.last+3.3*s,12)*pi/6, f = std::sin(a);
        V3 origin = i==0 ? uv(201.7f,268.45f) : i==1 ? uv(196.68f,260.17f) :
            uv(201.8f+1.7f*std::sin(s*3.7f)-.31f*std::max(0.f,10*std::sin(s)),268+10*std::sin(s));
        if (i>=2 && i<10 && n>20) origin = uv(201.75f+.87f*std::sin(s*5),268.6f+.7f*std::cos(s*3));
        if (fade(origin)<=0) continue;
        const float lift = ease((f+.39f)*1.3f);
        V3 q = origin + (st.breeze*(1470*f)+side*(495*std::cos(a)))*force;
        float height = force*lift*(page ? 428 : bag ? 655 : 186)*(.78f+.22f*std::sin(7*a));
        float stuck = 0;
        if (bag) {
            // Across the water the bag catches on the top rail by one handle.
            const float snag = ease((.58f-std::abs(f))*4);
            q.z = origin.z+std::abs(q.z-origin.z);
            q = lerp(q,origin,snag);
            height = height*(1-snag)+snag*force*412;
        } else if (page) {
            V3 leg = st.her.feet;
            float closest = std::min(flat(q-leg),sq(437));
            for (const auto& who : crowd) {
                const V3 p = point(who.now.p);
                if (flat(q-p)<closest) { leg=p; closest=flat(q-p); }
            }
            stuck = ease(1-closest/sq(437))*ease(std::sin(a*3)+.5f)*st.dry;
            q = lerp(q,leg-st.breeze*68,stuck);
            height += (110-height)*stuck;
        }
        q = ground(q,height+5+(bag ? 0 : force*27));
        const float wet = 1-st.dry;
        const float roll = (1-stuck)*force*(5*f+1.3f*std::sin(6*a))+stuck*pi*.5f;
        const Mat m = ry(bearing(st.breeze)+s+.5f*force*std::sin(a*5))*rx(bag ? -.7f*force*std::cos(3*a) : roll)
            *scale(1,bag ? 1-.96f*wet : 1,1);
        if (page) q.y += std::max(0.f,106*std::abs(std::sin(roll))-height);
        put(page ? Page : bag ? Bag : Leaf,q,m,wet>.5f ? 0x9C9891 : i%3==2 ? 0xDF7242 : 0xFFFFFF,bag ? .86f : 1.f);
        if (i<2 && beat(phase(st.last+s,12)-1)) noise(bag ? "hit_bags" : "hit_leaves",q,force*.22f);
    }
}
