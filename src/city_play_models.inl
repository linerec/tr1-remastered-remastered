// Joined rings in the plane of the vane. Each section is y, centre x, half width,
// half depth and centre z. A little variation in the casting catches the green.
struct Section { float y, x, w, d, z = 0; };
void cast(Mesh& m, Paint p, std::initializer_list<Section> rows, int n = 16) {
    const auto* r = rows.begin();
    for (int j=0; j<int(rows.size()); ++j) {
        const auto at = [&](int k, float t) {
            const auto& a = r[std::clamp(k,0,int(rows.size())-1)];
            return V3{a.x+a.w*std::sin(t),a.y,a.z+a.d*std::cos(t)};
        };
        for (int i=0; i<=n; ++i) {
            float t = 2*kPi*float(i)/float(n);
            auto c = p;
            if (p.metal>.4f) c.rgb = shade(p.rgb,.86f+.14f*std::sin(31*t+float(j)*1.7f));
            const auto a = m.with(c).vertex(at(j,t),cross(at(j,t+.1f)-at(j,t-.1f),at(j+1,t)-at(j-1,t)));
            if (j && i) m.face(a-n-2,a-n-1,a,a-1);
        }
    }
}
constexpr Kind weave = Kind(15);                   // fabric from city.tex
// Cloth cut in sections from the peg downwards. Fold ridges widen away from
// the pins. The return across the selvedge and hem closes the two skins.
void panel(Mesh& m, uint32_t dye, std::initializer_list<Section> rows, int nx, float fold, float wave=2.5f) {
    const auto* r = rows.begin();
    int last = int(rows.size())-1;
    auto point = [&](int j, float u, float side) {
        auto a = r[j];
        float f = float(j)/float(last), x = 2*u-1;
        float z = fold*(.13f+.87f*std::sqrt(f))*(std::sin(2*kPi*wave*u+.85f*f)+.38f*std::sin(29*u-f*1.7f));
        return V3{a.x+x*a.w,a.y-fold*(1-x*x)*(.6f+.45f*std::sin(f*6+u*5)),a.z+z+side*(1.3f+a.d*(1-x*x))};
    };
    uint32_t first = uint32_t(m.v.size()), stride = uint32_t(2*(nx+1));
    for (int j=0; j<=last; ++j) for (int i=0; i<=nx; ++i) {
        float u = float(i)/float(nx);
        for (float side : {1.f,-1.f}) {
            const V3 p = point(j,u,side);
            V3 normal = cross(point((std::min)(last,j+1),u,side)-point((std::max)(0,j-1),u,side),
                              point(j,u+.005f,side)-point(j,u-.005f,side))*side;
            const float k = (j==last || !i || i==nx ? .78f : 1.f)*(.94f+.06f*std::sin(u*21));
            uint32_t yarn = dye;
            if (dye==0xFFF7DB && (j==last-2 || j==last-4)) yarn=0x508682;
            if (dye==0xDC3023 && (j==last-2 || j==last-5)) yarn=0xFFC456;
            auto a = m.with({shade(yarn,k),.86f,0,weave}).vertex(p,normal,u,-p.y/400);
            if (j && i) {
                if (side>0) m.face(a-stride-2,a-2,a,a-stride);
                else m.face(a-stride-2,a-stride,a,a-2);
            }
        }
        auto b = first+stride*j+2*i;
        if (j && (!i || i==nx)) m.face(b-stride,b-stride+1,b+1,b);
        if (i && (!j || j==last)) m.face(b-2,b,b+1,b-1);
    }
}
void peg(Mesh& m, float x) {
    for (float s : {-1.f,1.f})
        m.put(move({x,5,s*6})*rx(s*.17f)).with({0xE6B574}).box({-4,-15,-3},{4,21,3});
    m.put({}).with({0x51493A,.4f,.6f}).tube({{x-5,7,0},{x+5,7,0}},4,6);
}
Mesh laundry(Id id) {
    Mesh m;
    if (id==SHIRT) {
        constexpr uint32_t blue=0x85BED4, cuff=0xE1E6DB;
        panel(m,blue,{{0,0,106,3},{-28,0,124,11},{-98,1,113,17},{-159,2,109,18},
            {-204,-1,111,14},{-273,2,121,17},{-305,6,120,14},{-311,6,120,14}},20,11);
        for (float s : {-1.f,1.f}) {
            panel(m,blue,{{-4,s*102,8,2},{-32,s*125,37,8},{-77,s*142,42,16},
                {-127,s*164,38,13},{-161,s*177,36,10}},9,6,1.3f);
            panel(m,cuff,{{-157,s*177,36,11},{-173,s*179,36,11}},9,5,1.3f);
            peg(m,s*103);
            for (float z : {-1.f,1.f}) {
                m.with({cuff,.8f,0,weave}).quad({0,-23,z*21},{s*26,-51,z*29},{s*57,-14,z*13},{s*37,4,z*10});
            }
        }
        m.with({0x41647A}).tube({{-39,1,0},{0,-17,1},{39,1,0}},6);
        m.with({cuff}).tube({{-40,3,0},{0,-14,4},{40,3,0}},4);
        for (float z : {-1.f,1.f}) {
            m.with({0x6D9EB7}).tube({{0,-22,z*18},{1,-124,z*23},{1,-213,z*21},{6,-307,z*22}},4);
            for (int i=0;i<7;++i) m.with({0xFFFFE9}).tube({{3,-42-i*39.f,z*22},{3,-42-i*39.f,z*28}},3.6f,7);
        }
    } else if (id==DENIM) {
        constexpr uint32_t navy=0x3C5773;
        panel(m,navy,{{0,0,91,3},{-17,0,94,8},{-57,0,107,14},{-103,0,105,13},{-135,0,100,14}},18,7);
        for (float s : {-1.f,1.f}) {
            peg(m,86*s);
            panel(m,navy,{{-110,51*s,53,14},{-164,56*s,48,12},{-228,58*s,43,16},
                {-258,65*s,44,13},{-335,67*s,42,11},{-413,74*s,41,12},{-427,75*s,42,13}},10,7,1.5f);
            panel(m,0x678498,{{-407,74*s,42,13},{-426,75*s,43,14}},10,5,1.5f);
            for (float z : {-1.f,1.f}) {
                m.with({0xCE9D6C}).tube({{s*25,-36,z*19},{s*77,-31,z*16},{s*73,-81,z*21},
                    {s*54,-91,z*21},{s*26,-82,z*21},{s*25,-36,z*19}},1.5f,4);
            }
        }
        m.with({0x65432E}).round({-87,-18,-9},{87,-6,9},3,1);
    } else if (id==LINEN) {
        panel(m,0xFFF7DB,{{0,0,201,1},{-26,1,207,3},{-94,0,210,4},{-169,2,207,4},
            {-257,-4,214,4},{-336,4,216,4},{-414,9,219,5},{-437,8,220,5},{-446,8,221,5},{-455,8,221,5},{-461,8,221,5},{-470,7,222,5},{-487,7,222,5}},26,16,3.6f);
        for (float x : {-196.f,196.f}) peg(m,x);
    } else if (id==STOCKINGS) {
        for (float s : {-1.f,1.f}) {
            m.put(move({s*59,0,0})*rz(.055f*s));
            panel(m,0xBC4431,{{0,0,23,2},{-39,0,25,6},{-90,1,21,6},{-114,5,25,7},
                {-135,22,43,7},{-154,32,40,6},{-164,43,26,3}},8,3,1.3f);
            for (float y : {-9.f,-23.f}) m.with({0xFFE7BF}).round({-25,y-7,-8},{25,y,8},3,1);
            peg(m,s*59);
        }
    } else {
        // Ribbed wool. Double gold stripe, a loose twist and knotted fringe.
        panel(m,0xDC3023,{{0,0,33,4},{-35,0,38,6},{-67,-9,39,5,8},{-107,-14,38,5,13},
            {-153,-9,38,5,17},{-194,1,39,4,10},{-232,6,39,5},{-243,5,39,5,-1},{-251,5,39,5,-2},{-258,5,39,5,-3},
            {-267,4,38,4,-4},{-275,4,38,4,-5},{-283,4,38,4,-6},{-301,1,39,4,-7}},12,6,1.8f);
        for (int i=-5;i<=5;++i) {
            float x=7.f*i;
            m.with({i%2 ? 0xE64B2Du : 0xAD2119u,.87f,0,weave})
                .tube({{x,-296,-7},{x+2,-311,-8},{x*1.12f,-330+5*std::sin(x),-5+6*std::sin(x)}},2.6f,4);
        }
    }
    return m;
}

