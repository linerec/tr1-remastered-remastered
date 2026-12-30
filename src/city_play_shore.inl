// SBAY sockets are in the same frame as the spout, axle and brass cases.
// Registered once. Town::around and the normal action-key arbitration do the rest.
struct ShorePoint { float x, y, z, c, s; uint32_t kind; };
static_assert(sizeof(ShorePoint)==24, "SBAY");
enum ShoreKind { WashFeet, WindDrum, LogCase, DrainCache, SeaBell };

void shore_places(const File& f) {
    size_t n = 0;
    auto p = f.get<ShorePoint>("SBAY",n);
    for (size_t j=0;j<n;++j) {
        const auto& r=p[j];
        if (r.kind>SeaBell) continue;
        Place q{Seaside,{r.x,r.y,r.z},r.c,r.s,mix(uint32_t(j)+1953u)};
        q.row=int(r.kind);
        q.had=true; // Leave the secrets to the player. No generic street calls.
        q.contact=-10000;
        town.add(q);
    }
}

bool ebb() { return tide::printed(tide::now())<.9f; }
Words shore_hint(const Place& q) {
    switch(q.row) {
    case WashFeet: return {L"Wash feet",L"\ubc1c \uc53b\uae30"};
    case WindDrum: return {L"Turn the winch",L"\ub3c4\ub974\ub798 \ub3cc\ub9ac\uae30"};
    case LogCase: return {L"Unroll the chart",L"\ud574\ub3c4 \ud3bc\uce58\uae30"};
    case DrainCache: return {L"Look under the loose brick",L"\ub290\uc2a8\ud55c \ubcbd\ub3cc \ubc11 \ubcf4\uae30"};
    default: return {L"Ring the buoy",L"\ubd80\ud45c \uc885 \uc6b8\ub9ac\uae30"};
    }
}

void use_shore(Place& q) {
    q.contact=g.tick;
    switch (q.row) {
    case WashFeet: sound("step_puddle",q.p,.45f); break;
    case WindDrum: sound("clank",q.p,.55f,.81f); break;
    case LogCase:
        sound("hit_wood",q.p,.42f);
        say({L"Kingsmere Roads, 1953. A pencilled cross at the old outfall, north of the bathing flags.",
             L"\ud0b9\uc2a4\ubbf8\uc5b4 \uc815\ubc15\uc9c0, 1953\ub144. \uc218\uc601 \uae43\ubc1c \ubd81\ucabd \uc61b \ubc30\uc218\uad6c\uc5d0 \uc5f0\ud544\ub85c \ud45c\uc2dc\ud574 \ub1a8\uc5b4."},171);
        break;
    case DrainCache:
        if (ebb()) {
            sound("bell_cycle",q.p,.33f,1.19f);
            say({L"A silver sixpence in a tobacco tin. The last ferry fare, 1953.",
                 L"\ub2f4\ubc43\uac11 \uc18d\uc5d0 \uc740\ud654 \uc5ec\uc12f \ud39c\uc2a4. 1953\ub144 \ub9c8\uc9c0\ub9c9 \ubc43\uc0af."},148);
        } else {
            sound("hit_water",q.p);
            say({L"Water behind it. Try again at low tide.",
                 L"\ub4a4\uc5d0 \ubb3c\uc774 \ucc28 \uc788\uc5b4. \uc378\ubb3c \ub54c \ub2e4\uc2dc \uc640\uc57c\uaca0\uc5b4."});
        }
        break;
    case SeaBell: sound("bell_pub",q.p,.71f,.72f); break;
    }
}

void shore_draw(Place& q,const V3& d) {
    if (q.contact>g.tick) q.contact=-10000;
    int t=g.tick-q.contact;
    if (q.row==SeaBell) {
        // Swimming occupies the action key. Bumping the buoy rings it too.
        if (span(d)<sq(447) && d.y>-1430 && d.y<100) {
            if (q.tread<0 && t>36) use_shore(q);
            q.tread=1;
        } else if (span(d)>sq(780)) q.tread=-1;
    } else if (q.row==WashFeet && t<109) {
        if (t%18==5) sound("hit_water",q.p,.22f,1.14f);
        // Gravity from the spout. The tail continues down after the valve shuts.
        for (int j=0;j<16;++j) {
            float dt=(float(j)+float(t%3)/3.f)*.023f;
            float age=float(t)-30*dt;
            if (age<0 || age>96) continue;
            float y=4.905f*M*dt*dt;
            bead(q.at(2*std::sin(age*3),-y,8*dt),8+dt*6,0xb9dfed,.12f);
            if (t>10 && j<8) {
                float a=.7854f*float(j), w=float((t+j*3)%7)/7;
                bead(q.at(68*w*std::sin(a),-266+113*w*(1-w),68*w*std::cos(a)),5,0xb4d8df,.21f);
            }
        }
    } else if (q.row==WindDrum) {
        float u=(std::min)(1.f,float(t)/54.f);
        float a=4*pi*u*u*(3-2*u);
        const auto rot=face(q)*rz(a);
        put(BOX,q.at(64*std::cos(a),64*std::sin(a),0),rot*scale(151.f,21.f,24.f),0x693f25);
        put(BOX,q.at(130*std::cos(a),130*std::sin(a),49),rot*scale(24.f,24.f,109.f),0x413529);
        if (t<54 && t%6==3) sound("clank",q.p,.31f,1.16f);
    } else if (q.row==DrainCache && ebb()) {
        bead(q.at(0,14,4),12,0xebe2ce,.32f);
        if (t<12) shine(q.p,265,.22f);
    } else if (q.row==LogCase && t<20) shine(q.p,309,.22f);
}
