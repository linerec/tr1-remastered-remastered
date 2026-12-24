// The city renderer. The card decides what is drawn: a compute pass walks the cells and props of the chunks in view,
// drops what is outside, behind or too small, picks the finer or the coarser mesh and fills one indirect draw for each.
// The processor only names the chunks. Fronts further off are flat pictures of the same modules, one quad a wall.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "city_gl.h"
#include "film_pictures.h"
#include "made.h"
#include "governor.h"
#include "city_data.h"
#include "city_hurt.h"
#include "city_shaders.h"
#include "city_people.h"
#include "card_clock.h"
#include "shed.h"
#include "year_air.h"
#include <windows.h>
#include <algorithm>
#include <unordered_map>
#include <mutex>
#include <chrono>
#include <cmath>

namespace trmod {
void log(const char* fmt, ...);
namespace city {
namespace {
using GLuint = unsigned; using GLint = int; using GLenum = unsigned; using GLsizei = int; using GLfloat = float;
using GLboolean = unsigned char; using GLbitfield = unsigned; using GLintptr = ptrdiff_t; using GLuint64 = unsigned long long;
#define CITY_GL(X) \
    X(void, CreateBuffers, (GLsizei, GLuint*)) X(void, NamedBufferData, (GLuint, GLintptr, const void*, GLenum)) \
    X(void, NamedBufferSubData, (GLuint, GLintptr, GLintptr, const void*)) X(void, DeleteBuffers, (GLsizei, const GLuint*)) \
    X(void, CopyNamedBufferSubData, (GLuint, GLuint, GLintptr, GLintptr, GLintptr)) \
    X(void, GetNamedBufferSubData, (GLuint, GLintptr, GLintptr, void*)) \
    X(void, BindBufferBase, (GLenum, GLuint, GLuint)) X(void, BindBuffer, (GLenum, GLuint)) \
    X(void, CreateVertexArrays, (GLsizei, GLuint*)) X(void, BindVertexArray, (GLuint)) X(void, DeleteVertexArrays, (GLsizei, const GLuint*)) \
    X(void, VertexArrayVertexBuffer, (GLuint, GLuint, GLuint, GLintptr, GLsizei)) X(void, VertexArrayElementBuffer, (GLuint, GLuint)) \
    X(void, EnableVertexArrayAttrib, (GLuint, GLuint)) X(void, VertexArrayAttribBinding, (GLuint, GLuint, GLuint)) \
    X(void, VertexArrayAttribIFormat, (GLuint, GLuint, GLint, GLenum, GLuint)) X(void, VertexArrayBindingDivisor, (GLuint, GLuint, GLuint)) \
    X(GLuint, CreateShader, (GLenum)) X(void, ShaderSource, (GLuint, GLsizei, const char* const*, const GLint*)) X(void, CompileShader, (GLuint)) \
    X(void, GetShaderiv, (GLuint, GLenum, GLint*)) X(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei*, char*)) X(void, DeleteShader, (GLuint)) \
    X(GLuint, CreateProgram, ()) X(void, AttachShader, (GLuint, GLuint)) X(void, LinkProgram, (GLuint)) X(void, GetProgramiv, (GLuint, GLenum, GLint*)) \
    X(void, GetProgramInfoLog, (GLuint, GLsizei, GLsizei*, char*)) X(void, DeleteProgram, (GLuint)) X(void, UseProgram, (GLuint)) \
    X(GLint, GetUniformLocation, (GLuint, const char*)) X(void, ProgramUniform1i, (GLuint, GLint, GLint)) X(void, ProgramUniform1ui, (GLuint, GLint, GLuint)) \
    X(void, ProgramUniform2ui, (GLuint, GLint, GLuint, GLuint)) X(void, ProgramUniform4fv, (GLuint, GLint, GLsizei, const GLfloat*)) \
    X(void, DispatchCompute, (GLuint, GLuint, GLuint)) X(void, MemoryBarrier, (GLbitfield)) \
    X(void, MultiDrawElementsIndirect, (GLenum, GLenum, const void*, GLsizei, GLsizei)) X(void, DrawArraysInstanced, (GLenum, GLint, GLsizei, GLsizei)) \
    X(void, CreateTextures, (GLenum, GLsizei, GLuint*)) X(void, DeleteTextures, (GLsizei, const GLuint*)) \
    X(void, TextureStorage2D, (GLuint, GLsizei, GLenum, GLsizei, GLsizei)) X(void, TextureStorage3D, (GLuint, GLsizei, GLenum, GLsizei, GLsizei, GLsizei)) \
    X(void, TextureSubImage2D, (GLuint, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*)) \
    X(void, TextureSubImage3D, (GLuint, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLenum, const void*)) \
    X(void, CompressedTextureSubImage3D, (GLuint, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLsizei, const void*)) \
    X(void, CompressedTextureSubImage2D, (GLuint, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLsizei, const void*)) \
    X(void, TextureParameteri, (GLuint, GLenum, GLint)) X(void, TextureParameterf, (GLuint, GLenum, GLfloat)) X(void, GenerateTextureMipmap, (GLuint)) \
    X(void, BindTextureUnit, (GLuint, GLuint)) X(void, BindSampler, (GLuint, GLuint)) X(void, CreateFramebuffers, (GLsizei, GLuint*)) X(void, DeleteFramebuffers, (GLsizei, const GLuint*)) \
    X(void, NamedFramebufferTextureLayer, (GLuint, GLenum, GLuint, GLint, GLint)) X(void, NamedFramebufferTexture, (GLuint, GLenum, GLuint, GLint)) \
    X(void, NamedFramebufferDrawBuffers, (GLuint, GLsizei, const GLenum*)) X(void, NamedFramebufferDrawBuffer, (GLuint, GLenum)) \
    X(void, BlendFuncSeparate, (GLenum, GLenum, GLenum, GLenum)) \
    X(GLenum, CheckNamedFramebufferStatus, (GLuint, GLenum)) \
    X(void, ClearNamedFramebufferfv, (GLuint, GLenum, GLint, const GLfloat*)) X(void, BindFramebuffer, (GLenum, GLuint)) \
    X(void, GenQueries, (GLsizei, GLuint*)) X(void, DeleteQueries, (GLsizei, const GLuint*)) X(void, QueryCounter, (GLuint, GLenum)) X(void, GetQueryObjectiv, (GLuint, GLenum, GLint*)) \
    X(void, GetQueryObjectui64v, (GLuint, GLenum, GLuint64*))
#define CITY_GL1(X) \
    X(void, Enable, (GLenum)) X(void, Disable, (GLenum)) X(GLboolean, IsEnabled, (GLenum)) X(void, GetIntegerv, (GLenum, GLint*)) X(void, GetFloatv, (GLenum, GLfloat*)) \
    X(void, DepthMask, (GLboolean)) X(void, DepthFunc, (GLenum)) X(void, CullFace, (GLenum)) X(void, FrontFace, (GLenum)) \
    X(void, Viewport, (GLint, GLint, GLsizei, GLsizei)) X(void, PolygonOffset, (GLfloat, GLfloat)) X(GLenum, GetError, ()) \
    X(void, ColorMask, (GLboolean, GLboolean, GLboolean, GLboolean))
struct Gl {
#define X(R, N, A) R(__stdcall* N) A = nullptr;
    CITY_GL(X) CITY_GL1(X)
#undef X
    // Not every card has these (NV_shading_rate_image): paint worked out for two or four points at once, edges as fine as ever.
    void(__stdcall* BindShadingRateImageNV)(GLuint) = nullptr;
    void(__stdcall* ShadingRateImagePaletteNV)(GLuint, GLuint, GLsizei, const GLenum*) = nullptr;
} gl;

constexpr GLenum RATE = 0x9563, SSBO = 0x90D2, UBO = 0x8A11, INDIRECT = 0x8F3F, TRIS = 4, U32 = 0x1405, STATIC = 0x88E4, DYNAMIC = 0x88E8, ARRAY2D = 0x8C1A, TEX3D = 0x806F,
                 TEX2D = 0x0DE1, FBO = 0x8D40, DEPTH = 0x0B71, CULL = 0x0B44, BLEND = 0x0BE2, OFFSET = 0x8037, SCISSOR = 0x0C11, STENCIL = 0x0B90;
constexpr unsigned kMovers = 4096, kBeams = 10;
constexpr size_t kAir = 8192;                    // Rooms in city_rooms_light.inl; empty: nobody can go in anywhere
constexpr float kSkyAt[8] = {0, 512, 1536, 3072, 6144, 10240, 16384, 26624};     // heights of SKYV, kingsmere.py
constexpr float kOver = 40.f * 1024.f;           // how far overhead() reaches
constexpr int kShadowSize = 2048, kPortrait = 128, kFirstTex = 48, kTexUnits = 9;

struct Cmd { uint32_t count, instances, first; int32_t base; uint32_t instance; };
struct FrameBlock {
    float row[3][4], proj[16], cam[4], sun[4], hour[4], mist[4], air[4], wet[4], plane[6][4], light[3][4], casc[3][4], port[4], level[2][4];
    uint32_t count[4];
    float ship[4];
    float body_at[4], body[30][4];           // Lara: her middle round the camera and how far she reaches; 15 capsules
    float year[4], breeze[4], leaf[4], telly[5][4], fog[4], bank[4];
    uint32_t beams[4];
    float beam[2 * kBeams][4];               // the vehicles near by that burn a light
    float over[4];                           // the view from above: its middle x z in the city, one over its width, 1 if it is there
    float shed[2][4];
};
struct Mat { float layer, tiles, rough, metal, r, g, b, flags; };

// SHIP of ocean.py: how many of the last rows of PLAT, PRSM and DOOR are the liner's; first and count of hers in LAMP,
// the first of those under her decks; first and count in WALL; the flags of her things and of her lights.
struct Ship { uint32_t floors, prisms, doors, lamp, lamps, inner, wall, walls, flag, lit; };
struct Deep { float x0, z0, x1, z1, y, low; uint32_t dry, pad; };       // DEEP: a berth dug out, a hold below the water
struct Plat { float a[3], b[3], half, thick; uint32_t surface, pad[3]; };   // PLAT of kingsmere.py
// n: commands of the last gathering; panes: where those with windows begin; at: where the kinds do (walls, things, what moves, trees).
// parts: the same commands again and again, n at a time, each time with other triangles of their meshes: Bare, then by Class.
struct Lists { GLuint cmd = 0, visible = 0, parts = 0; unsigned n = 0, panes = 0, at[5] = {}; };
// What a triangle is painted with decides which program draws it. The solid ones first, then those cut out of a picture.
enum Class { Plain, Windows, Special, Leaves, Signs, Classes, Solid = Classes, Cut, PartLists };
struct Range { uint32_t first = 0, count = 0, at[Classes + 1] = {}; int32_t base = 0; };       // triangles of a mesh, sorted by Class, as the card has them
struct State {
    File file;
    std::wstring path;                           // of the file, its length, and where its corners and triangles begin
    uint64_t length = 0, from[2] = {};
    bool ok = false, textures = false, split = true, asked_whole = false;      // split: depth first and a program for each kind of paint
    double origin[3] = {};
    GLuint vb = 0, ib = 0, vao[4] = {}, frame = 0, facades = 0, things = 0, meshes = 0, cells = 0, tables = 0, mats = 0, lamps = 0, lit = 0,
           work = 0, chunkcmd = 0, reset = 0, movers = 0, hurts = 0, slots = 0, air = 0;
    unsigned moving = 0;
    const Ship* ship = nullptr;
    bool there = true;                       // she can sail: ship()
    bool lit_up = true;
    int deck = 1 << 20;                      // the height her lamps were last chosen for
    std::vector<Plat> plats;                 // stairs and landings by squares of 8 blocks
    std::vector<uint32_t> plat_cell, plat_list;
    Lists view, cast[2];
    GLuint p_spread = 0, p_solid = 0, p_cut = 0, p_wall = 0, p_plain = 0, p_dents = 0, p_windows = 0, p_special = 0, p_leaves = 0, p_settled = 0;
    std::vector<Range> range;                    // two for every mesh: near and far
    GLuint p_cull = 0, p_prefix = 0, p_mesh = 0, p_front = 0, p_smesh = 0, p_sfront = 0, p_bake = 0, p_pane = 0, p_under = 0;
    GLuint sky = 0, shadow = 0, shadow_fb[3] = {}, colour = 0, shape = 0, signs = 0, posters = 0, module[3] = {};
    GLuint query[8] = {}, rate = 0;              // rate: one texel of nought, the picture that says "first of the palette" everywhere
    int asked = 0;
    unsigned meshes_n = 0, cmds = 0, room = 0, facades_n = 0, modules_n = 0;
    std::vector<Cmd> clean;
    std::vector<uint32_t> uses, uses_at, moved;  // the meshes of a chunk's cells and of its things; the movers'
    std::vector<uint8_t> tree, uses_moved;       // by mesh: a street tree; something that has moved
    struct Span { float front, rear; };
    struct Head { float at[3], way[3], length; uint32_t on; };
    std::vector<Span> span;                  // of every prop that is a vehicle or its body: how far it reaches ahead and behind
    std::vector<Head> heads;                 // the vehicles of the last move() that burn a light
    std::vector<Shade> shades;
    GLuint own_lamps[2] = {};                // the town's, while a film has lent it others: lamps()
    std::vector<uint32_t> grid, lent_at;     // which lamps the squares have of their own; where one is lent: guest_lamps()
    std::vector<Lamp> lent;
    size_t lamps_n = 0;
    bool lent_stale = false;
    bool only = false;                       // View.only of this picture
    float casc_at[3][4] = {};
    bool casc_there[3] = {};
    float casc_sun[3] = {};                  // where it stood when they were drawn
    GLuint over = 0, over_fb = 0;            // overhead()
    float over_at[2] = {};
    double over_until = -1;                  // it stays as long as the pools do
    bool over_there = false, over_now = false;
    unsigned long long frames = 0;
    Stats stats;
    bool shares = false;                         // its shadow maps are those of all sets of the film
    float near_ = 0;
    float floor_at = 0;                          // the height the shadow maps look at: the pavement; in a film's set, what lies before the lens
    bool film = false;                           // a set of film_stage.cpp, no town
} two[7];
// Two of them: the town, and the set of a film, which is a small town of its own in the same place. Which one a thread speaks of is its
// own affair (class Backlot): the picture's thread may draw a set while everybody else goes on asking the town.
thread_local State* of_whom = two;
#define st (*of_whom)

// Vehicles are the props with panes that are nobody's door.
void spans() {
    size_t nn = 0, nv = 0, ni = 0, nm = 0;
    const char* s = st.file.get<char>("PNAM", nn);
    const auto* v = st.file.get<Vertex>("VERT", nv);
    const auto* ix = st.file.get<uint32_t>("INDX", ni);
    const auto* m = st.file.get<Mesh>("MESH", nm);
    st.span.assign(st.file.first_chunk - st.file.first_prop, {0, 0});
    size_t k = 0;
    for (size_t at = 0; s && v && ix && m && at < nn && k < st.span.size(); ++k) {
        const std::string name(s + at, strnlen(s + at, nn - at));
        at += name.size() + 1;
        const Mesh& q = m[st.file.first_prop + k];
        const size_t dot = name.find('.');
        if (!(q.flags & 8u) || (dot != std::string::npos && name.compare(dot, std::string::npos, ".body"))) continue;
        for (uint32_t i = q.first[1]; i < q.first[1] + q.count[1] && i < ni; ++i) {
            if (ix[i] + q.base >= nv) continue;
            const float z = v[ix[i] + q.base].p[2] * q.scale;
            st.span[k].front = (std::max)(st.span[k].front, z); st.span[k].rear = (std::min)(st.span[k].rear, z);
        }
    }
}
// Which squares of 8 blocks a stair or a jetty touches.
void plats() {
    size_t n = 0;
    const Plat* p = st.file.get<Plat>("PLAT", n);
    st.plats.assign(p, p + (p ? n : 0));
    std::vector<uint32_t> count(64 * 64 + 1, 0);
    st.plat_list.clear();
    for (int pass = 0; pass < 2; ++pass) {
        for (uint32_t k = 0; k < st.plats.size(); ++k) {
            const Plat& q = st.plats[k];
            const auto lo = [&](int c) { return (std::max)(0, int(((std::min)(q.a[c], q.b[c]) - q.half) / 8192.f)); };
            const auto hi = [&](int c) { return (std::min)(63, int(((std::max)(q.a[c], q.b[c]) + q.half) / 8192.f)); };
            for (int i = lo(0); i <= hi(0); ++i) for (int j = lo(2); j <= hi(2); ++j) {
                uint32_t& c = count[size_t(i) * 64 + j];
                if (pass) st.plat_list[c] = k;
                ++c;
            }
        }
        if (!pass) {
            uint32_t sum = 0;
            for (uint32_t& c : count) { const uint32_t m = c; c = sum; sum += m; }
            st.plat_list.resize(sum);
            st.plat_cell = count;
        }
    }
}

// The triangles of every mesh sorted by the program that draws them.
void sort_triangles(const Mesh* m, size_t nm, const uint32_t* ix, const Vertex* v, const Mat* mats, size_t nt, std::vector<uint32_t>& out) {
    const auto of = [&](size_t mesh, uint32_t mat) {
        const uint32_t flags = mat < nt ? uint32_t(mats[mat].flags) : 0u;
        const bool prop = mesh >= st.file.first_prop && mesh < st.file.first_chunk;
        if ((flags & 1u) && prop) return Leaves;
        if (mat == 4 || mat == 5) return Windows;
        if (mat == 6) return Signs;
        return (flags & ~2u) ? Special : Plain;
    };
    st.range.assign(nm * 2, Range());
    std::vector<uint8_t> kind;
    out.clear();
    for (size_t i = 0; i < nm; ++i)
        for (int lod = 0; lod < 2; ++lod) {
            Range& r = st.range[2 * i + lod];
            if (lod && m[i].first[1] == m[i].first[0] && m[i].count[1] == m[i].count[0]) { r = st.range[2 * i]; continue; }
            r.first = uint32_t(out.size());
            r.base = int32_t(m[i].base);
            r.count = m[i].count[lod] / 3 * 3;
            const uint32_t* const t = ix + m[i].first[lod];
            kind.resize(r.count / 3);
            uint32_t n[Classes] = {};
            for (uint32_t k = 0; k < r.count / 3; ++k) ++n[kind[k] = uint8_t(of(i, v[m[i].base + t[3 * k + 2]].mat))];     // the last corner's number is the triangle's
            r.at[0] = r.first;
            for (int c = 0; c < Classes; ++c) r.at[c + 1] = r.at[c] + n[c] * 3;
            uint32_t to[Classes];
            memcpy(to, r.at, sizeof to);
            out.resize(out.size() + r.count);
            for (uint32_t k = 0; k < r.count / 3; ++k) { memcpy(&out[to[kind[k]]], t + 3 * k, 12); to[kind[k]] += 3; }
        }
}
// The part of a mesh that a list of parts draws.
Cmd part_of(const Range& r, int list, uint32_t instances, uint32_t instance) {
    const uint32_t a = list == Solid ? r.at[0] : list == Cut ? r.at[Leaves] : r.at[list], b = list == Solid ? r.at[Leaves] : list == Cut ? r.at[Classes] : r.at[list + 1];
    return {b - a, instances, a, r.base, instance};
}

GLuint buffer(const void* p, size_t n, GLenum use = STATIC) {
    GLuint b = 0;
    gl.CreateBuffers(1, &b);
    gl.NamedBufferData(b, GLintptr(n ? n : 16), n ? p : nullptr, use);
    return b;
}
Maker<Gl> made(gl, "city");                                  // made.h: handed over first, asked for at the end, and kept
GLuint shader(GLenum kind, std::initializer_list<const char*> parts, const char* name) { return made.shader(kind, parts, name); }
void program(GLuint& to, std::initializer_list<GLuint> parts, const char* name) { to = made.program(parts, name); }
const std::string kOut = std::string("#define VARY out\n") + glsl::vary, kIn = std::string("#define VARY in\n") + glsl::vary;

// One program for every kind of paint, without the depth beforehand: for a card that does not take the small ones, and to compare
// with. It is large and slow to compile, so it is made only when somebody wants it.
bool whole() {
    using namespace glsl;
    if (st.asked_whole) return st.p_mesh && st.p_front;        // once: a card that refuses it refuses it again
    st.asked_whole = true;
    const GLuint mv = shader(0x8B31, {head, kOut.c_str(), mesh_vs}, "city corners"), fv = shader(0x8B31, {head, kOut.c_str(), front_vs}, "city fronts"),
                 mf = shader(0x8B30, {head, kIn.c_str(), surface, cars, mesh_fs}, "city surfaces"), ff = shader(0x8B30, {head, kIn.c_str(), surface, front_fs}, "city far fronts");
    program(st.p_mesh, {mv, mf}, "city surfaces");
    program(st.p_front, {fv, ff}, "city far fronts");
    return made.settle({&st.p_mesh, &st.p_front});
}
void programs() {
    using namespace glsl;
    const char* const cast = "#define SHADOW\n", * const clear = "#define CLEAR\n";
    const GLuint mv = shader(0x8B31, {head, kOut.c_str(), mesh_vs}, "city corners"), fv = shader(0x8B31, {head, kOut.c_str(), front_vs}, "city fronts"),
                 ms = shader(0x8B31, {head, kOut.c_str(), cast, mesh_vs}, "city corners"), fs = shader(0x8B31, {head, kOut.c_str(), cast, front_vs}, "city fronts"),
                 cv = shader(0x8B31, {head, kOut.c_str(), clear, mesh_vs}, "city panes"),
                 so = shader(0x8B30, {head, kIn.c_str(), solid_fs}, "city depth"), cu = shader(0x8B30, {head, kIn.c_str(), cut_fs}, "city depth of leaves"),
                 wa = shader(0x8B30, {head, kIn.c_str(), wall_fs}, "city depth of fronts"),
                 cf = shader(0x8B30, {head, kIn.c_str(), clear, surface, cars, mesh_fs}, "city panes"),
                 sf = shader(0x8B30, {head, kIn.c_str(), shadow_fs}, "city shadows");
    program(st.p_pane, {cv, cf}, "city panes");
    program(st.p_solid, {mv, so}, "city depth");
    program(st.p_cut, {mv, cu}, "city depth of leaves");
    program(st.p_wall, {fv, wa}, "city depth of fronts");
    const auto one = [&](GLuint& to, const char* what, const char* name) {
        program(to, {mv, shader(0x8B30, {head, kIn.c_str(), "#define SETTLED\n", what, surface, cars, mesh_fs}, name)}, name);
    };
    one(st.p_plain, "#define PLAIN\n", "city plain things");
    one(st.p_dents, "#define PLAIN\n#define DENTS\n", "city plain things that move");
    one(st.p_windows, "#define WINDOWS\n", "city windows");
    one(st.p_special, st.film ? "#define SPECIAL\n#define FILM\n" : "#define SPECIAL\n", st.film ? "a set's grounds" : "city special things");
    one(st.p_leaves, "#define LEAVES\n", "city leaves");
    program(st.p_settled, {fv, shader(0x8B30, {head, kIn.c_str(), "#define SETTLED\n", surface, front_fs}, "city far fronts")}, "city far fronts");
    program(st.p_spread, {shader(0x91B9, {"#version 450 core\n", spread}, "city parts")}, "city parts");
    program(st.p_smesh, {ms, sf}, "city shadows");
    program(st.p_sfront, {fs, sf}, "city front shadows");
    program(st.p_cull, {shader(0x91B9, {head, cull}, "city culling")}, "city culling");
    program(st.p_prefix, {shader(0x91B9, {"#version 450 core\n", prefix}, "city lists")}, "city lists");
    program(st.p_bake, {shader(0x8B31, {head, bake_vs}, "city portraits"), shader(0x8B30, {head, bake_fs}, "city portraits")}, "city portraits");
    program(st.p_under, {shader(0x8B31, {head, under_vs}, "city shade under cars"), shader(0x8B30, {head, under_fs}, "city shade under cars")}, "city shade under cars");
}
bool programs_there() {
    made.settle({&st.p_solid, &st.p_cut, &st.p_wall, &st.p_plain, &st.p_dents, &st.p_windows, &st.p_special, &st.p_leaves, &st.p_settled, &st.p_spread,
                 &st.p_pane, &st.p_smesh, &st.p_sfront, &st.p_cull, &st.p_prefix, &st.p_bake, &st.p_under});
    st.split = true;
    for (GLuint p : {st.p_solid, st.p_cut, st.p_wall, st.p_plain, st.p_dents, st.p_windows, st.p_special, st.p_leaves, st.p_settled, st.p_spread}) if (!p) st.split = false;
    if (!st.split) { log("city: a program did not compile on this card (see above): Kingsmere is drawn the old way, with one large program; slower, the same picture"); if (!whole()) return false; }
    return st.p_pane && st.p_smesh && st.p_sfront && st.p_cull && st.p_prefix && st.p_bake;
}

// city.tex: two arrays of BC7 pictures with their mips, then the signs and posters (laras_home/city/textures.py). A film's set may name its
// pictures instead (film_pictures.h): after the head the names of both arrays, the signs and posters, then what it holds itself.
bool pictures(const wchar_t* folder) {
    const std::wstring path = std::wstring(folder) + L"\\city.tex";
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") || !f) return false;
    uint32_t h[8] = {};
    bool ok = fread(h, 4, 8, f) == 8 && (h[0] == 0x58455454 || h[0] == filmpics::kTex) && h[1] >= 64 && h[1] <= 4096 && h[2] >= 1 && h[2] <= 512 && h[3] >= 1 && h[3] <= 13;
    std::vector<uint8_t> data;
    std::vector<filmpics::Row> named(ok && h[0] == filmpics::kTex ? 2 * size_t(h[2]) : 0);
    if (!named.empty()) ok = fread(named.data(), sizeof(filmpics::Row), named.size(), f) == named.size();
    std::string lost;
    auto array = [&](GLuint& t, GLenum format) {
        gl.CreateTextures(ARRAY2D, 1, &t);
        gl.TextureStorage3D(t, GLsizei(h[3]), format, GLsizei(h[1]), GLsizei(h[1]), GLsizei(h[2]));
        if (!named.empty() && ok) {
            const long long back = _ftelli64(f);
            const int kind = format == 0x8E8C;
            const auto here = [&](uint32_t at, uint8_t* to, size_t n) { return !_fseeki64(f, at, SEEK_SET) && fread(to, 1, n, f) == n; };
            ok = filmpics::expand(&named[kind ? h[2] : 0], h[2], h[1], h[3], kind, here, std::wstring(folder) + L"\\..\\..\\pictures", data, lost);
            _fseeki64(f, back, SEEK_SET);
        }
        size_t from = 0;
        for (uint32_t m = 0; m < h[3] && ok; ++m) {
            const GLsizei w = (std::max)(1, int(h[1] >> m)), b = (w + 3) / 4;
            const size_t n = size_t(b) * b * 16 * h[2];
            if (named.empty()) { data.resize(n); ok = fread(data.data(), 1, n, f) == n; }
            if (ok) gl.CompressedTextureSubImage3D(t, GLint(m), 0, 0, 0, w, w, GLsizei(h[2]), format, GLsizei(n), data.data() + from);
            if (!named.empty()) from += n;
        }
        gl.TextureParameteri(t, 0x2801, 0x2703);
        gl.TextureParameteri(t, 0x2800, 0x2601);
        gl.TextureParameterf(t, 0x84FE, 8.f);
    };
    auto sheet = [&](GLuint& t, uint32_t w, uint32_t hh) {
        int mips = 1;
        while ((w >> mips) >= 4 && (hh >> mips) >= 4) ++mips;
        gl.CreateTextures(TEX2D, 1, &t);
        gl.TextureStorage2D(t, mips, 0x8E8D, GLsizei(w), GLsizei(hh));
        for (int m = 0; m < mips && ok; ++m) {
            const GLsizei a = GLsizei(w >> m), b = GLsizei(hh >> m);
            data.resize(size_t((a + 3) / 4) * ((b + 3) / 4) * 16);
            ok = fread(data.data(), 1, data.size(), f) == data.size();
            if (ok) gl.CompressedTextureSubImage2D(t, m, 0, 0, a, b, 0x8E8D, GLsizei(data.size()), data.data());
        }
        gl.TextureParameteri(t, 0x2801, 0x2703);
        gl.TextureParameterf(t, 0x84FE, 8.f);
    };
    if (ok) { array(st.colour, 0x8E8D); array(st.shape, 0x8E8C); sheet(st.signs, h[4], h[5]); sheet(st.posters, h[6], h[7]); }
    fclose(f);
    if (!ok) log("city: city.tex is damaged; plain colours instead");
    if (!lost.empty()) log("film: %ls draws without these pictures, they are not in trr_films\\pictures: %s", folder, lost.c_str());
    return ok;
}

void vertex_array(GLuint& v, GLuint visible) {
    gl.CreateVertexArrays(1, &v);
    gl.VertexArrayVertexBuffer(v, 0, st.vb, 0, sizeof(Vertex));
    gl.VertexArrayElementBuffer(v, st.ib);
    gl.VertexArrayAttribIFormat(v, 0, 4, 0x1402, 0);
    gl.VertexArrayAttribIFormat(v, 1, 4, 0x1401, 8);
    gl.VertexArrayAttribIFormat(v, 2, 2, 0x1403, 12);
    gl.VertexArrayVertexBuffer(v, 1, visible, 0, 4);
    gl.VertexArrayBindingDivisor(v, 1, 1);
    gl.VertexArrayAttribIFormat(v, 3, 1, U32, 0);
    for (GLuint i = 0; i < 4; ++i) {
        gl.EnableVertexArrayAttrib(v, i);
        gl.VertexArrayAttribBinding(v, i, i == 3);
    }
}

void bind_all() {
    const GLuint block[] = {st.frame, st.tables, st.mats, st.air}, b[] = {st.facades, st.things, st.meshes, st.cells};
    for (GLuint i = 0; i < 4; ++i) { gl.BindBufferBase(UBO, 8 + i, block[i]); gl.BindBufferBase(SSBO, 9 + i, b[i]); }
    gl.BindBufferBase(SSBO, 18, st.lamps);
    gl.BindBufferBase(SSBO, 19, st.lit);
    gl.BindBufferBase(SSBO, 20, st.movers);
    gl.BindBufferBase(SSBO, 29, st.hurts);
    gl.BindBufferBase(SSBO, 31, st.air);
}

void portraits() {
    // Every module from the front, once: what the walls beyond the modules' reach are painted with.
    GLuint fb = 0, depth = 0;
    gl.CreateFramebuffers(1, &fb);
    gl.CreateTextures(TEX2D, 1, &depth);
    gl.TextureStorage2D(depth, 1, 0x8CAC, kPortrait, kPortrait);
    for (GLuint& t : st.module) {
        gl.CreateTextures(ARRAY2D, 1, &t);
        gl.TextureStorage3D(t, 8, 0x8058, kPortrait, kPortrait, GLsizei(st.modules_n));
        gl.TextureParameteri(t, 0x2801, 0x2703);
        gl.TextureParameteri(t, 0x2802, 0x812F);
        gl.TextureParameteri(t, 0x2803, 0x812F);
    }
    const GLenum to[] = {0x8CE0, 0x8CE1, 0x8CE2};
    gl.NamedFramebufferDrawBuffers(fb, 3, to);
    gl.NamedFramebufferTexture(fb, 0x8D00, depth, 0);
    gl.UseProgram(st.p_bake);
    gl.BindVertexArray(st.vao[0]);
    gl.Viewport(0, 0, kPortrait, kPortrait);
    gl.Enable(DEPTH);
    gl.Disable(CULL);
    gl.Disable(BLEND);
    gl.DepthMask(1);
    gl.DepthFunc(0x0203);
    const GLuint ind = buffer(nullptr, sizeof(Cmd), DYNAMIC);
    gl.BindBuffer(INDIRECT, ind);
    if (st.textures) gl.BindTextureUnit(kFirstTex, st.colour);
    const GLint which = gl.GetUniformLocation(st.p_bake, "uModule");
    for (unsigned i = 0; i < st.modules_n; ++i) {
        for (int k = 0; k < 3; ++k) gl.NamedFramebufferTextureLayer(fb, to[k], st.module[k], 0, GLint(i));
        if (!i && gl.CheckNamedFramebufferStatus(fb, FBO) != 0x8CD5) { log("city: no framebuffer for the portraits"); break; }
        gl.BindFramebuffer(FBO, fb);
        const float zero[4] = {}, flat[4] = {.5f, .5f, 1.f, 1.f}, one = 1.f;
        gl.ClearNamedFramebufferfv(fb, 0x1800, 0, zero);
        gl.ClearNamedFramebufferfv(fb, 0x1800, 1, flat);
        gl.ClearNamedFramebufferfv(fb, 0x1800, 2, zero);
        gl.ClearNamedFramebufferfv(fb, 0x1801, 0, &one);
        gl.ProgramUniform1i(st.p_bake, which, GLint(i));
        const Cmd c = {st.range[2 * i].count, 1, st.range[2 * i].first, st.range[2 * i].base, 0};
        gl.NamedBufferSubData(ind, 0, sizeof c, &c);
        gl.MultiDrawElementsIndirect(TRIS, U32, nullptr, 1, sizeof(Cmd));
    }
    for (GLuint t : st.module) gl.GenerateTextureMipmap(t);
    gl.DeleteBuffers(1, &ind);
    gl.DeleteTextures(1, &depth);
    gl.DeleteFramebuffers(1, &fb);
}

constexpr size_t kLent = 2;                      // rows behind the file's own: guest_lamps()
// beyond: a lamp that stands outside the squares is written into the nearest of them, for there the shader looks for whoever stands outside.
void light_squares(const Lamp* l, size_t n, bool own = false, bool beyond = false) {
    constexpr int side = 64;
    constexpr float cell = 8 * 1024.f;
    const auto in = [&](int c) { return beyond ? (std::max)(0, (std::min)(side - 1, c)) : c; };
    const auto near_ = [&](float a) { return beyond ? (std::max)(0.f, (std::min)(side * cell, a)) : a; };
    std::vector<uint32_t> grid(size_t(side) * side * 8, 0xFFFFFFFFu);
    std::vector<float> dist(grid.size(), 1e30f);
    for (size_t i = 0; i < n; ++i) {
        const int x0 = in(int((l[i].x - l[i].reach) / cell)), x1 = in(int((l[i].x + l[i].reach) / cell));
        const int z0 = in(int((l[i].z - l[i].reach) / cell)), z1 = in(int((l[i].z + l[i].reach) / cell));
        for (int x = (std::max)(0, x0); x <= (std::min)(side - 1, x1); ++x)
            for (int z = (std::max)(0, z0); z <= (std::min)(side - 1, z1); ++z) {
                const float dx = (x + .5f) * cell - near_(l[i].x), dz = (z + .5f) * cell - near_(l[i].z), d = (dx * dx + dz * dz) / (l[i].reach * l[i].reach);
                const size_t at = (size_t(x) * side + z) * 8;
                int k = 7;
                if (dist[at + 7] <= d) continue;
                while (k > 0 && dist[at + k - 1] > d) { dist[at + k] = dist[at + k - 1]; grid[at + k] = grid[at + k - 1]; --k; }
                dist[at + k] = d;
                grid[at + k] = uint32_t(i);
            }
    }
    std::vector<Lamp> rows(n + kLent);
    if (n) memcpy(rows.data(), l, n * sizeof(Lamp));
    st.lamps = buffer(rows.data(), rows.size() * sizeof(Lamp), DYNAMIC);
    st.lit = buffer(grid.data(), grid.size() * 4, DYNAMIC);
    if (own) { st.grid.swap(grid); st.lamps_n = n; st.lent.clear(); st.lent_at.clear(); }
}
// Decks lie over one another, a square holds eight lamps: round the liner they are chosen again on every deck.
void ship_lamps(float y) {
    const int deck = int(floorf(y / 600.f));
    if (!st.ship || deck == st.deck) return;
    st.deck = deck;
    size_t n = 0;
    const auto* l = st.file.get<Lamp>("LAMP", n);
    const Ship& s = *st.ship;
    if (!l || !s.lamps || size_t(s.lamp) + s.lamps > n) return;
    constexpr float cell = 8 * 1024.f, metre = 434.f;
    float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
    for (uint32_t i = s.lamp; i < s.lamp + s.lamps; ++i)
        for (int k = 0; k < 2; ++k) {
            const float c = k ? l[i].z : l[i].x;
            lo[k] = (std::min)(lo[k], c - l[i].reach);
            hi[k] = (std::max)(hi[k], c + l[i].reach);
        }
    const auto clip = [&](float v) { return (std::min)((std::max)(int(v / cell), 0), 63); };
    std::vector<uint32_t> near_by;
    for (size_t i = 0; i < n; ++i) {
        const bool hers = i >= s.lamp && i < size_t(s.lamp) + s.lamps, under = hers && i >= s.inner;
        if (hers && !(st.there && st.lit_up)) continue;
        if (under && fabsf(l[i].y - y) > (l[i].y < kWater ? 10.f : 3.f) * metre) continue;
        const float x = l[i].x, z = l[i].z, reach = l[i].reach;
        if (x + reach > lo[0] && x - reach < hi[0] && z + reach > lo[1] && z - reach < hi[1])
            near_by.push_back(uint32_t(i));
    }
    for (int x = clip(lo[0]); x <= clip(hi[0]); ++x)
        for (int z = clip(lo[1]); z <= clip(hi[1]); ++z) {
            uint32_t best[8];
            float dist[8];
            std::fill(best, best + 8, 0xFFFFFFFFu);
            std::fill(dist, dist + 8, 1e30f);
            for (uint32_t i : near_by) {
                const float ex = (x + .5f) * cell - l[i].x, ez = (z + .5f) * cell - l[i].z;
                const float dx = (std::max)(fabsf(ex) - cell / 2, 0.f), dz = (std::max)(fabsf(ez) - cell / 2, 0.f);
                const float r2 = l[i].reach * l[i].reach;
                const float d = (ex * ex + ez * ez) / r2 * (i >= s.inner && i < s.lamp + s.lamps ? .3f : 1.f);
                if (dx * dx + dz * dz > r2 || d >= dist[7]) continue;
                int k = 7;
                while (k > 0 && dist[k - 1] > d) { dist[k] = dist[k - 1]; best[k] = best[k - 1]; --k; }
                dist[k] = d;
                best[k] = i;
            }
            gl.NamedBufferSubData(st.lit, GLintptr(size_t(x) * 64 + z) * 32, 32, best);
            if (st.grid.size() >= 64 * 64 * 8) { memcpy(&st.grid[(size_t(x) * 64 + z) * 8], best, 32); st.lent_stale = true; }
        }
}

// The game's own state around our passes: we ask once a frame and put back what we touch.
struct Keep {
    GLint program, vao, fb, view[4], indirect, func, side, front, mix[4], paint[4];
    GLboolean depth, cull, blend, offset, scissor, stencil;
    GLint mask;
    GLfloat push[2];                             // the game has a polygon offset of its own
    Keep() {
        gl.GetFloatv(0x8038, push); gl.GetFloatv(0x2A00, push + 1);
        gl.GetIntegerv(0x8B8D, &program);
        gl.GetIntegerv(0x85B5, &vao);
        gl.GetIntegerv(0x8CA6, &fb);
        gl.GetIntegerv(0x0BA2, view);
        gl.GetIntegerv(0x8F43, &indirect);
        gl.GetIntegerv(0x0B74, &func);
        gl.GetIntegerv(0x0B45, &side);
        gl.GetIntegerv(0x0B46, &front);
        gl.GetIntegerv(0x0B72, &mask);
        gl.GetIntegerv(0x0C23, paint);
        for (int i = 0; i < 4; ++i) gl.GetIntegerv(GLenum(i < 2 ? 0x80C9 - i : 0x80CD - i), &mix[i]);
        depth = gl.IsEnabled(DEPTH); cull = gl.IsEnabled(CULL); blend = gl.IsEnabled(BLEND); offset = gl.IsEnabled(OFFSET);
        scissor = gl.IsEnabled(SCISSOR); stencil = gl.IsEnabled(STENCIL);
    }
    static void set(GLenum what, GLboolean on) { on ? gl.Enable(what) : gl.Disable(what); }
    ~Keep() {
        gl.UseProgram(GLuint(program));
        gl.BindVertexArray(GLuint(vao));
        gl.BindFramebuffer(FBO, GLuint(fb));
        gl.Viewport(view[0], view[1], view[2], view[3]);
        gl.BindBuffer(INDIRECT, GLuint(indirect));
        gl.DepthFunc(GLenum(func));
        gl.CullFace(GLenum(side));
        gl.FrontFace(GLenum(front));
        gl.PolygonOffset(push[0], push[1]);
        gl.DepthMask(GLboolean(mask));
        gl.ColorMask(GLboolean(paint[0]), GLboolean(paint[1]), GLboolean(paint[2]), GLboolean(paint[3]));
        gl.BlendFuncSeparate(GLenum(mix[0]), GLenum(mix[1]), GLenum(mix[2]), GLenum(mix[3]));
        set(DEPTH, depth); set(CULL, cull); set(BLEND, blend); set(OFFSET, offset); set(SCISSOR, scissor); set(STENCIL, stencil);
    }
};

Also& also() { static Also f = nullptr; return f; }        // who else throws a shadow: also_cast()
struct Planes { float p[6][4]; };
bool hidden(const Planes& q, const float* c, float r) {
    for (const auto& p : q.p) if (p[0] * c[0] + p[1] * c[1] + p[2] * c[2] + p[3] < -r) return true;
    return false;
}

// Names the chunks of a view, lets the card make the lists for it. cam: the camera in the city.
void gather(Lists& to, const Planes& q, const double* cam, const float* eye, const float* rule, bool cells,
            float far_things, unsigned* chunks, bool movers = true) {
    size_t nc = 0;
    const auto* c = st.file.get<Chunk>("CHNK", nc);
    if (st.only) nc = 0;
    static std::vector<uint32_t> work;
    work.clear();
    // Commands only for meshes that can turn up: the card walks the whole list one by one.
    static std::vector<uint32_t> slot, used, which;
    static std::vector<Cmd> cmds;
    slot.assign(st.clean.size() / 2, 0);
    used.clear();
    which.clear();
    cmds.clear();
    auto use = [&](const uint32_t* a, const uint32_t* b) {
        for (; a < b; ++a) if (!slot[*a]) { slot[*a] = 1; used.push_back(*a); }
    };
    const uint32_t* const u = st.uses.data();
    auto add = [&](const uint32_t* span, uint32_t kind) {
        for (uint32_t a = 0; a < span[1]; a += 64) { work.push_back(span[0] + a); work.push_back((std::min)(64u, span[1] - a) | kind); }
    };
    for (size_t i = 0; i < nc; ++i) {
        const float p[3] = {float(c[i].c[0] - cam[0]), float(c[i].c[1] - cam[1]), float(c[i].c[2] - cam[2])};
        const float r = c[i].r + (std::max)(6000.f, float(c[i].pad));    // pad: how far its things stick out
        if (hidden(q, p, r)) continue;
        const float dx = p[0] - eye[0], dz = p[2] - eye[2], d = sqrtf(dx * dx + dz * dz) - 24000.f;
        if (cells && d < rule[0]) { add(c[i].cells, 1u << 31); use(u + st.uses_at[2 * i], u + st.uses_at[2 * i + 1]); }
        if (d < far_things) { add(c[i].things, 0); use(u + st.uses_at[2 * i + 1], u + st.uses_at[2 * i + 2]); }
        if (chunks) ++*chunks;
    }
    if (st.moving && movers && far_things > 0) {
        const uint32_t all[2] = {0, st.moving};
        add(all, 1u << 30);
        use(st.moved.data(), st.moved.data() + st.moved.size());
    }
    size_t nm = 0;
    const auto* m = st.file.get<Mesh>("MESH", nm);
    // Walls first, for they hide the most; leaves after everything solid; meshes with windows one sees through last.
    const auto kind = [&](uint32_t id) {
        return m[id].flags >> 3 & 1u ? 4 : st.tree[id] ? 3 : id < st.modules_n ? 0 : st.uses_moved[id] ? 2 : 1;
    };
    for (int k = 0; k < 5; ++k) {
        to.at[k] = unsigned(cmds.size());
        for (uint32_t id : used) {
            if (kind(id) != k) continue;
            slot[id] = uint32_t(cmds.size() / 2 + 1);
            which.push_back(id);
            for (int near_ = 0; near_ < 2; ++near_) cmds.push_back(st.clean[2 * id + near_]);
        }
    }
    to.panes = to.at[4];
    to.n = work.empty() ? 0 : unsigned(cmds.size());
    if (!to.n) return;
    gl.NamedBufferSubData(to.cmd, 0, GLintptr(cmds.size() * sizeof(Cmd)), cmds.data());
    gl.NamedBufferData(st.slots, GLintptr(slot.size() * 4), slot.data(), DYNAMIC);
    gl.BindBufferBase(SSBO, 21, st.slots);
    gl.NamedBufferData(st.work, GLintptr(work.size() * 4), work.data(), DYNAMIC);
    gl.BindBufferBase(SSBO, 14, to.cmd);
    gl.BindBufferBase(SSBO, 15, to.visible);
    gl.BindBufferBase(SSBO, 16, st.work);
    gl.ProgramUniform4fv(st.p_cull, 1, 6, q.p[0]);
    gl.ProgramUniform4fv(st.p_cull, 7, 1, rule);
    gl.ProgramUniform4fv(st.p_cull, 8, 1, eye);
    const GLuint groups = GLuint(work.size() / 2);
    for (int pass = 0; pass < 2; ++pass) {
        gl.ProgramUniform1i(st.p_cull, 0, pass);
        gl.UseProgram(st.p_cull);
        for (GLuint at = 0; at < groups; at += 65535) gl.DispatchCompute((std::min)(65535u, groups - at), 1, 1);
        gl.MemoryBarrier(0x2000);
        if (pass) break;
        gl.ProgramUniform2ui(st.p_prefix, 0, to.n, st.room);
        gl.ProgramUniform1ui(st.p_prefix, 1, 0);
        gl.UseProgram(st.p_prefix);
        gl.DispatchCompute(1, 1, 1);
        gl.MemoryBarrier(0x2000);
    }
    if (!to.parts || !st.split) return;
    static std::vector<Cmd> parts;
    parts.clear();
    for (int list = 0; list < PartLists; ++list)
        for (size_t i = 0; i < cmds.size(); ++i) parts.push_back(part_of(st.range[which[i / 2] * 2 + i % 2], list, 0, 0));
    gl.NamedBufferData(to.parts, GLintptr(parts.size() * sizeof(Cmd)), parts.data(), DYNAMIC);
    gl.BindBufferBase(SSBO, 15, to.parts);
    gl.ProgramUniform2ui(st.p_spread, 0, to.n, PartLists);
    gl.UseProgram(st.p_spread);
    gl.DispatchCompute(GLuint(parts.size() + 63) / 64, 1, 1);
}
void draw_lists(const Lists& l, int vao) {
    gl.BindVertexArray(st.vao[vao]);
    gl.BindBuffer(INDIRECT, l.cmd);
    if (l.n) gl.MultiDrawElementsIndirect(TRIS, U32, nullptr, GLsizei(l.n), sizeof(Cmd));
}
// Of a list of parts: the kinds from..to of at.
void draw_parts(const Lists& l, int list, int from, int to) {
    const unsigned a = l.at[from], b = to < 5 ? l.at[to] : l.n;
    if (l.n && b > a)
        gl.MultiDrawElementsIndirect(TRIS, U32, reinterpret_cast<const void*>((size_t(list) * l.n + a) * sizeof(Cmd)), GLsizei(b - a), sizeof(Cmd));
}

void cross3(const float* a, const float* b, float* o) {
    o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0];
}
void unit3(float* v) {
    const float l = 1.f / sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    for (int i = 0; i < 3; ++i) v[i] *= l;
}
} // namespace

