// See flat.h.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "flat.h"
#include "common.h"
#include "engine.h"
#include "film_play.h"
#include "flat_kept.h"
#include "flat_pictures.h"
#include "flat_places.h"
#include "game_tr1.h"
#include "hud.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

namespace trmod::flat {
namespace {
constexpr float kFar = 80 * 434.f;
constexpr uint32_t kPlayTrack = 0x55230;                  // void (int track, int loop); the game's own secrets: 13, 0 (0xAA63)

// ---- the pictures: read once, on a thread of their own ----
using Album = std::vector<Art>;
std::atomic<Album*> album{nullptr};
std::atomic<int> asked{0};
DWORD WINAPI fetch(void*) {
    try {
        auto a = std::make_unique<Album>(size_t(PictureCount));
        int have = 0;
        for (int i = 0; i < PictureCount; ++i) {
            bool first = true;
            for (int k = 0; k < i; ++k) first = first && wcscmp(sources[k].file, sources[i].file) != 0;
            if (!first) continue;
            const std::wstring path = std::wstring(module_dir()) + L"\\DATA\\" + sources[i].file + L".PHD";
            std::vector<uint8_t> raw;
            const HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
            if (f == INVALID_HANDLE_VALUE) continue;
            LARGE_INTEGER size{}; DWORD got = 0;
            const bool whole = GetFileSizeEx(f, &size) && size.QuadPart > 1024 && size.QuadPart < (32 << 20) &&
                (raw.resize(size_t(size.QuadPart)), ReadFile(f, raw.data(), DWORD(raw.size()), &got, nullptr)) && got == raw.size();
            CloseHandle(f);
            Pictures p;
            if (!whole || !p.read(raw)) { log("flat: %ls.PHD cannot be read", sources[i].file); continue; }
            for (int k = i; k < PictureCount; ++k) if (!wcscmp(sources[k].file, sources[i].file)) {
                if (p.get(sources[k].id, (*a)[size_t(k)])) ++have; else log("flat: no picture %s", sources[k].name);
            }
        }
        log("flat: %d of %d pictures", have, int(PictureCount));
        album = a.release();
    } catch (const std::bad_alloc&) { asked = 0; }
    return 0;
}

// ---- what the control thread tells the picture ----
struct Near { int n = 0; Stand it[8] = {}; };
std::mutex gate;
Near near_now;
std::atomic<bool> some{false};

Found found;
struct Session { int beside = -1, since = 0; bool trying = false; Stand trial{}; } s;

void come_upon(int which) {
    found.add(which);
    int n = 0;
    for (int i = 0; i < kStands; ++i) n += found.bits >> i & 1;
    log("flat: found %d, %d of %d", which, n, kStands);
    reinterpret_cast<void (*)(int, int)>(g_base + kPlayTrack)(13, 0);
    const std::wstring sum = std::to_wstring(n) + L" / " + std::to_wstring(kStands);
    if (n == kStands - 1) hud::tell(quest_in_korean() ? L"1996\ub144\uc758 \uadf8\ub9bc   " + sum + L"\n\ub9c8\uc9c0\ub9c9 \ud558\ub098\ub294 \ub77c\ub77c\uac00 \ucc98\uc74c \ub6f0\uc5b4\uc624\ub974\ub358 \ud640\uc5d0 \uc788\uc2b5\ub2c8\ub2e4."
                                                                  : L"A picture from 1996   " + sum + L"\nThe last one waits in the hall where she learned to climb.");
    else if (quest_in_korean()) hud::tell(n < kStands ? L"1996\ub144\uc758 \uadf8\ub9bc   " + sum : L"1996\ub144\uc758 \uadf8\ub9bc\uc744 \ubaa8\ub450 \ucc3e\uc558\uc2b5\ub2c8\ub2e4.   " + sum);
    else hud::tell(n < kStands ? L"A picture from 1996   " + sum : L"All the pictures from 1996   " + sum);
}

// ---- the picture's side ----
struct Gl {
#define F(ret, name, ...) ret(APIENTRY* name)(__VA_ARGS__) = nullptr;
    F(void, CreateVertexArrays, int, unsigned*) F(void, BindVertexArray, unsigned) F(void, DrawArrays, unsigned, int, int) F(void, CreateTextures, unsigned, int, unsigned*) F(void, TextureStorage2D, unsigned, int, unsigned, int, int)
    F(void, TextureSubImage2D, unsigned, int, int, int, int, int, unsigned, unsigned, const void*) F(void, TextureParameteri, unsigned, unsigned, int) F(void, BindTextureUnit, unsigned, unsigned) F(void, BindSampler, unsigned, unsigned)
    F(void, Enable, unsigned) F(void, Disable, unsigned) F(unsigned char, IsEnabled, unsigned) F(void, GetIntegerv, unsigned, int*) F(void, DepthMask, unsigned char) F(void, DepthFunc, unsigned)
    F(unsigned, CreateShader, unsigned) F(void, ShaderSource, unsigned, int, const char* const*, const int*) F(void, CompileShader, unsigned) F(unsigned, CreateProgram) F(void, AttachShader, unsigned, unsigned) F(void, LinkProgram, unsigned)
    F(void, GetProgramiv, unsigned, unsigned, int*) F(void, GetProgramInfoLog, unsigned, int, int*, char*) F(void, DeleteShader, unsigned) F(void, DeleteProgram, unsigned) F(void, UseProgram, unsigned) F(void, ProgramUniform4fv, unsigned, int, int, const float*)
#undef F
    bool load(void* (*l)(const char*)) {
        bool all = true; const auto get = [&](auto& f, const char* n) { f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(l(n)); if (!f) all = false; };
#define G(n) get(n, "gl" #n);
        G(CreateVertexArrays) G(BindVertexArray) G(DrawArrays) G(CreateTextures) G(TextureStorage2D) G(TextureSubImage2D) G(TextureParameteri) G(BindTextureUnit) G(BindSampler) G(Enable) G(Disable) G(IsEnabled) G(GetIntegerv) G(DepthMask) G(DepthFunc)
        G(CreateShader) G(ShaderSource) G(CompileShader) G(CreateProgram) G(AttachShader) G(LinkProgram) G(GetProgramiv) G(GetProgramInfoLog) G(DeleteShader) G(DeleteProgram) G(UseProgram) G(ProgramUniform4fv)
#undef G
        return all;
    }
} gl;
constexpr unsigned kUnit = 60;
struct Keep {
    int program = 0, array = 0, mask = 0, func = 0; bool on[5] = {};
    static constexpr unsigned what[5] = {0x0B71, 0x0B44, 0x0BE2, 0x0C11, 0x0B90};
    Keep() { gl.GetIntegerv(0x8B8D, &program); gl.GetIntegerv(0x85B5, &array); gl.GetIntegerv(0x0B72, &mask); gl.GetIntegerv(0x0B74, &func); for (int i = 0; i < 5; ++i) on[i] = gl.IsEnabled(what[i]) != 0; }
    ~Keep() { for (int i = 0; i < 5; ++i) (on[i] ? gl.Enable : gl.Disable)(what[i]); gl.DepthMask(static_cast<unsigned char>(mask)); gl.DepthFunc(unsigned(func)); gl.UseProgram(unsigned(program)); gl.BindVertexArray(unsigned(array)); gl.BindTextureUnit(kUnit, 0); }
};
const char* const kVs = R"(#version 450 core
layout(location=0) uniform vec4 place;                                   // on the screen: its foot
layout(location=1) uniform vec4 box;                                     // left, top, right, bottom there
out vec2 dot_;
void main(){
    vec2 at=vec2(gl_VertexID&1,gl_VertexID>>1&1);
    dot_=at;
    gl_Position=vec4(place.xy+mix(box.xy,box.zw,at),place.zw);
})";
const char* const kFs = R"(#version 450 core
layout(binding=60) uniform sampler2D art;
layout(location=2) uniform vec4 light;
in vec2 dot_;
out vec4 colour;
void main(){
    ivec2 size=textureSize(art,0);
    vec4 c=texelFetch(art,min(ivec2(dot_*vec2(size)),size-1),0);
    if(c.a<.5) discard;
    colour=vec4(c.rgb*light.rgb,1.);
})";
struct Shown { bool tried = false; unsigned program = 0, array = 0, art[PictureCount] = {}; } shown;

