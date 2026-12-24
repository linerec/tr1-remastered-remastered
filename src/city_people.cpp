// The crowd. The processor picks for everybody which rows of the motion picture they stand in and between; the card
// finds
// out who is seen and how finely, turns their joints, and sends each garment to the draw of its mesh.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "city_people.h"
#include "made.h"
#include "card_clock.h"
#include "shed.h"
#include "city_shaders.h"
#include "city_people_shaders.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace trmod {
void log(const char* fmt, ...);
namespace city {
namespace {
using GLuint = unsigned; using GLint = int; using GLenum = unsigned; using GLsizei = int; using GLfloat = float;
using GLboolean = unsigned char; using GLbitfield = unsigned; using GLintptr = ptrdiff_t;
using GLuint64 = unsigned long long;
#define FOLK_GL(X) \
    X(void, DepthFunc, (GLenum)) X(void, ColorMask, (GLboolean, GLboolean, GLboolean, GLboolean)) \
    X(void, CreateBuffers, (GLsizei, GLuint*)) X(void, NamedBufferData, (GLuint, GLintptr, const void*, GLenum)) \
    X(void, NamedBufferSubData, (GLuint, GLintptr, GLintptr, const void*)) \
    X(void, DeleteBuffers, (GLsizei, const GLuint*)) \
    X(void, CopyNamedBufferSubData, (GLuint, GLuint, GLintptr, GLintptr, GLintptr)) \
    X(void, GetNamedBufferSubData, (GLuint, GLintptr, GLintptr, void*)) \
    X(void, BindBufferBase, (GLenum, GLuint, GLuint)) X(void, BindBuffer, (GLenum, GLuint)) \
    X(void, CreateVertexArrays, (GLsizei, GLuint*)) X(void, BindVertexArray, (GLuint)) \
    X(void, DeleteVertexArrays, (GLsizei, const GLuint*)) \
    X(void, VertexArrayVertexBuffer, (GLuint, GLuint, GLuint, GLintptr, GLsizei)) \
    X(void, VertexArrayElementBuffer, (GLuint, GLuint)) \
    X(void, EnableVertexArrayAttrib, (GLuint, GLuint)) X(void, VertexArrayAttribBinding, (GLuint, GLuint, GLuint)) \
    X(void, VertexArrayAttribIFormat, (GLuint, GLuint, GLint, GLenum, GLuint)) \
    X(void, VertexArrayAttribFormat, (GLuint, GLuint, GLint, GLenum, GLboolean, GLuint)) \
    X(void, VertexArrayBindingDivisor, (GLuint, GLuint, GLuint)) \
    X(GLuint, CreateShader, (GLenum)) X(void, ShaderSource, (GLuint, GLsizei, const char* const*, const GLint*)) \
    X(void, CompileShader, (GLuint)) \
    X(void, GetShaderiv, (GLuint, GLenum, GLint*)) X(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei*, char*)) \
    X(void, DeleteShader, (GLuint)) \
    X(GLuint, CreateProgram, ()) X(void, AttachShader, (GLuint, GLuint)) X(void, LinkProgram, (GLuint)) \
    X(void, GetProgramiv, (GLuint, GLenum, GLint*)) \
    X(void, GetProgramInfoLog, (GLuint, GLsizei, GLsizei*, char*)) X(void, DeleteProgram, (GLuint)) \
    X(void, UseProgram, (GLuint)) \
    X(void, ProgramUniform4iv, (GLuint, GLint, GLsizei, const GLint*)) \
    X(void, ProgramUniform4fv, (GLuint, GLint, GLsizei, const GLfloat*)) \
    X(void, DispatchCompute, (GLuint, GLuint, GLuint)) X(void, MemoryBarrier, (GLbitfield)) \
    X(void, MultiDrawElementsIndirect, (GLenum, GLenum, const void*, GLsizei, GLsizei)) \
    X(void, DrawArraysInstanced, (GLenum, GLint, GLsizei, GLsizei)) \
    X(void, CreateTextures, (GLenum, GLsizei, GLuint*)) \
    X(void, TextureStorage2D, (GLuint, GLsizei, GLenum, GLsizei, GLsizei)) \
    X(void, TextureStorage3D, (GLuint, GLsizei, GLenum, GLsizei, GLsizei, GLsizei)) \
    X(void, TextureSubImage2D, (GLuint, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*)) \
 \
    X(void, CompressedTextureSubImage3D, (GLuint, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, \
                                          GLsizei, const void*)) \
    X(void, TextureParameteri, (GLuint, GLenum, GLint)) X(void, TextureParameterf, (GLuint, GLenum, GLfloat)) \
    X(void, BindTextureUnit, (GLuint, GLuint)) \
    X(void, BindSampler, (GLuint, GLuint)) X(void, BlendFuncSeparate, (GLenum, GLenum, GLenum, GLenum)) \
    X(void, GenQueries, (GLsizei, GLuint*)) X(void, DeleteQueries, (GLsizei, const GLuint*)) X(void, QueryCounter, (GLuint, GLenum)) \
    X(void, GetQueryObjectiv, (GLuint, GLenum, GLint*)) \
    X(void, GetQueryObjectui64v, (GLuint, GLenum, GLuint64*))
#define FOLK_GL1(X) \
    X(void, Enable, (GLenum)) X(void, Disable, (GLenum)) X(void, GetIntegerv, (GLenum, GLint*)) \
    X(void, DepthMask, (GLboolean)) \
    X(void, DeleteTextures, (GLsizei, const GLuint*)) X(GLenum, GetError, ())
struct Gl {
#define X(R, N, A) R(__stdcall* N) A = nullptr;
    FOLK_GL(X) FOLK_GL1(X)
#undef X
} gl;

constexpr GLenum SSBO = 0x90D2, INDIRECT = 0x8F3F, TRIS = 4, STATIC = 0x88E4, DYNAMIC = 0x88E8, ARRAY2D = 0x8C1A,
    TEX2D = 0x0DE1, CULL = 0x0B44, BLEND = 0x0BE2;
constexpr int kSlots = 42;
// the motion picture: so many rows, at most so many of them side by side
constexpr unsigned kRows = 4096, kBeside = 16;
constexpr unsigned kPlaces = 2048;

// people.trp, laras_home/city/people97.py writes it.
struct Vertex { int16_t p[4]; int8_t n[4]; uint16_t uv[2]; uint8_t bone[4], weight[4]; };
struct Mesh { uint32_t first[4], count[4], base[4]; uint32_t hair; float r; uint32_t pad[2]; };
struct Bit { uint32_t mesh, how, a, b, c, more, d, e; };
struct Look { uint32_t kind; float tall, build, legs; uint32_t skin, hair, n; float r, head[4], shape[4], hat[4];
    Bit bit[16]; };
// stride: metres of one double step; flags: 1 goes on, 2 walks, 4 a piece: its end is not its beginning,
// 8 one that shows its manner by itself
struct Clip { uint32_t row, rows; float fps, stride, cycles; uint32_t flags, pad[2]; };
constexpr int kOwn = ActFlee + 1;                                            // acts each look has a clip of its own for
// that clip for each, and four that lend arms
struct Choice { uint8_t clip[32]; };
// Of an act, a manner and a sex. how: 0 each look's own, 1 its pieces go on and on, 2 one of them once and then the act
// rest, 3 one of them by the ground; own: it shows the manner as it is.
struct Set { uint16_t clip[6]; uint8_t n, how, rest, own; };
struct Kind { char name[16]; uint32_t first, count; };
// Of a film: from which row of the lent ones, how many, metres of a unit of the way; 1 goes round, 2 the ground says
// nothing to the feet.
struct Lent { char name[40]; uint32_t row, rows; float fps, way; uint32_t flags, pad; };
struct Worn { uint16_t look[4]; };          // the same person's rows: spring and autumn, summer, winter, indoors
struct Cmd { uint32_t count, instances, first; int32_t base; uint32_t instance; };
struct Folk { float p[4]; uint32_t row[4]; float mix[4]; uint32_t more[4]; uint32_t own[2]; float fall[2], bent[4], motion[4], injury[4]; };
constexpr unsigned kBents = 6;              // people_acts.py, bents(): each for a man and a woman
constexpr size_t kState = 72 * 16;                                           // STATE of city_people_shaders.h
static_assert(kPeople <= 2048, "eleven bits for a place");
static_assert(sizeof(Vertex) == 24 && sizeof(Mesh) == 64 && sizeof(Bit) == 32 && sizeof(Look) == 592
    && sizeof(Clip) == 32 && sizeof(Kind) == 24 && sizeof(Folk) == 128 && sizeof(Set) == 16,
              "people97.py");

// all of a look that is asked for every frame, on one line of the cache
struct Brief { float leg; uint8_t laden, sex, child; uint8_t clip[32]; };

// What is remembered of somebody from one picture to the next. The list may bring them in another order.
struct Place {
    float p[3] = {}, since = 0, fall[2] = {};
    uint16_t look = 0;
    uint8_t act = 0, manner = 0, arms = 0;
    uint32_t beat = 0;          // changes whenever they begin something
    uint32_t whose = 0;         // and this one when somebody else has the place
    unsigned long long seen = 0;
};

struct State {
    std::vector<uint8_t> raw;
    std::vector<Brief> brief;   // laden: whose right hand has something in it when it is free
    const Look* looks = nullptr;
    const Clip* clips = nullptr;
    const int16_t* rows = nullptr;      // of the motion picture, for people_went()
    const Choice* choice = nullptr;
    const Set* sets = nullptr;
    std::vector<Lent> lent;
    std::vector<int16_t> lent_rows;
    unsigned lent_from = 0, lent_room = 0;      // the first row of the picture that is nobody's, and how many there are
    unsigned bearing = 0;       // the row of the first manner's
    unsigned bent = 0;          // of the first way the upper body is turned or knocked
    const Kind* kinds = nullptr;
    const Worn* worn = nullptr;
    float warm = 10;            // degrees of an ordinary day of that time of the year
    size_t looks_n = 0, clips_n = 0, kinds_n = 0;
    unsigned meshes = 0, solid = 0, figures = 0;
    bool ok = false;
    GLuint vb = 0, ib = 0, vao = 0, people = 0, palette = 0, look = 0, joint = 0, seen = 0, mien = 0, gaze = 0,
        clean = 0,
        cmd = 0, visible = 0, empty = 0;
    GLuint motion = 0, picture[5] = {}, ground = 0;      // cloth, folds, parts, heads, pores
    unsigned layers[5] = {}, miens = 0;
    GLuint p_pose = 0, p_dress = 0, p_folk = 0, p_hair = 0, p_fringe = 0, p_cast = 0, p_blob = 0, p_thin = 0;
    GLuint query[24] = {};
    unsigned long long frames = 0;
    Folk folk[kPeople];
    unsigned n = 0;
    Place place[kPeople];
    uint16_t whose[kPeople] = {};       // the place of the i-th of the last list
    float her[3] = {}, way = 0;         // how far whoever is near the lens makes way at all, 0 to 1
    unsigned thin = 0;                  // how many do just now
    unsigned whose_n = 0, high = 0;     // of the places in use, one more than the last
    unsigned long long lists = 1;
    double clock = 0, then = 0;           // of the last picture: what goes on in one place goes by it
    double part[5] = {};        // of the time on the card: lists and joints, shadows, picture; and the processor's
    double cpu = 0;
    Stats stats;
} st;

struct Watch {                  // what the processor spends on the people in a frame
    LARGE_INTEGER a;
    Watch() { QueryPerformanceCounter(&a); }
    ~Watch() {
        LARGE_INTEGER b, f;
        QueryPerformanceCounter(&b);
        QueryPerformanceFrequency(&f);
        st.cpu += double(b.QuadPart - a.QuadPart) * 1000. / double(f.QuadPart);
    }
};

GLuint buffer(const void* p, size_t n, GLenum use = STATIC) {
    GLuint b = 0;
    gl.CreateBuffers(1, &b);
    gl.NamedBufferData(b, GLintptr(n ? n : 16), n ? p : nullptr, use);
    return b;
}
GLuint room(size_t n) {
    GLuint b = 0;
    gl.CreateBuffers(1, &b);
    gl.NamedBufferData(b, GLintptr(n), nullptr, 0x88EA);
    return b;
}
Maker<Gl> made(gl, "people");                                  // made.h: handed over first, asked for at the end, and kept
GLuint shader(GLenum kind, std::initializer_list<const char*> parts, const char* name) { return made.shader(kind, parts, name); }
GLuint program(std::initializer_list<GLuint> parts, const char* name) { return made.program(parts, name); }

template<class T> const T* section(const char* tag, size_t& n) {
    uint32_t count;
    memcpy(&count, st.raw.data() + 8, 4);
    n = 0;
    for (uint32_t i = 0; i < count; ++i) {
        struct { char tag[4]; uint32_t stride; uint64_t at, size; } s;
        memcpy(&s, st.raw.data() + 16 + 24 * size_t(i), 24);
        if (memcmp(s.tag, tag, 4) || s.stride != sizeof(T) || s.at > st.raw.size() || s.size > st.raw.size() - s.at
            || s.at % 16) continue;
        n = size_t(s.size / sizeof(T));
        return reinterpret_cast<const T*>(st.raw.data() + s.at);
    }
    return nullptr;
}
bool read_all(const std::wstring& path) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") || !f) return false;
    _fseeki64(f, 0, SEEK_END);
    const long long n = _ftelli64(f);
    _fseeki64(f, 0, SEEK_SET);
    const bool sized = n > 64 && n < 1ll << 28;
    if (sized) st.raw.resize(size_t(n));
    const bool ok = sized && fread(st.raw.data(), 1, st.raw.size(), f) == st.raw.size();
    fclose(f);
    uint32_t count = 0;
    if (ok) memcpy(&count, st.raw.data() + 8, 4);
    return ok && !memcmp(st.raw.data(), "TRPEOP01", 8) && count <= 64 && 16 + 24ull * count <= st.raw.size();
}