namespace {
bool functions(Loader load) {
    bool all = true;
#define X(R, N, A) gl.N = reinterpret_cast<decltype(gl.N)>(load("gl" #N)); all = all && gl.N;
    CITY_GL(X) CITY_GL1(X)
#undef X
    // Not a second time while the driver is at work: once (first start, a busy processor) the very next call then waited 6 s for it.
    if (!g_side_by_side)
        if (const auto threads = reinterpret_cast<void(__stdcall*)(GLuint)>(load("glMaxShaderCompilerThreadsKHR"))) { threads(0xFFFFFFFFu); g_side_by_side = true; }
    g_once.open(load);
    return all;
}
}
int ahead(Loader load) {
    if (!st.p_pane) {
        if (!functions(load)) return 0;
        st.film = of_whom != two;
        made.later = true;
        programs();
        made.later = false;
        made.handed();
    }
    return made.next();
}
bool side_by_side() { return g_side_by_side; }
void side_by_side_already() { g_side_by_side = true; }

namespace {
struct { GLuint map = 0, fb[3] = {}; int n = 0; const State* of = nullptr; } shared;
bool shares() { return of_whom != two && of_whom != two + 2; }           // (the town has its own, and what stands beside it in the live level)
}
bool open(const wchar_t* folder, Loader load, std::string& why) {
    close();
    st.film = of_whom != two;
    if (!functions(load)) { why = "needs OpenGL 4.5"; return false; }
    GLint blocks = 0;
    gl.GetIntegerv(0x90D6, &blocks);
    if (blocks < 6) { why = "too few storage blocks"; return false; }
    if (!st.file.load((std::wstring(folder) + L"\\city.trc").c_str(), why)) return false;
    programs();                                                // they are made while the rest is read
    const auto& f = st.file;
    size_t n = 0, nm = 0, nc = 0, ng = 0;
    spans();                                                    // as long as the corners are here
    const auto* v = f.get<Vertex>("VERT", n);
    st.vb = buffer(v, n * sizeof(Vertex));
    const auto* ix = f.get<uint32_t>("INDX", n);
    const Mesh* m = f.get<Mesh>("MESH", nm);
    {
        size_t nt = 0;
        const auto* mt = f.get<Mat>("MTAB", nt);
        std::vector<uint32_t> sorted;
        sort_triangles(m, nm, ix, v, mt, nt, sorted);
        st.ib = buffer(sorted.data(), sorted.size() * 4);
    }
    for (int i = 0; i < 2; ++i) {                              // a hundred megabytes that only the card asks for; shape() knows where they were
        size_t bytes = 0;
        const uint8_t* const at = f.get<uint8_t>(i ? "INDX" : "VERT", bytes);
        st.from[i] = uint64_t(at - f.raw.data());
    }
    st.path = std::wstring(folder) + L"\\city.trc";
    st.length = f.raw.size();
    shed(st.file.raw, 32, st.file.count, {"VERT", "INDX"});
    m = f.get<Mesh>("MESH", nm);
    {   // the street trees are told apart: they lose their leaves
        std::vector<Mesh> own(m, m + nm);
        st.tree.assign(nm, 0);
        st.uses_moved.assign(nm, 0);
        size_t np = 0;
        const char* s = f.get<char>("PNAM", np);
        unsigned k = f.first_prop;
        for (size_t at = 0; s && at < np && k < nm; ++k) {
            const size_t l = strnlen(s + at, np - at);
            if (l == 6 && !memcmp(s + at, "tree_", 5)) { own[k].flags |= 0x10000u; st.tree[k] = 1; }
            at += l + 1;
        }
        st.meshes = buffer(own.data(), nm * sizeof(Mesh));
    }
    st.meshes_n = unsigned(nm);
    st.modules_n = f.first_prop;
    const auto* fr = f.get<Facade>("FACD", n);
    st.facades = buffer(fr, n * sizeof(Facade));
    st.facades_n = unsigned(n);
    const auto* th = f.get<Thing>("THNG", n);
    st.things = buffer(th, n * sizeof(Thing));
    const size_t things = n;
    const auto* g = f.get<uint16_t>("GRID", ng);
    const auto* own = f.get<uint32_t>("CELL", ng);
    f.get<uint16_t>("GRID", ng);
    std::vector<uint32_t> cells(ng * 2);
    for (size_t i = 0; i < ng; ++i) { cells[2 * i] = g[i]; cells[2 * i + 1] = own[i]; }
    st.cells = buffer(cells.data(), cells.size() * 4);
    const auto* ch = f.get<Chunk>("CHNK", nc);

    // Tables: sizes of the modules, and the numbers the shaders need to know by name.
    size_t nt = 0, ns = 0;
    const auto* mt = f.get<Mat>("MTAB", nt);
    const auto* key = f.get<float>("KEYS", ns);
    size_t nz = 0;
    const auto* sz = f.get<float>("MODS", nz);
    if (!mt || !key || ns < 8 || nz < st.modules_n * 2 || st.modules_n < 7) { why = "no tables"; close(); return false; }
    if (st.modules_n > 255 || nt > 256) { why = "too many kinds"; close(); return false; }
    std::vector<float> table(4 + 255 * 4);                     // a uniform block has to be there to its end
    table[0] = key[0]; table[1] = float(f.size / f.chunk); table[2] = float(f.chunk) * 1024.f; table[3] = float(f.middle);
    for (unsigned i = 0; i < st.modules_n; ++i) { table[4 + 4 * i] = sz[2 * i]; table[5 + 4 * i] = sz[2 * i + 1]; }
    table[4 + 2] = key[1]; table[4 + 3] = key[2]; table[8 + 2] = key[3]; table[12 + 2] = key[4]; table[16 + 2] = key[5]; table[24 + 2] = key[6];
    table[28 + 2] = key[7] > 0 ? key[7] : 1e6f;                 // files from before the cars have no such glass
    table[32 + 2] = ns > 8 ? key[8] : 1e6f;                     // nor these the nets and church windows
    st.tables = buffer(table.data(), table.size() * 4);
    std::vector<Mat> mats(256);
    memcpy(mats.data(), mt, nt * sizeof(Mat));
    st.mats = buffer(mats.data(), mats.size() * sizeof(Mat));
    size_t nl = 0;
    const auto* lamps = f.get<Lamp>("LAMP", nl);
    light_squares(lamps, lamps ? nl : 0, true);

    size_t ships = 0;
    st.ship = f.get<Ship>("SHIP", ships);
    st.there = st.lit_up = true;
    st.deck = 1 << 20;
    st.uses_at.assign(1, 0);
    for (size_t i = 0; i < nc; ++i)
        for (int part = 0; part < 2; ++part) {
            const size_t from = st.uses.size();
            const uint32_t* span = part ? ch[i].things : ch[i].cells;
            for (uint32_t k = span[0]; k < span[0] + span[1]; ++k) {
                const uint32_t mesh = part ? th[k].mesh : g[k];
                if (part || mesh != 0xFFFF) st.uses.push_back(mesh);
            }
            std::sort(st.uses.begin() + ptrdiff_t(from), st.uses.end());
            st.uses.erase(std::unique(st.uses.begin() + ptrdiff_t(from), st.uses.end()), st.uses.end());
            st.uses_at.push_back(uint32_t(st.uses.size()));
        }
    st.cmds = f.first_chunk * 2;
    st.room = unsigned(things + ng + kMovers + 64);
    st.clean.resize(st.cmds);
    for (unsigned i = 0; i < f.first_chunk; ++i)
        for (int k = 0; k < 2; ++k) st.clean[2 * i + k] = {st.range[2 * i + k].count, 0, st.range[2 * i + k].first, st.range[2 * i + k].base, 0};
    for (Lists* l : {&st.view, &st.cast[0], &st.cast[1]}) {
        l->cmd = buffer(st.clean.data(), st.clean.size() * sizeof(Cmd), DYNAMIC);
        l->visible = buffer(nullptr, 0);
        gl.NamedBufferData(l->visible, GLintptr(st.room) * 4, nullptr, 0x88EA);
    }
    st.view.parts = buffer(nullptr, 16, DYNAMIC);
    vertex_array(st.vao[0], st.view.visible);
    vertex_array(st.vao[1], st.cast[0].visible);
    std::vector<uint32_t> ids(nc);
    for (size_t i = 0; i < nc; ++i) ids[i] = 0x40000000u | uint32_t(i);
    st.reset = buffer(ids.data(), ids.size() * 4);
    vertex_array(st.vao[2], st.reset);
    vertex_array(st.vao[3], st.cast[1].visible);
    st.work = buffer(nullptr, 16, DYNAMIC);
    st.slots = buffer(nullptr, 16, DYNAMIC);
    st.movers = buffer(nullptr, kMovers * 48, DYNAMIC);
    st.air = buffer(std::vector<uint8_t>(kAir).data(), kAir, DYNAMIC);
    st.hurts = buffer(nullptr, kHurtRows * sizeof(HurtRow), DYNAMIC);
    plats();
    st.chunkcmd = buffer(nullptr, nc * PartLists * sizeof(Cmd), DYNAMIC);
    st.frame = buffer(nullptr, sizeof(FrameBlock), DYNAMIC);

    size_t nv = 0;
    const auto* vol = f.get<uint8_t>("SKYV", nv);
    const GLsizei half = GLsizei(f.size / 2);
    if (vol && nv == size_t(half) * half * 8) {
        gl.CreateTextures(TEX3D, 1, &st.sky);
        gl.TextureStorage3D(st.sky, 1, 0x8229, half, half, 8);
        gl.TextureSubImage3D(st.sky, 0, 0, 0, 0, half, half, 8, 0x1903, 0x1401, vol);
        gl.TextureParameteri(st.sky, 0x2801, 0x2601);
        for (GLenum e : {0x2802u, 0x2803u, 0x8072u}) gl.TextureParameteri(st.sky, e, 0x812F);
    }
    // Only one set of a film is drawn at a time: they share one trio of maps (48 MB), drawn anew when another stage begins.
    if (shares() && shared.n) { st.shadow = shared.map; memcpy(st.shadow_fb, shared.fb, sizeof shared.fb); }
    else {
        gl.CreateTextures(ARRAY2D, 1, &st.shadow);
        gl.TextureStorage3D(st.shadow, 1, 0x8CAC, kShadowSize, kShadowSize, 3);
        gl.TextureParameteri(st.shadow, 0x884C, 0x884E);
        gl.TextureParameteri(st.shadow, 0x2801, 0x2601);
        for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(st.shadow, e, 0x812F);
        gl.CreateFramebuffers(3, st.shadow_fb);
        for (int i = 0; i < 3; ++i) {
            gl.NamedFramebufferTextureLayer(st.shadow_fb[i], 0x8D00, st.shadow, 0, i);
            gl.NamedFramebufferDrawBuffer(st.shadow_fb[i], 0);
        }
    }
    if (shares()) { shared.map = st.shadow; memcpy(shared.fb, st.shadow_fb, sizeof shared.fb); ++shared.n; st.shares = true; }
    if (!st.film) {                                             // a set has none, and leaves the town's where it is
        gl.CreateTextures(TEX2D, 1, &st.over);
        gl.TextureStorage2D(st.over, 1, 0x8CAC, kShadowSize, kShadowSize);
        gl.TextureParameteri(st.over, 0x2801, 0x2600);
        gl.TextureParameteri(st.over, 0x2800, 0x2600);
        for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(st.over, e, 0x812F);
        gl.CreateFramebuffers(1, &st.over_fb);
        gl.NamedFramebufferTexture(st.over_fb, 0x8D00, st.over, 0);
        gl.NamedFramebufferDrawBuffer(st.over_fb, 0);
    }
    gl.GenQueries(8, st.query);
    gl.BindShadingRateImageNV = reinterpret_cast<decltype(gl.BindShadingRateImageNV)>(load("glBindShadingRateImageNV"));
    gl.ShadingRateImagePaletteNV = reinterpret_cast<decltype(gl.ShadingRateImagePaletteNV)>(load("glShadingRateImagePaletteNV"));
    if (gl.BindShadingRateImageNV && gl.ShadingRateImagePaletteNV) {
        for (int e = 0; e < 16 && gl.GetError(); ++e) {}
        GLint wide = 0;
        gl.GetIntegerv(0x955C, &wide);                         // the loader gives an address for names this card does not have, too
        if (!gl.GetError() && wide > 0) {
            const uint8_t none[4] = {};
            gl.CreateTextures(TEX2D, 1, &st.rate);
            gl.TextureStorage2D(st.rate, 1, 0x8232 /* R8UI */, 1, 1);
            gl.TextureSubImage2D(st.rate, 0, 0, 0, 1, 1, 0x8D94, 0x1401, none);
            if (gl.GetError()) { gl.DeleteTextures(1, &st.rate); st.rate = 0; }
        }
        for (int e = 0; e < 16 && gl.GetError(); ++e) {}
    }
    st.textures = pictures(folder);
    if (!programs_there()) { why = "shaders"; close(); return false; }
    {
        Keep keep;
        FrameBlock b = {};
        b.count[3] = st.textures;
        gl.NamedBufferSubData(st.frame, 0, sizeof b, &b);
        bind_all();
        portraits();
    }
    for (int e = 0; e < 16 && gl.GetError(); ++e) {}
    st.ok = true;
    log("city: %u fronts, %zu cells, %zu props, %zu meshes, %zu lamps%s; paint for several points at once: %s", st.facades_n, ng, things, nm, nl, st.textures ? "" : ", no pictures",
        st.rate ? "this card can" : "not on this card");
    return true;
}

