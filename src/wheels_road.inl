// JOY wheels. The moving decks the drivers can reach go into the
// same list as a broken-down van. Do not close a lane for a lift in a yard.
#ifdef WITH_RIDES
void see_decks(const toys::Berth* b, int n) {
    for (int i = 0; i < n; ++i) {
        const auto& a = b[i];
        bool road = false;
        const float across = a.hw + 90, along = a.hd + 90;
        for (float d : {-along,0.f,along}) for (float w : {-across,0.f,across}) {
            const int s = t.net.lies(a.x+d*a.fx+w*a.fz, a.z+d*a.fz-w*a.fx);
            if (s >= 0 && (s & 8)) road = true;
        }
        if (!road) continue;
        traffic::Obstacle o = {};
        o.x = a.x; o.z = a.z; o.yaw = atan2f(a.fx,a.fz);
        o.half = a.hw; o.front = o.rear = a.hd;
        o.id = 0xea000000u + unsigned(i);
        t.seen.push_back(o);
    }
}
#endif

// On a camber the roll of the body is independent of the travel of
// each spring. The parts are already in world space on the render thread.
float tyre_height(float sole, float road) {
    return fabsf(road-sole) < 110 ? traffic::clampf(road-sole,-74,74) : 0;
}
void set_tyres(std::vector<Moving>& out, size_t start) {
    if (out.size() <= start+1) return;
    struct Part { uint32_t kind, mesh, role; float at[3], open; uint32_t pad; };
    static_assert(sizeof(Part)==32, "CARP");
    size_t n = 0;
    const auto* parts = static_cast<const Part*>(section("CARP",n));
    static const Part* last = nullptr;
    static float radius[65536] = {};
    if (parts != last) {
        last = parts;
        std::fill_n(radius,65536,0.f);
        for (size_t i = 0; i < n/sizeof(Part); ++i)
            if (parts[i].role >= 10 && parts[i].mesh < 65536) radius[parts[i].mesh] = parts[i].at[1];
    }
    for (size_t j = start; j < out.size(); ++j) {
        auto& m = out[j];
        if (m.mesh >= 65536 || radius[m.mesh] <= 0 || m.p[2] < 0) continue;
        Ground g;
        const float sole = m.p[1] - radius[m.mesh];
        if (ground(m.p[0]+kX0,kY0-sole-80,m.p[2]+kZ0,g) && !g.water)
            m.p[1] += tyre_height(sole,g.height);
    }
}

