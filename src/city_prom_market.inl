// Called from market::draw. Fixture positions never depend on a THNG
// address. Only the door leaf and its live obstruction change with the day.
struct ClosedLeaves {
    Post row[40];
    unsigned count = 0;
} shut;
void parade(const city::File& file, const city::View& v, const float* eye, const double* o,
            std::vector<city::Moving>& list, std::vector<Post>& selling, ClosedLeaves& leaves) {
    if (eye[0] < 235*1024.f || eye[2] > 190*1024.f) return;
    size_t count = 0;
    const auto* rows = file.get<prom::Fixture>("PRMD",count);
    if (!rows) return;
    const bool summer = v.day >= 105 && v.day < 274;
    const bool fair = v.rain < .14f && v.hour >= 8.5f && v.hour < 19.25f;
    const unsigned lights = prom::lamps.load();
    constexpr float pi = 3.14159265f;
    for (size_t i = 0; i < count; ++i) {
        const auto& a = rows[i];
        const float dx = a.x-eye[0], dz = a.z-eye[2], d2 = (dx*dx+dz*dz)/(kM*kM);
        if (d2 > 220.f*220 || !a.mesh) continue;
        const float s = std::sin(a.angle), c = std::cos(a.angle);
        city::Moving m = {};
        m.scale = 1; m.tint = 0xffffffffu; m.seed = 0x50524f4du;
        m.p[0] = a.x; m.p[1] = a.y; m.p[2] = a.z;
        const float h = -.5f*a.angle;
        m.q[1] = std::sin(h); m.q[3] = std::cos(h);
        if (a.kind == prom::Hut) {
            const bool swim = a.number == 37 && v.hour >= 7.75f && v.hour < 9.75f;
            const bool october = a.number == 9 && v.day >= 273 && v.day <= 303 &&
                almanac::date(v.day).weekday >= 5 && v.hour >= 13.5f && v.hour < 16.f;
            const bool open = swim || october || (fair && summer && ((a.number+unsigned(v.day/2))&1u));
            m.mesh = open ? a.other : a.mesh;
            list.push_back(m);
            if (!open && d2 < 14*14 && leaves.count < 40)
                leaves.row[leaves.count++] = {float(a.x + o[0] + 1.325f*kM*s),float(o[1] - a.y),
                    float(a.z + o[2] - 1.325f*kM*c),s,-c,0,Nobody};
        } else if (a.kind == prom::Floral && d2 < 105*105) {
            // Both hands rotate in the plane of the bank. Y(-facade) X(slope) Y(time).
            const float t = -.5f*std::atan(.302f);
            for (int j = 0; j < 2; ++j) {
                const float r = j ? v.hour*pi/12 : std::floor(v.hour*60+.0001f)*pi/60; // JOY keep
                m.mesh = j ? a.other : a.mesh;
                m.p[1] = a.y + (j ? 1.19f : 1.269f)*kM;
                m.q[0] = std::sin(t)*std::cos(h-r); m.q[2] = std::sin(t)*std::sin(r-h);
                m.q[1] = std::cos(t)*std::sin(h+r); m.q[3] = std::cos(t)*std::cos(h+r);
                list.push_back(m);
            }
        } else if (a.kind == prom::Ices) {
            if (v.hour < 9 || v.hour >= (summer ? 20.f : 16.5f) || v.rain > .72f) {
                m.mesh = a.mesh; list.push_back(m); continue;
            }
            if (d2 > 55*55) continue;
            const float x = a.x + s*.338f*kM, z = a.z - c*.338f*kM;
            if (d2 < 12*12)
                selling.push_back({float(x+o[0]),float(o[1]-a.y),float(z+o[2]),s,-c,77,Nobody});
            if (city::people_ready()) {
                city::Person e = {};
                e.look = uint16_t(city::people_look("woman",1962));
                e.now.p[0] = x; e.now.p[1] = a.y; e.now.p[2] = z;
                e.now.yaw = std::atan2(s,-c);
                e.now.act = e.before = city::ActCounter;
                e.now.since = float(v.seconds); e.was = e.now;
                e.outfit = summer ? 2 : 1;
                st.folk.push_back(e);
            }
        } else if (a.kind == prom::Beacon && d2 < 120*120) {
            if (std::fmod(v.seconds,1.) < .51) { m.mesh = a.mesh; list.push_back(m); }
        } else if (a.kind == prom::Signal && d2 < 133*133) {
            const unsigned aspect = lights & 3u;
            const bool flash = (lights & 16u) && std::fmod(v.seconds,.5) < .25;
            const bool on = a.number == 0 ? aspect <= 1 : a.number == 1 ? aspect == 3 || aspect == 1 :
                a.number == 2 ? aspect == 2 : a.number == 3 ? !(lights & 20u) :
                a.number == 4 ? flash || (lights & 4u) : (lights & 8u) != 0;
            if (on) { m.mesh = a.mesh; list.push_back(m); }
        }
    }
}
bool hit_leaf(float& x, float y, float& z, float radius) {
    bool hit = false;
    for (unsigned i=0; i<shut.count; ++i) {
        const Post& a = shut.row[i];
        if (a.y-y > 2.19f*kM || y-a.y > kM) continue;
        const float dx=x-a.x, dz=z-a.z;
        if (std::fabs(dx*a.fz-dz*a.fx) > .564f*kM+radius) continue;
        const float dist=dx*a.fx+dz*a.fz;
        if (std::fabs(dist) >= radius+.045f*kM) continue;
        const float move=std::copysign(radius+.045f*kM,dist)-dist;
        x+=move*a.fx; z+=move*a.fz; hit=true;
    }
    return hit;
}
