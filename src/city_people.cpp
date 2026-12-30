// The crowd. The processor picks for everybody which rows of the motion picture they stand in and between; the card
// finds
// out who is seen and how finely, turns their joints, and sends each garment to the draw of its mesh.
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "city_people.h"
#include "hill.h" // JOY grid
#include "city_people_pose.h"
#include "city_brawl_fit.h" // BRAWL
#include "city_pier.h"
#include "made.h"
#include "card_clock.h"
#include "shed.h"
#include "weather.h"
#include "year.h"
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
    X(void, BindImageTexture, (GLuint, GLuint, GLint, GLboolean, GLint, GLenum, GLenum)) \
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
constexpr unsigned kRows = 4096, kBeside = 32, kFilmRows = 2091;     // people_film.py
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
struct Folk { float p[4]; uint32_t row[4]; float mix[4]; uint32_t more[4]; uint32_t own[2]; float fall[2], bent[4], motion[4], injury[4], ride[4]; };
constexpr unsigned kBents = 6;              // people_acts.py, bents(): each for a man and a woman
constexpr size_t kState = 72 * 16;                                           // STATE of city_people_shaders.h
static_assert(kPeople <= 2048, "eleven bits for a place");
static_assert(sizeof(Vertex) == 24 && sizeof(Mesh) == 64 && sizeof(Bit) == 32 && sizeof(Look) == 592
    && sizeof(Clip) == 32 && sizeof(Kind) == 24 && sizeof(Folk) == 144 && sizeof(Set) == 16,
              "people97.py");

// all of a look that is asked for every frame, on one line of the cache
struct Brief { float leg; uint8_t laden, sex, child; uint8_t clip[32]; };

// What is remembered of somebody from one picture to the next. The list may bring them in another order.
struct Place {
    uint64_t owner = 0; // JOY folk
    float p[3] = {}, since = 0, fall[2] = {};
    uint16_t look = 0, shade = 0;
    uint8_t act = 0, manner = 0, arms = 0, extra_bag = 0, sea = 0;
    bool shops = false;
    uint32_t var = 0;           // packed 21-bit dedup variation: coat[0..3], hair[4..7], tall[8..11], hat[12], glass[13..14], seed[15..20]
    uint32_t beat = 0;          // changes whenever they begin something
    uint32_t whose = 0;         // and this one when somebody else has the place
    unsigned long long seen = 0;
};

struct State {
    GLuint individual = 0, spots = 0, p_spot = 0, blood = 0;
    unsigned flies = 0;
    const float* joints = nullptr;
    struct Name { char s[32]; };
    const Name* names = nullptr;
    const Set* fight = nullptr;
    size_t names_n = 0;
    std::vector<uint8_t> raw;
    std::vector<Brief> brief;   // laden: whose right hand has something in it when it is free
    const Look* looks = nullptr;
    const Clip* clips = nullptr;
    const int16_t* rows = nullptr;      // of the motion picture, for people_went()
    const Choice* choice = nullptr;
    const Set *sets = nullptr, *sea = nullptr;     // sea: what they do there, Beach - 1, two sexes each
    unsigned sea_n = 0;
    std::vector<Lent> lent;
    std::vector<int16_t> lent_rows;
    unsigned lent_from = 0, lent_room = 0;      // the first row of the picture that is nobody's, and how many there are
    unsigned bearing = 0;       // the row of the first manner's
    unsigned bent = 0;          // of the first way the upper body is turned or knocked
    const Kind* kinds = nullptr;
    const Worn* worn = nullptr;
    uint16_t covered[4][24] = {};
    unsigned coveredCount[4] = {};
    std::vector<uint8_t> single;        // of a mesh: a body that is seen under one head only. A scarf hides that it has no neck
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
    uint8_t fade[kPeople] = {};
    unsigned n = 0;
    Place place[kPeople];
    uint16_t whose[kPeople] = {};       // the place of the i-th of the last list
    float her[3] = {}, way = 0;         // how far whoever is near the lens makes way at all, 0 to 1
    unsigned beachgoers = 0;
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
    constexpr long long limit = 1ll << 28; // JOY net
    const bool sized = n > 64 && n < limit;
    if (!sized) log("people: %ls refused (%lld bytes, limit %lld bytes)", path.c_str(), n, limit);
    if (sized) st.raw.resize(size_t(n));
    const bool ok = sized && fread(st.raw.data(), 1, st.raw.size(), f) == st.raw.size();
    fclose(f);
    uint32_t count = 0;
    if (ok) memcpy(&count, st.raw.data() + 8, 4);
    return ok && !memcmp(st.raw.data(), "TRPEOP01", 8) && count <= 64 && 16 + 24ull * count <= st.raw.size();
}

