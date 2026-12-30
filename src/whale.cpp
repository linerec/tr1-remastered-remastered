// See whale.h.
#include "whale.h"
#include "whale_shaders.h"
#include "sea_glow.h" // JOY voice
#include "sea_show.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <type_traits>
#include <vector>
#ifndef APIENTRY
#define APIENTRY __stdcall
#endif

namespace trmod { void log(const char* fmt, ...); namespace whale { namespace {
struct Gl {
#define F(ret, name, ...) ret(APIENTRY* name)(__VA_ARGS__) = nullptr;
    F(void, CreateBuffers, int, unsigned*) F(void, NamedBufferStorage, unsigned, ptrdiff_t, const void*, unsigned) F(void, NamedBufferSubData, unsigned, ptrdiff_t, ptrdiff_t, const void*) F(void, DeleteBuffers, int, const unsigned*)
    F(void, BindBufferBase, unsigned, unsigned, unsigned) F(void, CreateVertexArrays, int, unsigned*) F(void, BindVertexArray, unsigned) F(void, DeleteVertexArrays, int, const unsigned*) F(void, VertexArrayElementBuffer, unsigned, unsigned)
    F(void, DrawArrays, unsigned, int, int) F(void, DrawArraysInstanced, unsigned, int, int, int) F(void, DrawElements, unsigned, int, unsigned, const void*) F(void, BindTextureUnit, unsigned, unsigned) F(void, BindSampler, unsigned, unsigned)
    F(void, Enable, unsigned) F(void, Disable, unsigned) F(unsigned char, IsEnabled, unsigned) F(void, GetIntegerv, unsigned, int*) F(void, GetBooleanv, unsigned, unsigned char*) F(void, DepthMask, unsigned char) F(void, DepthFunc, unsigned)
    F(void, BlendFuncSeparate, unsigned, unsigned, unsigned, unsigned) F(void, BindFramebuffer, unsigned, unsigned) F(void, Viewport, int, int, int, int) F(unsigned, CreateShader, unsigned) F(void, ShaderSource, unsigned, int, const char* const*, const int*) F(void, CompileShader, unsigned) F(void, GetShaderiv, unsigned, unsigned, int*)
    F(void, GetShaderInfoLog, unsigned, int, int*, char*) F(unsigned, CreateProgram) F(void, AttachShader, unsigned, unsigned) F(void, LinkProgram, unsigned) F(void, GetProgramiv, unsigned, unsigned, int*) F(void, GetProgramInfoLog, unsigned, int, int*, char*)
    F(void, DeleteShader, unsigned) F(void, DeleteProgram, unsigned) F(void, UseProgram, unsigned) F(void, ProgramUniform4fv, unsigned, int, int, const float*) F(void, ProgramUniformMatrix4fv, unsigned, int, int, unsigned char, const float*)
#undef F
    bool load(Loader l) {
        bool all = true; const auto get = [&](auto& f, const char* n) { f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(l(n)); if (!f) all = false; };
#define G(n) get(n, "gl" #n);
        G(CreateBuffers) G(NamedBufferStorage) G(NamedBufferSubData) G(DeleteBuffers) G(BindBufferBase) G(CreateVertexArrays) G(BindVertexArray) G(DeleteVertexArrays) G(VertexArrayElementBuffer) G(DrawArrays) G(DrawArraysInstanced) G(DrawElements)
        G(BindTextureUnit) G(BindSampler) G(Enable) G(Disable) G(IsEnabled) G(GetIntegerv) G(GetBooleanv) G(DepthMask) G(DepthFunc) G(BlendFuncSeparate) G(BindFramebuffer) G(Viewport) G(CreateShader) G(ShaderSource) G(CompileShader) G(GetShaderiv) G(GetShaderInfoLog) G(CreateProgram)
        G(AttachShader) G(LinkProgram) G(GetProgramiv) G(GetProgramInfoLog) G(DeleteShader) G(DeleteProgram) G(UseProgram) G(ProgramUniform4fv) G(ProgramUniformMatrix4fv)
#undef G
        return all;
    }
} gl;
struct Kept {
    int vao = 0, was = 0, blend[4] = {}, func = 0; unsigned char deep = 0; bool on[4] = {}; static constexpr unsigned what[4] = {0x0BE2, 0x0B71, 0x0B44, 0x0B90};
    Kept() { gl.GetIntegerv(0x85B5, &vao); gl.GetIntegerv(0x8B8D, &was); gl.GetIntegerv(0x0B74, &func); gl.GetBooleanv(0x0B72, &deep); for (int i = 0; i < 4; ++i) { gl.GetIntegerv(unsigned(i == 0 ? 0x80C9 : i == 1 ? 0x80C8 : i == 2 ? 0x80CB : 0x80CA), &blend[i]); on[i] = gl.IsEnabled(what[i]) != 0; } }
    ~Kept() { for (int i = 0; i < 4; ++i) if (on[i]) gl.Enable(what[i]); else gl.Disable(what[i]); gl.DepthMask(deep); gl.DepthFunc(unsigned(func)); gl.BlendFuncSeparate(unsigned(blend[0]), unsigned(blend[1]), unsigned(blend[2]), unsigned(blend[3])); gl.UseProgram(unsigned(was)); gl.BindVertexArray(unsigned(vao)); }
};

// ---- the show: what the two of them do, second by second ----
constexpr double kPi = 3.14159265358979; constexpr int kRate = 20, kMany = 1760;                     // 88 seconds
constexpr float kFall = 4.24f, kUnit = 46.f, kLong = 72.f, kCalf = 17.f;                                           // slower than a stone: so great a thing takes its time
constexpr float kLeap = 20.5f, kSpan = 6.95f * 1.2511f, kTail = 43.f, kSmall = 56.f, kEnd = 76.f;   // seconds
struct V { float x = 0, y = 0, z = 0; };
V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; } V operator*(V a, float k) { return {a.x * k, a.y * k, a.z * k}; }
V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
struct Pose { float at[4] = {}, fore[4] = {1, 0, 0, 0}, back[4] = {0, 1, 0, 0}, bend[4] = {}, more[4] = {}; };
struct Key { float t, v; };
float ease(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }
float up(float x, float a, float b) { return ease((x - a) / (b - a)); }
template <int N> float curve(const Key (&k)[N], float t) {                                            // smooth through the points, without overshoot
    if (t <= k[0].t) return k[0].v; if (t >= k[N - 1].t) return k[N - 1].v; int i = 0; while (t > k[i + 1].t) ++i;
    const auto slope = [&](int a) { if (a <= 0 || a >= N - 1) return 0.f; const float l = (k[a].v - k[a - 1].v) / (k[a].t - k[a - 1].t), r = (k[a + 1].v - k[a].v) / (k[a + 1].t - k[a].t); return l * r <= 0 ? 0.f : 2 * l * r / (l + r); };
    const float h = k[i + 1].t - k[i].t, u = (t - k[i].t) / h, a = slope(i) * h, b = slope(i + 1) * h, d = k[i + 1].v - k[i].v;
    return k[i].v + u * (a + u * (3 * d - 2 * a - b + u * (a + b - 2 * d)));
}
void turn(Pose& p, float heading, float pitch, float roll) {
    const float ch = std::cos(heading), sh = std::sin(heading), cp = std::cos(pitch), sp = std::sin(pitch); const V f{cp * ch, sp, cp * sh}, u{-sp * ch, cp, -sp * sh}, s = cross(f, u), b = u * std::cos(roll) + s * std::sin(roll);
    p.fore[0] = f.x; p.fore[1] = f.y; p.fore[2] = f.z; p.back[0] = b.x; p.back[1] = b.y; p.back[2] = b.z;
}
struct Stage { float x = 0, z = 0, sea = 0; };                                                        // where she stood when it began
// one leap; s: seconds since the snout broke the surface, for a whale of 46 metres
void leap(Pose& p, float s, float L, float x, float z, float heading, float sea) {
    static constexpr Key pitch[] = {{-1.5f, 1.24f}, {0, 1.17f}, {2.2f, .98f}, {4.4f, .64f}, {6.0f, .30f}, {7.0f, .06f}, {8.2f, -.10f}, {10.f, -.30f}}, roll[] = {{0, .62f}, {2.2f, .86f}, {4.4f, 1.34f}, {6.0f, 2.05f}, {7.0f, 2.52f}, {8.5f, 2.75f}},
        arch[] = {{0, .10f}, {2.4f, .42f}, {4.6f, .62f}, {6.6f, .30f}, {8.f, -.10f}}, side[] = {{0, .0f}, {2.4f, .30f}, {4.4f, .62f}, {6.4f, .40f}, {8.f, .0f}}, tail[] = {{-1.2f, -.9f}, {-.4f, .9f}, {.6f, -.5f}, {2.f, .30f}, {4.4f, 1.15f}, {6.6f, .45f}, {8.f, 0}},
        lu[] = {{0, -.55f}, {1.6f, -.25f}, {3.2f, .42f}, {4.6f, .78f}, {6.f, .55f}, {7.4f, .05f}}, ls[] = {{0, .95f}, {2.f, .55f}, {4.f, .10f}, {5.6f, -.06f}, {7.4f, .25f}}, ru[] = {{0, -.62f}, {2.f, -.30f}, {4.4f, .05f}, {6.2f, .30f}, {7.4f, .05f}}, rs[] = {{0, 1.0f}, {2.4f, .62f}, {4.6f, .40f}, {6.6f, .10f}, {7.6f, .2f}};
    const float scale = L / kUnit, slow = std::sqrt(scale), t = s / slow, top = 4.4f, rise = .42f * kUnit; float y = rise - .5f * kFall * (t - top) * (t - top); const float hit = 6.95f, at_hit = rise - .5f * kFall * (hit - top) * (hit - top), fast = kFall * (hit - top);
    if (t > hit) y = at_hit - fast * (1 - std::exp(-(t - hit) * 1.15f)) / 1.15f * 1.30f;                  // the water takes it in
    const float go = (t - top) * (t < hit ? 5.6f : 5.6f * std::exp(-(t - hit) * .5f)) + (t > hit ? (hit - top) * 5.6f * (1 - std::exp(-(t - hit) * .5f)) : 0);
    p.at[0] = x + std::cos(heading) * go * scale; p.at[2] = z + std::sin(heading) * go * scale; p.at[1] = sea + y * scale; p.at[3] = L;
    turn(p, heading, curve(pitch, t), curve(roll, t)); p.bend[0] = curve(arch, t); p.bend[1] = curve(side, t); p.bend[2] = curve(tail, t); p.bend[3] = curve(side, t) * .9f;
    p.fore[3] = curve(ru, t); p.back[3] = curve(rs, t); p.more[0] = curve(lu, t); p.more[1] = curve(ls, t);
    p.more[2] = (.75f + .35f * up(t, 0, 2)) * (1 - .8f * up(t, 7.2f, 11.f)); p.more[3] = 1.25f * std::exp(-std::max(0.f, t - .8f) * .16f);
}
constexpr float kHeading = -1.87f;                                                                     // along the shore, away from the pier, a little toward her
Pose mother(const Stage& g, float t) {
    Pose p; p.at[3] = kLong; const float beat = std::sin(t * 1.35f);
    if (t < kLeap - 2) {                                                                                 // under the water, across her view, and then down
        const float way = 74 - 9.6f * t, dx = 31 + .0052f * way * way, slope = .0104f * way, sink = up(t, 12.2f, 17.f); p.at[0] = g.x + dx; p.at[2] = g.z + way; p.at[1] = g.sea - 5.4f - 1.1f * std::sin(t * .45f) - 24 * sink;
        turn(p, std::atan2(-1.f, -slope), -.55f * sink + .05f * beat, .28f * std::sin(t * .31f + .6f)); p.bend[0] = .10f * beat; p.bend[2] = .75f * std::sin(t * 1.35f - .9f); p.bend[1] = -.14f; p.fore[3] = p.more[0] = -.20f + .16f * std::sin(t * .8f); p.back[3] = p.more[1] = .55f;
        p.more[2] = up(t, .4f, 4.f) * (1 - sink); return p;
    }
    const float ex = g.x + 82, ez = g.z - 13;
    if (t < kTail - 3) { leap(p, t - kLeap, kLong, ex, ez, kHeading, g.sea); if (t < kLeap) p.more[2] = .55f * up(t, kLeap - .9f, kLeap); return p; }
    // much later the flukes come up once more, stand against the stars, and slide away
    const float u = t - kTail; static constexpr Key lift[] = {{-3, -13.f}, {0, -6.f}, {3.2f, 13.6f}, {4.6f, 14.6f}, {7.4f, 4.f}, {10.5f, -21.f}}, nose[] = {{-3, -.35f}, {0, -.70f}, {3.2f, -1.22f}, {6.f, -1.42f}, {10.f, -1.5f}}, curl[] = {{-2, 1.2f}, {1.2f, 1.9f}, {3.6f, .9f}, {5.2f, -.25f}, {7.6f, -.1f}};
    turn(p, kHeading + .35f, curve(nose, u), 0); p.bend[2] = curve(curl, u); p.fore[3] = p.more[0] = -.4f; p.back[3] = p.more[1] = .8f; const float end = curve(lift, u);
    p.at[0] = ex - 4; p.at[2] = ez - 36; p.at[1] = g.sea + end + .58f * kLong * p.fore[1] * .93f; p.more[2] = .95f * up(u, -2.5f, 1.f) * (1 - up(u, 8.f, 11.f)); p.more[3] = 1.1f * std::exp(-std::max(0.f, u - 2) * .22f); return p;
}
constexpr float kSecond = 7.2f;                                                                       // from its first leap to its second
Pose calf(const Stage& g, float t) {
    Pose p; const float a = t - kSmall, second = kSecond; const bool two = a > second - .8f; if (two) leap(p, a - second, kCalf, g.x + 46, g.z - 19, kHeading - .1f, g.sea); else leap(p, a, kCalf, g.x + 50, g.z - 2, kHeading + .1f, g.sea);
    const float s = two ? a - second : a; p.more[2] *= t < kSmall - 1.f ? 0.f : up(s, -.6f, 0) * (1 - up(s, 6.0f, 7.0f)); return p;
}

enum What { Body, Fly, Light, kWhat };
struct Source { const char* name; const char* vs; const char* fs; };
const Source text[kWhat] = {{"whale", whale_glsl::kBodyVs, whale_glsl::kBodyFs}, {"whale_fly", whale_glsl::kFlyVs, whale_glsl::kFlyFs}, {"whale_light", whale_glsl::kFullVs, whale_glsl::kLightFs}};
struct State { bool ok = false; unsigned p[kWhat] = {}, skin = 0, index = 0, vao = 0, table = 0; int corners = 0, indices = 0, night = -1; Stage stage; double began = -1, now = -1, invited = -1; bool hold = false, armed = false; float kept = 0; } s;

unsigned program(int k, const std::string& a, const std::string& b) {
    const auto one = [&](unsigned kind, const std::string& body) {
        const char* const t[3] = {"#version 450 core\n", whale_glsl::kHead, body.c_str()}; const unsigned q = gl.CreateShader(kind); gl.ShaderSource(q, 3, t, nullptr); gl.CompileShader(q);
        int ok = 0; gl.GetShaderiv(q, 0x8B81, &ok); if (!ok) { static char l[4000]; l[0] = 0; gl.GetShaderInfoLog(q, 3999, nullptr, l); log("whale: %s does not compile: %s", text[k].name, l); } return q; };
    const unsigned p = gl.CreateProgram(), v = one(0x8B31, a), f = one(0x8B30, b); gl.AttachShader(p, v); gl.AttachShader(p, f); gl.LinkProgram(p);
    int ok = 0; gl.GetProgramiv(p, 0x8B82, &ok); if (!ok) { static char l[4000]; l[0] = 0; gl.GetProgramInfoLog(p, 3999, nullptr, l); log("whale: %s does not link: %s", text[k].name, l); }
    gl.DeleteShader(v); gl.DeleteShader(f); if (!ok) { gl.DeleteProgram(p); return 0; } return p;
}
// JOY voice: only the picture thread touches the stage. A late start may be older than the picture clock.
std::atomic<double> g_at{-1}, g_ask{-1};
std::atomic<bool> g_waiting{false}, g_arm{false};
float seconds() { return s.began < 0 ? -1.f : float(s.hold ? s.kept : s.kept + (s.now - s.began)); }
void begin(double now, float x, float z, float level, double from) {
    s.stage = {x, std::clamp(z, 34.f, 122.f), level}; s.began = now; s.kept = float(from); static std::vector<Pose> t(2 * kMany);
    for (int i = 0; i < kMany; ++i) { t[i] = mother(s.stage, float(i) / kRate); t[kMany + i] = calf(s.stage, float(i) / kRate); } gl.NamedBufferSubData(s.table, 0, ptrdiff_t(t.size() * sizeof(Pose)), t.data());
    log("whale: it comes, she stands at %.1f %.1f", x, z);
}
// from the splash: the middle of the body as it comes down, and when
struct Came { float x, z, when, dx, dz, L; };
Came fell(int who, int nth) { const float when = who ? kSmall + (nth ? kSecond : 0) + 6.95f * std::sqrt(kCalf / kUnit) : kLeap + kSpan; const Pose p = who ? calf(s.stage, when) : mother(s.stage, when); const float l = std::hypot(p.fore[0], p.fore[2]); return {p.at[0], p.at[2], when, p.fore[0] / l, p.fore[2] / l, p.at[3]}; }
struct Rose { float x, z, when, L; };
Rose rose(int who, int nth) { const float when = who ? kSmall + (nth ? kSecond : 0) : kLeap; const Pose p = who ? calf(s.stage, when) : mother(s.stage, when); return {p.at[0] + p.fore[0] * .36f * p.at[3], p.at[2] + p.fore[2] * .36f * p.at[3], when, p.at[3]}; }
int lamps(float (&to)[8][4]) {
    memset(to, 0, sizeof to); const float t = seconds(), sea = s.stage.sea; const Pose m = mother(s.stage, t), c = calf(s.stage, t);
    const auto put = [&](int i, const Pose& p, float along, float much) { for (int k = 0; k < 3; ++k) to[i][k] = p.at[k] + p.fore[k] * along * p.at[3]; const float over = to[i][1] - sea; to[i][3] = much * p.more[2] * (over < 0 ? std::exp(over * .20f) : 1.f); };
    put(0, m, .30f, .34f); put(1, m, .06f, .40f); put(2, m, -.22f, .26f); put(3, m, -.48f, .14f); put(4, c, 0, .10f);
    const Came f = fell(0, 0); const float a = t - f.when; if (a > 0 && a < 16) { to[5][0] = f.x; to[5][1] = sea + 5 + 6 * up(a, 0, 1.6f); to[5][2] = f.z; to[5][3] = 1.9f * up(a, 0, .5f) * std::exp(-a * .36f); }
    const Rose r = rose(0, 0); const float b = t - r.when; if (b > -.8f && b < 9) { to[6][0] = r.x; to[6][1] = sea + 2.5f; to[6][2] = r.z; to[6][3] = .8f * up(b, -.8f, .3f) * std::exp(-(std::max)(0.f, b) * .34f); }
    const Came g = fell(1, t > kSmall + kSecond); const float e = t - g.when; if (e > 0 && e < 8) { to[7][0] = g.x; to[7][1] = sea + 2; to[7][2] = g.z; to[7][3] = .30f * up(e, 0, .3f) * std::exp(-e * .6f); } return 8;
}
void common(int k, const float* rows, const float* mat, const double corner[3], const float haze[4], bool encode) {
    float r[3][4]; for (int i = 0; i < 3; ++i) { for (int c = 0; c < 3; ++c) r[i][c] = rows[i * 4 + c]; r[i][3] = float((double(rows[i * 4 + 3]) - corner[i]) / 434.); }
    const float now[4] = {seconds(), s.stage.sea, 0, encode ? 1.f : 0.f}; gl.UseProgram(s.p[k]); gl.ProgramUniform4fv(s.p[k], 0, 3, r[0]); gl.ProgramUniformMatrix4fv(s.p[k], 3, 1, 0, mat); gl.ProgramUniform4fv(s.p[k], 7, 1, now); gl.ProgramUniform4fv(s.p[k], 8, 1, haze);
}
}   // namespace

bool open(Loader load, const std::wstring& file, std::string& why) {
    if (s.ok) return true; if (!gl.load(load)) { why = "the card's driver is too old"; return false; }
    std::ifstream f(file, std::ios::binary); char head[8] = {}; uint32_t n[4] = {}; f.read(head, 8); f.read(reinterpret_cast<char*>(n), 16); if (!f || memcmp(head, "KMSWHAL1", 8) || n[0] > 1000000 || n[1] > 6000000) { why = "no whale.bin"; return false; }
    std::vector<float> v(size_t(n[0]) * 10); std::vector<uint32_t> i(n[1]); f.read(reinterpret_cast<char*>(v.data()), std::streamsize(v.size() * 4)); f.read(reinterpret_cast<char*>(i.data()), std::streamsize(i.size() * 4)); if (!f) { why = "whale.bin is cut short"; return false; }
    for (uint32_t q : i) if (q >= n[0]) { why = "whale.bin is spoilt"; return false; }
    for (int k = 0; k < kWhat; ++k) if (!(s.p[k] = program(k, text[k].vs, text[k].fs))) { why = text[k].name; close(); return false; }
    gl.CreateBuffers(1, &s.skin); gl.NamedBufferStorage(s.skin, ptrdiff_t(v.size() * 4), v.data(), 0); gl.CreateBuffers(1, &s.index); gl.NamedBufferStorage(s.index, ptrdiff_t(i.size() * 4), i.data(), 0);
    gl.CreateBuffers(1, &s.table); gl.NamedBufferStorage(s.table, ptrdiff_t(2 * kMany * sizeof(Pose)), nullptr, 0x0100); gl.CreateVertexArrays(1, &s.vao); gl.VertexArrayElementBuffer(s.vao, s.index);
    s.corners = int(n[0]); s.indices = int(n[1]); s.ok = true; log("whale: %d corners, %d triangles", s.corners, s.indices / 3); return true;
}
void close() { for (unsigned& p : s.p) if (p) gl.DeleteProgram(p); for (unsigned* b : {&s.skin, &s.index, &s.table}) if (*b) gl.DeleteBuffers(1, b); if (s.vao) gl.DeleteVertexArrays(1, &s.vao); const int night = s.night; s = State{}; s.night = night; g_at = -1; g_waiting = false; }
void arm() { g_arm = true; }
// Keep the time and the hold together. -1 is empty, -2 and below are held frames.
void ask(double from, bool hold) { if (from >= 0) g_ask = hold ? -2 - from : from; }
static void advance(double now, int evening, float x, float z, float level, bool invited) {
    if (!s.ok) return; if (now < s.now) s.began = s.invited = -1; s.now = now;
    if (g_arm.exchange(false)) { s.night = -1; s.armed = true; }
    if (seashow::shared().on.load()) { s.invited = s.began = -1; return; } // JOY voice: keep requests for after the Visit
    const double from = g_ask.exchange(-1);
    if (from != -1) {
        s.hold = from <= -2; s.armed = false;
        begin(now, x, z, level, s.hold ? -2 - from : from);
        s.night = evening;
    }
    if (s.began >= 0) { if (seconds() > kEnd) s.began = -1; return; }
    if (!invited || s.night == evening) { s.invited = -1; return; }
    if (s.invited < 0) s.invited = now; if (now - s.invited > (s.armed ? 2.5 : 6)) { s.night = evening; s.armed = false; s.hold = false; begin(now, x, z, level, 0); }
}
bool on() { return s.ok && s.began >= 0; }
void step(double now, int evening, float x, float z, float level, bool invited) {
    advance(now, evening, x, z, level, invited);
    g_at = on() ? seconds() : -1;
    g_waiting = s.ok && (s.armed || (s.night != evening && seaglow::current.load() > .45f));
}
double at() { return g_at.load(); }
bool waiting() { return g_waiting.load(); }
void facts(float (&to)[kFacts][4]) {
    memset(to, 0, sizeof to); if (!on()) return; const float t = seconds(), sea = s.stage.sea; const Pose m = mother(s.stage, t); float l[8][4]; lamps(l);
    const float in = m.at[1] - sea; const float deep = in < 0 ? 1.f : 0.f;
    for (int k = 0; k < 3; ++k) { to[0][k] = m.at[k] + m.fore[k] * .42f * kLong - (k == 1 ? sea : 0); to[1][k] = m.at[k] - m.fore[k] * .56f * kLong - (k == 1 ? sea : 0); } to[0][3] = deep * m.more[2]; to[1][3] = up(t, 2, 16) * (1 - up(t, kEnd - 7, kEnd - .5f));
    const Came f = fell(0, 0); const float a = t - f.when; if (a > 0) { to[2][0] = f.x; to[2][1] = f.z; to[2][2] = 6 + 13.5f * a; to[2][3] = up(a, 0, .5f) * std::exp(-a * .11f) * (1 - up(a, 13, 18)); to[3][0] = f.x; to[3][1] = f.z; to[3][2] = kLong * (.34f + .10f * up(a, 0, 7)); to[3][3] = up(a, 0, 1) * std::exp(-a * .13f); }
    else { const Rose r = rose(0, 0); const float b = t - r.when; if (b > -1.4f) { to[2][0] = r.x; to[2][1] = r.z; to[2][2] = 3 + 8.f * std::max(0.f, b); to[2][3] = .45f * up(b, 0, 1) * std::exp(-std::max(0.f, b) * .22f); to[3][0] = r.x; to[3][1] = r.z; to[3][2] = kLong * (.10f + .16f * up(b, -1, 4)); to[3][3] = up(b, -1.4f, .2f); } }
    to[4][0] = f.dx; to[4][1] = f.dz; to[4][2] = a > 0 ? a : t - kLeap; to[4][3] = a > 0 ? 1.f : 0.f;
    // what glitters on the waves: the brightest three
    to[5][0] = l[1][0]; to[5][1] = l[1][1] - sea; to[5][2] = l[1][2]; to[5][3] = in > 0 ? l[0][3] + l[1][3] + l[2][3] + l[3][3] : 0; const int b = l[5][3] > l[6][3] ? 5 : 6; for (int k = 0; k < 3; ++k) { to[6][k] = l[b][k] - (k == 1 ? sea : 0); to[7][k] = l[4][k] - (k == 1 ? sea : 0); } to[6][3] = l[b][3]; to[7][3] = l[4][3] + l[7][3];
}
void light(const float* rows, const float* back, const double corner[3], const float haze[4], unsigned deep, unsigned seen, bool encode) {
    if (!on() || !deep || !seen) return; const Kept kept; common(Light, rows, back, corner, haze, encode); float l[8][4]; lamps(l); const float t = seconds(), what[4] = {0, 0, 0, up(t, 2, 16) * (1 - up(t, kEnd - 7, kEnd - .5f))}; gl.ProgramUniform4fv(s.p[Light], 9, 1, what); gl.ProgramUniform4fv(s.p[Light], 13, 8, l[0]);
    gl.BindTextureUnit(136, deep); gl.BindSampler(136, 0); gl.BindTextureUnit(137, seen); gl.BindSampler(137, 0); for (unsigned e : {0x0B71u, 0x0B44u, 0x0B90u}) gl.Disable(e); gl.DepthMask(0); gl.Enable(0x0BE2); gl.BlendFuncSeparate(1, 0x0302, 0, 1); gl.BindVertexArray(s.vao); gl.DrawArrays(4, 0, 3);   // and the night draws in round it
}
float hush() {                                             // it holds its breath before the leap, and flares up with the ring
    if (!on()) return 1.f; const float t = seconds(); return (1 - .93f * up(t, 13.f, 17.f) * (1 - up(t, kLeap + .2f, kLeap + 2.f))) * (1 + .5f * up(t, kLeap + kSpan, kLeap + kSpan + 2) * (1 - up(t, kLeap + kSpan + 12, kLeap + kSpan + 20)));
}
void body(const float* rows, const float* proj, const double corner[3], const float haze[4], bool encode) {
    if (!on()) return; const float t = seconds(); if (t < kLeap - 1.2f) return; const Kept kept; gl.BindBufferBase(0x90D2, 47, s.table); gl.BindBufferBase(0x90D2, 48, s.skin); gl.BindVertexArray(s.vao); gl.Disable(0x0B44); gl.Disable(0x0B90); gl.Enable(0x0B71); gl.DepthFunc(0x0203);
    const float now[2] = {mother(s.stage, t).more[2], calf(s.stage, t).more[2]};
    if (t > kLeap - 1.2f) {                                                                             // themselves, as far as they stand out of the water
        common(Body, rows, proj, corner, haze, encode); gl.Disable(0x0BE2); gl.DepthMask(1);
        for (int who = 0; who < 2; ++who) if (now[who] > .01f && (who == 0 || t > kSmall - 1)) { const float what[4] = {float(who), float(s.corners), 0, 0}; gl.ProgramUniform4fv(s.p[Body], 9, 1, what); gl.DrawElements(4, s.indices, 0x1405, nullptr); }
    }
}
void air(const float* rows, const float* proj, const float* back, const double corner[3], const float haze[4], unsigned into, int w, int h, unsigned deep, bool encode) {
    if (!on() || !deep) return; const float t = seconds(); int was[2] = {}, view[4] = {}; gl.GetIntegerv(0x8CA6, &was[0]); gl.GetIntegerv(0x0BA2, view); const Kept kept; gl.BindFramebuffer(0x8CA9, into); gl.Viewport(0, 0, w, h);
    gl.BindBufferBase(0x90D2, 47, s.table); gl.BindBufferBase(0x90D2, 48, s.skin); gl.BindVertexArray(s.vao); for (unsigned e : {0x0B71u, 0x0B44u, 0x0B90u}) gl.Disable(e); gl.BindTextureUnit(136, deep); gl.BindSampler(136, 0);
    if (t > kLeap - 1.2f) {
        common(Fly, rows, proj, corner, haze, encode); gl.DepthMask(0); gl.Enable(0x0BE2); gl.BlendFuncSeparate(1, 0x0303, 0, 1);   // what flies hides what is behind it, as far as it is there
        const auto fly = [&](int who, int what, float from, int many, const Came& f, const Rose& r) {
            const float w[4] = {float(who), float(s.corners), float(what), from}, down[8] = {f.x, f.z, f.when, 0, f.dx, f.dz, f.L, 0}, rise[4] = {r.x, r.z, r.when, r.L}; gl.ProgramUniform4fv(s.p[Fly], 9, 1, w); gl.ProgramUniform4fv(s.p[Fly], 10, 2, down); gl.ProgramUniform4fv(s.p[Fly], 12, 1, rise); gl.DrawArraysInstanced(5, 0, 4, many); };
        const Came f = fell(0, 0); const Rose r = rose(0, 0); const float a = t - f.when;
        if (t < kLeap + 14) { fly(0, 4, 0, 130, f, r); fly(0, 1, r.when, 26000, f, r); fly(0, 0, r.when, 170000, f, r); fly(0, 2, 0, 80000, f, r); }
        if (a > 0 && a < 14) { fly(0, 3, 0, 260000, f, r); fly(0, 5, 0, 16000, f, r); if (a > 7) fly(0, 4, 0, 130, f, r); }
        if (t > kTail && t < kTail + 14) { fly(0, 1, kTail + .5f, 2200, f, r); fly(0, 0, kTail + .5f, 40000, f, r); }
        for (int nth = 0; nth < 2; ++nth) { const Came g = fell(1, nth); const Rose q = rose(1, nth); if (t > q.when && t < g.when + 6) { fly(1, 4, 0, 60, g, q); fly(1, 1, q.when, 900, g, q); fly(1, 0, q.when, 16000, g, q); fly(1, 2, 0, 9000, g, q); if (t > g.when) fly(1, 3, 0, 22000, g, q); } }
    }
    common(Light, rows, back, corner, haze, encode); float l[8][4]; lamps(l); const float what[4] = {0, 0, 1, 0}; gl.ProgramUniform4fv(s.p[Light], 9, 1, what); gl.ProgramUniform4fv(s.p[Light], 13, 8, l[0]);
    gl.BindTextureUnit(136, deep); gl.BindSampler(136, 0); gl.Disable(0x0B71); gl.DepthMask(0); gl.Enable(0x0BE2); gl.BlendFuncSeparate(1, 1, 0, 1); gl.DrawArrays(4, 0, 3);
    gl.BindFramebuffer(0x8CA9, unsigned(was[0])); gl.Viewport(view[0], view[1], view[2], view[3]);
}
void words(const std::string& folder, bool out) {
    if (!s.ok) return;
    for (int k = 0; k < kWhat; ++k) {
        std::string t[2]; bool any = false;
        for (int i = 0; i < 2; ++i) { const char* own = i ? text[k].fs : text[k].vs; const std::string file = folder + text[k].name + (i ? "_fs.glsl" : "_vs.glsl"); t[i] = own; if (out) { std::ofstream(file, std::ios::binary) << own; continue; } std::ifstream f(file, std::ios::binary); if (!f) continue; t[i].assign(std::istreambuf_iterator<char>(f), {}); any = true; }
        if (out || !any) continue; const unsigned p = program(k, t[0], t[1]); log("whale: %s in other words: %s", text[k].name, p ? "taken" : "refused"); if (p) { gl.DeleteProgram(s.p[k]); s.p[k] = p; }
    }
}
}}
