// See surf.h.
#include "surf.h"
#include "surf_shaders.h"
#include "swash.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <type_traits>
#include <vector>
#ifndef APIENTRY
#define APIENTRY __stdcall
#endif

namespace trmod { void log(const char* fmt, ...); namespace surf {
const char* const kRead = R"GLSL(
layout(binding=128) uniform sampler2D tTop;       // surface, signed depth (its zero is the water's edge), flow
layout(binding=130) uniform sampler2D tSkin;      // foam, stir, breaking, for how long
layout(binding=131) uniform sampler2D tLather;    // the plan of the rafts of bubbles
layout(binding=135) uniform sampler2D tGlow;      // the sea sparkle: its light, how tired it is
layout(location=111) uniform vec4 uSurf[4];       // on, time, storm, along; level, wind, the row the mesh is centred on, how much sea sparkle; the plan: corner, width, one over it; -
vec2 surfUV(vec2 p) { return (p-vec2(SURF_WEST,0.))/(SURF_DX*SURF_N); }
// how much of the water here is the grid's: all but the last strides of its three open sides
float surfShare(vec2 p) {
    if (uSurf[0].x<.5 || p.x<SURF_WEST+.3 || p.y<0. || p.y>SURF_N.y*SURF_DX) return 0.;
    float e=surfEnd(p.y)-p.x; if (e<0.) return 0.;
    return smoothstep(0.,1.,min(min(p.y,SURF_N.y*SURF_DX-p.y)/6.,e/9.));
}
float swellHere(vec2 p) { return swellAt(p.y,uSurf[0].y,vec3(uSurf[0].z,uSurf[0].w,uSurf[1].y)); }
// The crest of a wave that breaks is thrown forward over its foot and falls; after that the front is a tumbling heap.
float gRoll=0., gRise=0.; vec2 gAhead=vec2(-1.,0.);     // of the last point asked: how much of a tumbling front it is, how high on it, where it goes
vec3 surfPoint(vec2 p) {
    vec2 uv=surfUV(p); vec4 t=textureLod(tTop,uv,0.), s=textureLod(tSkin,uv,0.); vec3 o=vec3(p.x,t.x,p.y); gRoll=0.;
    if (s.z<.02 || t.y<.01) return o;
    vec2 d=normalize(vec2(-1.,0.)+.45*t.zw/(length(t.zw)+.35)), k=1./(SURF_DX*SURF_N);
    float foot=min(textureLod(tTop,uv+d*.55*k,0.).x,min(textureLod(tTop,uv+d*.95*k,0.).x,t.x)), head=max(textureLod(tTop,uv-d*.35*k,0.).x,max(textureLod(tTop,uv-d*.8*k,0.).x,t.x));
    float H=clamp(head-foot,0.,2.2), r=clamp((t.x-foot)/max(H,.02),0.,1.), big=smoothstep(.07,.22,H)*smoothstep(.02,.35,s.z);
    float flight=s.w/sqrt(max(1.5*H/9.81,.02))*.5, fall=clamp(flight,0.,1.);
    // the lip of a tall one is thrown, and falls; what tumbles after is a round roll with a ragged edge
    float lip=r*r*big*smoothstep(.30,.62,H)*(1.-smoothstep(.95,1.5,flight));
    o.xz+=d*H*1.1*lip*fall; o.y+=H*(.14*sin(3.14159*fall)*lip-.55*fall*fall*lip*r);
    float roll=big*smoothstep(.25,.8,s.w), t_=uSurf[0].y; vec2 q=p-d*1.9*min(s.w,9.);
    float lump=srfNoise(q*vec2(.9,1.5)+vec2(0.,t_*.5))-.45, along=srfNoise(vec2(q.y*2.6,t_*1.3))-.5;
    o.xz+=d*H*roll*(.62*sqrt(max(0.,r*(1.-r)))+.34*along*sqrt(r)); o.y+=H*roll*(.42*lump*r+.10*r);
    gRoll=big; gRise=r; gAhead=d;
    return o;
}
)GLSL";
namespace {
constexpr int kBroad = swash::broad * 2, kHop = 8;             // cells: of the wide bed; the strip moves by so many at once
constexpr float kAshore = 38;                                   // metres of the strip between the still sea's edge and the wall, or what was the wall
constexpr int NX = 784, NZ = 1664, kPlan = 2048, kRafts = 393216, kDrops = 24576, kBack = 3;
constexpr float DX = swash::dx / 2, kWest = swash::west / swash::metre, kWide = 61.44f, kWall = 10.f;
constexpr int kMarks = 9;                                     // of the card's clock: before and after each part
constexpr double kPace = 120;                                 // steps a second
constexpr int kGroupsX = NX / 16, kGroupsZ = NZ / 8;
constexpr ptrdiff_t kReadBytes = ptrdiff_t(swash::pixels) * 12;
static_assert(swash::width == 288 && swash::rows == 832, "swash transfer layout");

struct Gl {
#define F(ret, name, ...) ret(APIENTRY* name)(__VA_ARGS__) = nullptr;
    F(void, CreateTextures, unsigned, int, unsigned*) F(void, TextureStorage2D, unsigned, int, unsigned, int, int) F(void, TextureSubImage2D, unsigned, int, int, int, int, int, unsigned, unsigned, const void*)
    F(void, TextureParameteri, unsigned, unsigned, int) F(void, GenerateTextureMipmap, unsigned) F(void, DeleteTextures, int, const unsigned*) F(void, BindTextureUnit, unsigned, unsigned) F(void, BindSampler, unsigned, unsigned)
    F(void, ClearTexImage, unsigned, int, unsigned, unsigned, const void*) F(void, BindImageTexture, unsigned, unsigned, int, unsigned char, int, unsigned, unsigned) F(void, PixelStorei, unsigned, int)
    F(void, CreateFramebuffers, int, unsigned*) F(void, NamedFramebufferTexture, unsigned, unsigned, unsigned, int) F(void, DeleteFramebuffers, int, const unsigned*) F(void, BindFramebuffer, unsigned, unsigned)
    F(void, CreateVertexArrays, int, unsigned*) F(void, BindVertexArray, unsigned) F(void, DeleteVertexArrays, int, const unsigned*) F(void, VertexArrayElementBuffer, unsigned, unsigned)
    F(void, CreateBuffers, int, unsigned*) F(void, NamedBufferStorage, unsigned, ptrdiff_t, const void*, unsigned) F(void*, MapNamedBufferRange, unsigned, ptrdiff_t, ptrdiff_t, unsigned) F(void, DeleteBuffers, int, const unsigned*)
    F(void, CopyNamedBufferSubData, unsigned, unsigned, ptrdiff_t, ptrdiff_t, ptrdiff_t)
    F(void, BindBufferBase, unsigned, unsigned, unsigned) F(void, DrawArrays, unsigned, int, int) F(void, DrawArraysInstanced, unsigned, int, int, int) F(void, DrawElements, unsigned, int, unsigned, const void*)
    F(void, DispatchCompute, unsigned, unsigned, unsigned) F(void, MemoryBarrier, unsigned) F(void*, FenceSync, unsigned, unsigned) F(unsigned, ClientWaitSync, void*, unsigned, uint64_t) F(void, DeleteSync, void*)
    F(void, CreateQueries, unsigned, int, unsigned*) F(void, QueryCounter, unsigned, unsigned) F(void, GetQueryObjectui64v, unsigned, unsigned, uint64_t*) F(void, DeleteQueries, int, const unsigned*) F(void, Viewport, int, int, int, int) F(void, Enable, unsigned) F(void, Disable, unsigned) F(unsigned char, IsEnabled, unsigned) F(void, GetIntegerv, unsigned, int*) F(void, GetBooleanv, unsigned, unsigned char*)
    F(void, ColorMask, unsigned char, unsigned char, unsigned char, unsigned char) F(void, DepthMask, unsigned char) F(void, BlendFuncSeparate, unsigned, unsigned, unsigned, unsigned)
    F(int, GetUniformLocation, unsigned, const char*) F(unsigned, CreateShader, unsigned) F(void, ShaderSource, unsigned, int, const char* const*, const int*) F(void, CompileShader, unsigned) F(void, GetShaderiv, unsigned, unsigned, int*)
    F(void, GetShaderInfoLog, unsigned, int, int*, char*) F(unsigned, CreateProgram) F(void, AttachShader, unsigned, unsigned) F(void, LinkProgram, unsigned) F(void, GetProgramiv, unsigned, unsigned, int*)
    F(void, GetProgramInfoLog, unsigned, int, int*, char*) F(void, DeleteShader, unsigned) F(void, DeleteProgram, unsigned) F(void, UseProgram, unsigned)
    F(void, ProgramUniform4fv, unsigned, int, int, const float*) F(void, ProgramUniformMatrix4fv, unsigned, int, int, unsigned char, const float*)
#undef F
    bool load(Loader l) {
        bool all = true;
        const auto get = [&](auto& f, const char* n) { f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(l(n)); if (!f) all = false; };
#define G(n) get(n, "gl" #n);
        G(CreateTextures) G(TextureStorage2D) G(TextureSubImage2D) G(TextureParameteri) G(GenerateTextureMipmap) G(DeleteTextures) G(BindTextureUnit) G(BindSampler) G(ClearTexImage) G(BindImageTexture) G(PixelStorei)
        G(CreateFramebuffers) G(NamedFramebufferTexture) G(DeleteFramebuffers) G(BindFramebuffer) G(CreateVertexArrays) G(BindVertexArray) G(DeleteVertexArrays) G(VertexArrayElementBuffer)
        G(CreateBuffers) G(NamedBufferStorage) G(MapNamedBufferRange) G(DeleteBuffers) G(BindBufferBase) G(DrawArrays) G(DrawArraysInstanced) G(DrawElements) G(DispatchCompute) G(MemoryBarrier) G(FenceSync) G(ClientWaitSync) G(DeleteSync)
        G(CopyNamedBufferSubData)
        G(CreateQueries) G(QueryCounter) G(GetQueryObjectui64v) G(DeleteQueries) G(Viewport) G(Enable) G(Disable) G(IsEnabled) G(GetIntegerv) G(GetBooleanv) G(ColorMask) G(DepthMask) G(BlendFuncSeparate)
        G(CreateShader) G(ShaderSource) G(CompileShader) G(GetShaderiv) G(GetShaderInfoLog) G(CreateProgram) G(AttachShader) G(LinkProgram) G(GetProgramiv) G(GetProgramInfoLog) G(DeleteShader) G(DeleteProgram) G(UseProgram)
        G(GetUniformLocation) G(ProgramUniform4fv) G(ProgramUniformMatrix4fv)
#undef G
        return all;
    }
} gl;

enum What { Step, Skin, Town, Rafts, Lather, Fling, Spray, Shine, Shore, Lay, Slide, kWhat };
struct Source { const char* name; const char* vs; const char* fs; };        // a compute program has only the first
const Source kTide[2] = {{"lay", surf_glsl::kLay, nullptr}, {"slide", surf_glsl::kSlide, nullptr}};
Source text[kWhat] = {{"step", surf_glsl::kStep, nullptr}, {"skin", surf_glsl::kSkin, nullptr}, {"town", surf_glsl::kTown, nullptr}, {"rafts", surf_glsl::kRafts, nullptr},
                      {"lather", surf_glsl::kLatherVs, surf_glsl::kLatherFs}, {"fling", surf_glsl::kFling, nullptr}, {"spray", surf_glsl::kSprayVs, surf_glsl::kSprayFs}, {"shine", surf_glsl::kShine, nullptr}, {"shore", surf_glsl::kShoreVs, surf_glsl::kShoreFs}};
struct State {
    bool ok = false; unsigned p[kWhat] = {}, q[2] = {}, bed[2] = {}, wide = 0, top = 0, skin[2] = {}, glow[2] = {}, wet[2] = {}, plan = 0, fb = 0, vao = 0, net = 0, idx = 0, raft = 0, drop = 0, back = 0; int indices = 0;
    const uint8_t* mapped = nullptr; void* fence[kBack] = {}; int turn = 0, now = 0, face = 0; double last = -1, clock = 0, spin = 0; long long pictures = 0; Sea sea; float win[4] = {}, row = 0;
    float touch[16][4] = {}; int touches = 0; bool lit = false;
    unsigned transfer = 0;
    int reading = -1;
    int out = 0, laid = 0, damp = 0; float reach[64] = {}, given[kBack] = {};     // how far the strip has gone out (cells); which bed, which wet sand; how far for a level (metres); where it stood when a third was written
    unsigned clocks[4][kMarks] = {}; bool asked[4][kMarks] = {}; double spent[kMarks] = {}; int measured = 0;
} s;

unsigned program(int k, const std::string& a, const std::string& b) {
    const auto one = [&](unsigned kind, const std::string& body) {
        const char* const t[3] = {"#version 450 core\n", surf_glsl::kSwell, body.c_str()}; const unsigned q = gl.CreateShader(kind); gl.ShaderSource(q, 3, t, nullptr); gl.CompileShader(q);
        int ok = 0; gl.GetShaderiv(q, 0x8B81, &ok); if (!ok) { static char l[4000]; l[0] = 0; gl.GetShaderInfoLog(q, 3999, nullptr, l); log("surf: %s does not compile: %s", text[k].name, l); } return q;
    };
    const unsigned p = gl.CreateProgram(), v = one(b.empty() ? 0x91B9 : 0x8B31, a), f = b.empty() ? 0 : one(0x8B30, b); gl.AttachShader(p, v); if (f) gl.AttachShader(p, f); gl.LinkProgram(p);
    int ok = 0; gl.GetProgramiv(p, 0x8B82, &ok); if (!ok) { static char l[4000]; l[0] = 0; gl.GetProgramInfoLog(p, 3999, nullptr, l); log("surf: %s does not link: %s", text[k].name, l); }
    gl.DeleteShader(v); if (f) gl.DeleteShader(f); if (!ok) { gl.DeleteProgram(p); return 0; } return p;
}
unsigned plane(unsigned kind, int w, int h, int levels = 1, bool smooth = true) {
    unsigned t = 0; gl.CreateTextures(0x0DE1, 1, &t); gl.TextureStorage2D(t, levels, kind, w, h); gl.TextureParameteri(t, 0x2801, levels > 1 ? 0x2703 : smooth ? 0x2601 : 0x2600); gl.TextureParameteri(t, 0x2800, smooth ? 0x2601 : 0x2600);
    for (unsigned e : {0x2802u, 0x2803u}) gl.TextureParameteri(t, e, 0x812F); return t;
}
void show(unsigned unit, unsigned t) { gl.BindTextureUnit(unit, t); gl.BindSampler(unit, 0); }
struct Kept {                                                   // the town's pass is in the middle of its work
    int draw = 0, read = 0, vao = 0, was = 0, view[4] = {}, blend[4] = {}; unsigned char mask[4] = {}, deep = 0; bool on[6] = {};
    static constexpr unsigned what[6] = {0x0C11, 0x0BE2, 0x0B71, 0x0B44, 0x0B90, 0x8642};
    Kept() {
        gl.GetIntegerv(0x8CA6, &draw); gl.GetIntegerv(0x8CAA, &read); gl.GetIntegerv(0x85B5, &vao); gl.GetIntegerv(0x8B8D, &was); gl.GetIntegerv(0x0BA2, view); gl.GetBooleanv(0x0C23, mask); gl.GetBooleanv(0x0B72, &deep);
        gl.GetIntegerv(0x80C9, &blend[0]); gl.GetIntegerv(0x80C8, &blend[1]); gl.GetIntegerv(0x80CB, &blend[2]); gl.GetIntegerv(0x80CA, &blend[3]); for (int i = 0; i < 6; ++i) on[i] = gl.IsEnabled(what[i]) != 0;
    }
    ~Kept() {
        for (int i = 0; i < 6; ++i) if (on[i]) gl.Enable(what[i]); else gl.Disable(what[i]); gl.ColorMask(mask[0], mask[1], mask[2], mask[3]); gl.DepthMask(deep); gl.Viewport(view[0], view[1], view[2], view[3]);
        gl.BlendFuncSeparate(unsigned(blend[0]), unsigned(blend[1]), unsigned(blend[2]), unsigned(blend[3])); gl.UseProgram(unsigned(was)); gl.BindVertexArray(unsigned(vao));
        gl.BindFramebuffer(0x8CA9, unsigned(draw)); gl.BindFramebuffer(0x8CA8, unsigned(read));
    }
};
float west() { return kWest + s.out * DX; }
float level(const Sea& a) { return a.tide + .34f * a.storm * a.storm * a.storm * a.storm; }
void one_step(double at, float dt, const Sea& a, const float (*kick)[4], int kicks) {
    gl.UseProgram(s.p[Step]); show(129, s.bed[s.laid]);
    const float sea[4] = {a.storm, a.along, a.breeze, float(kicks)}; gl.ProgramUniform4fv(s.p[Step], 1, 1, sea); if (kicks) gl.ProgramUniform4fv(s.p[Step], 2, kicks, kick[0]);
    const float go[4] = {dt, 0, float(std::fmod(at, 3600.)), level(a)}; gl.ProgramUniform4fv(s.p[Step], 0, 1, go);
    show(134, s.q[s.now]); gl.BindImageTexture(0, s.q[!s.now], 0, 0, 0, 0x88B9, 0x8814); gl.DispatchCompute(kGroupsX, kGroupsZ, 1); gl.MemoryBarrier(0x08 | 0x20);
    s.now = !s.now;
}
// Everybody who asks where the strip is.
void tell_stand() { float v[4]; stand(v); for (unsigned p : s.p) if (p && gl.GetUniformLocation(p, "uStand") >= 0) gl.ProgramUniform4fv(p, 123, 1, v); }
void lay(const Sea& a) {
    tell_stand(); const float go[4] = {float(s.out), 0, 0, level(a)}; s.laid = !s.laid; gl.UseProgram(s.p[Lay]); gl.ProgramUniform4fv(s.p[Lay], 0, 1, go);
    show(134, s.wide); gl.BindImageTexture(0, s.bed[s.laid], 0, 0, 0, 0x88B9, 0x8814); gl.DispatchCompute(kGroupsX, kGroupsZ, 1); gl.MemoryBarrier(0x08 | 0x20);
}
void carry(unsigned from, unsigned to, unsigned kind, int w, int h, int by, bool water, const Sea& a) {
    const float go[4] = {float(by), water ? 1.f : 0.f, 0, level(a)}; gl.UseProgram(s.p[Slide]); gl.ProgramUniform4fv(s.p[Slide], 0, 1, go); show(134, from); gl.BindImageTexture(0, to, 0, 0, 0, 0x88B9, kind); gl.DispatchCompute(w / 16, h / 8, 1);
}
// How far out it should stand for this sea, in metres.
float wanted(const Sea& a) { const float k = std::clamp((level(a) + 2.4f) / .05f, 0.f, 62.99f); const int i = int(k); return s.reach[i] + (s.reach[i + 1] - s.reach[i]) * (k - i); }
// The strip goes after the tide. A little at a time it takes its water along; for a jump of the clock it begins anew.
void follow(const Sea& a, bool first) {
    const float want = wanted(a) / DX; int to = s.out; if (first || std::fabs(want - float(s.out)) > kHop * 1.5f) to = std::clamp(int(std::lround(want / kHop)) * kHop, 0, kBroad - NX);
    if (!first && to == s.out) return;
    if (first || std::abs(to - s.out) > 160) {
        s.out = to; lay(a); s.spin = 26; s.touches = 0;
        show(129, s.bed[s.laid]); show(130, s.bed[s.laid]); carry(s.q[s.now], s.q[!s.now], 0x8814, NX, NZ, 1 << 14, true, a); s.now = !s.now;                // (all of it from beyond the end: still water)
        for (auto& t : s.skin) gl.ClearTexImage(t, 0, 0x1908, 0x1406, nullptr); for (auto& t : s.glow) for (int l = 0; l < 8; ++l) gl.ClearTexImage(t, l, 0x8227, 0x1406, nullptr); for (auto& t : s.wet) gl.ClearTexImage(t, 0, 0x8227, 0x1406, nullptr);
        gl.MemoryBarrier(0x08 | 0x20); return;
    }
    const int by = to > s.out ? kHop : -kHop; s.out += by; lay(a); show(129, s.bed[s.laid]); show(130, s.bed[!s.laid]);
    carry(s.q[s.now], s.q[!s.now], 0x8814, NX, NZ, by, true, a); s.now = !s.now; carry(s.skin[s.face], s.skin[!s.face], 0x881A, NX, NZ, by, false, a); carry(s.glow[s.face], s.glow[!s.face], 0x822F, NX, NZ, by, false, a); s.face = !s.face;
    carry(s.wet[s.damp], s.wet[!s.damp], 0x822F, swash::width, swash::rows, by / 2, false, a); s.damp = !s.damp; gl.MemoryBarrier(0x08 | 0x20); if (s.lit) gl.GenerateTextureMipmap(s.glow[s.face]);
    for (int i = 0; i < s.touches; ++i) s.touch[i][0] -= float(by);
}
// What each part costs the card: step, skin and town, rafts and drops, the plan; the net; the spray.
void mark(int k) { const int f = int(s.pictures & 3); gl.QueryCounter(s.clocks[f][k], 0x8E28); s.asked[f][k] = true; }
void measure() {
    const int f = int(s.pictures & 3); uint64_t t[kMarks] = {}; for (int k = 0; k < kMarks; ++k) if (s.asked[f][k]) { gl.GetQueryObjectui64v(s.clocks[f][k], 0x8866, &t[k]); s.asked[f][k] = false; }
    if (!t[0] || !t[4]) return;
    for (int k = 0; k < 4; ++k) s.spent[k] += double(t[k + 1] - t[k]) * 1e-6; for (int k = 5; k < 9; k += 2) if (t[k] && t[k + 1] > t[k]) s.spent[k] += double(t[k + 1] - t[k]) * 1e-6;
    if (++s.measured < 600) return;
    log("surf: the card a picture: steps %.2f, skin %.2f, rafts %.2f, plan %.2f, net %.2f, spray %.2f ms", s.spent[0] / s.measured, s.spent[1] / s.measured, s.spent[2] / s.measured, s.spent[3] / s.measured, s.spent[5] / s.measured, s.spent[7] / s.measured);
    s.measured = 0; for (auto& v : s.spent) v = 0;
}
void close_all() {
    swash::mirror(nullptr, 0);
    if (gl.DeleteTextures) {
        for (auto f : s.fence) if (f) gl.DeleteSync(f); const unsigned t[] = {s.q[0], s.q[1], s.bed[0], s.bed[1], s.wide, s.top, s.skin[0], s.skin[1], s.wet[0], s.wet[1], s.plan, s.glow[0], s.glow[1]}; gl.DeleteTextures(13, t);
        const unsigned b[] = {s.idx, s.raft, s.drop, s.back, s.transfer}; gl.DeleteBuffers(5, b); gl.DeleteQueries(4 * kMarks, s.clocks[0]); gl.DeleteFramebuffers(1, &s.fb); const unsigned v[] = {s.vao, s.net}; gl.DeleteVertexArrays(2, v); for (unsigned p : s.p) if (p) gl.DeleteProgram(p);
    }
    s = State();
}
}

bool live() { return s.ok; }
float corner() { return s.ok ? west() : kWest; }
void stand(float (&to)[4]) { to[0] = corner(); to[1] = corner() - kWest; to[2] = to[3] = 0; }
void close() { close_all(); }
bool open(Loader load, const swash::Grid& g, const Sea& sea, std::string& why) {
    if (s.ok) return true;
    text[Lay] = kTide[0]; text[Slide] = kTide[1];
    if (!gl.CreateTextures && !gl.load(load)) { gl = Gl{}; why = "the card's functions are missing"; return false; }
    for (int k = 0; k < kWhat; ++k) if (!(s.p[k] = program(k, text[k].vs, text[k].fs ? text[k].fs : ""))) { why = "shaders"; close_all(); return false; }
    // the ground out to where the lowest ebb ends, between the solver's cells; and what stands on it
    std::vector<float> bed(size_t(kBroad) * NZ * 2);
    for (int j = 0; j < NZ; ++j) {
        const int jj = j / 2; const float fz = (j + .5f) / 2 - .5f; const int z0 = (std::max)(0, int(std::floor(fz))), z1 = (std::min)(g.nz - 1, z0 + 1); const float wz = (std::max)(0.f, fz - z0);
        for (int i = 0; i < kBroad; ++i) {
            const float fx = (i + .5f) / 2 - .5f; const int ii = (std::min)(i / 2, g.nx - 1), last = g.nx - 1, x0 = std::clamp(int(std::floor(fx)), 0, last), x1 = (std::min)(last, x0 + 1); const float wx = std::clamp(fx - x0, 0.f, 1.f);
            const auto at = [&](int x, int z) { return g.bottom[g.index(x, z)]; };
            float* o = &bed[(size_t(j) * kBroad + i) * 2];
            o[0] = (at(x0, z0) * (1 - wx) + at(x1, z0) * wx) * (1 - wz) + (at(x0, z1) * (1 - wx) + at(x1, z1) * wx) * wz; o[1] = g.bed[g.index(ii, jj)] > 8 ? 1.f : 0.f;
        }
    }
    // for every height of the sea: how far from the wall its last dry sand lies, in the middle of all rows
    for (int k = 0; k < 64; ++k) {
        std::vector<float> d; const float high = -2.4f + .05f * k;
        for (int j = 0; j < g.nz; j += 4) { int i = g.nx - 1; while (i > 0 && g.bottom[g.index(i, j)] < high) --i; d.push_back((i + 1) * 2 * DX - (float(g.end[j]) * 2 * DX - 57)); }
        std::nth_element(d.begin(), d.begin() + d.size() / 2, d.end()); s.reach[k] = std::clamp(d[d.size() / 2] - kAshore, 0.f, (kBroad - NX) * DX);
    }
    gl.PixelStorei(0x0CF5, 4); gl.PixelStorei(0x0CF2, 0);
    s.wide = plane(0x8230, kBroad, NZ, 1, false); gl.TextureSubImage2D(s.wide, 0, 0, 0, kBroad, NZ, 0x8227, 0x1406, bed.data());
    for (auto& t : s.bed) t = plane(0x8814, NX, NZ);
    for (auto& t : s.q) t = plane(0x8814, NX, NZ, 1, false);
    s.top = plane(0x881A, NX, NZ); for (auto& t : s.skin) { t = plane(0x881A, NX, NZ); gl.ClearTexImage(t, 0, 0x1908, 0x1406, nullptr); }
    for (auto& t : s.glow) { t = plane(0x822F, NX, NZ, 8); for (int l = 0; l < 8; ++l) gl.ClearTexImage(t, l, 0x8227, 0x1406, nullptr); }
    for (auto& t : s.wet) { t = plane(0x822F, swash::width, swash::rows); gl.ClearTexImage(t, 0, 0x8227, 0x1406, nullptr); }
    s.plan = plane(0x822D, kPlan, kPlan, 9); for (int l = 0; l < 9; ++l) gl.ClearTexImage(s.plan, l, 0x1903, 0x1406, nullptr); gl.TextureParameteri(s.plan, 0x84FE, 8);
    gl.CreateFramebuffers(1, &s.fb); gl.NamedFramebufferTexture(s.fb, 0x8CE0, s.plan, 0);
    const std::vector<float> none(size_t(kRafts) * 4); gl.CreateBuffers(1, &s.raft); gl.NamedBufferStorage(s.raft, ptrdiff_t(none.size() * 4), none.data(), 0); gl.CreateBuffers(1, &s.drop); gl.NamedBufferStorage(s.drop, ptrdiff_t(kDrops) * 32, none.data(), 0);
    // Keep the compute shader's scattered 12-byte stores on the card.
    // Transfer the packed field to the mapped ring in one contiguous copy.
    gl.CreateBuffers(1, &s.transfer);
    gl.NamedBufferStorage(s.transfer, kReadBytes, nullptr, 0);
    gl.CreateBuffers(1, &s.back);
    gl.NamedBufferStorage(s.back, kReadBytes * kBack, nullptr, 0x1 | 0x40 | 0x80 | 0x200);
    s.mapped = static_cast<const uint8_t*>(gl.MapNamedBufferRange(s.back, 0, kReadBytes * kBack, 0x1 | 0x40 | 0x80));
    // the net: 784 columns, and rows a cell apart near the eye, then two, then six (surf_mesh_row in home_ocean_glsl.h)
    constexpr int rows = 597; std::vector<uint32_t> ix; ix.reserve(size_t(rows - 1) * (NX - 1) * 6);
    for (int r = 0; r + 1 < rows; ++r) for (int c = 0; c + 1 < NX; ++c) { const uint32_t a = uint32_t(r) * NX + c, b = a + 1, d = a + NX, e = d + 1; for (uint32_t v : {a, d, b, b, d, e}) ix.push_back(v); }
    s.indices = int(ix.size()); gl.CreateBuffers(1, &s.idx); gl.NamedBufferStorage(s.idx, ptrdiff_t(ix.size() * 4), ix.data(), 0); gl.CreateVertexArrays(1, &s.net); gl.VertexArrayElementBuffer(s.net, s.idx); gl.CreateVertexArrays(1, &s.vao);
    gl.CreateQueries(0x8E28, 4 * kMarks, s.clocks[0]);
    if (!s.mapped) { why = "no memory to read back"; close_all(); return false; }
    s.ok = true; s.sea = sea; follow(sea, true); log("surf: %d x %d cells of %.1f cm, %d rafts, %d drops, %d triangles", NX, NZ, DX * 100, kRafts, kDrops, s.indices / 3);
    return true;
}
void step(double now, const Sea& a, bool visible, const float eye[3], const float ahead[2], unsigned swash_, unsigned spume) {
    if (!s.ok) return;
    double dt = s.last < 0 ? 0 : (std::min)(.05, (std::max)(0., now - s.last)); s.last = now; s.sea = a;
    int latest = -1;
    for (int i = 0; i < kBack; ++i) {
        const int k = (s.turn + i) % kBack;
        if (!s.fence[k]) continue;
        const unsigned r = gl.ClientWaitSync(s.fence[k], 0, 0);
        if (r != 0x911A && r != 0x911C) break;
        gl.DeleteSync(s.fence[k]); s.fence[k] = nullptr;
        latest = k;
    }
    if (latest >= 0) {
        s.reading = latest;
        swash::mirror(s.mapped + kReadBytes * latest, s.given[latest] * swash::metre);
    }
    float kick[32][4]; int kicks = 0; { swash::Kicked k[32]; const int n = swash::kicked(k, 32); for (; kicks < n; ++kicks) { const auto& f = k[kicks]; const float v[4] = {f.x / swash::metre / DX - west() / DX, f.z / swash::metre / DX, f.vx * f.power, f.vz * f.power}; memcpy(kick[kicks], v, sizeof v); } }
    if (!visible && s.spin <= 0) return;
    if (dt <= 0 && s.spin <= 0) return;
    const Kept kept; ++s.pictures; measure(); mark(0); if (const int was = s.out; true) { follow(a, false); for (int i = 0; i < kicks; ++i) kick[i][0] -= float(s.out - was); }
    if (s.spin > 0) { for (int i = 0; i < 24; ++i) { one_step(s.clock, float(1 / kPace), a, nullptr, 0); s.clock += 1 / kPace; } s.spin -= 24 / kPace; }
    if (dt > 0) { const int n = std::clamp(int(std::ceil(dt * kPace - .05)), 1, 6); dt = (std::min)(dt, n / kPace * 1.05); for (int i = 0; i < n; ++i) { one_step(s.clock, float(dt / n), a, kick, i ? 0 : kicks); s.clock += dt / n; } }
    else dt = 24 / kPace;
    mark(1); const unsigned q = s.q[s.now]; const float go[4] = {float(dt), float(s.pictures % 100000), float(std::fmod(s.clock, 3600.)), level(a)};
    show(134, q); show(129, s.bed[s.laid]);
    gl.UseProgram(s.p[Skin]); gl.ProgramUniform4fv(s.p[Skin], 0, 1, go); show(130, s.skin[s.face]); s.face = !s.face; gl.BindImageTexture(0, s.top, 0, 0, 0, 0x88B9, 0x881A); gl.BindImageTexture(1, s.skin[s.face], 0, 0, 0, 0x88B9, 0x881A); gl.DispatchCompute(kGroupsX, kGroupsZ, 1);
    if (a.glow > .004f || s.lit) {                              // the sea sparkle; once more after it has gone, so that nothing stays lit
        for (int i = 0; i < s.touches;) { s.touch[i][3] += float(dt); if (s.touch[i][3] > 1.6f) memcpy(s.touch[i], s.touch[--s.touches], 16); else ++i; }
        gl.MemoryBarrier(0x08 | 0x20); s.lit = a.glow > .004f; const int to = s.face; const float how[4] = {float(kicks), float(s.touches), a.glow, 0};
        gl.UseProgram(s.p[Shine]); gl.ProgramUniform4fv(s.p[Shine], 0, 1, go); gl.ProgramUniform4fv(s.p[Shine], 1, 1, how); if (kicks) gl.ProgramUniform4fv(s.p[Shine], 2, kicks, kick[0]); if (s.touches) gl.ProgramUniform4fv(s.p[Shine], 34, s.touches, s.touch[0]);
        show(130, s.skin[s.face]); show(135, s.glow[!to]); gl.BindImageTexture(0, s.glow[to], 0, 0, 0, 0x88B9, 0x822F); gl.DispatchCompute(kGroupsX, kGroupsZ, 1); gl.MemoryBarrier(0x08 | 0x20); gl.GenerateTextureMipmap(s.glow[to]);
    }
    gl.UseProgram(s.p[Town]); gl.ProgramUniform4fv(s.p[Town], 0, 1, go); gl.BindImageTexture(0, s.wet[s.damp], 0, 0, 0, 0x88BA, 0x822F); gl.BindImageTexture(1, swash_, 0, 1, 0, 0x88B9, 0x805B); gl.BindImageTexture(2, spume, 0, 1, 0, 0x88B9, 0x8058);
    const bool give = !s.fence[s.turn] && s.turn != s.reading;
    gl.BindBufferBase(0x90D2, 40, s.transfer);
    {
        const float at[4] = {give ? 0.f : -1.f, 0, 0, 0}; gl.ProgramUniform4fv(s.p[Town], 1, 1, at);
    }
    gl.DispatchCompute(swash::width / 16, swash::rows / 8, 1);
    gl.MemoryBarrier(0x08 | 0x20 | 0x2000 | 0x200); // texture, image, storage and buffer copy
    if (give) {
        gl.CopyNamedBufferSubData(s.transfer, s.back, 0, kReadBytes * s.turn, kReadBytes);
        s.given[s.turn] = west();
        s.fence[s.turn] = gl.FenceSync(0x9117, 0);
        s.turn = (s.turn + 1) % kBack;
    }
    mark(2);
    // the plan of the foam lies ahead of the eye, on whole texels
    const float cell = kWide / kPlan, x = std::clamp(eye[0] + ahead[0] * 17.f, west() + 8, west() + NX * DX - 8), z = std::clamp(eye[2] + ahead[1] * 17.f, 0.f, NZ * DX);
    s.win[0] = std::round((x - kWide / 2) / cell) * cell; s.win[1] = std::round((z - kWide / 2) / cell) * cell; s.win[2] = kWide; s.win[3] = 1 / kWide; s.row = std::floor(std::clamp(eye[2], 0.f, NZ * DX) / DX / 6) * 6;
    show(128, s.top); show(130, s.skin[s.face]); show(131, s.plan);
    const float many[4] = {go[0], go[1], float(kRafts), 0}, few[4] = {go[0], go[1], float(kDrops), 0};
    gl.BindBufferBase(0x90D2, 41, s.raft); gl.UseProgram(s.p[Rafts]); gl.ProgramUniform4fv(s.p[Rafts], 0, 1, many); gl.ProgramUniform4fv(s.p[Rafts], 1, 1, s.win); gl.DispatchCompute(kRafts / 64, 1, 1);
    const float wind[4] = {-a.from[0], -a.from[1], a.breeze * 13.f + a.storm * 8.f, 0};
    gl.BindBufferBase(0x90D2, 42, s.drop); gl.UseProgram(s.p[Fling]); gl.ProgramUniform4fv(s.p[Fling], 0, 1, few); gl.ProgramUniform4fv(s.p[Fling], 1, 1, s.win); gl.ProgramUniform4fv(s.p[Fling], 2, 1, wind); gl.DispatchCompute(kDrops / 64, 1, 1); gl.MemoryBarrier(0x2000);
    mark(3);
    gl.ClearTexImage(s.plan, 0, 0x1903, 0x1406, nullptr); gl.BindFramebuffer(0x8D40, s.fb); gl.Viewport(0, 0, kPlan, kPlan); for (unsigned e : {0x0C11u, 0x0B71u, 0x0B44u, 0x0B90u}) gl.Disable(e); gl.Enable(0x0BE2); gl.Enable(0x8642); gl.BlendFuncSeparate(1, 1, 1, 1); gl.ColorMask(1, 1, 1, 1); gl.DepthMask(0);
    gl.UseProgram(s.p[Lather]); gl.ProgramUniform4fv(s.p[Lather], 1, 1, s.win); gl.BindVertexArray(s.vao); gl.DrawArrays(0, 0, kRafts); gl.GenerateTextureMipmap(s.plan); mark(4);
}
void bind() { if (!s.ok) return; show(128, s.top); show(129, s.bed[s.laid]); show(130, s.skin[s.face]); show(131, s.plan); show(135, s.glow[s.face]); }
void facts(float (&to)[4][4]) {
    memset(to, 0, sizeof to); if (!s.ok) return; const float t = float(std::fmod(s.clock, 3600.));
    const float v[4][4] = {{1, t, s.sea.storm, s.sea.along}, {level(s.sea), s.sea.breeze, s.row, s.sea.glow}, {s.win[0], s.win[1], s.win[2], s.win[3]}, {}}; memcpy(to, v, sizeof v);
}
void mesh() { if (!s.ok) return; gl.BindVertexArray(s.net); mark(5); gl.DrawElements(4, s.indices, 0x1405, nullptr); mark(6); }
void touch(float x, float z, float power) {
    if (!s.ok || s.sea.glow <= .004f) return; if (s.touches == 16) { memmove(s.touch[0], s.touch[1], 15 * 16); --s.touches; }
    const float v[4] = {(x - west()) / DX, z / DX, power, 0}; memcpy(s.touch[s.touches++], v, sizeof v);
}
void shore(const float* rows, const float* back, const double corner[3], const float haze[4], unsigned deep, unsigned seen, bool encode) {
    if (!s.ok || s.sea.glow <= .004f || !deep || !seen) return; const Kept kept; const unsigned p = s.p[Shore]; float r[3][4];
    for (int i = 0; i < 3; ++i) { for (int k = 0; k < 3; ++k) r[i][k] = rows[i * 4 + k]; r[i][3] = float((double(rows[i * 4 + 3]) - corner[i]) / swash::metre); }
    // (the rows are the axes, x right, y down, z ahead: what the picture has as (x, y, z) stands at x*row0 + y*row1 + z*row2 in the town)
    const float how[4] = {s.sea.glow, float(std::fmod(s.clock, 3600.)), level(s.sea), encode ? 1.f : 0.f};
    gl.UseProgram(p); gl.ProgramUniform4fv(p, 0, 3, r[0]); gl.ProgramUniformMatrix4fv(p, 3, 1, 0, back); gl.ProgramUniform4fv(p, 7, 1, how); gl.ProgramUniform4fv(p, 8, 1, haze);
    show(128, s.top); show(135, s.glow[s.face]); show(136, deep); show(137, seen); for (unsigned e : {0x0B71u, 0x0B44u, 0x0C11u, 0x0B90u}) gl.Disable(e); gl.DepthMask(0); gl.Enable(0x0BE2); gl.BlendFuncSeparate(1, 1, 0, 1); gl.BindVertexArray(s.vao); gl.DrawArrays(4, 0, 3);
}
void spray(const float* rows, const float* proj, const double corner[3], const float sun[4], const float sun_c[4], const float sky_c[4], const float haze[4], const float fog[4], bool encode) {
    if (!s.ok) return; const Kept kept; const unsigned p = s.p[Spray]; float r[3][4];
    for (int i = 0; i < 3; ++i) { for (int k = 0; k < 3; ++k) r[i][k] = rows[i * 4 + k]; r[i][3] = float((double(rows[i * 4 + 3]) - corner[i]) / swash::metre); }
    float lit[5][4]; memcpy(lit[0], sun, 16); memcpy(lit[1], sun_c, 16); memcpy(lit[2], sky_c, 16); memcpy(lit[3], haze, 16); memcpy(lit[4], fog, 16); lit[3][3] = encode ? 1.f : 0.f;
    gl.UseProgram(p); gl.ProgramUniform4fv(p, 0, 3, r[0]); gl.ProgramUniformMatrix4fv(p, 3, 1, 0, proj); gl.ProgramUniform4fv(p, 7, 5, lit[0]); const float more[4] = {s.sea.glow, 0, 0, 0}; gl.ProgramUniform4fv(p, 12, 1, more); show(135, s.glow[s.face]); gl.BindBufferBase(0x90D2, 42, s.drop);
    gl.Enable(0x0B71); gl.DepthMask(0); gl.Enable(0x0BE2); gl.Disable(0x0B44); gl.BlendFuncSeparate(0x0302, 0x0303, 1, 0x0303); gl.BindVertexArray(s.vao); mark(7); gl.DrawArraysInstanced(5, 0, 4, kDrops); mark(8);
}
void words(const std::string& folder, bool out) {
    if (!s.ok) return;
    for (int k = 0; k < kWhat; ++k) {
        std::string t[2]; bool any = false;
        for (int i = 0; i < 2; ++i) {
            const char* own = i ? text[k].fs : text[k].vs; if (!own) continue; const std::string file = folder + text[k].name + (i ? "_fs.glsl" : text[k].fs ? "_vs.glsl" : ".glsl"); t[i] = own;
            if (out) { std::ofstream(file, std::ios::binary) << own; continue; }
            std::ifstream f(file, std::ios::binary); if (!f) continue; t[i].assign(std::istreambuf_iterator<char>(f), {}); any = true;
        }
        if (out || !any) continue;
        const unsigned p = program(k, t[0], t[1]); log("surf: %s in other words: %s", text[k].name, p ? "taken" : "refused"); if (p) { gl.DeleteProgram(s.p[k]); s.p[k] = p; tell_stand(); }
    }
}
}}