// people.tex: five arrays of pressed pictures with their mips.
bool pictures(const wchar_t* folder) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, (std::wstring(folder) + L"\\people.tex").c_str(), L"rb") || !f) return false;
    uint32_t h[2] = {};
    struct Array { uint32_t press, w, h, layers, mips, pad[3]; } a[5] = {};
    bool ok = fread(h, 4, 2, f) == 2 && h[0] == 0x32585450 && h[1] == 5 && fread(a, sizeof a, 1, f) == 1;
    std::vector<uint8_t> data;
    for (int i = 0; i < 5 && ok; ++i) {
        // smooth BC7, two channels of BC5, one of BC4
        const GLenum how[] = {0x8E8C, 0x8DBD, 0x8DBB};
        const auto side = [](uint32_t n) { return n >= 16 && n <= 2048 && !(n & 3); };
        ok = a[i].press < 3 && side(a[i].w) && side(a[i].h) && a[i].layers && a[i].layers <= 256
            && a[i].mips && a[i].mips <= 10 && (a[i].w >> (a[i].mips - 1)) >= 4 && (a[i].h >> (a[i].mips - 1)) >= 4;
        if (!ok) break;
        GLuint& t = st.picture[i];
        st.layers[i] = a[i].layers;
        gl.CreateTextures(ARRAY2D, 1, &t);
        gl.TextureStorage3D(t, GLsizei(a[i].mips), how[a[i].press], GLsizei(a[i].w), GLsizei(a[i].h),
            GLsizei(a[i].layers));
        for (uint32_t m = 0; m < a[i].mips && ok; ++m) {
            const uint32_t w = a[i].w >> m, e = a[i].h >> m;
            data.resize(size_t((w + 3) / 4) * ((e + 3) / 4) * (a[i].press == 2 ? 8 : 16) * a[i].layers);
            ok = fread(data.data(), 1, data.size(), f) == data.size();
            if (ok) gl.CompressedTextureSubImage3D(t, GLint(m), 0, 0, 0, GLsizei(w), GLsizei(e), GLsizei(a[i].layers),
                how[a[i].press], GLsizei(data.size()), data.data());
        }
        gl.TextureParameteri(t, 0x2801, 0x2703);
        gl.TextureParameteri(t, 0x2800, 0x2601);
        for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(t, e, 0x812F);
        gl.TextureParameterf(t, 0x84FE, i == 0 || i == 3 ? 4.f : 2.f);
    }
    fclose(f);
    return ok;
}

void programs() {
    using namespace glsl;
    const std::string out = std::string("#define VARY out\n") + vary + folk_vary,
        in = std::string("#undef VARY\n#define VARY in\n") + vary + folk_vary;
    const auto vs = [&](const char* how) { return shader(0x8B31, {head, folk, how, out.c_str(), folk_vs}, "corners"); };
    const auto fs = [&](const char* how) { return shader(0x8B30, {head, folk, how, in.c_str(), surface,
        grain, folk_fs}, "surfaces"); };
    st.p_pose = program({shader(0x91B9, {head, folk, pose_cs}, "joints")}, "joints");
    st.p_dress = program({shader(0x91B9, {head, folk, dress_cs}, "lists")}, "lists");
    st.p_folk = program({vs(""), fs("")}, "people");
    st.p_hair = program({vs(""), fs("#define HAIR\n")}, "hair");
    st.p_fringe = program({vs(""), fs("#define HAIR\n#define FRINGE\n")}, "tips of the hair");
    st.p_thin = program({vs(""), shader(0x8B30, {head, in.c_str(), grain, thin_fs}, "who makes way")}, "who makes way");
    st.p_cast = program({vs("#define SHADOW\n"), shader(0x8B30, {"#version 450 core\n", folk_shadow_fs}, "shadows")},
        "shadows");
    st.p_blob = program({shader(0x8B31, {head, folk, blob_vs}, "ground"),
        shader(0x8B30, {"#version 450 core\n", blob_fs}, "ground")}, "ground");
    made.handed();
}
uint32_t stir(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return x ^ (x >> 16); }
float smooth(float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); }