bool open(void* (*load)(const char*)) {
    if (shown.tried) return shown.program != 0;
    shown.tried = true;
    if (!gl.load(load)) return false;
    const unsigned p = gl.CreateProgram();
    for (int i = 0; i < 2; ++i) { const unsigned q = gl.CreateShader(i ? 0x8B30 : 0x8B31); gl.ShaderSource(q, 1, i ? &kFs : &kVs, nullptr); gl.CompileShader(q); gl.AttachShader(p, q); gl.DeleteShader(q); }
    gl.LinkProgram(p);
    int ok = 0; gl.GetProgramiv(p, 0x8B82, &ok);
    if (!ok) { char why[1024] = {}; gl.GetProgramInfoLog(p, 1023, nullptr, why); log("flat: does not link: %s", why); gl.DeleteProgram(p); return false; }
    gl.CreateVertexArrays(1, &shown.array);
    shown.program = p;
    return true;
}
unsigned art_of(int which, const Art& a) {
    unsigned& t = shown.art[which];
    if (!t && !a.dots.empty()) {
        gl.CreateTextures(0x0DE1, 1, &t);
        gl.TextureStorage2D(t, 1, 0x8C43, a.w, a.h);       // the colours as a monitor of 1996 had them
        gl.TextureSubImage2D(t, 0, 0, 0, a.w, a.h, 0x1908, 0x1401, a.dots.data());
        for (unsigned k : {0x2800u, 0x2801u}) gl.TextureParameteri(t, k, 0x2600);
    }
    return t;
}
}   // namespace

bool wanted() { return some.load(std::memory_order_relaxed) && album.load(); }