Mesh weatherbird(bool wool) {
    Mesh m;
    if (wool) {
        for (int i=0;i<3;++i) {
            float f=float(i);
            m.put(move({93,709+17*f,0})*rz(.17f-.13f*f)).with({i==1 ? 0xD42A21u : 0xF04726u,.89f,0,weave})
                .lathe({{54,-11},{68,-8},{73,1},{66,11},{55,12}},24);
        }
        return m;
    }
    constexpr Paint green{0x7EB7A0,.36f,.45f}, oxide{0x4F8274,.41f,.49f}, gold{0xDFAB59,.29f,.76f};
    m.with(oxide).lathe({{0,482},{64,482},{66,489},{39,499},{26,513},{14,518},{12,571},{0,571}},18);
    m.with(gold).lathe({{28,503},{28,511},{20,513}},18);
    m.with(gold).tube({{-247,528,0},{243,528,0}},6,8);
    m.with(green).quad({-266,494,0},{-187,494,0},{-154,562,0},{-233,562,0});
    m.put(move({206,528,0})*rz(-kPi/2)).with(gold).lathe({{0,0},{30,0},{0,65}},5);
    m.put({});
    for (float s : {-1.f,1.f}) {
        m.with(oxide).tube({{s*36-19,530,0},{s*36-25,554,0},{s*34,600,0}},9,8);
        m.with(gold).tube({{s*36-34,528,0},{s*36+7,528,0}},6,6);
    }
    cast(m,green,{{562,4,1,1},{568,7,57,38},{595,4,107,60},{636,1,136,81},
        {671,-2,150,72},{701,4,131,54},{724,76,57,46},{753,98,47,41},
        {789,108,43,39},{810,111,31,32},{822,110,2,2}},24);
    // Scalloped crest, forked beak and wattles.
    for (int j=0;j<5;++j) {
        float x = 67+18.f*j;
        cast(m,oxide,{{796,x,7,4},{819,x-3,17,10},{842,x-8,10,6},{852+9*std::sin(float(j)),x-14,1,1}},8);
    }
    m.put(move({143,784,0})*rz(-1.72f)).with(gold).lathe({{0,0},{18,0},{13,25},{0,48}},7);
    m.put({});
    for (float s : {-1.f,1.f}) {
        cast(m,oxide,{{724,151,2,2,12*s},{735,151,12,7,12*s},{768,143,7,5,11*s}},8);
        m.with(gold).tube({{125,792,27*s},{125,792,45*s}},9,10);
        m.with({0x232222}).tube({{125,792,44*s},{125,792,48*s}},5,8);
        for (int i=0;i<5;++i) {
            float f=float(i), z=(76-2*f)*s;
            cast(m,i%2 ? green : oxide,{{603+13*f,-92-8*f,2,1,z*.49f},{627+10*f,-38-8*f,67,12,z*.91f},
                {649+9*f,-15-7*f,76,15,z},{669+6*f,17-5*f,41,5,z*.87f}},12);
        }
        for (int i=0;i<4;++i) {
            float f=float(i), z=s*(13+10*f);
            m.with(i%2 ? green : oxide);
            V3 prev{}, rim{};
            for (int j=0;j<=14;++j) {
                float u=float(j)/14;
                V3 a{-97-(170-23*f)*u,656+(97+38*f)*std::sin(2.85f*u)-48*u,z*(1+.5f*u)};
                V3 b=a+V3{21*(1-2*u),-31-9*std::sin(kPi*u),s*6}*std::sin(kPi*u+.01f);
                if (j) m.quad(prev,a,b,rim);
                prev=a; rim=b;
            }
        }
    }
    return m;
}