// Which two rows of the motion picture, packed, and how far between them. No library calls: this runs for everybody.
uint32_t between_rows(const Clip& c, float t, bool round, float& part) {
    const unsigned a = (std::min)(unsigned(t), c.rows - 1), n = a + 1 < c.rows ? a + 1 : round ? 0 : a;
    part = t - float(a);
    return (c.row + a) | (c.row + n) << 16;
}
uint32_t rows(const Clip& c, unsigned look, float walked, double seconds, float since, float leg, float& part) {
    float t;
    if (c.flags & 2) {                                                      // the legs go by the ground
        const float turns = walked / (c.stride * leg * c.cycles);
        t = turns - float(int(turns));
        t = (t < 0 ? t + 1 : t) * float(c.rows);
    } else if (c.flags & 1) {
        const double turns = (seconds + (stir(look * 31u + c.row) & 1023) * .037) * c.fps / c.rows;
        t = float(turns - double(int(turns))) * float(c.rows);
    } else t = (std::min)(since * c.fps, float(c.rows) - 1.001f);
    return between_rows(c, t, (c.flags & 3) != 0, part);
}
constexpr float kFade = .5f;                                // from one piece into the next, people_acts.py
constexpr float kLaid = .6f;                                // how far into ActCover the coat leaves the arm
static_assert(ActHitBack == 99 && ActLieBack == 103 && kMiens == 18 && ActSweep == 145 && ActSnow == 148 && ActJostledLeft == 159
    && ActBusk == 147 && ActBearAft == 132 && ActHoldAft == 134, "city_people_shaders.h");
constexpr int kPlainly = 160;       // who bears a manner less than this does what everybody does, only bearing it
float lasts(const Clip& c) { return float(c.rows - 1) / c.fps; }

struct Played { uint32_t row, next; float part, more, over; bool own; };    // over: how far into the next piece already
// What somebody of that look does in that act and manner, since so long.
Played play(const Brief& b, unsigned look, int act, int manner, int bears, float walked, double seconds, float since) {
    Played p = {};
    if (act >= kActs) {
        const Lent& e = st.lent[act - kActs];
        const bool round = (e.flags & 1) != 0;
        Clip c = {};
        c.row = st.lent_from + e.row; c.rows = e.rows; c.fps = e.fps;
        const float t = round ? fmodf(since * e.fps, float(e.rows)) : (std::min)(since * e.fps, float(e.rows - 1));
        p.row = between_rows(c, t, round, p.part);
        p.own = true;
        return p;
    }
    const Set* s = st.sets + (act * kManners + (bears < kPlainly ? 0 : manner)) * 2 + b.sex;
    p.own = s->own != 0;
    if (!s->how) {
        p.row = rows(st.clips[b.clip[act]], look, walked, seconds, since, b.leg, p.part);
        return p;
    }
    const uint32_t dice = stir(look * 131u + unsigned(act));
    if (s->how == 3) {
        p.row = rows(st.clips[s->clip[dice % s->n]], look, walked, seconds, since, b.leg, p.part);
        return p;
    }
    if (s->how == 2 || s->how == 4) {           // once; and 4 stays as it ended
        const Clip& c = st.clips[s->clip[dice % s->n]];
        const float all = lasts(c), left = all - since;
        if (s->how == 4) {
            p.row = between_rows(c, (std::min)(since, all) * c.fps, false, p.part);
            return p;
        }
        if (left < 0) return play(b, look, s->rest, manner, bears, walked, seconds, since - all);
        p.row = between_rows(c, since * c.fps, false, p.part);
        if (left < kFade) {
            const Played q = play(b, look, s->rest, manner, bears, walked, seconds, 0);
            p.next = q.row; p.more = q.part; p.over = smooth(1 - left / kFade);
        }
        return p;
    }
    // One piece after another, everybody from another place in the row and at another time.
    float all = 0;
    for (int i = 0; i < s->n; ++i) all += lasts(st.clips[s->clip[i]]) - kFade;
    const double turns = seconds / all + (dice >> 8 & 0xFFFF) / 65536.;
    float t = float(turns - double(int(turns))) * all;
    int i = 0;
    float each = lasts(st.clips[s->clip[0]]) - kFade;
    while (t >= each && i + 1 < s->n) { t -= each; each = lasts(st.clips[s->clip[++i]]) - kFade; }
    const Clip& c = st.clips[s->clip[i]];
    p.row = between_rows(c, t * c.fps, false, p.part);
    p.own = p.own || (c.flags & 8);
    if (t < kFade) {                                        // still coming out of the one before
        const Clip& d = st.clips[s->clip[i ? i - 1 : s->n - 1]];
        p.next = between_rows(d, (lasts(d) - kFade + t) * d.fps, false, p.more);
        p.over = 1 - smooth(t / kFade);
    }
    return p;
}
} // namespace

static bool functions(Loader load) {
    bool all = true;
#define X(R, N, A) gl.N = reinterpret_cast<decltype(gl.N)>(load("gl" #N)); all = all && gl.N;
    FOLK_GL(X) FOLK_GL1(X)
#undef X
    return all;
}
int people_ahead(Loader load) {
    if (!st.p_pose) {
        if (!functions(load)) return 0;
        made.later = true;
        programs();
        made.later = false;
    }
    return made.next();
}

