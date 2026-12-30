// See home.h.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "home.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <vector>

namespace trmod { void log(const char* fmt, ...); }
namespace stage {
namespace {
using GLuint = unsigned; using GLint = int; using GLenum = unsigned; using GLsizei = int;
struct Room { int x, z, nx, nz, top, low, flags, at, other; };
struct Sub { int room, type; float param[4]; int at, n[3]; float lo[3], hi[3]; };
struct Part { int type; float param[4]; int at, n[3]; };
struct Item { int kind, first, count, room; float x, y, z, yaw, cube[18]; int row, rows, rate, big; };
static_assert(sizeof(Room) == 36 && sizeof(Sub) == 64 && sizeof(Part) == 36 && sizeof(Item) == 120, "pack.py");
struct Head { char tag[8]; int rooms, subs, pics, items, parts, bones, rows, turn, sky; float sun[6]; int size[7]; };       // small doors vertex index mvertex mindex rows
std::vector<Room> room; std::vector<Sub> sub; std::vector<Part> part; std::vector<Item> item;
std::vector<uint8_t> amb;                                    // 18 bytes a sector, the rooms one behind the other
std::vector<uint8_t> small_; std::vector<int16_t> door;
Head head = {};
GLuint vao[2], bones, pics, samplers[3];
struct Program { GLuint p = 0; std::map<std::string, GLint> u; GLint operator[](const char* n) { const auto i = u.find(n); return i == u.end() ? -1 : i->second; } } P[3];       // rooms, rooms cut, things
bool ready = false;
void* (*load)(const char*) = nullptr;
template<class F> F get(const char* n) { return reinterpret_cast<F>(load(n)); }
#define G(R, N, A) R(__stdcall* N) A = nullptr;
#define FUNCTIONS(X) X(void, UseProgram, (GLuint)) X(void, BindVertexArray, (GLuint)) X(void, UniformMatrix4fv, (GLint, GLsizei, unsigned char, const float*)) X(void, Uniform1f, (GLint, float)) \
    X(void, Uniform3fv, (GLint, GLsizei, const float*)) X(void, Uniform2fv, (GLint, GLsizei, const float*)) X(void, Uniform4fv, (GLint, GLsizei, const float*)) X(void, Uniform1i, (GLint, GLint)) \
    X(void, DrawElements, (GLenum, GLsizei, GLenum, const void*)) X(void, Enable, (GLenum)) X(void, Disable, (GLenum)) X(void, DepthMask, (unsigned char)) X(void, DepthFunc, (GLenum)) X(void, CullFace, (GLenum)) X(void, FrontFace, (GLenum)) \
    X(void, BlendFunc, (GLenum, GLenum)) X(void, BindTextureUnit, (GLuint, GLuint)) X(void, BindSampler, (GLuint, GLuint))
struct { FUNCTIONS(G) } gl;
bool whole(const std::wstring& path, std::vector<uint8_t>& out) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") || !f) return false;
    _fseeki64(f, 0, SEEK_END); out.resize(size_t(_ftelli64(f))); _fseeki64(f, 0, SEEK_SET);
    const bool ok = out.empty() || fread(out.data(), 1, out.size(), f) == out.size();
    fclose(f);
    return ok;
}
bool program(Program& o, const std::wstring& vs, const std::wstring& fs, std::string& why) {
    const auto make = get<GLuint(__stdcall*)(GLenum)>("glCreateShader");
    const auto source = get<void(__stdcall*)(GLuint, GLsizei, const char* const*, const GLint*)>("glShaderSource");
    const auto compile = get<void(__stdcall*)(GLuint)>("glCompileShader");
    const auto attach = get<void(__stdcall*)(GLuint, GLuint)>("glAttachShader");
    const auto say = get<void(__stdcall*)(GLuint, GLsizei, GLsizei*, char*)>("glGetProgramInfoLog"), tell = get<void(__stdcall*)(GLuint, GLsizei, GLsizei*, char*)>("glGetShaderInfoLog");
    o.p = get<GLuint(__stdcall*)()>("glCreateProgram")();
    for (int k = 0; k < 2; ++k) {
        std::vector<uint8_t> t;
        if (!whole(k ? fs : vs, t)) { why = "no program of the level"; return false; }
        const char* s = reinterpret_cast<const char*>(t.data()); const GLint n = GLint(t.size());
        const GLuint h = make(k ? 0x8B30 : 0x8B31);
        source(h, 1, &s, &n); compile(h); attach(o.p, h);
        char msg[600] = {}; tell(h, 599, nullptr, msg); if (*msg) trmod::log("level: %s", msg);
    }
    get<void(__stdcall*)(GLuint)>("glLinkProgram")(o.p);
    GLint ok = 0, n = 0;
    const auto ask = get<void(__stdcall*)(GLuint, GLenum, GLint*)>("glGetProgramiv");
    ask(o.p, 0x8B82, &ok);
    if (!ok) { char msg[600] = {}; say(o.p, 599, nullptr, msg); why = msg; return false; }
    ask(o.p, 0x8B86, &n);
    for (GLint i = 0; i < n; ++i) {
        char name[80] = {}; GLint size; GLenum type;
        get<void(__stdcall*)(GLuint, GLuint, GLsizei, GLsizei*, GLint*, GLenum*, char*)>("glGetActiveUniform")(o.p, GLuint(i), 79, nullptr, &size, &type, name);
        const GLint at = get<GLint(__stdcall*)(GLuint, const char*)>("glGetUniformLocation")(o.p, name);
        if (char* b = strchr(name, '[')) *b = 0;
        o.u[name] = at;
    }
    gl.UseProgram(o.p);
    const char* const units[] = {"uTex", "uWrap", "uMirror", "uBones"};
    for (int i = 0; i < 4; ++i) if (o[units[i]] >= 0) gl.Uniform1i(o[units[i]], i);
    return true;
}
int cell(const Room& r, int x, int z) { const int i = (x - r.x) >> 10, j = (z - r.z) >> 10; return r.at < 0 || i < 0 || j < 0 || i >= r.nx || j >= r.nz ? -1 : r.at + i * r.nz + j; }
double lean(int s, double x, double z) {
    const int8_t* d = reinterpret_cast<const int8_t*>(small_.data()) + s * 12 + 4;
    const double fx = x / 1024 - std::floor(x / 1024), fz = z / 1024 - std::floor(z / 1024);
    return ((d[0] * (1 - fz) + d[1] * fz) * (1 - fx) + (d[2] * (1 - fz) + d[3] * fz) * fx) * 256;
}
}
bool home_open(const std::wstring& folder, const std::wstring& game, trmod::city::Loader from, std::string& why) {
    load = from;
#undef G
#define G(R, N, A) gl.N = get<decltype(gl.N)>("gl" #N);
    FUNCTIONS(G)
    std::vector<uint8_t> b;
    if (!whole(folder + L"\\home.bin", b) || b.size() < sizeof head || memcmp(b.data(), "STAGEHM1", 8)) { why = "no home.bin (pack.py)"; return false; }
    size_t at = 0;
    const auto take = [&](void* to, size_t n) { memcpy(to, b.data() + at, n); at += n; };
    take(&head, sizeof head);
    room.resize(size_t(head.rooms)); sub.resize(size_t(head.subs)); item.resize(size_t(head.items)); part.resize(size_t(head.parts));
    std::vector<int> pic(size_t(head.pics));
    take(room.data(), room.size() * sizeof(Room)); take(sub.data(), sub.size() * sizeof(Sub)); take(pic.data(), pic.size() * 4); take(item.data(), item.size() * sizeof(Item)); take(part.data(), part.size() * sizeof(Part));
    small_.resize(size_t(head.size[0])); door.resize(size_t(head.size[1]) / 2);
    take(small_.data(), small_.size()); take(door.data(), door.size() * 2);
    const auto buffer = [&](int k) { GLuint o; get<void(__stdcall*)(GLsizei, GLuint*)>("glCreateBuffers")(1, &o); get<void(__stdcall*)(GLuint, ptrdiff_t, const void*, unsigned)>("glNamedBufferStorage")(o, head.size[k], b.data() + at, 0); at += size_t(head.size[k]); return o; };
    const GLuint v = buffer(2), i = buffer(3), mv = buffer(4), mi = buffer(5);
    struct Field { int n; GLenum type; int at, how; };                     // how: 1 normalised, 2 whole numbers
    const auto fields = [&](GLuint& o, GLuint vb, GLuint ib, int stride, std::initializer_list<Field> f) {
        get<void(__stdcall*)(GLsizei, GLuint*)>("glCreateVertexArrays")(1, &o);
        get<void(__stdcall*)(GLuint, GLuint, GLuint, ptrdiff_t, GLsizei)>("glVertexArrayVertexBuffer")(o, 0, vb, 0, stride);
        get<void(__stdcall*)(GLuint, GLuint)>("glVertexArrayElementBuffer")(o, ib);
        GLuint k = 0;
        for (const Field& q : f) {
            get<void(__stdcall*)(GLuint, GLuint)>("glEnableVertexArrayAttrib")(o, k);
            get<void(__stdcall*)(GLuint, GLuint, GLuint)>("glVertexArrayAttribBinding")(o, k, 0);
            if (q.how == 2) get<void(__stdcall*)(GLuint, GLuint, GLint, GLenum, GLuint)>("glVertexArrayAttribIFormat")(o, k, q.n, q.type, GLuint(q.at));
            else get<void(__stdcall*)(GLuint, GLuint, GLint, GLenum, unsigned char, GLuint)>("glVertexArrayAttribFormat")(o, k, q.n, q.type, q.how == 1, GLuint(q.at));
            ++k;
        }
    };
    fields(vao[0], v, i, 20, {{4, 0x1402, 0, 0}, {4, 0x1401, 8, 0}, {4, 0x1401, 12, 1}, {4, 0x1401, 16, 1}});
    fields(vao[1], mv, mi, 36, {{3, 0x1406, 0, 0}, {2, 0x1406, 12, 0}, {4, 0x1400, 20, 1}, {4, 0x1401, 24, 2}, {4, 0x1401, 28, 1}, {1, 0x1406, 32, 0}});
    const auto create = get<void(__stdcall*)(GLenum, GLsizei, GLuint*)>("glCreateTextures");
    const auto way = get<void(__stdcall*)(GLuint, GLenum, GLint)>("glTextureParameteri");
    create(0x0DE1, 1, &bones);
    const int wide = head.bones * 3;
    get<void(__stdcall*)(GLuint, GLsizei, GLenum, GLsizei, GLsizei)>("glTextureStorage2D")(bones, 1, 0x8814, wide, head.rows);
    get<void(__stdcall*)(GLuint, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*)>("glTextureSubImage2D")(bones, 0, 0, 0, wide, head.rows, 0x1908, 0x1406, b.data() + at);
    way(bones, 0x2801, 0x2600); way(bones, 0x2800, 0x2600);
    create(0x8C1A, 1, &pics);
    get<void(__stdcall*)(GLuint, GLsizei, GLenum, GLsizei, GLsizei, GLsizei)>("glTextureStorage3D")(pics, 6, 0x8E8D, 512, 512, head.pics + 1);
    const auto lay = get<void(__stdcall*)(GLuint, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLsizei, const void*)>("glCompressedTextureSubImage3D");
    std::vector<uint8_t> d;
    int missing = 0;
    for (int k = 0; k < head.pics; ++k) {
        bool there = false;
        for (const wchar_t* g : {L"\\1", L"\\2", L"\\3"}) if (!there) there = whole(game + g + L"\\TEX\\" + std::to_wstring(pic[size_t(k)]) + L".DDS", d) && d.size() > 148;
        if (!there) { ++missing; continue; }
        size_t o = !memcmp(d.data() + 84, "DX10", 4) ? 148 : 128;
        for (int m = 0; m < 6; ++m) { const int w = 512 >> m; const size_t n = size_t(w / 4) * size_t(w / 4) * 16; if (o + n > d.size()) break; lay(pics, m, 0, 0, k + 1, w, w, 1, 0x8E8D, GLsizei(n), d.data() + o); o += n; }
    }
    get<void(__stdcall*)(GLsizei, GLuint*)>("glCreateSamplers")(3, samplers);
    const auto set = get<void(__stdcall*)(GLuint, GLenum, GLint)>("glSamplerParameteri");
    for (int k = 0; k < 3; ++k) { const int wrap = k == 0 ? 0x812F : k == 1 ? 0x2901 : 0x8370; set(samplers[k], 0x2802, wrap); set(samplers[k], 0x2803, wrap); set(samplers[k], 0x2801, 0x2703); set(samplers[k], 0x2800, 0x2601); set(samplers[k], 0x84FE, 8); }
    if (!program(P[0], folder + L"\\room.vs", folder + L"\\solid.fs", why) || !program(P[1], folder + L"\\room.vs", folder + L"\\cut.fs", why) || !program(P[2], folder + L"\\model.vs", folder + L"\\cut.fs", why)) return false;
    whole(folder + L"\\light.bin", amb);
    trmod::log("level: %d rooms, %d pieces, %d pictures (%d missing), %d things", head.rooms, head.subs, head.pics, missing, head.items);
    return ready = true;
}
void home_draw(const trmod::city::View& v, double seconds) {
    if (!ready) return;
    float m[16] = {};
    for (int c = 0; c < 3; ++c) for (int r = 0; r < 4; ++r) for (int k = 0; k < 3; ++k) m[c * 4 + r] += v.proj[k * 4 + r] * v.rows[k * 4 + c];
    for (int r = 0; r < 4; ++r) m[12 + r] = v.proj[12 + r];
    const float e[3] = {v.rows[3], v.rows[7], v.rows[11]};
    const float zero[3] = {}, fog[3] = {.42f, .44f, .47f};
    float plane[4][3];
    for (int k = 0; k < 4; ++k) { const int a = k < 2 ? 0 : 1; const float s = k & 1 ? -1.f : 1.f; float l = 0; for (int i = 0; i < 3; ++i) { plane[k][i] = -v.rows[8 + i] + s * v.rows[4 * a + i] * v.proj[a ? 5 : 0]; l += plane[k][i] * plane[k][i]; } for (float& q : plane[k]) q /= std::sqrt(l); }
    const auto seen = [&](const float* lo, const float* hi) { for (const auto& n : plane) { float d = 0; for (int i = 0; i < 3; ++i) d += (n[i] > 0 ? hi[i] : lo[i]) * n[i]; if (d < 0) return false; } return true; };
    const auto use = [&](Program& p, bool haze, bool add) {
        gl.UseProgram(p.p);
        gl.UniformMatrix4fv(p["uVP"], 1, 0, m); gl.Uniform1f(p["uTime"], float(std::fmod(seconds, 4096.))); gl.Uniform1f(p["uBright"], 1);
        gl.Uniform3fv(p["uFog"], 1, haze && !add ? fog : zero); gl.Uniform1f(p["uFogR"], haze ? 210.f * 1024 : 0);
        if (p["uEye"] >= 0) gl.Uniform3fv(p["uEye"], 1, e);
        if (p["uSunDir"] >= 0) gl.Uniform3fv(p["uSunDir"], 1, head.sun);
    };
    const auto sided = [](int t) { return t == 0 || t == 3 || t == 6 || t == 7; };
    const auto cut = [](int t) { return t >= 6 && t <= 8; };
    static std::vector<const Sub*> list[4], sky;                            // solid, leaves, glass, glow
    for (auto& l : list) l.clear();
    sky.clear();
    for (const Sub& s : sub) {
        if (s.room == head.sky) { sky.push_back(&s); continue; }
        const Room& r = room[size_t(s.room)];
        if (r.other) continue;
        const float lo[3] = {s.lo[0] + r.x - e[0], s.lo[1] - e[1], s.lo[2] + r.z - e[2]}, hi[3] = {s.hi[0] + r.x - e[0], s.hi[1] - e[1], s.hi[2] + r.z - e[2]};
        if (!seen(lo, hi)) continue;
        if (s.n[0]) list[cut(s.type)].push_back(&s);
        if (s.n[1]) list[2].push_back(&s);
        if (s.n[2]) list[3].push_back(&s);
    }
    const auto pieces = [&](Program& p, const std::vector<const Sub*>& l, int k, bool haze, bool heaven) {
        if (l.empty()) return;
        use(p, haze, k > 1);
        gl.BlendFunc(1, k > 1 ? 1 : 0x0303);
        for (const Sub* s : l) {
            if (!s->n[k]) continue;
            const Room* r = heaven ? nullptr : &room[size_t(s->room)];
            const float at[3] = {r ? r->x - e[0] : 0, r ? -e[1] : 0, r ? r->z - e[2] : 0};
            gl.Uniform3fv(p["uAt"], 1, at); gl.Uniform4fv(p["uParam"], 1, s->param); gl.Uniform1i(p["uType"], heaven && s->type == 0 ? 99 : s->type);
            sided(s->type) ? gl.Enable(0x0B44) : gl.Disable(0x0B44);
            gl.DrawElements(4, s->n[k], 0x1405, reinterpret_cast<const void*>(size_t(s->at + (k ? s->n[0] : 0) + (k > 1 ? s->n[1] : 0)) * 4));
        }
    };
    const auto things = [&](int k) {
        gl.BindVertexArray(vao[1]);
        Program& p = P[2];
        use(p, true, k > 1);
        gl.Disable(0x0B44); gl.BlendFunc(1, k > 1 ? 1 : 0x0303);
        for (const Item& q : item) {
            const float at[3] = {q.x - e[0], q.y - e[1], q.z - e[2]}, far_ = std::sqrt(at[0] * at[0] + at[1] * at[1] + at[2] * at[2]), size = float(q.big);
            if (room[size_t(q.room)].other || far_ > 90 * 1024 + size) continue;
            const float lo[3] = {at[0] - size, at[1] - size, at[2] - size}, hi[3] = {at[0] + size, at[1] + size, at[2] + size};
            if (!seen(lo, hi)) continue;
            const float turn[2] = {std::cos(q.yaw), std::sin(q.yaw)}, out = room[size_t(q.room)].flags & 256 ? 1.f : 0.f, sun[3] = {head.sun[3] * out, head.sun[4] * out, head.sun[5] * out};
            const double t = q.rows > 1 ? std::fmod(seconds * 30 / q.rate + q.kind * 7.3, double(q.rows)) : 0;
            const int a = int(t);
            const float row[3] = {float(q.row + a), float(q.row + (a + 1) % (std::max)(1, q.rows)), float(t - a)};
            gl.Uniform3fv(p["uAt"], 1, at); gl.Uniform2fv(p["uTurn"], 1, turn); gl.Uniform3fv(p["uCube"], 6, q.cube); gl.Uniform3fv(p["uSun"], 1, sun); gl.Uniform3fv(p["uRow"], 1, row);
            for (int n = q.first; n < q.first + q.count; ++n) {
                const Part& s = part[size_t(n)];
                if (!s.n[k]) continue;
                gl.Uniform4fv(p["uParam"], 1, s.param); gl.Uniform1i(p["uType"], s.type);
                gl.DrawElements(4, s.n[k], 0x1405, reinterpret_cast<const void*>(size_t(s.at + (k ? s.n[0] : 0) + (k > 1 ? s.n[1] : 0)) * 4));
            }
        }
        gl.BindVertexArray(vao[0]);
    };
    for (GLuint k = 0; k < 3; ++k) { gl.BindTextureUnit(k, pics); gl.BindSampler(k, samplers[k]); }
    gl.BindTextureUnit(3, bones); gl.BindSampler(3, 0);
    gl.BindVertexArray(vao[0]);
    gl.FrontFace(head.turn < 0 ? 0x0900 : 0x0901); gl.CullFace(0x0405);
    gl.Disable(0x0B71); gl.DepthMask(0); gl.Disable(0x0BE2);
    pieces(P[0], sky, 0, false, true);
    gl.Enable(0x0BE2);
    for (int k = 1; k < 3; ++k) pieces(P[0], sky, k, false, true);
    gl.Disable(0x0BE2); gl.Enable(0x0B71); gl.DepthMask(1); gl.DepthFunc(0x0203);
    pieces(P[0], list[0], 0, true, false); pieces(P[1], list[1], 0, true, false); things(0);
    gl.Enable(0x0BE2); gl.DepthMask(0);
    pieces(P[0], list[2], 1, true, false); pieces(P[0], list[3], 2, true, false); things(1); things(2);
    gl.DepthMask(1); gl.Disable(0x0BE2); gl.Disable(0x0B44); gl.FrontFace(0x0901);
    for (GLuint k = 0; k < 4; ++k) { gl.BindSampler(k, 0); gl.BindTextureUnit(k, 0); }
    gl.BindVertexArray(0); gl.UseProgram(0);
}
bool home_light(double x, double y, double z, float (*cube)[4]) {
    size_t first = 0, best = 0; int tall = 1 << 30; const Room* in = nullptr;
    for (const Room& r : room) {
        const size_t here = first; first += size_t(r.nx) * size_t(r.nz);
        const int s = r.other ? -1 : cell(r, int(std::floor(x)), int(std::floor(z)));
        if (s < 0 || door[size_t(s)] >= 0 || y < r.top - 1 || y > r.low + 1 || r.low - r.top >= tall || first * 18 > amb.size()) continue;
        tall = r.low - r.top; best = here; in = &r;
    }
    if (!in) return false;
    // Between the middles of the sectors; one that is dark (walled, or something stands on it) does not count.
    const double u = (x - in->x) / 1024 - .5, w = (z - in->z) / 1024 - .5;
    double sum[18] = {}, all = 0;
    for (int wide = 1; wide < 40 && all <= 0; ++wide) for (int i = int(std::floor(u)) + 1 - wide; i <= int(std::floor(u)) + wide; ++i) for (int j = int(std::floor(w)) + 1 - wide; j <= int(std::floor(w)) + wide; ++j) {
        if (i < 0 || j < 0 || i >= in->nx || j >= in->nz) continue;
        const uint8_t* c = &amb[(best + size_t(i) * size_t(in->nz) + size_t(j)) * 18];
        const double k = (std::max)(1e-4, wide - std::abs(u - i)) * (std::max)(1e-4, wide - std::abs(w - j));
        if (!std::any_of(c, c + 18, [](uint8_t v) { return v != 0; })) continue;
        all += k;
        for (int a = 0; a < 18; ++a) sum[a] += k * (c[a] / 255.);
    }
    if (all <= 0) return false;
    for (int a = 0; a < 18; ++a) cube[a / 3][a % 3] = float(sum[a] / all);
    static const Room* told = nullptr;
    if (told != in) { told = in; trmod::log("light: room %d at %.0f %.0f %.0f: %.3f %.3f %.3f", int(in - room.data()), x, y, z, cube[0][0], cube[0][1], cube[0][2]); }
    return true;
}
bool home_floor(double x, double y, double z, float* height) {
    if (room.empty()) return false;
    double best = 1e9;
    for (const Room& r : room) {                                            // of all floors under this place the first one below y
        const int s = r.other ? -1 : cell(r, int(std::floor(x)), int(std::floor(z)));
        if (s < 0 || door[size_t(s)] >= 0 || small_[size_t(s) * 12 + 2] != 255) continue;
        const int f = reinterpret_cast<const int8_t*>(small_.data())[s * 12];
        if (f == -127) continue;
        const double h = f * 256 + lean(s, x, z);
        if (h >= y - 1 && h < best) best = h;
    }
    if (best > 1e8) return false;
    *height = float(best);
    return true;
}
}
