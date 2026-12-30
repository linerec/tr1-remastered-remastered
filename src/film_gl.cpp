// See film_gl.h.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "clouds.h"
#include "film_gl.h"
#include "film_pictures.h"
#include "governor.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <map>
#include <vector>

#include "city_shaders.h"
#include "film_braid.h"
#include "film_face.h"
#include "film_game.h"
#include "film_model.h"
#include "film_shaders.h"
#include "film_sky.h"
#include "made.h"
#include "posture.h"
#include "film_cast.h"
#include "posture_skin.h"

namespace trmod {
void log(const char* fmt, ...);
namespace filmgl {
namespace {
using GLuint = unsigned; using GLint = int; using GLenum = unsigned; using GLsizei = int; using GLfloat = float;
using GLboolean = unsigned char; using GLbitfield = unsigned; using GLintptr = ptrdiff_t; using GLuint64 = unsigned long long;
#define FILM_GL(X) \
    X(void, CreateBuffers, (GLsizei, GLuint*)) X(void, NamedBufferData, (GLuint, GLintptr, const void*, GLenum)) X(void, DeleteBuffers, (GLsizei, const GLuint*)) \
    X(void, BindBufferBase, (GLenum, GLuint, GLuint)) X(void, CreateVertexArrays, (GLsizei, GLuint*)) X(void, BindVertexArray, (GLuint)) \
    X(void, VertexArrayVertexBuffer, (GLuint, GLuint, GLuint, GLintptr, GLsizei)) X(void, VertexArrayElementBuffer, (GLuint, GLuint)) \
    X(void, EnableVertexArrayAttrib, (GLuint, GLuint)) X(void, VertexArrayAttribBinding, (GLuint, GLuint, GLuint)) \
    X(void, VertexArrayAttribFormat, (GLuint, GLuint, GLint, GLenum, GLboolean, GLuint)) X(void, VertexArrayAttribIFormat, (GLuint, GLuint, GLint, GLenum, GLuint)) \
    X(void, DeleteVertexArrays, (GLsizei, const GLuint*)) X(GLuint, CreateShader, (GLenum)) \
    X(void, ShaderSource, (GLuint, GLsizei, const char* const*, const GLint*)) X(void, CompileShader, (GLuint)) X(void, GetShaderiv, (GLuint, GLenum, GLint*)) \
    X(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei*, char*)) X(void, DeleteShader, (GLuint)) X(GLuint, CreateProgram, ()) X(void, AttachShader, (GLuint, GLuint)) \
    X(void, LinkProgram, (GLuint)) X(void, GetProgramiv, (GLuint, GLenum, GLint*)) X(void, GetProgramInfoLog, (GLuint, GLsizei, GLsizei*, char*)) \
    X(void, DeleteProgram, (GLuint)) X(void, UseProgram, (GLuint)) X(void, ProgramUniform4fv, (GLuint, GLint, GLsizei, const GLfloat*)) X(GLint, GetUniformLocation, (GLuint, const char*)) \
    X(void, ProgramUniform1i, (GLuint, GLint, GLint)) X(void, TextureSubImage2D, (GLuint, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*)) \
    X(void, CreateTextures, (GLenum, GLsizei, GLuint*)) X(void, DeleteTextures, (GLsizei, const GLuint*)) X(void, TextureStorage2D, (GLuint, GLsizei, GLenum, GLsizei, GLsizei)) \
    X(void, TextureStorage3D, (GLuint, GLsizei, GLenum, GLsizei, GLsizei, GLsizei)) X(void, TextureParameterf, (GLuint, GLenum, GLfloat)) \
    X(void, TextureSubImage3D, (GLuint, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLenum, const void*)) \
    X(void, CompressedTextureSubImage3D, (GLuint, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLsizei, const void*)) \
    X(void, CopyTextureSubImage2D, (GLuint, GLint, GLint, GLint, GLint, GLint, GLsizei, GLsizei)) X(void, GenerateTextureMipmap, (GLuint)) \
    X(void, TextureParameteri, (GLuint, GLenum, GLint)) X(void, BindTextureUnit, (GLuint, GLuint)) X(void, BindSampler, (GLuint, GLuint)) \
    X(void, CreateFramebuffers, (GLsizei, GLuint*)) X(void, DeleteFramebuffers, (GLsizei, const GLuint*)) X(void, NamedFramebufferTexture, (GLuint, GLenum, GLuint, GLint)) \
    X(void, BindFramebuffer, (GLenum, GLuint)) X(void, Viewport, (GLint, GLint, GLsizei, GLsizei)) X(void, PixelStorei, (GLenum, GLint)) X(void, BindBuffer, (GLenum, GLuint)) \
    X(void, BlendFuncSeparate, (GLenum, GLenum, GLenum, GLenum)) X(void, GenQueries, (GLsizei, GLuint*)) X(void, QueryCounter, (GLuint, GLenum)) \
    X(void, GetQueryObjectiv, (GLuint, GLenum, GLint*)) X(void, GetQueryObjectui64v, (GLuint, GLenum, GLuint64*)) X(void, DrawArraysInstanced, (GLenum, GLint, GLsizei, GLsizei)) \
    X(void, DrawElementsInstanced, (GLenum, GLsizei, GLenum, const void*, GLsizei)) X(void, CullFace, (GLenum)) X(void, FrontFace, (GLenum)) \
    X(void, Enable, (GLenum)) X(void, Disable, (GLenum)) X(GLboolean, IsEnabled, (GLenum)) X(void, GetIntegerv, (GLenum, GLint*)) X(void, DepthMask, (GLboolean)) \
    X(void, DepthFunc, (GLenum)) X(GLenum, GetError, ()) X(void, ClearNamedFramebufferfv, (GLuint, GLenum, GLint, const GLfloat*)) \
    X(void, BlitNamedFramebuffer, (GLuint, GLuint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum)) \
    X(void, CopyImageSubData, (GLuint, GLenum, GLint, GLint, GLint, GLint, GLuint, GLenum, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei))
struct Gl {
#define X(R, N, A) R(__stdcall* N) A = nullptr;
    FILM_GL(X)
#undef X
} gl;
constexpr GLenum TEX2D = 0x0DE1, TEX3D = 0x806F, ARRAY2D = 0x8C1A, DEPTH = 0x0B71, CULL = 0x0B44, BLEND = 0x0BE2, SCISSOR = 0x0C11, STENCIL = 0x0B90, OFFSET = 0x8037, SSBO = 0x90D2, UBO = 0x8A11,
                 DYNAMIC = 0x88E8, STATIC = 0x88E4, FBO = 0x8D40;
constexpr GLuint kOwn = 58, kOwnShape = 59, kDepth = 60, kColour = 61, kNoise = 62, kHalfUnit = 63;
constexpr int kNoiseSide = 96;

struct Loaded { bool standing = false;                                                     // a model on the card
    std::shared_ptr<filmmodel::Model> m;
    std::shared_ptr<filmbraid::Body> body; street::V tie;               // of LARA with a braid: what it can touch, where it leaves her head
    GLuint vb = 0, ib = 0, vao = 0, colour = 0, shape = 0, skins = 0;
};
struct Inst { float place[3][4], more[4], tint[4], flat[4]; };
static_assert(sizeof(Inst) == 96, "model_rows");
struct Item { Loaded* what; unsigned first, count; float lo[4]; float shine = 1, rise = -1; bool no_pack = false; };      // rise: what glows does so up to that height of the model at rest, metres
struct State {
    bool ok = false;
    GLuint heaven = 0, lut = 0, photo = 0; int lut_of = -1;
    GLuint sea = 0, blur = 0, finish = 0, solid = 0, shadow = 0, fx = 0, blast = 0, lay = 0, word = 0;
    // The film's own picture: light as it is, brighter than white too; its depth, a copy of that; the finished picture; the game's, with its mips.
    GLuint own_fb = 0, out_fb = 0, in_fb = 0, own[5] = {}; int own_w = 0, own_h = 0, out_w = 0, out_h = 0;
    // How much larger than shown a set is drawn, for smooth edges: how much now, the most this film has shown to be too much, what the last film
    // ended with; pictures since it changed and since the film began; the shot; when the last one was drawn.
    float fine = 0, roof = 9, known = 0; double mean = 0; Governor governor; int calm = 0, begun = 0, shot = INT_MIN; LARGE_INTEGER last_at = {}; bool all_the_time = false;
    struct Text { GLuint t = 0; int w = 0, h = 0; unsigned used = 0; };
    std::map<std::wstring, Text> text; unsigned texts = 0;
    struct Sent { GLuint t = 0; int w = 0, h = 0; unsigned serial = 0; } sent[filmwords::Parts];
    GLuint last = 0; int last_of = INT_MIN;                         // the picture kept for `dissolve`, and for which shot
    GLuint soft = 0, soft_fb = 0; int soft_w = 0, soft_h = 0;            // unsharp()
    GLuint empty = 0, copy = 0, noise = 0, half = 0, half_fb = 0, query[6] = {}, insts = 0, bones = 0, shapes = 0, effects = 0;
    int w = 0, h = 0, mips = 1;
    unsigned frames = 0;
    double ms = 0;
    std::map<std::string, Loaded> models;
    Loaded rope;                                                    // its corners are made anew every picture
    std::vector<filmmodel::Vertex> rope_v; std::vector<uint32_t> rope_i;
    std::vector<Item> items;
    std::vector<Inst> inst; std::vector<filmmodel::M34> bone; std::vector<uint32_t> shape;
    std::map<std::string, std::pair<const filmmodel::Model*, std::vector<filmmodel::M34>>> stood;        // actors of ours: their bones in the set, metres
    std::map<std::string, filmbraid::Braid> braid;                   // of each LARA there is
    float base[3] = {filmstage::kHalf, 0, filmstage::kHalf};         // of the models posed now
    GLuint live_depth = 0; int live_w = 0, live_h = 0;
    GLuint glass = 0, glass_fb = 0;                                    // the sky upside down, for the sea
    GLuint level = 0, level_fb = 0;                                    // the live level's picture, small: what light lies where
    const films::Shot* posed = nullptr; float posed_ms = -1; bool posing = false;                          // for which moment
} st;
Maker<Gl> made(gl, "film");
filmsky::Skies& skies() { static filmsky::Skies& s = *new filmsky::Skies; return s; }        // (never taken down: its thread is dead when the DLL goes)
float overcast(const city::View& v) { return (std::max)(sky::overcast(v.rain, 0), sky::dull(v.cloud)); }

struct Keep {
    GLint program, vao, func, mix[4], mask, fb, view[4], side, front;
    GLboolean depth, cull, blend, scissor, stencil, offset;
    Keep() {
        gl.GetIntegerv(0x8B8D, &program); gl.GetIntegerv(0x85B5, &vao); gl.GetIntegerv(0x0B74, &func); gl.GetIntegerv(0x0B72, &mask);
        gl.GetIntegerv(0x8CA6, &fb); gl.GetIntegerv(0x0BA2, view); gl.GetIntegerv(0x0B45, &side); gl.GetIntegerv(0x0B46, &front);
        for (int i = 0; i < 4; ++i) gl.GetIntegerv(GLenum(i < 2 ? 0x80C9 - i : 0x80CD - i), &mix[i]);
        depth = gl.IsEnabled(DEPTH); cull = gl.IsEnabled(CULL); blend = gl.IsEnabled(BLEND);
        scissor = gl.IsEnabled(SCISSOR); stencil = gl.IsEnabled(STENCIL); offset = gl.IsEnabled(OFFSET);
    }
    static void set(GLenum what, GLboolean on) { on ? gl.Enable(what) : gl.Disable(what); }
    ~Keep() {
        gl.UseProgram(GLuint(program)); gl.BindVertexArray(GLuint(vao)); gl.DepthFunc(GLenum(func)); gl.DepthMask(GLboolean(mask)); gl.CullFace(GLenum(side)); gl.FrontFace(GLenum(front));
        gl.BindFramebuffer(FBO, GLuint(fb)); gl.Viewport(view[0], view[1], view[2], view[3]);
        gl.BlendFuncSeparate(GLenum(mix[0]), GLenum(mix[1]), GLenum(mix[2]), GLenum(mix[3]));
        set(DEPTH, depth); set(CULL, cull); set(BLEND, blend); set(SCISSOR, scissor); set(STENCIL, stencil); set(OFFSET, offset);
    }
};
bool functions(city::Loader load) {
    bool all = true;
#define X(R, N, A) gl.N = reinterpret_cast<decltype(gl.N)>(load("gl" #N)); if (!gl.N) { log("film: the card has no gl" #N); all = false; }
    FILM_GL(X)
#undef X
    return all;
}
#ifdef FILM_TOUCH
#define HERS "#define HERS\n",
#else
#define HERS
#endif
void programs() {
    using namespace city::glsl;
    const std::string out = std::string("#define VARY out\n") + vary, in = std::string("#define VARY in\n") + vary;
    const GLuint full = made.shader(0x8B31, {head, glsl::full_vs}, "whole picture");
    st.finish = made.program({full, made.shader(0x8B30, {head, glsl::finish_fs}, "finish")}, "finish");
    st.blur = made.program({full, made.shader(0x8B30, {head, glsl::blur_fs}, "blur")}, "blur");
    st.solid = made.program({made.shader(0x8B31, {head, out.c_str(), glsl::model_rows, glsl::model_vs}, "models' corners"), made.shader(0x8B30, {head, in.c_str(), glsl::model_rows, surface, HERS glsl::model_fs}, "models")}, "models");
    st.shadow = made.program({made.shader(0x8B31, {head, "#define SHADOW\n", out.c_str(), glsl::model_rows, glsl::model_vs}, "models' shadow corners"),
                              made.shader(0x8B30, {head, in.c_str(), glsl::model_rows, glsl::model_shadow_fs}, "models' shadows")}, "models' shadows");
    // `surface` needs the names of its rows; a grain has none of them.
    static const char* const nobody = "vec3 v_rel=vec3(0.),v_tex=vec3(0.),v_n=vec3(0.);vec2 v_uv=vec2(0.);float v_ao=1.;vec4 v_axis=vec4(1.,0.,0.,1.);uint v_mat=0u,v_tint=0u,v_seed=0u,v_kind=1u;vec4 v_room=vec4(0.);\n";
    st.sea = made.program({full, made.shader(0x8B30, {head, nobody, surface, glsl::near_depth, glsl::sea_fs}, "sea")}, "sea");
    st.fx = made.program({made.shader(0x8B31, {head, glsl::fx_rows, glsl::fx_vs}, "grains"),
                          made.shader(0x8B30, {head, nobody,
                                               surface, glsl::near_depth, glsl::fx_fs}, "soft things")}, "soft things");
    st.heaven = made.program({made.shader(0x8B31, {"#version 450 core\n", glsl::full_vs}, "sky corners"), made.shader(0x8B30, {filmsky::kHead, sky_glsl::kGlsl, filmsky::kMain}, "sky")}, "sky");
    st.blast = made.program({full, made.shader(0x8B30, {head, glsl::blast_fs}, "cloud")}, "cloud");
    st.word = made.program({made.shader(0x8B31, {glsl::word_vs}, "words' corners"), made.shader(0x8B30, {glsl::word_fs}, "words")}, "words");
    st.lay = made.program({full, made.shader(0x8B30, {head, glsl::lay_fs}, "cloud laid on")}, "cloud laid on");
    made.handed();
}
GLuint buffer(const void* p, size_t n, GLenum use) { GLuint b = 0; gl.CreateBuffers(1, &b); gl.NamedBufferData(b, GLintptr(n ? n : 16), n ? p : nullptr, use); return b; }
template<class T> void fill(GLuint b, const std::vector<T>& v) { gl.NamedBufferData(b, GLintptr((std::max)(size_t(16), v.size() * sizeof(T))), v.empty() ? nullptr : v.data(), DYNAMIC); }

struct Unpack {                                                     // the game leaves its own way of sending pictures behind
    GLint was[4], from = 0;
    static constexpr GLenum way[4] = {0x0CF2, 0x0CF3, 0x0CF4, 0x0CF5};
    Unpack() { for (int i = 0; i < 4; ++i) { gl.GetIntegerv(way[i], &was[i]); gl.PixelStorei(way[i], i == 3 ? 1 : 0); } gl.GetIntegerv(0x88EF, &from); if (from) gl.BindBuffer(0x88EC, 0); }
    ~Unpack() { for (int i = 0; i < 4; ++i) gl.PixelStorei(way[i], was[i]); if (from) gl.BindBuffer(0x88EC, GLuint(from)); }
};
void noise_volume() {
    // Two octaves of value noise that tile, 0 to 1.
    constexpr int N = kNoiseSide;
    std::vector<uint8_t> v(size_t(N) * N * N);
    const auto lattice = [](int x, int y, int z, int n, uint32_t s) {
        uint32_t h = uint32_t((x % n + n) % n) * 374761393u ^ uint32_t((y % n + n) % n) * 668265263u ^ uint32_t((z % n + n) % n) * 2147483647u ^ s;
        h = (h ^ h >> 13) * 1274126177u;
        return float((h ^ h >> 16) & 0xFFFFFF) / 16777216.f;
    };
    std::vector<float> f(v.size());
    for (int o = 0; o < 3; ++o) {
        const int n = 6 << o; const float amp = o == 0 ? .56f : o == 1 ? .29f : .15f;
        for (int z = 0; z < N; ++z) for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) {
            const float p[3] = {float(x) * n / N, float(y) * n / N, float(z) * n / N};
            const int i[3] = {int(p[0]), int(p[1]), int(p[2])};
            float q[3];
            for (int k = 0; k < 3; ++k) { const float t = p[k] - i[k]; q[k] = t * t * (3 - 2 * t); }
            float s = 0;
            for (int c = 0; c < 8; ++c) s += lattice(i[0] + (c & 1), i[1] + (c >> 1 & 1), i[2] + (c >> 2), n, 977u * uint32_t(o)) * (c & 1 ? q[0] : 1 - q[0]) * (c & 2 ? q[1] : 1 - q[1]) * (c & 4 ? q[2] : 1 - q[2]);
            f[(size_t(z) * N + y) * N + x] += amp * s;
        }
    }
    for (size_t k = 0; k < v.size(); ++k) v[k] = uint8_t((std::min)(1.f, (std::max)(0.f, (f[k] - .5f) * 1.45f + .5f)) * 255 + .5f);
    gl.CreateTextures(TEX3D, 1, &st.noise);
    gl.TextureStorage3D(st.noise, 1, 0x8229, N, N, N);
    const Unpack way;
    gl.TextureSubImage3D(st.noise, 0, 0, 0, 0, N, N, N, 0x1903, 0x1401, v.data());
    gl.TextureParameteri(st.noise, 0x2801, 0x2601); gl.TextureParameteri(st.noise, 0x2800, 0x2601);
    for (GLenum e : {0x2802u, 0x2803u, 0x8072u}) gl.TextureParameteri(st.noise, e, 0x2901);
}
void no_glass() { if (st.glass) { gl.DeleteTextures(1, &st.glass); gl.DeleteFramebuffers(1, &st.glass_fb); st.glass = st.glass_fb = 0; } }
void room(int w, int h) {
    if (st.copy && st.w == w && st.h == h) return;
    if (st.copy) { const GLuint t[3] = {st.copy, st.half, st.last}; gl.DeleteTextures(3, t); st.last = 0; st.last_of = INT_MIN; gl.DeleteFramebuffers(1, &st.half_fb); }
    st.w = w; st.h = h; st.mips = 1;
    while ((w >> st.mips) >= 8 && (h >> st.mips) >= 8 && st.mips < 7) ++st.mips;
    gl.CreateTextures(TEX2D, 1, &st.copy);
    gl.TextureStorage2D(st.copy, st.mips, 0x881A, w, h);
    gl.TextureParameteri(st.copy, 0x2801, 0x2703);
    gl.TextureParameteri(st.copy, 0x2800, 0x2601);
    gl.CreateTextures(TEX2D, 1, &st.half);
    gl.TextureStorage2D(st.half, 1, 0x881A, (std::max)(1, w / 2), (std::max)(1, h / 2));
    gl.TextureParameteri(st.half, 0x2801, 0x2601);
    for (GLuint t : {st.copy, st.half}) for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(t, e, 0x812F);
    gl.CreateFramebuffers(1, &st.half_fb);
    gl.NamedFramebufferTexture(st.half_fb, 0x8CE0, st.half, 0);
    no_glass();
    gl.CreateTextures(TEX2D, 1, &st.glass);                              // for the sea
    gl.TextureStorage2D(st.glass, 1, 0x881A, (std::max)(1, w / 2), (std::max)(1, h / 2));
    for (GLenum e : {0x2800u, 0x2801u}) gl.TextureParameteri(st.glass, e, 0x2601);
    for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(st.glass, e, 0x812F);
    gl.CreateFramebuffers(1, &st.glass_fb);
    gl.NamedFramebufferTexture(st.glass_fb, 0x8CE0, st.glass, 0);
}

// ---------------------------------------------------------------------------------------- models
void corners(Loaded& l) {
    using filmmodel::Vertex;
    gl.CreateVertexArrays(1, &l.vao);
    gl.VertexArrayVertexBuffer(l.vao, 0, l.vb, 0, sizeof(Vertex));
    gl.VertexArrayElementBuffer(l.vao, l.ib);
    gl.VertexArrayAttribFormat(l.vao, 0, 3, 0x1406, 0, offsetof(Vertex, p));
    gl.VertexArrayAttribFormat(l.vao, 1, 4, 0x1400, 1, offsetof(Vertex, n));
    gl.VertexArrayAttribFormat(l.vao, 2, 4, 0x1400, 1, offsetof(Vertex, t));
    gl.VertexArrayAttribFormat(l.vao, 3, 2, 0x1406, 0, offsetof(Vertex, uv));
    gl.VertexArrayAttribIFormat(l.vao, 4, 4, 0x1401, offsetof(Vertex, b));
    gl.VertexArrayAttribFormat(l.vao, 5, 4, 0x1401, 1, offsetof(Vertex, w));
    gl.VertexArrayAttribFormat(l.vao, 6, 4, 0x1401, 1, offsetof(Vertex, ao));
    for (GLuint i = 0; i < 7; ++i) { gl.EnableVertexArrayAttrib(l.vao, i); gl.VertexArrayAttribBinding(l.vao, i, 0); }
}
void skins(Loaded& l) {
    struct Skin { float colour[4], how[4]; int32_t pic[4]; };
    std::vector<Skin> s(64);
    for (size_t k = 0; k < l.m->mat.size() && k < 64; ++k) {
        const auto& m = l.m->mat[k];
        memcpy(s[k].colour, m.colour, 16);
        s[k].how[0] = m.rough; s[k].how[1] = m.metal; s[k].how[2] = m.emit; s[k].how[3] = m.relief;
        s[k].pic[0] = m.pic; s[k].pic[1] = int32_t(m.flags);
    }
    l.skins = buffer(s.data(), s.size() * sizeof(Skin), STATIC);
}
void pictures(Loaded& l) {
    auto& b = l.m->pics;
    uint32_t h[4] = {};
    const auto flat = [](GLuint& t, uint32_t rgba) {                    // one colour, for a model that has no such picture
        const Unpack way;
        gl.CreateTextures(ARRAY2D, 1, &t);
        gl.TextureStorage3D(t, 1, 0x8058, 1, 1, 1);
        gl.TextureSubImage3D(t, 0, 0, 0, 0, 1, 1, 1, 0x1908, 0x1401, &rgba);
    };
    if (b.size() < 16) { flat(l.colour, 0xFFFFFFFFu); flat(l.shape, 0xFFFF8080u); return; }
    memcpy(h, b.data(), 16);
    if (!h[0] || h[0] > 4096 || !h[1] || h[1] > 64 || !h[2] || h[2] > 13) return;
    if (h[3] == filmpics::kModel) {                                    // it names its pictures (film_pictures.h): as if it held them
        std::vector<filmpics::Row> named(2 * size_t(h[1]));
        std::vector<uint8_t> all(16), part;
        std::string lost;
        if (b.size() < 16 + named.size() * sizeof(filmpics::Row)) return;
        memcpy(named.data(), b.data() + 16, named.size() * sizeof(filmpics::Row));
        const auto here = [&](uint32_t from, uint8_t* to, size_t n) { if (from > b.size() || n > b.size() - from) return false; memcpy(to, b.data() + from, n); return true; };
        memcpy(all.data(), h, 16);
        for (int kind = 0; kind < 2; ++kind) {
            if (!filmpics::expand(&named[kind ? h[1] : 0], h[1], h[0], h[2], kind, here, filmstage::folder() + L"\\pictures", part, lost)) return;
            all.insert(all.end(), part.begin(), part.end());
        }
        if (!lost.empty()) log("film: model %s draws without these pictures, they are not in trr_films\\pictures: %s", l.m->name.c_str(), lost.c_str());
        b.swap(all);
    }
    const Unpack way;
    size_t at = 16;
    if (h[3] == 1) flat(l.shape, 0xFFFF8080u);                         // colours only (film_game.h)
    for (int i = 0; i < (h[3] == 1 ? 1 : 2); ++i) {
        GLuint& t = i ? l.shape : l.colour;
        const GLenum form = i ? 0x8E8C : 0x8E8D;
        gl.CreateTextures(ARRAY2D, 1, &t);
        gl.TextureStorage3D(t, GLsizei(h[2]), form, GLsizei(h[0]), GLsizei(h[0]), GLsizei(h[1]));
        for (uint32_t m = 0; m < h[2]; ++m) {
            const GLsizei w = (std::max)(1, int(h[0] >> m)), k = (w + 3) / 4;
            const size_t n = size_t(k) * k * 16 * h[1];
            if (at + n > b.size()) return;
            gl.CompressedTextureSubImage3D(t, GLint(m), 0, 0, 0, w, w, GLsizei(h[1]), form, GLsizei(n), b.data() + at);
            at += n;
        }
        gl.TextureParameteri(t, 0x2801, 0x2703); gl.TextureParameteri(t, 0x2800, 0x2601); gl.TextureParameterf(t, 0x84FE, 8.f);
        for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(t, e, 0x2901);
    }
}
void upload(Loaded& l) {
    l.vb = buffer(l.m->v.data(), l.m->v.size() * sizeof(filmmodel::Vertex), STATIC);
    l.ib = buffer(l.m->i.data(), l.m->i.size() * 4, STATIC);
    corners(l); skins(l); pictures(l);
    l.m->pics.clear(); l.m->pics.shrink_to_fit();
}
void drop(Loaded& l) {
    const GLuint b[3] = {l.vb, l.ib, l.skins}, t[2] = {l.colour, l.shape};
    gl.DeleteBuffers(3, b); gl.DeleteTextures(2, t); gl.DeleteVertexArrays(1, &l.vao);
    l = Loaded();
}
Loaded* model(const std::string& name) {
    Loaded& l = st.models[name];
    if (l.vb) return &l;
    if (l.m) return nullptr;                                       // tried once
    std::string why;
    bool plain = !name.empty();
    for (char c : name) plain = plain && ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_');
    if (plain) l.m = filmmodel::read((filmstage::folder() + L"\\models\\" + std::wstring(name.begin(), name.end()) + L".fmd").c_str(), why);
    if (!l.m) { log("film: model %s: %s", name.c_str(), plain ? why.c_str() : "a strange name"); l.m = std::make_shared<filmmodel::Model>(); return nullptr; }
    l.m->name = name;
    upload(l);
    return &l;
}
constexpr float kUnit = 434;                                       // of her figure to a metre, y down (posture.h)
std::string clothes(const films::Cast& c) { return c.kind != "lara" ? "" : c.wears == "expedition" ? filmstage::lara_expedition() : !c.wears.empty() ? "OUTFIT_" + c.wears : filmstage::lara_wears(); }
bool ours(const films::Cast& c) { return c.kind == "own" || c.kind == "game" || c.kind == "lara"; }
void touchable(Loaded& l, const std::string& outfit);
Loaded* model(const films::Cast& c) {
    if (c.kind == "own") return model(c.model);
    const std::string wears = clothes(c), name = c.kind == "lara" ? "LARA" : c.model;
    Loaded& l = st.models[std::to_string(c.game) + " " + name + " " + wears + (c.without ? " " + std::to_string(c.without) : "") + (c.bare ? " bare " + std::to_string(c.bare) : "") + (c.rough >= 0 ? " rough " + std::to_string(c.rough) : "")];
    if (l.vb) return &l;
    if (l.m) return nullptr;
    std::string why;
    l.m = filmgame::load(filmstage::game(), filmstage::folder(), c.game, name, wears, c.level, c.object, why);
    if (!l.m) { log("film: the game's %s: %s", name.c_str(), why.c_str()); l.m = std::make_shared<filmmodel::Model>(); return nullptr; }
    if (c.rough >= 0) for (auto& q : l.m->mat) q.rough = c.rough;
    if (c.without || c.bare) {                                     // whole triangles, by the bone that holds each corner most
        filmmodel::Model& m = *l.m;
        std::vector<filmmodel::Row> rest;
        std::vector<filmmodel::M34> joint;
        m.pose(-1, 0, 0, rest);
        m.stand(rest, joint);
        std::vector<uint32_t> kept;
        kept.reserve(m.i.size());
        const auto away = [&](uint32_t v) {
            const auto& q = m.v[v];
            int most = 0;
            for (int k = 1; k < 4; ++k) if (q.w[k] > q.w[most]) most = k;
            const int bone = m.extra && q.b[most] >= filmmodel::kFace ? posture::Pieces - 1 : int(q.b[most]) - 1;       // the root is not one of the game's; what moves in her face is her head
            if (bone < 0 || bone >= 63) return false;
            if (c.without >> bone & 1) return true;
            if (!(c.bare >> bone & 1) || size_t(bone) + 1 >= joint.size()) return false;
            float far_ = 0;                                         // a hand is no longer than 20 cm; a bat is
            for (int k = 0; k < 3; ++k) far_ += (q.p[k] - joint[size_t(bone) + 1].m[k][3]) * (q.p[k] - joint[size_t(bone) + 1].m[k][3]);
            return far_ > .203f * .203f;
        };
        for (auto& p : m.part) {
            const uint32_t first = uint32_t(kept.size());
            for (uint32_t k = p.first; k + 2 < p.first + p.count; k += 3) if (!away(m.i[k]) && !away(m.i[k + 1]) && !away(m.i[k + 2])) kept.insert(kept.end(), {m.i[k], m.i[k + 1], m.i[k + 2]});
            p.first = first; p.count = uint32_t(kept.size()) - first;
        }
        m.i = kept;
    }
    if (c.kind == "lara" && posture::much() > 0 && posture::skins() && l.m->bone.size() == posture::Pieces + 1) {       // the skin at her shoulders goes with them (posture_skin.h)
        for (auto& v : l.m->v) {
            int chest = -1, spare = -1;
            for (int k = 0; k < 4; ++k) { if (v.w[k] && v.b[k] == posture::Chest + 1) chest = k; if (!v.w[k]) spare = k; }
            const float p[3] = {v.p[0] * kUnit, -v.p[1] * kUnit, v.p[2] * kUnit};
            const int side = p[0] < 0, most = chest < 0 || spare < 0 ? 0 : int(posture::with_shoulder(p, side) * v.w[chest] + .5f);
            if (most <= 0) continue;
            v.b[spare] = uint8_t(filmmodel::kCollar + side); v.w[spare] = uint8_t(most); v.w[chest] = uint8_t(v.w[chest] - most);
        }
        l.m->sewn = true;
    }
    if (l.m->extra > filmmodel::kBraid - filmmodel::kCollar) touchable(l, wears);
    upload(l);
    return &l;
}
constexpr float M = filmstage::kMetre;
// What of her the braid can touch, out of the corners of what she wears; the bones' matrices are those of her place at rest.
void touchable(Loaded& l, const std::string& outfit) {
    const filmmodel::Model& m = *l.m;
    l.body = std::make_shared<filmbraid::Body>();
    int behind = 0;
    for (int again = 0; again < 2; ++again) for (const auto& v : m.v) {
        int most = 0;
        for (int k = 1; k < 4; ++k) if (v.w[k] > v.w[most]) most = k;
        const int b = v.b[most], piece = b >= filmmodel::kBraid ? -1 : b >= filmmodel::kFace ? filmbraid::kHead : b >= filmmodel::kCollar ? filmbraid::kChest : b - 1;
        if (piece < 0 || !filmbraid::Body::touches(piece)) continue;
        float p[3];
        m.unrest[size_t(piece) + 1].apply(v.p, p);
        if (!again) behind += piece == filmbraid::kChest && p[2] < -46 * filmbraid::kUnit;
        else l.body->add(piece, filmbraid::Body::part(piece, {p[0], p[1], p[2]}, behind > 40), {p[0], p[1], p[2]});
    }
    // As the engine has it, by the outfit: these have no backpack.
    static const char* const bare[] = {"TR1_GYM", "TR2_GYM", "TR2_HOME", "TR2_VEGAS", "GREEK", "EXPLORER", "ATLANTEAN", "VENICE", "WETSUIT", "DRAGON", "RUNNER", "AREA51", "BIKER"};
    l.tie = filmbraid::kTie;
    for (const char* n : bare) if (outfit.find(n) != std::string::npos) l.tie = filmbraid::kTieFree;
}
filmmodel::M34 stands(const films::Pose& at) {
    filmmodel::M34 o;
    for (int i = 0; i < 3; ++i) { for (int k = 0; k < 3; ++k) o.m[i][k] = at.m[i][k]; o.m[i][3] = at.p[i]; }
    return o;
}
filmmodel::M34 stands(const float* p, float yaw, float scale = 1) {                   // of a model in the set, metres
    filmmodel::M34 o;
    const float a = yaw * .01745329f, s = std::sin(a) * scale, c = std::cos(a) * scale;
    // x right, z ahead: turning from north to east
    o.m[0][0] = c; o.m[0][2] = s; o.m[2][0] = -s; o.m[2][2] = c; o.m[1][1] = scale;
    for (int k = 0; k < 3; ++k) o.m[k][3] = p[k];
    return o;
}
void row(const filmmodel::M34& m, float first, float shape, float t, float seed) {        // metres of the set to city units
    Inst n = {};
    for (int i = 0; i < 3; ++i) { for (int k = 0; k < 4; ++k) n.place[i][k] = m.m[i][k] * M; n.place[i][3] += st.base[i]; }
    n.more[0] = first; n.more[1] = shape; n.more[2] = t; n.more[3] = seed;
    for (float& c : n.tint) c = 1;
    st.inst.push_back(n);
}
// Her carriage (posture.h), which the engine's own Lara has from posture_play.h. Bone 0 is the root, then her fifteen pieces; y goes up here.
void upright(std::vector<filmmodel::M34>& world, const posture::Way& way) {
    posture::Joint j[posture::Pieces];
    if (world.size() < posture::Pieces + 1) return;
    const auto turned = [](const float (*m)[4]) { return street::Mat{{m[0][0], -m[1][0], m[2][0]}, {-m[0][1], m[1][1], -m[2][1]}, {m[0][2], -m[1][2], m[2][2]}}; };
    for (int k = 0; k < posture::Pieces; ++k) { const auto& m = world[size_t(k) + 1].m; j[k] = {{m[0][3] * kUnit, -m[1][3] * kUnit, m[2][3] * kUnit}, turned(m)}; }
    posture::Way w = way;
    w.body *= posture::open(j);
    posture::lay(j, w);
    filmcontact::finish(j);
    for (int k = posture::ThighL; k < posture::Pieces; ++k) {
        const auto& r = j[k].r;
        const filmmodel::M34 m = {{{r.x.x, -r.y.x, r.z.x, j[k].p.x / kUnit}, {-r.x.y, r.y.y, -r.z.y, -j[k].p.y / kUnit}, {r.x.z, -r.y.z, r.z.z, j[k].p.z / kUnit}}};
        world[size_t(k) + 1] = m;
    }
}
// The thirty joints of her face behind her head's matrix: as the live level has them (dialogue_pose.h), there in units with y down.
void face(const filmmodel::M34& head, const acting::Pose& look) {
    float j[filmface::kJoints * 12] = {};
    for (int k = 0; k < filmface::kJoints; ++k) j[12 * k] = j[12 * k + 5] = j[12 * k + 10] = 1;
    acting::deform(j, look);
    for (int k = 0; k < filmface::kJoints; ++k) {
        filmmodel::M34 q;
        for (int r = 0; r < 3; ++r) for (int c = 0; c < 4; ++c) q.m[r][c] = j[12 * k + 4 * r + c] * (r == 1 ? -1.f : 1.f) * (c == 1 ? -1.f : 1.f) / (c == 3 ? kUnit : 1.f);
        st.bone.push_back(head * q);
    }
}
unsigned skin(const filmmodel::Model& m, const std::vector<filmmodel::M34>& world, const acting::Pose* look = nullptr) {        // its matrices behind the others; the number of the first
    const unsigned first = unsigned(st.bone.size());
    for (size_t k = 0; k < world.size(); ++k) st.bone.push_back(world[k] * m.unrest[k]);
    for (int s = 0; s < 2 && m.extra; ++s) {                               // her collarbones: turned as the chest, gone as far as the shoulder
        filmmodel::M34 q = st.bone[first + posture::Chest + 1];
        const auto& shoulder = world[size_t(s ? posture::ArmL : posture::ArmR) + 1];
        const float ball[3] = {posture::kBall[s][0] / kUnit, -posture::kBall[s][1] / kUnit, posture::kBall[s][2] / kUnit};
        float was[3];
        q.apply(ball, was);
        for (int k = 0; k < 3; ++k) q.m[k][3] += shoulder.m[k][3] - was[k];
        st.bone.push_back(q);
    }
    if (m.extra) face(st.bone[first + posture::Pieces], look ? *look : acting::Pose{});
    return first;
}
// Lara's head and eyes go to somebody, to the lens or a place, her chest follows a little; the reel's expressions lean and nod. The eyes are
// there first. Counted from where the clip has her chest, so it holds for one who sits or lies, too.
acting::Pose looks(const filmstage::Scene& s, const films::Cast& c, const filmmodel::Model& m, std::vector<filmmodel::Row>& a, const filmmodel::M34& place) {
    constexpr size_t kChest = posture::Chest + 1, kHead = posture::Pieces;
    const bool still = filmface::still(*s.shot, c.id);
    acting::Pose look = filmface::face(*s.shot, c.id, s.ms, filmstage::voices());
    if (still) { acting::Pose only; only.jaw = look.jaw; only.wide = look.wide; only.round = look.round; return only; }
    static std::vector<filmmodel::M34> world;
    m.stand(a, world);
    const filmmodel::M34 chest = place * world[kChest], head = place * world[kHead];
    const auto angles = [&](const float* d, float* o) {                  // from her chest: to the side and up, degrees
        float v[3];
        for (int k = 0; k < 3; ++k) v[k] = chest.m[0][k] * d[0] + chest.m[1][k] * d[1] + chest.m[2][k] * d[2];
        o[0] = std::atan2(v[0], v[2]) * 57.29578f; o[1] = std::atan2(v[1], std::hypot(v[0], v[2])) * 57.29578f;
    };
    const float ahead[3] = {head.m[0][2], head.m[1][2], head.m[2][2]}, eyes = .125f * c.scale;
    const films::View from = filmstage::camera(s);
    filmface::closer(look, from.lens, from.lens / (std::max)(.1f, std::sqrt((from.eye[0] - head.m[0][3]) * (from.eye[0] - head.m[0][3]) + (from.eye[1] - head.m[1][3]) * (from.eye[1] - head.m[1][3]) + (from.eye[2] - head.m[2][3]) * (from.eye[2] - head.m[2][3]))));
    if (!filmface::waking(look, films::playing(*s.shot, c.id, s.ms)) && look.lid < 1)
        look.lid = films::mix(look.lid, filmface::kShut, filmface::blink(*s.shot, c.id, c.seed * 977u + uint32_t(s.shot->line), s.ms));
    float clip[2], own[2], now[2], see[2] = {}, k_eyes = 0, shoulders = 1;
    angles(ahead, clip);
    own[0] = now[0] = clip[0] + look.turn; own[1] = now[1] = clip[1] + look.nod;
    for (const films::Look& l : s.shot->looks) {
        if (l.who != c.id || float(l.at) > s.ms) continue;
        // The eyes are there first; the head sets out a sixth of a second later and leaves them the last quarter of the way.
        const float since = s.ms - float(l.at), k = l.at <= 0 ? 1.f : films::eased((since - 160.f) / 640.f, films::Both), e = l.at <= 0 ? 1.f : films::eased(since / 180.f, films::Out);
        shoulders = films::mix(shoulders, l.target == "lens" ? 0.f : 1.f, k);          // a look into the lens stays a look
        if (l.target == "ahead") { for (int i = 0; i < 2; ++i) now[i] = films::mix(now[i], own[i], k); k_eyes *= 1 - e; continue; }
        float q[3] = {l.p[0], l.p[1], l.p[2]}, d[3], to[2];
        if (!l.point) {
            if (l.target == "lens") memcpy(q, from.eye, sizeof q);
            else { const films::Pose o = filmstage::pose(s, l.target); if (!o.there) continue; memcpy(q, o.p, sizeof q); if (!o.turned) q[1] += 1.55f; }
        }
        for (int i = 0; i < 3; ++i) d[i] = q[i] - head.m[i][3] - head.m[i][1] * eyes;
        angles(d, to);
        for (int i = 0; i < 2; ++i) see[i] = k_eyes > 0 ? films::mix(see[i], to[i], e) : to[i];
        k_eyes = films::mix(k_eyes, 1, e);
        const auto less = [](float aim, float is, float eyes_go) { return aim - (std::max)(-eyes_go, (std::min)(eyes_go, (aim - is) * .25f)); };
        now[0] = films::mix(now[0], (std::max)(-74.f, (std::min)(74.f, less(to[0], own[0], 9))), k); now[1] = films::mix(now[1], (std::max)(-34.f, (std::min)((std::max)(24.f, own[1]), less(to[1], own[1], 6))), k);       // (farther back against her chest and the throat opens)
    }
    const auto turn = [](float up, float side, float roll) {              // as the game turns: y x z, y down
        const float r = .01745329f, x = up * r, y = side * r, z = roll * r, cx = std::cos(x), sx = std::sin(x), cy = std::cos(y), sy = std::sin(y), cz = std::cos(z), sz = std::sin(z);
        filmmodel::M34 o = {{{cy * cz + sy * sx * sz, cy * sz - sy * sx * cz, sy * cx, 0}, {-cx * sz, cx * cz, sx, 0}, {-sy * cz + cy * sx * sz, -sy * sz - cy * sx * cz, cy * cx, 0}}};
        return o;
    };
    const auto put = [&](size_t bone, const filmmodel::M34& by) {
        const filmmodel::M34 o = by * filmmodel::matrix(filmmodel::Row{{0, 0, 0}, {a[bone].q[0], a[bone].q[1], a[bone].q[2], a[bone].q[3]}});
        filmgame::Matrix3 q;
        for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) q.m[i][j] = o.m[i][j];
        filmgame::quaternion(q, a[bone].q);
    };
    const float share = (now[0] - clip[0]) * .22f * shoulders;
    put(kChest, turn(-look.lean, look.shoulder + share, -look.tilt * .31f));
    put(kHead, turn(now[1] + look.lean, now[0] - share - look.shoulder, look.tilt) * filmmodel::inverse(turn(clip[1], clip[0], 0)));
    // (further to the side than .75 the white of the outer eye comes through the skin at its corner)
    look.look = films::mix(look.look, (std::max)(-.75f, (std::min)(.75f, (see[0] - now[0]) / filmface::kEyes)), k_eyes);
    look.up = films::mix(look.up, (std::max)(-.8f, (std::min)(.8f, (see[1] - now[1]) / filmface::kEyesUp)), k_eyes);
    return look;
}
// An actor of ours at a moment of the shot: his bones in the model's axes and the model in the set. Also a little before its first picture
// (ms below 0): the clip a little earlier, he as far back as he sets out ahead.
struct Posed {
    Loaded* l = nullptr;
    films::Playing play; films::Pose at;
    int now = -1;
    filmmodel::M34 place;
    std::vector<filmmodel::Row> a;
    std::vector<filmmodel::M34> world;
    posture::Way way; acting::Pose look;
};
#ifdef FILM_TOUCH
void touched(const filmstage::Scene& s, const films::Cast& c, Posed& o);     // tools/stage/server.cpp: a hand on his bones
bool engine_lit(const filmstage::Scene& s, const films::Cast& c, const Posed& o);      // and Lara in the light the game has for her
#endif
bool posed(const filmstage::Scene& scene, const films::Cast& c, Posed& o) {
    o.l = model(c);
    if (!o.l) return false;
    auto& m = *o.l->m;
    filmstage::Scene s = scene;
    s.ms = (std::max)(0.f, scene.ms);
    const float ago = s.ms - scene.ms;
    films::Playing& play = o.play = films::playing(*s.shot, c.id, s.ms);
    const std::string on = play.now && !play.now->with.empty() ? play.now->with : c.id;
    films::Pose& at = o.at = filmstage::pose(s, on);
    if (!at.there) return false;
    if (ago > 0) {
        if (play.now) play.at -= ago * .001f * play.now->speed;
        filmstage::Scene next = s;
        next.ms = 1000.f / 30;
        const films::Pose q = at.turned ? at : filmstage::pose(next, on);
        for (int k = 0; k < 3; ++k) at.p[k] -= (q.p[k] - at.p[k]) * ago * .03f;
        at.walked -= (q.walked - at.walked) * ago * .03f;
    }
    const auto clip = [&](const films::Act* a) {
        if (!a) return m.moves.empty() ? -1 : 0;                      // a model of the game stands as it stands there
        int k = m.find(a->clip);
        if (k < 0 && filmgame::more(m, a->clip)) k = int(m.clip.size()) - 1;
        if (k < 0) { static std::set<std::string> told; if (told.insert(m.name + a->clip).second) log("film: %s has no move %s", m.name.c_str(), a->clip.c_str()); if (!m.moves.empty()) k = 0; }
        return k;
    };
    const int now = o.now = clip(play.now), was = play.was ? clip(play.was) : -1;
    static std::vector<filmmodel::Row> b;
    std::vector<filmmodel::Row>& a = o.a;
    const bool bones = now >= 0 && m.clip[size_t(now)].kind == 0;
    m.pose(bones ? now : -1, play.at, at.walked, a);
    if (bones && play.much < 1 && was >= 0 && m.clip[size_t(was)].kind == 0) { m.pose(was, play.before, at.walked, b); for (size_t k = 0; k < a.size(); ++k) a[k] = filmmodel::between(b[k], a[k], play.much); }
    // The support solver already supplied the vertical motion of this prop.
    if (at.turned && play.now && play.now->clip == "on_face" && !a.empty()) a[0].p[1] = 0;
    for (const films::Spin& q : s.shot->spins) {
        const size_t dot = q.part.find('.');
        if (dot == std::string::npos || q.part.compare(0, dot, c.id)) continue;
        const int k = m.bone_of(q.part.substr(dot + 1));
        if (k < 0) continue;
        const float ang = std::fmod(s.ms * .001f * q.rate / 60.f, 1.f) * 6.2831853f * .5f, y = std::sin(ang), w = std::cos(ang);
        float* r = a[size_t(k)].q;                                  // r * (0 y 0 w)
        const float n[4] = {r[0] * w - r[2] * y, r[3] * y + r[1] * w, r[0] * y + r[2] * w, r[3] * w - r[1] * y};
        memcpy(r, n, sizeof n);
    }
    filmmodel::M34& place = o.place;
    place = at.turned ? stands(at) : stands(at.p, at.yaw, c.scale);
    if (at.turned && c.scale != 1) for (auto& r : place.m) for (int k = 0; k < 3; ++k) r[k] *= c.scale;
    if (c.roll != 0) {
        filmmodel::M34 q;
        const float r = c.roll * .01745329f;
        q.m[0][0] = q.m[1][1] = std::cos(r); q.m[1][0] = std::sin(r); q.m[0][1] = -q.m[1][0]; q.m[2][2] = 1;
        for (auto& w : q.m) w[3] = 0;
        q.m[0][2] = q.m[1][2] = q.m[2][0] = q.m[2][1] = 0;
        place = place * q;
    }
    // How she carries herself. With nothing to do she stands as the game has her: then her arms hang as arms do.
    posture::Way& way = o.way;
    way = posture::Way();
    way.stands = !play.now ? 1.f : !play.was && play.now->at > 0 && play.much < 1 ? 1 - play.much : 0;
    if (c.kind == "lara") { way.body = posture::much(); posture::dress(way, posture::cloth(clothes(c))); way.skin = m.sewn;
        for (int k = 0; k < 2; ++k) way.near_[k] = films::mix(posture::kTouches, posture::kHolds, films::held(*s.shot, c.id, k ? "left" : "right", s.ms)); }
    if (m.extra) o.look = looks(s, c, m, a, place);
    m.stand(a, o.world);
    if (c.kind == "lara") upright(o.world, way);
    else if ((m.bone.size()==30 || m.bone.size()==32) && m.bone_of("Head")==5 && m.bone[9].parent==8)
        filmcast::figure(o.world.data(),m.bone.size()==32);
    else if (c.kind=="game") {
        if (const auto* r=filmcast::rig(c.model)) filmcast::player(*r,o.world);
    }
#ifdef FILM_TOUCH
    touched(s, c, o);
#endif
    return true;
}
// Whoever carries him (a seat, somebody's hand) has to be asked for that moment first: st.stood is the picture's own. What it was is given back.
struct Carried {
    std::vector<std::pair<std::string, decltype(st.stood)::mapped_type>> was;
    void to(const filmstage::Scene& s, const films::Cast& c, int deep = 0) {
        if (!s.cast || deep > 3) return;
        filmstage::Scene q = s;
        q.ms = (std::max)(0.f, s.ms);
        const films::Playing play = films::playing(*q.shot, c.id, q.ms);
        const std::string on = play.now && !play.now->with.empty() ? play.now->with : c.id;
        std::string by = films::in_hand(*q.shot, on, q.ms);
        if (by.empty()) by = films::place(*q.shot, on, q.ms).in;
        by = by.substr(0, by.find('.'));
        if (by.empty()) return;
        for (const films::Cast& o : *s.cast) {
            if (o.id != by || !ours(o)) continue;
            to(s, o, deep + 1);
            Posed p;
            if (!posed(s, o, p)) return;
            auto& kept = st.stood[by];
            bool had = false;
            for (const auto& w : was) had = had || w.first == by;
            if (!had) was.push_back({by, kept});
            kept.first = p.l->m.get();
            kept.second.resize(p.world.size());
            for (size_t k = 0; k < p.world.size(); ++k) kept.second[k] = p.place * p.world[k];
        }
    }
    ~Carried() { for (auto& w : was) st.stood[w.first] = std::move(w.second); }
};
// Her braid's matrices behind her others: where its five links are at this moment of the shot.
void braid(const filmstage::Scene& s, const films::Cast& c, const Posed& her) {
    using namespace filmbraid;
    filmmodel::M34 none;
    for (auto& r : none.m) for (float& k : r) k = 0;
    const size_t first = st.bone.size();
    st.bone.resize(first + kLinks, none);                              // `hide lara.braid`: all its corners in one point
    if (!films::shown(*s.shot, c.id + ".braid", s.ms)) return;
    const auto place = [](const filmmodel::M34& q) { return Place{{{q.m[0][0], q.m[1][0], q.m[2][0]}, {q.m[0][1], q.m[1][1], q.m[2][1]}, {q.m[0][2], q.m[1][2], q.m[2][2]}}, {q.m[0][3], q.m[1][3], q.m[2][3]}}; };
    const films::Air& air = s.shot->air;
    const auto stand = [&](const Posed& p, float ms, Stand& o) {
        for (int k = 0; k < kPieces; ++k) o.piece[k] = place(p.place * p.world[size_t(k) + 1]);
        o.floor = p.at.turned || o.piece[kHead].p.y < p.at.p[1] + .05f ? kNone : p.at.p[1];       // what she stands or lies on; none under a seat, and in a dive
        o.sea = !air.sea_of.empty() && air.sea_of == s.shot->set ? air.sea : kNone;
        o.wind = air.given >> films::Air::Wind & 1u ? blows(air.v[films::Air::Wind], air.v[films::Air::From], ms * .001f, uint32_t(s.shot->number)) : V{};     // in a room the script says none
    };
    const Past past = [&](float ms, Stand& o) {
        filmstage::Scene q = s;
        q.ms = ms;
        Carried carried;
        carried.to(q, c);
        static Posed p;
        if (!posed(q, c, p)) return false;
        stand(p, ms, o);
        return true;
    };
    const uint64_t shot = uint64_t(reinterpret_cast<uintptr_t>(s.shot)) * 31 + uint64_t(uint32_t(s.shot->number)) * 1000003 + uint64_t(s.shot->total);
    Braid& hers = st.braid[c.id];
    if (!hers.reach(shot, s.ms, *her.l->body, her.l->tie, past)) return;
    Stand now;
    stand(her, s.ms, now);
    V point[kPoints];
    hers.at(s.ms, out(now.piece[kHead], her.l->tie), point);
    Place link[kLinks];
    links(point, now.piece[kHead].r.x, link);
    const filmmodel::M34 back = filmmodel::inverse(her.place);
    float from = 0;
    for (int k = 0; k < kLinks; ++k) {
        const Mat& r = link[k].r;
        const V p = link[k].p - r.z * from;                            // the model's links lie one behind the other along z
        const filmmodel::M34 m = {{{r.x.x, r.y.x, r.z.x, p.x}, {r.x.y, r.y.y, r.z.y, p.y}, {r.x.z, r.y.z, r.z.z, p.z}}};
        st.bone[first + size_t(k)] = back * m;
        from += kLong[k];
    }
}
void own_actor(const filmstage::Scene& s, const films::Cast& c) {
    if (!films::shown(*s.shot, c.id, s.ms)) return;
    static Posed o;
    if (!posed(s, c, o)) return;
    Loaded* const l = o.l;
    auto& m = *l->m;
    const auto& play = o.play; const auto& at = o.at; const auto& place = o.place; const auto& world = o.world;
    const int now = o.now;
    const unsigned first = skin(m, world, &o.look);
    if (!m.extra) for (const films::Look& q : s.shot->looks) if (q.who == c.id) { static std::set<std::string> told; if (told.insert(c.id).second) log("film: %s cannot look at anybody: only Lara and townspeople do", c.id.c_str()); }
    if (l->body) braid(s, c, o);
    auto& kept = st.stood[c.id];
    kept.first = &m;
    kept.second.resize(world.size());
    for (size_t k = 0; k < world.size(); ++k) kept.second[k] = place * world[k];
    Item it = {l, unsigned(st.inst.size()), 1, {}};
    for (const films::Shine& h : s.shot->shines) if (h.who == c.id) {
        const float t = films::eased(s.ms / float(s.shot->total), films::Both);
        it.shine = films::mix(h.from, h.to, t);
        if (h.rise[0] >= 0) it.rise = films::mix(h.rise[0], h.rise[1], t);
    }
    it.no_pack = c.kind == "lara" && !films::shown(*s.shot, c.id + ".pack", s.ms);         // `hide lara.pack`
    float shape = -1, t = 0;
    if (now >= 0 && m.clip[size_t(now)].kind == 1) {
        const auto& k = m.clip[size_t(now)];
        uint32_t f, g;
        m.frames(now, play.at, at.walked, f, g, t);
        shape = float(st.shape.size() / 2);
        const size_t n = m.v.size() * 2, from = st.shape.size();
        st.shape.resize(from + 2 * n);
        memcpy(&st.shape[from], m.shapes.data() + (k.at + uint64_t(f) * m.v.size()) * 4, n * 4);
        memcpy(&st.shape[from + n], m.shapes.data() + (k.at + uint64_t(g) * m.v.size()) * 4, n * 4);
        memcpy(it.lo, k.lo, 12); it.lo[3] = k.span;
    }
    row(place, float(first), shape, t, float(c.seed));
#ifdef FILM_TOUCH
    if (engine_lit(s, c, o)) st.inst.back().tint[3] = 2;
#endif
    for (const films::Flat& f : s.shot->flats) if (f.who == "all" || f.who == c.id) { memcpy(st.inst.back().flat, f.rgb, 12); st.inst.back().flat[3] = f.much; }
    st.items.push_back(it);
}
void crowd(const filmstage::Scene& s, const films::Crowd& c) {
    Loaded* l = model(c.model);
    if (!l) return;
    const auto& m = *l->m;
    const int k = c.clip.empty() ? -1 : m.find(c.clip);
    constexpr int kPhases = 12;
    static std::vector<filmmodel::Row> a;
    static std::vector<filmmodel::M34> world;
    unsigned first[kPhases];
    const float sec = s.ms * .001f, gone = std::hypot(c.go[0], c.go[1]) * sec;
    for (int p = 0; p < kPhases; ++p) { const float u = k >= 0 ? float(p) / kPhases * m.seconds(k) : 0; m.pose(k, sec + u, gone + (k >= 0 ? float(p) / kPhases * m.clip[size_t(k)].span : 0), a); m.stand(a, world); first[p] = skin(m, world); }
    st.items.push_back({l, unsigned(st.inst.size()), unsigned(c.count), {}});
    uint32_t dice = c.seed * 7919u + 13u;
    const auto r = [&] { dice = dice * 1664525u + 1013904223u; return float(dice >> 8) / 16777216.f; };
    const int rows = c.rows > 0 ? c.rows : 0, along = rows ? (c.count + rows - 1) / rows : 0;
    for (int i = 0; i < c.count; ++i) {
        float x, z;
        if (rows) {
            x = films::mix(c.box[0], c.box[2], along > 1 ? float(i % along) / (along - 1) : .5f) + (r() - .5f) * c.loose;
            z = films::mix(c.box[1], c.box[3], rows > 1 ? float(i / along) / (rows - 1) : .5f) + (r() - .5f) * c.loose;
        } else { x = films::mix(c.box[0], c.box[2], r()); z = films::mix(c.box[1], c.box[3], r()); }
        const float slow = 1 + (r() - .5f) * .06f * c.loose;
        x += c.go[0] * sec * slow; z += c.go[1] * sec * slow;
        const float p[3] = {x, filmstage::ground(s.shot->set, x, z), z};
        row(stands(p, c.yaw + (r() - .5f) * 24 * c.loose, .95f + .10f * r()), float(first[int(r() * kPhases) % kPhases]), -1, 0, float(i));
        const float t = .82f + .36f * r();
        for (int q = 0; q < 3; ++q) st.inst.back().tint[q] = t;
        for (const films::Flat& f : s.shot->flats) if (f.who == "all" || f.who == c.id) { memcpy(st.inst.back().flat, f.rgb, 12); st.inst.back().flat[3] = f.much; }
    }
}
void ropes(const filmstage::Scene& s) {
    using filmmodel::Vertex;
    st.rope_v.clear(); st.rope_i.clear();
    for (const films::Rope& r : s.shot->ropes) {
        float a[3], b[3];
        if (s.ms < float(r.at) || !where(s, r.a, a) || !where(s, r.b, b)) continue;
        constexpr int N = 40, K = 7;
        const float d[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        const float sag = len * std::sqrt((std::max)(0.f, r.slack) * .375f), sec = s.ms * .001f;
        float was[3] = {}, up[3] = {0, 1, 0};
        for (int i = 0; i <= N; ++i) {
            const float t = float(i) / N, bow = 4 * t * (1 - t);
            float p[3], q[3];
            for (int k = 0; k < 3; ++k) p[k] = a[k] + d[k] * t;
            const float upright = len > 1e-3f ? std::fabs(d[1]) / len : 0;
            p[1] -= sag * bow * (1 - upright);
            p[0] += bow * (sag * upright + len * .004f) * films::wander(sec * 1.4f + t * 2, 3.f) ; p[2] += bow * (sag * upright + len * .004f) * films::wander(sec * 1.1f + t * 2, 9.f);
            for (int k = 0; k < 3; ++k) q[k] = i ? p[k] - was[k] : d[k];
            const float l = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]) + 1e-9f;
            for (float& k : q) k /= l;
            if (std::fabs(q[1]) > .95f) { up[0] = 1; up[1] = 0; }
            float x[3] = {up[1] * q[2] - up[2] * q[1], up[2] * q[0] - up[0] * q[2], up[0] * q[1] - up[1] * q[0]};
            const float m = std::sqrt(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]) + 1e-9f;
            for (float& k : x) k /= m;
            const float y[3] = {q[1] * x[2] - q[2] * x[1], q[2] * x[0] - q[0] * x[2], q[0] * x[1] - q[1] * x[0]};
            for (int j = 0; j <= K; ++j) {
                const float e = 6.2831853f * j / K, c = std::cos(e), n = std::sin(e);
                Vertex v = {};
                for (int k = 0; k < 3; ++k) { const float o = x[k] * c + y[k] * n; v.p[k] = p[k] + o * r.thick * .5f; v.n[k] = int8_t(o * 127); v.t[k] = int8_t(q[k] * 127); }
                v.t[3] = 127; v.uv[0] = float(j) / K; v.uv[1] = t * len / (std::max)(.01f, r.thick * 5); v.w[0] = 255; v.ao = 255;
                st.rope_v.push_back(v);
                if (i < N && j < K) {
                    const uint32_t o = uint32_t(st.rope_v.size() - 1);
                    for (uint32_t k : {o, o + K + 1, o + 1, o + 1, o + K + 1, o + K + 2}) st.rope_i.push_back(k);
                }
            }
            memcpy(was, p, sizeof p);
        }
    }
    if (st.rope_i.empty()) return;
    Loaded& l = st.rope;
    if (!l.m) {
        l.m = std::make_shared<filmmodel::Model>();
        filmmodel::Material m = {{.38f, .31f, .20f, 1}, .85f, 0, 0, 0, -1, filmmodel::BothSides, {}};
        l.m->mat.push_back(m); l.m->part.push_back({0, 0, 0, 0});
        l.vb = buffer(nullptr, 16, DYNAMIC); l.ib = buffer(nullptr, 16, DYNAMIC);
        corners(l); skins(l);
    }
    fill(l.vb, st.rope_v); fill(l.ib, st.rope_i);
    l.m->part[0].count = uint32_t(st.rope_i.size());
    l.m->v.resize(1);
    const unsigned first = unsigned(st.bone.size());
    st.bone.push_back(filmmodel::M34());
    st.items.push_back({&l, unsigned(st.inst.size()), 1, {}});
    row(filmmodel::M34(), float(first), -1, 0, 0);
}
void run(GLuint program, int pass, const float* key) {                 // 0 the solid ones, 1 those one sees through, 2 shadows
    if (!program || st.items.empty()) return;
    gl.BindBufferBase(SSBO, 29, st.insts); gl.BindBufferBase(SSBO, 30, st.bones); gl.BindBufferBase(SSBO, 17, st.shapes);
    gl.UseProgram(program);
    if (key) gl.ProgramUniform4fv(program, 3, 1, key);
    for (GLuint u : {kOwn, kOwnShape}) gl.BindSampler(u, 0);
    for (const Item& q : st.items) {
        gl.BindVertexArray(q.what->vao);
        gl.BindBufferBase(UBO, 12, q.what->skins);
        gl.BindTextureUnit(kOwn, q.what->colour); gl.BindTextureUnit(kOwnShape, q.what->shape);
        gl.ProgramUniform4fv(program, 2, 1, q.lo);
        if (pass < 2) { const float up[4] = {q.rise, 0, 0, 0}; gl.ProgramUniform4fv(program, 1, 1, up); }          // (the shadow view's place, which only the shadows need)
        for (const auto& p : q.what->m->part) {
            if (q.no_pack && (p.flags & filmmodel::Pack)) continue;
            const unsigned flags = q.what->m->mat[size_t(p.mat)].flags;
            if (pass < 2 && ((flags & filmmodel::Soft) != 0) != (pass == 1)) continue;
            const float u[4] = {float(q.first), float(p.mat), float(q.what->m->v.size()), q.shine};
            gl.ProgramUniform4fv(program, 0, 1, u);
            if (pass < 2) { if (flags & (filmmodel::BothSides | filmmodel::Soft)) gl.Disable(CULL); else gl.Enable(CULL); }
            gl.DrawElementsInstanced(4, GLsizei(p.count), 0x1405, reinterpret_cast<const void*>(size_t(p.first) * 4), GLsizei(q.count));
        }
    }
}