bool people_open(const wchar_t* folder, Loader load, std::string& why) {
    people_close();
    if (!functions(load)) { why = "needs OpenGL 4.5"; return false; }
    programs();                                              // the driver works on them while the rest is read
    if (!read_all(std::wstring(folder) + L"\\people.trp")) { why = "no people.trp"; people_close(); return false; }
    size_t nv = 0, ni = 0, nm = 0, nj = 0, nr = 0, nc = 0, nd = 0, nf = 0;
    const auto* v = section<Vertex>("VERT", nv);
    const auto* ix = section<uint16_t>("INDX", ni);
    const auto* m = section<Mesh>("MESH", nm);
    const auto* j = section<float>("BONE", nj);
    struct Row { int16_t q[4]; };
    const auto* r = section<Row>("MOVE", nr);
    st.rows = r ? r->q : nullptr;
    struct Mien { uint32_t d[8]; };
    const auto* mien = section<Mien>("MIEN", nd);
    const auto* info = section<uint32_t>("INFO", nf);
    st.looks = section<Look>("LOOK", st.looks_n);
    st.clips = section<Clip>("CLIP", st.clips_n);
    st.choice = section<Choice>("ACTS", nc);
    size_t ns = 0;
    st.sets = section<Set>("SETS", ns);
    st.kinds = section<Kind>("KIND", st.kinds_n);
    size_t nw = 0;
    st.worn = section<Worn>("WORN", nw);
    // Every number the card will follow without looking is looked at here, once.
    bool ok = v && ix && m && j && r && mien && nd <= nv && info && nf >= 6 && st.looks && st.clips && st.choice
        && st.kinds && st.worn && nw == st.looks_n
        && info[3] == kActs && info[4] == kManners && ns == size_t(kActs) * kManners * 2
        && nc == st.looks_n && st.looks_n && st.looks_n < 65536 && nm < 4096;
    if (ok) {
        st.figures = info[0]; st.solid = info[1]; st.meshes = unsigned(nm);
        ok = nj == size_t(st.figures + 1) * kSlots * 16 && st.solid <= nm && nr % 32 == 0 && nr / 32 <= kRows * kBeside;
        st.miens = unsigned(nd);
        st.bearing = info[2];
        st.bent = info[5];
        ok = ok && st.bearing + size_t(kManners) * 2 <= nr / 32 && st.bent + size_t(kBents) * 2 <= nr / 32;
    }
    for (size_t i = 0; ok && i < nm; ++i)
        for (int k = 0; k < 4 && ok; ++k) {
            ok = m[i].first[k] <= ni && m[i].count[k] <= ni - m[i].first[k] && m[i].base[k] <= nv;
            for (uint32_t e = 0; ok && e < m[i].count[k]; ++e) ok = ix[m[i].first[k] + e] < nv - m[i].base[k];
        }
    for (size_t i = 0; ok && i < nv; ++i) for (uint8_t b : v[i].bone) ok = ok && b < kSlots;
    for (size_t i = 0; ok && i < st.clips_n; ++i) ok = st.clips[i].rows && st.clips[i].row
        + size_t(st.clips[i].rows) <= nr / 32 && st.clips[i].stride > 0 && st.clips[i].cycles > 0;
    for (size_t i = 0; ok && i < st.looks_n; ++i) {
        const Look& l = st.looks[i];
        ok = (l.kind & 255) < st.figures && l.n <= 12;
        for (int k = 0; k < 16 && ok; ++k) ok = l.bit[k].mesh + (k == 13 ? 22 : 0) < nm;
        for (uint8_t a : st.choice[i].clip) ok = ok && a < st.clips_n;
        for (uint16_t a : st.worn[i].look) ok = ok && a < st.looks_n && (st.looks[a].kind & 255) == (l.kind & 255);
    }
    for (size_t i = 0; ok && i < ns; ++i) {
        const Set& e = st.sets[i];
        ok = e.n <= 6 && e.how <= 4 && (e.n != 0) == (e.how != 0) && (e.how || i < size_t(kOwn) * kManners * 2)
            && e.rest < kActs;
        for (int k = 0; k < e.n && ok; ++k) ok = e.clip[k] < st.clips_n
            && (e.how == 3) == ((st.clips[e.clip[k]].flags & 2) != 0)
            && (e.how == 3 || lasts(st.clips[e.clip[k]]) > kFade * 1.1f);
        // what comes after something that happens once is nothing of that kind
        ok = ok && st.sets[(e.rest * kManners) * 2].how < 2;
    }
    for (size_t i = 0; ok && i < st.kinds_n; ++i) ok = st.kinds[i].count && st.kinds[i].first <= st.looks_n
        && st.kinds[i].count <= st.looks_n - st.kinds[i].first;
    if (!ok) { why = "people.trp is damaged"; people_close(); return false; }
    if (!pictures(folder)) { why = "people.tex is damaged"; people_close(); return false; }
    for (size_t i = 0; ok && i < st.looks_n; ++i)
        for (const Bit& e : st.looks[i].bit) {
            const unsigned kind = e.how & 255, layer = e.how >> 8 & 255;
            ok = ok && (kind > 1 && kind != 3 || layer < st.layers[kind ? 3 : 0]);
        }
    if (!ok || st.layers[1] != st.layers[0] || st.layers[2] != st.layers[0] || st.layers[4] != st.layers[3]) {
        why = "people.trp and people.tex do not belong together"; people_close(); return false;
    }
    if (!made.settle({&st.p_pose, &st.p_dress, &st.p_folk, &st.p_hair, &st.p_fringe, &st.p_cast, &st.p_blob,
        &st.p_thin})) {
        why = "shaders"; people_close(); return false;
    }

    st.brief.resize(st.looks_n);
    for (size_t i = 0; i < st.looks_n; ++i) {
        const Look& l = st.looks[i];
        Brief& b = st.brief[i];
        b.leg = l.tall * l.legs * l.shape[2];
        b.laden = 0;
        for (unsigned k = 0; k < l.n; ++k) b.laden |= uint8_t(l.bit[k].more >> 24 & 1);
        b.sex = uint8_t(l.kind & 1);                        // a boy moves as a man does
        memcpy(b.clip, st.choice[i].clip, sizeof b.clip);
        b.child = 0;
    }
    for (size_t i = 0; i < st.kinds_n; ++i) {               // the big ones at school have grown bodies
        const Kind& k = st.kinds[i];
        const auto is = [&](const char* s) { return !strncmp(k.name, s, sizeof k.name); };
        if (is("boy") || is("girl") || is("schoolboy") || is("schoolgirl") || is("teenboy") || is("teengirl"))
            for (unsigned n = k.first; n < k.first + k.count; ++n) st.brief[n].child = 1;
    }
    st.vb = buffer(v, nv * sizeof(Vertex));
    st.ib = buffer(ix, ni * 2);
    st.look = buffer(st.looks, st.looks_n * sizeof(Look));
    st.joint = buffer(j, nj * 4);
    st.mien = buffer(mien, nd * sizeof(Mien));
    {
        const std::vector<uint8_t> none(size_t(kPeople) * kState, uint8_t(0));
        st.gaze = buffer(none.data(), none.size());
    }
    st.people = buffer(nullptr, sizeof st.folk, DYNAMIC);
    st.palette = room(size_t(kPeople) * kSlots * 48);
    st.seen = room(kPeople * 4);
    std::vector<Cmd> c(nm * 12);            // the picture, the shadows, and who makes way: with few places
    for (size_t view = 0; view < 3; ++view)
        for (size_t i = 0; i < nm; ++i)
            for (size_t k = 0; k < 4; ++k) {
                const size_t at = (view * nm + i) * 4 + k;
                c[at] = {m[i].count[k], 0, m[i].first[k], int32_t(m[i].base[k]),
                    uint32_t(view < 2 ? at * kPlaces : nm * 8 * kPlaces + (at - nm * 8) * 8)};
            }
    st.clean = buffer(c.data(), c.size() * sizeof(Cmd));
    st.cmd = buffer(c.data(), c.size() * sizeof(Cmd), DYNAMIC);
    st.visible = room((nm * 8 * kPlaces + nm * 4 * 8) * 4);
    gl.CreateVertexArrays(1, &st.vao);
    gl.CreateVertexArrays(1, &st.empty);
    gl.VertexArrayVertexBuffer(st.vao, 0, st.vb, 0, sizeof(Vertex));
    gl.VertexArrayElementBuffer(st.vao, st.ib);
    gl.VertexArrayAttribIFormat(st.vao, 0, 4, 0x1402, 0);
    gl.VertexArrayAttribIFormat(st.vao, 1, 4, 0x1400, 8);
    gl.VertexArrayAttribFormat(st.vao, 2, 2, 0x1403, 1, 12);
    gl.VertexArrayAttribIFormat(st.vao, 3, 4, 0x1401, 16);
    gl.VertexArrayAttribFormat(st.vao, 4, 4, 0x1401, 1, 20);
    gl.VertexArrayVertexBuffer(st.vao, 1, st.visible, 0, 4);
    gl.VertexArrayBindingDivisor(st.vao, 1, 1);
    gl.VertexArrayAttribIFormat(st.vao, 5, 1, 0x1405, 0);
    for (GLuint a = 0; a < 6; ++a) { gl.EnableVertexArrayAttrib(st.vao, a); gl.VertexArrayAttribBinding(st.vao, a,
        a == 5); }

    gl.CreateTextures(TEX2D, 1, &st.motion);
    gl.TextureStorage2D(st.motion, 1, 0x8F9B, GLsizei(32 * ((nr / 32 + kRows - 1) / kRows)), kRows);
    for (size_t at = 0; at < nr / 32; at += kRows)
        gl.TextureSubImage2D(st.motion, 0, GLint(at / kRows * 32), 0, 32,
            GLsizei((std::min)(size_t(kRows), nr / 32 - at)),
            0x1908, 0x1402, r + at * 32);
    st.lent_from = unsigned(nr / 32);
    st.lent_room = (st.lent_from + kRows - 1) / kRows * kRows - st.lent_from;
    size_t bytes = 0;
    const void* high = city::section("HGHT", bytes);
    const GLsizei side = GLsizei(sqrt(double(bytes / 2)) + .5);
    gl.CreateTextures(TEX2D, 1, &st.ground);
    if (high && side > 1 && size_t(side) * side * 2 == bytes) {
        gl.TextureStorage2D(st.ground, 1, 0x8233, side, side);
        GLint pack = 4;
        gl.GetIntegerv(0x0CF5, &pack);
        // Rows of odd length: two bytes each lie closer than the four the card expects.
        std::vector<int16_t> even(size_t(side + 1) * side);
        for (GLsizei y = 0; y < side; ++y) memcpy(even.data() + size_t(y) * (side + 1),
            static_cast<const int16_t*>(high) + size_t(y) * side, size_t(side) * 2);
        if (pack == 4) gl.TextureSubImage2D(st.ground, 0, 0, 0, side, side, 0x8D94, 0x1402, even.data());
        else log("people: rows are packed by %d", pack);
    } else gl.TextureStorage2D(st.ground, 1, 0x8233, 2, 2);
    for (GLuint t : {st.motion, st.ground}) for (GLenum e : {0x2800u, 0x2801u}) gl.TextureParameteri(t, e, 0x2600);
    gl.GenQueries(24, st.query);
    for (int e = 0; e < 16 && gl.GetError(); ++e) {}
    // The card has the bodies: their file keeps what the processor chooses by.
    shed(st.raw, 16, *reinterpret_cast<const uint32_t*>(st.raw.data() + 8), {"VERT", "INDX", "MIEN"});
    st.rows = section<Row>("MOVE", nr)->q;
    st.looks = section<Look>("LOOK", st.looks_n);
    st.clips = section<Clip>("CLIP", st.clips_n);
    st.choice = section<Choice>("ACTS", nc);
    st.sets = section<Set>("SETS", ns);
    st.kinds = section<Kind>("KIND", st.kinds_n);
    st.worn = section<Worn>("WORN", nw);
    st.ok = true;
    log("people: %zu looks, %zu meshes, %zu corners, %zu clips, %zu rows", st.looks_n, nm, nv, st.clips_n, nr / 32);
    return true;
}

