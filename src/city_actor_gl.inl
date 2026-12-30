// Included beside glow_of in city_gl.cpp. The town keeps its maps even while another set is in view.
bool actor_maps(float origin[4]) {
    if (!st.ok || !st.frames || st.only || st.film || !st.sky || !st.shadow) return false;
    for (int i = 0; i < 3; ++i) origin[i] = float(st.origin[i]);
    origin[3] = 0;
    gl.BindBufferBase(UBO, 8, st.frame);
    gl.BindTextureUnit(50, st.sky);
    gl.BindTextureUnit(51, st.shadow);
    for (GLuint i = 0; i < 6; ++i) if (st.bounce[i]) { gl.BindTextureUnit(73 + i, st.bounce[i]); gl.BindSampler(73 + i, 0); }
    gl.BindSampler(50, 0);
    gl.BindSampler(51, 0);
    return true;
}

void actor_lamps(const float at[3], float rows[8][4]) {
    const float x = float(at[0] - st.origin[0]), y = float(st.origin[1] - at[1]), z = float(at[2] - st.origin[2]);
    float dist[4] = {1e30f,1e30f,1e30f,1e30f};
    Lamp best[4] = {};
    const auto take = [&](const Lamp& a) {
        const float dx = x-a.x, dy = y-a.y, dz = z-a.z, d = dx*dx + dy*dy + dz*dz;
        if (d >= dist[3] || d >= a.reach*a.reach || a.power == 0) return;
        int i = 3;
        while (i && d < dist[i-1]) { dist[i] = dist[i-1]; best[i] = best[i-1]; --i; }
        dist[i] = d;
        best[i] = a;
    };
    size_t n = 0;
    const auto* list = st.file.get<Lamp>("LAMP", n);
    for (size_t i = 0; i < n; ++i) take(list[i]);
    for (const Lamp& a : st.lent) take(a);
    memcpy(rows, best, sizeof best);
}

bool by_her_feet(const float at[3]) {
    if (figure_there) for (int j : {10,16}) {
        const auto* p = figure_at[j];
        if (fabsf(p[0]-at[0]) < 420 && fabsf(p[1]-at[1]) < 320 && fabsf(p[2]-at[2]) < 420) return true;
    }
    return false;
}

void actor_feet(const View& v, const Soles* feet) {
    if (!st.ok || st.film) return;
    float rows[1+2*Soles::limit][4] = {};
    int n = 1;
    if (feet) {
        for (int i = 0; i < feet->count && i < Soles::limit; ++i) {
            const auto& pair = feet->end[i];
            // Her two feet already have their own places in Frame. Ignore her palette.
            if (figure_there && (std::hypot(pair[0][0]-figure_at[10][0], pair[0][2]-figure_at[10][2]) < 80.f ||
                                 std::hypot(pair[0][0]-figure_at[16][0], pair[0][2]-figure_at[16][2]) < 80.f)) continue;
            for (const auto& p : pair) {
                rows[n][0] = p[0]-v.rows[3];
                rows[n][1] = v.rows[7]-p[1];
                rows[n][2] = p[2]-v.rows[11];
                rows[0][0] += rows[n][0]; rows[0][1] += rows[n][2];
                ++n;
            }
        }
        if (n > 1) {
            rows[0][0] /= n-1; rows[0][1] /= n-1;
            for (int i = 1; i < n; ++i)
                rows[0][2] = (std::max)(rows[0][2], 360.f+(std::max)(fabsf(rows[i][0]-rows[0][0]),fabsf(rows[i][2]-rows[0][1])));
        }
        rows[0][3] = float(n);
    }
    static struct { GLuint q; GLint at; } slot[8] = {};
    int i = 0;
    for (GLuint q : {st.p_mesh, st.p_front, st.p_plain, st.p_dents, st.p_windows, st.p_special, st.p_leaves, st.p_settled}) {
        auto& u = slot[i++];
        if (!q) continue;
        if (!st.frames || u.q != q) { u.q = q; u.at = gl.GetUniformLocation(q,"uSoles[0]"); }
        if (u.at >= 0) gl.ProgramUniform4fv(q, u.at, n, rows[0]);
    }
}