// marks.py writes one DX10 R8G8 sheet. A single empty texel selects the old shader path.
void marks_open(const wchar_t* folder) {
    FILE* f=nullptr;
    uint32_t h[37]={};
    std::vector<uint8_t> bytes;
    if (!_wfopen_s(&f,(std::wstring(folder)+L"\\blood.dds").c_str(),L"rb") && f) {
        if (fread(h,1,sizeof h,f)==sizeof h && h[0]==0x20534444 && h[1]==124 && h[3]==960 && h[4]==1152
            && h[7]==4 && h[21]==0x30315844 && h[32]==49 && h[33]==3 && h[35]==1) {
            bytes.resize(1152*960*2*85/64);
            if (fread(bytes.data(),1,bytes.size(),f)!=bytes.size()) bytes.clear();
        }
        fclose(f);
    }
    const bool ok=!bytes.empty();
    gl.CreateTextures(TEX2D,1,&st.blood);
    gl.TextureStorage2D(st.blood,ok?4:1,0x822B,ok?1152:1,ok?960:1);
    size_t at=0;
    for (int m=0;ok && m<4;++m) {
        int w=1152>>m, y=960>>m;
        gl.TextureSubImage2D(st.blood,m,0,0,w,y,0x8227,0x1401,bytes.data()+at);
        at+=size_t(w*y*2);
    }
    gl.TextureParameteri(st.blood,0x2801,0x2703);
    gl.TextureParameteri(st.blood,0x2800,0x2601);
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
        constexpr unsigned layers = 256; // JOY net
        ok = a[i].press < 3 && side(a[i].w) && side(a[i].h) && a[i].layers && a[i].layers <= layers
            && a[i].mips && a[i].mips <= 10 && (a[i].w >> (a[i].mips - 1)) >= 4 && (a[i].h >> (a[i].mips - 1)) >= 4;
        if (!ok) log("people: people.tex array %d refused (%u layers, limit %u)", i, a[i].layers, layers);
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
    const auto fs = [&](const char* how) { return shader(0x8B30, {head, folk, "#define FOLK_LIGHT\n", how, in.c_str(), surface,
        grain, blood_fs, folk_fs}, "surfaces"); };
    st.p_pose = program({shader(0x91B9, {head, folk, pose_cs}, "joints")}, "joints");
    st.p_spot = program({shader(0x8B31,{head,out.c_str(),spot_vs},"marks"),
        shader(0x8B30,{head,in.c_str(),surface,blood_fs,spot_fs},"marks")},"marks");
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
    // 17 bits for the row, 15 for how far back from its successor (0 normally, 1 stopped, rows on wrapping).
    return (c.row + a) | (a + 1 - n) << 17;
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
constexpr bool off_the_ground(int b) {                      // kneels, sits, lies, swims: the ground says nothing to the feet
    return b == BeachDig || b == BeachPat || b == BeachScoop || (b >= BeachBreast && b <= BeachCrab) || b == BeachRow || b == BeachStrum || b == BeachAstride;
}
constexpr float kFade = .5f;                                // from one piece into the next, people_acts.py
constexpr float kLaid = .6f;                                // how far into ActCover the coat leaves the arm
static_assert(ActHitBack == 99 && ActLieBack == 103 && kMiens == 18 && ActSweep == 145 && ActSnow == 148 && ActJostledLeft == 159
    && ActBusk == 147 && ActBearAft == 132 && ActHoldAft == 134 && ActGuitar == 219, "city_people_shaders.h");
constexpr int kPlainly = 160;       // who bears a manner less than this does what everybody does, only bearing it
float lasts(const Clip& c) { return float(c.rows - 1) / c.fps; }

struct Played { uint32_t row, next; float part, more, over; bool own; };    // over: how far into the next piece already
constexpr int kSea = 1024;          // from here on: Beach - 1
// What somebody of that look does in that act and manner, since so long.
Played play(const Brief& b, unsigned look, int act, int manner, int bears, float walked, double seconds, float since) {
    Played p = {};
    if (act >= kActs && act < kSea) {
        const Lent& e = st.lent[act - kActs];
        const bool round = (e.flags & 1) != 0;
        Clip c = {};
        c.row = st.lent_from + e.row; c.rows = e.rows; c.fps = e.fps;
        const float t = round ? fmodf(since * e.fps, float(e.rows)) : (std::min)(since * e.fps, float(e.rows - 1));
        p.row = between_rows(c, t, round, p.part);
        p.own = true;
        return p;
    }
    const Set* s = act >= kSea ? st.sea + (act - kSea) * 2 + b.sex : st.sets + (act * kManners + (bears < kPlainly ? 0 : manner)) * 2 + b.sex;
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
#include "city_mobile.inl"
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
    size_t nb = 0;
    st.sea = section<Set>("BSET", nb);
    st.kinds = section<Kind>("KIND", st.kinds_n);
    size_t nw = 0;
    st.worn = section<Worn>("WORN", nw);
    // Every number the card will follow without looking is looked at here, once.
    bool ok = v && ix && m && j && r && mien && nd <= nv && info && nf >= 6 && st.looks && st.clips && st.choice
        && st.kinds && st.worn && nw == st.looks_n
        && (info[3] == kActs || info[3] == ActFrontChips) && info[4] == kManners && ns == size_t(info[3]) * kManners * 2
        && nc == st.looks_n && st.looks_n && st.looks_n < 65536 && nm < 4096;
    if (ok) {
        st.figures = info[0]; st.solid = info[1]; st.meshes = unsigned(nm);
        ok = nj == size_t(st.figures + 1) * kSlots * 16 && st.solid <= nm && nr % 32 == 0 && nr / 32 <= kRows * kBeside - kFilmRows;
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
    for (size_t i = 0; ok && i < st.clips_n; ++i) ok = st.clips[i].rows && st.clips[i].rows < 32768 && st.clips[i].row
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
            && e.rest < info[3];
        for (int k = 0; k < e.n && ok; ++k) ok = e.clip[k] < st.clips_n
            && (e.how == 3) == ((st.clips[e.clip[k]].flags & 2) != 0)
            && (e.how == 3 || lasts(st.clips[e.clip[k]]) > kFade * 1.1f);
        // what comes after something that happens once is nothing of that kind
        ok = ok && st.sets[(e.rest * kManners) * 2].how < 2;
    }
    if (!st.sea || nb % 2 || nb / 2 >= size_t(kBeach)) nb = 0;                  // what they do at the sea: a bank without it is none the worse
    for (size_t i = 0; i < nb; ++i) {
        const Set& e = st.sea[i];
        bool sound = e.n && e.n <= 6 && (e.how == 1 || e.how == 2 || e.how == 4) && e.rest < kActs && st.sets && size_t(e.rest) * kManners * 2 < ns
            && st.sets[(e.rest * kManners) * 2].how < 2;
        for (int k = 0; k < e.n && sound; ++k) sound = e.clip[k] < st.clips_n && lasts(st.clips[e.clip[k]]) > kFade * 1.1f;
        if (!sound) nb = 0;
    }
    st.sea_n = unsigned(nb / 2);
    for (size_t i = 0; ok && i < st.kinds_n; ++i) ok = st.kinds[i].count && st.kinds[i].first <= st.looks_n
        && st.kinds[i].count <= st.looks_n - st.kinds[i].first;
    if (!ok) { why = "people.trp is damaged"; people_close(); return false; }
    marks_open(folder);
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
        &st.p_thin,&st.p_spot})) {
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
    const Mesh phone=mobile(v,nv,ix,ni,m,nm);
    ++nm;++st.solid;++st.meshes;
    st.look = buffer(st.looks, st.looks_n * sizeof(Look));
    st.joint = buffer(j, nj * 4);
    st.mien = buffer(mien, nd * sizeof(Mien));
    {
        const std::vector<uint8_t> none(size_t(kPeople) * kState, uint8_t(0));
        st.gaze = buffer(none.data(), none.size());
    }
    st.people = buffer(nullptr, sizeof st.folk, DYNAMIC);
    st.individual = buffer(nullptr, sizeof(Own)*kOwnPoses, DYNAMIC);
    st.spots = buffer(nullptr, sizeof(Spot)*kSpots, DYNAMIC);
    st.palette = room(size_t(kPeople) * kSlots * 48);
    st.seen = room(kPeople * 4);
    std::vector<Cmd> c(nm * 12);            // the picture, the shadows, and who makes way: with few places
    for (size_t view = 0; view < 3; ++view)
        for (size_t i = 0; i < nm; ++i)
            for (size_t k = 0; k < 4; ++k) {
                const size_t at = (view * nm + i) * 4 + k;
                const Mesh& shape=i+1==st.solid?phone:m[i-(i>=st.solid)];
                c[at] = {shape.count[k], 0, shape.first[k], int32_t(shape.base[k]),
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
    const unsigned columns = (unsigned(nr / 32) + kFilmRows + kRows - 1) / kRows;
    gl.TextureStorage2D(st.motion, 1, 0x8F9B, GLsizei(32 * columns), kRows);
    for (size_t at = 0; at < nr / 32; at += kRows)
        gl.TextureSubImage2D(st.motion, 0, GLint(at / kRows * 32), 0, 32,
            GLsizei((std::min)(size_t(kRows), nr / 32 - at)),
            0x1908, 0x1402, r + at * 32);
    st.lent_from = unsigned(nr / 32);
    st.lent_room = columns * kRows - st.lent_from;
    size_t bytes = 0;
    const void* high = city::section("HGHT", bytes);
    const GLsizei side = GLsizei(sqrt(double(bytes / 2)) + .5);
    gl.CreateTextures(TEX2D, 1, &st.ground);
    if (high && side > 1 && size_t(side) * side * 2 == bytes) {
        const auto* old=static_cast<const int16_t*>(high);
        std::vector<float> field(old,old+size_t(side)*side);
        Hill hill;
        const void* patch=city::section("HILL",bytes);
        if (hill.load(patch,bytes,(side-1)/2))
            for (int i=0;i<hill.nu;++i)
                std::copy_n(hill.samples+i*hill.nv,hill.nv,field.data()+(i+hill.u0)*side+hill.v0);
        gl.TextureStorage2D(st.ground,1,0x822E,side,side);
        gl.TextureSubImage2D(st.ground,0,0,0,side,side,0x1903,0x1406,field.data());
    } else gl.TextureStorage2D(st.ground,1,0x822E,2,2);
    for (GLuint t : {st.motion, st.ground}) for (GLenum e : {0x2800u, 0x2801u}) gl.TextureParameteri(t, e, 0x2600);
    gl.GenQueries(24, st.query);
    for (int e = 0; e < 16 && gl.GetError(); ++e) {}
    // The card has the bodies: their file keeps what the processor chooses by.
    shed(st.raw, 16, *reinterpret_cast<const uint32_t*>(st.raw.data() + 8), {"VERT", "INDX", "MIEN"});
    st.names = section<State::Name>("FNAM", st.names_n);
    if (!st.names) {
        st.names = reinterpret_cast<const State::Name*>(section<uint8_t>("FNAM", st.names_n));
        st.names_n /= 32;
    }
    size_t fights = 0;
    st.fight = section<Set>("FSET", fights);
    if (!st.names || !st.fight || fights != st.names_n * 2) st.names_n = 0;
    st.joints = section<float>("BONE",nj);
    st.rows = section<Row>("MOVE", nr)->q;
    st.looks = section<Look>("LOOK", st.looks_n);
    st.clips = section<Clip>("CLIP", st.clips_n);
    st.choice = section<Choice>("ACTS", nc);
    st.sets = section<Set>("SETS", ns);
    st.sea = section<Set>("BSET", nb);
    st.kinds = section<Kind>("KIND", st.kinds_n);
    st.worn = section<Worn>("WORN", nw);
    #include "city_front_bank.inl"
    std::vector<uint32_t> under(nm, ~0u);
    st.single.assign(nm, 1);
    // Keep the full-sleeved blouse and tunic with their headscarves.
    // These two summer patterns have no gaps at wrist or waist.
    for (auto& n : st.coveredCount) n=0;
    for (unsigned i=1;i<st.kinds[0].count && i<st.looks_n;++i) {
        const Look& l=st.looks[st.worn[i].look[1]];
        unsigned f=l.kind&255, pattern=(l.bit[0].how>>8)&255;
        if (!((f==1 && pattern==25) || (f==3 && pattern==40))) continue;
        if (l.bit[1].c && st.coveredCount[f]<24 && !(l.bit[0].how&((1u<<23)|(1u<<24))))
            st.covered[f][st.coveredCount[f]++]=uint16_t(i);
    }
    for (size_t i = 0; i < st.looks_n; ++i) {
        const Look& l = st.looks[i];
        if (l.n < 2 || l.bit[0].mesh >= nm) continue;
        uint32_t& head = under[l.bit[0].mesh];
        if (head == ~0u) head = l.bit[1].mesh;
        else if (head != l.bit[1].mesh) st.single[l.bit[0].mesh] = 0;
    }
    st.ok = true;
    log("people: %zu looks, %zu meshes, %zu corners, %zu clips, %zu rows", st.looks_n, nm, nv, st.clips_n, nr / 32);
    return true;
}

bool people_ready() { return st.ok; }
#include "city_people_take.inl"
bool people_there() { return st.ok && st.n; }
Stats people_stats() { return st.stats; }

unsigned people_look(const char* kind, uint32_t seed) {
    if (!st.ok) return 0;
    const Kind* k = st.kinds;
    for (size_t i = 0; i < st.kinds_n; ++i) if (!strncmp(st.kinds[i].name, kind, sizeof k->name)) k = st.kinds + i;
    const unsigned n = k->first + stir(seed) % k->count;
    return n;
}
uint16_t beach_look(const char* kind,uint32_t seed) {
    unsigned look=people_look(kind,seed);
    // Sunglasses and summer hats belong to a particular head in the bank.
    if (st.ok) for(unsigned i=0;i<25;++i) {
        unsigned candidate=people_look(kind,seed+i);
        const Look& l=st.looks[st.worn[candidate].look[1]];
        if(l.bit[0].how&((1u<<23)|(1u<<24))) continue;
        look=candidate;
        if(seed%5!=1) return uint16_t(look);
        for (unsigned j=1;j<l.n && j<16;++j)
            if ((l.bit[j].how&((1u<<25)|(1u<<26)))!=0) return uint16_t(candidate);
    }
    return uint16_t(look);
}
// Keep the same face and build. Pick a summer outfit without school satchels
// or handbags on the sand, including a visitor who has just come in from town.
uint16_t people_beach_wears(unsigned look,uint32_t seed) {
    if (!st.ok || look>=st.looks_n) return 0;
    const auto& body=st.looks[look];
    unsigned figure=body.kind&255;
    if (figure<4 && st.looks[st.worn[look].look[1]].bit[1].c && st.coveredCount[figure])
        return st.covered[figure][stir(seed)%st.coveredCount[figure]];
    // Row zero spans the whole bank, including the uniforms of trades.
    // Borrow from this person's own summer rail instead.
    for (size_t i=1;i<st.kinds_n;++i) {
        const Kind& k=st.kinds[i];
        if (look<k.first || look>=k.first+k.count) continue;
        for (unsigned j=0;j<24;++j) {
            unsigned id=k.first+stir(seed+j)%k.count;
            const auto& l=st.looks[st.worn[id].look[1]];
            if ((l.kind&255)==(body.kind&255) && !l.bit[1].c && !(l.bit[0].how&((1u<<23)|(1u<<24)|(1u<<27))))
                return uint16_t(id);
        }
        break;
    }
    return 0;
}
bool loose_cap(unsigned look) { // JOY winter
    if (!st.ok || look>=st.looks_n) return false;
    const auto how=st.looks[st.worn[look].look[2]].bit[1].how;
    return (how&(1u<<25)) && !(how&(1u<<21));
}
uint16_t people_wears(unsigned look, uint32_t seed) {
    if (!st.ok || look >= st.looks_n) return 0;
    const Kind* k = nullptr;
    for (size_t i = 1; i < st.kinds_n && !k; ++i)
        if (look >= st.kinds[i].first && look < st.kinds[i].first + st.kinds[i].count) k = st.kinds + i;
    const auto alone = [](const Look& l) { return (l.bit[0].how >> 21 & 1) || (l.bit[0].mesh < st.single.size() && st.single[l.bit[0].mesh]); };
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
    const unsigned first = r & 0x1FFFF, next = first + 1 - (r >> 17);
    const int16_t *a = st.rows + size_t(first) * 128 + 124, *b = st.rows + size_t(next) * 128 + 124;
    const auto at = [&](int k) { return (float(a[k]) * (1 - part) + float(b[k]) * part) * (4 / 32767.f); };
    const float tall = st.looks[look].tall;
    w.ahead = at(0) * tall; w.right = at(1) * tall; w.turn = at(2);
    return w;
}
float people_beach_lasts(unsigned look, Beach b) {
    if (!st.ok || look >= st.looks_n || !b || b > st.sea_n) return -1;
    const Set& e = st.sea[(b - 1) * 2 + st.brief[look].sex];
    return e.how == 2 || e.how == 4 ? lasts(st.clips[e.clip[stir(look * 131u + unsigned(kSea + b - 1)) % e.n]]) : 0.f;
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
    if (indoors) return w.look[3];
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
    case ActPhone: case ActReceiver: return {1, 1};
    case ActRead: case ActSitRead: case ActCricket: case ActStreetMap: return {3, 1};
    case ActSmoke: return {4, 1};
    case ActWork: return {5, 1};
    case ActDrink: case ActGlass: case ActTableDrink: return {6, 1};
    case ActPapers: case ActNote: case ActHandOver: return {7, 1};
    case ActPhoto: case ActFrontPhoto: return {8, 1};
    case ActWarmCup: return {9, 1};
    case ActAskName: return {13, 1};
    case ActCover: return {14, 1};
    case ActBearAft: case ActHoldAft: return {15, 1};
    case ActWriteDown: return {16, 1};
    case ActSign: return {17, 1};
    case ActPay: return {18, 1};
    case ActSweep: return {19, 1};
    case ActWindows: case ActWringCloth: return {20, 1};
    case ActBusk: case ActGuitar: return {21, 1};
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
unsigned place_of(const Person& who, unsigned at, int& moved) { // JOY folk
    const float* p = who.now.p;
    const auto his = [&](long long k) {
        if (k < 0 || k >= (long long)(st.whose_n)) return false;
        const Place& q = st.place[st.whose[k]];
        const float dx = q.p[0] - p[0], dz = q.p[2] - p[2];
        return q.owner == who.owner && q.look == who.look && q.seen != st.lists && dx * dx + dz * dz < 1700.f * 1700.f;
    };
    for (int d : {0, -1, 1, -2, 2, -3, 3})
        if (his((long long)at + moved + d)) { moved += d; return st.whose[(long long)at + moved]; }
    for (unsigned k = 0; k < st.whose_n; ++k) if (his(k)) { moved = int(k) - int(at); return st.whose[k]; }
    return kPeople;
}
// How the ground falls under somebody, from how he rises and sinks as he goes; where he stands, from the ground.
void ground_of(Place& q, const PersonState& a, const PersonState& b, bool known) {
    const float rx = b.rides[0] - a.rides[0], rz = b.rides[1] - a.rides[1];
    const float dx = b.p[0] - a.p[0] - rx, dz = b.p[2] - a.p[2] - rz, way = sqrtf(dx * dx + dz * dz);
    if (known && (rx != 0 || rz != 0)) {                 // the floor of a car, a tread: level, whichever way it goes
        for (float& f : q.fall) f *= .7f;
        return;
    }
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

namespace {
uint32_t individual_id[kOwnPoses];
unsigned individual_n;
void individual_poses(float t) {
    static Own pose[kOwnPoses];
    static Spot spots[kSpots];
    {
        std::lock_guard<std::mutex> lock(hurt_gate);
        individual_n=poses_out.n; st.flies=poses_out.spots;
        std::copy_n(poses_out.spot,st.flies,spots);
        for (unsigned i=0;i<poses_out.n;++i) {
            individual_id[i]=poses_out.id[i];
            const Own& a=poses_out.was[i], &b=poses_out.now[i];
            Own& o=pose[i];
            const auto mix = [t](Four p,Four q,bool turn=false) {
                float u=turn && p.x*q.x+p.y*q.y+p.z*q.z+p.w*q.w<0 ? -t : t;
                return Four{p.x*(1-t)+q.x*u,p.y*(1-t)+q.y*u,p.z*(1-t)+q.z*u,p.w*(1-t)+q.w*u};
            };
            for (int j=0;j<30;++j) {
                o.p[j]=mix(a.p[j],b.p[j]); o.q[j]=mix(a.q[j],b.q[j],true);
            }
            for (int j=0;j<4;++j) o.wound[j]=mix(a.wound[j],b.wound[j]);
            for (int j=0;j<4;++j) { o.across[j]=mix(a.across[j],b.across[j]); o.down[j]=mix(a.down[j],b.down[j]); }
            o.face=b.face; o.wet=b.wet;
            int j=int(o.face.z);
            if (j && st.flies+2<=kSpots) {
                float r=j==5 ? 33.f : j>=23 ? 36.f : 25.f;
                spots[st.flies++]={o.p[j],{0,1,0,7},{}};
                spots[st.flies-1].at.w=r;
                spots[st.flies++]={{o.p[0].w,o.p[1].w,o.p[2].w,r},{0,1,0,7},{}};
            }
        }
    }
    if (individual_n) gl.NamedBufferSubData(st.individual,0,GLintptr(sizeof(Own)*individual_n),pose);
    if (st.flies) gl.NamedBufferSubData(st.spots,0,GLintptr(sizeof(Spot)*st.flies),spots);
}
}
void people(const Person* list, unsigned n, float between) {
    if (!st.ok) return;
    pier::guests(list, n);
    extern void sand_steps(const Person*, unsigned);
    sand_steps(list, n);
    st.part[3] = st.cpu;
    st.cpu = 0;
    Watch watch;
    st.n = st.beachgoers = 0;
    individual_poses(between);
    ++st.lists;
    int moved = 0;
    n = (std::min)(n, kPeople);
    static uint16_t now[kPeople];
    // This list can arrive before the first people_frame after a date change.
    const int day = year::today();
    const float hour = year::hour(), falling = weather::snow(), rain = weather::rain();
    const bool cold = day < 60 || day >= 334 || falling > .025f || rain > .18f;
    st.warm = 10.6f - 6.6f * cosf(float(day - 24) * 6.2831853f / 365.f);
    const bool shower = st.warm > 12.5f && rain > .18f && falling <= .025f;
    unsigned strangers = 0;
    for (unsigned i = 0; i < n; ++i) {
        now[i] = uint16_t(place_of(list[i], i, moved));
        if (now[i] < kPeople) st.place[now[i]].seen = st.lists; else ++strangers;
    }
    for (unsigned i = 0, free = 0; strangers && i < n; ++i) {
        if (now[i] < kPeople) continue;
        while (st.place[free].seen == st.lists) ++free;
        Place& q = st.place[free];
        q.owner = list[i].owner; // JOY folk
        // A shop closing cannot take a carrier out of somebody's hands.
        q.shops = hour >= 7 && hour < 20;
        q.shade = uint16_t(stir(list[i].look + 65537u * list[i].wears));
        q.var = (8u << 8) | ((stir(list[i].look * 131u + list[i].wears * 37u + 17u) & 63u) << 15);
        q.extra_bag = 0;
        q.seen = st.lists; q.look = list[i].look; ++q.whose; ++q.beat; q.since = -1;
        ground_of(q, list[i].was, list[i].now, false);
        now[i] = uint16_t(free);
        st.high = (std::max)(st.high, free + 1);
        --strangers;
    }
    memcpy(st.whose, now, n * sizeof *now);
    st.whose_n = n;
    for (unsigned i = 0; i < (std::max)(n, st.high); ++i) st.folk[i].own[0] = 0xFFFFu << 16;
    // Spatial deduplication within 16.5 m: any two nearby people sharing a body or head mesh (or identical
    // civilian coat colour within 10 m) get persistent, colour-aware variation in coat hue, hair colour,
    // height (up to +-6%), hat, glasses, and carried bag. Zero per-frame allocs.
    static constexpr unsigned kGrid = 2048;
    constexpr float kCell = 7200.f;                                  // ~16.6 m cells
    static int16_t cell_head[kGrid], cell_next[kPeople];
    static unsigned long long cell_mark[kGrid];
    static uint16_t pre_drawn[kPeople], pre_worn[kPeople];
    static constexpr float kCoatPal[15][3] = {
        {0.095f, 0.115f, 0.072f}, {0.042f, 0.065f, 0.112f}, {0.165f, 0.068f, 0.048f},
        {0.245f, 0.185f, 0.105f}, {0.135f, 0.038f, 0.052f}, {0.038f, 0.088f, 0.064f},
        {0.075f, 0.078f, 0.086f}, {0.052f, 0.102f, 0.112f}, {0.115f, 0.076f, 0.048f},
        {0.112f, 0.062f, 0.098f}, {0.220f, 0.205f, 0.170f}, {0.072f, 0.112f, 0.175f},
        {0.225f, 0.155f, 0.055f}, {0.074f, 0.090f, 0.054f}, {0.145f, 0.138f, 0.128f}
    };
    const auto coat_srgb = [](uint32_t base_u, uint32_t cv, bool is_w, float out[3]) {
        const float r = (base_u & 255u) / 255.f, g = ((base_u >> 8) & 255u) / 255.f, b = ((base_u >> 16) & 255u) / 255.f;
        if (cv == 0u || is_w) { out[0] = r; out[1] = g; out[2] = b; return; }
        const float lc = 0.2126f * r * r + 0.7152f * g * g + 0.0722f * b * b;
        const float* t = kCoatPal[(cv - 1u) % 15u];
        const float lt = (std::max)(0.2126f * t[0] + 0.7152f * t[1] + 0.0722f * t[2], 0.025f);
        const float kl = lt * 0.65f + lc * 0.35f;
        const float sc = (std::max)(0.55f, (std::min)(1.55f, kl / lt));
        for (int k = 0; k < 3; ++k) out[k] = sqrtf((std::max)(0.02f, (std::min)(0.56f, t[k] * sc)));
    };
    const auto col_dist = [](const float a[3], const float b[3]) {
        const float dr = a[0] - b[0], dg = a[1] - b[1], db = a[2] - b[2];
        return sqrtf(dr * dr + dg * dg + db * db);
    };
    const auto cell_hash = [](int cx, int cz) { return (uint32_t(cx * 73856093) ^ uint32_t(cz * 19349663)) & 2047u; };
    for (unsigned i = 0; i < n; ++i) {
        const Person& e = list[i];
        if (e.look >= st.looks_n) { pre_drawn[i] = pre_worn[i] = 0; continue; }
        const bool hit_act = e.now.act >= ActHitBack && e.now.act <= ActLieSide;
        const bool indoors = ((e.now.flags & PersonCovered) && !hit_act) || e.now.act == ActDance;
        const auto clothes_i = [&](unsigned idx) {
            if (e.winter || e.outfit==4) return unsigned(st.worn[idx].look[2]); // JOY winter. Coat without cap.
            if (!indoors && e.outfit && e.outfit <= 3) return unsigned(st.worn[idx].look[e.outfit - 1]);
            return cold && !indoors ? unsigned(st.worn[idx].look[2]) : dressed(idx, indoors);
        };
        const unsigned dr = clothes_i(e.look);
        const unsigned wr = e.wears && e.wears < st.looks_n ? clothes_i(e.wears) : dr;
        pre_drawn[i] = uint16_t(dr); pre_worn[i] = uint16_t(wr);
        const Look& ld = st.looks[dr];
        const Look& lw = st.looks[wr];
        if ((ld.kind & 255u) >= 4u) continue;
        Place& q = st.place[now[i]];
        const int cx = int(floorf(e.now.p[0] / kCell)), cz = int(floorf(e.now.p[2] / kCell));
        const bool is_child = st.brief[e.look].child != 0;
        const bool is_work = (lw.bit[0].how & (1u << 29)) != 0;
        const bool is_hood = (ld.bit[1].how & (1u << 21)) != 0 || ld.bit[1].c != 0;
        uint32_t used_coat = 0, used_hair = 0, used_tall = 0;
        float my_rgb[3], nbr_rgb[16][3];
        int nbr_n = 0;
        coat_srgb(lw.bit[0].a, q.var & 15u, is_work, my_rgb);
        bool hit_body = false, hit_head = false, hit_coat_clash = false, hit_same_hat = false, hit_same_glass = false, hit_same_bag = false;
        const auto has_hat_eff = [&](const Look& l, uint32_t v) {
            return ((l.bit[1].how & (1u << 25)) != 0) && (((v >> 12) & 1u) == 0u || (l.bit[1].how & (1u << 21)) != 0);
        };
        const auto has_glass_eff = [&](const Look& l, uint32_t v) {
            const uint32_t gv = (v >> 13) & 3u;
            if (gv == 1u) return true;
            if (gv == 2u) return false;
            for (unsigned k = 2; k < l.n && k < 12; ++k)
                if ((l.bit[k].how & 255u) == 4u && (l.bit[k].more >> 16) == 0u && ((l.bit[k].more >> 8) & 255u) >= 140u) return true;
            return false;
        };
        const bool my_hat = has_hat_eff(ld, q.var), my_gl = has_glass_eff(ld, q.var);
        const bool my_bag = q.extra_bag != 0 || (lw.bit[0].how & ((1u << 23) | (1u << 24))) != 0 || (e.now.flags & PersonBags) != 0;
        for (int dx = -1; dx <= 1; ++dx) for (int dz = -1; dz <= 1; ++dz) {
            const unsigned b = cell_hash(cx + dx, cz + dz);
            if (cell_mark[b] != st.lists) continue;
            for (int16_t j = cell_head[b]; j >= 0; j = cell_next[j]) {
                const float ex = e.now.p[0] - list[j].now.p[0], ez = e.now.p[2] - list[j].now.p[2];
                const float d2 = ex * ex + ez * ez;
                if (d2 > 7161.f * 7161.f) continue;                 // 16.5 m radius
                const Look& od = st.looks[pre_drawn[j]];
                const Look& ow = st.looks[pre_worn[j]];
                const Place& oq = st.place[now[j]];
                const uint32_t ov = oq.var;
                const bool o_work = (ow.bit[0].how & (1u << 29)) != 0;
                float orgb[3];
                coat_srgb(ow.bit[0].a, ov & 15u, o_work, orgb);
                const float cdist = col_dist(my_rgb, orgb);
                const bool sb = lw.bit[0].mesh == ow.bit[0].mesh;
                const bool sh = ld.bit[1].mesh == od.bit[1].mesh;
                const bool close_twin_coat = !sb && !sh && !is_work && !o_work && !is_child
                    && (ld.kind == od.kind) && d2 < 4340.f * 4340.f && cdist < 0.14f;
                if (!sb && !sh && !close_twin_coat) continue;
                if (nbr_n < 16) { for (int k = 0; k < 3; ++k) nbr_rgb[nbr_n][k] = orgb[k]; ++nbr_n; }
                used_coat |= 1u << (ov & 15u);
                used_hair |= 1u << ((ov >> 4) & 15u);
                used_tall |= 1u << ((ov >> 8) & 15u);
                const bool o_hat = has_hat_eff(od, ov), o_gl = has_glass_eff(od, ov);
                const bool o_bag = oq.extra_bag != 0 || (ow.bit[0].how & ((1u << 23) | (1u << 24))) != 0 || (list[j].now.flags & PersonBags) != 0;
                const bool same_h = ((q.var >> 4) & 15u) == ((ov >> 4) & 15u);
                const int dtall = abs(int((q.var >> 8) & 15u) - int((ov >> 8) & 15u));
                if (cdist < 0.25f) hit_coat_clash = true;
                if (sb && (cdist < 0.25f || dtall < 3)) hit_body = true;
                if (sh && (same_h || dtall < 3)) hit_head = true;
                if (close_twin_coat) hit_coat_clash = true;
                if (my_hat == o_hat) hit_same_hat = true;
                if (my_gl == o_gl) hit_same_glass = true;
                if (my_bag == o_bag) hit_same_bag = true;
            }
        }
        // JOY folk: choose a build on arrival. Walking past a similar
        // face must not change the height of somebody already in view.
        if ((!q.owner || q.since < 0) && (hit_body || hit_head || hit_coat_clash)) {
            uint32_t cv = q.var & 15u, hv = (q.var >> 4) & 15u, tv = (q.var >> 8) & 15u;
            uint32_t hh = (q.var >> 12) & 1u, gv = (q.var >> 13) & 3u, sd = (q.var >> 15) & 63u;
            const uint32_t dice = stir(e.look * 7919u + e.wears * 131u + now[i] * 37u);
            if ((hit_coat_clash || hit_body) && !is_work) {
                // Only switch coat if current effective colour actually clashes; pick palette entry farthest from ALL neighbours.
                float cur_min = 9.f;
                for (int m = 0; m < nbr_n; ++m) cur_min = (std::min)(cur_min, col_dist(my_rgb, nbr_rgb[m]));
                if (cur_min < 0.25f) {
                    float best_d = cur_min;
                    uint32_t best_c = cv;
                    for (unsigned k = 0; k < 15; ++k) {
                        const uint32_t cand = 1u + ((dice + k * 5u) % 15u);
                        if ((used_coat & (1u << cand)) != 0u) continue;
                        float crgb[3];
                        coat_srgb(lw.bit[0].a, cand, false, crgb);
                        float md = 9.f;
                        for (int m = 0; m < nbr_n; ++m) md = (std::min)(md, col_dist(crgb, nbr_rgb[m]));
                        if (md > best_d + 0.02f) { best_d = md; best_c = cand; }
                    }
                    cv = best_c;
                }
            }
            if (hit_head || (hit_body && (used_hair & (1u << hv)))) {
                for (unsigned k = 1; k <= 15; ++k) {
                    const uint32_t cand = 1u + (((dice >> 5) + k * 3u) % 15u);
                    if ((used_hair & (1u << cand)) == 0u) { hv = cand; break; }
                }
            }
            if (hit_body || hit_head) {
                // Height variation up to +-6% (tall_var in 0..15, 8 = 0%, step = 0.75%): pick well-separated height
                static constexpr uint32_t kTalls[8] = {2u, 14u, 4u, 12u, 1u, 15u, 5u, 11u};
                for (unsigned k = 0; k < 8; ++k) {
                    const uint32_t cand = kTalls[(dice + k) & 7u];
                    bool ok = true;
                    for (uint32_t t = 0; t < 16u; ++t) if ((used_tall & (1u << t)) && abs(int(cand) - int(t)) < 4) ok = false;
                    if (ok) { tv = cand; break; }
                }
                if (!is_child && !is_work && !is_hood) {
                    if (hit_same_hat && (ld.bit[1].how & (1u << 25)) != 0) hh ^= 1u;
                    if (hit_same_glass) {
                        const bool base_gl = has_glass_eff(ld, 0u);
                        gv = base_gl ? 2u : 1u;
                    }
                    if (hit_same_bag && !my_bag) q.extra_bag = 1;
                }
            }
            q.var = cv | (hv << 4) | (tv << 8) | (hh << 12) | (gv << 13) | (sd << 15);
        }
        const unsigned hb = cell_hash(cx, cz);
        if (cell_mark[hb] != st.lists) { cell_mark[hb] = st.lists; cell_head[hb] = -1; }
        cell_next[i] = cell_head[hb];
        cell_head[hb] = int16_t(i);
    }
    for (unsigned i = 0; i < n; ++i) {
        const Person& e = list[i];
        if (e.look >= st.looks_n) continue;
        // Whose film is over stands.
        const auto known = [](uint8_t a) { return a < kActs + st.lent.size() ? a : uint8_t(ActStand); };
        const uint8_t doing = known(e.now.act);
        const int manner = e.now.manner < kManners ? e.now.manner : 0;
        const Brief& c = st.brief[e.look];
        const float f = (std::min)(1.f, (std::max)(0.f, between)), g = 1 - f;
        st.fade[st.n] = e.now.signs / SignFade;
        Folk& o = st.folk[st.n++];
        for (int k = 0; k < 3; ++k) o.p[k] = e.was.p[k] * g + e.now.p[k] * f;
        float way = e.now.yaw - e.was.yaw;
        if (way > 3.1415927f || way < -3.1415927f) way = remainderf(way, 6.2831853f);
        o.p[3] = e.was.yaw + f * way;
        const Place& q_pre = st.place[now[i]];
        const float hscale = 1.f + (int((q_pre.var >> 8) & 15u) - 8) * 0.0075f;
        const float walked = e.was.walked * g + e.now.walked * f, leg = c.leg * hscale;
        // Leaning on both elbows folds the hanging scarf into the shoulders.
        // Use the bank's upright seated take for that outfit.
        bool upright = e.now.beach==BeachSitBack && (st.looks[e.look].kind&1u)
            && st.looks[st.worn[e.look].look[1]].bit[1].c;
        const int take = upright ? int(BeachKnees) : e.now.beach;
        const int sea = take && unsigned(take) <= st.sea_n && !hit(e.now.act) ? take : 0;
        const bool same = known(e.was.act) == doing && e.was.beach == e.now.beach && e.was.manner == e.now.manner && e.now.since >= e.was.since;
        const float since = (std::max)(0.f, same ? e.was.since * g + e.now.since * f : e.now.since - g / 30.f);
        uint8_t act = doing;
        if (c.child && hit(act)) act = ActCower;            // no child is ever hit: it ducks
        const int bears = e.now.bears ? e.now.bears : 255;
        const Played a = play(c, e.look, sea ? kSea + sea - 1 : act, manner, bears, walked, st.clock, since);
        o.row[0] = a.row; o.mix[0] = a.part;
        // Out of the piece before; out of what they did before the card brings them by itself.
        o.row[1] = a.next; o.mix[1] = a.more; o.mix[2] = a.over;
        o.row[2] = 0;
        unsigned flags = 0, arms = 0;
        const bool lent = act >= kActs;
        Hands hold = lent || (sea && sea!=BeachStrum) ? Hands{0, 1} : kHands.h[act];
        const bool up = act == ActBrolly && since > .45f * people_lasts(e.look, ActBrolly);        // now it is open
        if (act == ActCover && since > kLaid * people_lasts(e.look, ActCover)) hold.thing = 0;
        if (hold.thing == 6 && (e.now.flags & PersonMug)) hold.thing = 9;
        if ((e.now.flags & PersonCovered) && act != ActHitWall && act != ActLieWall && hit(act))
            hold.thing = uint8_t(act == ActHitBack || act == ActLieBack ? 10 : act == ActHitFront || act == ActLieFront
                ? 11 : 12);
        bool mobileCall=e.now.chat==2 && !lent && !sea && !hit(act);
        if(mobileCall) {hold={64,1,1024};if(act!=ActPhone) arms=1;}
        if(e.now.chat) hold.face&=0xfdffu;
        const bool busy = hold.busy != 0;
        flags |= hold.face;
        if (manner == MannerNervous || e.now.mien == MienFear || act == ActTalkNervous || act == ActHearNervous
            || act == ActTableNervous || act == ActChairNervous) flags |= 8192;
        const unsigned thing = hold.thing ? hold.thing - 1u : 0u;       // three bits here and one below
        if (hold.thing) flags |= 8u | (thing & 7u) << 4;
        const bool idle = !busy || act == ActShop || act == ActPram || act == ActDog;
        const bool pram = act == ActPram || ((e.now.flags & PersonPram) && idle);
        const bool dog = act == ActDog || ((e.now.flags & PersonDog) && idle);
        const bool indoors = ((e.now.flags & PersonCovered) && !hit(act)) || act == ActDance;
        const auto clothes = [&](unsigned i) {
            if (e.winter || e.outfit==4) return unsigned(st.worn[i].look[2]); // JOY winter. Coat without cap.
            if (!indoors && e.outfit && e.outfit <= 3) return unsigned(st.worn[i].look[e.outfit-1]);     // what he put on when he left
            return cold && !indoors ? unsigned(st.worn[i].look[2]) : dressed(i, indoors);
        };
        const unsigned drawn = clothes(e.look);
        const unsigned worn = e.wears && e.wears < st.looks_n ? clothes(e.wears) : drawn;
        const Bit& coat = st.looks[worn].bit[0];
        const bool trade = (coat.how & (1u << 29)) != 0;
        const bool seaside = e.now.motion[3] <= -7.f && e.now.motion[3] >= -7.5f;
        if (seaside) ++st.beachgoers;
        const bool walks = !seaside && !pram && !dog && !e.winter && !indoors && !lent && !sea && !hit(act) && e.now.injury[3]>-100;
        const bool front = e.now.p[0]>320*1024 && e.now.p[2]<114*1024 && day>=120 && day<=272
            && hour>=10 && hour<18 && e.look%7!=1;
        const bool shopping = !front && walks && !c.child && !trade && st.place[now[i]].shops
            && (act == ActShop || (e.now.flags & PersonBags) || st.place[now[i]].extra_bag);
        const bool bags = shopping && !hold.thing;
        const bool laden = !front && walks && !bags && !hold.thing && st.brief[worn].laden;
        // A compact umbrella travels in the right hand even when folded.
        // Both shopping hands, a briefcase, a lead or a uniform take priority.
        const bool owns = walks && !c.child && !trade && !bags && !laden && !hold.thing
            && (stir(e.look + 7u * e.wears) % 100 < 21 || act == ActBrolly);
        const bool open = owns && (up || (!busy && rain > .18f && (e.now.flags & PersonUmbrella)));
        if (pram) flags |= 4;
        if (dog) flags |= 128;
        if (bags) flags |= 2;
        if (laden) flags |= 256;
        if (owns) { flags |= 1; if (open) arms = 1; }
        if (arms || owns || laden || bags || dog || pram) {
            // clips that lend an arm: umbrella, bags, lead, pram
            const int k = mobileCall ? int(ActPhone) : arms ? 28 : bags || laden || owns ? 29 : dog ? 30 : 31;
            if (!arms) arms = bags || (pram && !laden && !dog) ? 3 : 1;
            const Clip& t = st.clips[c.clip[k]];
            float part = 0;
            o.row[2] = rows(t, e.look, walked, st.clock, 0, leg, part);
            o.mix[3] = (std::min)(part, .998f);
        } else if(e.now.chat>=3 && !busy && !sea && !lent && !c.child) {
            const int gesture=e.now.chat==3?ActTalk:e.now.chat==4?ActLaughLow:ActNod;
            const float age=e.now.chat>=5?(e.now.chat-5)/30.f:since;
            const Played hand=play(c,e.look,gesture,0,255,walked,st.clock,age);
            o.row[2]=hand.row;
            o.mix[3]=(std::min)(hand.part,.998f);
            if(gesture==ActTalk) arms=1;
            else o.mix[3]+=4096.f; // borrow just neck and head
        } else { o.row[2] = 0; o.mix[3] = 0; }
        // act (who has fallen lies, from then on), looks away, 4 bits of the manner where the clip does not show it,
        // speaks, looks, the thing's last bit; how much of the face, how loud. Which face, and how much of the manner,
        // is the whole part of how far the lent arms are between their rows.
        const bool down = act >= ActHitBack && act <= ActHitSide && since > people_lasts(e.look, Act(act)) - .4f;
        o.more[0] = unsigned(down ? act + (ActLieBack - ActHitBack) : act)
            | (e.now.signs & SignAway ? 1u << 8 : 0) | unsigned(a.own ? 0 : manner) << 12
            | (e.now.flags & PersonSpeaks ? 1u << 16 : 0) | (e.now.flags & PersonLooks ? 1u << 17 : 0)
            | ((lent && (st.lent[act - kActs].flags & 2)) || (sea && off_the_ground(sea)) ? 1u << 11 : 0)
            | (thing >> 3 & 1) << 18 | (thing >> 4) << 9 | unsigned(e.now.felt >> 1) << 19
            | unsigned(e.now.loud >> 2) << 26;
        o.mix[3] += float(unsigned(e.now.mien < kMiens ? e.now.mien : 0) | unsigned(bears >> 1) << 5);
        memcpy(o.more + 1, e.now.look, 12);
        o.row[3] = drawn | flags << 16 | arms << 30;
        Place& q = st.place[now[i]];
        if (q.act != act || q.sea != sea || q.manner != manner || q.arms != arms || e.now.since < q.since - .05f) ++q.beat;
        q.act = act; q.sea = uint8_t(sea); q.manner = uint8_t(manner); q.arms = uint8_t(arms); q.since = e.now.since;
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
        if (e.now.injury[3] <= -100.f) {
            o.injury[3]=0;
            if (!c.child) for (unsigned j=0;j<individual_n;++j)
                if (individual_id[j]==uint32_t(-100.f-e.now.injury[3])) o.injury[3]=-100.f-float(j);
        }
        for (int k = 0; k < 2; ++k) o.ride[k] = e.was.rides[k]*g + e.now.rides[k]*f;
        const float variation=float(e.outfit==4?q.var|4096u:q.var); // JOY winter
        o.ride[2] = shower ? -1.f - variation : variation;
        o.ride[3] = owns ? (open ? 1.f : -1.f) : 0.f;
        // One quarter of a code within the beach motion range marks a
        // summer hem. Keep the same clothes on the errands up the steps.
        // The boat crew keep their work trousers and boots.
        if (seaside && !trade && e.outfit==2 && e.look%(day>=151 && day<243 ? 3 : 2)!=0)
            o.motion[3]-=.03125f;
        if (e.winter) { o.motion[3] = -10.f-e.winter; o.motion[1] = since; }
        for (int k = 0; k < 2; ++k) o.bent[1 + k] = part(e.was.sway[k], e.now.sway[k]);
        st.folk[now[i]].own[0] = (st.folk[now[i]].own[0] & 0xFFFFu) | (st.n - 1) << 16;
    }
}

namespace {
// Whoever comes so near the lens that he hides her, while it follows her, makes way: from 1.4 m on, and at .85 he is
// gone; one who walks between it and her is seen as through gauze. Not whom she has her hands on: who is nearer to her than .7 m stays.
void make_way(const PeopleView& v, float dt) {
    const bool on = v.lens && v.her;
    if (on) memcpy(st.her, v.her, sizeof st.her);
    st.way = (std::min)(1.f, (std::max)(0.f, st.way + (on ? dt : -dt) * 4));
    st.thin = 0;
    const auto ease = [](float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); };
    for (unsigned i = 0; i < st.n; ++i) {
        Folk& o = st.folk[i];
        o.bent[3] = st.fade[i] / 127.f;
        if (st.fade[i]) { ++st.thin; continue; }
        if (!v.lens || st.way <= 0) continue;
        const float x = o.p[0] - v.lens[0], z = o.p[2] - v.lens[2], reach = 1.6f * 434;
        const float hx = st.her[0] - v.lens[0], hz = st.her[2] - v.lens[2], h = (std::max)(1.f, hypotf(hx, hz));
        const float ahead = (x * hx + z * hz) / h, aside = std::fabs(x * hz - z * hx) / h;
        const bool between = ahead > 0 && ahead < h - .7f * 434 && aside < .9f * 434 && h < 5 * 434;
        if (x * x + z * z > reach * reach && !between) continue;
        const float tall = hit(int(o.more[0] & 255)) ? .3f : people_height(o.row[3] & 0xFFFF);
        const float up = v.lens[1] - o.p[1], y = up - (std::min)(tall * .92f * 434, (std::max)(tall * .1f * 434, up));
        const float off = sqrtf(x * x + y * y + z * z) / 434;
        const float apart = hypotf(o.p[0] - st.her[0], o.p[2] - st.her[2]) / 434;
        const float hides = between && !(o.more[0] >> 16 & 3) ? .91f * ease((.9f - aside / 434) / .32f) : 0;      // he stays to be seen, as through gauze
        o.bent[3] = (std::max)(ease((1.45f - off) / .6f), hides) * ease((apart - .7f) / .25f) * st.way;
        if (o.bent[3] < .02f) o.bent[3] = 0; else ++st.thin;
    }
}
}

namespace {
// What they wear and how they move, 57 to 63.
void pictures() {
    const GLuint t[] = {st.motion, st.picture[0], st.picture[1], st.picture[2], st.picture[3], st.ground,
        st.picture[4]};
    gl.BindImageTexture(5,st.blood,0,0,0,0x88B8,0x822B);
    gl.BindTextureUnit(68,st.blood); gl.BindSampler(68,0);
    for (GLuint i = 0; i < 7; ++i) { gl.BindTextureUnit(57 + i, t[i]); gl.BindSampler(57 + i, 0); }
}
}
#ifdef PEOPLE_TOUCH
void people_touch();                                     // tools/stage/town.cpp: a hand on the joints before the picture
#endif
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
    gl.BindBufferBase(SSBO,30,st.individual);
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
    const GLint miens[4] = {GLint(st.miens), weather::snow() > .025f ? 1 : 0};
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
#ifdef PEOPLE_TOUCH
    gl.MemoryBarrier(0x200);
    people_touch();
#endif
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
    gl.BindBufferBase(SSBO,30,st.individual);
    gl.BindVertexArray(st.vao);
    gl.BindBuffer(INDIRECT, st.cmd);
    draw(1, 0, st.meshes);
    gl.QueryCounter(st.query[slot + 3], 0x8E28);
}

static void draw_marks() {
    gl.BindBufferBase(SSBO,30,st.spots);
    gl.UseProgram(st.p_spot);
    gl.DrawArraysInstanced(TRIS,0,6,GLsizei(st.flies));
}
void people_draw(bool squares) {
    if (!people_there()) {
        if (st.ok && st.flies) {
            gl.Disable(CULL);
            gl.BindVertexArray(st.empty);
            pictures();
            gl.Enable(BLEND); gl.BlendFuncSeparate(0x0302,0x0303,0,1);
            draw_marks(); gl.Disable(BLEND);
            gl.Enable(CULL);
        }
        return;
    }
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
    gl.DrawArraysInstanced(TRIS, 0, 6, GLsizei(st.n * 4));
    gl.DepthMask(1);
    gl.Disable(BLEND);
    gl.BlendFuncSeparate(GLenum(how[0]), GLenum(how[1]), GLenum(how[2]), GLenum(how[3]));
    gl.BindVertexArray(st.vao);
    gl.BindBuffer(INDIRECT, st.cmd);
    gl.BindBufferBase(SSBO,30,st.individual); // after films and world marks
    // Beachgoers overlap heavily. Resolve opaque depth before lighting the
    // nearest cloth and skin. dress_cs puts every fading solid in view 2,
    // so the grain test in p_thin keeps every intact pixel of view 0.
    // Both passes use invariant positions and the same cut-piece mask.
    const auto layer = [&](unsigned view, bool depthFirst, bool rate) {
        GLint depth = 0x0203;
        if (depthFirst) {
            GLint mask[4] = {};
            gl.GetIntegerv(0x0B74, &depth);
            gl.GetIntegerv(0x0C23, mask);
            gl.ColorMask(0, 0, 0, 0);
            gl.UseProgram(st.p_thin);
            draw(view, 0, st.solid);
            gl.ColorMask(mask[0] != 0, mask[1] != 0, mask[2] != 0, mask[3] != 0);
            gl.DepthFunc(0x0202); // GL_EQUAL
        }
        gl.UseProgram(st.p_folk);
        if (rate) gl.Enable(0x9563); // city_rate.inl: the picture of rates is bound
        draw(view, 0, st.solid);
        if (rate) gl.Disable(0x9563);
        if (depthFirst) gl.DepthFunc(GLenum(depth));
    };
    layer(0, st.beachgoers >= 40, squares);
    if (st.thin) layer(2, true, false);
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
    if (st.flies) { gl.BindVertexArray(st.empty); draw_marks(); }
    gl.DepthMask(1);
    gl.Disable(BLEND);
    gl.BlendFuncSeparate(GLenum(how[0]), GLenum(how[1]), GLenum(how[2]), GLenum(how[3]));
    gl.QueryCounter(st.query[slot + 5], 0x8E28);
    ++st.frames;
}

bool people_beat(int act, const float* p, float& row, float& tall) {
    if (!st.ok) return false;
    for (unsigned i = 0; i < st.n; ++i) {
        const Folk& o = st.folk[i];
        if (int(o.more[0] & 255) != act || std::fabs(o.p[0] - p[0]) > 300 || std::fabs(o.p[1] - p[1]) > 300 || std::fabs(o.p[2] - p[2]) > 300) continue;
        const unsigned at = o.row[0] & 0x1FFFF, look = o.row[3] & 0xFFFF;
        for (size_t c = 0; c < st.clips_n; ++c) {
            const Clip& k = st.clips[c];
            if (at < k.row || at >= k.row + k.rows || look >= st.looks_n) continue;
            row = float(at - k.row) + o.mix[0];
            tall = st.looks[look].tall * (1.f + (int((st.place[o.own[0] & 0x7FFu].var >> 8) & 15u) - 8) * .0075f);
            return true;
        }
    }
    return false;
}
void people_parts(double* ms) { for (int i = 0; i < 5; ++i) ms[i] = st.part[i]; }
uint32_t people_var(unsigned who) {
    if (!st.ok || who >= st.n) return 0;
    const float r = st.folk[who].ride[2];
    const float v = r < 0.f ? -1.f - r : r;
    const uint32_t p = st.folk[who].own[0] & 0x7FFu;
    return (uint32_t(v + 0.5f) & 0x1FFFFFu) | (st.place[p].extra_bag ? (1u << 21) : 0u);
}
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
            st.cmd, st.visible, st.individual, st.spots};
        gl.DeleteBuffers(GLsizei(sizeof b / sizeof *b), b);
        const GLuint a[] = {st.vao, st.empty}, t[] = {st.motion, st.ground, st.picture[0], st.picture[1],
            st.picture[2], st.picture[3], st.picture[4], st.blood};
        gl.DeleteVertexArrays(2, a);
        gl.DeleteTextures(8, t);
        gl.DeleteQueries(24, st.query);
    }
    made.handed();
    st = State();
}
} }