bool people_ready() { return st.ok; }
bool people_there() { return st.ok && st.n; }
Stats people_stats() { return st.stats; }

unsigned people_look(const char* kind, uint32_t seed) {
    if (!st.ok) return 0;
    const Kind* k = st.kinds;
    for (size_t i = 0; i < st.kinds_n; ++i) if (!strncmp(st.kinds[i].name, kind, sizeof k->name)) k = st.kinds + i;
    return k->first + stir(seed) % k->count;
}
uint16_t people_wears(unsigned look, uint32_t seed) {
    if (!st.ok || look >= st.looks_n) return 0;
    const Kind* k = nullptr;
    for (size_t i = 1; i < st.kinds_n && !k; ++i)
        if (look >= st.kinds[i].first && look < st.kinds[i].first + st.kinds[i].count) k = st.kinds + i;
    const auto alone = [](const Look& l) { return (l.bit[0].how >> 21 & 1) != 0; };
    if (!k || alone(st.looks[look])) return 0;
    const uint32_t dice = stir(seed * 2654435761u + 7u);
    for (uint32_t t = 0; t < 12; ++t) {                     // of the same stature, and nothing with a hood
        const unsigned n = k->first + (dice + t * 37u) % k->count;
        if ((st.looks[n].kind & 255) == (st.looks[look].kind & 255) && !alone(st.looks[n])) return uint16_t(n);
    }
    return 0;
}
float people_pace(unsigned look, Act act, Manner manner, uint8_t bears) {
    if (bears && bears < kPlainly) manner = MannerPlain;
    if (!st.ok || look >= st.looks_n || act >= kActs || manner >= kManners) return 0;
    const Brief& b = st.brief[look];
    const Set& e = st.sets[(act * kManners + manner) * 2 + b.sex];
    if (e.how && e.how != 3) return 0;
    const Clip& c = st.clips[e.how ? e.clip[stir(look * 131u + unsigned(act)) % e.n] : b.clip[act]];
    return c.flags & 2 ? c.stride * c.cycles * c.fps / c.rows * b.leg : 0.f;
}
float people_height(unsigned look) { return st.ok && look < st.looks_n ? st.looks[look].shape[1] : 1.7f; }
bool people_lend(const void* data, size_t size) {
    st.lent.clear();
    st.lent_rows.clear();
    if (!data) return true;
    struct Head { char what[4]; uint32_t clips, rows, pad; } h;
    if (!st.ok || size < sizeof h) return false;
    memcpy(&h, data, sizeof h);
    if (memcmp(h.what, "PPL1", 4) || !h.clips || h.clips > 256u - kActs || h.rows > st.lent_room
        || size != sizeof h + h.clips * sizeof(Lent) + size_t(h.rows) * 256) return false;
    std::vector<Lent> lent(h.clips);
    const char* at = static_cast<const char*>(data) + sizeof h;
    memcpy(lent.data(), at, h.clips * sizeof(Lent));
    for (Lent& e : lent) {
        e.name[39] = 0;
        if (e.rows < 2 || e.rows > h.rows || e.row > h.rows - e.rows || !(e.fps > 0) || !(e.fps < 121)
            || !(e.way >= 0) || !(e.way < 1e4f)) return false;
    }
    st.lent_rows.resize(size_t(h.rows) * 128);
    memcpy(st.lent_rows.data(), at + h.clips * sizeof(Lent), size_t(h.rows) * 256);
    for (unsigned r = 0; r < h.rows;) {                     // the picture goes on beside itself every kRows
        const unsigned to = st.lent_from + r, n = (std::min)(h.rows - r, kRows - to % kRows);
        gl.TextureSubImage2D(st.motion, 0, GLint(to / kRows * 32), GLint(to % kRows), 32, GLsizei(n), 0x1908, 0x1402,
            st.lent_rows.data() + size_t(r) * 128);
        r += n;
    }
    st.lent.swap(lent);
    return true;
}
int people_lent(const char* name) {
    for (size_t i = 0; i < st.lent.size(); ++i) if (!strcmp(st.lent[i].name, name)) return int(kActs + i);
    return -1;
}

Went people_went(unsigned look, Act act, float since) {
    Went w = {};
    if (st.ok && look < st.looks_n && act >= kActs && act - kActs < int(st.lent.size()) && since > 0) {
        const Lent& e = st.lent[act - kActs];
        const float all = float(e.rows - 1), t = since * e.fps;
        // What goes round goes on from where the round before ended.
        const float rounds = e.flags & 1 ? floorf(t / e.rows) : 0;
        const float in = e.flags & 1 ? t - rounds * e.rows : (std::min)(t, all);
        const auto at = [&](float x, int k) {
            const unsigned a = (std::min)(unsigned(x), e.rows - 1), b = (std::min)(a + 1, e.rows - 1);
            const int16_t* r = st.lent_rows.data() + size_t(e.row) * 128 + 124 + k;
            return (r[a * 128] + (r[b * 128] - r[a * 128]) * (x - a)) / 32767.f;
        };
        const float tall = st.looks[look].tall * e.way;
        w.ahead = (at(in, 0) + rounds * at(all, 0)) * tall;
        w.right = (at(in, 1) + rounds * at(all, 1)) * tall;
        return w;
    }
    if (!st.ok || look >= st.looks_n || act >= kActs || !(since > 0)) return w;
    const Set& e = st.sets[act * kManners * 2 + st.brief[look].sex];
    if (e.how != 2) return w;
    const Clip& c = st.clips[e.clip[stir(look * 131u + unsigned(act)) % e.n]];
    float part = 0;
    const unsigned r = between_rows(c, since * c.fps, false, part);
    const int16_t *a = st.rows + size_t(r & 0xFFFF) * 128 + 124, *b = st.rows + size_t(r >> 16) * 128 + 124;
    const auto at = [&](int k) { return (float(a[k]) * (1 - part) + float(b[k]) * part) * (4 / 32767.f); };
    const float tall = st.looks[look].tall;
    w.ahead = at(0) * tall; w.right = at(1) * tall; w.turn = at(2);
    return w;
}
float people_lasts(unsigned look, Act act) {
    if (act >= kActs && act - kActs < int(st.lent.size())) {
        const Lent& c = st.lent[act - kActs];
        return c.flags & 1 ? 0.f : (c.rows - 1) / c.fps;
    }
    if (!st.ok || look >= st.looks_n || act >= kActs) return 0;
    const Brief& b = st.brief[look];
    const Set& e = st.sets[act * kManners * 2 + b.sex];
    if (e.how) return e.how == 2 || e.how == 4 ? lasts(st.clips[e.clip[stir(look * 131u + unsigned(act)) % e.n]]) : 0.f;
    const Clip& c = st.clips[b.clip[act]];
    return c.flags & 3 ? 0.f : c.rows / c.fps;
}

// Which row somebody is drawn by: the first warm days bring some out in their shirts, others wait for July.
unsigned dressed(unsigned look, bool indoors) {
    const uint32_t dice = stir(look * 7919u + 97u);
    const Worn& w = st.worn[look];
    if (indoors && dice % 100 < 78) return w.look[3];
    const float late = float(dice >> 8 & 1023) / 1023.f;
    return st.warm > 13.2f + 2.6f * late ? w.look[1] : st.warm < 5.2f + 3.4f * late ? w.look[2] : w.look[0];
}