// ---------------------------------------------------------------------------------------- soft things
struct Kind {                                                       // what a word of the script means; colours are linear
    const char* name; int kind; float count, life, grow, rise, drag, spread, opacity, stretch, glow, fall, rgb[3], size;
};
const Kind kKinds[] = {
    {"dust", 0, 60, 4.5f, .45f, .10f, .9f, .6f, .20f, 0, 0, 0, {.42f, .30f, .20f}, 1}, {"smoke", 0, 70, 7, .40f, .75f, .3f, .25f, .30f, 0, 0, 0, {.10f, .10f, .105f}, 1},
    {"steam", 0, 70, 3.5f, .70f, .55f, .8f, .25f, .22f, 0, 0, 0, {.78f, .80f, .82f}, 1}, {"breath", 0, 16, 1.6f, 1.6f, .10f, 2.2f, .015f, .065f, 0, 0, 0, {.80f, .82f, .85f}, .09f},
    {"spindrift", 0, 120, 3.2f, .5f, .05f, .2f, 1.2f, .12f, 0, 0, .15f, {.80f, .84f, .90f}, 1}, {"spray", 0, 60, 1.8f, .9f, .4f, .8f, .3f, .24f, 0, 0, 1.6f, {.75f, .80f, .83f}, 1},
    {"kick", 10, 22, .75f, 2.4f, .8f, 4.2f, 1.5f, .20f, 0, 0, 1.f, {.80f, .84f, .90f}, .10f}, {"+clods", 9, 70, .62f, 0, 1.5f, .5f, 1.4f, 1, 0, 0, 9.8f, {.82f, .85f, .90f}, .0055f},
    {"crumble", 9, 90, 1.7f, 0, 0, .08f, .45f, 1, 0, 0, 9.8f, {.45f, .44f, .43f}, .010f}, {"+trail", 0, 12, 2.2f, .5f, -.55f, .5f, .15f, .07f, 0, 0, 0, {.42f, .40f, .38f}, .28f},
    {"crater_dust", 0, 130, 11, .22f, .18f, .4f, 2.5f, .16f, 0, 0, 0, {.26f, .19f, .14f}, 3}, {"fire", 1, 46, 1.1f, .2f, 1.9f, .3f, .28f, .8f, 0, 1.6f, 0, {1.9f, .70f, .13f}, .5f},
    {"torch", 1, 26, .6f, .2f, 1.3f, .3f, .05f, .8f, 0, 1.7f, 0, {1.9f, .72f, .15f}, .11f}, {"candle", 1, 8, .5f, 0, .16f, .3f, .004f, .7f, 0, 1.5f, 0, {1.9f, .85f, .25f}, .014f},
    {"sparks", 2, 70, .8f, 0, 0, 1.2f, 4.5f, 1, .025f, 7, 9.8f, {1, .55f, .16f}, .006f}, {"embers", 2, 60, 4, 0, 1.0f, .4f, .9f, 1, .010f, 5, 0, {1, .33f, .06f}, .008f},
    {"shards", 2, 60, 1.6f, 0, 0, .2f, 5, 1, .014f, 0, 9.8f, {.55f, .52f, .50f}, .016f}, {"splash", 2, 160, 1.1f, 0, 0, .3f, 1.6f, .8f, .020f, 0, 9.8f, {.70f, .76f, .80f}, .010f},
    {"snowfall", 3, 9000, 1, 0, 1.1f, 0, 22, .9f, .006f, 0, 0, {.86f, .88f, .92f}, .010f}, {"raindrops", 3, 5000, 1, 0, 8.5f, 0, 16, .35f, .022f, 0, 0, {.60f, .64f, .70f}, .003f},
    {"glow", 4, 1, 1, 0, 0, 0, 0, 1, 0, 1, 0, {1, .72f, .40f}, .5f}, {"eyes", 11, 2, 1, 0, 0, 0, .085f, 1, 0, 1.4f, 0, {.90f, .78f, .20f}, .048f},
    {"muzzle", 12, 3, 1.2f, 0, 0, 0, 0, 1, 0, 6, 0, {1, .70f, .34f}, .36f}, {"+smoke", 0, 7, 1.3f, 1.5f, .14f, 3.2f, .02f, .06f, 0, 0, 0, {.50f, .50f, .52f}, .07f},
    {"magic", 5, 420, 1.4f, 0, .35f, 0, .55f, 1, .010f, 2.2f, 0, {.42f, .10f, 1.f}, .035f}, {"jet", 5, 260, .04f, 0, 4.f, 0, .012f, 1, .02f, 2.6f, 0, {.22f, .50f, 1.6f}, .03f}, {"bubbles", 2, 70, 2.6f, 0, .55f, 1.2f, .10f, .7f, 0, 0, 0, {.62f, .74f, .80f}, .010f},
    {"ripples", 8, 7, 3.2f, 0, 0, 0, 2.4f, .55f, 0, 0, 0, {.62f, .70f, .76f}, .25f}, {"arrows", 7, 120, 2.2f, 0, 0, 0, 6, 1, .016f, 0, 0, {.06f, .05f, .045f}, .012f}, {"beam", 5, 260, .25f, 0, .5f, 0, .10f, 1, .05f, 1.6f, 0, {.60f, .75f, 1.f}, .05f},
};
struct Row { float p[4], to[4], c[4], t[4], how[4], way[4], more[4], base[4], line[4]; };
// `fx kick always on lara.foot_l`: each step of that foot, where it came down and when. Kept while the shot goes on.
struct Steps { float ms = -1, y = 0; bool falls = false; std::vector<std::array<float, 4>> hit; };
std::map<int, Steps> g_steps; int g_steps_of = INT_MIN;
bool has_spot(const filmstage::Scene& s, const std::string& who, const char* part) {
    const auto own = st.stood.find(who);
    if (own != st.stood.end()) { for (const auto& w : own->second.first->spot) if (!strcmp(part, w.name)) return true; return false; }
    const films::Pose o = filmstage::pose(s, who + "." + part);
    return o.there && o.turned;
}
struct Drawn { unsigned row; int count; bool adds; float far_; };
struct Blast { bool on = false; float u[4][4] = {}; };                         // u[3][3]: how large it is, 1 seen from a kilometre
}   // namespace

