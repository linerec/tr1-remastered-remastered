// See murk.h.
#include "murk.h"
#include "murk_shaders.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <thread>
#include <type_traits>
#include <vector>
#ifndef APIENTRY
#define APIENTRY __stdcall
#endif

namespace trmod { void log(const char* fmt, ...); namespace murk {
Lens lens;
bool on = true;
namespace {
struct Gl {
#define F(ret, name, ...) ret(APIENTRY* name)(__VA_ARGS__) = nullptr;
    F(void, CreateVertexArrays, int, unsigned*) F(void, BindVertexArray, unsigned) F(void, DeleteVertexArrays, int, const unsigned*) F(void, DrawArraysInstanced, unsigned, int, int, int)
    F(void, CreateTextures, unsigned, int, unsigned*) F(void, TextureStorage3D, unsigned, int, unsigned, int, int, int) F(void, TextureSubImage3D, unsigned, int, int, int, int, int, int, int, unsigned, unsigned, const void*)
    F(void, GenerateTextureMipmap, unsigned) F(void, TextureParameteri, unsigned, unsigned, int) F(void, DeleteTextures, int, const unsigned*) F(void, PixelStorei, unsigned, int)
    F(void, ActiveTexture, unsigned) F(void, BindTexture, unsigned, unsigned) F(void, BindTextureUnit, unsigned, unsigned) F(void, BindSampler, unsigned, unsigned) F(void, TextureBarrier)
    F(void, Enable, unsigned) F(void, Disable, unsigned) F(unsigned char, IsEnabled, unsigned) F(void, GetIntegerv, unsigned, int*) F(void, GetIntegeri_v, unsigned, unsigned, int*)
    F(unsigned, CreateShader, unsigned) F(void, ShaderSource, unsigned, int, const char* const*, const int*) F(void, CompileShader, unsigned) F(void, GetShaderiv, unsigned, unsigned, int*) F(void, GetShaderInfoLog, unsigned, int, int*, char*)
    F(unsigned, CreateProgram) F(void, AttachShader, unsigned, unsigned) F(void, LinkProgram, unsigned) F(void, GetProgramiv, unsigned, unsigned, int*) F(void, GetProgramInfoLog, unsigned, int, int*, char*)
    F(void, DeleteShader, unsigned) F(void, DeleteProgram, unsigned) F(void, UseProgram, unsigned) F(void, ProgramUniform4fv, unsigned, int, int, const float*)
#undef F
    bool load(airborne::Loader l) {
        bool all = true; const auto get = [&](auto& f, const char* n) { f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(l(n)); if (!f) all = false; };
#define G(n) get(n, "gl" #n);
        G(CreateVertexArrays) G(BindVertexArray) G(DeleteVertexArrays) G(DrawArraysInstanced) G(CreateTextures) G(TextureStorage3D) G(TextureSubImage3D) G(GenerateTextureMipmap) G(TextureParameteri) G(DeleteTextures) G(PixelStorei)
        G(ActiveTexture) G(BindTexture) G(BindTextureUnit) G(BindSampler) G(TextureBarrier) G(Enable) G(Disable) G(IsEnabled) G(GetIntegerv) G(GetIntegeri_v) G(CreateShader) G(ShaderSource) G(CompileShader) G(GetShaderiv) G(GetShaderInfoLog)
        G(CreateProgram) G(AttachShader) G(LinkProgram) G(GetProgramiv) G(GetProgramInfoLog) G(DeleteShader) G(DeleteProgram) G(UseProgram) G(ProgramUniform4fv)
#undef G
        return all;
    }
} gl;
constexpr unsigned units[] = {138, 139, 140};
struct Kept {
    static constexpr unsigned what[5] = {0x0C11, 0x0BE2, 0x0B71, 0x0B44, 0x0B90};         // scissor, blend, depth, cull, stencil
    int vao = 0, was = 0, active = 0, tex[3] = {}, sampler[3] = {}; bool set[5] = {};
    Kept() {
        gl.GetIntegerv(0x84E0, &active); gl.GetIntegerv(0x85B5, &vao); gl.GetIntegerv(0x8B8D, &was);
        for (int i = 0; i < 3; ++i) { gl.GetIntegeri_v(i == 2 ? 0x8C1D : 0x8069, units[i], &tex[i]); gl.GetIntegeri_v(0x8919, units[i], &sampler[i]); }
        for (int i = 0; i < 5; ++i) { set[i] = gl.IsEnabled(what[i]) != 0; gl.Disable(what[i]); }
    }
    ~Kept() {
        for (int i = 0; i < 3; ++i) { gl.ActiveTexture(0x84C0 + units[i]); gl.BindTexture(i == 2 ? 0x8C1A : 0x0DE1, unsigned(tex[i])); gl.BindSampler(units[i], unsigned(sampler[i])); }
        gl.ActiveTexture(unsigned(active)); for (int i = 0; i < 5; ++i) if (set[i]) gl.Enable(what[i]);
        gl.UseProgram(unsigned(was)); gl.BindVertexArray(unsigned(vao));
    }
};
struct State { bool ok = false, tried = false; unsigned p = 0, vao = 0, net = 0; } s;
}
// ---- how high the water stands at the lens: the sea's own corners say it (home_ocean_glsl.h, LENS_PROBE), a picture or two later
namespace {
struct Feeler {
#define F(ret, name, ...) ret(APIENTRY* name)(__VA_ARGS__) = nullptr;
    F(void, CreateBuffers, int, unsigned*) F(void, NamedBufferStorage, unsigned, ptrdiff_t, const void*, unsigned) F(void*, MapNamedBufferRange, unsigned, ptrdiff_t, ptrdiff_t, unsigned) F(void, DeleteBuffers, int, const unsigned*)
    F(void, BindBufferRange, unsigned, unsigned, unsigned, ptrdiff_t, ptrdiff_t) F(void*, FenceSync, unsigned, unsigned) F(unsigned, ClientWaitSync, void*, unsigned, uint64_t) F(void, DeleteSync, void*) F(void, MemoryBarrier, unsigned)
#undef F
    static constexpr int kMany = 5; static constexpr ptrdiff_t kStep = 256;
    unsigned buffer = 0; volatile int* map = nullptr; void* fence[kMany] = {}; float at[kMany][2] = {}; int turn = 0; bool tried = false, open_ = false;
    bool open(airborne::Loader l) {
        if (tried) return map != nullptr;
        tried = true; bool all = true; const auto get = [&](auto& f, const char* n) { f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(l(n)); if (!f) all = false; };
#define G(n) get(n, "gl" #n);
        G(CreateBuffers) G(NamedBufferStorage) G(MapNamedBufferRange) G(DeleteBuffers) G(BindBufferRange) G(FenceSync) G(ClientWaitSync) G(DeleteSync) G(MemoryBarrier)
#undef G
        if (!all) return false;
        CreateBuffers(1, &buffer); NamedBufferStorage(buffer, kMany * kStep, nullptr, 0xC3);                    // read, write, kept mapped, coherent
        map = static_cast<volatile int*>(MapNamedBufferRange(buffer, 0, kMany * kStep, 0xC3));
        return map != nullptr;
    }
} feeler;
}
Felt felt;
void feel(airborne::Loader load, float x, float z) {
    auto& f = feeler; f.open_ = false;
    if (!f.open(load)) return;
    for (int i = 0; i < f.kMany; ++i) {                                            // the oldest first; whatever is done by now
        const int k = (f.turn + i) % f.kMany;
        if (!f.fence[k]) continue;
        const unsigned r = f.ClientWaitSync(f.fence[k], 0, 0);
        if (r != 0x911A && r != 0x911C) break;
        f.DeleteSync(f.fence[k]); f.fence[k] = nullptr;
        const volatile int* const q = f.map + k * (f.kStep / 4);
        const int here_ = q[0], crest = q[1];
        if (here_ > 0) { felt.x = f.at[k][0]; felt.z = f.at[k][1]; felt.here = float(here_) * .001f - 50.f; felt.crest = float(crest) * .001f - 50.f; felt.age = 0; }
    }
    ++felt.age;
    if (f.fence[f.turn]) { f.BindBufferRange(0x90D2, 49, f.buffer, f.turn * f.kStep, 16); return; }        // the card is far behind: this one goes unread
    volatile int* const q = f.map + f.turn * (f.kStep / 4); q[0] = q[1] = q[2] = q[3] = 0;
    f.at[f.turn][0] = x; f.at[f.turn][1] = z; f.open_ = true;
    f.BindBufferRange(0x90D2, 49, f.buffer, f.turn * f.kStep, 16);
}
void fed() {
    auto& f = feeler; if (!f.open_) return;
    f.MemoryBarrier(0x4000); f.fence[f.turn] = f.FenceSync(0x9117, 0); f.turn = (f.turn + 1) % f.kMany; f.open_ = false;      // client-mapped buffer barrier
}
namespace {

// The light under small waves. Twenty-four waves that fit a tile of 3.2 metres and a loop of 6.4 seconds; every ray of the sun is bent where it
// goes in and lands on a floor a metre and a half below: where many meet it is bright. A byte: 1 is 64.
constexpr int kSize = 256, kMany = 64, kRays = 448;
std::vector<uint8_t> drawn;
std::atomic<int> brewing{0};                             // 1 at work, 2 done
void work() {
    struct Wave { float kx, kz, w, a, f; } waves[24]; uint32_t seed = 1997; const auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return float(seed >> 8) / 16777216.f; };
    constexpr float tau = 6.2831853f, tile = 3.2f, loop = 6.4f;
    for (Wave& w : waves) {
        const float turn = rnd() * tau, n = 1.6f + 6.6f * rnd() * rnd(); int x = int(std::lround(n * std::cos(turn))), z = int(std::lround(n * std::sin(turn))); if (!x && !z) x = 2;
        const float k = tau / tile * std::hypot(float(x), float(z)); w.kx = tau / tile * float(x); w.kz = tau / tile * float(z);
        w.w = tau / loop * (std::max)(1.f, std::round(std::sqrt(9.81f * k) * loop / tau * .55f)); w.a = .062f / k * (.5f + rnd()); w.f = rnd() * tau;
    }
    std::vector<uint8_t> out(size_t(kSize) * kSize * kMany); std::vector<float> sum(size_t(kSize) * kSize);
    std::vector<float> cx(24 * kRays), sx(24 * kRays), cz(24 * kRays), sz(24 * kRays);       // the waves' own turns along each side, once
    for (int i = 0; i < 24; ++i) for (int r = 0; r < kRays; ++r) { const float at = tile * float(r) / kRays; cx[i * kRays + r] = std::cos(waves[i].kx * at); sx[i * kRays + r] = std::sin(waves[i].kx * at); cz[i * kRays + r] = std::cos(waves[i].kz * at); sz[i * kRays + r] = std::sin(waves[i].kz * at); }
    std::vector<float> gx(kRays), gz(kRays);
    constexpr float throw_ = 1.5f * .25f * 1.333f, each = 64.f * float(kSize) * kSize / (float(kRays) * kRays);
    for (int m = 0; m < kMany; ++m) {
        std::fill(sum.begin(), sum.end(), 0.f);
        for (int j = 0; j < kRays; ++j) {
            std::fill(gx.begin(), gx.end(), 0.f); std::fill(gz.begin(), gz.end(), 0.f);
            for (int i = 0; i < 24; ++i) {
                const Wave& w = waves[i]; const float t = w.f - w.w * loop * float(m) / kMany, ct = std::cos(t), st = std::sin(t);
                const float c0 = cz[i * kRays + j] * ct - sz[i * kRays + j] * st, s0 = sz[i * kRays + j] * ct + cz[i * kRays + j] * st, ax = w.a * w.kx, az = w.a * w.kz; const float *cs = &cx[i * kRays], *sn = &sx[i * kRays];
                for (int r = 0; r < kRays; ++r) { const float c = cs[r] * c0 - sn[r] * s0; gx[r] += ax * c; gz[r] += az * c; }
            }
            for (int r = 0; r < kRays; ++r) {
                float x = (float(r) / kRays - gx[r] * throw_ / tile) * kSize, z = (float(j) / kRays - gz[r] * throw_ / tile) * kSize; const float fx = std::floor(x), fz = std::floor(z); x -= fx; z -= fz;
                const int a = int(fx) & 255, b = (a + 1) & 255, c = (int(fz) & 255) * kSize, d = ((int(fz) + 1) & 255) * kSize;
                sum[c + a] += (1 - x) * (1 - z); sum[c + b] += x * (1 - z); sum[d + a] += (1 - x) * z; sum[d + b] += x * z;
            }
        }
        for (size_t i = 0; i < sum.size(); ++i) out[size_t(m) * kSize * kSize + i] = uint8_t((std::min)(sum[i] * each, 255.f));
    }
    drawn.swap(out); brewing = 2;
}
unsigned program(const char* words) {
    const auto one = [&](unsigned kind, const char* text) { const unsigned q = gl.CreateShader(kind); gl.ShaderSource(q, 1, &text, nullptr); gl.CompileShader(q); int ok = 0; gl.GetShaderiv(q, 0x8B81, &ok);
        if (!ok) { static char l[4000]; l[0] = 0; gl.GetShaderInfoLog(q, 3999, nullptr, l); log("murk: does not compile: %s", l); } return q; };
    const unsigned v = one(0x8B31, murk_glsl::kVs), f = one(0x8B30, words), p = gl.CreateProgram(); gl.AttachShader(p, v); gl.AttachShader(p, f); gl.LinkProgram(p); gl.DeleteShader(v); gl.DeleteShader(f);
    int ok = 0; gl.GetProgramiv(p, 0x8B82, &ok); if (ok) return p;
    static char l[4000]; l[0] = 0; gl.GetProgramInfoLog(p, 3999, nullptr, l); log("murk: does not link: %s", l); gl.DeleteProgram(p); return 0;
}
}   // namespace

void words(const std::string& folder, bool to) {
    if (!s.ok) return;
    const std::string file = folder + "murk_fs.glsl";
    if (to) { std::ofstream(file, std::ios::binary) << murk_glsl::kFs; return; }
    std::ifstream in(file, std::ios::binary); if (!in) return;
    const std::string t((std::istreambuf_iterator<char>(in)), {}); const unsigned p = program(t.c_str());
    log("murk: in other words: %s", p ? "taken" : "refused"); if (p) { gl.DeleteProgram(s.p); s.p = p; }
}
void brew() { int none = 0; if (brewing.compare_exchange_strong(none, 1)) std::thread(work).detach(); }

bool open(airborne::Loader load, std::string& why) {
    if (s.ok) return true;
    if (s.tried) return false;
    if (brewing < 2) { brew(); why.clear(); return false; }
    s.tried = true;
    if (!gl.load(load)) { why = "the card's driver is too old"; return false; }
    if (!(s.p = program(murk_glsl::kFs))) { why = "shaders"; return false; }
    int row = 0; gl.GetIntegerv(0x0CF5, &row); gl.PixelStorei(0x0CF5, 1);
    gl.CreateTextures(0x8C1A, 1, &s.net); gl.TextureStorage3D(s.net, 9, 0x8229, kSize, kSize, kMany); gl.TextureSubImage3D(s.net, 0, 0, 0, 0, kSize, kSize, kMany, 0x1903, 0x1401, drawn.data());
    gl.TextureParameteri(s.net, 0x2801, 0x2703); gl.TextureParameteri(s.net, 0x2800, 0x2601); gl.TextureParameteri(s.net, 0x2802, 0x2901); gl.TextureParameteri(s.net, 0x2803, 0x2901); gl.GenerateTextureMipmap(s.net);
    gl.PixelStorei(0x0CF5, row); std::vector<uint8_t>().swap(drawn);
    gl.CreateVertexArrays(1, &s.vao); s.ok = true; log("murk: ready"); return true;
}
void close() {
    if (s.p) gl.DeleteProgram(s.p); if (s.net) gl.DeleteTextures(1, &s.net); if (s.vao) gl.DeleteVertexArrays(1, &s.vao); s = State{}; lens = Lens{};
}
void paint(const airborne::View& v, unsigned picture, float storm, float spark, const float her[4], const float surf[2]) {
    if (!s.ok || !v.depth || v.w < 2 || v.h < 2) return;
    const Kept kept;
    const float a[16][4] = {
        {float((v.rows[3] - v.corner[0]) / 434), float((v.corner[1] - v.rows[7]) / 434), float((v.rows[11] - v.corner[2]) / 434), float(std::fmod(v.seconds, 6400.))},
        {lens.level, lens.under, lens.share, v.night}, {v.sun[0], -v.sun[1], v.sun[2], v.open},
        {v.sun_c[0], v.sun_c[1], v.sun_c[2], 1.f}, {v.amb[0], v.amb[1], v.amb[2], storm},
        {v.moon[0], -v.moon[1], v.moon[2], spark}, {v.moonc[0], v.moonc[1], v.moonc[2], 0},
        {v.proj[0], v.proj[5], v.proj[8], v.proj[9]}, {v.proj[10], v.proj[11], v.proj[14], 0},
        {v.rows[0], -v.rows[1], v.rows[2], 0}, {v.rows[4], -v.rows[5], v.rows[6], 0}, {v.rows[8], -v.rows[9], v.rows[10], 0},
        {her[0], her[1], her[2], her[3]}, {1.f / v.w, 1.f / v.h, 0, 0}, {surf[0], surf[1], 0, 0}, {}};
    gl.BindVertexArray(s.vao); gl.BindTextureUnit(138, picture); gl.BindTextureUnit(139, v.depth); gl.BindTextureUnit(140, s.net); for (unsigned u : units) gl.BindSampler(u, 0);
    gl.UseProgram(s.p); gl.ProgramUniform4fv(s.p, 0, 16, a[0]);
    gl.TextureBarrier();                                 // each pixel reads what stands in it, and only once
    gl.DrawArraysInstanced(4, 0, 3, 1);
    gl.TextureBarrier();
}
}}
