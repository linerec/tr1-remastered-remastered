// Part of city_gl.cpp: the fog as a body of air (city_fog_shaders.h). fog_draw() after everything of the picture stands in it.
struct Fogged {
    GLuint light[2] = {}, far_ = 0, fb[2] = {}, smoke = 0, p_march = 0, p_calm = 0, p_lay = 0;
    int w = 0, h = 0;
    bool asked = false, ok = false;
} fogged;
// Billows within billows in a box of 64 points a side, whose edges meet.
void smoke_made() {
    enum { N = 64 };
    const auto scatter = [](int x, int y, int z, int s) {
        uint32_t n = uint32_t(x) * 374761393u ^ uint32_t(y) * 668265263u ^ uint32_t(z) * 2147483647u ^ uint32_t(s) * 1274126177u;
        n ^= n >> 13; n *= 1274126177u; n ^= n >> 16; n *= 2246822519u; n ^= n >> 15;
        return float(n & 0xFFFFu) / 65535.f;
    };
    const auto billow = [&](std::vector<float>& to, int f, float weight, int seed) {
        std::vector<float> g(size_t(f) * f * f);
        for (int z = 0; z < f; ++z) for (int y = 0; y < f; ++y) for (int x = 0; x < f; ++x) g[size_t(z * f + y) * f + x] = scatter(x, y, z, seed);
        int lo[N], hi[N]; float k[N];
        for (int i = 0; i < N; ++i) {
            const float t = (float(i) + .5f) * float(f) / N; const int a = int(t); const float r = t - float(a);
            lo[i] = a % f; hi[i] = (a + 1) % f; k[i] = r * r * r * (r * (r * 6 - 15) + 10);
        }
        const auto at = [&](int x, int y, int z) { return g[size_t(z * f + y) * f + x]; };
        for (int z = 0; z < N; ++z) for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) {
            const auto row = [&](int j, int l) { const float a = at(lo[x], j, l), b = at(hi[x], j, l); return a + (b - a) * k[x]; };
            const float a = row(lo[y], lo[z]), b = row(hi[y], lo[z]), c = row(lo[y], hi[z]), d = row(hi[y], hi[z]), e = a + (b - a) * k[y], h = c + (d - c) * k[y];
            to[size_t(z * N + y) * N + x] += weight * (e + (h - e) * k[z]);
        }
    };
    std::vector<float> r(size_t(N) * N * N), g(r.size());
    billow(r, 4, .50f, 1); billow(r, 8, .27f, 2); billow(r, 16, .15f, 3); billow(r, 32, .08f, 4);
    billow(g, 5, .52f, 5); billow(g, 11, .28f, 6); billow(g, 23, .20f, 7);
    std::vector<uint8_t> px(r.size() * 2);
    // As many thin places as thick ones, the middle in the middle.
    const auto spread = [&](std::vector<float>& v, int c) {
        std::vector<float> s = v;
        std::sort(s.begin(), s.end());
        const float lo = s[s.size() / 40], hi = s[s.size() - s.size() / 40];
        for (size_t i = 0; i < v.size(); ++i) px[i * 2 + size_t(c)] = uint8_t((std::min)(255.f, (std::max)(0.f, (v[i] - lo) / (hi - lo) * 255.f)));
    };
    spread(r, 0); spread(g, 1);
    gl.CreateTextures(0x806F, 1, &fogged.smoke);
    gl.TextureStorage3D(fogged.smoke, 5, 0x822B, N, N, N);
    gl.TextureSubImage3D(fogged.smoke, 0, 0, 0, 0, N, N, N, 0x8227, 0x1401, px.data());
    gl.GenerateTextureMipmap(fogged.smoke);
    gl.TextureParameteri(fogged.smoke, 0x2801, 0x2703); gl.TextureParameteri(fogged.smoke, 0x2800, 0x2601);
    for (GLenum e : {0x2802u, 0x2803u, 0x8072u}) gl.TextureParameteri(fogged.smoke, e, 0x2901);
}
bool fog_there(int w, int h) {
    Fogged& f = fogged;
    if (!f.asked) {
        using namespace glsl;
        f.asked = true;
        const GLuint v = shader(0x8B31, {head, fog_vs}, "city fog");
        program(f.p_march, {v, shader(0x8B30, {head, fog_fs}, "city fog")}, "city fog");
        program(f.p_calm, {v, shader(0x8B30, {head, fog_calm_fs}, "city fog, calmed")}, "city fog, calmed");
        program(f.p_lay, {v, shader(0x8B30, {head, fog_lay_fs}, "city fog, laid over")}, "city fog, laid over");
        f.ok = made.settle({&f.p_march, &f.p_calm, &f.p_lay}) && f.p_march && f.p_calm && f.p_lay;
        if (f.ok) smoke_made();
        else log("city: the fog as a body of air does not compile on this card; it is a colour with the distance instead");
    }
    if (!f.ok) return false;
    if (f.w != w || f.h != h) {
        gl.DeleteTextures(2, f.light); gl.DeleteTextures(1, &f.far_); gl.DeleteFramebuffers(2, f.fb);
        gl.CreateTextures(TEX2D, 2, f.light); gl.CreateTextures(TEX2D, 1, &f.far_);
        for (GLuint t : f.light) gl.TextureStorage2D(t, 1, 0x881A, w, h);
        gl.TextureStorage2D(f.far_, 1, 0x822E, w, h);
        for (GLuint t : {f.light[0], f.light[1], f.far_}) {
            gl.TextureParameteri(t, 0x2801, 0x2600); gl.TextureParameteri(t, 0x2800, 0x2600);
            for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(t, e, 0x812F);
        }
        gl.CreateFramebuffers(2, f.fb);
        gl.NamedFramebufferTexture(f.fb[0], 0x8CE0, f.light[0], 0); gl.NamedFramebufferTexture(f.fb[0], 0x8CE1, f.far_, 0);
        const GLenum both[2] = {0x8CE0, 0x8CE1};
        gl.NamedFramebufferDrawBuffers(f.fb[0], 2, both);
        gl.NamedFramebufferTexture(f.fb[1], 0x8CE0, f.light[1], 0);
        f.w = w; f.h = h;
        if (gl.CheckNamedFramebufferStatus(f.fb[0], FBO) != 0x8CD5 || gl.CheckNamedFramebufferStatus(f.fb[1], FBO) != 0x8CD5) { f.ok = false; return false; }
    }
    return true;
}
#include "sea_giant.inl"
bool fog_able() { return fogged.ok || !fogged.asked; }
// After draw() of the same picture, when all of it is there. lay: over the picture at once; else whoever finishes it asks for the two textures.
bool fog_draw(const View& v, bool lay, unsigned out[2]) {
    if (!st.ok || st.film || !v.vapour.on || v.vapour.thick < .004f && v.vapour.creep < .01f || under_town || v.under) return false;
    Keep keep;
    const int W = keep.view[2], H = keep.view[3];
    if (W < 16 || H < 16) return false;
    // A small picture is enough for something so soft: some 540 lines, fewer when the governor asks.
    const int lines = v.quality >= 3 && v.give < 2 ? 540 : v.quality >= 2 && v.give < 3 ? 432 : 320, k = (std::max)(1, (H + lines / 2) / lines);
    if (!fog_there((W + k - 1) / k, (H + k - 1) / k)) return false;
    const bool cut = gl.IsEnabled(SCISSOR) != 0;
    if (cut) gl.Disable(SCISSOR);
    if (!st.was_there || st.was_w != W || st.was_h != H) {
        double cam[3] = {v.rows[3] - st.origin[0], st.origin[1] - v.rows[7], v.rows[11] - st.origin[2]};
        FrameBlock b = {};
        for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) b.row[i][j] = v.rows[4 * i + j];
        memcpy(b.proj, v.proj, sizeof b.proj);
        keep_picture(GLuint(keep.fb), keep.view, b, cam);
        if (!st.was_there) return false;
    } else gl.BlitNamedFramebuffer(GLuint(keep.fb), st.was_fb[1], keep.view[0], keep.view[1], keep.view[0] + W, keep.view[1] + H, 0, 0, W, H, 0x100, 0x2600);
    bind_all();
    const auto unit = [](GLuint n, GLuint t) { gl.BindTextureUnit(n, t); gl.BindSampler(n, 0); };
    unit(82, st.was[1]); unit(86, fogged.smoke); unit(51, st.shadow);
    if (st.over) unit(69, st.over);
    const bool field = bounce_wanted(v) && !st.asleep;
    if (field) bounce_bind();
    gl.Disable(DEPTH); gl.Disable(CULL); gl.Disable(BLEND); gl.Disable(STENCIL);
    gl.DepthMask(0); gl.ColorMask(1, 1, 1, 1);
    gl.BindVertexArray(st.vao[2]);
    gl.Viewport(0, 0, fogged.w, fogged.h);
    const float how[4] = {v.quality >= 3 && v.give < 2 ? 30.f : v.quality >= 2 && v.give < 3 ? 22.f : 15.f, float(k), field ? 1.f : 0.f, st.over_there ? 1.f : 0.f};
    gl.ProgramUniform4fv(fogged.p_march, 0, 1, how);
    gl.BindFramebuffer(FBO, fogged.fb[0]);
    gl.UseProgram(fogged.p_march);
    gl.DrawArraysInstanced(TRIS, 0, 3, 1);
    unit(87, fogged.light[0]); unit(88, fogged.far_);
    gl.BindFramebuffer(FBO, fogged.fb[1]);
    gl.UseProgram(fogged.p_calm);
    gl.DrawArraysInstanced(TRIS, 0, 3, 1);
    unit(87, fogged.light[1]);
    GLuint made_ = fogged.light[1];
    if (giant_draw(v, k)) { made_ = fogged.light[0]; unit(87, made_); }
    if (lay) {
        gl.BindFramebuffer(FBO, GLuint(keep.fb));
        gl.Viewport(keep.view[0], keep.view[1], keep.view[2], keep.view[3]);
        gl.ColorMask(1, 1, 1, 0);
        gl.Enable(BLEND);
        gl.BlendFuncSeparate(1, 0x0302, 0, 1);
        gl.UseProgram(fogged.p_lay);
        gl.DrawArraysInstanced(TRIS, 0, 3, 1);
    }
    if (out) { out[0] = made_; out[1] = fogged.far_; }
    return true;
}
