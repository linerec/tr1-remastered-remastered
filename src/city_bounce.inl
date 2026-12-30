// The town from above and the two boxes of points round the camera (city_bounce_shaders.h). Part of city_gl.cpp.
constexpr int kBox[3] = {96, 24, 96};
int plan_side() { return st.file.size > 512 ? 4096 : 2048; }           // half a metre and a bit: a lane is five of them wide
constexpr float kApart[2] = {512.f, 2048.f};
bool bounce_wanted(const View& v) { return !st.film && !v.only && !v.under && v.bounce && v.quality >= 2 && !(card::trial & 256) && st.p_plan && st.p_feet && st.p_bounce; }

void bounce_make() {
    if (st.plan) return;
    gl.CreateTextures(TEX2D, 1, &st.plan);
    gl.TextureStorage2D(st.plan, 1, 0x8CAC, plan_side(), plan_side());
    gl.CreateTextures(ARRAY2D, 1, &st.front);
    gl.TextureStorage3D(st.front, 1, 0x8058, plan_side(), plan_side(), 3);
    for (GLuint t : {st.plan, st.front}) {
        gl.TextureParameteri(t, 0x2801, 0x2600); gl.TextureParameteri(t, 0x2800, 0x2600);
        for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(t, e, 0x812F);
    }
    gl.CreateFramebuffers(3, st.plan_fb);
    for (int i = 0; i < 3; ++i) gl.NamedFramebufferTextureLayer(st.plan_fb[i], 0x8CE0, st.front, 0, i);
    gl.NamedFramebufferTexture(st.plan_fb[0], 0x8D00, st.plan, 0);
    gl.CreateTextures(TEX3D, 6, st.bounce);
    for (GLuint t : st.bounce) {
        gl.TextureStorage3D(t, 1, 0x881A, kBox[0], kBox[1], kBox[2]);
        gl.TextureParameteri(t, 0x2801, 0x2601);
        for (GLenum e : {0x2802u, 0x2803u, 0x8072u}) gl.TextureParameteri(t, e, 0x2901);
    }
}
void bounce_bind() {
    const GLuint t[] = {st.plan, st.front, st.bounce[0], st.bounce[1], st.bounce[2], st.bounce[3], st.bounce[4], st.bounce[5]};
    for (int i = 0; i < 8; ++i) { gl.BindTextureUnit(GLuint(71 + i), t[i]); gl.BindSampler(GLuint(71 + i), 0); }
}
// Where the boxes are for this camera. They move by whole points, up and down by four at a time.
void bounce_place(const double* cam, FrameBlock& b) {
    for (int i = 0; i < 2; ++i) {
        const float s = kApart[i];
        st.box[i][0] = int(std::floor(cam[0] / s)) - kBox[0] / 2;
        st.box[i][1] = int(std::floor(cam[1] / s / 4)) * 4 - (i ? 6 : 8);
        st.box[i][2] = int(std::floor(cam[2] / s)) - kBox[2] / 2;
        for (int k = 0; k < 3; ++k) b.probe[i][k] = (float(st.box[i][k]) + kBox[k] * .5f) * s;
        b.probe[i][3] = s;
    }
}
template <class Names> void plan_draw(const double* cam, const FrameBlock& b, const Names& name_chunks, const std::vector<Cmd>& ground) {
    const float side = float(st.file.size) * 1024.f;
    const float above[3][4] = {{1, 0, 0, 40000.f}, {0, 0, 1, 0}, {0, 1, 0, 0}}, at[4] = {float(side / 2 - cam[0]), float(-cam[1]), float(side / 2 - cam[2]), side / 2};
    gl.NamedBufferSubData(st.frame, offsetof(FrameBlock, light), sizeof above, above);
    Planes all = {};
    for (auto& p : all.p) p[3] = 1.f;
    const float one = 1.f, none[4] = {};
    for (GLuint f : st.plan_fb) gl.ClearNamedFramebufferfv(f, 0x1800, 0, none);
    gl.ClearNamedFramebufferfv(st.plan_fb[0], 0x1801, 0, &one);
    GLint paint[4];
    gl.GetIntegerv(0x0C23, paint);
    gl.ColorMask(1, 1, 1, 1);
    gl.Viewport(0, 0, plan_side(), plan_side());
    gl.Disable(CULL);
    gl.BindFramebuffer(FBO, st.plan_fb[0]);
    gl.ProgramUniform4fv(st.p_plan, gl.GetUniformLocation(st.p_plan, "uCast"), 1, at);
    name_chunks(all);
    gl.UseProgram(st.p_plan);
    gl.BindVertexArray(st.vao[2]);
    gl.BindBuffer(INDIRECT, st.chunkcmd);
    gl.MultiDrawElementsIndirect(TRIS, U32, nullptr, GLsizei(ground.size()), sizeof(Cmd));
    hillside::from_above();
    gl.Disable(DEPTH);
    gl.BindTextureUnit(71, st.plan); gl.BindSampler(71, 0);
    gl.UseProgram(st.p_feet);
    for (int i = 0; i < 2; ++i) {
        gl.BindFramebuffer(FBO, st.plan_fb[i + 1]);
        gl.ProgramUniform1i(st.p_feet, 0, i);
        gl.DrawArraysInstanced(TRIS, 0, 6, GLsizei(st.facades_n));
    }
    gl.Enable(DEPTH);
    gl.NamedBufferSubData(st.frame, offsetof(FrameBlock, light), sizeof b.light, b.light);
    gl.ColorMask(GLboolean(paint[0]), GLboolean(paint[1]), GLboolean(paint[2]), GLboolean(paint[3]));
    st.plan_there = true;
}
void bounce_step(const View& v, const FrameBlock& frame) {
    // Any turning will do that is another one each time; a turn's rays are the same for all points, so that neighbours agree.
    const unsigned turn = unsigned(st.bounces++);
    const auto part = [&](double k) { const double x = (turn + 1) * k; return x - std::floor(x); };
    const double u = part(.8191725134), w = part(.6710436067) * 6.283185307, x = part(.5497004779) * 6.283185307;
    const float q[4] = {float(std::sqrt(1 - u) * std::sin(w)), float(std::sqrt(1 - u) * std::cos(w)), float(std::sqrt(u) * std::sin(x)), float(std::sqrt(u) * std::cos(x))};
    float m[3][4] = {{1 - 2 * (q[1] * q[1] + q[2] * q[2]), 2 * (q[0] * q[1] - q[2] * q[3]), 2 * (q[0] * q[2] + q[1] * q[3]), 0},
                     {2 * (q[0] * q[1] + q[2] * q[3]), 1 - 2 * (q[0] * q[0] + q[2] * q[2]), 2 * (q[1] * q[2] - q[0] * q[3]), 0},
                     {2 * (q[0] * q[2] - q[1] * q[3]), 2 * (q[1] * q[2] + q[0] * q[3]), 1 - 2 * (q[0] * q[0] + q[1] * q[1]), 0}};
    // Another hour all at once (a scene, a cheat): what the points knew is no longer so.
    const float now[4] = {frame.hour[0], v.amber, frame.hour[2], v.rain+v.snow};
    bool other = false;
    for (int k = 0; k < 4; ++k) { other = other || std::fabs(now[k] - st.box_hour[k]) > .12f; st.box_hour[k] = now[k]; }
    if (other) st.box_there[0] = st.box_there[1] = false;
    gl.UseProgram(st.p_bounce);
    for (int i = 1; i >= 0; --i) {                              // the wide one first: the near one's rays end in it
        if (st.box_there[i] && int(turn & 1) == i && !memcmp(st.box_was[i], st.box[i], sizeof st.box[i])) continue;       // by turns, unless it has moved
        const int at[4] = {st.box[i][0], st.box[i][1], st.box[i][2], int(turn >> 1 & 0xFFFF)};
        const int was[4] = {st.box_was[i][0], st.box_was[i][1], st.box_was[i][2], st.box_there[i] ? 0 : 1};
        const int how[4] = {frame.disc[3] > 0 ? (i ? 18 : 22) : (i ? 24 : 28), 64, i ? 20 : 12, 0};
        m[0][3] = kApart[i]; m[1][3] = i ? .18f : .16f;
        gl.ProgramUniform4iv(st.p_bounce, 0, 1, at);
        gl.ProgramUniform4iv(st.p_bounce, 1, 1, was);
        gl.ProgramUniform4fv(st.p_bounce, 2, 3, m[0]);
        gl.ProgramUniform4iv(st.p_bounce, 5, 1, how);
        for (int k = 0; k < 3; ++k) gl.BindImageTexture(GLuint(k), st.bounce[i * 3 + k], 0, 1, 0, 0x88BA, 0x881A);
        gl.DispatchCompute(GLuint(kBox[0] / 8), GLuint(kBox[1] / 4), GLuint(kBox[2] / 8));
        gl.MemoryBarrier(0x20 | 0x8);
        memcpy(st.box_was[i], st.box[i], sizeof st.box[i]);
        st.box_there[i] = true;
    }
}
// The picture as it stands now, half as large, and its depth: the wet streets of the next one look into it.
void keep_picture(GLuint from, const GLint* view, const FrameBlock& b, const double* cam, bool depth_only=false) {
    const int w = view[2], h = view[3];
    if (st.was_never || w < 16 || h < 16) return;
    if (st.was_w != w || st.was_h != h || st.was_of != GLint(from)) {
        gl.DeleteTextures(2, st.was); gl.DeleteFramebuffers(2, st.was_fb);
        GLint bits = 0, more = 0, kind = 0;
        const GLenum at = from ? 0x8D00 : 0x1801;
        gl.GetNamedFramebufferAttachmentParameteriv(from, at, 0x8216, &bits);
        gl.GetNamedFramebufferAttachmentParameteriv(from, at, 0x8217, &more);
        gl.GetNamedFramebufferAttachmentParameteriv(from, at, 0x8211, &kind);
        const GLenum format = bits == 32 && kind == 0x1406 ? (more ? 0x8CAD : 0x8CAC) : bits == 24 ? (more ? 0x88F0 : 0x81A6) : bits == 16 ? 0x81A5 : 0;
        for (int e = 0; e < 16 && gl.GetError(); ++e) {}
        gl.CreateTextures(TEX2D, 2, st.was);
        int mips = 1;
        while (mips < 8 && (h / 2 >> mips) > 8) ++mips;
        gl.TextureStorage2D(st.was[0], mips, 0x8C43, w / 2, h / 2);
        if (format) gl.TextureStorage2D(st.was[1], 1, format, w, h);
        gl.TextureParameteri(st.was[0], 0x2801, 0x2703);
        gl.TextureParameteri(st.was[1], 0x2801, 0x2600); gl.TextureParameteri(st.was[1], 0x2800, 0x2600);
        for (GLuint t : st.was) for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(t, e, 0x812F);
        gl.CreateFramebuffers(2, st.was_fb);
        gl.NamedFramebufferTexture(st.was_fb[0], 0x8CE0, st.was[0], 0);
        gl.NamedFramebufferTexture(st.was_fb[1], more ? 0x821A : 0x8D00, st.was[1], 0);
        gl.NamedFramebufferDrawBuffer(st.was_fb[1], 0);
        const bool good = format && gl.CheckNamedFramebufferStatus(st.was_fb[0], FBO) == 0x8CD5 && gl.CheckNamedFramebufferStatus(st.was_fb[1], FBO) == 0x8CD5 && !gl.GetError();
        log("city: wet streets mirror the picture: %d x %d, depth of %d bits%s", w, h, bits, good ? "" : "; that cannot be copied here, so they mirror the plan of the town alone");
        st.was_w = w; st.was_h = h; st.was_of = GLint(from); st.was_never = !good;
        if (!good) return;
    }
    const GLboolean cut = gl.IsEnabled(SCISSOR);
    if (cut) gl.Disable(SCISSOR);
    if(!depth_only) gl.BlitNamedFramebuffer(from, st.was_fb[0], view[0], view[1], view[0] + w, view[1] + h, 0, 0, w / 2, h / 2, 0x4000, 0x2601);
    gl.BlitNamedFramebuffer(from, st.was_fb[1], view[0], view[1], view[0] + w, view[1] + h, 0, 0, w, h, 0x100, 0x2600);
    if (cut) gl.Enable(SCISSOR);
    if(depth_only) return; // GUNS
    gl.GenerateTextureMipmap(st.was[0]);
    memcpy(st.was_row, b.row, sizeof st.was_row); memcpy(st.was_proj, b.proj, sizeof st.was_proj); memcpy(st.was_cam, cam, sizeof st.was_cam);
    st.was_there = true;
}
