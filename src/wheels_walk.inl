// JOY wheels. A pair of steps back and forth is no progress. Give a
// neighbour time to pass, then try the other side with the existing planner.
struct Footing {
    uint32_t id = ~0u, tick = 0;
    float x = 0, z = 0, vx = 0, vz = 0, held = 0;
};
Footing footing[4000]; // Walkers::start caps the number of slots at 4000.

template<class Man> void face_path(Man& m, int me, uint32_t tick, float dt, float dx, float dz) {
    auto& f = footing[me];
    const float x = m.x - f.x, z = m.z - f.z;
    if (f.id != m.id || tick - f.tick > 4) f = {m.id, tick, m.x, m.z, m.vx, m.vz, 0};
    else if (x*x + z*z > .34f*M*.34f*M) { f.x = m.x; f.z = m.z; f.held = 0; }
    else f.held += dt;
    f.tick = tick;
    const float mix = dt / (.12f + dt);
    f.vx += mix * (m.vx - f.vx);
    f.vz += mix * (m.vz - f.vz);
    const bool giving = f.held > .65f && !m.crossing && m.over < 0 && m.fear <= 0;
    if (giving) {
        if (f.held > 1 && m.with < 0) m.stuck = (std::max)(m.stuck, f.held + 1.2f);
        // Keep looking down the way when shoulders jostle. Do not
        // turn through half a circle to take a backwards half step.
        if (dx*dx + dz*dz < .5f*M*.5f*M || f.held > 1.6f) return;
    } else {
        if (f.vx*f.vx + f.vz*f.vz < .24f*M*.24f*M) return;
        dx = f.vx; dz = f.vz;
    }
    const float turn = turn_to(m.yaw, atan2f(dx, dz)), rate = giving ? 1.6f : 6.f;
    if (fabsf(turn) > .045f) m.yaw += clampf(turn, -rate*dt, rate*dt);
}

template<class Man> bool give_way(const Man& m, int me, uint32_t tick) {
    const auto& f = footing[me];
    return f.tick == tick && f.id == m.id && f.held > .72f && m.fear <= 0 && !m.crossing && m.over < 0 &&
           f.vx*f.vx + f.vz*f.vz < .45f*M*.45f*M;
}