// What an act has in its hands: 1 receiver, 2 chips, 3 newspaper, 4 cigarette, 5 shovel, 6 pint, 7 papers, 8 camera,
// 9 mug, 10 to 12 a coat over whoever lies on the back, the face or the side, 13 a notebook and a pen, 14 a coat over
// the arm, 15 a stretcher, 16 a notebook being written in, 17 a pen, 18 a purse, 19 a broom, 20 a cloth, 21 a guitar,
// 22 a snow shovel, 23 a tray; and whether they are taken: then nothing is carried and no umbrella is up.
struct Hands { uint8_t thing, busy; uint16_t face = 0; };
constexpr bool hit(int a) { return a >= ActHitBack && a <= ActLieSide; }
constexpr Hands hands(int a) {
    switch (a) {
    case ActEat: return {2, 1, 0};
    case ActPhone: return {1, 1};
    case ActRead: case ActSitRead: return {3, 1};
    case ActSmoke: return {4, 1};
    case ActWork: return {5, 1};
    case ActDrink: case ActGlass: case ActTableDrink: return {6, 1};
    case ActPapers: case ActNote: case ActHandOver: return {7, 1};
    case ActPhoto: return {8, 1};
    case ActAskName: return {13, 1};
    case ActCover: return {14, 1};
    case ActBearAft: case ActHoldAft: return {15, 1};
    case ActWriteDown: return {16, 1};
    case ActSign: return {17, 1};
    case ActPay: return {18, 1};
    case ActSweep: return {19, 1};
    case ActWindows: return {20, 1};
    case ActBusk: return {21, 1};
    case ActSnow: return {22, 1};
    case ActTray: case ActTrayStand: return {23, 1};
    case ActStand: case ActWalk: case ActHurry: case ActRun: case ActTalk: case ActWait: case ActLean: case ActLookUp:
    case ActPoint: case ActListen: case ActLaugh: case ActBrowse: case ActYes: case ActNo: case ActLaughLow:
    case ActPace: case ActLookRound: case ActHearAngry: case ActHearNervous: case ActHearSad: case ActHearExcited:
    case ActHearRelaxed: case ActHearSure: case ActTalkRelaxed: case ActTalkSad: case ActDoubleTake:
    case ActChildAlong: return {0, 0};
    default: return {0, 1};
    }
}
// What the face does with it, as flags for the card: 512 says something, 1024 has no eyes for others, 2048 laughs, 4096
// is with somebody.
constexpr uint16_t faces(int a) {
    if (hit(a) || a >= ActKneelDown && a <= ActNudge || a == ActShyWave || a == ActPretend) return 1024;
    if (a == ActAskName || a == ActShakeHands || a == ActHug || a == ActTipCap || a == ActPay) return 4096;
    if (a >= ActTend && a <= ActHoldAft || a == ActWriteDown || a == ActSign || a >= ActBrolly && a <= ActBonnet
        || a == ActCoin || a == ActWinded || a == ActInCustody || a == ActByTheArm) return 1024;
    if (a == ActMoveOn || a == ActHalt) return 512 | 4096;
    if (a == ActTalk || a >= ActTalkAngry && a <= ActTalkSure || a == ActCalm || a == ActTableTalk || a == ActChairTalk
        || a == ActSitTalk) return 512 | 4096;
    if (a == ActPhone) return 512 | 1024;
    if (a == ActLaugh || a == ActLaughLow || a == ActLaughLoud || a == ActChairLaugh) return 2048 | 4096;
    if (a == ActListen || a >= ActHearAngry && a <= ActNo || a == ActTableHear || a == ActChairHear || a == ActInvite
        || a == ActHandOver || a == ActServe) return 4096;
    switch (a) {
    case ActLookUp: case ActPoint: case ActCower: case ActFall: case ActGetUp: case ActRead: case ActSitRead:
    case ActWork: case ActCough: case ActYawn: case ActStretch: case ActDustOff: case ActLookRound: case ActPapers:
    case ActNote: case ActPhoto: case ActKnock: case ActListenDoor: case ActTryDoor: case ActCounter: case ActReach:
    case ActTableYawn: case ActChairYawn: case ActPull: case ActWipe: case ActHigh: case ActStoop: case ActKeys:
    case ActGrief: case ActPace: case ActTableThink: case ActChairThink: case ActThink: return 1024;
    default: return 0;
    }
}
constexpr struct AllHands {
    Hands h[kActs] = {};
    constexpr AllHands() { for (int a = 0; a < kActs; ++a) { h[a] = hands(a); h[a].face = faces(a); } }
} kHands;

// The place of somebody of that look at (x, z): the one he had. at: where he is in the list, about.
unsigned place_of(unsigned look, const float* p, unsigned at, int& moved) {
    const auto his = [&](long long k) {
        if (k < 0 || k >= (long long)(st.whose_n)) return false;
        const Place& q = st.place[st.whose[k]];
        const float dx = q.p[0] - p[0], dz = q.p[2] - p[2];
        return q.look == look && q.seen != st.lists && dx * dx + dz * dz < 1700.f * 1700.f;
    };
    for (int d : {0, -1, 1, -2, 2, -3, 3})
        if (his((long long)at + moved + d)) { moved += d; return st.whose[(long long)at + moved]; }
    for (unsigned k = 0; k < st.whose_n; ++k) if (his(k)) { moved = int(k) - int(at); return st.whose[k]; }
    return kPeople;
}
// How the ground falls under somebody, from how he rises and sinks as he goes; where he stands, from the ground.
void ground_of(Place& q, const PersonState& a, const PersonState& b, bool known) {
    const float dx = b.p[0] - a.p[0], dz = b.p[2] - a.p[2], way = sqrtf(dx * dx + dz * dz);
    if (!known) {
        q.fall[0] = q.fall[1] = 0;
        const float h = b.flags & PersonCovered ? 0.f : height(b.p[0], b.p[2]);      // a floor in a house is level
        if (h != 0 && fabsf(h - b.p[1]) < 200) {
            q.fall[0] = (height(b.p[0] + 200, b.p[2]) - height(b.p[0] - 200, b.p[2])) / 400;
            q.fall[1] = (height(b.p[0], b.p[2] + 200) - height(b.p[0], b.p[2] - 200)) / 400;
            for (float& f : q.fall) f = (std::max)(-.35f, (std::min)(.35f, f));
        }
        return;
    }
    if (way < 4 || way > 200) return;
    const float ux = dx / way, uz = dz / way, is = (std::max)(-.6f, (std::min)(.6f, (b.p[1] - a.p[1]) / way));
    const float more = (is - q.fall[0] * ux - q.fall[1] * uz) * (std::min)(.25f, way / 434.f * 2.5f);
    q.fall[0] += ux * more; q.fall[1] += uz * more;
    // what lies across the way is forgotten
    const float side = (q.fall[0] * uz - q.fall[1] * ux) * (std::min)(.1f, way / 434.f);
    q.fall[0] -= uz * side; q.fall[1] += ux * side;
}

