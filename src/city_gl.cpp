// The city renderer. The card decides what is drawn: a compute pass walks the cells and props of the chunks in view,
// drops what is outside, behind or too small, picks the finer or the coarser mesh and fills one indirect draw for each.
// The processor only names the chunks. Fronts further off are flat pictures of the same modules, one quad a wall.
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "tide_floats.h" // JOY tide
#include "tide_bay.h" // JOY tide
#include "surf.h"
#include "sea_glow.h"
#include "city_gunplay.h" // GUNS
#include "city_gunchips.h"
#include "city_bloom.h" // JOY bloom
#include "lamp.h"
#include "torch.h" // JOY torch
#include "own_things_demo.h" // JOY counter
#include "dagger_shen_light.h" // DAGGER shen
#include "charge.h" // railway signals
#ifdef WITH_BEASTS
#include "beasts_pose.h"
#include "film_model.h"
#include "city_rooms_gl.h"
#endif
#include "city_beach.h"
#include "airborne.h"
#include "city_gl.h"
#include "city_physics.h"
#include "dive_bed.h" // JOY dive
#include "dive.h" // JOY dive
#include "boat_water.h" // JOY boat
#include "boat.h"
#include "city_sea_cues.h"
#include "city_moments.h"
#include "city_breaker.inl"
#include "city_far.h"
#include "city_grain.h"
#include "film_pictures.h"
#include "made.h"
#include "governor.h"
#include "city_data.h"
#include "dagger_play_art.h" // DAGGER play
#include "parlour_art.h" // VENICE parlour
#include "chamber.h" // JOY chamber
#include "rig.h"
#include "shore_life.h" // JOY flats
#include "tide.h"
#include "swash_bed.inl" // JOY swash
#include "city_hurt.h"
#include "city_shaders.h"
#include "city_fog_shaders.h"
#include "sea_event.h"
#include "sea_giant_shaders.h"
#include "city_people.h"
#include "card_clock.h"
#include "haul.h"
#include "shed.h"
#include "hill.h" // JOY grid
#include "hill_look.h" // JOY look
#include "litter.h" // JOY leaves
#include "snow_marks.h"
#include "clouds.h"
#include "clouds_read.h"
#include "weather.h"
#include "year_air.h"
#include "city_twilight.h"
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <future>
#include <memory>
#include <unordered_map>
#include <mutex>
#include <chrono>
#include <cmath>