bool ready() { return st.ok; }
Backlot::Backlot(int which) : was(int(of_whom - two)) { of_whom = two + (which >= 1 && which < int(sizeof two / sizeof *two) ? which : 0); }
Backlot::~Backlot() { of_whom = two + was; }
void look_at(float height, float near_) { st.floor_at = height; st.near_ = near_; }
void move(const Moving* list, unsigned n) {
    if (!st.ok) return;
    struct Row { float p[4], q[4]; uint32_t mesh, tint, seed, flags; };
    static_assert(sizeof(Row) == 48, "Moving in city_shaders.h");
    static std::vector<Row> rows;
    rows.clear();
    st.moved.clear();
    st.heads.clear();
    for (unsigned i = 0; i < n && rows.size() < kMovers; ++i) {
        const Moving& m = list[i];
        const uint32_t k = m.mesh + st.file.first_prop;
        if (k < st.file.first_prop || k >= st.file.first_chunk) continue;
        if (std::find(st.moved.begin(), st.moved.end(), k) == st.moved.end()) st.moved.push_back(k);
        st.uses_moved[k] = 1;
        rows.push_back({{m.p[0], m.p[1], m.p[2], m.scale}, {m.q[0], m.q[1], m.q[2], m.q[3]}, k, m.tint, m.seed, m.flags});
        if (!(m.flags & 35u) || m.mesh >= st.span.size() || st.span[m.mesh].front <= 0) continue;
        const float x = m.q[0], y = m.q[1], z = m.q[2], w = m.q[3];
        const float way[3] = {-2 * (x * z + w * y), -2 * (y * z - w * x), -(1 - 2 * (x * x + y * y))}, nose = st.span[m.mesh].front;
        st.heads.push_back({{m.p[0] + way[0] * nose, m.p[1] + way[1] * nose + 280, m.p[2] + way[2] * nose}, {way[0], way[1], way[2]}, nose - st.span[m.mesh].rear, m.flags & 35u});
    }
    st.moving = unsigned(rows.size());
    if (st.moving) gl.NamedBufferSubData(st.movers, 0, GLintptr(rows.size() * sizeof(Row)), rows.data());
    unsigned worn = 0;
    const HurtRow* const hurt = hurt_rows(worn);
    if (worn) gl.NamedBufferSubData(st.hurts, 0, GLintptr(worn * sizeof(HurtRow)), hurt);
}
void hide(unsigned thing, bool on) {
    size_t n = 0;
    const auto* t = st.ok ? st.file.get<Thing>("THNG", n) : nullptr;
    if (!t || thing >= n) return;
    const float reach = on ? 0.f : t[thing].reach;
    gl.NamedBufferSubData(st.things, GLintptr(size_t(thing) * sizeof(Thing) + offsetof(Thing, reach)), 4, &reach);
}
void open_cell(unsigned cell, bool on) {
    size_t n = 0;
    const auto* g = st.ok ? st.file.get<uint16_t>("GRID", n) : nullptr;
    if (!g || cell >= n) return;
    const uint32_t v = g[cell] | (on ? 0x10000u : 0u);
    gl.NamedBufferSubData(st.cells, GLintptr(size_t(cell) * 8), 4, &v);
}
void (*among)(const View&) = nullptr;
void air(const void* rooms, size_t bytes) { if (st.ok && bytes <= kAir) gl.NamedBufferSubData(st.air, 0, GLintptr(bytes), rooms); }
const File* file() { return st.ok ? &st.file : nullptr; }
namespace { std::mutex dyes_gate; std::unordered_map<unsigned, std::pair<uint32_t, uint32_t>> dyes; }
void dye(unsigned row, uint32_t tint, uint32_t seed) {
    const std::lock_guard<std::mutex> hold(dyes_gate);
    dyes[row] = {tint, seed};
}
void ship(bool there, bool lit) {
    if (!st.ok || !st.ship) return;
    st.there = there;
    st.lit_up = lit;
    st.deck = 1 << 20;
    size_t n = 0;
    const auto* t = st.file.get<Thing>("THNG", n);
    for (size_t i = 0; i < n; ++i)
        if (t[i].flags & st.ship->flag) hide(unsigned(i), !there || (!lit && (t[i].flags & st.ship->lit)));
}
bool ship_there() { return st.ok && st.ship && st.there; }
float sky_over(float x, float y, float z) {
    size_t n = 0;
    const auto* v = st.ok ? st.file.get<uint8_t>("SKYV", n) : nullptr;
    const int half = int(st.file.size / 2);
    if (!v || n != size_t(half) * half * 8) return 1;
    const float up = (std::max)(0.f, float(st.origin[1]) - y), a = (x - float(st.origin[0])) / 2048.f - .5f, b = (z - float(st.origin[2])) / 2048.f - .5f;
    float k = 0;
    for (int i = 1; i < 8; ++i) if (up >= kSkyAt[i - 1]) k = float(i - 1) + (std::min)(1.f, (up - kSkyAt[i - 1]) / (kSkyAt[i] - kSkyAt[i - 1]));
    const auto at = [&](int i, int j, int l) {
        i = (std::min)(half - 1, (std::max)(0, i)); j = (std::min)(half - 1, (std::max)(0, j)); l = (std::min)(7, l);
        return float(v[(size_t(l) * half + j) * half + i]);
    };
    const int i = int(std::floor(a)), j = int(std::floor(b)), l = int(k);
    const float fx = a - i, fz = b - j, fy = k - l;
    float s = 0;
    for (int c = 0; c < 8; ++c)
        s += at(i + (c & 1), j + (c >> 1 & 1), l + (c >> 2)) * (c & 1 ? fx : 1 - fx) * (c & 2 ? fz : 1 - fz) * (c & 4 ? fy : 1 - fy);
    return s / 255.f;
}
namespace { float figure_at[30][4]; bool figure_there = false, figure_followed = false; }
void figure(const float (*rows)[4], bool followed) {
    figure_there = rows != nullptr;
    figure_followed = rows && followed;
    if (rows) memcpy(figure_at, rows, sizeof figure_at);
}
static void glow_of(const View& v, const float at[3], float sunlit, float* rgb, bool with_lent) {
    const auto mix = [](float a, float b, float f) { return a + (b - a) * f; };
    const float open = sky_over(at[0], at[1], at[2]), day = 1.f - v.night;
    static const float noon[3] = {.33f, .40f, .50f}, dark[3] = {.030f, .040f, .068f}, wet[3] = {.33f, .36f, .41f}, sun[3] = {1.34f, 1.20f, .98f}, low[3] = {1.5f, .72f, .32f};
    float sum[3];
    for (int k = 0; k < 3; ++k) {
        const float sky = mix(mix(noon[k], dark[k], v.night), wet[k] * day + dark[k] * v.night, v.rain);
        sum[k] = sky * (.22f + .86f * open) * 1.15f + .10f * (1 - open) * day
            + mix(sun[k], low[k], v.amber) * .62f * sunlit * (std::max)(0.f, 1.f - v.night * 1.15f) * (1.f - .85f * v.rain);
    }
    size_t n = 0;
    const auto* l = v.lamps > .01f && st.ok ? st.file.get<Lamp>("LAMP", n) : nullptr;
    const float p[3] = {float(at[0] - st.origin[0]), float(st.origin[1] - at[1]), float(at[2] - st.origin[2])};
    const auto add = [&](const Lamp& a) {
        const float d[3] = {a.x - p[0], a.y - p[1], a.z - p[2]}, l2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
        const float k = 1.f - l2 / (a.reach * a.reach);
        if (k <= 0.f) return;
        const float up = d[1] / std::sqrt(l2 + 1.f), cone = (std::min)(1.f, (std::max)(0.f, (up + .25f) / .7f));
        const float e = v.lamps * 1.05f * k * k * (a.power < 0 ? -a.power : cone * cone * (3 - 2 * cone) * a.power / (1.f + l2 / (1900.f * 1900.f)));
        sum[0] += a.r * e; sum[1] += a.g * e; sum[2] += a.b * e;
    };
    for (size_t i = 0; l && i < n; ++i) add(l[i]);
    if (l && with_lent) for (const Lamp& a : st.lent) add(a);
    // The town's own shading in the open sun comes to 1.35 or so. Nobody is ever quite black: one has to see her.
    static const float least[3] = {.13f, .155f, .21f};
    for (int k = 0; k < 3; ++k) rgb[k] = (std::min)(1.25f, least[k] + (1.f - least[k]) * sum[k] / 1.35f);
}
void glow(const View& v, const float at[3], float sunlit, float* rgb) { glow_of(v, at, sunlit, rgb, true); }
void guest_lamps(const View& v, const GuestLamp* list, size_t n) {
    if (!st.ok || st.film || st.own_lamps[0] || st.grid.size() < 64 * 64 * 8) return;
    std::vector<Lamp> now;
    for (size_t i = 0; i < n && now.size() < kLent && v.lamps > .01f; ++i) {
        const GuestLamp& a = list[i];
        float power = a.power;
        if (a.fills) {
            float rgb[3];
            glow_of(v, a.face, 0, rgb, false);
            constexpr float kDark = .20f, kSeen = .50f;        // of a face: under the stars alone, and under a lamp of the street
            const float has = .3f * rgb[0] + .59f * rgb[1] + .11f * rgb[2];
            power *= (std::min)(1.f, (std::max)(0.f, (kSeen - has) / (kSeen - kDark)));
        }
        power = std::round(power * 100.f) / 100.f;             // (nothing is sent anew for a breath)
        const auto grid = [](double q) { return float(std::round(q / 16.) * 16.); };
        if (power != 0) now.push_back({grid(a.at[0] - st.origin[0]), grid(st.origin[1] - a.at[1]), grid(a.at[2] - st.origin[2]), a.reach, a.rgb[0], a.rgb[1], a.rgb[2], power});
    }
    if (!st.lent_stale && now.size() == st.lent.size() && (now.empty() || !memcmp(now.data(), st.lent.data(), now.size() * sizeof(Lamp)))) return;
    st.lent_stale = false;
    for (uint32_t c : st.lent_at) gl.NamedBufferSubData(st.lit, GLintptr(c) * 32, 32, &st.grid[size_t(c) * 8]);
    st.lent_at.clear();
    st.lent.swap(now);
    if (st.lent.empty()) return;
    gl.NamedBufferSubData(st.lamps, GLintptr(st.lamps_n * sizeof(Lamp)), st.lent.size() * sizeof(Lamp), st.lent.data());
    constexpr float cell = 8 * 1024.f;
    for (int x = 0; x < 64; ++x) for (int z = 0; z < 64; ++z) {
        uint32_t row[8];
        size_t k = 0;
        for (size_t i = 0; i < st.lent.size(); ++i) {
            const Lamp& a = st.lent[i];
            const bool in_x = (x == 0 || a.x + a.reach > x * cell) && (x == 63 || a.x - a.reach < (x + 1) * cell);
            const bool in_z = (z == 0 || a.z + a.reach > z * cell) && (z == 63 || a.z - a.reach < (z + 1) * cell);      // (the edge's squares serve what lies beyond)
            if (in_x && in_z) row[k++] = uint32_t(st.lamps_n + i);
        }
        if (!k) continue;
        const uint32_t c = uint32_t(x * 64 + z);
        for (size_t i = 0; k < 8; ++i) row[k++] = st.grid[size_t(c) * 8 + i];
        gl.NamedBufferSubData(st.lit, GLintptr(c) * 32, 32, row);
        st.lent_at.push_back(c);
    }
}
bool hold(float* box, bool all) {
    if (!st.ok || (!all && !ship_there())) return false;
    size_t n = 0;
    const auto* d = st.file.get<Deep>("DEEP", n);
    bool any = false;
    for (size_t i = 0; i < n; ++i) {
        if (!all && !d[i].dry) continue;
        const float b[4] = {float(d[i].x0 + st.origin[0]), float(d[i].z0 + st.origin[2]), float(d[i].x1 + st.origin[0]), float(d[i].z1 + st.origin[2])};
        for (int k = 0; k < 4; ++k) box[k] = !any ? b[k] : k < 2 ? (std::min)(box[k], b[k]) : (std::max)(box[k], b[k]);
        any = true;
    }
    if (any && !all) { box[1] -= 7 * 1024.f; box[3] += 28 * 1024.f; }     // she is as wide as this all along her middle
    return any;
}
bool thing(unsigned row, Moving& out) {
    size_t n = 0;
    const auto* t = st.ok ? st.file.get<Thing>("THNG", n) : nullptr;
    if (!t || row >= n) return false;
    out = {};
    out.mesh = t[row].mesh - st.file.first_prop;
    out.tint = t[row].tint; out.seed = t[row].seed; out.flags = t[row].flags;
    out.scale = t[row].scale / 4096.f;
    const std::lock_guard<std::mutex> hold(dyes_gate);
    const auto d = dyes.find(row);
    if (d != dyes.end()) { out.tint = d->second.first; out.seed = d->second.second; }
    return true;
}
unsigned first_prop() { return st.ok ? unsigned(st.file.first_prop) : 0u; }
bool shape_file(ShapeFile& out) {
    size_t n = 0;
    const auto* mesh = st.ok ? st.file.get<Mesh>("MESH", n) : nullptr;
    const size_t a = st.file.first_prop, b = (std::min)(size_t(st.file.first_chunk), n);
    if (!mesh || a >= b) return false;
    out.path = st.path; out.length = st.length; out.from[0] = st.from[0]; out.from[1] = st.from[1];
    out.prop.assign(mesh + a, mesh + b);
    return true;
}
bool shape(const ShapeFile& from, unsigned number, std::vector<float>& xyz) {
    xyz.clear();
    if (number >= from.prop.size() || !from.prop[number].count[0]) return false;
    const Mesh& m = from.prop[number];
    FILE* f = nullptr;
    if (_wfopen_s(&f, from.path.c_str(), L"rb") || !f) return false;
    std::vector<uint32_t> ix(m.count[0]);
    std::vector<Vertex> v;
    bool ok = !_fseeki64(f, 0, SEEK_END) && uint64_t(_ftelli64(f)) == from.length &&      // still the one that is drawn
              !_fseeki64(f, int64_t(from.from[1] + uint64_t(m.first[0]) * 4), SEEK_SET) && fread(ix.data(), 4, ix.size(), f) == ix.size();
    if (ok) {
        v.resize(size_t(*std::max_element(ix.begin(), ix.end())) + 1);
        ok = v.size() < 1u << 24 && !_fseeki64(f, int64_t(from.from[0] + uint64_t(m.base) * sizeof(Vertex)), SEEK_SET) &&
             fread(v.data(), sizeof(Vertex), v.size(), f) == v.size();
    }
    fclose(f);
    if (!ok) return false;
    xyz.reserve(ix.size() * 3);
    for (uint32_t k : ix) for (int a = 0; a < 3; ++a) xyz.push_back(v[k].p[a] * m.scale);
    return true;
}
bool shape(unsigned number, std::vector<float>& xyz) {
    ShapeFile f;
    return shape_file(f) && shape(f, number, xyz);
}
int prop(const char* name) {
    size_t n = 0;
    const char* s = st.ok ? st.file.get<char>("PNAM", n) : nullptr;
    int k = 0;
    for (size_t at = 0; s && at < n; ++k) {
        const size_t l = strnlen(s + at, n - at);
        if (l == strlen(name) && !memcmp(s + at, name, l)) return k;
        at += l + 1;
    }
    return -1;
}
void place(float x, float y, float z) { st.origin[0] = x; st.origin[1] = y; st.origin[2] = z; }
void origin(double* at) { for (int i = 0; i < 3; ++i) at[i] = st.origin[i]; }
Also also_cast(Also f) { const Also was = also(); also() = f; return was; }
bool overhead(unsigned& texture, float at[4]) {
    if (!st.ok || !st.over_there || !st.over_now) return false;
    texture = st.over;
    at[0] = float(st.over_at[0] + st.origin[0]); at[1] = float(st.over_at[1] + st.origin[2]); at[2] = .5f / kOver; at[3] = float(st.origin[1]);
    return true;
}
void lend(double* origin) {
    for (int i = 0; i < 3; ++i) origin[i] = st.origin[i];
    if (!st.ok) return;
    bind_all();
    const GLuint tex[] = {st.colour, st.shape, st.sky, st.shadow, st.module[0], st.module[1], st.module[2], st.signs, st.posters};
    for (int i = 0; i < kTexUnits; ++i) { gl.BindTextureUnit(GLuint(kFirstTex + i), tex[i]); gl.BindSampler(GLuint(kFirstTex + i), 0); }
}
void shades(const Shade* list, unsigned n) { st.shades.assign(list, list + n); }
bool near_city(float x, float z, float blocks) {
    if (!st.ok) return false;
    const double a = (x - st.origin[0]) / 1024., b = (z - st.origin[2]) / 1024., n = st.file.size;
    return a > -blocks && b > -blocks && a < n + blocks && b < n + blocks;
}
Stats stats() { return st.stats; }
const void* section(const char* tag, size_t& bytes) { return st.file.raw.empty() ? nullptr : st.file.get<uint8_t>(tag, bytes); }
void lamps(const Lamp* list, size_t n, bool beyond) {
    if (!st.ok) return;
    if (!st.film) {                                             // the town itself in a film: its own come back with a null
        if (!list) {
            if (!st.own_lamps[0]) return;
            const GLuint lent[2] = {st.lamps, st.lit};
            gl.DeleteBuffers(2, lent);
            st.lamps = st.own_lamps[0]; st.lit = st.own_lamps[1];
            st.own_lamps[0] = st.own_lamps[1] = 0;
            st.deck = 1 << 20;
            return;
        }
        st.deck = 1 << 20;
        if (!st.own_lamps[0]) {                                 // (what was lent goes back first)
            for (uint32_t c : st.lent_at) gl.NamedBufferSubData(st.lit, GLintptr(c) * 32, 32, &st.grid[size_t(c) * 8]);
            st.lent_at.clear(); st.lent.clear();
        }
        if (!st.own_lamps[0]) { st.own_lamps[0] = st.lamps; st.own_lamps[1] = st.lit; light_squares(list, n, false, beyond); return; }
    }
    const GLuint had[2] = {st.lamps, st.lit};
    light_squares(list, n, false, beyond);
    gl.DeleteBuffers(2, had);
}
void lamp_power(unsigned row, float power) {
    size_t n = 0;
    const auto* l = st.ok ? st.file.get<Lamp>("LAMP", n) : nullptr;
    if (l && row < n) gl.NamedBufferSubData(st.lamps, GLintptr(row) * GLintptr(sizeof(Lamp)) + GLintptr(offsetof(Lamp, power)), sizeof power, &power);
}
float height(float x, float z) {
    size_t n = 0;
    const auto* h = st.ok ? st.file.get<int16_t>("HGHT", n) : nullptr;
    const int side = int(st.file.size) * 2 + 1;
    if (!h || n != size_t(side) * side) return 0.f;
    const float u = (std::min)((std::max)(float((x - st.origin[0]) / 512.), 0.f), side - 1.001f);
    const float v = (std::min)((std::max)(float((z - st.origin[2]) / 512.), 0.f), side - 1.001f);
    const int i = int(u), j = int(v);
    const float f = u - i, g = v - j;
    const auto at = [&](int a, int b) { return float(h[size_t(a) * side + b]); };
    return (at(i, j) * (1 - f) + at(i + 1, j) * f) * (1 - g) + (at(i, j + 1) * (1 - f) + at(i + 1, j + 1) * f) * g;
}
int lies(float x, float z) {
    size_t n = 0;
    const auto* s = st.ok ? st.file.get<uint8_t>("SURF", n) : nullptr;
    const int side = int(st.file.size) * 4;
    const int i = int(floor((x - st.origin[0]) / 256.)), j = int(floor((z - st.origin[2]) / 256.));
    if (!s || n != size_t(side) * side || i < 0 || j < 0 || i >= side || j >= side) return -1;
    return s[size_t(i) * side + j];
}
float bed(float u, float v) {
    size_t n = 0;
    const auto* d = st.file.get<Deep>("DEEP", n);
    for (size_t i = 0; i < n; ++i)
        if (!d[i].dry && u >= d[i].x0 && u <= d[i].x1 && v >= d[i].z0 && v <= d[i].z1) return d[i].y;
    return kWater - kBed;
}
bool sunk(float x, float y, float z) {
    const int s = lies(x, z);
    if (s < 0 || float(st.origin[1]) - y > kWater || !((s & 32) || (s & 7) == 6)) return false;
    float dry[4];
    return !(hold(dry) && x > dry[0] && z > dry[1] && x < dry[2] && z < dry[3]);
}
bool ground(float x, float y, float z, Ground& out) {
    const int s = lies(x, z);                               // outside the city only the roads into it are ours
    if (s < 0 && (!st.ok || st.plat_cell.empty())) return false;
    const float up = float(st.origin[1]) - y;
    const bool below = s >= 0 && (s & 32) && up < -kDeck;   // under a bridge
    out.water = s >= 0 && (below || (s & 7) == 6);
    out.surface = out.water ? 6 : s & 7;
    if (s < 0) { out.height = -1e9f; out.built = false; } else
    out.height = out.water ? bed(float(x - st.origin[0]), float(z - st.origin[2])) :
        height(x, z) - (s & 8 ? 48.f : 0.f);
    out.built = !out.water && (s & 16);
    const float p[2] = {float(x - st.origin[0]), float(z - st.origin[2])};
    const auto square = [](float q) { return unsigned((std::min)((std::max)(int(q), 0) >> 13, 63)); };
    const unsigned cell = square(p[0]) * 64u + square(p[1]);
    if (cell + 1 < st.plat_cell.size())
        for (unsigned k = st.plat_cell[cell]; k < st.plat_cell[cell + 1]; ++k) {
            if (st.ship && !st.there && st.plat_list[k] + st.ship->floors >= st.plats.size()) continue;
            const Plat& q = st.plats[st.plat_list[k]];
            const float d[2] = {q.b[0] - q.a[0], q.b[2] - q.a[2]}, l2 = d[0] * d[0] + d[1] * d[1];
            const float r[2] = {p[0] - q.a[0], p[1] - q.a[2]}, t = (r[0] * d[0] + r[1] * d[1]) / l2;
            if (t < 0.f || t > 1.f) continue;
            const float side = r[0] * d[1] - r[1] * d[0];
            if (side * side > q.half * q.half * l2) continue;
            const float top = q.a[1] + (q.b[1] - q.a[1]) * t;
            if (up < top - q.thick || top < out.height) continue;
            out.height = top;
            out.surface = int(q.surface & 7);
            out.water = out.built = false;
        }
    return out.height > -1e8f;
}
void sun_of(int day, float to[3]) {
    const float d = year::noon_height(day) / float(almanac::kDeg), x = (d - 90.f + float(almanac::kLatitude)) / 23.44f;     // -1 midwinter .. 1 midsummer
    const float up = (52.f + 12.f * x - 2.f * x * x) * float(almanac::kDeg), level = cosf(up) / hypotf(.49f, .3f);
    to[0] = .49f * level; to[1] = -sinf(up); to[2] = .3f * level;
}
void draw(const View& v) {
    if (!st.ok) return;
    Keep keep;
    st.only = v.only;
    // The camera in the city, y up.
    const double cam[3] = {v.rows[3] - st.origin[0], st.origin[1] - v.rows[7], v.rows[11] - st.origin[2]};
    const float quality = v.quality >= 3 ? 1.f : v.quality == 2 ? .8f : v.quality == 1 ? .62f : .45f;
    FrameBlock b = {};
    for (int i = 0; i < 3; ++i) for (int k = 0; k < 3; ++k) b.row[i][k] = v.rows[4 * i + k];
    memcpy(b.proj, v.proj, sizeof b.proj);
    for (int i = 0; i < 3; ++i) b.cam[i] = float(cam[i]);
    b.cam[3] = float(fmod(v.seconds, 3600.));
    float sun[3];
    if (v.sun[1] < 0) { memcpy(sun, v.sun, sizeof sun); unit3(sun); }           // a film says itself where its light stands
    else sun_of(v.day, sun);
    sun[1] = -sun[1];
    if (st.shares && shared.of != of_whom) { shared.of = of_whom; for (bool& there : st.casc_there) there = false; }
    if (memcmp(st.casc_sun, sun, sizeof sun)) {                 // another day: what the kept shadow maps show is no longer so
        memcpy(st.casc_sun, sun, sizeof sun);
        for (bool& there : st.casc_there) there = false;
    }
    memcpy(b.sun, sun, sizeof sun);
    b.sun[3] = (std::max)(0.f, 1.f - v.night * 1.15f) * v.blaze;
    if (v.blaze > 1.f) b.sun[3] = (std::max)(b.sun[3], v.blaze - 1.f);          // a light that asks for no day
    const float hour[] = {v.night, v.amber, v.lamps, v.hour};
    memcpy(b.hour, hour, sizeof hour);
    memcpy(b.mist, v.mist, sizeof b.mist);
    const float near_cells = 52.f * 1024.f * quality;
    const float air[] = {v.clear, v.reach, near_cells, quality};
    memcpy(b.air, air, sizeof air);
    const float wet[] = {v.rain, v.wet, v.snow, v.give ? (std::min)(1.f, float(v.quality)) : float(v.quality)};      // (the shaders ask it for the samples only)
    memcpy(b.wet, wet, sizeof wet);
    const float port[] = {float(v.width), float(v.height), 1.f / (std::max)(1, v.width), 1.f / (std::max)(1, v.height)};
    memcpy(b.port, port, sizeof port);
    memcpy(b.level, kSkyAt, sizeof kSkyAt);
    b.count[0] = st.file.first_prop; b.count[1] = st.file.first_chunk; b.count[2] = st.modules_n; b.count[3] = st.textures;
    b.ship[0] = st.there && st.lit_up ? 1.f : 0.f;
    if (figure_there) {
        float mid[3] = {}, reach = 0;
        for (int i = 0; i < 30; ++i) {
            const float p[3] = {figure_at[i][0] - v.rows[3], v.rows[7] - figure_at[i][1], figure_at[i][2] - v.rows[11]};
            for (int k = 0; k < 3; ++k) { b.body[i][k] = p[k]; mid[k] += p[k] / 30.f; }
            b.body[i][3] = figure_at[i][3];
        }
        for (int i = 0; i < 30; ++i) reach = (std::max)(reach, std::hypot(b.body[i][0] - mid[0], b.body[i][1] - mid[1], b.body[i][2] - mid[2]) + b.body[i][3]);
        for (int k = 0; k < 3; ++k) b.body_at[k] = mid[k];
        b.body_at[3] = reach < 2000.f ? reach + 40.f : 0.f;
    }
    b.ship[1] = v.dim; b.ship[2] = v.flat[0]; b.ship[3] = v.flat[1];
    const float grey = (std::min)(1.f, (std::max)(0.f, (v.cloud - .38f) / .54f));
    b.year[0] = grey * .92f; b.year[1] = v.fog; b.year[2] = v.day >= 212 ? 1.f : 0.f; b.year[3] = float(v.day);
    b.breeze[0] = -v.from[0]; b.breeze[2] = -v.from[1]; b.breeze[3] = v.wind;
    const auto trees = year::leaves(v.day);
    b.leaf[0] = trees.many; memcpy(b.leaf + 1, trees.rgb, sizeof trees.rgb);
    memcpy(b.telly, v.telly, sizeof b.telly);
    memcpy(b.fog, v.haze, sizeof b.fog);
    const float here = year::in_fret(v.fret, float(cam[0]) / 1024.f), over = v.fog > .004f ? 3.f * 70.f / year::sees(v.fog) : 0.f;       // optical depth overhead
    b.bank[0] = 1.f / here; b.bank[1] = v.fret >= 1.f ? -1e9f : year::fret_edge(v.fret) * 1024.f;
    b.bank[2] = 1.f - expf(-over * 1.6f);
    b.bank[3] = (std::min)(1.f, (std::max)(0.f, (v.fog - .30f) / .30f));
    b.sun[3] *= expf(-over / (std::max)(.12f, b.sun[1]));                                                     // no shadows in it
    if (v.night > .05f) {                                       // the nearest of those whose light one can see from here
        const auto away = [&](const State::Head& h) { return std::hypot(h.at[0] - float(cam[0]), h.at[2] - float(cam[2])); };
        auto& h = st.heads;
        std::sort(h.begin(), h.end(), [&](const State::Head& i, const State::Head& k) { return away(i) < away(k); });
        for (size_t i = 0; i < h.size() && b.beams[0] < kBeams; ++i) {
            const float d = away(h[i]);
            if (d > 90 * 434.f) break;
            float (*to)[4] = &b.beam[2 * b.beams[0]++];
            for (int k = 0; k < 3; ++k) { to[0][k] = h[i].at[k]; to[1][k] = h[i].way[k]; }
            to[0][3] = float(h[i].on); to[1][3] = h[i].length;
            b.beams[1] = (std::max)(b.beams[1], h[i].on);
        }
    }
    {
        const Shed s;
        const float box[2][4] = {{float(s.x0 - st.origin[0]), float(st.origin[1] - s.floor) - 40, float(s.z0 - st.origin[2]), 0},
                                 {float(s.x1 - st.origin[0]), float(st.origin[1] - s.roof), float(s.z1 - st.origin[2]), 0}};
        memcpy(b.shed, box, sizeof box);
    }
    if (!v.only) ship_lamps(float(cam[1]));

    // Planes of the picture round the camera, inwards, y up.
    Planes q;
    {
        const float px = v.proj[0], py = v.proj[5];
        const float sx = 1.f / sqrtf(px * px + 1), sy = 1.f / sqrtf(py * py + 1);
        for (int k = 0; k < 3; ++k) {
            const float flip = k == 1 ? -1.f : 1.f;
            const float right = v.rows[k] * flip, up = v.rows[4 + k] * flip, back = v.rows[8 + k] * flip;
            q.p[0][k] = (px * right - back) * sx;
            q.p[1][k] = (-px * right - back) * sx;
            q.p[2][k] = (py * up - back) * sy;
            q.p[3][k] = (-py * up - back) * sy;
            q.p[4][k] = -back;
            q.p[5][k] = back;
        }
        for (auto& p : q.p) p[3] = 0;
        q.p[5][3] = v.reach;
    }

    // Shadow maps: the two far ones are kept while the camera stays inside their margin.
    float lz[3] = {sun[0], sun[1], sun[2]}, ly[3], lx[3];
    const float up[3] = {0, 1, 0};
    cross3(up, lz, lx); unit3(lx);
    cross3(lz, lx, ly);
    const float* axes[] = {lx, ly, lz};
    for (int i = 0; i < 3; ++i) memcpy(b.light[i], axes[i], 12);
    // A snake's shadow, or a hand's, needs a map as near as the lens looks; the second one closes the gap to the third.
    const float close_by = st.near_ > 0 ? (std::min)(13.f * 1024.f, (std::max)(3.2f * 434.f, st.near_ * 1.9f)) : 13.f * 1024.f;
    const float radius[3] = {close_by, (std::min)(56.f * 1024.f, (std::max)(close_by * 7.f, 24.f * 434.f)), 230.f * 1024.f}, slack[3] = {0.f, .10f, .16f};
    // Their depth, from the middle either way: a low sun reaches the ground at their edges far before or behind it.
    const float slope = (std::min)(8.f, hypotf(sun[0], sun[2]) / (std::max)(.03f, sun[1]));          // (a film's may set)
    b.light[0][3] = radius[2] * slope + 40000.f;
    b.light[1][3] = 1.f - v.skylight;
    bool fresh[3] = {};
    const bool shadows = b.sun[3] > .01f && v.quality > 0;
    float fwd[3];
    for (int k = 0; k < 3; ++k) fwd[k] = -v.rows[8 + k] * (k == 1 ? -1.f : 1.f);
    for (int i = 0; i < 3; ++i) {
        float want[3];
        for (int k = 0; k < 3; ++k) want[k] = float(cam[k]) + fwd[k] * radius[i] * (i == 2 ? .5f : .62f) * (k == 1 ? 0.f : 1.f);
        want[1] = st.floor_at;
        float dx = want[0] - st.casc_at[i][0], dz = want[2] - st.casc_at[i][2];
        if (v.only && i) continue;                                // (nothing of the town is there to throw one)
        fresh[i] = shadows && (v.only || !st.casc_there[i] || sqrtf(dx * dx + dz * dz) > radius[i] * slack[i] || (!i && people_there()) || (st.film && i < 2));
        if (fresh[i]) {
            // Whole texels of the map, so still edges stay still.
            const float t = 2 * radius[i] / kShadowSize;
            float a = 0, c = 0, d = 0;
            for (int k = 0; k < 3; ++k) { a += want[k] * lx[k]; c += want[k] * ly[k]; d += want[k] * lz[k]; }
            a = floorf(a / t) * t; c = floorf(c / t) * t;
            for (int k = 0; k < 3; ++k) st.casc_at[i][k] = a * lx[k] + c * ly[k] + d * lz[k];
        }
        for (int k = 0; k < 3; ++k) b.casc[i][k] = float(st.casc_at[i][k] - cam[k]);
        b.casc[i][3] = shadows ? radius[i] : 0.f;
    }
    if (v.rain > .01f || v.wet > .01f || v.snow > .01f) st.over_until = v.seconds + 300;
    st.over_now = st.over && v.seconds < st.over_until && !v.under;
    if (!st.over_now) st.over_there = false;
    const bool from_above = st.over_now && (!st.over_there || std::hypot(float(cam[0]) - st.over_at[0], float(cam[2]) - st.over_at[1]) > 6144.f);
    if (from_above) {
        const float t = 2 * kOver / kShadowSize;
        st.over_at[0] = floorf(float(cam[0]) / t) * t; st.over_at[1] = floorf(float(cam[2]) / t) * t;
        st.over_there = true;
    }
    b.over[0] = st.over_at[0]; b.over[1] = st.over_at[1]; b.over[2] = .5f / kOver; b.over[3] = st.over_there ? 1.f : 0.f;
    gl.NamedBufferSubData(st.frame, 0, sizeof b, &b);
    bind_all();
    const GLuint tex[] = {st.colour, st.shape, st.sky, st.shadow, st.module[0], st.module[1], st.module[2], st.signs, st.posters};
    for (int i = 0; i < kTexUnits; ++i) { gl.BindTextureUnit(GLuint(kFirstTex + i), tex[i]); gl.BindSampler(GLuint(kFirstTex + i), 0); }
    if (st.over) { gl.BindTextureUnit(69, st.over); gl.BindSampler(69, 0); }

    const int slot = int(st.frames % 4) * 2;
    if (st.frames >= 4) {
        GLint there = 0;
        gl.GetQueryObjectiv(st.query[slot + 1], 0x8867, &there);
        if (there) {
            GLuint64 t0 = 0, t1 = 0;
            gl.GetQueryObjectui64v(st.query[slot], 0x8866, &t0);
            gl.GetQueryObjectui64v(st.query[slot + 1], 0x8866, &t1);
            st.stats.gpu_ms = double(t1 - t0) * 1e-6;
        }
    }
    card::part(card::Lists);
    const float her[3] = {float(figure_at[0][0] - st.origin[0]), float(st.origin[1] - figure_at[0][1]), float(figure_at[0][2] - st.origin[2])};
    if (!v.only) people_frame({q.p[0], b.casc[0], v.seconds, v.quality, v.day, kNearer[(std::max)(0, (std::min)(4, v.give))], b.cam, figure_followed ? her : nullptr});
    gl.QueryCounter(st.query[slot], 0x8E28);

    size_t nc = 0;
    const auto* ch = st.file.get<Chunk>("CHNK", nc);
    if (v.only) nc = 0;
    static std::vector<Cmd> ground;
    auto name_chunks = [&](const Planes& p) {
        ground.clear();
        for (size_t i = 0; i < nc; ++i) {
            const float c[3] = {float(ch[i].c[0] - cam[0]), float(ch[i].c[1] - cam[1]), float(ch[i].c[2] - cam[2])};
            const Range& r = st.range[size_t(ch[i].mesh) * 2];
            if (r.count && !hidden(p, c, ch[i].r)) ground.push_back({r.count, 1, r.first, r.base, uint32_t(i)});
        }
        // Near ground first: what it hides costs nothing.
        std::sort(ground.begin(), ground.end(), [&](const Cmd& a, const Cmd& d) {
            auto away = [&](const Cmd& e) { const float x = float(ch[e.instance].c[0] - cam[0]), z = float(ch[e.instance].c[2] - cam[2]); return x * x + z * z; };
            return away(a) < away(d);
        });
        gl.NamedBufferData(st.chunkcmd, GLintptr(nc * PartLists * sizeof(Cmd)), nullptr, DYNAMIC);     // the street's parts go in here, too
        gl.NamedBufferSubData(st.chunkcmd, 0, GLintptr(ground.size() * sizeof(Cmd)), ground.data());
    };

    gl.Enable(DEPTH);
    gl.DepthFunc(0x0203);
    gl.DepthMask(1);
    gl.Disable(BLEND);
    gl.Disable(SCISSOR);
    gl.Disable(STENCIL);
    gl.FrontFace(0x0901);
    for (int i = 0; i < 3; ++i) {
        if (!fresh[i]) continue;
        st.casc_there[i] = true;
        card::part(card::ShadowNear + i);
        Planes box;
        for (int k = 0; k < 3; ++k) for (int a = 0; a < 2; ++a) {
            box.p[2 * a][k] = axes[a][k]; box.p[2 * a + 1][k] = -axes[a][k];
            box.p[4][k] = box.p[5][k] = 0;
        }
        for (int a = 0; a < 2; ++a) {
            const float d = axes[a][0] * b.casc[i][0] + axes[a][1] * b.casc[i][1] + axes[a][2] * b.casc[i][2];
            box.p[2 * a][3] = radius[i] - d; box.p[2 * a + 1][3] = radius[i] + d;
        }
        box.p[4][3] = box.p[5][3] = 1.f;
        const float one = 1.f;
        {
            // The far map takes the great things only: towers, ships, cranes.
            const float eye[4] = {b.casc[i][0], b.casc[i][1], b.casc[i][2], 1000.f};
            const float rule[4] = {i == 0 ? 60.f * 1024.f : 0.f, 1.f, i == 0 ? .003f : i == 1 ? .006f : .03f,
                                   i == 0 ? 1.6f : 1000.f};
            gather(st.cast[0], box, cam, eye, rule, i == 0, st.film ? radius[i] * 1.6f : (std::max)(radius[i] * 1.6f, radius[i] / sun[1] + 26000.f * slope), nullptr);     // 26000: as tall as things get
        }
        gl.BindFramebuffer(FBO, st.shadow_fb[i]);
        gl.Viewport(0, 0, kShadowSize, kShadowSize);
        gl.ClearNamedFramebufferfv(st.shadow_fb[i], 0x1801, 0, &one);
        gl.Enable(OFFSET);
        gl.PolygonOffset(1.6f, 2.f);
        gl.Disable(CULL);
        const float cast[4] = {b.casc[i][0], b.casc[i][1], b.casc[i][2], radius[i]};
        for (GLuint p : {st.p_smesh, st.p_sfront}) gl.ProgramUniform4fv(p, gl.GetUniformLocation(p, "uCast"), 1, cast);
        gl.MemoryBarrier(0x2000 | 0x40 | 0x1);
        name_chunks(box);
        gl.UseProgram(st.p_smesh);
        gl.BindVertexArray(st.vao[2]);
        gl.BindBuffer(INDIRECT, st.chunkcmd);
        gl.MultiDrawElementsIndirect(TRIS, U32, nullptr, GLsizei(ground.size()), sizeof(Cmd));
        draw_lists(st.cast[0], 1);
        if (v.only) { gl.Disable(OFFSET); continue; }
        if (!i) people_cast(cast);
        if ((!i || (st.film && i == 1)) && also()) { also()(cast); gl.BindBufferBase(SSBO, 29, st.hurts); }     // year_gl.cpp has its rows there
        gl.UseProgram(st.p_sfront);
        gl.BindVertexArray(st.vao[2]);
        gl.DrawArraysInstanced(TRIS, 0, 6, GLsizei(st.facades_n));
        gl.Disable(OFFSET);
    }

    // The view from above, while rain or snow falls or lies: roofs, awnings, bridges, no leaves and nothing that drives away.
    if (from_above) {
        card::part(card::Overhead);
        // The first one's w is how deep the shadow programs measure; the reader of the map (covered(), rk_lid) counts on 40000.
        const float above[3][4] = {{1, 0, 0, 40000.f}, {0, 0, 1, 0}, {0, 1, 0, 0}}, at[4] = {float(st.over_at[0] - cam[0]), float(-cam[1]), float(st.over_at[1] - cam[2]), kOver};
        gl.NamedBufferSubData(st.frame, offsetof(FrameBlock, light), sizeof above, above);
        Planes box = {};
        for (int a = 0; a < 2; ++a) {
            const int k = a ? 2 : 0;
            box.p[2 * a][k] = 1; box.p[2 * a + 1][k] = -1;
            box.p[2 * a][3] = kOver - at[k]; box.p[2 * a + 1][3] = kOver + at[k];
        }
        box.p[4][3] = box.p[5][3] = 1.f;
        const float mid[4] = {at[0], at[1], at[2], 1000.f}, rule[4] = {60.f * 1024.f, 1.f, .003f, 1.6f}, one = 1.f;
        gather(st.cast[1], box, cam, mid, rule, true, kOver * 1.6f, nullptr, false);
        gl.BindFramebuffer(FBO, st.over_fb);
        gl.Viewport(0, 0, kShadowSize, kShadowSize);
        gl.ClearNamedFramebufferfv(st.over_fb, 0x1801, 0, &one);
        gl.Disable(CULL);
        gl.ProgramUniform4fv(st.p_smesh, gl.GetUniformLocation(st.p_smesh, "uCast"), 1, at);
        gl.MemoryBarrier(0x2000 | 0x40 | 0x1);
        name_chunks(box);
        gl.UseProgram(st.p_smesh);
        gl.BindVertexArray(st.vao[2]);
        gl.BindBuffer(INDIRECT, st.chunkcmd);
        gl.MultiDrawElementsIndirect(TRIS, U32, nullptr, GLsizei(ground.size()), sizeof(Cmd));
        gl.BindVertexArray(st.vao[3]);
        gl.BindBuffer(INDIRECT, st.cast[1].cmd);
        if (st.cast[1].n && st.cast[1].at[3]) gl.MultiDrawElementsIndirect(TRIS, U32, nullptr, GLsizei(st.cast[1].at[3]), sizeof(Cmd));        // up to the trees
        gl.NamedBufferSubData(st.frame, offsetof(FrameBlock, light), sizeof b.light, b.light);
    }

    // A thing that goes or changes to its coarser mesh does so at a distance; on a picture of 2160 lines that was twice as tall
    // as on one of 1080, a street tree of 900 lines. Farther out there are few things to a ring: it costs a tenth more triangles.
    const float sharp = (card::trial & 8 ? 1.f : (std::min)(2.f, (std::max)(1.f, float(v.height) / 1080.f))) * kNearer[(std::max)(0, (std::min)(4, v.give))];
    const float eye[4] = {0, 0, 0, 1.f}, rule[4] = {near_cells, quality * (1.f + .4f * (sharp - 1.f)), .0011f / (quality * sharp), 1.f / (quality * sharp)};
    unsigned seen = 0;
    card::part(card::Lists);
    gather(st.view, q, cam, eye, rule, true, 820.f * 1024.f, &seen);
    gl.BindFramebuffer(FBO, GLuint(keep.fb));
    gl.Viewport(keep.view[0], keep.view[1], keep.view[2], keep.view[3]);
    gl.MemoryBarrier(0x2000 | 0x40 | 0x1);
    if (v.under) gl.Disable(CULL); else gl.Enable(CULL);   // the surface has two sides
    gl.CullFace(0x0405);
    name_chunks(q);
    const bool long_way = !st.split || ((v.whole || (card::trial & 1)) && whole());
    if (long_way) {
        card::part(card::Plain);
        gl.UseProgram(st.p_mesh);
        draw_lists(st.view, 0);
        gl.BindVertexArray(st.vao[2]);
        gl.BindBuffer(INDIRECT, st.chunkcmd);
        gl.MultiDrawElementsIndirect(TRIS, U32, nullptr, GLsizei(ground.size()), sizeof(Cmd));
        card::part(card::Fronts);
        gl.UseProgram(st.p_front);
        gl.Disable(CULL);
        if (!v.only) gl.DrawArraysInstanced(TRIS, 0, 6, GLsizei(st.facades_n));
    } else {
        // Depth first, with next to no program; then every point of the picture is painted once, whatever stands behind it.
        static std::vector<Cmd> parts;
        parts.clear();
        for (int list = 0; list < PartLists; ++list)
            for (const Cmd& e : ground) parts.push_back(part_of(st.range[size_t(ch[e.instance].mesh) * 2], list, 1, e.instance));
        if (!parts.empty()) gl.NamedBufferSubData(st.chunkcmd, 0, GLintptr(parts.size() * sizeof(Cmd)), parts.data());
        const auto streets = [&](int list) {
            gl.BindVertexArray(st.vao[2]);
            gl.BindBuffer(INDIRECT, st.chunkcmd);
            if (!ground.empty()) gl.MultiDrawElementsIndirect(TRIS, U32, reinterpret_cast<const void*>(size_t(list) * ground.size() * sizeof(Cmd)), GLsizei(ground.size()), sizeof(Cmd));
        };
        const auto things = [&](int list, int from, int to) {
            gl.BindVertexArray(st.vao[0]);
            gl.BindBuffer(INDIRECT, st.view.parts);
            draw_parts(st.view, list, from, to);
        };
        const auto fronts = [&](GLuint p) {
            if (v.only) return;
            gl.UseProgram(p);
            gl.BindVertexArray(st.vao[2]);
            gl.Disable(CULL);
            gl.DrawArraysInstanced(TRIS, 0, 6, GLsizei(st.facades_n));
            if (!v.under) gl.Enable(CULL);
        };
        card::part(card::Depth);
        gl.ColorMask(0, 0, 0, 0);
        gl.UseProgram(st.p_solid);
        things(Solid, 0, 5);
        streets(Solid);
        gl.UseProgram(st.p_cut);
        things(Cut, 0, 5);
        streets(Cut);
        fronts(st.p_wall);
        gl.ColorMask(GLboolean(keep.paint[0]), GLboolean(keep.paint[1]), GLboolean(keep.paint[2]), GLboolean(keep.paint[3]));
        card::part(card::Rooms);                                // whoever stands in a room sees little of the street
        if (among && !v.only) among(v);
        if (v.under) gl.Disable(CULL); else gl.Enable(CULL);
        gl.DepthMask(0);
        gl.DepthFunc(0x0202);
        // The governor's later steps, on a card that can: leaves, lamps and lettered things for two points at once, then all paint, then
        // for four. What is where, and every edge, is still the depth's.
        const auto paint = [&](bool fine) {
            if (!st.rate || v.give < 2) return;
            const bool all = v.give >= 3;
            if (!fine && !all) { gl.Disable(RATE); return; }
            const GLenum how[1] = {v.give >= 4 ? 0x9568u : 0x9567u};      // 2 x 2, or 2 x 1
            gl.BindShadingRateImageNV(st.rate);
            gl.ShadingRateImagePaletteNV(0, 0, 1, how);
            gl.Enable(RATE);
        };
        paint(false);
        card::part(card::Plain);
        gl.UseProgram(st.p_plain);
        things(Plain, 0, 2);
        things(Plain, 3, 4);
        streets(Plain);
        card::part(card::Moving);
        gl.UseProgram(st.p_dents);
        things(Plain, 2, 3);
        things(Plain, 4, 5);
        card::part(card::Windows);
        gl.UseProgram(st.p_windows);
        things(Windows, 0, 5);
        streets(Windows);
        card::part(card::Special);
        paint(true);
        gl.UseProgram(st.p_special);
        things(Special, 0, 5);
        streets(Special);
        things(Signs, 0, 5);
        streets(Signs);
        card::part(card::Leaves);
        gl.UseProgram(st.p_leaves);
        things(Leaves, 0, 5);
        streets(Leaves);
        card::part(card::Fronts);
        fronts(st.p_settled);
        if (st.rate && v.give >= 2) { gl.Disable(RATE); gl.BindShadingRateImageNV(0); }
        gl.DepthMask(1);
        gl.DepthFunc(0x0203);
        gl.Disable(CULL);
    }
    if (!st.shades.empty() && st.p_under) {                     // on the level's ground, which knows nothing of the shadow map here
        gl.UseProgram(st.p_under);
        gl.BindVertexArray(st.vao[2]);
        gl.Disable(CULL);
        gl.Enable(BLEND);
        gl.BlendFuncSeparate(0x0306, 0, 0, 1);
        gl.DepthMask(0);
        gl.Enable(OFFSET);
        gl.PolygonOffset(-1.f, -8.f);
        for (const Shade& s : st.shades) {
            const auto turn = [&](float x, float y, float z, float* o) {
                const float* k = s.q, t[3] = {2 * (k[1] * z - k[2] * y), 2 * (k[2] * x - k[0] * z), 2 * (k[0] * y - k[1] * x)};
                o[0] = x + k[3] * t[0] + k[1] * t[2] - k[2] * t[1];
                o[1] = y + k[3] * t[1] + k[2] * t[0] - k[0] * t[2];
                o[2] = z + k[3] * t[2] + k[0] * t[1] - k[1] * t[0];
            };
            float at[4][4] = {{float(s.p[0] - cam[0]), float(s.p[1] - cam[1]), float(s.p[2] - cam[2]), s.half}, {0, 0, 0, s.front}, {0, 0, 0, s.rear}, {}};
            turn(1, 0, 0, at[1]); turn(0, 0, -1, at[2]); turn(0, 1, 0, at[3]);
            gl.ProgramUniform4fv(st.p_under, 0, 4, at[0]);
            gl.DrawArraysInstanced(TRIS, 0, 6, 1);
        }
        gl.PolygonOffset(0, 0);
        gl.Disable(OFFSET);
        gl.Disable(BLEND);
        gl.DepthMask(1);
    }
    st.shades.clear();
    card::part(card::People);
    if (!v.only) people_draw();
    card::part(card::Rooms);
    if (among && long_way && !v.only) among(v);
    card::part(card::Panes);
    if (st.view.n > st.view.panes) {                            // last: car windows, over whatever is behind them
        gl.Enable(CULL);
        gl.Enable(BLEND);
        gl.BlendFuncSeparate(1, 0x0303, 0, 1);
        gl.DepthMask(0);
        gl.UseProgram(st.p_pane);
        gl.BindVertexArray(st.vao[0]);
        gl.BindBuffer(INDIRECT, st.view.cmd);
        gl.MultiDrawElementsIndirect(TRIS, U32, reinterpret_cast<const void*>(size_t(st.view.panes) * sizeof(Cmd)),
                                     GLsizei(st.view.n - st.view.panes), sizeof(Cmd));
        gl.Disable(BLEND);
        gl.DepthMask(1);
    }
    card::part(card::None);
    gl.QueryCounter(st.query[slot + 1], 0x8E28);
    st.stats.chunks = seen;
    ++st.frames;
}