void people(const Person* list, unsigned n, float between) {
    if (!st.ok) return;
    st.part[3] = st.cpu;
    st.cpu = 0;
    Watch watch;
    st.n = 0;
    ++st.lists;
    int moved = 0;
    n = (std::min)(n, kPeople);
    static uint16_t now[kPeople];
    unsigned strangers = 0;
    for (unsigned i = 0; i < n; ++i) {
        now[i] = uint16_t(place_of(list[i].look, list[i].now.p, i, moved));
        if (now[i] < kPeople) st.place[now[i]].seen = st.lists; else ++strangers;
    }
    for (unsigned i = 0, free = 0; strangers && i < n; ++i) {
        if (now[i] < kPeople) continue;
        while (st.place[free].seen == st.lists) ++free;
        Place& q = st.place[free];
        q.seen = st.lists; q.look = list[i].look; ++q.whose; ++q.beat; q.since = -1;
        ground_of(q, list[i].was, list[i].now, false);
        now[i] = uint16_t(free);
        st.high = (std::max)(st.high, free + 1);
        --strangers;
    }
    memcpy(st.whose, now, n * sizeof *now);
    st.whose_n = n;
    for (unsigned i = 0; i < (std::max)(n, st.high); ++i) st.folk[i].own[0] = 0xFFFFu << 16;
    for (unsigned i = 0; i < n; ++i) {
        const Person& e = list[i];
        if (e.look >= st.looks_n) continue;
        // Whose film is over stands.
        const auto known = [](uint8_t a) { return a < kActs + st.lent.size() ? a : uint8_t(ActStand); };
        const uint8_t doing = known(e.now.act);
        const int manner = e.now.manner < kManners ? e.now.manner : 0;
        const Brief& c = st.brief[e.look];
        const float f = (std::min)(1.f, (std::max)(0.f, between)), g = 1 - f;
        Folk& o = st.folk[st.n++];
        for (int k = 0; k < 3; ++k) o.p[k] = e.was.p[k] * g + e.now.p[k] * f;
        float way = e.now.yaw - e.was.yaw;
        if (way > 3.1415927f || way < -3.1415927f) way = remainderf(way, 6.2831853f);
        o.p[3] = e.was.yaw + f * way;
        const float walked = e.was.walked * g + e.now.walked * f, leg = c.leg;
        const bool same = known(e.was.act) == doing && e.was.manner == e.now.manner && e.now.since >= e.was.since;
        const float since = (std::max)(0.f, same ? e.was.since * g + e.now.since * f : e.now.since - g / 30.f);
        uint8_t act = doing;
        if (c.child && hit(act)) act = ActCower;            // no child is ever hit: it ducks
        const int bears = e.now.bears ? e.now.bears : 255;
        const Played a = play(c, e.look, act, manner, bears, walked, st.clock, since);
        o.row[0] = a.row; o.mix[0] = a.part;
        // Out of the piece before; out of what they did before the card brings them by itself.
        o.row[1] = a.next; o.mix[1] = a.more; o.mix[2] = a.over;
        o.row[2] = 0;
        unsigned flags = 0, arms = 0;
        const bool lent = act >= kActs;
        Hands hold = lent ? Hands{0, 1} : kHands.h[act];
        const bool up = act == ActBrolly && since > .45f * people_lasts(e.look, ActBrolly);        // now it is open
        if (act == ActCover && since > kLaid * people_lasts(e.look, ActCover)) hold.thing = 0;
        if (hold.thing == 6 && (e.now.flags & PersonMug)) hold.thing = 9;
        if ((e.now.flags & PersonCovered) && act != ActHitWall && act != ActLieWall && hit(act))
            hold.thing = uint8_t(act == ActHitBack || act == ActLieBack ? 10 : act == ActHitFront || act == ActLieFront
                ? 11 : 12);
        const bool busy = hold.busy != 0;
        flags |= hold.face;
        if (manner == MannerNervous || e.now.mien == MienFear || act == ActTalkNervous || act == ActHearNervous
            || act == ActTableNervous || act == ActChairNervous) flags |= 8192;
        const unsigned thing = hold.thing ? hold.thing - 1u : 0u;       // three bits here and one below
        if (hold.thing) flags |= 8u | (thing & 7u) << 4;
        const bool idle = !busy || act == ActShop || act == ActPram || act == ActDog;
        const bool bags = act == ActShop || ((e.now.flags & PersonBags) && idle);
        const bool pram = act == ActPram || ((e.now.flags & PersonPram) && idle);
        const bool dog = act == ActDog || ((e.now.flags & PersonDog) && idle);
        if (pram) flags |= 4;
        if (dog) flags |= 128;
        if (bags) flags |= 2;
        else if (!busy && !pram && !dog) flags |= 256;
        if (((e.now.flags & PersonUmbrella) && !busy && !pram && !dog) || up) { flags = (flags | 1) & ~256u; arms = 1; }
        // on who does not lie the flag of the coat says that he is in a room: kIndoors
        const bool indoors = (e.now.flags & PersonCovered) && !hit(act);
        const unsigned drawn = dressed(e.look, indoors);
        const unsigned worn = e.wears && e.wears < st.looks_n ? dressed(e.wears, indoors) : drawn;
        const bool laden = (flags & 256) && st.brief[worn].laden;
        if (arms || laden || bags || dog || pram) {
            // clips that lend an arm: umbrella, bags, lead, pram
            const int k = arms ? 28 : bags || laden ? 29 : dog ? 30 : 31;
            if (!arms) arms = bags || (pram && !laden && !dog) ? 3 : 1;
            const Clip& t = st.clips[c.clip[k]];
            float part = 0;
            o.row[2] = rows(t, e.look, walked, st.clock, 0, leg, part);
            o.mix[3] = (std::min)(part, .998f);
        } else { o.row[2] = 0; o.mix[3] = 0; }
        // act (who has fallen lies, from then on), looks away, 4 bits of the manner where the clip does not show it,
        // speaks, looks, the thing's last bit; how much of the face, how loud. Which face, and how much of the manner,
        // is the whole part of how far the lent arms are between their rows.
        const bool down = act >= ActHitBack && act <= ActHitSide && since > people_lasts(e.look, Act(act)) - .4f;
        o.more[0] = unsigned(down ? act + (ActLieBack - ActHitBack) : act)
            | (e.now.signs & SignAway ? 1u << 8 : 0) | unsigned(a.own ? 0 : manner) << 12
            | (e.now.flags & PersonSpeaks ? 1u << 16 : 0) | (e.now.flags & PersonLooks ? 1u << 17 : 0)
            | (lent && (st.lent[act - kActs].flags & 2) ? 1u << 11 : 0)
            | (thing >> 3 & 1) << 18 | (thing >> 4) << 9 | unsigned(e.now.felt >> 1) << 19
            | unsigned(e.now.loud >> 2) << 26;
        o.mix[3] += float(unsigned(e.now.mien < kMiens ? e.now.mien : 0) | unsigned(bears >> 1) << 5);
        memcpy(o.more + 1, e.now.look, 12);
        o.row[3] = drawn | flags << 16 | arms << 30;
        Place& q = st.place[now[i]];
        if (q.act != act || q.manner != manner || q.arms != arms || e.now.since < q.since - .05f) ++q.beat;
        q.act = act; q.manner = uint8_t(manner); q.arms = uint8_t(arms); q.since = e.now.since;
        if (memcmp(q.p, e.now.p, sizeof q.p)) { ground_of(q, e.was, e.now, true); memcpy(q.p, e.now.p, sizeof q.p); }
        o.own[0] = (o.own[0] & 0xFFFF0000u) | now[i] | (q.whose & 31) << 11;
        o.own[1] = (q.beat & 0xFFFF) | worn << 16;
        o.fall[0] = q.fall[0]; o.fall[1] = q.fall[1];
        const auto part = [&](int8_t a, int8_t b) { return (a * g + b * f) / 127.f; };
        o.bent[0] = part(e.was.turned, e.now.turned);
        for (int k=0;k<4;++k) {
            o.motion[k] = e.was.motion[k]*g + e.now.motion[k]*f;
            o.injury[k] = e.was.injury[k]*g + e.now.injury[k]*f;
        }
        for (int k = 0; k < 2; ++k) o.bent[1 + k] = part(e.was.sway[k], e.now.sway[k]);
        st.folk[now[i]].own[0] = (st.folk[now[i]].own[0] & 0xFFFFu) | (st.n - 1) << 16;
    }
}

namespace {
// Whoever comes so near the lens that he hides her, while it follows her, makes way: from 1.1 m on, and at .6 he is
// gone. Not whom she has her hands on: who is nearer to her than .7 m stays.
void make_way(const PeopleView& v, float dt) {
    const bool on = v.lens && v.her;
    if (on) memcpy(st.her, v.her, sizeof st.her);
    st.way = (std::min)(1.f, (std::max)(0.f, st.way + (on ? dt : -dt) * 4));
    st.thin = 0;
    const auto ease = [](float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); };
    for (unsigned i = 0; i < st.n; ++i) {
        Folk& o = st.folk[i];
        o.bent[3] = 0;
        if (!v.lens || st.way <= 0) continue;
        const float x = o.p[0] - v.lens[0], z = o.p[2] - v.lens[2], reach = 1.1f * 434;
        if (x * x + z * z > reach * reach) continue;
        const float tall = hit(int(o.more[0] & 255)) ? .3f : people_height(o.row[3] & 0xFFFF);
        const float up = v.lens[1] - o.p[1], y = up - (std::min)(tall * .92f * 434, (std::max)(tall * .1f * 434, up));
        const float off = sqrtf(x * x + y * y + z * z) / 434;
        const float apart = hypotf(o.p[0] - st.her[0], o.p[2] - st.her[2]) / 434;
        o.bent[3] = ease((1.1f - off) / .5f) * ease((apart - .7f) / .25f) * st.way;
        if (o.bent[3] < .02f) o.bent[3] = 0; else ++st.thin;
    }
}
}

