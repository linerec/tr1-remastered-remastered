// Part of city_gl.cpp, before city_fog.inl's fog_draw(): the giant (sea_event.h) in the small picture of the fog.
struct GiantHere { GLuint program = 0, fb = 0, of = 0; bool asked = false, ok = false; } giant_;
// Into fogged.light[0], which is free by then; true: that is the fog from now on.
bool giant_draw(const View& v, int k) {
    if (!v.visit.on || !gl.ProgramUniform4iv) return false;
    GiantHere& g = giant_;
    if (!g.asked) {
        using namespace glsl;
        g.asked = true;
        program(g.program, {shader(0x8B31, {head, fog_vs}, "the giant"), shader(0x8B30, {head, giant_fs}, "the giant")}, "the giant");
        g.ok = made.settle({&g.program}) && g.program;
    }
    if (!g.ok) return false;
    if (g.of != fogged.light[0]) {
        if (!g.fb) gl.CreateFramebuffers(1, &g.fb);
        gl.NamedFramebufferTexture(g.fb, 0x8CE0, fogged.light[0], 0);
        g.of = fogged.light[0];
    }
    const seaevent::Place at{v.visit.x / 434.f, v.visit.z / 434.f, v.visit.out, v.visit.course};
    const seaevent::Giant it = seaevent::giant(v.visit.t, at);
    const seaevent::Weather w = seaevent::weather(v.visit.t, at);
    const double lens[3] = {(double(v.rows[3]) - st.origin[0]) / 434., (st.origin[1] - double(v.rows[7]) + 2560.) / 434., (double(v.rows[11]) - st.origin[2]) / 434.};
    const auto from = [&](const seaevent::P3& p, float r, float* to) {
        to[0] = float(double(p.x) - lens[0]); to[1] = float(double(p.y) - lens[1]); to[2] = float(double(p.z) - lens[2]); to[3] = r;
    };
    static float part[seaevent::kBones * 2][4]; float foot[seaevent::kLegs * 2][4], eye[2][4], sky[4] = {w.gloom, w.ebb, w.storm, w.flash > .4f ? 1.f : 0.f};
    for (int i = 0; i < seaevent::kBones; ++i) { from(it.bone[i].a, it.bone[i].ra, part[2 * i]); from(it.bone[i].b, it.bone[i].rb, part[2 * i + 1]); }
    for (int i = 0; i < seaevent::kLegs; ++i) { from(it.foot[i].at, it.foot[i].lifted, foot[i]); from(it.foot[i].knee, it.foot[i].since, foot[seaevent::kLegs + i]); }
    from(it.eye, it.eye_r, eye[0]);
    eye[1][0] = it.looks.x; eye[1][1] = it.looks.y; eye[1][2] = it.looks.z; eye[1][3] = it.lid;
    const float how[4] = {float(k), w.seen, w.flash, v.visit.t}, flash[4] = {w.flash_from.x, w.flash_from.y, w.flash_from.z, it.glow};
    const GLint many[4] = {seaevent::kBones, seaevent::kLegs, seaevent::kLegs * seaevent::kLegBones, seaevent::kLegs * seaevent::kLegBones + seaevent::kBody};
    gl.ProgramUniform4fv(g.program, 0, 1, how); gl.ProgramUniform4fv(g.program, 1, 1, flash);
    gl.ProgramUniform4fv(g.program, 2, 2, eye[0]); gl.ProgramUniform4iv(g.program, 4, 1, many);
    gl.ProgramUniform4fv(g.program, 5, seaevent::kLegs * 2, foot[0]); gl.ProgramUniform4fv(g.program, 17, 1, sky); gl.ProgramUniform4fv(g.program, 18, seaevent::kBones * 2, part[0]);
    gl.BindFramebuffer(FBO, g.fb);
    gl.UseProgram(g.program);
    gl.DrawArraysInstanced(TRIS, 0, 3, 1);
    return true;
}