bool where(const filmstage::Scene& s, const films::Spot& q, float* m) {
    if (!q.set) return false;
    if (q.on.empty()) { memcpy(m, q.p, 12); return true; }
    if (q.on == "lens") { const auto v = filmstage::camera(s); for (int k = 0; k < 3; ++k) m[k] = v.eye[k] + q.p[k]; return true; }
    const auto own = st.stood.find(q.on);
    if (own != st.stood.end()) {
        float p[3] = {};
        int bone = -1;
        for (const auto& w : own->second.first->spot) if (q.part == w.name) { bone = w.bone; memcpy(p, w.p, 12); }
        if (bone < 0) bone = own->second.first->bone_of(q.part);
        if (bone < 0) bone = 0;
        for (int k = 0; k < 3; ++k) p[k] += q.p[k];
        own->second.second[size_t(bone)].apply(p, m);
        return true;
    }
    if (!q.part.empty() && filmstage::at_home(*s.shot)) {                 // the game's own Lara: it says where her hands are
        const films::Pose hers = filmstage::pose(s, q.on + "." + q.part);
        if (hers.there && hers.turned) { stands(hers).apply(q.p, m); return true; }
    }
    const films::Pose at = filmstage::pose(s, q.on);
    if (!at.there) return false;
    // Of people only roughly: where the thing is on somebody of 1.75 m who stands.
    static const struct { const char* part; float x, y, z; } body[] = {{"mouth", 0, 1.56f, .13f}, {"head", 0, 1.62f, .02f}, {"eyes", 0, 1.64f, .09f}, {"hand_r", .24f, .84f, .06f}, {"hand_l", -.24f, .84f, .06f}, {"hips", 0, .95f, 0},
        {"foot_r", .10f, .04f, .05f}, {"foot_l", -.10f, .04f, .05f}, {"back", 0, 1.25f, -.15f}, {"chest", 0, 1.28f, .12f}};
    float p[3] = {q.p[0], q.p[1], q.p[2]};
    for (const auto& b : body) if (q.part == b.part) { p[0] += b.x; p[1] += b.y; p[2] += b.z; }
    (at.turned ? stands(at) : stands(at.p, at.yaw)).apply(p, m);
    return true;
}
// Where a shot leaves the barrel and which way: `on lara.hand_r` means the pistol in that hand, whose muzzle lies 25 cm before the wrist.
bool muzzle(const filmstage::Scene& s, const films::Fx& f, float* tip, float* way) {
    films::Spot at = f.p, on;
    if ((at.part == "hand_r" || at.part == "hand_l") && has_spot(s, at.on, at.part == "hand_r" ? "muzzle_r" : "muzzle_l")) at.part = at.part == "hand_r" ? "muzzle_r" : "muzzle_l";
    if (!where(s, at, tip)) return false;
    float to[3];
    if (f.to.set && where(s, f.to, to)) { for (int k = 0; k < 3; ++k) way[k] = to[k] - tip[k]; }
    else {
        on = at;                                                        // a hand's fingers point down its own y; anything else looks ahead
        const bool hand = at.part.compare(0, 6, "muzzle") == 0 || at.part.compare(0, 4, "hand") == 0;
        on.p[hand ? 1 : 2] += hand ? -1.f : 1.f;
        if (!where(s, on, to)) return false;
        for (int k = 0; k < 3; ++k) way[k] = to[k] - tip[k];
    }
    const float l = std::sqrt(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
    if (l < 1e-4f) return false;
    for (int k = 0; k < 3; ++k) way[k] /= l;
    if (at.part.compare(0, 4, "hand") == 0) for (int k = 0; k < 3; ++k) tip[k] += way[k] * .17f;       // whose hands are not known better: the barrel is before them
    return true;
}
bool stands_in(const filmstage::Scene& s, const std::string& part, films::Pose& o) {
    if (!st.ok) return false;
    if (!st.posing && (st.posed != s.shot || st.posed_ms != s.ms)) pose_all(s);          // the camera asks before the picture is begun
    const size_t dot = part.find('.');
    const auto own = st.stood.find(part.substr(0, dot));
    if (own == st.stood.end()) return false;
    const std::string name = dot == std::string::npos ? std::string() : part.substr(dot + 1);
    const auto& m = *own->second.first;
    float p[3] = {};
    int bone = -1;
    for (const auto& w : m.spot) if (name == w.name) { bone = w.bone; memcpy(p, w.p, 12); }
    if (bone < 0) bone = (std::max)(0, m.bone_of(name));
    const filmmodel::M34& w = own->second.second[size_t(bone)];
    w.apply(p, o.p);
    for (int i = 0; i < 3; ++i) for (int k = 0; k < 3; ++k) o.m[i][k] = w.m[i][k];
    o.turned = o.there = true;
    o.yaw = std::atan2(o.m[0][2], o.m[2][2]) * 57.29578f;
    return true;
}
int ahead(city::Loader load) {
    if (!st.finish) {
        if (!functions(load)) return 0;
        made.later = true;
        programs();
        made.later = false;
    }
    return made.next();
}
bool open(city::Loader load, std::string& why) {
    if (st.ok) return true;
    static const char* cannot = nullptr;                               // asked for in every picture: the card does not change
    if (cannot) { why = cannot; return false; }
    if (!functions(load)) { why = cannot = "needs OpenGL 4.5"; return false; }
    programs();
    // What does not link on this card is left out, and the film goes on without it (whoever draws with one of them asks for it first).
    struct Pass { GLuint* p; const char* name; } const passes[] = {{&st.finish, "finish"}, {&st.blur, "blur"}, {&st.heaven, "sky"}, {&st.solid, "models"}, {&st.shadow, "models' shadows"}, {&st.sea, "sea"},
        {&st.fx, "dust and fire"}, {&st.blast, "cloud"}, {&st.lay, "cloud laid on"}, {&st.word, "words"}};
    for (const Pass& q : passes) if (!made.settle({q.p})) { *q.p = 0; log("film: goes on without its %s: that program does not link on this card (see above)", q.name); }
    gl.CreateVertexArrays(1, &st.empty);
    gl.GenQueries(6, st.query);
    for (GLuint* b : {&st.insts, &st.bones, &st.shapes, &st.effects}) *b = buffer(nullptr, 16, DYNAMIC);
    noise_volume();
    st.ok = true;
    return true;
}
void close() {
    if (!st.ok) return;
    for (auto& l : st.models) if (l.second.vb) drop(l.second);
    if (st.rope.vb) drop(st.rope);
    const GLuint b[4] = {st.insts, st.bones, st.shapes, st.effects}, t[6] = {st.copy, st.half, st.noise, st.last, st.lut, st.photo};
    gl.DeleteBuffers(4, b); gl.DeleteTextures(6, t); gl.DeleteVertexArrays(1, &st.empty);
    if (st.half_fb) gl.DeleteFramebuffers(1, &st.half_fb);
    if (st.soft) { gl.DeleteFramebuffers(1, &st.soft_fb); gl.DeleteTextures(1, &st.soft); }
    if (st.own_fb) { for (GLuint* f : {&st.own_fb, &st.out_fb, &st.in_fb}) gl.DeleteFramebuffers(1, f); gl.DeleteTextures(5, st.own); }
    for (auto& x : st.text) gl.DeleteTextures(1, &x.second.t);
    for (auto& x : st.sent) if (x.t) gl.DeleteTextures(1, &x.t);
    st = State();
}
// A film is over: its models and pictures go back. What stands in the live level beside it (pose_standing) keeps its own.
void forget() {
    if (!st.ok) return;
    for (auto i = st.models.begin(); i != st.models.end();) if (i->second.standing) ++i; else { if (i->second.vb) drop(i->second); i = st.models.erase(i); }
    st.stood.clear(); st.items.clear();
    st.posed = nullptr;
    if (st.own_fb) { for (GLuint* f : {&st.own_fb, &st.out_fb, &st.in_fb}) { gl.DeleteFramebuffers(1, f); *f = 0; } gl.DeleteTextures(5, st.own); for (GLuint& t : st.own) t = 0; st.own_w = st.own_h = st.out_w = st.out_h = 0; }
    if (st.copy) { const GLuint t[3] = {st.copy, st.half, st.last}; gl.DeleteTextures(3, t); gl.DeleteFramebuffers(1, &st.half_fb); st.copy = st.half = st.last = st.half_fb = 0; st.last_of = INT_MIN; st.w = st.h = 0; }
    if (st.soft) { gl.DeleteFramebuffers(1, &st.soft_fb); gl.DeleteTextures(1, &st.soft); st.soft = st.soft_fb = 0; st.soft_w = st.soft_h = 0; }
    if (st.live_depth) { gl.DeleteTextures(1, &st.live_depth); st.live_depth = 0; st.live_w = st.live_h = 0; }
    if (st.level) { gl.DeleteTextures(1, &st.level); gl.DeleteFramebuffers(1, &st.level_fb); st.level = st.level_fb = 0; }
    no_glass();
    g_steps.clear();
    st.fine = 0;                                                         // the next one begins where this one ended (known)
}

void pose_all(const filmstage::Scene& s) {
    st.items.clear(); st.inst.clear(); st.bone.clear(); st.shape.clear(); st.stood.clear();
    if (!st.ok || !s.shot) return;
    st.posed = s.shot; st.posed_ms = s.ms; st.posing = true;
    memcpy(st.base, filmstage::base(), sizeof st.base);
    // Who rides in somebody else's part comes after him.
    if (s.cast) for (int ride = 0; ride < 2; ++ride) for (const films::Cast& c : *s.cast) {
        if (!ours(c)) continue;
        const films::Playing play = films::playing(*s.shot, c.id, s.ms);
        const auto at = films::place(*s.shot, play.now && !play.now->with.empty() ? play.now->with : c.id, s.ms);
        if ((at.in.empty() && films::in_hand(*s.shot, c.id, s.ms).empty()) == (ride == 0)) own_actor(s, c);
    }
    st.posing = false;
    for (const films::Crowd& c : s.shot->crowds) crowd(s, c);
    ropes(s);
    if (st.items.empty()) return;
    fill(st.insts, st.inst); fill(st.bones, st.bone); fill(st.shapes, st.shape);
}
void cast(const float* centre) {
    if (!st.ok || st.items.empty()) return;
    gl.ProgramUniform4fv(st.shadow, 1, 1, centre);
    run(st.shadow, 2, nullptr);
}
// In a set the sky and the sea are painted after the things. What one sees through writes no depth, so it waits for them (veils_wait, veils).
namespace {
bool veils_wait = false;
void veils(const filmstage::Scene& s) {
    veils_wait = false;
    if (!st.ok || st.items.empty()) return;
    const city::Backlot here(filmstage::slot());
    Keep keep;
    double origin[3];
    city::lend(origin);
    gl.Enable(DEPTH); gl.DepthFunc(0x0203); gl.DepthMask(0);
    for (GLenum e : {SCISSOR, STENCIL, OFFSET}) gl.Disable(e);
    gl.FrontFace(0x0901); gl.CullFace(0x0405);
    gl.Enable(BLEND); gl.BlendFuncSeparate(1, 0x0303, 0, 1);
    run(st.solid, 1, s.shot->key);
}
}
void solid(const filmstage::Scene& s, const city::View&) {
    if (!st.ok || st.items.empty()) return;
    Keep keep;
    double origin[3];
    city::lend(origin);
    gl.Enable(DEPTH); gl.DepthFunc(0x0203); gl.DepthMask(1);
    for (GLenum e : {BLEND, SCISSOR, STENCIL, OFFSET}) gl.Disable(e);
    gl.FrontFace(0x0901); gl.CullFace(0x0405);
    run(st.solid, 0, s.shot->key);
    if (veils_wait) return;
    gl.Enable(BLEND); gl.BlendFuncSeparate(1, 0x0303, 0, 1); gl.DepthMask(0);
    run(st.solid, 1, s.shot->key);
}
void sky_ahead(float hour, float cloud, float rain) { skies().ahead(hour, (std::max)(sky::overcast(rain, 0), sky::dull(cloud))); }
void sky_mist(const city::View& v, float* mist) { const auto b = skies().get(v.hour, overcast(v)); if (!b) return; mist[0] = b->now.ring.x; mist[1] = b->now.ring.y; mist[2] = b->now.ring.z; }
void sky(const city::View& v) {
    if (!st.heaven) return;
    if (!st.ok) return;
    Keep keep;
    const auto b = skies().get(v.hour, overcast(v));
    if (!b) return;
    if (!st.lut) {
        gl.CreateTextures(TEX2D, 1, &st.lut); gl.TextureStorage2D(st.lut, 1, 0x881A, sky::kSW, 2 * sky::kSH);
        gl.CreateTextures(TEX2D, 1, &st.photo); gl.TextureStorage2D(st.photo, 1, 0x8C43, sky::kPhotoW, sky::kPhotoH);
        const Unpack way;
        gl.TextureSubImage2D(st.photo, 0, 0, 0, sky::kPhotoW, sky::kPhotoH, 0x1908, 0x1401, sky::kPhoto);
        for (GLuint t : {st.lut, st.photo}) { gl.TextureParameteri(t, 0x2801, 0x2601); gl.TextureParameteri(t, 0x2800, 0x2601); gl.TextureParameteri(t, 0x2802, 0x2901); gl.TextureParameteri(t, 0x2803, 0x812F); }
    }
    const int key = filmsky::Skies::key(v.hour, overcast(v));
    if (key != st.lut_of) {
        const Unpack way;
        gl.TextureSubImage2D(st.lut, 0, 0, 0, sky::kSW, sky::kSH, 0x1908, 0x1406, b->now.rgba.data());
        gl.TextureSubImage2D(st.lut, 0, 0, sky::kSH, sky::kSW, sky::kSH, 0x1908, 0x1406, skies().photo().rgba.data());
        st.lut_of = key;
    }
    sky::Look look;
    look.hour = v.hour; look.rain = v.rain; look.cloud = v.cloud; look.seconds = float(std::fmod(v.seconds, 3600.)); look.lamps = 0;
    float u[21][4] = {}, haze[4];
    sky::uniforms(b->now, skies().photo(), look, u, haze);
    sky::events(v.day, look.hour, u[4][3], u + 15);
    const float own[3] = {v.sun[0], v.sun[1], v.sun[2]};
    const bool elsewhere = std::fabs(own[0] - u[1][0]) + std::fabs(own[2] - u[1][2]) > .02f;            // a film has put the sun where it wants it
    if (elsewhere) memcpy(u[1], own, sizeof own);
    const auto at = [&](const char* n) { return gl.GetUniformLocation(st.heaven, n); };
    gl.ProgramUniform4fv(st.heaven, at("uAtm"), 21, u[0]);
    gl.ProgramUniform4fv(st.heaven, at("uRow"), 3, v.rows);
    const float lens[4] = {v.proj[0], v.proj[5], look.seconds, v.cloud}, way[4] = {-v.from[0] * (.3f + v.wind), -v.from[1] * (.3f + v.wind), elsewhere ? 1.f : 0.f, 0};
    gl.ProgramUniform4fv(st.heaven, at("uLens"), 1, lens); gl.ProgramUniform4fv(st.heaven, at("uWay"), 1, way);
    gl.ProgramUniform1i(st.heaven, at("uAtmLut"), 1); gl.ProgramUniform1i(st.heaven, at("uAtmPhoto"), 2); clouds::bind(st.heaven, false);
    GLint was[2];
    gl.GetIntegerv(0x84E0, was);
    gl.BindTextureUnit(1, st.lut); gl.BindTextureUnit(2, st.photo); gl.BindSampler(1, 0); gl.BindSampler(2, 0);
    for (GLenum e : {CULL, BLEND, SCISSOR, STENCIL, OFFSET}) gl.Disable(e);
    gl.Enable(DEPTH); gl.DepthFunc(0x0203); gl.DepthMask(0);
    gl.UseProgram(st.heaven); gl.BindVertexArray(st.empty);
    gl.DrawArraysInstanced(4, 0, 3, 1);
}
size_t pose_standing(const Standing* list, size_t n) {
    st.items.clear(); st.inst.clear(); st.bone.clear(); st.shape.clear();
    if (!st.ok) return 0;
    size_t there = 0;
    double origin[3];
    city::origin(origin);
    for (float& b : st.base) b = 0;
    static std::vector<filmmodel::Row> a;
    static std::vector<filmmodel::M34> world;
    for (size_t i = 0; i < n; ++i) {
        Loaded* l = model(list[i].model);
        if (!l) continue;
        l->standing = true;
        there |= size_t(1) << i;
        const auto& m = *l->m;
        m.pose(m.find(list[i].clip), list[i].seconds, 0, a);
        const float p[3] = {float((list[i].at[0] - origin[0]) / M), float((origin[1] - list[i].at[1]) / M), float((list[i].at[2] - origin[2]) / M)};
        m.stand(a, world);
        const unsigned first = skin(m, world);
        st.items.push_back({l, unsigned(st.inst.size()), 1, {}});
        row(stands(p, list[i].yaw, list[i].scale), float(first), -1, 0, 0);
    }
    if (st.items.empty()) return there;
    fill(st.insts, st.inst); fill(st.bones, st.bone); fill(st.shapes, st.shape);
    return there;
}
void solid_now(const city::View& v) { static const films::Shot none; filmstage::Scene s; s.shot = &none; solid(s, v); }
namespace { void soft_things(const filmstage::Scene& s, const city::View& v, unsigned depth, const Keep& keep, const double* origin, float* haze, float* wash, float* light, float* hue); }
namespace {
void pane(const filmstage::Scene& s, float* u) {
    // Room 7. The cutout glass is at 1030 in the room, behind the leading.
    // filmstage::base is the doorstep in the live depth buffer's coordinates.
    u[2] = filmstage::base()[0] + (34816 + 1030 - 58368);
    u[3] = filmstage::base()[2] + (47104 - 40960);
    const float* const p = s.shot->pane;
    u[0] = films::clamp01(films::mix(p[0], p[1], films::clamp01(s.ms / float((std::max)(1, s.shot->total)))));
    u[1] = 20 + s.ms * .001f + float(s.shot->number % 50) * 3.1f;
}
void slit(const filmstage::Scene& s, float* u) {                          // three rows for the finish
    const films::Slit& l = s.shot->slit;
    if (!l.on) return;
    const float t = films::clamp01((s.ms - float(l.from)) / float((std::max)(1, (std::min)(l.to, s.shot->total) - l.from))), a = l.yaw * .01745329f;
    for (int k = 0; k < 3; ++k) { u[k] = l.p[k] * M + filmstage::base()[k]; u[8 + k] = l.rgb[k] * l.power; }
    u[3] = 1; u[4] = std::cos(a); u[5] = 0; u[6] = -std::sin(a);         // across the way it looks
    u[7] = (std::max)(0.f, films::mix(l.wide[0], l.wide[1], t)) * .5f * M;
    u[11] = l.dark;
}
void live_depth(int w, int h, int x, int y) {
    if (st.live_w != w || st.live_h != h) {
        if (st.live_depth) gl.DeleteTextures(1, &st.live_depth);
        gl.CreateTextures(TEX2D, 1, &st.live_depth);
        gl.TextureStorage2D(st.live_depth, 1, 0x81A6, w, h);
        gl.TextureParameteri(st.live_depth, 0x2801, 0x2600); gl.TextureParameteri(st.live_depth, 0x2800, 0x2600);
        st.live_w = w; st.live_h = h;
    }
    gl.CopyTextureSubImage2D(st.live_depth, 0, 0, 0, x, y, w, h);
}
constexpr int kLevelW = 160, kLevelH = 90;
void live_small(const Keep& keep) {
    if (!st.level) {
        gl.CreateTextures(TEX2D, 1, &st.level);
        gl.TextureStorage2D(st.level, 1, 0x8C43 /*GL_SRGB8_ALPHA8*/, kLevelW, kLevelH);
        for (GLenum e : {0x2800u, 0x2801u}) gl.TextureParameteri(st.level, e, 0x2601);
        for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(st.level, e, 0x812F);
        gl.CreateFramebuffers(1, &st.level_fb);
        gl.NamedFramebufferTexture(st.level_fb, 0x8CE0, st.level, 0);
    }
    const GLboolean linear = gl.IsEnabled(0x8DB9);
    gl.Disable(0x8DB9);                                                  // the bytes as they are
    gl.BlitNamedFramebuffer(GLuint(keep.fb), st.level_fb, keep.view[0], keep.view[1], keep.view[0] + keep.view[2], keep.view[1] + keep.view[3], 0, 0, kLevelW, kLevelH, 0x4000, 0x2601);
    if (linear) gl.Enable(0x8DB9);
}
}
void soft(const filmstage::Scene& s, const city::View& v) {
    if (!st.ok || !s.shot || s.shot->fx.empty()) return;
    const city::Backlot here(filmstage::slot());
    Keep keep;
    live_depth(v.width, v.height, keep.view[0], keep.view[1]);
    double origin[3];
    city::lend(origin);
    for (GLenum e : {DEPTH, CULL, BLEND, SCISSOR, STENCIL, OFFSET}) gl.Disable(e);
    gl.DepthMask(0);
    gl.BindVertexArray(st.empty);
    room(v.width, v.height);
    live_small(keep);
    float haze[2], wash[4], light[4], hue[4];
    soft_things(s, v, st.live_depth, keep, origin, haze, wash, light, hue);
}
namespace {
// What the lens does not hold sharp, at half the size the picture is shown in (w x h): a blur has no detail that half the points could lose, and it
// looks round thirty times for each. u: the finish's rows; without it they say that all is sharp. Colour and depth are bound; so is what it made.
void unsharp(float (*u)[4], int w, int h) {
    if (u[4][0] <= 0 || u[4][1] <= 0) return;
    if (!st.blur) { u[4][0] = 0; return; }
    w = (std::max)(1, w / 2); h = (std::max)(1, h / 2);
    if (st.soft_w != w || st.soft_h != h) {
        if (st.soft) { gl.DeleteFramebuffers(1, &st.soft_fb); gl.DeleteTextures(1, &st.soft); }
        gl.CreateTextures(TEX2D, 1, &st.soft);
        gl.TextureStorage2D(st.soft, 1, 0x881A, w, h);
        for (GLenum e : {0x2800u, 0x2801u}) gl.TextureParameteri(st.soft, e, 0x2600);
        for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(st.soft, e, 0x812F);
        gl.CreateFramebuffers(1, &st.soft_fb);
        gl.NamedFramebufferTexture(st.soft_fb, 0x8CE0, st.soft, 0);
        st.soft_w = w; st.soft_h = h;
    }
    gl.ProgramUniform4fv(st.blur, 0, 14, u[0]);
    gl.BindFramebuffer(FBO, st.soft_fb);
    gl.Viewport(0, 0, w, h);
    gl.UseProgram(st.blur);
    gl.DrawArraysInstanced(4, 0, 3, 1);
    gl.BindTextureUnit(kNoise, st.soft); gl.BindSampler(kNoise, 0);
}
}
void draw(const filmstage::Scene& s, const city::View& v, unsigned depth) {
    if (!st.ok || !s.shot) return;
    const city::Backlot here(filmstage::slot());
    Keep keep;
    const unsigned slot = st.frames % 3 * 2;
    if (st.frames >= 3) {
        GLint there = 0;
        gl.GetQueryObjectiv(st.query[slot + 1], 0x8867, &there);
        if (there) {
            GLuint64 a = 0, b = 0;
            gl.GetQueryObjectui64v(st.query[slot], 0x8866, &a); gl.GetQueryObjectui64v(st.query[slot + 1], 0x8866, &b);
            st.ms = double(b - a) * 1e-6;
        }
    }
    gl.QueryCounter(st.query[slot], 0x8E28);
    ++st.frames;
    double origin[3];
    city::lend(origin);
    for (GLenum e : {DEPTH, CULL, BLEND, SCISSOR, STENCIL, OFFSET}) gl.Disable(e);
    gl.DepthMask(0);
    gl.BindVertexArray(st.empty);
    room(v.width, v.height);
    gl.BindTextureUnit(kDepth, depth); gl.BindSampler(kDepth, 0);
    const films::Shot& q = *s.shot;
    const films::View c = filmstage::camera(s);
    const float t = films::clamp01(s.ms / float(q.total));

    float haze[2] = {0, 0}, wash[4] = {}, light[4] = {}, hue[4] = {};
    soft_things(s, v, depth, keep, origin, haze, wash, light, hue);

    gl.Disable(BLEND);
    if (!st.finish) {                                                      // as it is, then
        gl.BlitNamedFramebuffer(st.own_fb, st.out_fb, 0, 0, v.width, v.height, 0, 0, st.out_w, st.out_h, 0x4000, 0x2601);
        return;
    }
    gl.CopyTextureSubImage2D(st.copy, 0, 0, 0, 0, 0, v.width, v.height);
    gl.GenerateTextureMipmap(st.copy);
    float u[14][4] = {};
    u[9][1] = st.own_w > st.out_w ? .25f * float(st.own_w) / float(st.out_w) : 0;      // half the way to the neighbours, in points of the large one
    u[9][2] = st.fine > 0 && st.fine < 1 && !st.all_the_time ? 26.f : 36.f;                    // how often the blur looks round
    u[9][0] = .055f;                                                       // the glow of a lens round what is bright
    float cloth[3] = {};
    const float much = films::curtain(q, s.ms, cloth);
    u[0][0] = q.grade.exposure * (q.expose ? films::mix(q.exposure[0], q.exposure[1], t) : 1.f); u[0][1] = q.grade.contrast; u[0][2] = q.grade.saturation; u[0][3] = q.grade.vignette;
    for (int k = 0; k < 3; ++k) { u[1][k] = q.grade.shadows[k]; u[2][k] = q.grade.lights[k]; u[3][k] = cloth[k]; }
    u[3][3] = much;
    u[4][0] = c.focus * M; u[4][1] = c.shallow; u[4][2] = c.lens; u[4][3] = float(st.mips);
    u[5][0] = q.grade.on ? 1.f : 0.f; u[5][1] = haze[0]; u[5][2] = haze[1];
    memcpy(u[6], light, sizeof light); memcpy(u[7], hue, sizeof hue); memcpy(u[8], wash, sizeof wash);
    if (q.dissolve > 0 && s.ms < float(q.dissolve) && st.last && st.last_of == q.number) {
        u[5][3] = 1 - films::eased(s.ms / float(q.dissolve), films::Both);
        gl.BindTextureUnit(kHalfUnit, st.last); gl.BindSampler(kHalfUnit, 0);
    }
    slit(s, u[10]);
    gl.BindTextureUnit(kColour, st.copy); gl.BindSampler(kColour, 0);
    unsharp(u, st.out_w, st.out_h);
    gl.ProgramUniform4fv(st.finish, 0, 14, u[0]);
    gl.BindFramebuffer(FBO, st.out_fb);
    gl.Viewport(0, 0, st.out_w, st.out_h);
    gl.UseProgram(st.finish);
    gl.DrawArraysInstanced(4, 0, 3, 1);
    if (s.next && s.next->dissolve > 0 && float(q.total) - s.ms < 120) {
        if (!st.last) {
            gl.CreateTextures(TEX2D, 1, &st.last);
            gl.TextureStorage2D(st.last, 1, 0x8C43, st.out_w, st.out_h);
            gl.TextureParameteri(st.last, 0x2801, 0x2601);
        }
        gl.CopyTextureSubImage2D(st.last, 0, 0, 0, 0, 0, st.out_w, st.out_h);
        st.last_of = s.next->number;
    }
    gl.QueryCounter(st.query[slot + 1], 0x8E28);
}
namespace {
void soft_things(const filmstage::Scene& s, const city::View& v, unsigned depth, const Keep& keep, const double* origin, float* haze, float* wash, float* light, float* hue) {
    const films::Shot& q = *s.shot;
    const films::View c = filmstage::camera(s);
    gl.BindTextureUnit(kDepth, depth); gl.BindSampler(kDepth, 0);
    // What the script asks for, as rows for the card.
    static std::vector<Row> rows;
    static std::vector<Drawn> list;
    rows.clear(); list.clear();
    Blast blast;
    haze[0] = haze[1] = 0;
    for (int i = 0; i < 4; ++i) wash[i] = light[i] = hue[i] = 0;
    const float wind[3] = {-v.from[0] * v.wind * 9, 0, -v.from[1] * v.wind * 9};
    for (const films::Fx& f : q.fx) {
        const float since = (s.ms - float(f.at)) * .001f, length = float(f.length) * .001f;
        if (since < 0) continue;
        const auto more = [&](const char* k, float other) { const auto i = f.more.find(k); return i == f.more.end() ? other : i->second; };
        float p[3] = {}, to[3] = {};
        const bool at = where(s, f.p, p), aimed = where(s, f.to, to);
        if (f.name == "blast") {                                                       // a second sun, its cloud, and the wall that runs over the ground
            const float age = since + more("age", 0), k = f.size;                          // size 1: seen from a kilometre
            blast.on = true;
            for (int i = 0; i < 3; ++i) blast.u[0][i] = p[i] * M + filmstage::base()[i];
            blast.u[0][3] = age; blast.u[3][3] = k;
            blast.u[1][0] = more("wall", age * more("speed", 150)) * k; blast.u[1][1] = more("high", 16 + 34 * (1 - std::exp(-age * .5f))) * k; blast.u[1][2] = more("wide", 26 + age * 5) * k;
            blast.u[1][3] = f.strength * more("dense", 1) * (more("wall", 1) > 0 ? 1.f : 0.f);
            const float grown = 1 - std::exp(-age * .9f);
            blast.u[2][0] = more("up", 60 + 190 * (1 - std::exp(-age * .11f))) * k; blast.u[2][1] = more("ball", (70 + 60 * grown + age * 4)) * k;
            blast.u[2][2] = more("heat", 1.7f * std::exp(-age * .22f)) * std::exp(-since * more("cool", 0)); blast.u[2][3] = f.strength * .9f;
            const float dust[3] = {.52f, .33f, .21f};
            for (int i = 0; i < 3; ++i) blast.u[3][i] = f.coloured ? std::pow(float(f.colour >> (16 - 8 * i) & 255) / 255.f, 2.2f) : dust[i];
            continue;
        }
        if (f.name == "haze" && !f.p.set) { if (since < length || length <= 0) { haze[0] = f.strength; haze[1] = more("from", 40) * M; } continue; }
        if (f.name == "wash") {                                                        // density of the storm in front of the scene
            const float k = f.strength * films::clamp01(since / (std::max)(.01f, more("in", .3f))) * films::clamp01((length - since) / (std::max)(.01f, more("out", .5f)));
            if (k > wash[3]) { wash[3] = k; for (int i = 0; i < 3; ++i) wash[i] = std::pow(float(f.colour >> (16 - 8 * i) & 255) / 255.f, 2.2f); }
            continue;
        }
        if (f.name == "flash") {                                                       // a light the lens cannot bear
            if (since > length || !at) continue;
            float e[3], n[3];
            for (int i = 0; i < 3; ++i) e[i] = p[i] * M + filmstage::base()[i] - (i == 1 ? float(origin[1]) - v.rows[7] : v.rows[4 * i + 3] - float(origin[i]));
            for (int i = 0; i < 3; ++i) n[i] = v.rows[4 * i] * e[0] - v.rows[4 * i + 1] * e[1] + v.rows[4 * i + 2] * e[2];
            const float k = f.strength * std::exp(-since * more("fades", 1.1f)) * films::clamp01(since * 30 + .2f);
            const float w = -n[2];
            light[0] = w > 1 ? .5f + .5f * v.proj[0] * n[0] / w : 9.f; light[1] = w > 1 ? .5f + .5f * v.proj[5] * n[1] / w : 9.f;
            light[2] = k; light[3] = f.size;
            const float own[3] = {1, .95f, .84f};
            for (int i = 0; i < 3; ++i) hue[i] = f.coloured ? std::pow(float(f.colour >> (16 - 8 * i) & 255) / 255.f, 2.2f) : own[i];
            hue[3] = films::clamp01((k - 1) * more("white", .35f));
            continue;
        }
        const auto find = [](const char* n) -> const Kind* { for (const Kind& k : kKinds) if (!strcmp(n, k.name)) return &k; return nullptr; };
        const Kind* const kind = find(f.name=="haze" ? "dust" : f.name.c_str());
        if (!kind) { static std::map<std::string, bool> told; if (!told[f.name]) { told[f.name] = true; log("film: no effect is called %s", f.name.c_str()); } continue; }
        if (kind->kind != 3 && !at) continue;
        if (length > 0 && since > length + kind->life * 1.4f) continue;
        // What is thrown up, breaks off or is fired: several rows, each made here, where the line of the script says so little.
        const auto part = [&](const char* name, const float* from, const float* goal, float big, float strength, float count, float t, float goes_on, uint32_t seed) -> Row& {
            const Kind& k = *find(name);
            Row r = {};
            for (int i = 0; i < 3; ++i) { r.p[i] = from[i]; r.to[i] = goal[i]; r.c[i] = f.coloured && name[0] != '+' ? std::pow(float(f.colour >> (16 - 8 * i) & 255) / 255.f, 2.2f) : k.rgb[i]; r.way[i] = wind[i]; }
            r.p[3] = k.size * big; r.to[3] = strength; r.c[3] = float(k.kind);
            const int n = (std::max)(1, (std::min)(4000, int(count)));
            r.t[0] = t; r.t[1] = goes_on; r.t[2] = float(seed); r.t[3] = float(n);
            r.how[0] = k.life; r.how[1] = k.grow; r.how[2] = k.rise; r.how[3] = k.drag;
            r.way[3] = k.spread; memcpy(r.base, filmstage::base(), 12);
            r.more[0] = k.opacity; r.more[1] = k.stretch; r.more[2] = k.glow; r.more[3] = k.fall;
            list.push_back({unsigned(rows.size()), n, k.kind == 1 || (k.kind >= 2 && k.glow > 0), std::hypot(from[0] - c.eye[0], from[1] - c.eye[1], from[2] - c.eye[2])});
            rows.push_back(r);
            return rows.back();
        };
        if (f.name == "kick") {                                                        // low and outwards, and clods that fall down again
            const auto blow = [&](const float* from, float t, uint32_t seed) {
                const float root = std::sqrt((std::max)(.05f, f.size));
                float goal[3];
                for (int i = 0; i < 3; ++i) goal[i] = from[i] + (aimed ? (to[i] - p[i]) * 1.5f : 0.f);
                Row& a = part("kick", from, goal, f.size, f.strength, f.count > 0 ? f.count : 22, t, 0, seed);
                a.how[2] *= root; a.way[3] = f.spread > 0 ? f.spread : a.way[3] * root;
                Row& b = part("+clods", from, goal, std::sqrt(root), 1, 70 * root * (std::min)(1.5f, f.strength), t, 0, seed + 7);
                b.how[2] *= root; b.way[3] *= root; b.line[3] = 1;
                if (f.coloured) memcpy(b.c, rows[rows.size() - 2].c, 12);
            };
            if (f.length < 1 << 28 || f.p.on.empty()) { blow(p, since, f.seed); continue; }
            if (g_steps_of != q.number) { g_steps.clear(); g_steps_of = q.number; }
            Steps& w = g_steps[int(&f - q.fx.data())];
            if (s.ms < w.ms || s.ms - w.ms > 400 || w.ms < 0) w = Steps();
            else if (s.ms > w.ms) {                                                      // it comes down, and stands
                const float v_ = (p[1] - w.y) / ((s.ms - w.ms) * .001f);
                if (v_ < -.25f) w.falls = true;
                else if (w.falls && v_ > -.08f) { w.falls = false; w.hit.push_back({p[0], p[1], p[2], s.ms}); }
            }
            if (s.ms != w.ms) { w.ms = s.ms; w.y = p[1]; }
            for (size_t i = w.hit.size() > 3 ? w.hit.size() - 3 : 0; i < w.hit.size(); ++i) if (s.ms - w.hit[i][3] < 1200) blow(w.hit[i].data(), (s.ms - w.hit[i][3]) * .001f, f.seed + 13 * uint32_t(i));
            continue;
        }
        if (f.name == "crumble") {                                                     // from a line: west to east, `size` metres long, or as far as `to`; and a little dust with it
            float mid[3], half[3];
            for (int i = 0; i < 3; ++i) { mid[i] = aimed ? (p[i] + to[i]) * .5f : p[i]; half[i] = aimed ? (to[i] - p[i]) * .5f : i == 0 ? f.size * .5f : 0.f; }
            const float wide = 2 * std::sqrt(half[0] * half[0] + half[1] * half[1] + half[2] * half[2]), much = (std::min)(3.f, (std::max)(.5f, std::sqrt(wide)));
            Row& a = part("crumble", mid, mid, more("grain", 1), 1, (f.count > 0 ? f.count : 90 * much) * f.strength, since, length, f.seed);
            if (f.spread > 0) a.way[3] = f.spread;
            memcpy(a.line, half, sizeof half);
            Row& b = part("+trail", mid, mid, (std::min)(1.6f, .6f + .2f * wide), f.strength, 8 + 5 * wide, since, length, f.seed + 7);
            memcpy(b.line, half, sizeof half);
            continue;
        }
        if (f.name == "eyes") {                                                        // size 1: a wolf's. Under .2 as before: one point of so many metres
            const bool one = f.size < .2f;
            const float blink = std::fmod(since + float(f.seed) * 1.73f, 3.1f + float(f.seed % 5) * .7f), shut = blink < .16f && since > .5f ? std::fabs(blink - .08f) / .08f : 1.f;
            if (since > length) continue;
            Row& a = part("eyes", p, p, one ? f.size / .36f / kind->size : f.size, f.strength, one ? 1.f : 2.f, since, 0, f.seed);
            a.how[0] = (std::min)((std::min)(films::clamp01(since / .12f), films::clamp01((length - since) / .12f)), shut);
            a.way[3] = one ? 0 : f.spread > 0 ? f.spread : kind->spread * f.size;
            if (a.how[0] <= .02f) { rows.pop_back(); list.pop_back(); }
            continue;
        }
        if (f.name == "muzzle") {                                                      // fire along the barrel for a fifteenth of a second, and smoke behind it. Its light: muzzle_light()
            float tip[3], way[3];
            if (!muzzle(s, f, tip, way)) continue;
            float goal[3], on[3];
            for (int i = 0; i < 3; ++i) { goal[i] = tip[i] + way[i]; on[i] = tip[i] + way[i] * .12f * f.size; }
            if (since < films::kFlash) {
                part("muzzle", tip, goal, f.size, f.strength, 3, since, 0, f.seed).how[1] = films::kFlash;
                part("glow", on, on, f.size, .30f * f.strength, 1, since, films::kFlash, f.seed);
            }
            part("+smoke", on, goal, std::sqrt(f.size), f.strength, 7, since, 0, f.seed + 7);
            continue;
        }
        Row r = {};
        for (int i = 0; i < 3; ++i) { r.p[i] = p[i]; r.to[i] = aimed ? to[i] : p[i]; r.c[i] = f.coloured ? std::pow(float(f.colour >> (16 - 8 * i) & 255) / 255.f, 2.2f) : kind->rgb[i]; }
        const float big = kind->kind == 3 ? 1.f : f.size;
        r.p[3] = kind->size * big; r.to[3] = f.strength; r.c[3] = float(kind->kind);
        const bool once = more("once", f.name == "shards" || f.name == "splash" ? 1.f : 0.f) > 0;
        r.t[0] = since; r.t[1] = once ? 0 : length; r.t[2] = float(f.seed);
        int n = int(f.count > 0 ? f.count : kind->count);
        n = (std::min)(n, 20000);
        r.t[3] = float(n);
        r.how[0] = more("life", kind->life); r.how[1] = more("grow", kind->grow); r.how[2] = more("rise", kind->rise * (kind->kind == 0 || kind->kind == 1 ? std::sqrt(big) : 1.f)); r.how[3] = more("drag", kind->drag);
        const float air = more("air", kind->kind == 1 ? .15f : 1.f);
        for (int i = 0; i < 3; ++i) r.way[i] = wind[i] * air;
        r.way[3] = f.spread > 0 ? f.spread : kind->spread * (kind->kind == 0 || kind->kind == 1 ? big : 1.f);
        memcpy(r.base, filmstage::base(), 12);
        r.more[0] = kind->opacity; r.more[1] = more("stretch", kind->stretch); r.more[2] = more("glow", kind->glow); r.more[3] = more("fall", kind->fall);
        if (kind->kind == 4 && length > 0 && since > length) continue;
        list.push_back({unsigned(rows.size()), n, kind->kind == 1 || (kind->kind >= 2 && r.more[2] > 0), std::hypot(p[0] - c.eye[0], p[1] - c.eye[1], p[2] - c.eye[2])});
        rows.push_back(r);
    }
    if (blast.on && st.blast && st.lay) {
        gl.BindFramebuffer(FBO, st.half_fb);
        // From far off it is a soft thing in a small part of the picture: half as fine again. And never finer than half of what is shown.
        float far_ = 0;
        for (int k = 0; k < 3; k += 2) { const float d = c.eye[k] * M + filmstage::base()[k] - blast.u[0][k]; far_ += d * d; }
        const float part = (st.out_h > 0 ? (std::min)(1.f, float(st.out_h) / float(v.height)) : 1.f) * (std::sqrt(far_) / M - blast.u[1][0] > 200 || blast.u[3][3] >= 100 ? .5f : 1.f), rows_[4] = {part, 0, 0, 0};
        gl.ProgramUniform4fv(st.lay, 0, 1, rows_);
        gl.Viewport(0, 0, (std::max)(1, int(float((std::max)(1, v.width / 2)) * part)), (std::max)(1, int(float((std::max)(1, v.height / 2)) * part)));
        gl.BindTextureUnit(kNoise, st.noise); gl.BindSampler(kNoise, 0);
        gl.ProgramUniform4fv(st.blast, 0, 4, blast.u[0]);
        gl.UseProgram(st.blast);
        gl.DrawArraysInstanced(4, 0, 3, 1);
        gl.BindFramebuffer(FBO, GLuint(keep.fb));
        gl.Viewport(keep.view[0], keep.view[1], keep.view[2], keep.view[3]);
        gl.Enable(BLEND); gl.BlendFuncSeparate(1, 0x0303, 0, 1);
        gl.BindTextureUnit(kHalfUnit, st.half); gl.BindSampler(kHalfUnit, 0);
        gl.UseProgram(st.lay);
        gl.DrawArraysInstanced(4, 0, 3, 1);
    }
    if (!rows.empty() && st.fx) {
        fill(st.effects, rows);
        gl.BindBufferBase(SSBO, 29, st.effects);
        const bool live = filmstage::at_home(q) && st.level;
        gl.BindTextureUnit(kColour, live ? st.level : 0); gl.BindSampler(kColour, 0);
        gl.Enable(BLEND); gl.BlendFuncSeparate(1, 0x0303, 0, 1);              // what only adds has no weight of its own
        gl.UseProgram(st.fx);
        std::stable_sort(list.begin(), list.end(), [](const Drawn& a, const Drawn& b) { return a.adds != b.adds ? b.adds : a.far_ > b.far_; });
        for (const Drawn& d : list) {
            const float u[4] = {float(d.row), live ? 1.f : 0.f, 0, 0};
            gl.ProgramUniform4fv(st.fx, 0, 1, u);
            gl.DrawArraysInstanced(4, 0, 6, d.count);
        }
    }

}
}   // namespace
bool whole() { return st.ok && st.finish && st.blur && st.heaven && st.solid && st.shadow && st.sea && st.fx && st.blast && st.lay && st.word; }
double milliseconds() { return st.ms; }

namespace {
// Words as one picture: white on black, as Windows sets them.
State::Text& set_text(const std::wstring& text, int px, bool serif, int wide_) {
    const std::wstring key = std::to_wstring(px) + (serif ? L"s" : L"g") + std::to_wstring(wide_) + L"|" + text;
    State::Text& t = st.text[key];
    t.used = ++st.texts;
    if (t.t) return t;
    if (st.text.size() > 24) for (auto i = st.text.begin(); i != st.text.end();) { if (i->second.used + 12 < st.texts) { gl.DeleteTextures(1, &i->second.t); i = st.text.erase(i); } else ++i; }
    bool east = false;
    for (wchar_t c : text) east = east || c > 0x1100;
    const HDC dc = CreateCompatibleDC(nullptr);
    const HFONT f = CreateFontW(-px, 0, 0, 0, serif && east ? FW_NORMAL : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, east ? (serif ? L"Batang" : L"Malgun Gothic") : serif ? L"Georgia" : L"Segoe UI");
    const HGDIOBJ was = SelectObject(dc, f);
    RECT r = {0, 0, wide_, 0};
    DrawTextW(dc, text.c_str(), -1, &r, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
    const int pad = px / 3 + 2, w = r.right + 2 * pad, h = r.bottom + 2 * pad;
    BITMAPINFO b = {};
    b.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    void* bits = nullptr;
    const HBITMAP m = CreateDIBSection(dc, &b, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (m && bits) {
        const HGDIOBJ old = SelectObject(dc, m);
        SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255));
        RECT q = {pad, pad, w - pad, h - pad};
        DrawTextW(dc, text.c_str(), -1, &q, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
        GdiFlush();
        std::vector<uint8_t> a(size_t(w) * h);
        for (size_t i = 0; i < a.size(); ++i) a[i] = static_cast<const uint8_t*>(bits)[4 * i + 1];
        gl.CreateTextures(TEX2D, 1, &t.t);
        gl.TextureStorage2D(t.t, 1, 0x8229, w, h);
        const Unpack way;
        gl.TextureSubImage2D(t.t, 0, 0, 0, w, h, 0x1903, 0x1401, a.data());
        gl.TextureParameteri(t.t, 0x2801, 0x2601);
        for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(t.t, e, 0x812F);
        t.w = w; t.h = h;
        SelectObject(dc, old);
    }
    if (m) DeleteObject(m);
    SelectObject(dc, was); DeleteObject(f); DeleteDC(dc);
    return t;
}
struct Over {                                                       // drawing over a finished picture, in its bytes as they are
    Keep keep; GLboolean linear;
    Over(int w, int h) : linear(gl.IsEnabled(0x8DB9)) {
        for (GLenum e : {DEPTH, CULL, SCISSOR, STENCIL, OFFSET}) gl.Disable(e);
        gl.Disable(0x8DB9); gl.Enable(BLEND); gl.BlendFuncSeparate(1, 0x0303, 1, 0x0303); gl.DepthMask(0);
        gl.Viewport(0, 0, w, h);
        gl.UseProgram(st.word); gl.BindVertexArray(st.empty);
    }
    ~Over() { if (linear) gl.Enable(0x8DB9); }
};
}
void letters(const std::wstring& text, float y, float size, bool serif, float much, int w, int h) {
    if (!st.ok || !st.word || text.empty() || much <= 0 || w < 8 || h < 8) return;
    const int px = (std::max)(9, int(size * h + .5f));
    const State::Text& t = set_text(text, px, serif, int(w * .80f));
    if (!t.t) return;
    const Over over(w, h);
    const float x0 = -float(t.w) / w, x1 = -x0, mid = 1 - 2 * y, half = float(t.h) / h;
    const float at[4] = {std::floor(x0 * w * .5f) * 2 / w, std::floor((mid - half) * h * .5f) * 2 / h, 0, 0};
    const float rect[4] = {at[0], at[1], at[0] + (x1 - x0), at[1] + 2 * half}, hue[4] = {.965f, .945f, .90f, much}, how[4] = {1, 1.f / t.w * (std::max)(1.f, px * .05f), 1.f / t.h * (std::max)(1.f, px * .05f), 0};
    gl.ProgramUniform4fv(st.word, 0, 1, rect); gl.ProgramUniform4fv(st.word, 1, 1, hue); gl.ProgramUniform4fv(st.word, 2, 1, how);
    gl.BindTextureUnit(kColour, t.t); gl.BindSampler(kColour, 0);
    gl.DrawArraysInstanced(4, 0, 6, 1);
}
void veil(const float* rgb, float much, float y0, float y1, int w, int h) {
    if (!st.ok || !st.word || much <= 0 || y1 <= y0) return;
    const Over over(w, h);
    const float rect[4] = {-1, 1 - 2 * y1, 1, 1 - 2 * y0}, hue[4] = {rgb[0], rgb[1], rgb[2], much}, how[4] = {};
    gl.ProgramUniform4fv(st.word, 0, 1, rect); gl.ProgramUniform4fv(st.word, 1, 1, hue); gl.ProgramUniform4fv(st.word, 2, 1, how);
    gl.DrawArraysInstanced(4, 0, 6, 1);
}
namespace {
void canvas(int w, int h, int out_w, int out_h) {                        // drawn w x h, shown out_w x out_h
    if (st.own_w == w && st.own_h == h && st.out_w == out_w && st.out_h == out_h) return;
    if (st.own_fb) { for (GLuint* f : {&st.own_fb, &st.out_fb, &st.in_fb}) gl.DeleteFramebuffers(1, f); gl.DeleteTextures(5, st.own); }
    for (GLuint* f : {&st.own_fb, &st.out_fb, &st.in_fb}) gl.CreateFramebuffers(1, f);
    gl.CreateTextures(TEX2D, 5, st.own);
    static constexpr GLenum form[5] = {0x881A /*GL_RGBA16F*/, 0x81A6, 0x81A6, 0x8C43 /*GL_SRGB8_ALPHA8*/, 0x8C43};
    int mips = 1;
    while ((out_w >> mips) >= 8 && (out_h >> mips) >= 8 && mips < 7) ++mips;
    for (int i = 0; i < 5; ++i) gl.TextureStorage2D(st.own[i], i == 4 ? mips : 1, form[i], i > 2 ? out_w : w, i > 2 ? out_h : h);
    gl.TextureParameteri(st.own[4], 0x2801, 0x2703); gl.TextureParameteri(st.own[4], 0x2800, 0x2601);
    for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(st.own[4], e, 0x812F);
    gl.NamedFramebufferTexture(st.own_fb, 0x8CE0, st.own[0], 0); gl.NamedFramebufferTexture(st.own_fb, 0x8D00, st.own[1], 0);
    gl.NamedFramebufferTexture(st.out_fb, 0x8CE0, st.own[3], 0); gl.NamedFramebufferTexture(st.in_fb, 0x8CE0, st.own[4], 0);
    st.own_w = w; st.own_h = h; st.out_w = out_w; st.out_h = out_h;
}
}
unsigned drawn(int& w, int& h) { w = st.own_w; h = st.own_h; return st.own_fb ? st.own[0] : 0; }
// The depth of the live picture, for its focus: out of the framebuffer that is bound.
void keep_depth(int w, int h) {
    if (!st.ok) return;
    const Keep keep;
    live_depth(w, h, keep.view[0], keep.view[1]);
}
// The game's own finished picture, in the colours the shot asks for, and sharp where it looks.
void regrade(const filmstage::Scene& s, int w, int h, float snow) {
    if (!st.ok || !st.finish || !s.shot || w < 16 || h < 16) return;
    const films::Shot& q = *s.shot;
    const films::View c = filmstage::camera(s);
    const bool sharp = c.focus > 0 && c.shallow > 0 && st.live_depth && st.live_w == w && st.live_h == h;
    const bool wet = q.pane[0] > 0 || q.pane[1] > 0;
    const bool deep = (sharp || wet || q.slit.on) && st.live_depth && st.live_w == w && st.live_h == h;
    if (!q.grade.on && !q.expose && !sharp && !wet && !(q.slit.on && deep)) return;
    const city::Backlot here(filmstage::slot());
    Keep keep;
    const GLboolean linear = gl.IsEnabled(0x8DB9);
    canvas(16, 16, w, h);                                                // (a set's own picture is not needed here)
    double origin[3];
    if (deep) city::lend(origin);                                       // (away() asks how the lens was: the frame of this picture)
    for (GLenum e : {DEPTH, CULL, BLEND, SCISSOR, STENCIL, OFFSET}) gl.Disable(e);
    gl.Disable(0x8DB9);                                                  // bytes over, as they are; what reads them knows that they are sRGB
    gl.BlitNamedFramebuffer(GLuint(keep.fb), st.in_fb, 0, 0, w, h, 0, 0, w, h, 0x4000, 0x2600);
    if (sharp || wet) gl.GenerateTextureMipmap(st.own[4]);
    float u[14][4] = {};
    u[0][0] = q.grade.exposure * (q.expose ? films::mix(q.exposure[0], q.exposure[1], films::clamp01(s.ms / float(q.total))) : 1.f); u[0][1] = q.grade.contrast; u[0][2] = q.grade.saturation; u[0][3] = q.grade.vignette;
    for (int k = 0; k < 3; ++k) { u[1][k] = q.grade.shadows[k]; u[2][k] = q.grade.lights[k]; }
    if (sharp) { u[4][0] = c.focus * M; u[4][1] = c.shallow; }
    u[9][2] = 36.f; u[9][3] = snow;
    u[4][2] = c.lens; u[4][3] = 1; u[5][0] = q.grade.on || q.expose ? 1.f : 0.f;
    slit(s, u[10]);
    if (deep && wet) pane(s, u[13]);
    gl.DepthMask(0);
    gl.BindVertexArray(st.empty);
    if (deep) { gl.BindTextureUnit(kDepth, st.live_depth); gl.BindSampler(kDepth, 0); }
    gl.BindTextureUnit(kColour, st.own[4]); gl.BindSampler(kColour, 0);
    unsharp(u, w, h);
    gl.ProgramUniform4fv(st.finish, 0, 14, u[0]);
    gl.Enable(0x8DB9);
    gl.BindFramebuffer(FBO, st.out_fb);
    gl.Viewport(0, 0, w, h);
    gl.UseProgram(st.finish);
    gl.DrawArraysInstanced(4, 0, 3, 1);
    gl.Disable(0x8DB9);
    gl.BlitNamedFramebuffer(st.out_fb, GLuint(keep.fb), 0, 0, w, h, 0, 0, w, h, 0x4000, 0x2600);
    if (linear) gl.Enable(0x8DB9);
}
void sheet(const filmwords::Sheet& s, int which, int w, int h) {
    if (!st.ok || !st.word || which < 0 || which >= filmwords::Parts || s.density <= 0 || s.w <= 0 || s.h <= 0 || s.bgra.size() != size_t(s.w) * size_t(s.h) || w < 8 || h < 8) return;
    auto& t = st.sent[which];
    if (!t.t || t.serial != s.serial) {
        if (t.t && (t.w != s.w || t.h != s.h)) { gl.DeleteTextures(1, &t.t); t.t = 0; }
        if (!t.t) {
            gl.CreateTextures(TEX2D, 1, &t.t);
            gl.TextureStorage2D(t.t, 1, 0x8058, s.w, s.h);
            for (GLenum e : {0x2800u, 0x2801u}) gl.TextureParameteri(t.t, e, 0x2600);
            for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(t.t, e, 0x812F);
            t.w = s.w; t.h = s.h;
        }
        const Unpack way;
        gl.TextureSubImage2D(t.t, 0, 0, 0, s.w, s.h, 0x80E1, 0x1401, s.bgra.data());
        t.serial = s.serial;
    }
    const Over over(w, h);
    const float rect[4] = {2.f * float(s.x) / float(w) - 1, 1 - 2.f * float(s.y + s.h) / float(h), 2.f * float(s.x + s.w) / float(w) - 1, 1 - 2.f * float(s.y) / float(h)};
    const float hue[4] = {1, 1, 1, s.density}, how[4] = {2, 0, 0, 0};
    gl.ProgramUniform4fv(st.word, 0, 1, rect); gl.ProgramUniform4fv(st.word, 1, 1, hue); gl.ProgramUniform4fv(st.word, 2, 1, how);
    gl.BindTextureUnit(kColour, t.t); gl.BindSampler(kColour, 0);
    gl.DrawArraysInstanced(4, 0, 6, 1);
}
namespace {
// Level water to the horizon, over what is drawn: what it mirrors and what lies in it is read out of that picture.
void sea(const filmstage::Scene& s, const city::View& v) {
    const films::Air& a = s.shot->air;
    const bool own = !a.sea_of.empty() && a.sea_of == s.shot->set, town = s.shot->set == "kingsmere";       // the town's river and harbour: always
    if ((!own && !town) || !st.sea) return;                               // (a card that cannot make it shows the set without)
    const city::Backlot here(filmstage::slot());
    const Keep keep;
    double origin[3];
    city::lend(origin);
    room(v.width, v.height);
    gl.CopyImageSubData(st.own[1], TEX2D, 0, 0, 0, 0, st.own[2], TEX2D, 0, 0, 0, 0, v.width, v.height, 1);
    gl.CopyTextureSubImage2D(st.copy, 0, 0, 0, 0, 0, v.width, v.height);
    // The light of a sun that has set still comes from just over the edge (film_stage.cpp, air()), but there is no disc to be mirrored; nor behind cloud.
    const float up = a.own_sun ? std::sin(a.sun[1] * .01745329f) : -sky::sun_dir(v.hour).y, bare = films::clamp01(up / .03f) * (1 - .85f * films::clamp01((v.cloud - .6f) / .3f));
    // The sky as it lies in the water: the same lens, looking up from as far below (its y turned over), in half the size.
    const bool glass = st.heaven && st.glass_fb;
    if (glass) {
        const Keep again;
        city::View m = v;
        for (int i = 0; i < 3; ++i) m.rows[4 * i + 1] = -m.rows[4 * i + 1];
        gl.BindFramebuffer(FBO, st.glass_fb);
        gl.Viewport(0, 0, (std::max)(1, v.width / 2), (std::max)(1, v.height / 2));
        sky(m);
    }
    const float u[8] = {own ? a.sea * M : city::kWater, own ? a.waves : .22f, own ? a.clear : .55f, (glass ? 1.f : 0.f) + (a.mirror_near ? 2.f : 0.f), a.deep[0], a.deep[1], a.deep[2], bare};
    gl.ProgramUniform4fv(st.sea, 0, 2, u);
    gl.BindTextureUnit(kDepth, st.own[2]); gl.BindSampler(kDepth, 0);
    gl.BindTextureUnit(kColour, st.copy); gl.BindSampler(kColour, 0);
    gl.BindTextureUnit(kNoise, glass ? st.glass : 0); gl.BindSampler(kNoise, 0);
    for (GLenum e : {CULL, BLEND, SCISSOR, STENCIL, OFFSET}) gl.Disable(e);
    gl.Enable(DEPTH); gl.DepthFunc(0x0203); gl.DepthMask(1);
    gl.BindVertexArray(st.empty);
    gl.UseProgram(st.sea);
    gl.DrawArraysInstanced(4, 0, 3, 1);
}
}
namespace {
// Larger than it is shown, for smooth edges, as far as the card has time for it. It begins small and grows where nobody sees the step, at a
// cut or behind a curtain; when the card cannot keep up (governor.h says so, as for the town) it gives back, and down to less than is shown.
float size_now(const filmstage::Scene& s, float most) {
    static constexpr float kSteps[] = {.6f, .75f, 1.f, 1.25f, 1.5f, 2.f};
    static double period = 0;                                            // what the monitor leaves for a picture; nobody needs more than sixty of a film
    if (period <= 0) {
        DEVMODEW m = {};
        m.dmSize = sizeof m;
        period = (std::max)(1000. / 61., 1000. / double(EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &m) && m.dmDisplayFrequency > 20 ? m.dmDisplayFrequency : 60));
    }
    LARGE_INTEGER now, rate;
    QueryPerformanceCounter(&now); QueryPerformanceFrequency(&rate);
    const double since = st.last_at.QuadPart ? double(now.QuadPart - st.last_at.QuadPart) * 1000. / double(rate.QuadPart) : 0.;
    st.last_at = now;
    if (filmstage::quality() < 2) most = (std::min)(most, 1.f);          // Low and Medium: somebody has a reason
    if (st.fine <= 0) { st.fine = (std::min)(most, st.known > 0 ? st.known : 1.f); st.roof = 9; st.calm = st.begun = 0; st.mean = 0; st.shot = INT_MIN; st.governor = Governor(); }
    ++st.calm; ++st.begun;
    const double card = filmstage::milliseconds() + st.ms;
    if (card > 0 && card < 250) st.mean = st.mean > 0 ? st.mean + (card - st.mean) / 16 : card;
    const bool cut = st.shot != s.shot->number;
    st.shot = s.shot->number;
    float to = st.fine;
    const int was = st.governor.step;
    if (st.governor.frame(card, period, since) && st.governor.step > was) {
        for (const float k : kSteps) if (k < st.fine - .01f) to = k;
        st.roof = to;
    } else if (st.calm > 36 && st.mean > 0) {                             // (thirty pictures after a change the times read are still the old ones)
        float rgb[3];
        if (cut || st.begun < 90 || films::curtain(*s.shot, s.ms, rgb) > .6f)
            for (const float k : kSteps) if (k > st.fine + .01f && k <= (std::min)(most, st.roof) + .01f && st.mean * k * k / (st.fine * st.fine) < 11 * period / 16.7) { to = k; break; }
    }
    if (st.calm > 3600) st.roof = 9;
    if (to != st.fine) {
        log("film: drawn at %.2f of what is shown, before %.2f (the card %.1f ms a picture, %.1f ms from one to the next)", to, st.fine, st.mean, since);
        st.fine = to; st.calm = 0; st.mean = 0; st.governor = Governor();
    }
    st.known = st.fine;
    return st.fine;
}
}
void all_the_time(bool yes) { st.all_the_time = yes; }
void picture(const filmstage::Scene& s, const filmstage::Moment* now, int width, int height) {
    if (!st.ok || !s.shot || width < 16 || height < 16) return;
    Keep keep;
    const int shown_w = width, shown_h = (std::min)(height, int(width / kShape) & ~1);
    const float most = shown_h <= 860 ? 2.f : shown_h <= 1200 ? 1.5f : shown_h <= 1500 ? 1.25f : 1.f, k = st.all_the_time ? (std::max)(most, 1.5f) : size_now(s, most);
    const int w = int(float(shown_w) * k + .5f) & ~1, h = int(float(shown_h) * k + .5f) & ~1;
    canvas(w, h, shown_w, shown_h);
    const GLboolean linear = gl.IsEnabled(0x8DB9);
    gl.Enable(0x8DB9);
    gl.Disable(SCISSOR);
    gl.BindFramebuffer(FBO, st.own_fb);
    gl.Viewport(0, 0, w, h);
    gl.DepthMask(1);
    const float none[4] = {0, 0, 0, 1}, far_ = 1;
    gl.ClearNamedFramebufferfv(st.own_fb, 0x1800, 0, none); gl.ClearNamedFramebufferfv(st.own_fb, 0x1801, 0, &far_);
    city::View v;
    filmstage::look_from(filmstage::camera(s), w, h, v);
    filmstage::air(*s.shot, now, s.seconds, v);
    filmstage::Moment told = {};
    if (now) told = *now;
    told.told = !now || !s.shot->air.game;
    sky_mist(v, told.mist);
    filmstage::air(*s.shot, &told, s.seconds, v);
    veils_wait = true;
    filmstage::draw(s, v);
    sky(v);
    sea(s, v);
    veils(s);
    gl.CopyImageSubData(st.own[1], TEX2D, 0, 0, 0, 0, st.own[2], TEX2D, 0, 0, 0, 0, w, h, 1);
    draw(s, v, st.own[2]);
    gl.Disable(0x8DB9);
    const GLuint to = GLuint(keep.fb);
    gl.ClearNamedFramebufferfv(to, 0x1800, 0, none);
    const int y = (height - shown_h) / 2;
    gl.BlitNamedFramebuffer(st.out_fb, to, 0, 0, shown_w, shown_h, 0, y, shown_w, y + shown_h, 0x4000, 0x2600);
    if (linear) gl.Enable(0x8DB9);
}
} }