void draw(void* (*load)(const char*), const float* rows, const float* proj, const float light[3]) {
    const Album* const a = album.load();
    if (!a || !open(load)) return;
    Near n;
    { std::lock_guard<std::mutex> hold(gate); n = near_now; }
    if (!n.n) return;
    const Keep keep;
    gl.UseProgram(shown.program); gl.BindVertexArray(shown.array); gl.BindSampler(kUnit, 0);
    for (const unsigned k : {0x0B44u, 0x0BE2u, 0x0C11u, 0x0B90u}) gl.Disable(k);
    gl.Enable(0x0B71); gl.DepthMask(1); gl.DepthFunc(0x0203);
    const float lit[4] = {light[0], light[1], light[2], 1}, foot = rows[5] < 0 ? -1.f : 1.f;       // down in the world, on the screen
    gl.ProgramUniform4fv(shown.program, 2, 1, lit);
    for (int i = 0; i < n.n; ++i) {
        const Stand& q = n.it[i]; const Art& art = (*a)[size_t(q.picture)];
        const float d[3] = {float(q.x) - rows[3], float(q.y) - rows[7], float(q.z) - rows[11]};
        float v[3];
        for (int k = 0; k < 3; ++k) v[k] = rows[k * 4] * d[0] + rows[k * 4 + 1] * d[1] + rows[k * 4 + 2] * d[2];
        if (-v[2] < 40) continue;
        const unsigned t = art_of(q.picture, art);
        if (!t) continue;
        const float place[4] = {proj[0] * v[0], proj[5] * v[1], proj[10] * v[2] + proj[14], -v[2]};
        const float box[4] = {proj[0] * art.left, proj[5] * foot * art.top, proj[0] * art.right, proj[5] * foot * art.bottom};
        gl.ProgramUniform4fv(shown.program, 0, 1, place); gl.ProgramUniform4fv(shown.program, 1, 1, box);
        gl.BindTextureUnit(kUnit, t);
        gl.DrawArrays(5, 0, 4);
    }
}

void tick() {
    const uint8_t* const her = tr1::lara_item();
    const bool here = her && *reinterpret_cast<const int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER) == 0;
    Near n;
    if (here) {
        found.open();
        if (asked.exchange(1) == 0 && !QueueUserWorkItem(fetch, nullptr, WT_EXECUTELONGFUNCTION)) asked = 0;
        int32_t p[3]; std::memcpy(p, her + tr1::ITEM_POS_X, sizeof p);
        int beside = -1; float least = 2.5f * 434;
        const auto look = [&](const Stand& q, int which) {
            const float x = float(q.x - p[0]), y = float(q.y - p[1]), z = float(q.z - p[2]), far_ = std::hypot(x, z);
            if (far_ > kFar || std::fabs(y) > kFar) return;
            if (n.n < 8) n.it[n.n++] = q;
            if (which >= 0 && far_ < least && std::fabs(y) < 2 * 434.f) { least = far_; beside = which; }
        };
        if (s.trying) look(s.trial, -1);
        constexpr uint32_t rest = (1u << (kStands - 1)) - 1;
        for (int i = 0; i < kStands; ++i) if (i < kStands - 1 || (found.bits & rest) == rest) look(stands[i], i);
        if (beside != s.beside) { s.beside = beside; s.since = 0; }
        // a moment beside it, with nothing else going on
        if (beside >= 0 && !(found.bits >> beside & 1) && !quest_scene_on() && !filmplay::live() && album.load() && ++s.since > 12) come_upon(beside);
        found.save();
    } else s.beside = -1;
    some = n.n > 0;
    std::lock_guard<std::mutex> hold(gate);
    near_now = n;
}

void test(std::istream& in) {
    std::string word, name;
    in >> word;
    if (word == "try") {
        Stand q{};
        in >> name >> q.x >> q.y >> q.z;
        for (int i = 0; i < PictureCount; ++i) if (name == sources[i].name) { q.picture = Picture(i); s.trial = q; s.trying = bool(in); }
        log("testctl: flat try %s %d %d %d: %s", name.c_str(), q.x, q.y, q.z, s.trying ? "there" : "no");
    } else if (word == "clear") s.trying = false;
    else if (word == "found") { int n = 0; if (in >> n && n >= 0 && n <= kStands) { found.bits = (n < 32 ? 1u << n : 0u) - 1; s.since = 0; s.beside = -1; } }
    else if (word == "forget") { found.bits = 0; s.since = 0; }
    int32_t p[3] = {}; int yaw = 0;
    if (const uint8_t* const her = tr1::lara_item()) { std::memcpy(p, her + tr1::ITEM_POS_X, sizeof p); yaw = *reinterpret_cast<const int16_t*>(her + tr1::ITEM_ROT_Y); }
    log("testctl: flat she is at %d %d %d facing %d, room %d; found %08x of %d", p[0], p[1], p[2], int(std::lround(yaw * 360. / 65536)), int(tr1::lara_item() ? *reinterpret_cast<const int16_t*>(tr1::lara_item() + tr1::ITEM_ROOM) : -1), found.bits, kStands);
}
}