Mesh sundry(Id id) {
    Mesh m;
    constexpr Paint bone{0xFFF2D7,.28f}, cobalt{0x244F7C,.24f}, brass{0xDDB468,.31f,.62f};
    if (id==LETTER_) {
        for (float s : {-1.f,1.f}) {
            m.put(rz(s*.12f)).with({0xF7E9CC}).box({s>0 ? 0.f : -63.f,-2,-43},{s>0 ? 63.f : 0.f,2,43});
            m.with({0xAD9071}).tube({{60*s,-2,41},{0,-3,-12}},1.4f,4);
        }
        m.with({0xAE3831}).box({-54,2,-37},{-35,3,-13});
        for (int i=0;i<4;++i) m.with({0x524B48}).box({-29,2,-6+7.f*i},{0,3,-4+7.f*i});
        m.put(rz(.12f));
        for (int i=0;i<4;++i) m.with({0x524B48}).box({0,2,-6+7.f*i},{26-4.f*i,3,-4+7.f*i});
    } else if (id==PARCEL_) {
        m.with({0xBE874F,.87f}).round({-99,-60,-70},{99,60,70},6,2);
        for (float s : {-1.f,1.f}) {
            m.with({0x966238}).tube({{s*101,56,-67},{s*101,1,0},{s*101,56,67}},2,4);
            m.with(bone).tube({{0,61,73*s},{0,-61,73*s},{0,-62,0}},3,5);
            m.tube({{s*101,61,0},{s*101,-61,0},{0,-62,0}},3,5);
            m.tube({{0,65,0},{s*22,80,9},{s*31,72,3},{s*18,66,-3},{0,65,0},{s*28,63,-26}},2,5);
        }
        m.tube({{-101,62,0},{101,62,0}},3,5).tube({{0,62,-73},{0,62,73}},3,5);
        m.put(move({51,62,34})*ry(.17f)).box({-28,0,-16},{28,2,16});
        for (int j=0;j<3;++j) m.with({0x4E4139}).box({-18,2,-8+6.f*j},{16,3,-6+6.f*j});
    } else if (id==APPLE_) {
        m.with({0xFFFFFF,.38f}).lathe({{0,-31},{15,-38},{26,-31},{40,-4},{42,13},{34,30},{20,37},{0,26}},14);
        m.with({0x62482A}).tube({{0,24,0},{6,50,1}},3,5);
        m.with({0x608037}).quad({5,43,1},{17,41,13},{41,50,1},{24,49,-8});
    } else if (id==CHINA_) {
        m.with(bone).lathe({{0,0},{46,0},{48,8},{74,12},{86,18},{84,21},{38,14},{0,13}},22);
        m.with(cobalt).lathe({{76,14},{86,18},{84,20}},22);
        m.with(bone).lathe({{0,14},{29,14},{32,21},{45,53},{47,74},{43,74},{39,52},{25,23},{0,22}},20);
        m.with(cobalt).lathe({{44,49},{47,58},{47,61}},20);
        m.with(brass).lathe({{47,71},{48,74},{43,75}},20);
        m.with(bone).tube({{43,62,0},{59,66,0},{68,55,0},{65,43,0},{37,29,0}},5,7);
    } else {
        V3 rim[]={{0,179,0},{157,56,0},{0,-240,0},{-157,56,0}};
        for (int j=0;j<4;++j) {
            auto a=rim[j], b=rim[(j+1)%4];
            m.with({j%2 ? 0xDB432Cu : 0xFFDF83u,.86f,0,weave}).quad(a,(a+b)*.5f+V3{0,0,-16},b,{0,56,26});
            m.with({0x775332}).tube({a,{0,56,30},b},3,5);
        }
        V3 a=rim[2];
        for (int j=1;j<=7;++j) {
            float f=float(j);
            V3 b{45*std::sin(f),-240-46*f,-14*f};
            m.with(bone).tube({a,b},2,4);
            for (float s : {-1.f,1.f}) m.with(j%2 ? cobalt : bone).quad(b,b+V3{s*38,17,9},b+V3{s*34,-14,3},b+V3{0,-6,0});
            a=b;
        }
    }
    return m;
}