namespace trmod {
void log(const char* fmt, ...);
namespace city {
namespace hillside { void from_above(); }      // hill_look.inl
namespace {
using GLuint = unsigned; using GLint = int; using GLenum = unsigned; using GLsizei = int; using GLfloat = float;
using GLboolean = unsigned char; using GLbitfield = unsigned; using GLintptr = ptrdiff_t; using GLuint64 = unsigned long long;
#define CITY_GL(X) \
    X(void, CreateBuffers, (GLsizei, GLuint*)) X(void, NamedBufferData, (GLuint, GLintptr, const void*, GLenum)) \
    X(void, NamedBufferStorage, (GLuint, GLintptr, const void*, GLenum)) X(void*, MapNamedBufferRange, (GLuint, GLintptr, GLintptr, GLenum)) \
    X(void*, FenceSync, (GLenum, GLenum)) X(GLenum, ClientWaitSync, (void*, GLenum, GLuint64)) X(void, DeleteSync, (void*)) \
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
    X(void, ProgramUniform4iv, (GLuint, GLint, GLsizei, const GLint*)) X(void, BindImageTexture, (GLuint, GLuint, GLint, GLboolean, GLint, GLenum, GLenum)) \
    X(void, DispatchCompute, (GLuint, GLuint, GLuint)) X(void, MemoryBarrier, (GLbitfield)) \
    X(void, MultiDrawElementsIndirect, (GLenum, GLenum, const void*, GLsizei, GLsizei)) X(void, DrawArraysInstanced, (GLenum, GLint, GLsizei, GLsizei)) \
    X(void, CreateTextures, (GLenum, GLsizei, GLuint*)) X(void, DeleteTextures, (GLsizei, const GLuint*)) \
    X(void, TextureStorage2D, (GLuint, GLsizei, GLenum, GLsizei, GLsizei)) X(void, TextureStorage3D, (GLuint, GLsizei, GLenum, GLsizei, GLsizei, GLsizei)) \
    X(void, TextureSubImage2D, (GLuint, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*)) \
    X(void, TextureSubImage3D, (GLuint, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLenum, const void*)) \
    X(void, CompressedTextureSubImage3D, (GLuint, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLsizei, const void*)) \
    X(void, CompressedTextureSubImage2D, (GLuint, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLsizei, const void*)) \
    X(void, TextureParameteri, (GLuint, GLenum, GLint)) X(void, TextureParameterf, (GLuint, GLenum, GLfloat)) X(void, GenerateTextureMipmap, (GLuint)) \
    X(void, BindTextureUnit, (GLuint, GLuint)) X(void, BindSampler, (GLuint, GLuint)) X(void, CreateSamplers, (GLsizei, GLuint*)) \
    X(void, DeleteSamplers, (GLsizei, const GLuint*)) X(void, SamplerParameteri, (GLuint, GLenum, GLint)) \
    X(void, CreateFramebuffers, (GLsizei, GLuint*)) X(void, DeleteFramebuffers, (GLsizei, const GLuint*)) \
    X(void, NamedFramebufferTextureLayer, (GLuint, GLenum, GLuint, GLint, GLint)) X(void, NamedFramebufferTexture, (GLuint, GLenum, GLuint, GLint)) \
    X(void, BlitNamedFramebuffer, (GLuint, GLuint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum)) \
    X(void, GetNamedFramebufferAttachmentParameteriv, (GLuint, GLenum, GLenum, GLint*)) X(void, NamedFramebufferDrawBuffers, (GLuint, GLsizei, const GLenum*)) X(void, NamedFramebufferDrawBuffer, (GLuint, GLenum)) \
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
    float field[4], probe[2][4], art[4], was_row[3][4], was_proj[16], was_by[4];             // bounced light: city_bounce.inl
    lamp::Light guard;
    charge::Lights signals;
    float coast[3][4];
    float vapour[4];
    float disc[4], fill[4], side[4], shipRange[4], cells[4];
    float runoff[3][4];
    float front[4], strand[4], salt[4], flash[4], flare[4][4];
    float shot[4], panes[8][4]; // GUNS
    float thin[4];                           // air_law.h
    float ebb[4];                            // how high the sand is still dark from the tide (metres), the swash's corner (metres), -, -
    float shattered[64][4];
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
struct Again;                                    // city_rest.inl
struct State {
    File file;
    Hill hill;
    sand::Shore beach; // JOY flats
    GLuint wash = 0, p_wash = 0, p_swash = 0; // JOY swash
    float wash_at = -1.f, wash_hour = 0, planted[2][2] = {}, steps[64][4] = {};
    int wash_day = -1, pressed = 0;
    std::wstring path;                           // of the file, its length, and where its corners and triangles begin
    uint64_t length = 0, from[2] = {}, heavy[2] = {}, index_size = 0;
    std::wstring art_path;                       // street.tex: how much of it follows its head, and the sheets of its two arrays
    uint64_t art_size = 0;
    uint32_t art_layers[2] = {};
    bool heavy_there = true, asleep = false;     // on the card; nothing of the town is drawn, for she is under it: rest()
    int idle = 0;
    std::future<std::unique_ptr<Again>> reading;
    std::shared_ptr<Again> again;
    Haul haul;
    bool ok = false, textures = false, split = true, asked_whole = false;      // split: depth first and a program for each kind of paint
    double origin[3] = {};
    GLuint vb = 0, ib = 0, vao[4] = {}, frame = 0, facades = 0, things = 0, meshes = 0, cells = 0, tables = 0, mats = 0, lamps = 0, lit = 0,
           work = 0, chunkcmd = 0, reset = 0, movers = 0, hurts = 0, slots = 0, air = 0, sills = 0;
    unsigned moving = 0, roof_moving = 0;
    uint64_t roof_hash = 0;
    const Ship* ship = nullptr;
    bool there = true;                       // she can sail: ship()
    bool lit_up = true;
    int deck = 1 << 20;                      // the height her lamps were last chosen for
    std::vector<Plat> plats;                 // stairs and landings by squares of 8 blocks
    std::vector<uint32_t> plat_cell, plat_list;
    Lists view, cast[2];
    GLuint p_spread = 0, p_solid = 0, p_cut = 0, p_wall = 0, p_plain = 0, p_dents = 0, p_windows = 0, p_special = 0, p_leaves = 0, p_settled = 0;
    std::vector<Range> range, distant;           // two commands per mesh, some have a third level for the second command
    std::vector<std::vector<uint32_t>> detail;  // placements of those meshes
    GLuint p_cull = 0, p_prefix = 0, p_mesh = 0, p_front = 0, p_smesh = 0, p_sfront = 0, p_bake = 0, p_pane = 0, p_under = 0, p_chips = 0, gunfx = 0;
    GLuint p_ices = 0; // VENICE parlour
    GLuint p_silk = 0; // DAGGER play
    GLuint fleet = 0, shore_map = 0;
    unsigned spout = 0;
    int floating[7]={}; // JOY tide
    float shore_at[3][4] = {}, foam[11][4] = {};
    double spray_until=-100;
    GLuint sky = 0, shadow = 0, shadow_raw = 0, shadow_fb[3] = {}, colour = 0, shape = 0, signs = 0, posters = 0, module[3] = {};
    GLuint query[8] = {}, rate = 0;              // rate: one texel of nought, the picture that says "first of the palette" everywhere
    int asked = 0;
    unsigned meshes_n = 0, cmds = 0, room = 0, facades_n = 0, modules_n = 0;
    std::vector<Cmd> clean;
    struct Drain { unsigned row = ~0u; float x = 0, z = 0; bool wet = false; } drain[3];
    const uint32_t* goods = nullptr;             // additional THNG spans by chunk, after the persistent rows
    const uint32_t* bloom = nullptr;             // JOY bloom: planting added after the goods
    std::vector<uint32_t> uses, uses_at, moved, roof_moved;  // the meshes of a chunk's cells and of its things; the movers'
    std::vector<uint8_t> tree, uses_moved;       // by mesh: a street tree; something that has moved
    struct Span { float front, rear; };
    struct Outline { float low[3], high[3], foot[4] = {1, 1, -1, -1}; bool flat = false; };   // foot: x, z from and to of what stands on the ground; flat: a whole face of it
    std::vector<Outline> outline;                    // of every prop, in its own axes: what it presses into the snow
    float eye[2] = {};
    struct Head { float at[3], way[3], length; uint32_t on; };
    std::vector<Span> span;                  // of every prop that is a vehicle or its body: how far it reaches ahead and behind
    std::vector<Head> heads;                 // the vehicles of the last move() that burn a light
    std::vector<Shade> shades;
    GLuint own_lamps[2] = {};                // the town's, while a film has lent it others: lamps()
    std::vector<uint32_t> grid, lent_at;     // which lamps the squares have of their own; where one is lent: guest_lamps()
    std::vector<Lamp> lent;
    size_t lamps_n = 0, aloft = 0;
    bool lent_stale = false;
    bool only = false;                       // View.only of this picture
    float casc_at[3][4] = {};
    bool casc_there[3] = {};
    float casc_sun[3] = {};                  // where it stood when they were drawn
    GLuint over = 0, over_fb = 0;            // overhead()
    float over_at[2] = {};
    double over_until = -1;                  // it stays as long as the pools do
    bool over_there = false, over_now = false;
    GLuint art = 0, dirt = 0, was[2] = {}, was_fb[2] = {};       // the last picture and its depth (city_bounce.inl)
    int was_w = 0, was_h = 0;
    GLint was_of = -1;
    bool was_there = false, was_never = false;
    float was_row[3][4] = {}, was_proj[16] = {};
    double was_cam[3] = {};
    int art_has[3] = {};
    GLuint p_dive = 0; // JOY dive
    GLuint p_torch = 0; // JOY torch
    GLuint plan = 0, front = 0, plan_fb[3] = {}, bounce[6] = {}, p_plan = 0, p_feet = 0, p_bounce = 0, p_halo = 0, p_breaker = 0, p_precip = 0;     // city_bounce.inl
    bool plan_there = false, box_there[2] = {};
    int box[2][3] = {}, box_was[2][3] = {};
    float box_hour[4] = {};
    unsigned long long bounces = 0;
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
#include "driver_paint.inl"
void spans() {
    size_t nn = 0, nv = 0, ni = 0, nm = 0;
    const char* s = st.file.get<char>("PNAM", nn);
    const auto* v = st.file.get<Vertex>("VERT", nv);
    const auto* ix = st.file.get<uint32_t>("INDX", ni);
    const auto* m = st.file.get<Mesh>("MESH", nm);
    st.span.assign(st.file.first_chunk - st.file.first_prop, {0, 0});
    st.outline.assign(st.span.size(), {});
    for (size_t i = 0; v && ix && m && i < st.outline.size(); ++i) {
        const Mesh& q = m[st.file.first_prop + i];
        auto& o = st.outline[i];
        for (uint32_t j = q.first[1]; j < q.first[1] + q.count[1] && j < ni; ++j) {
            if (ix[j] + q.base >= nv) continue;
            for (int a = 0; a < 3; ++a) { const float x = v[ix[j] + q.base].p[a] * q.scale; if (j == q.first[1]) o.low[a] = o.high[a] = x; o.low[a] = (std::min)(o.low[a], x); o.high[a] = (std::max)(o.high[a], x); }
        }
        float bears = 0;
        for (uint32_t j = q.first[1]; j + 2 < q.first[1] + q.count[1] && j + 2 < ni; j += 3) {
            float c[3][2];
            int down = 0;
            for (int e = 0; e < 3; ++e) {
                if (ix[j + e] + q.base >= nv) break;
                const auto& r = v[ix[j + e] + q.base].p;
                c[e][0] = r[0] * q.scale; c[e][1] = r[2] * q.scale;
                if (r[1] * q.scale > o.low[1] + 9) continue;
                ++down;
                if (o.foot[0] > o.foot[2]) { o.foot[0] = o.foot[2] = c[e][0]; o.foot[1] = o.foot[3] = c[e][1]; }
                for (int a = 0; a < 2; ++a) { o.foot[a] = (std::min)(o.foot[a], c[e][a]); o.foot[2 + a] = (std::max)(o.foot[2 + a], c[e][a]); }
            }
            if (down == 3) bears += .5f * std::fabs((c[1][0] - c[0][0]) * (c[2][1] - c[0][1]) - (c[2][0] - c[0][0]) * (c[1][1] - c[0][1]));
        }
        o.flat = bears > .22f * (o.foot[2] - o.foot[0]) * (o.foot[3] - o.foot[1]);
    }
    size_t k = 0;
    for (size_t at = 0; s && v && ix && m && at < nn && k < st.span.size(); ++k) {
        const std::string name(s + at, strnlen(s + at, nn - at));
        at += name.size() + 1;
        if (name=="nod_spout") st.spout = unsigned(st.file.first_prop+k);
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
    const int width=int(st.file.size+7)/8;
    std::vector<uint32_t> count(size_t(width)*width+1, 0);
    st.plat_list.clear();
    for (int pass = 0; pass < 2; ++pass) {
        for (uint32_t k = 0; k < st.plats.size(); ++k) {
            const Plat& q = st.plats[k];
            const auto lo = [&](int c) { return (std::max)(0, int(((std::min)(q.a[c], q.b[c]) - q.half) / 8192.f)); };
            const auto hi = [&](int c) { return (std::min)(width-1, int(((std::max)(q.a[c], q.b[c]) + q.half) / 8192.f)); };
            for (int i = lo(0); i <= hi(0); ++i) for (int j = lo(2); j <= hi(2); ++j) {
                uint32_t& c = count[size_t(i) * width + j];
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
void sort_triangles(const Mesh* m, size_t nm, const uint32_t* ix, const Vertex* v, const Mat* mats, size_t nt, std::vector<uint32_t>& out,
                    std::vector<Range>& range, std::vector<Range>& distant) {
    const auto of = [&](size_t mesh, uint32_t mat) {
        const uint32_t flags = mat < nt ? uint32_t(mats[mat].flags) : 0u;
        const bool prop = mesh >= st.file.first_prop && mesh < st.file.first_chunk;
        if (((flags & 1u) && prop) || (mesh >= st.file.first_chunk && flags == 32769u)) return Leaves;
        if (mat == 4 || mat == 5) return Windows;
        if (mat == 6) return Signs;
        return (flags & ~(2u | 14680064u)) ? Special : Plain;      // (how a picture is laid makes nothing special of it)
    };
    range.assign(nm * 2, Range());
    distant.assign(nm, Range());
    std::vector<uint8_t> kind;
    std::vector<uint32_t> soffit;
    out.clear();
    for (size_t i = 0; i < nm; ++i)
        for (int lod = 0; lod < (m[i].flags & 0x20000u ? 3 : 2); ++lod) {
            Range& r = lod == 2 ? distant[i] : range[2 * i + lod];
            if (lod == 1 && m[i].first[1] == m[i].first[0] && m[i].count[1] == m[i].count[0]) { r = range[2 * i]; continue; }
            r.first = uint32_t(out.size());
            r.base = int32_t(m[i].base);
            r.count = m[i].count[lod] / 3 * 3;
            const uint32_t* const t = ix + m[i].first[lod];
            kind.resize(r.count / 3);
            uint32_t n[Classes] = {};
            soffit.clear();
            for (uint32_t k = 0; k < r.count / 3; ++k) {
                const auto* q = t + 3 * k;
                const Vertex& a = v[m[i].base + q[2]];     // the last corner's number is the triangle's
                ++n[kind[k] = uint8_t(of(i, a.mat))];
                // The gable wall stops short of the bargeboards. From below one sees the back of the roof.
                constexpr unsigned slate = 25, tiles = 26;       // mesh.MATS
                if (i >= st.file.first_chunk && (a.mat == slate || a.mat == tiles) && a.n[1] > 0 && a.n[1] < 127)
                    soffit.insert(soffit.end(), {q[1], q[0], q[2]});
            }
            n[Plain] += uint32_t(soffit.size() / 3);
            r.at[0] = r.first;
            for (int c = 0; c < Classes; ++c) r.at[c + 1] = r.at[c] + n[c] * 3;
            uint32_t to[Classes];
            memcpy(to, r.at, sizeof to);
            out.resize(out.size() + r.count + soffit.size());
            for (uint32_t k = 0; k < r.count / 3; ++k) { memcpy(&out[to[kind[k]]], t + 3 * k, 12); to[kind[k]] += 3; }
            std::copy(soffit.begin(), soffit.end(), out.begin() + to[Plain]);
            r.count += uint32_t(soffit.size());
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
#include "city_sand_wash.inl"
#include "city_rate.inl"
#include "dive_light.inl" // JOY dive
#include "city_torch.inl" // JOY torch
#include "dagger_play_gl.inl" // DAGGER play
#include "parlour_gl.inl" // VENICE parlour
#include "chamber_gl.inl" // JOY chamber
void programs() {
    if (!st.film) program(st.p_ices,{shader(0x8B31,{ice_gl::vertex},"ices"),shader(0x8B30,{ice_gl::pixel},"ices")},"ices"); // VENICE parlour
    if (!st.film) program(st.p_silk,{shader(0x8B31,{play_gl::vertex},"silk"),shader(0x8B30,{play_gl::pixel},"silk")},"silk"); // DAGGER play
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
    if (!st.film) {
        wash_program();
        program(st.p_dive,{shader(0x8B31,{torch_vs},"dive"),shader(0x8B30,{dive_fs},"dive")},"dive"); // JOY dive
        program(st.p_torch, {shader(0x8B31,{torch_vs},"torch"),shader(0x8B30,{torch_fs},"torch")}, "torch"); // JOY torch
        program(st.p_plan, {ms, shader(0x8B30, {head, kIn.c_str(), plan_fs}, "city from above")}, "city from above");
        program(st.p_feet, {shader(0x8B31, {head, feet_vs}, "city fronts from above"), shader(0x8B30, {head, feet_fs}, "city fronts from above")}, "city fronts from above");
        program(st.p_bounce, {shader(0x91B9, {head, bounce_cs}, "city bounced light")}, "city bounced light");
        program(st.p_halo, {shader(0x8B31, {head, halo_vs}, "city light in the air"), shader(0x8B30, {head, halo_fs}, "city light in the air")}, "city light in the air");
        program(st.p_breaker, {shader(0x8B31, {head, shore_vs}, "beach"), shader(0x8B30, {head, shore_fs}, "beach")}, "beach");
        program(st.p_precip, {shader(0x8B31, {head, precip_vs}, "city rain and snow"), shader(0x8B30, {head, precip_fs}, "city rain and snow")}, "city rain and snow");
    }
    if (!st.film) {                                              // (whether this card can is not known yet)
        program(coarse.p_tally, {shader(0x91B9, {tally_cs}, "city squares")}, "city squares");
        program(coarse.p_rate, {shader(0x91B9, {rate_cs}, "city squares of the last picture")}, "city squares of the last picture");
    }
    program(st.p_cull, {shader(0x91B9, {head, cull}, "city culling")}, "city culling");
    program(st.p_prefix, {shader(0x91B9, {"#version 450 core\n", prefix}, "city lists")}, "city lists");
    program(st.p_bake, {shader(0x8B31, {head, bake_vs}, "city portraits"), shader(0x8B30, {head, bake_fs}, "city portraits")}, "city portraits");
    program(st.p_chips, {shader(0x8B31,{head,chips_vs},"chips"),shader(0x8B30,{head,chips_fs},"chips")},"GUNS");
    program(st.p_under, {shader(0x8B31, {head, under_vs}, "city shade under cars"), shader(0x8B30, {head, under_fs}, "city shade under cars")}, "city shade under cars");
}
bool programs_there() {
    if (!st.film) made.settle({&st.p_dive, &st.p_silk, &st.p_torch, &st.p_ices}); // DAGGER play, JOY torch, JOY dive
    made.settle({&st.p_solid, &st.p_cut, &st.p_wall, &st.p_plain, &st.p_dents, &st.p_windows, &st.p_special, &st.p_leaves, &st.p_settled, &st.p_spread,
                 &st.p_pane, &st.p_smesh, &st.p_sfront, &st.p_cull, &st.p_prefix, &st.p_bake, &st.p_under, &st.p_chips});
    if (!st.film) made.settle({&st.p_swash, &st.p_wash, &st.p_plan, &st.p_feet, &st.p_bounce, &st.p_halo, &st.p_breaker, &st.p_precip});
    if (!st.film && coarse.p_tally && coarse.p_rate) made.settle({&coarse.p_tally, &coarse.p_rate});
    st.split = true;
    for (GLuint p : {st.p_solid, st.p_cut, st.p_wall, st.p_plain, st.p_dents, st.p_windows, st.p_special, st.p_leaves, st.p_settled, st.p_spread}) if (!p) st.split = false;
    if (!st.split) { log("city: a program did not compile on this card (see above): Kingsmere is drawn the old way, with one large program; slower, the same picture"); if (!whole()) return false; }
    return st.p_pane && st.p_smesh && st.p_sfront && st.p_cull && st.p_prefix && st.p_bake;
}

// city.tex: two arrays of BC7 pictures with their mips, then the signs and posters (laras_home/city/textures.py). A film's set may name its
// pictures instead (film_pictures.h): after the head the names of both arrays, the signs and posters, then what it holds itself.
void load_gunfx(const wchar_t* folder) {
    FILE* f=nullptr;
    if(_wfopen_s(&f,(std::wstring(folder)+L"\\gunfx.dds").c_str(),L"rb")) return;
    uint32_t h[32];
    if(fread(h,4,32,f)==32 && h[0]==0x20534444 && h[1]==124 && h[3]==4096 && h[4]==4096 && h[21]==0x31495441) {
        std::vector<unsigned char> data(8<<20);
        if(fread(data.data(),1,data.size(),f)==data.size()) {
            gl.CreateTextures(TEX2D,1,&st.gunfx);
            gl.TextureStorage2D(st.gunfx,1,0x8DBB,4096,4096);
            gl.CompressedTextureSubImage2D(st.gunfx,0,0,0,4096,4096,0x8DBB,GLsizei(data.size()),data.data());
            gl.TextureParameteri(st.gunfx,0x2801,0x2601);
            fight::gun_sheet(true);
        }
    }
    fclose(f);
}
bool pictures(const wchar_t* folder) {
    load_gunfx(folder); // GUNS
    const std::wstring path = std::wstring(folder) + L"\\city.tex";
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") || !f) return false;
    uint32_t h[8] = {};
    constexpr unsigned kCityLayers = 512; // JOY net
    bool ok = fread(h, 4, 8, f) == 8 && (h[0] == 0x58455454 || h[0] == filmpics::kTex) && h[1] >= 64 && h[1] <= 4096 && h[2] >= 1 && h[2] <= kCityLayers && h[3] >= 1 && h[3] <= 13;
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
    if (!ok) log("city: city.tex refused (%u layers, limit %u); plain colours instead", h[2], kCityLayers);
    if (!lost.empty()) log("film: %ls draws without these pictures, they are not in trr_films\\pictures: %s", folder, lost.c_str());
    return ok;
}

// street.tex: the rooms behind the shop windows and what stands in them, then the dirt (laras_home/city/streetart.py).
constexpr int kArtSide = 1024, kArtMips = 11;
void art_room(GLuint& t, uint32_t n, GLenum format) {
    gl.CreateTextures(ARRAY2D, 1, &t);
    gl.TextureStorage3D(t, kArtMips, format, kArtSide, kArtSide, GLsizei(n));
    gl.TextureParameteri(t, 0x2801, 0x2703);
    gl.TextureParameteri(t, 0x2800, 0x2601);
    gl.TextureParameterf(t, 0x84FE, 8.f);
    if (n > 2) for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(t, e, 0x812F);
}
void street_art(const wchar_t* folder) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, (std::wstring(folder) + L"\\street.tex").c_str(), L"rb") || !f) return;
    uint32_t h[8] = {};
    // street_print.py and fit_s_print2.py can add runs of printed sheets after the rooms and displays.
    constexpr unsigned kStreetLayers = 192; // JOY net
    bool ok = fread(h, 4, 8, f) == 8 && h[0] == 0x54525453 && h[1] == 1024 && h[2] >= 60 && h[2] <= kStreetLayers && h[3] == 2 && h[4] == 11;
    std::vector<uint8_t> data;
    auto array = [&](GLuint& t, uint32_t n, GLenum format) {
        art_room(t, n, format);
        for (uint32_t m = 0; m < h[4] && ok; ++m) {
            const GLsizei w = (std::max)(1, int(h[1] >> m)), b = (w + 3) / 4;
            data.resize(size_t(b) * b * 16 * n);
            ok = fread(data.data(), 1, data.size(), f) == data.size();
            if (ok) gl.CompressedTextureSubImage3D(t, GLint(m), 0, 0, 0, w, w, GLsizei(n), format, GLsizei(data.size()), data.data());
            st.art_size += data.size();
        }
    };
    if (ok) { array(st.art, h[2], 0x8E8D); array(st.dirt, h[3], 0x8E8C); }
    st.art_path = std::wstring(folder) + L"\\street.tex";
    st.art_layers[0] = h[2]; st.art_layers[1] = h[3];
    if (!ok) st.art_size = 0;
    fclose(f);
    if (ok) { st.art_has[0] = int(h[5]); st.art_has[1] = int(h[6]); st.art_has[2] = int(h[7]); }
    else log("city: street.tex refused (%u layers, limit %u); the shops keep their drawn rooms", h[2], kStreetLayers);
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
#include "city_rest.inl"

void bind_all() {
    const GLuint block[] = {st.frame, st.tables, st.mats, st.air}, b[] = {st.facades, st.things, st.meshes, st.cells};
    for (GLuint i = 0; i < 4; ++i) { gl.BindBufferBase(UBO, 8 + i, block[i]); gl.BindBufferBase(SSBO, 9 + i, b[i]); }
    gl.BindBufferBase(SSBO, 13, st.sills);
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

constexpr size_t kLent = 2, kAloft = 48;           // rows behind the file's own: guest_lamps(); and those only seen in the air: air_lamps()
constexpr int lampSide = 128; // JOY grid. Match Lit in all four passes.
constexpr size_t kCellLamps = 24;                // slot 0 = count, slots 1..23 = nearest lamps per 8-block square
// beyond: a lamp that stands outside the squares is written into the nearest of them, for there the shader looks for whoever stands outside.
void light_squares(const Lamp* l, size_t n, bool own = false, bool beyond = false) {
    constexpr int side = lampSide;
    constexpr float cell = 8 * 1024.f;
    const auto in = [&](int c) { return beyond ? (std::max)(0, (std::min)(side - 1, c)) : c; };
    const auto near_ = [&](float a) { return beyond ? (std::max)(0.f, (std::min)(side * cell, a)) : a; };
    std::vector<uint32_t> grid(size_t(side) * side * kCellLamps, 0xFFFFFFFFu);
    std::vector<float> dist(grid.size(), 1e30f);
    for (size_t c = 0; c < size_t(side) * side; ++c) grid[c * kCellLamps] = 0u;
    for (size_t i = 0; i < n; ++i) {
        const float r2 = l[i].reach * l[i].reach;
        if (r2 <= 0.f) continue;
        const int x0 = in(int((l[i].x - l[i].reach) / cell)), x1 = in(int((l[i].x + l[i].reach) / cell));
        const int z0 = in(int((l[i].z - l[i].reach) / cell)), z1 = in(int((l[i].z + l[i].reach) / cell));
        for (int x = (std::max)(0, x0); x <= (std::min)(side - 1, x1); ++x)
            for (int z = (std::max)(0, z0); z <= (std::min)(side - 1, z1); ++z) {
                const float ex = (x + .5f) * cell - near_(l[i].x), ez = (z + .5f) * cell - near_(l[i].z);
                const float ax = (std::max)(fabsf(ex) - cell * .5f, 0.f), az = (std::max)(fabsf(ez) - cell * .5f, 0.f);
                if (!beyond && ax * ax + az * az > r2) continue;
                const float d = (ax * ax + az * az + .15f * (ex * ex + ez * ez)) / r2;
                const size_t at = (size_t(x) * side + z) * kCellLamps;
                size_t k = kCellLamps - 1;
                if (dist[at + k] <= d) continue;
                while (k > 1 && dist[at + k - 1] > d) { dist[at + k] = dist[at + k - 1]; grid[at + k] = grid[at + k - 1]; --k; }
                dist[at + k] = d;
                grid[at + k] = uint32_t(i);
                if (grid[at] < kCellLamps - 1) ++grid[at];
            }
    }
    std::vector<Lamp> rows(n + kLent + kAloft);
    if (n) memcpy(rows.data(), l, n * sizeof(Lamp));
    st.lamps = buffer(rows.data(), rows.size() * sizeof(Lamp), DYNAMIC);
    st.lit = buffer(grid.data(), grid.size() * 4, DYNAMIC);
    if (own) { st.grid.swap(grid); st.lamps_n = n; st.lent.clear(); st.lent_at.clear(); }
}
// Decks lie over one another: round the liner they are chosen again on every deck.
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
    const auto clip = [&](float v) { return (std::min)((std::max)(int(v / cell), 0), lampSide-1); };
    std::vector<uint32_t> near_by;
    for (size_t i = 0; i < n; ++i) {
        const bool hers = i >= s.lamp && i < size_t(s.lamp) + s.lamps, under = hers && i >= s.inner;
        if (hers && !(st.there && st.lit_up)) continue;
        if (under && fabsf(l[i].y - y) > (l[i].y < tide::sea(l[i].x,l[i].z) ? 10.f : 3.f) * metre) continue;
        const float x = l[i].x, z = l[i].z, reach = l[i].reach;
        if (x + reach > lo[0] && x - reach < hi[0] && z + reach > lo[1] && z - reach < hi[1])
            near_by.push_back(uint32_t(i));
    }
    for (int x = clip(lo[0]); x <= clip(hi[0]); ++x)
        for (int z = clip(lo[1]); z <= clip(hi[1]); ++z) {
            uint32_t best[kCellLamps];
            float dist[kCellLamps];
            std::fill(best, best + kCellLamps, 0xFFFFFFFFu);
            std::fill(dist, dist + kCellLamps, 1e30f);
            best[0] = 0u;
            for (uint32_t i : near_by) {
                const float ex = (x + .5f) * cell - l[i].x, ez = (z + .5f) * cell - l[i].z;
                const float dx = (std::max)(fabsf(ex) - cell / 2, 0.f), dz = (std::max)(fabsf(ez) - cell / 2, 0.f);
                const float r2 = l[i].reach * l[i].reach;
                const float d = (dx * dx + dz * dz + .15f * (ex * ex + ez * ez)) / r2 * (i >= s.inner && i < s.lamp + s.lamps ? .3f : 1.f);
                if (dx * dx + dz * dz > r2 || d >= dist[kCellLamps - 1]) continue;
                size_t k = kCellLamps - 1;
                while (k > 1 && dist[k - 1] > d) { dist[k] = dist[k - 1]; best[k] = best[k - 1]; --k; }
                dist[k] = d;
                best[k] = i;
                if (best[0] < kCellLamps - 1) ++best[0];
            }
            gl.NamedBufferSubData(st.lit, GLintptr(size_t(x) * lampSide + z) * GLintptr(kCellLamps * 4), GLintptr(kCellLamps * 4), best);
            if (st.grid.size() >= lampSide * lampSide * kCellLamps) { memcpy(&st.grid[(size_t(x) * lampSide + z) * kCellLamps], best, kCellLamps * 4); st.lent_stale = true; }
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
        if (d < far_things) {
            add(c[i].things, 0);
            if (st.goods) add(st.goods + 2 * i, 0);
            if (st.bloom) add(st.bloom + 2 * i, 0); // JOY bloom
            use(u + st.uses_at[2 * i + 1], u + st.uses_at[2 * i + 2]);
        }
        if (chunks) ++*chunks;
    }
    if (movers && st.moving && far_things > 0 && !st.asleep) {
        const uint32_t all[2] = {0, st.moving};
        add(all, 1u << 30);
        use(st.moved.data(), st.moved.data() + st.moved.size());
    } else if (!movers && st.roof_moving && far_things > 0 && !st.asleep) {
        const uint32_t roofs[2] = {0, st.roof_moving};
        add(roofs, 1u << 30);
        use(st.roof_moved.data(), st.roof_moved.data() + st.roof_moved.size());
    }
    size_t nm = 0;
    const auto* m = st.file.get<Mesh>("MESH", nm);
    // Walls first, for they hide the most; leaves after everything solid; meshes with windows one sees through last.
    const auto kind = [&](uint32_t id) {
        return m[id].flags >> 3 & 1u ? 4 : st.tree[id] ? 3 : id < st.modules_n ? 0 : st.uses_moved[id] ? 2 : 1;
    };
    // Keep the middle level while any copy can need it. The card still makes
    // the fine choice per instance. A displaced copy keeps its middle level.
    size_t nt = 0;
    const auto* th = st.file.get<Thing>("THNG", nt);
    const auto distant = [&](uint32_t id) {
        if (!(m[id].flags & 0x20000u) || st.uses_moved[id]) return false;
        const float d = m[id].edge[1] / (std::max)(.001f, rule[3]) + m[id].r;
        for (uint32_t i : st.detail[id]) {
            const float x = float(th[i].p[0] - cam[0]) - eye[0], z = float(th[i].p[2] - cam[2]) - eye[2];
            if (x * x + z * z <= d * d) return false;
        }
        return true;
    };
    for (int k = 0; k < 5; ++k) {
        to.at[k] = unsigned(cmds.size());
        for (uint32_t id : used) {
            if (kind(id) != k) continue;
            slot[id] = uint32_t(cmds.size() / 2 + 1);
            const bool far_ = distant(id);
            which.push_back(far_ ? id + uint32_t(nm) : id);
            cmds.push_back(st.clean[2 * id]);
            if (far_) {
                const Range& r = st.distant[id];
                cmds.push_back({r.count, 0, r.first, r.base, 0});
            } else cmds.push_back(st.clean[2 * id + 1]);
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
        for (size_t i = 0; i < cmds.size(); ++i) {
            const size_t k = which[i / 2];
            const Range& r = k < nm ? st.range[k * 2 + i % 2] : i % 2 ? st.distant[k - nm] : st.range[(k - nm) * 2];
            parts.push_back(part_of(r, list, 0, 0));
        }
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
#include "city_bounce.inl"
#include "dive_gl.inl" // JOY dive
#include "city_torch_draw.inl" // JOY torch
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
#ifdef WITH_BEASTS
#include "beasts_gl.inl"
#endif
#include "hill_look.inl" // JOY look
#include "litter_gl.inl" // JOY leaves
#include "city_far.inl"
#include "city_shore.h"
#include "swash_gl.inl" // JOY swash
#include "snow_bed.inl"
#include "flats_gl.inl" // JOY flats
// The render thread receives the same two steps as the shoes in people().
void sand_steps(const Person* list,unsigned count) {
    for (unsigned i=0;i<count;i++) if (list[i].now.act==ActDog) { // JOY flats
        auto p=list[i].now.p; shore::dog(p[0],p[1],p[2]);
    }
    if (litter::active || snowmarks::on()) for (unsigned i=0;i<count;i++) { // JOY leaves
        const auto& a=list[i].now;
        if (a.act!=ActWalk && a.act!=ActHurry && a.act!=ActRun && a.act!=ActDog) continue;
        float stride=a.act==ActRun ? .97f : a.act==ActDog ? .31f : .67f;
        if (int(a.walked/stride)!=int(list[i].was.walked/stride))
            litter::step(a.p[0],a.p[1],a.p[2],a.yaw,a.act==ActDog,a.act==ActRun), snowmarks::step(a.p[0],a.p[1],a.p[2],a.yaw,int(a.walked/stride),a.act==ActDog,a.act==ActRun);
    }
    // More than one party can arrive before draw(). Only wash consumes
    // this queue, after all the lists have been gathered.
    if (!st.wash || st.shore_at[0][2]<1.5f) { st.pressed=0; return; }
    for (unsigned i=0;i<count && st.pressed<64;i++) {
        const PersonState& a=list[i].now;
        if (a.p[1]>-1280.f || !st.beach.covers(a.p[0],a.p[2])) continue;
        if (a.act!=ActWalk && a.act!=ActHurry && a.act!=ActRun && a.act!=ActDog) continue;
        const float step=a.act==ActRun ? .97f : a.act==ActDog ? .31f : .67f;
        const int which=int(a.walked/step);
        if (which==int(list[i].was.walked/step)) continue;
        const float side=which&1 ? 44.f : -44.f;
        float* mark=st.steps[st.pressed++];
        mark[0]=a.p[0]+side*cosf(a.yaw);
        mark[1]=a.p[1];
        mark[2]=a.p[2]-side*sinf(a.yaw);
        if (auto at=swash::at(mark[0],mark[2]); at.valid && at.depth>.003f && a.p[1]<at.surface+40)
            swash::push(mark[0],mark[2],sinf(a.yaw),cosf(a.yaw),a.act==ActDog ? .19f : .34f); // JOY swash
        mark[3]=a.act==ActDog ? 20.f+atan2f(sinf(a.yaw),cosf(a.yaw)) : atan2f(sinf(a.yaw),cosf(a.yaw));
        flats::step(mark[0],mark[2],mark[3],st.wash_at); // JOY flats
    }
}
void sea_cues(float (&out)[11][4]) { memcpy(out,st.foam,sizeof out); }
void shore(float (&at)[3][4]) {
    if (st.shore_map) {
        gl.BindTextureUnit(83,st.shore_map);
        gl.BindSampler(83,0);
    }
    memcpy(at,st.shore_at,sizeof at);
    if (bank.ready) { bank.bind(); at[0][2]=3+bank.blend; } // JOY swash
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
    st.fleet = load_fleet();
    if (!st.film) st.shore_map = load_shore(folder);
    spans();                                                    // as long as the corners are here
    const auto* v = f.get<Vertex>("VERT", n);
    st.vb = buffer(v, n * sizeof(Vertex));
    const auto* ix = f.get<uint32_t>("INDX", n);
    const Mesh* m = f.get<Mesh>("MESH", nm);
    {
        size_t nt = 0;
        const auto* mt = f.get<Mat>("MTAB", nt);
        std::vector<uint32_t> sorted;
        sort_triangles(m, nm, ix, v, mt, nt, sorted, st.range, st.distant);
        st.ib = buffer(sorted.data(), sorted.size() * 4);
        st.index_size = sorted.size() * 4;
    }
    for (int i = 0; i < 2; ++i) {                              // a hundred megabytes that only the card asks for; shape() knows where they were
        size_t bytes = 0;
        const uint8_t* const at = f.get<uint8_t>(i ? "INDX" : "VERT", bytes);
        st.from[i] = uint64_t(at - f.raw.data());
        st.heavy[i] = bytes;
    }
    st.path = std::wstring(folder) + L"\\city.trc";
    st.length = f.raw.size();
    grain::load(f);
    if(!st.film) gun_fronts(f); // GUNS
    shed(st.file.raw, 32, st.file.count, {"VERT", "INDX"});
    if (!st.hill.load(f)) { why="bad HILL"; close(); return false; }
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
            else if (own[k].flags & 0x10000u) { st.tree[k] = 1; }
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
    std::fill_n(st.floating,7,-1);
    for (size_t i=0;i<n;++i) {
        const float* p=th[i].p;
        const int id=tide::mooring(p[0],p[1],p[2]);
        if (id>=0) st.floating[id]=int(i);
    }
    size_t drains = 0;
    const auto* dr = f.get<uint32_t>("G3DR", drains);
    for (size_t i = 0; i < 3; ++i) {
        st.drain[i] = {};
        if (dr && i < drains && dr[i] < things)
            st.drain[i] = {dr[i], th[dr[i]].p[0], th[dr[i]].p[2], true};
    }
    st.detail.assign(nm, {});
    for (uint32_t i = 0; i < things; ++i)
        if (m[th[i].mesh].flags & 0x20000u) st.detail[th[i].mesh].push_back(i);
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
    {                                                           // goods/wares/back-shelf sheet layers + shops2_sheet + big2_sheet
        const char* names[10] = {"goods", "wares", "goods_food", "goods_misc", "goods_back_a", "goods_back_b", "goods_back_c", "goods_back_d", "shops2_sheet", "big2_sheet"};
        float layers[10] = {-1.f, -1.f, -1.f, -1.f, -1.f, -1.f, -1.f, -1.f, -1.f, -1.f};
        float tg_mat = -1.f, tg_layer = -1.f;
        size_t nms = 0;
        const char* ms = f.get<char>("MATS", nms);
        size_t mid = 0;
        for (size_t at = 0; ms && at < nms && mid < nt; ++mid) {
            const size_t l = strnlen(ms + at, nms - at);
            for (int k = 0; k < 10; ++k) if (strlen(names[k]) == l && !memcmp(ms + at, names[k], l)) layers[k] = mt[mid].layer;
            if (l == 11 && !memcmp(ms + at, "tree_ground", 11)) { tg_mat = float(mid); tg_layer = mt[mid].layer; }
            at += l + 1;
        }
        for (int k = 0; k < 4; ++k) {
            table[4 + 4 * (8 + k) + 2] = layers[2 * k];
            table[4 + 4 * (8 + k) + 3] = layers[2 * k + 1];
        }
        table[4 + 4 * 12 + 2] = layers[8];
        table[4 + 4 * 13 + 2] = tg_mat;
        table[4 + 4 * 13 + 3] = tg_layer;
        table[4 + 4 * 12 + 3] = layers[9];
    }
    st.tables = buffer(table.data(), table.size() * 4);
    std::vector<Mat> mats(256);
    memcpy(mats.data(), mt, nt * sizeof(Mat));
    st.mats = buffer(mats.data(), mats.size() * sizeof(Mat));
    size_t nw = 0;
    const auto* wares = f.get<uint32_t>("G3WD", nw);
    const uint32_t empty[40] = {};
    bool ok = wares && nw >= 40;
    for (unsigned i = 0; ok && i < 40; i += 4)
        ok = wares[i+1] <= wares[i+2] && wares[i+2] <= (nw-40)/4 && (wares[i+2]-wares[i+1])%3 == 0;
    st.sills = ok ? buffer(wares, nw * 4) : buffer(empty, sizeof empty);
    size_t nl = 0;
    const auto* lamps = f.get<Lamp>("LAMP", nl);
    light_squares(lamps, lamps ? nl : 0, true);

    size_t ships = 0;
    st.ship = f.get<Ship>("SHIP", ships);
    st.there = st.lit_up = true;
    st.deck = 1 << 20;
    size_t ngoods = 0;
    st.goods = f.get<uint32_t>("GDS3", ngoods);
    if (ngoods != 2 * nc) st.goods = nullptr;
    for (size_t i = 0; st.goods && i < nc; ++i) {
        const uint32_t* extra = st.goods + 2 * i;
        if (extra[0] > things || extra[1] > things - extra[0]) st.goods = nullptr;
    }
    st.bloom = bloom_spans(f, nc, things); // JOY bloom
    st.uses_at.assign(1, 0);
    for (size_t i = 0; i < nc; ++i)
        for (int part = 0; part < 2; ++part) {
            const size_t from = st.uses.size();
            const uint32_t* span = part ? ch[i].things : ch[i].cells;
            for (uint32_t k = span[0]; k < span[0] + span[1]; ++k) {
                const uint32_t mesh = part ? th[k].mesh : g[k];
                if (part || mesh != 0xFFFF) st.uses.push_back(mesh);
            }
            if (part && st.goods) {
                const uint32_t* extra = st.goods + 2 * i;
                for (uint32_t k = 0; k < extra[1]; ++k) st.uses.push_back(th[extra[0] + k].mesh);
            }
            if (part && st.bloom) { // JOY bloom
                const auto* extra = st.bloom + 2 * i;
                for (uint32_t k = 0; k < extra[1]; ++k) st.uses.push_back(th[extra[0] + k].mesh);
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
    gl.CreateSamplers(1, &st.shadow_raw);
    gl.SamplerParameteri(st.shadow_raw, 0x884C, 0);
    gl.SamplerParameteri(st.shadow_raw, 0x2801, 0x2600);
    gl.SamplerParameteri(st.shadow_raw, 0x2800, 0x2600);
    for (GLenum e : {0x2802u, 0x2803u}) gl.SamplerParameteri(st.shadow_raw, e, 0x812F);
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
            else if (!st.film) coarse.side = wide;
        }
        for (int e = 0; e < 16 && gl.GetError(); ++e) {}
    }
    st.textures = pictures(folder);
    if (!st.film) street_art(folder);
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
#ifdef WITH_BEASTS
    if (!st.film) beasts::openCloth(folder);
#endif
    if (!st.film) downs::start(folder, load);
    if (!st.film) hillside::start(folder, load); // JOY look
    if (of_whom==two && !st.film && litter::enabled) litter_gl::start(folder,load); // JOY leaves
    if (of_whom==two && !st.film) snow_bed::start(load);
    size_t samples = 0;
    if (of_whom==two && !st.film) flats_gl::start(load); // JOY flats
    st.beach.read(st.file); // JOY flats
    if (st.beach.y) samples=sand::Grid::rows*(st.beach.outer.y ? sand::Shore::width : sand::Grid::cols);
    if (!st.film && st.beach.y) tide::sound(st.beach);
    if (st.beach.y && st.shore_map && st.p_wash) {
        bank.open(load); // JOY swash
        gl.CreateTextures(TEX2D,1,&st.wash);
        gl.TextureStorage2D(st.wash,1,0x8814,576,1024);
        for (GLenum e : {0x2801u,0x2800u}) gl.TextureParameteri(st.wash,e,0x2601);
        for (GLenum e : {0x2802u,0x2803u}) gl.TextureParameteri(st.wash,e,0x812F);
    }
    if (st.beach.y) log("city: foreshore %zu samples, %s", samples, st.wash ? "last wave on" : "last wave off");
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
    if (!st.film) for (int i=0;i<7;++i) if (st.floating[i]>=0) {
        const float y=tide::built+tide::rise(i);
        gl.NamedBufferSubData(st.things,GLintptr(size_t(st.floating[i])*sizeof(Thing)+sizeof(float)),4,&y);
    }
    snow_bed::things(list, n);
    struct Row { float p[4], q[4]; uint32_t mesh, tint, seed, flags; };
    static_assert(sizeof(Row) == 48, "Moving in city_shaders.h");
    static std::vector<Row> rows;
    rows.clear();
    st.moved.clear();
    st.roof_moved.clear();
    st.heads.clear();
    uint64_t rhash = 14695981039346656037ull;
    // Partition roof/awning movers (flags & 0x8000u) first so the overhead shelter map (tOver) can include them.
    for (int pass = 0; pass < 2; ++pass) {
        for (unsigned i = 0; i < n && rows.size() < kMovers; ++i) {
            const Moving& m = list[i];
            const bool roof = (m.flags & 0x8000u) != 0;
            if (roof != (pass == 0)) continue;
            const uint32_t k = m.mesh + st.file.first_prop;
            if (k < st.file.first_prop || k >= st.file.first_chunk) continue;
            if (std::find(st.moved.begin(), st.moved.end(), k) == st.moved.end()) st.moved.push_back(k);
            if (roof) {
                if (std::find(st.roof_moved.begin(), st.roof_moved.end(), k) == st.roof_moved.end()) st.roof_moved.push_back(k);
                const uint32_t hx = uint32_t(int(m.p[0] * .05f)), hz = uint32_t(int(m.p[2] * .05f));
                rhash = (rhash ^ k ^ (uint64_t(hx) << 16) ^ (uint64_t(hz) << 36)) * 1099511628211ull;
            }
            st.uses_moved[k] = 1;
            const uint32_t fl = m.flags & ~0x8000u;
            rows.push_back({{m.p[0], m.p[1], m.p[2], m.scale}, {m.q[0], m.q[1], m.q[2], m.q[3]}, k, m.tint, m.seed, fl});
            if (!(fl & 35u) || m.mesh >= st.span.size() || st.span[m.mesh].front <= 0) continue;
            const float x = m.q[0], y = m.q[1], z = m.q[2], w = m.q[3];
            const float way[3] = {-2 * (x * z + w * y), -2 * (y * z - w * x), -(1 - 2 * (x * x + y * y))}, nose = st.span[m.mesh].front;
            st.heads.push_back({{m.p[0] + way[0] * nose, m.p[1] + way[1] * nose + 280, m.p[2] + way[2] * nose}, {way[0], way[1], way[2]}, nose - st.span[m.mesh].rear, fl & 35u});
        }
        if (pass == 0) st.roof_moving = unsigned(rows.size());
    }
    if (rhash != st.roof_hash) { st.roof_hash = rhash; st.over_there = false; }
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
    for (auto& d : st.drain) if (d.row == thing) d.wet = !on;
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
bool under_town = false;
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
        if ((t[i].flags & st.ship->flag) && t[i].p[0] > 440.f * 1024.f && t[i].p[2] > 150.f * 1024.f && t[i].p[2] < 300.f * 1024.f)
            hide(unsigned(i), !there || (!lit && (t[i].flags & st.ship->lit)));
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
#include "city_actor_gl.inl"
static void glow_of(const View& v, const float at[3], float sunlit, float* rgb, bool with_lent) {
    const auto mix = [](float a, float b, float f) { return a + (b - a) * f; };
    const float open = sky_over(at[0], at[1], at[2]), day = 1.f - v.night;
    static const float noon[3] = {.33f, .40f, .50f}, dark[3] = {.030f, .040f, .068f}, low_cloud[3] = {.062f, .052f, .046f}, wet[3] = {.33f, .36f, .41f}, sun[3] = {1.34f, 1.20f, .98f}, low[3] = {1.5f, .72f, .32f};
    float sum[3];
    for (int k = 0; k < 3; ++k) {
        const float sky = mix(mix(noon[k], dark[k], v.night), wet[k] * day + low_cloud[k] * v.night, v.rain);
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
        const float arch = .20f + .80f * (std::min)(1.f, (std::max)(0.f, (.35f - up) / .55f));
        const float e = v.lamps * 1.05f * k * k * (a.power < 0 ? -a.power * arch * .58f / (1.f + l2 / (5200.f * 5200.f)) : cone * cone * (3 - 2 * cone) * a.power / (1.f + l2 / (1900.f * 1900.f)));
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
    if (!st.ok || st.film || st.own_lamps[0] || st.grid.size() < lampSide * lampSide * kCellLamps) return;
    static std::vector<Lamp> now; // JOY night
    now.clear(); // JOY night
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
    for (uint32_t c : st.lent_at) gl.NamedBufferSubData(st.lit, GLintptr(c) * GLintptr(kCellLamps * 4), GLintptr(kCellLamps * 4), &st.grid[size_t(c) * kCellLamps]);
    st.lent_at.clear();
    st.lent.swap(now);
    if (st.lent.empty()) return;
    gl.NamedBufferSubData(st.lamps, GLintptr(st.lamps_n * sizeof(Lamp)), st.lent.size() * sizeof(Lamp), st.lent.data());
    constexpr float cell = 8 * 1024.f;
    for (int x = 0; x < lampSide; ++x) for (int z = 0; z < lampSide; ++z) {
        uint32_t row[kCellLamps];
        std::fill(row, row + kCellLamps, 0xFFFFFFFFu);
        size_t k = 1;
        for (size_t i = 0; i < st.lent.size(); ++i) {
            const Lamp& a = st.lent[i];
            const bool in_x = (x == 0 || a.x + a.reach > x * cell) && (x == lampSide-1 || a.x - a.reach < (x + 1) * cell);
            const bool in_z = (z == 0 || a.z + a.reach > z * cell) && (z == lampSide-1 || a.z - a.reach < (z + 1) * cell);      // (the edge's squares serve what lies beyond)
            if (in_x && in_z) row[k++] = uint32_t(st.lamps_n + i);
        }
        if (k == 1) continue;
        const uint32_t c = uint32_t(x * lampSide + z);
        const size_t have = st.grid[size_t(c) * kCellLamps];
        for (size_t i = 1; i <= have && k < kCellLamps; ++i) row[k++] = st.grid[size_t(c) * kCellLamps + i];
        row[0] = uint32_t(k - 1);
        gl.NamedBufferSubData(st.lit, GLintptr(c) * GLintptr(kCellLamps * 4), GLintptr(kCellLamps * 4), row);
        st.lent_at.push_back(c);
    }
}
// Lamps that go about: they light nothing, but one sees them from afar and in the fog.
void air_lamps(const View& v, const GuestLamp* list, size_t n) {
    st.aloft = 0;
    if (!st.ok || st.film || st.own_lamps[0] || v.lamps <= .01f) return;
    static std::vector<Lamp> now;
    now.clear();
    for (size_t i = 0; i < n && now.size() < kAloft; ++i) {
        const GuestLamp& a = list[i];
        now.push_back({float(a.at[0] - st.origin[0]), float(st.origin[1] - a.at[1]), float(a.at[2] - st.origin[2]), a.reach, a.rgb[0], a.rgb[1], a.rgb[2], a.power});
    }
    if (now.empty()) return;
    gl.NamedBufferSubData(st.lamps, GLintptr((st.lamps_n + st.lent.size()) * sizeof(Lamp)), now.size() * sizeof(Lamp), now.data());
    st.aloft = now.size();
}
bool hold(float* box, bool all, float* scour) { // JOY dive
    if (!st.ok || (!all && !ship_there())) return false;
    size_t n = 0;
    const auto* d = st.file.get<Deep>("DEEP", n);
    // JOY dive: leave the bed intact between the berth and the wreck.
    if (n>=dive::rows*dive::cols && d[n-1].pad==dive::stamp) {
        const auto& last=d[n-1];
        n-=dive::rows*dive::cols;
        if (scour) {
            scour[0]=float(d[n].x0+st.origin[0]); scour[1]=float(d[n].z0+st.origin[2]);
            scour[2]=float(last.x1+st.origin[0]); scour[3]=float(last.z1+st.origin[2]);
        }
    }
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
bool lamp_lists(unsigned& lamps, unsigned& lit) { lamps = st.lamps; lit = st.lit; return st.ok && st.lamps && st.lit; }
void look_down(double until) { st.over_until = (std::max)(st.over_until, decltype(st.over_until)(until)); }
void lend(double* origin) {
    for (int i = 0; i < 3; ++i) origin[i] = st.origin[i];
    if (!st.ok) return;
    bind_all();
    const GLuint tex[] = {st.colour, st.shape, st.sky, st.shadow, st.module[0], st.module[1], st.module[2], st.signs, st.posters};
    for (int i = 0; i < kTexUnits; ++i) { gl.BindTextureUnit(GLuint(kFirstTex + i), tex[i]); gl.BindSampler(GLuint(kFirstTex + i), 0); }
    if (st.shadow && st.shadow_raw) { gl.BindTextureUnit(85, st.shadow); gl.BindSampler(85, st.shadow_raw); }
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
            for (uint32_t c : st.lent_at) gl.NamedBufferSubData(st.lit, GLintptr(c) * GLintptr(kCellLamps * 4), GLintptr(kCellLamps * 4), &st.grid[size_t(c) * kCellLamps]);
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
    if (st.ok && st.beach.y) {
        const float a = float(x-st.origin[0]), b = float(z-st.origin[2]);
        if (st.beach.covers(a,b) && st.beach.at(a,b)>=tide::sea(a,b) && lies(x,z)==4) return st.beach.at(a,b);
    }
    size_t n = 0;
    const auto* h = st.ok ? st.file.get<int16_t>("HGHT", n) : nullptr;
    const int side = int(st.file.size) * 2 + 1;
    if (!h || n != size_t(side) * side) return 0.f;
    const float hx=float(x-st.origin[0]), hz=float(z-st.origin[2]);
    if (st.hill.inside(hx/512,hz/512)) return st.hill.at(hx,hz);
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
    const int surface = s[size_t(i) * side + j];
    if (surface==6 || surface==4) { // JOY tide
        const float a=float(x-st.origin[0]), b=float(z-st.origin[2]);
        if (st.beach.covers(a,b)) return st.beach.at(a,b)>=tide::sea(a,b) ? 4 : 6;
    }
    return surface;
}
float bed(float u, float v) {
    size_t n = 0;
    const auto* d = st.file.get<Deep>("DEEP", n);
    return dive::bed(d,n,u,v,st.beach.at(u,v)); // JOY dive
}
bool under_bed(float x, float y, float z) {
    return st.ok && float(st.origin[1]) - y < bed(float(x - st.origin[0]), float(z - st.origin[2])) - 300;
}
float own_light(float x, float up, float z) { const double at[3] = {x, up, z}; return dive_depth(at); }
bool sunk(float x, float y, float z) {
    const int s = lies(x, z);
    const float up = float(st.origin[1]) - y;
    if (s < 0 || up > tide::sea(float(x-st.origin[0]),float(z-st.origin[2])) || !((s & 32) || (s & 7) == 6)) return false;
    if (up < bed(float(x - st.origin[0]), float(z - st.origin[2])) - 300) return false;       // a railway under the river
    float dry[4];
    return !(hold(dry) && x > dry[0] && z > dry[1] && x < dry[2] && z < dry[3]);
}
bool ground(float x, float y, float z, Ground& out) {
    const int s = lies(x, z);                               // outside the city only the roads into it are ours
    if (s < 0 && (!st.ok || st.plat_cell.empty())) return false;
    const float up = float(st.origin[1]) - y;
    const bool below = s >= 0 && (s & 32) && up < -kDeck;   // under a bridge
    out.water = s >= 0 && (below || (s & 7) == 6) && up > bed(float(x - st.origin[0]), float(z - st.origin[2])) - 300;
    out.surface = s >= 0 && below ? 6 : s & 7;
    if (s < 0) { out.height = -1e9f; out.built = false; } else
    out.height = out.surface == 6 ? bed(float(x - st.origin[0]), float(z - st.origin[2])) :
        height(x, z) - (s & 8 ? 48.f : 0.f);
    out.built = !out.water && (s & 16);
    const float p[2] = {float(x - st.origin[0]), float(z - st.origin[2])};
    const int width=int(st.file.size+7)/8;
    const auto square = [width](float q) { return unsigned((std::min)((std::max)(int(q), 0) >> 13, width-1)); };
    const unsigned cell = square(p[0]) * width + square(p[1]);
    bool closed = false, let = false, on = false;
    if (cell + 1 < st.plat_cell.size())
        for (unsigned k = st.plat_cell[cell]; k < st.plat_cell[cell + 1]; ++k) {
            if (st.ship && !st.there && st.plat_list[k] + st.ship->floors >= st.plats.size()) continue;
            const Plat& q = st.plats[st.plat_list[k]];
            const float d[2] = {q.b[0] - q.a[0], q.b[2] - q.a[2]}, l2 = d[0] * d[0] + d[1] * d[1];
            const float r[2] = {p[0] - q.a[0], p[1] - q.a[2]}, t = (r[0] * d[0] + r[1] * d[1]) / l2;
            if (t < 0.f || t > 1.f) continue;
            const float side = r[0] * d[1] - r[1] * d[0];
            if (side * side > q.half * q.half * l2) continue;
            const float top = q.a[1] + (q.b[1] - q.a[1]) * t + (tide::deck(q) ? tide::rise(0) : 0.f);
            if (q.surface & 1024) {         // as floor_at of city_physics.cpp has it
                if (closed || (on && !let) || up < top - q.thick || up > top + q.pad[0] || (let && top < out.height)) continue;
                let = true;
            } else if (q.surface & 512) {
                if (up < top - q.thick || up > (std::min)(q.a[1],q.b[1]) + q.pad[0] || (closed && top < out.height)) continue;
                closed = true;
            } else if (closed || up < top - q.thick || ((q.surface & 256) ? up > top + 3000.f : top < out.height)) continue;
            out.height = top;
            on = true;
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
void rest(bool below, bool both, size_t most) {
    if (!st.ok || st.film) return;
    if (!below || both) {
        st.idle = 0;
        bring_back(below || both ? most : ~size_t(0));       // seen the next moment, and nobody had said so: all of it now
    } else if (st.heavy_there && ++st.idle > 60) put_away();
    st.asleep = below || !st.heavy_there;
}
bool on_card() { return g_on_card; }
void draw(const View& v) {
    if (!st.ok) return;
    Keep keep;
    st.only = v.only || st.asleep;
    const bool carpet=litter_gl::prepare(v); // JOY leaves
    if (of_whom==two) snow_bed::lies(v);
    const bool bare = st.only;                                  // nothing that stands in the town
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
    const auto low = st.film || v.under || v.sun[1] < 0 ? twilight::Light{} :
        twilight::light(v.day,v.hour,(std::max)(v.cloud,v.rain),v.wind,v.fog);
    const float wt = low.weight;
    if (wt > 0) {
        // Match the sky down to the horizon. Swing through south on the way back
        // to the existing daylight setup; never interpolate two opposed vectors.
        const float el = twilight::mix(asinf(-sun[1]),low.height*sky::kDeg,wt);
        float az = sky::azimuth(low.dir);
        if (az < 0) az += 2*sky::kPi;
        twilight::put(sun,sky::from(twilight::mix(atan2f(sun[0],sun[2]),az,wt),el));
    }
    sun[1] = -sun[1];
    if (st.shares && shared.of != of_whom) { shared.of = of_whom; for (bool& there : st.casc_there) there = false; }
    // Keep all three maps on the same axes between updates. Motion under a
    // fraction of the solar disc is inside the penumbra of distant casters.
    const float turn = fabsf(st.casc_sun[0]-sun[0])+fabsf(st.casc_sun[1]-sun[1])+fabsf(st.casc_sun[2]-sun[2]);
    if (turn > (wt > 0 ? .0015f : 0.f)) {
        memcpy(st.casc_sun, sun, sizeof sun);
        for (bool& there : st.casc_there) there = false;
    }
    memcpy(b.sun, sun, sizeof sun);
    b.sun[3] = (std::max)(0.f, 1.f - v.night * 1.15f) * v.blaze;
    if (v.blaze > 1.f) b.sun[3] = (std::max)(b.sun[3], v.blaze - 1.f);          // a light that asks for no day
    const float out_ = st.film ? 1.f : .08f + .92f * clouds::here();            // the sun goes in, and comes out again
    const float hour[] = {v.night, v.amber, v.lamps, v.hour};
    memcpy(b.hour, hour, sizeof hour);
    if (wt > 0) {
        const float h = low.height;
        twilight::put(b.disc,low.disc); b.disc[3] = wt;
        twilight::put(b.fill,low.fill); b.fill[3] = h;
        twilight::put(b.side,low.sideLight); b.side[3] = low.four;
        b.sun[3] = twilight::mix(b.sun[3],low.beam*v.blaze,wt);
        b.hour[0] = twilight::mix(v.night,twilight::ramp(12,-7,h),wt);
        b.hour[2] = twilight::mix(v.lamps,twilight::ramp(2,-2,h),wt);
        b.shipRange[1] = twilight::mix(v.lamps,twilight::ramp(2,1.97f,h),wt);
        b.cells[0] = twilight::mix(v.lamps,twilight::ramp(0,-2.4f,h),wt);
        b.cells[1] = twilight::mix(v.lamps,twilight::ramp(-4,-4.5f,h),wt);
        b.cells[2] = twilight::ramp(12,3,h)*wt;
        b.shipRange[0] = st.ship ? float(st.ship->inner) : -1.f;
        b.shipRange[2] = st.ship ? float(st.ship->lamp + st.ship->lamps) : -1.f;
        b.cells[3] = st.ship ? float(st.ship->lamp) : -1.f;
    }
    if (v.blaze <= 1.f) b.sun[3] *= out_;
    for (int i = 0; i < 3; ++i) {
        b.runoff[i][0] = st.drain[i].x;
        b.runoff[i][1] = st.drain[i].z;
        b.runoff[i][2] = st.drain[i].wet ? 1.f : 0.f;
    }
    if (!st.film && !v.only) {
        auto& f=moments::scene;
        f.frame(v);
        b.front[0]=f.lamps; b.front[1]=f.summer && v.hour>=10 && v.hour<23.5f ? 1.f : 0.f; b.front[2]=f.wave; b.front[3]=f.at;
        if (f.rockets>=0 && f.rockets<88) {
            int slot=0;
            for (const auto& shell : moments::display) {
                float age=f.rockets-shell.time-moments::rise;
                if (age<0 || age>4.25f) continue;
                const float k=1.16f*expf(-6*age)+.28f*expf(-age)*(1-year::ease((age-2)*.55f));
                float* ray=b.flare[slot++%4];
                for (int j=0;j<3;++j) {
                    ray[j]=moments::pigment[shell.dye][j]*k;
                    b.flash[j]+=ray[j];
                }
                ray[3]=shell.north*1024/434;
            }
            b.flash[3]=moments::barge*1024/434;
        }
        if (b.hour[0]>.01f && cam[0]>280*1024 && cam[2]<180*1024) {
            // Phase and elevation only change slowly over a night.
            static int at=-1;
            static float moon=0, east=0;
            const int minute=v.day*1440+int(v.hour*60);
            if (at!=minute) {
                at=minute;
                double jd=almanac::julian(v.day,v.hour);
                auto sight=almanac::moon_sight(jd);
                moon=float(almanac::moon_lit(jd))*year::ease(float(sight.el)*3.f);
                east=float(sin(sight.az));
            }
            b.salt[2]=moon;
            b.salt[3]=east;
        }
        b.strand[0]=f.rockets; b.strand[1]=f.bow; b.strand[2]=f.rescue; b.strand[3]=1;
    }
    b.guard = lamp::light(true);
    if (!st.film && !v.only) shen_light::draw(b.guard,GetTickCount64()); // DAGGER shen
    b.signals = charge::lights();
    fight::Fleck pieces[256]; // GUNS
    int dark[17]={-1};
    const int pieces_n=st.film || v.only ? 0 : fight::fragments(pieces,256,b.shot,b.panes,dark);
    b.shattered[1][3]=0;
    if (!st.film && !v.only) cityphys::open_windows(b.shattered);
    for(int i=0;i<pieces_n;++i) {
        auto& f=pieces[i];
        const float x=f.p[0]-b.cam[0], y=f.p[1]-b.cam[1], z=f.p[2]-b.cam[2];
        f.alpha*=year::ease((sqrtf(x*x+y*y+z*z)-100)/145.f);
    }
    for(int i=0;dark[i]>=0;++i) lamp_power(unsigned(dark[i]),0);
    memcpy(b.mist, v.mist, sizeof b.mist);
    const float near_cells = 52.f * 1024.f * quality;
    const float air[] = {v.clear, v.reach, near_cells, quality};
    memcpy(b.air, air, sizeof air);
    air::law(v.clear, st.film, b.thin);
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
    if (st.shore_map) {
        b.coast[0][0] = b.cam[3];
        b.coast[0][1] = tide::now(); // JOY tide
        b.ebb[0] = tide::damp(v.day, v.hour); b.ebb[1] = surf::corner();
        b.coast[0][2] = st.wash && cam[0]>310*1024 && cam[0]<398*1024 &&
            cam[2]>-16*1024 && cam[2]<145*1024 && !v.under ? 2.f : 1.f;
        b.coast[0][3] = float(st.spout);
        for (int i=0; i<2 && b.body_at[3]>0; ++i) {
            const float* a = b.body[8+i*6];     // knee, ankle, toe
            const float* toe = b.body[11+i*6];
            float* foot = b.coast[i+1];
            const float line = tide::sea(b.cam[0]+toe[0],b.cam[2]+toe[2])-b.cam[1]+32.f;
            const float s = std::clamp((line-a[1])/(std::min)(-1.f,toe[1]-a[1]),0.f,1.f);
            for (int j : {0,2}) foot[j/2] = (b.cam[j]+a[j]+s*(toe[j]-a[j]))/434.f;
            foot[2] = .5f*i;
            if (toe[1] < line+65.f && b.body[0][1] > line-240.f) {
                const float* was = st.shore_at[i+1];
                const float dt = b.cam[3]-st.shore_at[0][0];
                const float speed = std::hypot(foot[0]-was[0],foot[1]-was[1])/(std::max)(.006f,dt);
                foot[3] = (std::max)(.15f,(std::min)(1.f,speed*.56f));
                if (dt>=0 && dt<.2f) foot[3] = (std::max)(foot[3],was[3]-dt*1.8f);
            }
        }
        if (!st.film) {
            const auto& sea=moments::shown;
            const float u=(b.cam[0]+b.body[0][0])/1024, z=(b.cam[2]+b.body[0][2])/1024;
            const float edge=332.26f+(sea.at-44)*.11f;
            if (b.body_at[3]>0 && sea.wave>1.2f && sea.wave<3.6f && fabsf(z-sea.at)<4.5f && u>edge-6 && u<edge+.6f)
                st.spray_until=v.seconds+26;
            b.salt[0]=year::ease(float(st.spray_until-v.seconds)/26.f);
            b.salt[1]=moments::rim;
            const auto& a=sea.boat;
            const auto& l=sea.launch;
            const float water[6][4]={{sea.plankton && !surf::live() ? 1.f : 0.f,sea.sec,(std::max)(v.fog,sea.lamps>0 ? .45f : 0.f),sea.wave},
                {a.x/434,a.z/434,a.yaw,a.wake},{l.x/434,l.z/434,l.yaw,l.wake},{},{},{sea.at,sea.pod,b.hour[0],b.salt[2]}};
            memcpy(st.foam,water,sizeof water);
            memcpy(st.foam[6],b.flash,sizeof b.flash);
            memcpy(st.foam[7],b.flare,sizeof b.flare);
            if (sea.plankton && b.body_at[3]>0) for (int i=0;i<2;++i) {
                const float* hand=b.body[23+6*i];
                auto* q=st.foam[3+i];
                q[0]=(b.cam[0]+hand[0])/434; q[1]=(b.cam[2]+hand[2])/434;
                q[2]=i*.5f+.27f; q[3]=year::ease((250-fabsf(b.cam[1]+hand[1]-tide::sea(b.cam[0]+hand[0],b.cam[2]+hand[2])))/167.f);
            }
        }
        if (!st.film) { bank.update(v,b); bank.legs(b); } // JOY swash
        memcpy(st.shore_at,b.coast,sizeof b.coast);
    }
    b.ship[1] = v.dim; b.ship[2] = v.flat[0]; b.ship[3] = v.flat[1];
    const float grey = (std::min)(1.f, (std::max)(0.f, (v.cloud - .38f) / .54f));
    b.year[0] = grey * .92f; b.year[1] = v.fog; b.year[2] = v.day >= 212 ? 1.f : 0.f; b.year[3] = float(v.day);
    b.breeze[0] = -v.from[0]; b.breeze[1] = weather::snow(); b.breeze[2] = -v.from[1]; b.breeze[3] = v.wind;
    const auto trees = year::leaves(v.day);
    b.leaf[0] = trees.many; memcpy(b.leaf + 1, trees.rgb, sizeof trees.rgb);
    memcpy(b.telly, v.telly, sizeof b.telly);
    memcpy(b.fog, v.haze, sizeof b.fog);
    if (wt > 0) {
        b.fog[3] = twilight::mix(v.haze[3],low.mist,wt);
        const auto air = low.fill*1.45f;
        twilight::put(b.fog,twilight::mix({v.haze[0],v.haze[1],v.haze[2]},air,wt));
        // Without volumetric fog the distance term itself scatters the sky.
        // Leave the full renderer's reversible distance haze alone.
        if (!v.vapour.on && v.fog > .02f)
            twilight::put(b.mist,twilight::mix({v.mist[0],v.mist[1],v.mist[2]},air,wt*twilight::ramp(.02f,.42f,v.fog)));
    }
    {   // the mist of the river lies on water: none over the flats when the sea has left them, and little on the strand under a high sun
        const float strand = std::clamp((float(cam[0]) / 1024.f - 318) / 14, 0.f, 1.f) * std::clamp((146.f - float(cam[2]) / 1024.f) / 30, 0.f, 1.f);
        b.fog[3] *= 1 - strand * (std::max)(std::clamp(-tide::now() / .6f, 0.f, .94f), .8f * (1 - b.hour[0]));
    }
    const float here = year::in_fret(v.fret, float(cam[0]) / 1024.f), over = v.fog > .004f ? 3.f * 70.f / year::sees(v.fog) : 0.f;       // optical depth overhead
    b.bank[0] = 1.f / here; b.bank[1] = v.fret >= 1.f ? -1e9f : year::fret_edge(v.fret) * 1024.f;
    b.bank[2] = 1.f - expf(-over * 1.6f);
    // Fog as a body of air has a face: what the lens has over it, and what the ground has. No shadows are drawn where no sun comes.
    float dense = 0, in_it = 0;
    if (v.vapour.on && !st.film && !v.under && !under_town) {
        dense = v.vapour.thick > .004f ? 3.f / (year::sees(v.vapour.thick) * 434.f) : 0.f;
        const float face = v.vapour.top * 434.f, eye_up = float(cam[1]) - kWater, share = powf(here, 2.2f);
        const float to[] = {dense, face, 1.f, v.vapour.creep};
        memcpy(b.vapour, to, sizeof to);
        b.bank[2] = 1.f - expf(-dense * share * face * 1.6f);
        in_it = dense * share * (std::min)(1.f, (std::max)(0.f, (face * .62f - eye_up) / (4.f * 434.f)));
        if (dense * share * (face * .62f - eye_up) > 5.f * (std::max)(.12f, b.sun[1])) b.sun[3] = 0;
    } else
    b.bank[3] = (std::min)(1.f, (std::max)(0.f, (v.fog - .30f) / .30f));
    b.sun[3] *= expf(-over / (std::max)(.12f, b.sun[1]));                                                     // no shadows in it
    if (v.night > .05f || v.lamps > .05f || v.rain > .25f || v.fog > .25f) { // the nearest of those whose light one can see from here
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
    if (wt > 0) b.shipRange[1] = (std::max)(b.shipRange[1],b.bank[3]);
    if (!bare) ship_lamps(float(cam[1]));
    const bool field = bounce_wanted(v), bounce = field && !st.asleep;       // field: the picture is developed for it all the same
    const float day_exp = (1.f - v.night) * (1.f - .82f * v.amber) * (1.f - .65f * v.rain) * (1.f - .65f * v.snow);
    if (field) {
        bounce_make();
        bounce_place(cam, b);
        const float day_clear = day_exp * (1.f - grey * .75f);
        b.field[0] = 1.f / (float(st.file.size) * 1024.f); b.field[1] = 2.1f; b.field[2] = .95f + .74f * day_clear;           // a wall in full shade gets a fifth of what the ground in the sun gets, not a ninth
         b.field[3] = .60f + .105f * day_exp + .68f * v.night;
        b.art[0] = st.art_has[0] ? 1.f : 0.f; b.art[1] = st.art_has[1] ? 1.f : 0.f; b.art[2] = st.dirt ? 1.f : 0.f; b.art[3] = st.art_has[2] ? 1.f : 0.f;
        if (st.was_there) {
            memcpy(b.was_row, st.was_row, sizeof b.was_row); memcpy(b.was_proj, st.was_proj, sizeof b.was_proj);
            for (int k = 0; k < 3; ++k) b.was_by[k] = float(cam[k] - st.was_cam[k]);
            b.was_by[3] = std::fabs(b.was_by[0]) + std::fabs(b.was_by[1]) + std::fabs(b.was_by[2]) < 1500.f ? 1.f : 0.f;
        }
    } else if (!(card::trial & 256)) st.box_there[0] = st.box_there[1] = false;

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
    const float* axis = st.casc_sun;
    float lz[3] = {axis[0], axis[1], axis[2]}, ly[3], lx[3];
    const float up[3] = {0, 1, 0};
    cross3(up, lz, lx); unit3(lx);
    cross3(lz, lx, ly);
    const float* axes[] = {lx, ly, lz};
    for (int i = 0; i < 3; ++i) memcpy(b.light[i], axes[i], 12);
    // A snake's shadow, or a hand's, needs a map as near as the lens looks; the second one closes the gap to the third.
    const float close_by = st.near_ > 0 ? (std::min)(9.f * 1024.f, (std::max)(3.2f * 434.f, st.near_ * 1.9f)) : 9.f * 1024.f;
    const float radius[3] = {close_by, (std::min)(46.f * 1024.f, (std::max)(close_by * 5.2f, 24.f * 434.f)), 230.f * 1024.f}, slack[3] = {0.f, .10f, .16f};
    // Their depth, from the middle either way: a low sun reaches the ground at their edges far before or behind it.
    const float slope = (std::min)(8.f, hypotf(axis[0], axis[2]) / (std::max)(.03f, axis[1]));          // (a film's may set)
    b.light[0][3] = radius[2] * slope + 40000.f;
    b.light[1][3] = 1.f - v.skylight;
    // (both together are the curve it was made with; between lamps the eye gets used to the dark, and what stands there is still to be made out)
    b.light[2][3] = (1.20f - .06f * day_exp - .32f * v.night * v.lamps * (v.under ? 0.f : 1.f)) / (1.f + .08f * v.graded);
    bool fresh[3] = {};
    const bool shadows = b.sun[3] > .01f && v.quality > 0 && !st.asleep;
    float fwd[3];
    for (int k = 0; k < 3; ++k) fwd[k] = -v.rows[8 + k] * (k == 1 ? -1.f : 1.f);
    for (int i = 0; i < 3; ++i) {
        float want[3];
        for (int k = 0; k < 3; ++k) want[k] = float(cam[k]) + fwd[k] * radius[i] * (i == 2 ? .5f : i == 0 ? .66f : .62f) * (k == 1 ? 0.f : 1.f);
        want[1] = st.floor_at;
        if (!st.film && st.hill.inside(want[0]/512,want[2]/512)) want[1]=st.hill.at(want[0],want[2]); // JOY look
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
    if (v.rain > .01f || v.wet > .01f || v.snow > .01f || dense > 0 || b.vapour[3] > .01f) st.over_until = v.seconds + 300;
    st.over_now = st.over && v.seconds < st.over_until && !v.under;
    if (!st.over_now) st.over_there = false;
    if (st.asleep) st.over_now = st.over_there = false;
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
    if (st.shadow && st.shadow_raw) { gl.BindTextureUnit(85, st.shadow); gl.BindSampler(85, st.shadow_raw); }
    if (st.fleet) { gl.BindTextureUnit(84, st.fleet); gl.BindSampler(84, 0); }
    if (st.shore_map) { gl.BindTextureUnit(83,st.shore_map); gl.BindSampler(83,0); }
    if (!st.film) bank.bind(); // JOY swash
    wash(b,v.day);
    if (st.over) { gl.BindTextureUnit(69, st.over); gl.BindSampler(69, 0); }
    if (st.dirt) { gl.BindTextureUnit(79, st.art); gl.BindSampler(79, 0); gl.BindTextureUnit(80, st.dirt); gl.BindSampler(80, 0); }
    if (st.was[0]) for (GLuint i = 0; i < 2; ++i) { gl.BindTextureUnit(81 + i, st.was[i]); gl.BindSampler(81 + i, 0); }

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
#ifdef WITH_BEASTS
    if (!v.only) beasts::fit(keep.paint);
#endif
    Planes folk = q;                                            // people are down in it: none farther off than one sees
    if (in_it > 0) folk.p[5][3] = (std::min)(folk.p[5][3], (std::max)(20.f * 434.f, 9.f / in_it));
    if (!v.only) people_frame({folk.p[0], b.casc[0], v.seconds, v.quality, v.day, kNearer[(std::max)(0, (std::min)(4, v.give))], b.cam, figure_followed ? her : nullptr});
    gl.QueryCounter(st.query[slot], 0x8E28);

    size_t nc = 0;
    const auto* ch = st.file.get<Chunk>("CHNK", nc);
    if (bare) nc = 0;
    static std::vector<Cmd> ground;
    // As in the lists' shader (drowned): behind so much fog that nothing would be seen of it.
    const auto drowned = [&](const float* c, float r) {
        const float d = std::hypot(c[0], c[1], c[2]) - r;
        if (dense <= 0 || d < 9000.f || dense * d < 5.f) return false;
        const float face = b.vapour[1] * .62f, lo = float(cam[1]) - kWater, hi = lo + c[1] + r;
        const float below = (std::max)(lo, hi) <= face ? 1.f : (std::min)(lo, hi) >= face ? 0.f : (face - (std::min)(lo, hi)) / std::fabs(hi - lo);
        const auto edge = [&](float x) {
            if (b.bank[1] < -1e8f) return 1.f;
            const float t = (std::min)(1.f, (std::max)(0.f, (x - b.bank[1] + 30720.f) / 61440.f));
            return powf(.10f + .90f * t * t * (3 - 2 * t), 2.2f);
        };
        return d * below * dense * .60f * (std::min)(edge(float(cam[0])), edge(float(cam[0]) + c[0])) > 5.4f;
    };
    auto name_chunks = [&](const Planes& p) {
        ground.clear();
        for (size_t i = 0; i < nc; ++i) {
            const float c[3] = {float(ch[i].c[0] - cam[0]), float(ch[i].c[1] - cam[1]), float(ch[i].c[2] - cam[2])};
            const Range& r = st.range[size_t(ch[i].mesh) * 2];
            if (r.count && !hidden(p, c, ch[i].r) && !(&p == &q && drowned(c, ch[i].r))) ground.push_back({r.count, 1, r.first, r.base, uint32_t(i)});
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
            const float rule[4] = {i == 0 ? 60.f * 1024.f : 0.f, 1.f, i == 0 ? .0025f : i == 1 ? .006f : .03f,
                                   i == 0 ? 1.6f : 1000.f};
            gather(st.cast[0], box, cam, eye, rule, i == 0, st.film ? radius[i] * 1.6f : (std::max)(radius[i] * 1.6f, radius[i] / (std::max)(.03f,axis[1]) + 26000.f * slope), nullptr);     // 26000: as tall as things get
        }
        gl.BindFramebuffer(FBO, st.shadow_fb[i]);
        gl.Viewport(0, 0, kShadowSize, kShadowSize);
        gl.ClearNamedFramebufferfv(st.shadow_fb[i], 0x1801, 0, &one);
        gl.Enable(OFFSET);
        gl.PolygonOffset(1.0f, 1.0f);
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
        if (!st.film && !v.only) hillside::cast(cast,b); // JOY look
        if (v.only) { gl.Disable(OFFSET); continue; }
        if (!i) people_cast(cast);
#ifdef WITH_BEASTS
        if (!i) beasts::batch(cast);
#endif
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

    if (bounce) {
        card::part(card::Bounce);
        if (!st.plan_there) plan_draw(cam, b, name_chunks, ground);
        bounce_bind();
        bounce_step(v,b);
    } else if (field) bounce_bind();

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
    bool by_squares = false;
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
        if (!bare) gl.DrawArraysInstanced(TRIS, 0, 6, GLsizei(st.facades_n));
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
            if (bare) return;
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
        const bool squares = !v.only && !under_town && !st.film && coarse_plan(v, keep.view, keep.fb);
        by_squares = squares;
        const auto paint = [&](bool fine) {
            if (squares) { gl.Enable(RATE); return; }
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
        if (squares) gl.Disable(RATE);
        else if (st.rate && v.give >= 2) { gl.Disable(RATE); gl.BindShadingRateImageNV(0); }
        gl.DepthMask(1);
        gl.DepthFunc(0x0203);
        gl.Disable(CULL);
    }
    if (of_whom==two && !st.film && !v.only && !under_town) flats_gl::paint(b,v.day); // JOY flats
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
    if (v.behind) {
        Keep between;
        gl.Enable(DEPTH); gl.DepthFunc(0x0203); gl.DepthMask(1);
        for (GLenum e : {CULL, BLEND, OFFSET, SCISSOR, STENCIL}) gl.Disable(e);
        v.behind();
    }
    const bool marks=of_whom==two && snowmarks::on() && !under_town;
    const bool hillFirst=(carpet || marks) && !under_town && b.cam[2]>476000;
    if (hillFirst) hillside::paint(b);
    if (carpet && !under_town) { // JOY leaves
        litter_gl::paint(v,b,cam,keep);
    }
    if (marks) snow_bed::paint(v,b,cam,keep);
    card::part(card::People);
    if (!v.only) people_draw(by_squares);
    if (by_squares) { gl.Disable(RATE); gl.BindShadingRateImageNV(0); }
#ifdef WITH_BEASTS
    if (!v.only) beasts::draw();
#endif
    card::part(card::Rooms);
    if (among && long_way && !v.only) among(v);
    if (!st.film && !v.only && !under_town) downs::paint(v);
    if (!st.film && !v.only && !under_town && !v.under && !hillFirst) hillside::paint(b); // JOY look, leaves
    if (!st.film && !v.only && !under_town) ice_gl::paint(v,cam); // VENICE parlour
    if (!st.film && !v.only && !under_town) lowe_gl::paint(v,cam); // JOY chamber
    if (!st.film && !v.only && !under_town) play_gl::paint(v,cam); // DAGGER play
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
    st.was_there = false;
    if (field && under_town) keep_picture(GLuint(keep.fb), keep.view, b, cam);      // floors under the town (indoors())
    const bool lamp_air = (wt > 0 ? b.shipRange[1] : b.hour[2]) > .05f;
    if (!under_town && bounce && (b.coast[0][2]>1.5f || b.wet[1] > .04f || lamp_air || v.rain > .01f || b.breeze[1] > .01f || v.fog > .15f)) {
        card::part(card::Bounce);
        keep_picture(GLuint(keep.fb), keep.view, b, cam);
        if (st.was_there && st.p_halo && lamp_air) {
            for (GLuint i = 0; i < 2; ++i) { gl.BindTextureUnit(81 + i, st.was[i]); gl.BindSampler(81 + i, 0); }
            const float damp[4] = {.30f + .55f * (std::min)(1.f, b.wet[1] + .5f * v.rain) + 1.2f * v.fog, float(st.lamps_n + st.lent.size() + st.aloft), 1500.f, 0};
            const float ship_halo[4] = {st.ship ? float(st.ship->lamp) : -1.f, st.ship ? float(st.ship->lamp + st.ship->lamps) : -1.f,
                                        st.ship ? float(st.ship->inner) : -1.f, (st.ship && st.there && st.lit_up) ? 1.f : 0.f};
            gl.ProgramUniform4fv(st.p_halo, 0, 1, damp);
            gl.ProgramUniform4fv(st.p_halo, 1, 1, ship_halo);
            gl.UseProgram(st.p_halo);
            gl.BindVertexArray(st.vao[2]);
            gl.Disable(DEPTH); gl.Disable(CULL);
            gl.Enable(BLEND);
            gl.BlendFuncSeparate(1, 1, 0, 1);
            gl.DepthMask(0);
            gl.DrawArraysInstanced(5, 0, 4, GLsizei(st.lamps_n + st.lent.size() + st.aloft));
            gl.DepthMask(1);
            gl.Disable(BLEND);
            gl.Enable(DEPTH);
        }
        if (st.was_there && st.p_precip && !st.film && !v.only && !airborne::there() && (v.rain > .01f || b.breeze[1] > .01f)) {
            gl.BindTextureUnit(82, st.was[1]); gl.BindSampler(82, 0);
            if (st.over) { gl.BindTextureUnit(69, st.over); gl.BindSampler(69, 0); }
            gl.UseProgram(st.p_precip);
            gl.BindVertexArray(st.vao[2]);
            gl.Disable(DEPTH); gl.Disable(CULL);
            gl.Enable(BLEND);
            gl.BlendFuncSeparate(1, 0x0303, 0, 1);
            gl.DepthMask(0);
            gl.DrawArraysInstanced(TRIS, 0, 3, 1);
            gl.DepthMask(1);
            gl.Disable(BLEND);
            gl.Enable(DEPTH);
        }
    }
    if (!st.film && !v.only && v.under) dive_light(v,keep,b,cam); // JOY dive
    if (!st.film && !v.only && torch::burning) shine_torch(v,keep,b,cam,st.was_there); // JOY torch
    if (!st.film && !v.only && account::lit()) shine_torch(v,keep,b,cam,st.was_there,true); // JOY counter
    if (st.p_breaker && b.strand[3]>0 && cam[0]>250*1024 && cam[2]<245*1024 && !under_town) {
        gl.UseProgram(st.p_breaker);
        gl.BindVertexArray(st.vao[2]);
        gl.Enable(DEPTH); gl.Disable(CULL);
        gl.Enable(BLEND); gl.BlendFuncSeparate(1,0x0303,0,1); gl.DepthMask(0);
        auto strips=[&](float mode,int n,float arg=0,float x=0,float z=0) {
            const float cue[4]={mode,arg,x,z};
            gl.ProgramUniform4fv(st.p_breaker,0,1,cue);
            gl.DrawArraysInstanced(5,0,4,n);
        };
        if (b.front[0]>0 || v.fog>.17f) strips(0,180);
        if (b.front[2]>=0 && b.front[2]<4.8f && fabs(cam[2]/1024.-b.front[3])<48) {
            strips(1,224*18);
            strips(2,224*64);
            strips(8,570);
        }
        const auto& seen=moments::shown;
        for (auto hull : {seen.boat,seen.launch})
            if (hull.wake>.04f) strips(6,int(hull.wake*680),hull.x,hull.z,hull.yaw);
        if (seen.dawn>=0 && seen.dawn<115)
            strips(7,1,seen.boat.x-174*cosf(seen.boat.yaw),seen.boat.y+1980,seen.boat.z-174*sinf(seen.boat.yaw));
        if (b.strand[0]>=0 && b.strand[0]<88) {
            for (int pass=0;pass<2;++pass) {
                int number=0;
                for (const auto& shell : moments::display) {
                    ++number;
                    float age=b.strand[0]-shell.time-moments::rise;
                    if (age < -moments::rise || age>=11.8f) continue;
                    const auto& rgb=moments::pigment[shell.dye];
                    const float ink[]={rgb[0],rgb[1],rgb[2],shell.north*1024/434};
                    gl.ProgramUniform4fv(st.p_breaker,1,1,ink);
                    float tag=float(8*number+int(shell.flower));
                    if (!pass) {
                        if (age>0) strips(9,23,age,shell.height,tag);
                    } else if (age<0) strips(10,130,age,shell.height,tag);
                    else if (age<(shell.flower==moments::Willow ? 4.65f : 2.94f))
                        strips(11,224*15+1,age,shell.height,tag);
                }
            }
        }
        if (b.strand[2]>=0 && b.strand[2]<4) strips(3,480,1);
        if (b.strand[1]>0) {
            const auto s=sky::sun_dir(year::painted_hour(v.day,v.hour),year::noon_height(v.day));
            if (s.y<0 && s.y>-.662f) strips(4,128,s.x,-s.y,s.z);
        }
        if (b.front[0]>8) strips(5,b.front[1]>.5f ? 20 : 1,moments::rim,329.4f*1024,74.6f*1024);
        gl.DepthMask(1); gl.Disable(BLEND);
    }
    if (pieces_n && st.p_chips) { // GUNS
        // Reuse the wet street's depth. In dry weather only copy depth during a plume.
        bool soft=false;
        for(int i=0;i<pieces_n;++i) if(pieces[i].kind>=8 && pieces[i].kind<=11) soft=true;
        if(soft && !st.was_there) keep_picture(GLuint(keep.fb),keep.view,b,cam,true);
        if(soft) {
            gl.BindTextureUnit(80,st.gunfx); gl.BindSampler(80,0);
            gl.BindTextureUnit(82,st.was[1]); gl.BindSampler(82,0);
        }
        gl.UseProgram(st.p_chips);
        gl.ProgramUniform1i(st.p_chips,192,soft && st.was[1] && !st.was_never ? 1 : 0);
        gl.BindVertexArray(st.vao[2]);
        gl.Disable(CULL);
        int guns=0;
        while(guns<pieces_n && pieces[guns].kind==7) {
            gl.ProgramUniform4fv(st.p_chips,0,4,pieces[guns++].p);
            gl.DrawArraysInstanced(5,0,4,30);
        }
        for(int i=guns;i<pieces_n;) {
            int end=i+1;
            const auto vertices=[](float kind){ return kind==13?14:kind==14?10:4; };
            const int verts=vertices(pieces[i].kind);
            while(end<pieces_n && end-i<48 && vertices(pieces[end].kind)==verts) ++end;
            if(verts!=14) {
                gl.Enable(BLEND); gl.BlendFuncSeparate(1,0x0303,0,1); gl.DepthMask(0);
            }
            gl.ProgramUniform4fv(st.p_chips,0,(end-i)*4,pieces[i].p);
            gl.DrawArraysInstanced(5,0,verts,end-i);
            i=end;
        }
        gl.Disable(BLEND); gl.DepthMask(1);
    }
    if (!v.only && !under_town && !st.film && st.split) { card::part(card::Lists); coarse_tally(v, keep.view, keep.fb); }
    card::part(card::None);
    gl.QueryCounter(st.query[slot + 1], 0x8E28);
    st.stats.chunks = seen;
    ++st.frames;
}

#include "city_fog.inl"

// What the last frame drew. Waits for the card: for tests only.
Stats count() {
    std::vector<Cmd> c(st.view.n);
    gl.GetNamedBufferSubData(st.view.cmd, 0, GLintptr(c.size() * sizeof(Cmd)), c.data());
    st.stats.instances = st.stats.triangles = 0;
    for (const Cmd& e : c) { st.stats.instances += e.instances; st.stats.triangles += e.instances * (e.count / 3); }
    return st.stats;
}

void close() {
    if (of_whom == two) bank.close(); // JOY swash
    if (of_whom == two) ice_gl::release(gl,ice_gl::fittings); // VENICE parlour
#ifdef WITH_RIDES
    if (of_whom == two) boat::close_gl(); // JOY boat
#endif
    if (of_whom == two) play_gl::release(gl,play_gl::fittings); // DAGGER play
    if (of_whom == two) downs::shut();
    if (of_whom == two) hillside::shut(); // JOY look
    if (of_whom == two) flats_gl::shut(); // JOY flats
    if (of_whom == two) litter_gl::shut(), snow_bed::shut(); // JOY leaves
#ifdef WITH_BEASTS
    if (of_whom == two) beasts::closeCloth();
#endif
    if (st.shares) {
        if (shared.of == of_whom) shared.of = nullptr;
        if (--shared.n > 0) st.shadow = st.shadow_fb[0] = st.shadow_fb[1] = st.shadow_fb[2] = 0;           // somebody else still draws with them
    }
    if (st.reading.valid()) st.reading.wait();                  // it reads this file
    if (of_whom == two) g_on_card = true;
    if (gl.DeleteBuffers) {
        const GLuint b[] = {st.vb, st.ib, st.frame, st.facades, st.things, st.meshes, st.cells, st.tables, st.mats, st.lamps, st.lit, st.own_lamps[0], st.own_lamps[1], st.work, st.chunkcmd, st.movers, st.hurts,
                            st.slots, st.air, st.sills,
                            st.reset, st.view.parts, st.view.cmd, st.view.visible, st.cast[0].cmd, st.cast[0].visible, st.cast[1].cmd, st.cast[1].visible};
        gl.DeleteBuffers(GLsizei(sizeof b / sizeof *b), b);
        gl.DeleteVertexArrays(4, st.vao);
        gl.DeleteFramebuffers(3, st.shadow_fb);
        gl.DeleteFramebuffers(3, st.plan_fb); gl.DeleteTextures(6, st.bounce); gl.DeleteTextures(1, &st.plan); gl.DeleteTextures(1, &st.front); gl.DeleteTextures(1, &st.art); gl.DeleteTextures(1, &st.dirt); gl.DeleteTextures(2, st.was); gl.DeleteFramebuffers(2, st.was_fb);
        gl.DeleteFramebuffers(1, &st.over_fb); gl.DeleteTextures(1, &st.over); gl.DeleteTextures(1, &st.wash); gl.DeleteTextures(1, &st.shore_map); gl.DeleteTextures(1, &st.fleet);
        if (!st.film) { coarse_drop(); }
        const GLuint t[] = {st.gunfx, st.rate, st.sky, st.shadow, st.colour, st.shape, st.signs, st.posters, st.module[0], st.module[1], st.module[2]};
        gl.DeleteTextures(GLsizei(sizeof t / sizeof *t), t);
        if (st.shadow_raw) gl.DeleteSamplers(1, &st.shadow_raw);
        gl.DeleteQueries(8, st.query);
    }
    made.handed();
    double at[3];
    memcpy(at, st.origin, sizeof at);
    fight::gun_sheet(false);
    st = State();
    memcpy(st.origin, at, sizeof at);
}
} }
#ifdef WITH_RIDES
#include "boat_gl.inl" // JOY boat
#endif
