// See mist.h. The maps come from fit_x_mist.py. No work on the card in clear air.
#include "mist.h"
#include "mist_shaders.h"
#include "year_air.h"
#include "clouds.h"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <type_traits>
#include <vector>
#ifndef APIENTRY
#define APIENTRY __stdcall
#endif

namespace trmod { void log(const char*, ...); namespace mist {
bool on = true;
namespace {
std::atomic<uint64_t> test{0};
const char* const kFullVs = R"GLSL(#version 450 core
void main() { gl_Position = vec4(vec2(gl_VertexID & 1, gl_VertexID >> 1) * 4. - 1., 0., 1.); }
)GLSL";

struct Gl {
#define F(ret, name, ...) ret(APIENTRY* name)(__VA_ARGS__) = nullptr;
    F(void, CreateTextures, unsigned, int, unsigned*) F(void, TextureStorage2D, unsigned, int, unsigned, int, int)
    F(void, TextureSubImage2D, unsigned, int, int, int, int, int, unsigned, unsigned, const void*)
    F(void, TextureParameteri, unsigned, unsigned, int) F(void, GenerateTextureMipmap, unsigned) F(void, DeleteTextures, int, const unsigned*) F(void, BindTextureUnit, unsigned, unsigned) F(void, BindSampler, unsigned, unsigned)
    F(void, CreateFramebuffers, int, unsigned*) F(void, NamedFramebufferTexture, unsigned, unsigned, unsigned, int) F(void, DeleteFramebuffers, int, const unsigned*) F(void, BindFramebuffer, unsigned, unsigned)
    F(void, CreateVertexArrays, int, unsigned*) F(void, BindVertexArray, unsigned) F(void, DeleteVertexArrays, int, const unsigned*) F(void, DrawArraysInstanced, unsigned, int, int, int)
    F(void, Viewport, int, int, int, int) F(void, Enable, unsigned) F(void, Disable, unsigned) F(unsigned char, IsEnabled, unsigned) F(void, PixelStorei, unsigned, int)
    F(void, GetIntegerv, unsigned, int*) F(void, GetBooleanv, unsigned, unsigned char*) F(void, ColorMask, unsigned char, unsigned char, unsigned char, unsigned char) F(void, DepthMask, unsigned char)
    F(void, BlendFuncSeparate, unsigned, unsigned, unsigned, unsigned)
    F(unsigned, CreateShader, unsigned) F(void, ShaderSource, unsigned, int, const char* const*, const int*) F(void, CompileShader, unsigned) F(void, GetShaderiv, unsigned, unsigned, int*)
    F(void, GetShaderInfoLog, unsigned, int, int*, char*) F(unsigned, CreateProgram) F(void, AttachShader, unsigned, unsigned) F(void, LinkProgram, unsigned) F(void, GetProgramiv, unsigned, unsigned, int*)
    F(void, GetProgramInfoLog, unsigned, int, int*, char*) F(void, DeleteShader, unsigned) F(void, DeleteProgram, unsigned) F(void, UseProgram, unsigned)
    F(void, ProgramUniform4fv, unsigned, int, int, const float*)
    F(void, NamedFramebufferDrawBuffers, unsigned, int, const unsigned*) F(unsigned, CheckNamedFramebufferStatus, unsigned, unsigned)
    F(void, GetIntegeri_v, unsigned, unsigned, int*) F(void, ActiveTexture, unsigned) F(void, BindTexture, unsigned, unsigned)
    F(void, BlendEquationSeparate, unsigned, unsigned)
#undef F
    bool load(airborne::Loader l) {
        bool all = true;
        const auto get = [&](auto& f, const char* n) { f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(l(n)); if (!f) { log("mist: no %s", n); all = false; } };
#define G(n) get(n, "gl" #n);
        G(CreateTextures) G(TextureStorage2D) G(TextureSubImage2D) G(TextureParameteri) G(GenerateTextureMipmap) G(DeleteTextures) G(BindTextureUnit) G(BindSampler)
        G(CreateFramebuffers) G(NamedFramebufferTexture) G(DeleteFramebuffers) G(BindFramebuffer) G(CreateVertexArrays) G(BindVertexArray) G(DeleteVertexArrays) G(DrawArraysInstanced)
        G(Viewport) G(Enable) G(Disable) G(IsEnabled) G(PixelStorei) G(GetIntegerv) G(GetBooleanv) G(ColorMask) G(DepthMask) G(BlendFuncSeparate)
        G(CreateShader) G(ShaderSource) G(CompileShader) G(GetShaderiv) G(GetShaderInfoLog) G(CreateProgram) G(AttachShader) G(LinkProgram) G(GetProgramiv) G(GetProgramInfoLog) G(DeleteShader)
        G(DeleteProgram) G(UseProgram) G(ProgramUniform4fv)
        G(NamedFramebufferDrawBuffers) G(CheckNamedFramebufferStatus) G(GetIntegeri_v) G(ActiveTexture) G(BindTexture) G(BlendEquationSeparate)
#undef G
        return all;
    }
} gl;


unsigned program(const char* name, std::vector<const char*> vs, std::vector<const char*> fs) {
    const auto one = [&](unsigned kind, const std::vector<const char*>& t) {
        const unsigned q = gl.CreateShader(kind); gl.ShaderSource(q, int(t.size()), t.data(), nullptr); gl.CompileShader(q);
        int ok = 0; gl.GetShaderiv(q, 0x8B81, &ok); if (!ok) { static char l[4000]; l[0] = 0; gl.GetShaderInfoLog(q, 3999, nullptr, l); log("mist: %s does not compile: %s", name, l); } return q;
    };
    const unsigned v = one(0x8B31, vs), f = one(0x8B30, fs), p = gl.CreateProgram(); gl.AttachShader(p, v); gl.AttachShader(p, f); gl.LinkProgram(p);
    int ok = 0; gl.GetProgramiv(p, 0x8B82, &ok); if (!ok) { static char l[4000]; l[0] = 0; gl.GetProgramInfoLog(p, 3999, nullptr, l); log("mist: %s does not link: %s", name, l); }
    gl.DeleteShader(v); gl.DeleteShader(f); if (!ok) { gl.DeleteProgram(p); return 0; } return p;
}
void sampling(unsigned t, bool mips, bool round) {
    gl.TextureParameteri(t, 0x2801, mips ? 0x2703 : 0x2601); gl.TextureParameteri(t, 0x2800, 0x2601); for (unsigned w : {0x2802u, 0x2803u}) gl.TextureParameteri(t, w, round ? 0x2901 : 0x812F);
}

float ease(float a, float b, float x) { x = (std::min)(1.f, (std::max)(0.f, (x - a) / (b - a))); return x * x * (3 - 2 * x); }


struct Kept {
    int draw = 0, read = 0, vao = 0, was = 0, view[4] = {}, blend[4] = {}; unsigned char mask[4] = {}, deep = 0; bool on[5] = {};
    static constexpr unsigned what[5] = {0x0C11, 0x0BE2, 0x0B71, 0x0B44, 0x0B90};         // scissor, blend, depth, cull, stencil
    static constexpr unsigned units[] = {102, 103, 104, 110, 105, 106, 107, 108, 109};
    int tex[9] = {}, sampler[9] = {}, active = 0, equation[2] = {};
    Kept() {
        gl.GetIntegerv(0x84E0, &active);
        for (int i = 0; i < 9; ++i) {
            gl.GetIntegeri_v(i == 3 ? 0x806A : 0x8069, units[i], &tex[i]);
            gl.GetIntegeri_v(0x8919, units[i], &sampler[i]);
        }
        gl.GetIntegerv(0x8009, equation); gl.GetIntegerv(0x883D, equation + 1);
        gl.BlendEquationSeparate(0x8006, 0x8006);
        gl.GetIntegerv(0x8CA6, &draw); gl.GetIntegerv(0x8CAA, &read); gl.GetIntegerv(0x85B5, &vao); gl.GetIntegerv(0x8B8D, &was); gl.GetIntegerv(0x0BA2, view); gl.GetBooleanv(0x0C23, mask); gl.GetBooleanv(0x0B72, &deep);
        gl.GetIntegerv(0x80C9, &blend[0]); gl.GetIntegerv(0x80C8, &blend[1]); gl.GetIntegerv(0x80CB, &blend[2]); gl.GetIntegerv(0x80CA, &blend[3]);
        for (int i = 0; i < 5; ++i) { on[i] = gl.IsEnabled(what[i]) != 0; gl.Disable(what[i]); } gl.ColorMask(1, 1, 1, 1); gl.DepthMask(0);
    }
    ~Kept() {
        for (int i = 0; i < 9; ++i) {
            gl.ActiveTexture(0x84C0 + units[i]); gl.BindTexture(i == 3 ? 0x806F : 0x0DE1, unsigned(tex[i]));
            gl.BindSampler(units[i], unsigned(sampler[i]));
        }
        gl.ActiveTexture(unsigned(active)); gl.BlendEquationSeparate(unsigned(equation[0]), unsigned(equation[1]));
        for (int i = 0; i < 5; ++i) if (on[i]) gl.Enable(what[i]); else gl.Disable(what[i]); gl.ColorMask(mask[0], mask[1], mask[2], mask[3]); gl.DepthMask(deep); gl.Viewport(view[0], view[1], view[2], view[3]);
        gl.BlendFuncSeparate(unsigned(blend[0]), unsigned(blend[1]), unsigned(blend[2]), unsigned(blend[3])); gl.UseProgram(unsigned(was)); gl.BindVertexArray(unsigned(vao));
        gl.BindFramebuffer(0x8CA9, unsigned(draw)); gl.BindFramebuffer(0x8CA8, unsigned(read));
    }
};

struct State {
    bool tried = false, ready = false;
    unsigned march = 0, lay = 0, vao = 0, fb = 0, chart = 0, roll = 0, half[2] = {};
    int w = 0, h = 0;
    uint64_t frame = ~uint64_t(0);
    float towers[16][4] = {}, bank[4] = {}, layer[4] = {}, scale = 0, corner = 0;
    double last = -1, drift[2] = {};
} s;

bool open(airborne::Loader load, const wchar_t* root) {
    s.tried = true;
    if (!gl.load(load)) return false;
    FILE* f = nullptr;
    if (_wfopen_s(&f, (std::wstring(root) + L"/trr_city/mist.map").c_str(), L"rb") || !f) return false;
    struct Head { char name[8]; unsigned land, rolls; float pitch, corner; } h = {};
    bool ok = fread(&h, sizeof h, 1, f) == 1 && !memcmp(h.name, "KMSMIST2", 8) && h.land == 1536 && h.rolls == 1024 &&
              h.pitch == 8 && h.corner == -5120;
    std::vector<uint8_t> a, b;
    if (ok) {
        a.resize(4 * h.land * h.land); b.resize(4 * h.rolls * h.rolls);
        ok = fread(s.towers, sizeof s.towers, 1, f) == 1 && fread(a.data(), 1, a.size(), f) == a.size() && fread(b.data(), 1, b.size(), f) == b.size() && fgetc(f) == EOF;
    }
    fclose(f);
    if (!ok) return false;
    s.scale = 1.f / (h.pitch * h.land); s.corner = h.corner;
    s.march = program("valleys", {kFullVs}, {kHead, kMarch});
    s.lay = program("edges", {kFullVs}, {kHead, kLay});
    if (!s.march || !s.lay) return false;
    int unpack = 0; gl.GetIntegerv(0x0CF5, &unpack); gl.PixelStorei(0x0CF5, 1);
    const auto make = [](unsigned& id, int n, const void* bytes, bool repeat) {
        gl.CreateTextures(0x0DE1, 1, &id); gl.TextureStorage2D(id, 7, 0x8058, n, n);
        gl.TextureSubImage2D(id, 0, 0, 0, n, n, 0x1908, 0x1401, bytes);
        gl.GenerateTextureMipmap(id); sampling(id, true, repeat);
    };
    make(s.chart, int(h.land), a.data(), false); make(s.roll, int(h.rolls), b.data(), true);
    gl.PixelStorei(0x0CF5, unpack);
    gl.CreateVertexArrays(1, &s.vao); gl.CreateFramebuffers(1, &s.fb);
    s.ready = true;
    return true;
}

bool size(int w, int h) {
    if (s.w == w && s.h == h) return true;
    gl.DeleteTextures(2, s.half); gl.CreateTextures(0x0DE1, 2, s.half);
    const unsigned both[] = {0x8CE0, 0x8CE1};
    for (int i = 0; i < 2; ++i) {
        gl.TextureStorage2D(s.half[i], 1, i ? 0x822E : 0x881A, w, h);
        sampling(s.half[i], false, false); gl.NamedFramebufferTexture(s.fb, both[i], s.half[i], 0);
    }
    gl.NamedFramebufferDrawBuffers(s.fb, 2, both);
    if (gl.CheckNamedFramebufferStatus(s.fb, 0x8D40) != 0x8CD5) { s.ready = false; log("mist: incomplete framebuffer"); return false; }
    s.w = w; s.h = h;
    return true;
}
}

void close() {
    if (s.fb) gl.DeleteFramebuffers(1, &s.fb);
    if (s.vao) gl.DeleteVertexArrays(1, &s.vao);
    if (s.march) gl.DeleteProgram(s.march);
    if (s.lay) gl.DeleteProgram(s.lay);
    if (s.chart) gl.DeleteTextures(1, &s.chart);
    if (s.roll) gl.DeleteTextures(1, &s.roll);
    if (s.half[0]) gl.DeleteTextures(2, s.half);
    s = State{};
}

void force(float thick, float top, float creep) {
    const auto fix = [](float a) { return uint64_t(std::clamp(a, 0.f, 1.f) * 65535 + .5f); };
    test = thick < 0 ? 0 : (1ull << 48) | fix(thick) | (fix(top / 1000) << 16) | (fix(creep) << 32);
}

void prepare(uint64_t frame, airborne::Loader load, const wchar_t* root, float eye,
             float& thick, float& top, float& creep, float low, float fret) {
    s.frame = ~uint64_t(0);
    if (!on) return;
    if (const uint64_t t = test.load()) {
        thick = float(t & 65535) / 65535; top = (std::max)(1.f, float(t >> 16 & 65535) * (1000.f / 65535));
        creep = float(t >> 32 & 65535) / 65535; low = 0; fret = 1;
    }
    if (thick < .004f && low < .01f && creep < .01f) return;
    // The street keeps its own lamps and headlamps. Split extinction, not
    // visibility range: sees() raises the strength to the power -2.2.
    const float share = ease(.31f, .91f, eye / top);
    const float floor = (std::max)(low, creep * .62f);
    const float pools = floor * (1 - ease(.18f, .54f, thick));
    if ((share == 0 || thick < .004f) && pools < .001f) return;
    if (!s.tried && !open(load, root)) log("mist: cannot open mist.map or shaders, keeping the street fog");
    if (!s.ready) return;
    s.frame = frame;
    s.bank[0] = thick >= .004f ? share * 3.f / year::sees(thick) : 0.f;
    s.bank[1] = top; s.bank[2] = thick; s.bank[3] = fret < 1 ? year::fret_edge(fret) * (1024.f / 434) : -1e6f;
    s.layer[0] = pools;
    s.layer[1] = share;
    thick *= std::pow(1 - share, 1.f / 2.2f); creep *= 1 - share;
    if (s.layer[0] < .001f && s.bank[0] <= 0) s.frame = ~uint64_t(0);
}
bool wanted(uint64_t frame) { return s.ready && frame == s.frame; }

void paint(const airborne::View& v) {
    if (!s.ready || !v.depth || v.w < 2 || v.h < 2 || !size((v.w+1)/2, (v.h+1)/2)) return;
    Kept keep;
    const double dt = s.last < 0 ? 0 : std::clamp(v.seconds - s.last, 0., .25);
    s.last = v.seconds;
    for (int i = 0; i < 2; ++i) s.drift[i] += dt * v.from[i] * (.24 + 2.7 * v.wind);
    const float a[][4] = {
        {float((v.rows[3]-v.corner[0])/434), float((v.corner[1]-v.rows[7]+2560)/434), float((v.rows[11]-v.corner[2])/434), v.burn},
        {s.bank[0], s.bank[1], s.bank[2], s.bank[3]},
        {float(s.drift[0]), float(s.drift[1]), s.layer[0], s.layer[1]},
        {v.sun[0], -v.sun[1], v.sun[2], v.open}, {v.sun_c[0], v.sun_c[1], v.sun_c[2], v.rain},
        {v.amb[0], v.amb[1], v.amb[2], v.night}, {v.moon[0], -v.moon[1], v.moon[2], v.encoded ? 1.f : 0.f},
        {v.moonc[0], v.moonc[1], v.moonc[2], s.scale},
        {v.thin[0], v.thin[1], v.thin[2], v.thin[3]},
        {1.f/v.w, 1.f/v.h, s.corner, float(v.tier)},
        {v.proj[0], v.proj[5], v.proj[8], v.proj[9]}, {v.proj[10], v.proj[11], v.proj[14], 0},
        {v.rows[0], -v.rows[1], v.rows[2], 0}, {v.rows[4], -v.rows[5], v.rows[6], 0}, {v.rows[8], -v.rows[9], v.rows[10], 0}
    };
    const auto bind = [](unsigned u, unsigned id) { gl.BindTextureUnit(u, id); gl.BindSampler(u, 0); };
    gl.BindVertexArray(s.vao);
    bind(105, v.depth); bind(106, s.chart); bind(107, s.roll);
    gl.BindFramebuffer(0x8CA9, s.fb); gl.Viewport(0, 0, s.w, s.h);
    gl.UseProgram(s.march); gl.ProgramUniform4fv(s.march, 0, 15, a[0]);
    gl.ProgramUniform4fv(s.march, 15, 16, s.towers[0]); clouds::bind(s.march);
    gl.DrawArraysInstanced(4, 0, 3, 1);
    bind(108, s.half[0]); bind(109, s.half[1]);
    gl.BindFramebuffer(0x8CA9, unsigned(keep.draw)); gl.Viewport(0, 0, v.w, v.h);
    gl.UseProgram(s.lay); gl.ProgramUniform4fv(s.lay, 0, 15, a[0]);
    gl.Enable(0x0BE2); gl.BlendFuncSeparate(1, 0x88FA, 1, 0x88FA);
    gl.DrawArraysInstanced(4, 0, 3, 1);
}
}}