// What the last frame drew. Waits for the card: for tests only.
Stats count() {
    std::vector<Cmd> c(st.view.n);
    gl.GetNamedBufferSubData(st.view.cmd, 0, GLintptr(c.size() * sizeof(Cmd)), c.data());
    st.stats.instances = st.stats.triangles = 0;
    for (const Cmd& e : c) { st.stats.instances += e.instances; st.stats.triangles += e.instances * (e.count / 3); }
    return st.stats;
}

void close() {
    if (st.shares) {
        if (shared.of == of_whom) shared.of = nullptr;
        if (--shared.n > 0) st.shadow = st.shadow_fb[0] = st.shadow_fb[1] = st.shadow_fb[2] = 0;           // somebody else still draws with them
    }
    if (gl.DeleteBuffers) {
        const GLuint b[] = {st.vb, st.ib, st.frame, st.facades, st.things, st.meshes, st.cells, st.tables, st.mats, st.lamps, st.lit, st.own_lamps[0], st.own_lamps[1], st.work, st.chunkcmd, st.movers, st.hurts,
                            st.slots, st.air,
                            st.reset, st.view.parts, st.view.cmd, st.view.visible, st.cast[0].cmd, st.cast[0].visible, st.cast[1].cmd, st.cast[1].visible};
        gl.DeleteBuffers(GLsizei(sizeof b / sizeof *b), b);
        gl.DeleteVertexArrays(4, st.vao);
        gl.DeleteFramebuffers(3, st.shadow_fb);
        gl.DeleteFramebuffers(1, &st.over_fb); gl.DeleteTextures(1, &st.over);
        const GLuint t[] = {st.rate, st.sky, st.shadow, st.colour, st.shape, st.signs, st.posters, st.module[0], st.module[1], st.module[2]};
        gl.DeleteTextures(GLsizei(sizeof t / sizeof *t), t);
        gl.DeleteQueries(8, st.query);
    }
    made.handed();
    double at[3];
    memcpy(at, st.origin, sizeof at);
    st = State();
    memcpy(st.origin, at, sizeof at);
}
} }