namespace {
// What they wear and how they move, 57 to 63.
void pictures() {
    const GLuint t[] = {st.motion, st.picture[0], st.picture[1], st.picture[2], st.picture[3], st.ground,
        st.picture[4]};
    for (GLuint i = 0; i < 7; ++i) { gl.BindTextureUnit(57 + i, t[i]); gl.BindSampler(57 + i, 0); }
}
}
void people_frame(const PeopleView& v) {
    st.clock = v.seconds;
    st.warm = 10.6f - 6.6f * cosf(float(v.day - 24) * 6.2831853f / 365.f);
    st.part[4] = st.cpu;        // so far: choosing the rows
    if (!people_there()) return;
    Watch watch;
    const int slot = int(st.frames % 4) * 6;
    if (st.frames >= 4 && st.frames % 8 == 0) {              // asking stops the driver for a moment
        GLint there = 0;
        gl.GetQueryObjectiv(st.query[slot + 5], 0x8867, &there);
        if (there) {
            double ms = 0;
            for (int i = 0; i < 6; i += 2) {
                GLuint64 a = 0, b = 0;
                gl.GetQueryObjectui64v(st.query[slot + i], 0x8866, &a);
                gl.GetQueryObjectui64v(st.query[slot + i + 1], 0x8866, &b);
                st.part[i / 2] = b > a ? double(b - a) * 1e-6 : 0;
                ms += st.part[i / 2];
            }
            st.stats.gpu_ms = ms;
        }
    }
    gl.QueryCounter(st.query[slot], 0x8E28);
    make_way(v, float((std::max)(0., (std::min)(st.clock - st.then, .25))));
    gl.NamedBufferSubData(st.people, 0, GLintptr((std::max)(st.n, st.high) * sizeof(Folk)), st.folk);
    gl.CopyNamedBufferSubData(st.clean, st.cmd, 0, 0, GLintptr(st.meshes * 12 * sizeof(Cmd)));
    // 22 to 28 are nobody else's: the city binds its own up to 21 between here and people_draw().
    const GLuint b[] = {st.palette, st.look, st.joint, st.seen, st.mien, st.gaze, st.people};
    for (GLuint i = 0; i < 7; ++i) gl.BindBufferBase(SSBO, 22 + i, b[i]);
    gl.BindBufferBase(SSBO, 14, st.cmd);
    gl.BindBufferBase(SSBO, 15, st.visible);
    pictures();
    const float fine = (v.quality >= 3 ? 1.f : v.quality == 2 ? .8f : v.quality == 1 ? .6f : .45f) * v.nearer;
    const float size[4] = {84.f / fine, 27.f / fine, 10.f / fine, 2.2f};       // at 720 lines: 12 m, 39 m, 105 m
    const float cast[4] = {v.casc[0], v.casc[1], v.casc[2], v.casc[3]};
    const GLint count[4] = {GLint(st.n), GLint(st.figures), GLint(st.meshes), GLint(kPlaces)};
    const GLint bearing[4] = {GLint(st.bearing), GLint(st.bent)};
    gl.ProgramUniform4iv(st.p_pose, 10, 1, bearing);
    gl.ProgramUniform4fv(st.p_pose, 0, 6, v.plane);
    gl.ProgramUniform4fv(st.p_pose, 6, 1, cast);
    gl.ProgramUniform4fv(st.p_pose, 7, 1, size);
    gl.ProgramUniform4iv(st.p_pose, 8, 1, count);
    const GLint dress[4] = {count[0], GLint(st.solid), count[2], count[3]};
    gl.ProgramUniform4iv(st.p_dress, 8, 1, dress);
    const float step[4] = {float((std::max)(0., (std::min)(st.clock - st.then, 1e3)))};
    const GLint miens[4] = {GLint(st.miens)};
    st.then = st.clock;
    gl.ProgramUniform4fv(st.p_pose, 9, 1, step);
    for (GLuint p : {st.p_folk, st.p_hair, st.p_fringe, st.p_thin}) gl.ProgramUniform4iv(p, 20, 1, miens);
    gl.UseProgram(st.p_pose);
    gl.DispatchCompute((st.n + 15) / 16, 1, 1);
    gl.MemoryBarrier(0x2000);
    gl.UseProgram(st.p_dress);
    gl.DispatchCompute((st.n + 63) / 64, 1, 1);
    gl.MemoryBarrier(0x2000 | 0x40 | 0x1);
    gl.QueryCounter(st.query[slot + 1], 0x8E28);
    // Until cast and draw have run these say nothing.
    for (int i = 2; i < 4; ++i) gl.QueryCounter(st.query[slot + i], 0x8E28);
}

namespace {
void draw(unsigned view, unsigned first, unsigned n) {
    gl.MultiDrawElementsIndirect(TRIS, 0x1403,
        reinterpret_cast<const void*>(size_t(view * st.meshes + first) * 4 * sizeof(Cmd)), GLsizei(n * 4), sizeof(Cmd));
}
}

void people_cast(const float* cast) {
    if (!people_there()) return;
    Watch watch;
    const int slot = int(st.frames % 4) * 6;
    gl.QueryCounter(st.query[slot + 2], 0x8E28);
    gl.ProgramUniform4fv(st.p_cast, 21, 1, cast);
    gl.UseProgram(st.p_cast);
    gl.BindVertexArray(st.vao);
    gl.BindBuffer(INDIRECT, st.cmd);
    draw(1, 0, st.meshes);
    gl.QueryCounter(st.query[slot + 3], 0x8E28);
}

void people_draw() {
    if (!people_there()) return;
    Watch watch;
    pictures();                                              // again: a film's models cast their shadows in between, with their own in 58 and 59
    const int slot = int(st.frames % 4) * 6;
    gl.QueryCounter(st.query[slot + 4], 0x8E28);
    gl.Disable(CULL);
    GLint how[4];
    const GLenum ask[] = {0x80C9, 0x80C8, 0x80CB, 0x80CA};
    for (int i = 0; i < 4; ++i) gl.GetIntegerv(ask[i], how + i);
    gl.Enable(BLEND);
    gl.BlendFuncSeparate(0, 0x0300, 0, 1);
    gl.DepthMask(0);
    gl.UseProgram(st.p_blob);
    gl.BindVertexArray(st.empty);
    gl.DrawArraysInstanced(TRIS, 0, 6, GLsizei(st.n * 2));
    gl.DepthMask(1);
    gl.Disable(BLEND);
    gl.BlendFuncSeparate(GLenum(how[0]), GLenum(how[1]), GLenum(how[2]), GLenum(how[3]));
    gl.BindVertexArray(st.vao);
    gl.BindBuffer(INDIRECT, st.cmd);
    gl.UseProgram(st.p_folk);
    draw(0, 0, st.solid);
    if (st.thin) {              // first where the grains are that stay, then those
        GLint depth = 0x0203, mask[4] = {1, 1, 1, 1};
        gl.GetIntegerv(0x0B74, &depth);
        gl.GetIntegerv(0x0C23, mask);
        gl.ColorMask(0, 0, 0, 0);
        gl.UseProgram(st.p_thin);
        draw(2, 0, st.solid);
        gl.ColorMask(mask[0] != 0, mask[1] != 0, mask[2] != 0, mask[3] != 0);
        gl.DepthFunc(0x0202);
        gl.UseProgram(st.p_folk);
        draw(2, 0, st.solid);
        gl.DepthFunc(GLenum(depth));
    }
    card::part(card::Hair);
    gl.UseProgram(st.p_hair);
    draw(0, st.solid, st.meshes - st.solid);
    // The finest tips, over what is behind them; far off nobody misses them.
    gl.Enable(BLEND);
    gl.BlendFuncSeparate(0x0302, 0x0303, 0, 1);
    gl.DepthMask(0);
    gl.UseProgram(st.p_fringe);
    gl.MultiDrawElementsIndirect(TRIS, 0x1403, reinterpret_cast<const void*>(size_t(st.solid) * 4 * sizeof(Cmd)),
        GLsizei(st.meshes - st.solid), 4 * sizeof(Cmd));
    gl.DepthMask(1);
    gl.Disable(BLEND);
    gl.BlendFuncSeparate(GLenum(how[0]), GLenum(how[1]), GLenum(how[2]), GLenum(how[3]));
    gl.QueryCounter(st.query[slot + 5], 0x8E28);
    ++st.frames;
}

void people_parts(double* ms) { for (int i = 0; i < 5; ++i) ms[i] = st.part[i]; }
// Where the ball of a foot of somebody drawn is, or a joint beyond 1, round the camera, in city units. Waits for the
// card: for tests only.
bool people_foot(unsigned who, int side, float* out) {
    size_t n = 0;
    const auto* all = section<float>("BONE", n);
    if (!st.ok || who >= st.n || !all) return false;
    const int bone = side > 1 ? side : side ? 29 : 25;
    const float* j = all + (size_t(st.looks[st.folk[who].row[3] & 0xFFFF].kind & 255) * kSlots + bone) * 16;
    float p[4] = {0, 0, 0, 1}, m[12];
    // the joint on the dummy
    for (int k = 0; k < 3; ++k) for (int r = 0; r < 3; ++r) p[k] -= j[4 + 4 * r + k] * j[7 + 4 * r];
    gl.GetNamedBufferSubData(st.palette, GLintptr((size_t(who) * kSlots + bone) * 48), 48, m);
    for (int r = 0; r < 3; ++r) out[r] = m[4 * r] * p[0] + m[4 * r + 1] * p[1] + m[4 * r + 2] * p[2] + m[4 * r + 3];
    return true;
}

// What the last frame drew: seen in the picture, their triangles, triangles of the shadows. Waits for the card: for
// tests only.
Stats people_count() {
    if (!st.ok) return {};
    std::vector<Cmd> c(size_t(st.meshes) * 8);
    gl.GetNamedBufferSubData(st.cmd, 0, GLintptr(c.size() * sizeof(Cmd)), c.data());
    st.stats.instances = st.stats.triangles = st.stats.chunks = 0;
    for (size_t i = 0; i < c.size(); ++i) {
        if (i < c.size() / 2) { st.stats.instances += c[i].instances; st.stats.triangles += c[i].instances
            * (c[i].count / 3); }
        else st.stats.chunks += c[i].instances * (c[i].count / 3);
    }
    return st.stats;
}

void people_close() {
    if (gl.DeleteBuffers) {
        const GLuint b[] = {st.vb, st.ib, st.people, st.palette, st.look, st.joint, st.seen, st.mien, st.gaze, st.clean,
            st.cmd, st.visible};
        gl.DeleteBuffers(GLsizei(sizeof b / sizeof *b), b);
        const GLuint a[] = {st.vao, st.empty}, t[] = {st.motion, st.ground, st.picture[0], st.picture[1],
            st.picture[2], st.picture[3], st.picture[4]};
        gl.DeleteVertexArrays(2, a);
        gl.DeleteTextures(7, t);
        gl.DeleteQueries(24, st.query);
    }
    made.handed();
    st = State();
}
} }
