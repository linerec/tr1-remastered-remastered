// Rough Rock (sample): the rooms' flat tile faces become uneven, cracked rock.
//
// The game draws rooms with a few GLSL programs (vertex + fragment). While this mod is on, every use of such a program
// is swapped for a copy with tessellation stages: each room triangle is subdivided by distance (finer near the camera)
// and its points are moved by a displacement field that depends only on the world position. So the same spot always
// looks the same (nothing random per run), and two faces that share an edge move it alike, which keeps the room closed.
// The copy's pixel shader adds finer bumps, cracks, darker hollows and colour patches, also from the world position.
//
// tomb123.exe loads its GL functions once at start-up (before this DLL) and calls them through a table; the table
// entries for glUseProgram / glDeleteProgram / glUniform* and the import of glDrawElements are pointed here. The game's
// own programs are never changed: uniform values the game sets go to both (glProgramUniform keeps the original
// current), so switching the effect off just stops the swap.
//
// Per texture: every HD texture the rooms use has a class (rock_tex.h: rock, ground, snow and sand, masonry, carvings
// and wood and metal, plants, Atlantis flesh, none). The pixel effects follow the class of the texture a pixel shows. The
// shape follows a weight per room corner, the smallest of the faces meeting there (read from the level's own .PHD and
// .TEX files), so a building's edge stays straight and no gap opens where a rough face meets a smooth one.
//
// Cold fog (Caves for now): every other program that draws the world (Lara, creatures, items, effects) gets a copy
// with just its pixel shader changed, the fog put in at the game's own fog line, like the room copies; it stands in
// only where the fog is on. The fog lies in the level (a volume built from the rooms' floors and lights), so each
// surface takes what lies between it and the eye.
//
// Settings: the Rough Rock panel (Customize, the Rough Rock row, Enter; or [rock] key) changes them live while the game
// waits behind it, and saves them to [rock] in trr.ini when it closes. The look's ten values match the browser tuning
// sample; presets: custom (trr.ini), default, rough cliffs, subtle, near original.
#include "common.h"
#include "game_tr1.h"
#include "rock_tex.h"

#include <algorithm>
#include <atomic>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace trmod {
namespace {

// ------------------------------------------------------------------------------------------------ GL declarations
using GLenum = unsigned int;
using GLuint = unsigned int;
using GLint = int;
using GLsizei = int;
using GLfloat = float;
using GLchar = char;
using GLboolean = unsigned char;
using GLubyte = unsigned char;
#define RK_API __stdcall

constexpr GLenum GL_TRIANGLES = 0x0004;
constexpr GLenum GL_PATCHES = 0x000E;
constexpr GLenum GL_PATCH_VERTICES = 0x8E72;
constexpr GLenum GL_VERTEX_SHADER = 0x8B31;
constexpr GLenum GL_FRAGMENT_SHADER = 0x8B30;
constexpr GLenum GL_TESS_CONTROL_SHADER = 0x8E88;
constexpr GLenum GL_TESS_EVALUATION_SHADER = 0x8E87;
constexpr GLenum GL_GEOMETRY_SHADER = 0x8DD9;
constexpr GLenum GL_MAX_GEOMETRY_OUTPUT_VERTICES = 0x8DE0;
constexpr GLenum GL_MAX_GEOMETRY_TOTAL_OUTPUT_COMPONENTS = 0x8DE1;
constexpr GLenum GL_COMPILE_STATUS = 0x8B81;
constexpr GLenum GL_LINK_STATUS = 0x8B82;
constexpr GLenum GL_INFO_LOG_LENGTH = 0x8B84;
constexpr GLenum GL_SHADER_TYPE = 0x8B4F;
constexpr GLenum GL_SHADER_SOURCE_LENGTH = 0x8B88;
constexpr GLenum GL_ACTIVE_UNIFORMS = 0x8B86;
constexpr GLenum GL_ACTIVE_ATTRIBUTES = 0x8B89;
constexpr GLenum GL_VERSION = 0x1F02;
constexpr GLenum GL_RENDERER = 0x1F01;
constexpr GLenum GL_MAX_TESS_GEN_LEVEL = 0x8E7E;
constexpr GLenum GL_FLOAT = 0x1406;
constexpr GLenum GL_FLOAT_VEC2 = 0x8B50;
constexpr GLenum GL_FLOAT_VEC3 = 0x8B51;
constexpr GLenum GL_FLOAT_VEC4 = 0x8B52;
constexpr GLenum GL_FLOAT_MAT4 = 0x8B5C;
constexpr GLenum GL_INT = 0x1404;
constexpr GLenum GL_SAMPLER_3D = 0x8B5F;
constexpr GLenum GL_SAMPLER_2D_ARRAY = 0x8DC1;
constexpr GLenum GL_SAMPLER_2D_ARRAY_SHADOW = 0x8DC4;
constexpr GLenum GL_TEXTURE_3D = 0x806F;
constexpr GLenum GL_RGBA8 = 0x8058;
constexpr GLenum GL_RGBA = 0x1908;
constexpr GLenum GL_UNSIGNED_BYTE = 0x1401;
constexpr GLenum GL_TEXTURE0 = 0x84C0;
constexpr GLenum GL_ACTIVE_TEXTURE = 0x84E0;
constexpr GLenum GL_UNPACK_ALIGNMENT = 0x0CF5;
constexpr GLenum GL_PIXEL_UNPACK_BUFFER = 0x88EC;
constexpr GLenum GL_PIXEL_UNPACK_BUFFER_BINDING = 0x88EF;
constexpr GLenum GL_TEXTURE_MIN_FILTER = 0x2801;
constexpr GLenum GL_TEXTURE_MAG_FILTER = 0x2800;
constexpr GLenum GL_NEAREST = 0x2600;
constexpr GLenum GL_LINEAR = 0x2601;
constexpr GLenum GL_TEXTURE_WRAP_S = 0x2802;
constexpr GLenum GL_TEXTURE_WRAP_T = 0x2803;
constexpr GLenum GL_TEXTURE_WRAP_R = 0x8072;
constexpr GLenum GL_CLAMP_TO_EDGE = 0x812F;
constexpr int kLatUnit = 15;   // texture unit of the corner-weight lattice (the game uses the first few)
constexpr int kSnowLatUnit = 14;   // the snow corners
constexpr int kSnowDefUnit = 13;   // the footprint map
constexpr int kFogUnit = 12;       // the cold fog's volume (ground mist, the air's light)
constexpr int kFogNoiseUnit = 11;  // the cold fog's tiling noise
constexpr GLenum GL_REPEAT = 0x2901;
constexpr GLenum GL_TEXTURE_2D = 0x0DE1;
constexpr GLenum GL_R8 = 0x8229;
constexpr GLenum GL_RED = 0x1903;
constexpr GLenum GL_RG8 = 0x822B;
constexpr GLenum GL_RG = 0x8227;

using PFN_UseProgram = void(RK_API*)(GLuint);
using PFN_DeleteProgram = void(RK_API*)(GLuint);
using PFN_Uniform4fv = void(RK_API*)(GLint, GLsizei, const GLfloat*);
using PFN_Uniform1iv = void(RK_API*)(GLint, GLsizei, const GLint*);
using PFN_UniformMatrix4fv = void(RK_API*)(GLint, GLsizei, GLboolean, const GLfloat*);
using PFN_DrawElements = void(RK_API*)(GLenum, GLsizei, GLenum, const void*);

struct Gl {
    // the game's own entry points (what the table / import held before the hooks)
    PFN_UseProgram UseProgram = nullptr;
    PFN_DeleteProgram DeleteProgram = nullptr;
    PFN_Uniform4fv Uniform4fv = nullptr;
    PFN_Uniform1iv Uniform1iv = nullptr;
    PFN_UniformMatrix4fv UniformMatrix4fv = nullptr;
    PFN_DrawElements DrawElements = nullptr;
    // loaded on the render thread at the first hooked call
    void(RK_API* GetAttachedShaders)(GLuint, GLsizei, GLsizei*, GLuint*) = nullptr;
    void(RK_API* GetShaderiv)(GLuint, GLenum, GLint*) = nullptr;
    void(RK_API* GetShaderSource)(GLuint, GLsizei, GLsizei*, GLchar*) = nullptr;
    GLuint(RK_API* CreateShader)(GLenum) = nullptr;
    void(RK_API* ShaderSource)(GLuint, GLsizei, const GLchar* const*, const GLint*) = nullptr;
    void(RK_API* CompileShader)(GLuint) = nullptr;
    void(RK_API* GetShaderInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*) = nullptr;
    void(RK_API* DeleteShader)(GLuint) = nullptr;
    GLuint(RK_API* CreateProgram)() = nullptr;
    void(RK_API* AttachShader)(GLuint, GLuint) = nullptr;
    void(RK_API* DetachShader)(GLuint, GLuint) = nullptr;
    void(RK_API* LinkProgram)(GLuint) = nullptr;
    void(RK_API* GetProgramiv)(GLuint, GLenum, GLint*) = nullptr;
    void(RK_API* GetProgramInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*) = nullptr;
    void(RK_API* BindAttribLocation)(GLuint, GLuint, const GLchar*) = nullptr;
    GLint(RK_API* GetAttribLocation)(GLuint, const GLchar*) = nullptr;
    void(RK_API* GetActiveAttrib)(GLuint, GLuint, GLsizei, GLsizei*, GLint*, GLenum*, GLchar*) = nullptr;
    void(RK_API* GetActiveUniform)(GLuint, GLuint, GLsizei, GLsizei*, GLint*, GLenum*, GLchar*) = nullptr;
    GLint(RK_API* GetUniformLocation)(GLuint, const GLchar*) = nullptr;
    void(RK_API* GetUniformfv)(GLuint, GLint, GLfloat*) = nullptr;
    void(RK_API* GetUniformiv)(GLuint, GLint, GLint*) = nullptr;
    void(RK_API* ProgramUniform1fv)(GLuint, GLint, GLsizei, const GLfloat*) = nullptr;
    void(RK_API* ProgramUniform2fv)(GLuint, GLint, GLsizei, const GLfloat*) = nullptr;
    void(RK_API* ProgramUniform3fv)(GLuint, GLint, GLsizei, const GLfloat*) = nullptr;
    void(RK_API* ProgramUniform4fv)(GLuint, GLint, GLsizei, const GLfloat*) = nullptr;
    void(RK_API* ProgramUniform1iv)(GLuint, GLint, GLsizei, const GLint*) = nullptr;
    void(RK_API* ProgramUniformMatrix4fv)(GLuint, GLint, GLsizei, GLboolean, const GLfloat*) = nullptr;
    void(RK_API* PatchParameteri)(GLenum, GLint) = nullptr;
    void(RK_API* TexImage3D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) = nullptr;
    void(RK_API* ActiveTexture)(GLenum) = nullptr;
    void(RK_API* BindBuffer)(GLenum, GLuint) = nullptr;
    GLboolean(RK_API* IsProgram)(GLuint) = nullptr;
    // the crystal pass's blending (opengl32's own, and glBlendFuncSeparate from the driver)
    void(RK_API* Enable)(GLenum) = nullptr;
    void(RK_API* Disable)(GLenum) = nullptr;
    void(RK_API* BlendFunc)(GLenum, GLenum) = nullptr;
    void(RK_API* BlendFuncSeparate)(GLenum, GLenum, GLenum, GLenum) = nullptr;
    void(RK_API* DepthMask)(GLboolean) = nullptr;
    void(RK_API* GetBooleanv)(GLenum, GLboolean*) = nullptr;
    const GLubyte*(RK_API* GetString)(GLenum) = nullptr;
    void(RK_API* GetIntegerv)(GLenum, GLint*) = nullptr;
    GLboolean(RK_API* IsEnabled)(GLenum) = nullptr;
    void(RK_API* GenTextures)(GLsizei, GLuint*) = nullptr;
    void(RK_API* BindTexture)(GLenum, GLuint) = nullptr;
    void(RK_API* TexParameteri)(GLenum, GLenum, GLint) = nullptr;
    void(RK_API* PixelStorei)(GLenum, GLint) = nullptr;
    void(RK_API* TexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) = nullptr;
    void(RK_API* TexSubImage2D)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*) = nullptr;
    // the water's scene copy (screen-space reflections): loaded on their own, the rest works without them
    void(RK_API* GenFramebuffers)(GLsizei, GLuint*) = nullptr;
    void(RK_API* BindFramebuffer)(GLenum, GLuint) = nullptr;
    void(RK_API* FramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint) = nullptr;
    void(RK_API* BlitFramebuffer)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLuint, GLenum) = nullptr;
    GLenum(RK_API* CheckFramebufferStatus)(GLenum) = nullptr;
    void(RK_API* GetFramebufferAttachmentParameteriv)(GLenum, GLenum, GLenum, GLint*) = nullptr;
    void(RK_API* ReadBuffer)(GLenum) = nullptr;
    void(RK_API* DrawBuffer)(GLenum) = nullptr;
    GLenum(RK_API* GetError)() = nullptr;
} g;
bool g_ssr_ok = false;

// tomb123.exe, Steam build 25209630 (PE time stamp / image size checked before anything is patched).
constexpr DWORD EXE_TIMESTAMP = 0x6AA156AA;
constexpr DWORD EXE_IMAGE_SIZE = 0xC973000;
// Its GL function table (filled by wglGetProcAddress in the GL set-up at 0x110F0) and the glDrawElements import.
constexpr uint32_t EXE_GL_DELETEPROGRAM = 0xC6AB7D0;
constexpr uint32_t EXE_GL_USEPROGRAM = 0xC6AB7E8;
constexpr uint32_t EXE_GL_UNIFORM4FV = 0xC6AB898;
constexpr uint32_t EXE_GL_UNIFORM1IV = 0xC6AB8C8;
constexpr uint32_t EXE_GL_UNIFORMMATRIX4FV = 0xC6AB8E0;
constexpr uint32_t EXE_IAT_DRAWELEMENTS = 0x66438;

// ------------------------------------------------------------------------------------------------ settings
// The look: the same ten values as the browser sample's sliders (and its trr.ini block).
struct Look {
    float amp;        // sideways relief of the walls, game units (1024 = one tile, Lara is about 760 tall)
    float vamp;       // up / down relief everywhere (Lara's feet stand on the flat collision floor)
    float flat_amp;   // extra up / down relief of floors and ceilings, zero at the tile edges
    float strata;     // broken horizontal ledges (0-2)
    float ridge;      // sharp folds instead of round bulges (0-2)
    float warp;       // how much the pattern is bent so it never lines up with the grid (0-2)
    float detail;     // pixel-level bumps (0-2)
    float cracks;     // crack depth and darkness (0-2)
    float relief;     // how much the bumps shade the light (0-2)
    float tint;       // colour patches and moss (0-2)
};
// [rock] preset: 0 = My look (the values in trr.ini; defaults = the owner's own tuning of 2026-12-07), then the
// browser sample's buttons. Ctrl+F9 steps through them while playing and writes the choice back.
constexpr int PRESETS = 5;
const char* const kPresetName[PRESETS] = {"custom (trr.ini)", "default", "rough cliffs", "subtle", "near original"};
Look g_look[PRESETS] = {
    {52, 20, 120, 0.60f, 1.00f, 1.00f, 2.00f, 1.65f, 1.05f, 2.00f},
    {70, 12, 28, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f},
    {130, 16, 45, 1.60f, 1.50f, 1.20f, 1.30f, 1.40f, 1.30f, 1.10f},
    {35, 6, 12, 0.60f, 0.60f, 0.80f, 0.60f, 0.50f, 0.70f, 0.60f},
    {15, 4, 6, 0.20f, 0.30f, 0.50f, 0.35f, 0.25f, 0.50f, 0.40f},
};
struct Settings {
    float tess_min = 14.0f;   // shortest edge piece near the camera, game units
    float tess_k = 0.02f;     // edge piece length grows by this much per unit of distance
    float tess_max = 64.0f;   // most pieces per edge
    bool cw = false;          // winding of the generated triangles (only if rooms vanish with ccw)
};
Settings g_set;
volatile int g_view = 0;     // 0 normal, 1 plain grey (shapes only), 2 texture classes in colour
volatile int g_preset = 0;
volatile bool g_per_texture = true;   // off: every texture is treated as rock
// The look's parameters changed (any thread bumps it; each program copy takes them when it differs).
std::atomic<unsigned> g_params_gen{1};
std::atomic<bool> g_weights_dirty{false};   // the corner weights must be worked out again (render thread)

// Texture classes (rock_tex.h letters): how much of the look each one gets. shape = weight of the displacement at its
// corners; the others multiply the look's bumps, cracks, relief shading and colour patches / moss.
// [rock] class_<letter>=shape,bumps,cracks,shade,colour in percent overrides a row.
struct ClassLook { float shape, detail, cracks, relief, tint; };
ClassLook g_cls[8] = {
    {0.00f, 0.00f, 0.00f, 0.00f, 0.00f},   // N none: water, lava, fire, sky, paintings
    {1.00f, 1.00f, 1.00f, 1.00f, 1.00f},   // R natural rock
    {1.00f, 1.00f, 0.80f, 1.00f, 1.00f},   // G ground
    {0.12f, 0.25f, 0.00f, 0.60f, 0.00f},   // S snow and sand: soft, no colour or moss (the snow layer shapes it)
    {0.00f, 0.50f, 0.50f, 0.80f, 0.60f},   // M masonry: edges stay straight
    {0.00f, 0.15f, 0.00f, 0.40f, 0.00f},   // O carvings, wood, metal, gold, tiles
    {0.50f, 0.60f, 0.00f, 0.90f, 0.00f},   // P plants
    {0.70f, 0.50f, 0.00f, 1.00f, 0.00f},   // F Atlantis flesh
};
// Grass and leaves: real blades grown by a geometry shader where a plant, ground or rock texture is green (not on snow,
// masonry, carvings, water). density 0 = none; height and wind scale the blades. Not part of the looks.
struct Grass { float density = 1.0f, height = 1.0f, wind = 1.0f; };
Grass g_grass;
const float kGrassClass[8] = {0.0f, 0.6f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f};   // N R G S M O P F
LARGE_INTEGER g_t0 = {};   // the blades' clock

// Snow (and sand) floors: the browser sample's values ([rock] snow_*; sample: rock\sample\snow_prints.html). A deep
// layer of snow (depth, game units: 180 is about shin-deep on Lara) that she wades through, digging a trench with the
// snow pushed up ahead and to the sides, prints pressed into its bottom; it fills in again over `refill` seconds (0 =
// it stays). Sand floors get a thin layer (sand) with prints only. Items lying in the snow sit in a hollow.
struct Snow {
    float depth = 180.0f, sand = 40.0f, drift = 0.8f;
    float prints = 1.0f, rim = 0.2f, ragged = 0.7f, tread = 0.3f, drag = 0.0f, size = 1.05f;
    float shade = 0.9f, slant = 0.35f, ao = 0.6f, packed = 0.8f;   // gentle: the trench reads, the snow stays bright
    float sparkle = 0.25f, glints = 0.2f;
    float wade = 0.7f, refill = 5.0f;
};
Snow g_snow;
// [rock] keys of the snow values (the browser sample's block of values for the game): factors in percent, depths and the
// refill in whole units / seconds.
struct SnowKey { const wchar_t* key; float Snow::*field; float lo, hi, scale; };
const SnowKey kSnowKeys[] = {
    {L"snow_depth", &Snow::depth, 0, 300, 1},     {L"sand_depth", &Snow::sand, 0, 120, 1},
    {L"snow_drift", &Snow::drift, 0, 2, 100},     {L"snow_wade", &Snow::wade, 0, 1, 100},
    {L"snow_refill", &Snow::refill, 0, 30, 1},    {L"snow_prints", &Snow::prints, 0, 1, 100},
    {L"snow_rim", &Snow::rim, 0, 1.5f, 100},      {L"snow_ragged", &Snow::ragged, 0, 1.5f, 100},
    {L"snow_tread", &Snow::tread, 0, 1, 100},     {L"snow_drag", &Snow::drag, 0, 1, 100},
    {L"snow_size", &Snow::size, 0.6f, 1.6f, 100}, {L"snow_shade", &Snow::shade, 0, 3, 100},
    {L"snow_slant", &Snow::slant, 0, 1, 100},     {L"snow_ao", &Snow::ao, 0, 2, 100},
    {L"snow_packed", &Snow::packed, 0, 2, 100},   {L"snow_sparkle", &Snow::sparkle, 0, 2, 100},
    {L"snow_glints", &Snow::glints, 0, 1, 100},
};
float snow_size() { return g_snow.size < 0.6f ? 0.6f : g_snow.size; }

// Cold fog: a cold haze in the air, mist lying low over the floors, and wisps drifting through, in the world itself:
// every surface the game draws (rooms, Lara, creatures, items, effects) takes the fog that lies between it and the eye,
// lit by the air's own light there (the rooms' ambient and lights). Caves (level 1) only for now: each level will get
// its own colour and amounts. [rock] fog_* in percent.
struct Fog {
    float haze = 1.0f;    // the haze in the air (distance)
    float mist = 1.0f;    // the mist lying over the floors
    float wisps = 1.0f;   // drifting clumps
    float light = 1.0f;   // how much the air's light shows in it (low: a dark fog)
    float ice = 1.0f;     // the specks in the air (ice crystals, dust, pollen, embers, spores; up to 1: how many; above: brighter)
    float shafts = 1.0f;  // light shafts: the room's main light through the dusty air, cut by everything that casts a shadow
    // water
    float caustics = 1.0f;   // the light's net dancing on everything under water
    float ripples = 1.0f;    // the surface: rings around Lara, the light's glints, foam along the edges
    float wet = 1.0f;        // stone wet along the water's edge, the light off the water playing on the walls above it
    float reflect = 1.0f;    // the surface mirrors the scene and shows what is below, bent by the waves (screen space)
    float breath = 1.0f;     // Lara's breath in the cold
    float flesh = 1.0f;      // Atlantis: the flesh walls breathe
};
Fog g_fog;
struct FogKey { const wchar_t* key; float Fog::*field; float lo, hi; };
const FogKey kFogKeys[] = {
    {L"fog_haze", &Fog::haze, 0, 3},         {L"fog_mist", &Fog::mist, 0, 3},     {L"fog_wisps", &Fog::wisps, 0, 3},
    {L"fog_light", &Fog::light, 0, 3},       {L"fog_ice", &Fog::ice, 0, 2},       {L"fog_shafts", &Fog::shafts, 0, 3},
    {L"water_caustics", &Fog::caustics, 0, 3}, {L"water_ripples", &Fog::ripples, 0, 3}, {L"water_wet", &Fog::wet, 0, 3},
    {L"fog_breath", &Fog::breath, 0, 2},     {L"flesh_breathe", &Fog::flesh, 0, 3},
    {L"water_reflect", &Fog::reflect, 0, 2},
};

// Each level's own air (the values above scale it: 1 = as made for that level). The fog's colour is the colour of the
// air where it is lit; haze, mist and wisps as for Caves at 1; specks: what floats in the air; shafts: how much the
// main light shows as beams, and their colour; breath: Lara's breath shows (cold).
enum Speck { SP_NONE, SP_ICE, SP_DUST, SP_POLLEN, SP_EMBERS, SP_SPORES };
struct Atmos {
    float rgb[3];
    float haze, mist, wisps, light;
    int speck;
    float specks;
    float shafts;
    float shaft_rgb[3];
    bool breath;
    float flesh;
};
const Atmos kAtmos[] = {
    // 0 Lara's Home: still indoor air, a little dust in the light from the windows
    {{0.78f, 0.76f, 0.72f}, 0.25f, 0.0f, 0.0f, 1.0f, SP_DUST, 0.5f, 1.0f, {1.00f, 0.93f, 0.80f}, false, 0.0f},
    // 1 Caves: the cold
    {{0.52f, 0.66f, 0.88f}, 1.0f, 1.0f, 1.0f, 1.0f, SP_ICE, 1.0f, 0.8f, {0.86f, 0.93f, 1.00f}, true, 0.0f},
    // 2 City of Vilcabamba: cool mountain air, a light mist over the ponds
    {{0.60f, 0.68f, 0.76f}, 0.35f, 0.3f, 0.25f, 1.0f, SP_DUST, 0.4f, 1.0f, {0.95f, 0.95f, 0.92f}, false, 0.0f},
    // 3 The Lost Valley: warm, damp air, mist by the falls, pollen
    {{0.64f, 0.72f, 0.62f}, 0.45f, 0.5f, 0.35f, 1.0f, SP_POLLEN, 0.6f, 1.1f, {1.00f, 0.94f, 0.78f}, false, 0.0f},
    // 4 Tomb of Qualopec: dry tomb dust
    {{0.64f, 0.60f, 0.54f}, 0.3f, 0.12f, 0.15f, 1.0f, SP_DUST, 0.7f, 1.2f, {1.00f, 0.90f, 0.74f}, false, 0.0f},
    // 5 St. Francis' Folly: a deep shaft, the air thickening below
    {{0.66f, 0.70f, 0.76f}, 0.35f, 0.25f, 0.15f, 1.0f, SP_DUST, 0.5f, 1.3f, {0.95f, 0.95f, 1.00f}, false, 0.0f},
    // 6 Colosseum: sun and dust
    {{0.80f, 0.72f, 0.58f}, 0.25f, 0.08f, 0.12f, 1.0f, SP_DUST, 0.6f, 1.0f, {1.00f, 0.90f, 0.70f}, false, 0.0f},
    // 7 Palace Midas: warm, golden
    {{0.80f, 0.72f, 0.56f}, 0.25f, 0.1f, 0.12f, 1.0f, SP_DUST, 0.4f, 1.0f, {1.00f, 0.86f, 0.60f}, false, 0.0f},
    // 8 The Cistern: damp, cool, mist over the water
    {{0.50f, 0.66f, 0.70f}, 0.4f, 0.45f, 0.25f, 1.0f, SP_DUST, 0.3f, 0.8f, {0.85f, 0.95f, 1.00f}, false, 0.0f},
    // 9 Tomb of Tihocan
    {{0.52f, 0.64f, 0.68f}, 0.35f, 0.35f, 0.2f, 1.0f, SP_DUST, 0.4f, 0.9f, {0.90f, 0.95f, 1.00f}, false, 0.0f},
    // 10 City of Khamoon: hot, sandy air
    {{0.86f, 0.72f, 0.52f}, 0.35f, 0.1f, 0.2f, 1.0f, SP_DUST, 0.8f, 1.3f, {1.00f, 0.86f, 0.62f}, false, 0.0f},
    // 11 Obelisk of Khamoon
    {{0.86f, 0.72f, 0.52f}, 0.35f, 0.1f, 0.2f, 1.0f, SP_DUST, 0.8f, 1.3f, {1.00f, 0.86f, 0.62f}, false, 0.0f},
    // 12 Sanctuary of the Scion
    {{0.84f, 0.72f, 0.54f}, 0.4f, 0.12f, 0.2f, 1.0f, SP_DUST, 0.6f, 1.2f, {1.00f, 0.88f, 0.66f}, false, 0.0f},
    // 13 Natla's Mines: dust and grime
    {{0.66f, 0.58f, 0.48f}, 0.35f, 0.18f, 0.2f, 1.0f, SP_DUST, 0.6f, 0.8f, {1.00f, 0.86f, 0.66f}, false, 0.0f},
    // 14 Atlantis: hot red air, spores, the walls breathe
    {{0.86f, 0.46f, 0.36f}, 0.35f, 0.25f, 0.25f, 1.0f, SP_SPORES, 0.7f, 0.6f, {1.00f, 0.62f, 0.45f}, false, 1.0f},
    // 15 The Great Pyramid: lava's heat, embers
    {{0.90f, 0.52f, 0.32f}, 0.3f, 0.12f, 0.2f, 1.0f, SP_EMBERS, 0.8f, 0.6f, {1.00f, 0.66f, 0.40f}, false, 1.0f},
    // 16 Return to Egypt, 17 Temple of the Cat
    {{0.86f, 0.72f, 0.52f}, 0.35f, 0.1f, 0.2f, 1.0f, SP_DUST, 0.8f, 1.3f, {1.00f, 0.86f, 0.62f}, false, 0.0f},
    {{0.84f, 0.72f, 0.54f}, 0.35f, 0.12f, 0.2f, 1.0f, SP_DUST, 0.7f, 1.2f, {1.00f, 0.88f, 0.66f}, false, 0.0f},
    // 18 Atlantean Stronghold, 19 The Hive
    {{0.86f, 0.46f, 0.36f}, 0.35f, 0.25f, 0.25f, 1.0f, SP_SPORES, 0.7f, 0.6f, {1.00f, 0.62f, 0.45f}, false, 1.0f},
    {{0.86f, 0.46f, 0.36f}, 0.35f, 0.25f, 0.25f, 1.0f, SP_SPORES, 0.8f, 0.6f, {1.00f, 0.62f, 0.45f}, false, 1.0f},
};
constexpr int kAtmosLevels = sizeof kAtmos / sizeof kAtmos[0];
const Atmos* atmos_of(int n) { return n >= 0 && n < kAtmosLevels ? &kAtmos[n] : nullptr; }
// the colour of what floats in the air, per kind
const float kSpeckRgb[6][3] = {{0, 0, 0}, {0.80f, 0.90f, 1.00f}, {1.00f, 0.92f, 0.78f}, {1.00f, 0.95f, 0.70f},
                               {1.00f, 0.55f, 0.18f}, {1.00f, 0.78f, 0.52f}};
// Which snow / sand (class S) textures are snow: the white ones (average colour about 210, 211, 212; texture 80 is
// snow with rock); the rest are yellow sand (average colours measured from the DDS files).
bool texture_is_snow(int id) {
    switch (id) {
        case 64: case 75: case 76: case 77: case 78: case 79: case 80: case 85: return true;
        default: return false;
    }
}

int class_of_texture(int id) {
    if (id < 0 || id >= rocktex::kTextureCount) return 4;
    const char* p = strchr(rocktex::kClassLetters, rocktex::kTextureClass[id]);
    return p ? static_cast<int>(p - rocktex::kClassLetters) : 4;
}

// ------------------------------------------------------------------------------------------------ GLSL
// Integer hash (pcg3d, Jarzynski & Olano 2020): the same numbers on every GPU and driver.
const char* const kNoise = R"GLSL(
uvec3 rk_pcg(uvec3 v) {
    v = v * 1664525u + 1013904223u;
    v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
    v ^= v >> 16u;
    v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
    return v;
}
vec3 rk_hash(vec3 c) {
    uvec3 u = rk_pcg(uvec3(ivec3(c) + ivec3(65536)));
    return vec3(u >> 8u) * (2.0 / 16777215.0) - 1.0;
}
// gradient noise, about -1..1
float rk_noise(vec3 p) {
    vec3 i = floor(p);
    vec3 f = p - i;
    vec3 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    float n000 = dot(rk_hash(i), f);
    float n100 = dot(rk_hash(i + vec3(1.0, 0.0, 0.0)), f - vec3(1.0, 0.0, 0.0));
    float n010 = dot(rk_hash(i + vec3(0.0, 1.0, 0.0)), f - vec3(0.0, 1.0, 0.0));
    float n110 = dot(rk_hash(i + vec3(1.0, 1.0, 0.0)), f - vec3(1.0, 1.0, 0.0));
    float n001 = dot(rk_hash(i + vec3(0.0, 0.0, 1.0)), f - vec3(0.0, 0.0, 1.0));
    float n101 = dot(rk_hash(i + vec3(1.0, 0.0, 1.0)), f - vec3(1.0, 0.0, 1.0));
    float n011 = dot(rk_hash(i + vec3(0.0, 1.0, 1.0)), f - vec3(0.0, 1.0, 1.0));
    float n111 = dot(rk_hash(i + vec3(1.0, 1.0, 1.0)), f - vec3(1.0, 1.0, 1.0));
    return 1.6 * mix(mix(mix(n000, n100, u.x), mix(n010, n110, u.x), u.y),
                     mix(mix(n001, n101, u.x), mix(n011, n111, u.x), u.y), u.z);
}
)GLSL";

// The shape: a height field (world position in, about -1..1 out; game coordinates, y grows downward, a tile is 1024),
// applied along the room corners' shared inward normal (the PN-AEN idea: one averaged normal per corner, so two faces
// meeting at an edge move it alike and nothing ever slides sideways and folds). Octaves finer than the tessellation
// around that point are left out (band-limited like a mip-mapped displacement map), so the shape does not swim as the
// tessellation changes with distance. Shared by the tessellation evaluation and the pixel shader (which works out the
// lighting normal from the same field per pixel, not from the triangles).
const char* const kHeight = R"GLSL(
uniform vec4 uRock;    // x wall relief, y extra relief everywhere, z floor / ceiling relief, w geometry on
uniform vec4 uShape;   // x strata, y ridge, z warp
float rk_band(float seg, float wavelength) { return 1.0 - smoothstep(wavelength * 0.12, wavelength * 0.3, seg); }
float rk_height(vec3 wp, float seg) {
    vec3 q = wp * (1.0 / 1024.0);
    vec3 w = vec3(rk_noise(q * 0.6 + vec3(3.1, 7.7, 1.3)),
                  rk_noise(q * 0.6 + vec3(17.3, 2.9, 11.1)),
                  rk_noise(q * 0.6 + vec3(29.9, 13.7, 5.3)));
    vec3 r = q + w * 0.8 * uShape.z;
    float h = rk_noise(r * 1.4);
    h += 0.5 * rk_noise(r * 3.3 + 7.0) * rk_band(seg, 310.0);
    h += 0.25 * rk_noise(r * 7.9 + 3.0) * rk_band(seg, 130.0);
    float rid = 1.0 - abs(rk_noise(r * 2.2 + 61.0));
    h += 0.55 * (rid * rid - 0.45) * uShape.y * rk_band(seg, 460.0);
    // broken ledges: a soft step every ~260 units of height, only in places
    float sy = wp.y * (1.0 / 260.0) + 2.5 * rk_noise(q * vec3(0.7, 0.15, 0.7) + 91.0);
    float st = smoothstep(0.45, 0.98, fract(sy)) - 0.5;
    float sa = smoothstep(0.0, 0.35, rk_noise(q * 0.45 + 13.0));
    h += 0.7 * st * sa * uShape.x * rk_band(seg, 260.0);
    return h;
}
// the relief for a corner normal: walls get uRock.x, floors and ceilings uRock.z, everything uRock.y more
float rk_amp(vec3 dn) { return (mix(uRock.x, uRock.z, dn.y * dn.y) + uRock.y) * 0.75; }
)GLSL";

// The corners' normal and weight as a field of the world position: the lattice filtered (trilinear) at the point
// itself. Room faces lie on the lattice's planes, so this is the blend of a face's own corners; and because it depends
// on the position only, a big face and the small faces along its edge (TR rooms are full of such T-junctions) get the
// same value at every shared spot and stay closed.
const char* const kLattice = R"GLSL(
uniform sampler3D uRockLat;   // per room corner: rgb the shared inward normal (0.5 + 0.5 n), a the shape weight
uniform vec4 uLatO;           // the lattice's world origin; w: 1 when there is one
vec4 rk_field(vec3 w) {
    if (uLatO.w < 0.5) return vec4(0.0);
    vec3 size = vec3(textureSize(uRockLat, 0));
    vec3 c = (w - uLatO.xyz) / vec3(1024.0, 256.0, 1024.0);
    if (any(lessThan(c, vec3(-0.5))) || any(greaterThan(c, size - 0.5))) return vec4(0.0);
    vec4 t = texture(uRockLat, (c + 0.5) / size);
    return vec4(t.rgb * 2.0 - 1.0, t.a);
}
)GLSL";

// Snow: on snow floors a deep layer stands above the floor (Lara's feet are on the floor, so she wades through it), on
// sand floors a thin one. It is shaped by soft drifts, dug out where she (or a wolf) went, pressed down to the floor
// under each print, and piled up where the snow was pushed; the map of all that slowly fills in again (the refill).
// Where the layer runs out onto the stone beside a snow floor it ends along a wandering line with a soft slope.
const char* const kSnowMap = R"GLSL(
uniform vec4 uSnow;    // x snow depth (game units), y prints (0..1), z pushed-up snow, w drifts
uniform vec4 uSnow2;   // x ragged, y tread, z sand depth, w the level's snow texture layer (-1: none)
uniform vec4 uSnow3;   // x light and shade, y low light, z hollows, w packed snow
uniform vec4 uSnow4;   // x sparkle, y glints, z the level's sand texture layer (-1: none), w on
uniform vec4 uSnowO;   // the map: xy world x / z of its corner, z units per texel, w texels across
uniform sampler2D uSnowDef;   // r pressed down (1 = to the floor), g pushed up, b the print's heading, a sole
vec4 rk_def_lin(vec2 xz) {
    if (uSnowO.w < 1.0) return vec4(0.0);
    vec2 t = (xz - uSnowO.xy) / (uSnowO.z * uSnowO.w);
    if (any(lessThan(t, vec2(0.0))) || any(greaterThan(t, vec2(1.0)))) return vec4(0.0);
    return textureLod(uSnowDef, t, 0.0);
}
// smooth: a cubic B-spline of the map from four bilinear taps (no 6-unit texel steps in the slopes)
vec4 rk_def(vec2 xz) {
    if (uSnowO.w < 1.0) return vec4(0.0);
    vec2 t = (xz - uSnowO.xy) / uSnowO.z - 0.5;
    if (any(lessThan(t, vec2(1.0))) || any(greaterThan(t, vec2(uSnowO.w - 2.0)))) return vec4(0.0);
    vec2 i = floor(t), f = t - i, f2 = f * f, f3 = f2 * f;
    vec2 w0 = (1.0 - 3.0 * f + 3.0 * f2 - f3) / 6.0, w1 = (4.0 - 6.0 * f2 + 3.0 * f3) / 6.0, w3 = f3 / 6.0;
    vec2 w2 = 1.0 - w0 - w1 - w3;
    vec2 g0 = w0 + w1, g1 = w2 + w3;
    vec2 c0 = (i - 0.5 + w1 / g0) / uSnowO.w, c1 = (i + 1.5 + w3 / g1) / uSnowO.w;
    return g0.y * (g0.x * textureLod(uSnowDef, c0, 0.0) + g1.x * textureLod(uSnowDef, vec2(c1.x, c0.y), 0.0))
         + g1.y * (g0.x * textureLod(uSnowDef, vec2(c0.x, c1.y), 0.0) + g1.x * textureLod(uSnowDef, c1, 0.0));
}
// the map softened over ~10 units, for the geometry (tessellation pieces are 16 units at best)
vec4 rk_def_soft(vec2 xz) {
    return 0.25 * (rk_def(xz + vec2(5.0, 5.0)) + rk_def(xz + vec2(-5.0, 5.0)) + rk_def(xz + vec2(5.0, -5.0))
                 + rk_def(xz + vec2(-5.0, -5.0)));
}
float rk_drift(vec2 xz) {
    return 0.8 + uSnow.w * (0.3 * rk_noise(vec3(xz * (1.0 / 900.0), 7.7)) + 0.08 * rk_noise(vec3(xz * (1.0 / 210.0), 3.1)));
}
// Where the layer runs out: k = the floor corners' marks here (1 on a snow floor, falling to 0 across the stone next to
// it); > 0 inside the layer. The line where it ends wanders between a fifth and four fifths of the way across.
float rk_edge_t(vec2 xz, float k) {
    return 1.8 * k - 0.9 + 0.34 * rk_noise(vec3(xz * (1.0 / 430.0), 2.3)) + 0.1 * rk_noise(vec3(xz * (1.0 / 120.0), 4.1));
}
float rk_edge(vec2 xz, float k) { return k >= 0.999 ? 1.0 : smoothstep(0.0, 0.4, rk_edge_t(xz, k)); }   // full on the floor itself
// the layer's height above the floor (game units). k: r the snow corners' weight here, g the sand corners'
float rk_snow_h(vec2 xz, vec2 k) {
    float kk = k.x + k.y;
    if (kk < 0.002) return 0.0;
    float e = rk_edge(xz, min(kk, 1.0));
    if (e <= 0.0) return 0.0;
    float D = (k.x * uSnow.x + k.y * uSnow2.z) / kk;
    vec4 d = rk_def_soft(xz);
    return D * e * max(0.0, rk_drift(xz) + uSnow.y * (uSnow.z * d.g - 1.05 * d.r));
}
)GLSL";

// Which room corners have the layer: r a snow floor meets there, g a sand floor (b, a: a wall's top / foot).
// The layer is a field of the position alone, so every face through a point lifts it by the same amount and nothing
// opens between faces: not at T-junctions, not where a slope meets a floor, not where a wall drops away. Around the
// point, in each of the four lattice columns, the snow / sand corner nearest in height (up to two steps up or down);
// bilinear in x and z they give how much layer there is and the floor's height. The lift is the layer's height there,
// eased off with the distance above or below that floor (never faster than the point moves, so nothing folds): a wall
// dropping away from a snowy edge rises with it at the top (the layer's side), a wall standing on a snow floor is
// pushed up at its foot and squeezed a little above the snow, a floor one step away keeps almost all of its height.
const char* const kSnowLat = R"GLSL(
uniform sampler3D uSnowLat;
// how far the layer lifts this point (P.y -= it). fn: the face's normal (up is -y). sw: x how much layer (0..1), y sand
// (0..1; + 2 on a wall, a steep slope or a ceiling), z how high the lifted point stands above the floor's own level
// (units; -1000 no layer near), w the layer's height on the floor here
float rk_snow_field(vec3 p, vec3 fn, out vec4 sw) {
    float wall = fn.y < -0.6 ? 0.0 : 2.0;
    sw = vec4(0.0, wall, -1000.0, 0.0);
    if (uSnow4.w < 0.5 || uLatO.w < 0.5) return 0.0;
    ivec3 size = textureSize(uSnowLat, 0);
    vec3 g = (p - uLatO.xyz) / vec3(1024.0, 256.0, 1024.0);
    ivec2 c0 = ivec2(floor(g.xz));
    vec2 f = g.xz - vec2(c0);
    int j0 = int(floor(g.y)) - 1;
    vec2 k = vec2(0.0);
    float ky = 0.0;
    for (int i = 0; i < 4; i++) {
        ivec2 cc = c0 + ivec2(i & 1, i >> 1);
        float w = ((i & 1) == 1 ? f.x : 1.0 - f.x) * ((i >> 1) == 1 ? f.y : 1.0 - f.y);
        if (w <= 0.0 || cc.x < 0 || cc.y < 0 || cc.x >= size.x || cc.y >= size.z) continue;
        float best = 9.0, jb = 0.0;
        vec2 m = vec2(0.0);
        for (int j = max(j0, 0); j <= min(j0 + 3, size.y - 1); j++) {
            vec2 t = texelFetch(uSnowLat, ivec3(cc.x, j, cc.y), 0).rg;
            float d = abs(g.y - float(j));
            if (t.x + t.y > 0.5 && d < best) { best = d; m = t; jb = float(j); }
        }
        k += w * m;
        ky += w * (m.x + m.y) * jb;
    }
    float kk = k.x + k.y;
    if (kk < 0.002) return 0.0;
    float ls = rk_snow_h(p.xz, k);
    float dy = p.y - (uLatO.y + 256.0 * ky / kk);   // > 0: below the floor's level
    float lift = ls * (1.0 - smoothstep(40.0, 40.0 + max(160.0, 1.7 * ls), abs(dy)));
    sw = vec4(min(kk, 1.0), k.y / kk + wall, lift - dy, ls);
    return lift;
}
)GLSL";

// Atlantis: the flesh walls breathe, slowly swelling and sinking back, each part in its own time. How much of the faces
// at a room corner are flesh is a field of the position (like the shape's), so neighbouring faces move together.
const char* const kFlesh = R"GLSL(
uniform sampler3D uFleshLat;   // per room corner: how much of the faces meeting there are flesh
uniform vec4 uFlesh;           // x how much they breathe (0 none), y seconds
float rk_flesh_pulse(vec3 wp) {
    if (uFlesh.x <= 0.0 || uLatO.w < 0.5) return 0.0;
    vec3 size = vec3(textureSize(uFleshLat, 0));
    vec3 c = (wp - uLatO.xyz) / vec3(1024.0, 256.0, 1024.0);
    if (any(lessThan(c, vec3(-0.5))) || any(greaterThan(c, size - 0.5))) return 0.0;
    float k = textureLod(uFleshLat, (c + 0.5) / size, 0.0).r;
    if (k < 0.01) return 0.0;
    float t = uFlesh.y;
    float ph = rk_noise(wp * (1.0 / 2200.0)) * 4.0;
    float b = sin(t * 1.25 + ph) * 0.65 + sin(t * 0.53 + ph * 1.7 + wp.y * (1.0 / 500.0)) * 0.35;
    return uFlesh.x * k * 40.0 * b;
}
)GLSL";

// What the shafts need from the game's uniforms, for the stages that do not declare them (tessellation, geometry).
const char* const kShadowDecl = "uniform sampler2DArrayShadow sShadow;\nuniform mat4 uShadowMatrix;\n"
                                "uniform vec4 uLightPos[4];\nuniform vec4 uLightCol[4];\n";

// The cold fog, for everything that draws the world (put in at the game's own fog line): per pixel for Lara, creatures,
// items and effects; for the rooms per point of their tessellation (the tessellation evaluation works it out, the pixel
// shader puts it on; dense near the eye, sparse far off). From the eye to the
// point it gathers what the air holds: the haze, the mist lying over the floors (the volume's r: thick at the floor,
// thinning out upward), and clumps moving with the air (the noise), each lit by the air's own light there (the
// volume's g), so a dark corner keeps a dark fog. LOD: the steps thin out with distance (and are closer together near
// the eye), the noise loses its fine octave and then goes; beyond 10000 units only the haze, worked out in one go.
// Textures only through textureLod (the room pixel shader redefines texture()).
//
// How the air moves (a flow map: two copies of the clumps, each carried along for 8 s and then put back while the
// other is seen, so every place can move its own way without the clumps tearing):
//   * its own drift: a direction that wanders from place to place and slowly with time; it creeps in the dark and goes
//     faster where it is lit (where the outside comes in);
//   * gusts from outside now and then: from the lit side into the dark (the volume's b, a), strongest where it is lit;
//     how far a gust has carried each copy comes from the CPU (uFogC.y / z), so it settles when the gust dies down;
//   * Lara: while she moves, the air around her swirls, is carried a little her way and clears, then settles again.
const char* const kFog = R"GLSL(
uniform vec4 uFogA;   // x haze, y ground mist, z wisps, w on
uniform vec4 uFogB;   // rgb the fog's colour, w how much the air's light shows in it
uniform vec4 uFogC;   // x seconds, y z how far the gusts carried the two copies (s at full strength), w the reach
                      // of the near detail (units)
uniform vec4 uFogD;   // xyz Lara (her middle), w how much she moves (0..1)
uniform vec4 uFogE;   // xyz the way she moves, w the gust now (0..1)
uniform vec4 uFogO;   // the volume's corner (world), w 1 when it is there
uniform vec4 uFogN;   // its texels across x, y, z (1024 x 128 x 1024 units each)
uniform vec4 uFogS;   // the light shafts: rgb their colour, w how strong (0 none)
uniform vec4 uFogF;   // x the dust that shows them, y how far they are followed (units)
uniform sampler3D uFogVol;     // r the ground mist, g the air's light, b a the way gusts blow (x, z; 0.5 none)
uniform sampler3D uFogNoise;   // tiling noise, 0..1, around 0.5
// Is the point (from the eye) in the main light, not in a shadow? The game's own shadow map of its main light (the
// one shadows are cast from: walls, pillars, Lara, creatures all in it); outside its view: no light.
float rk_lit(vec3 p) {
    vec4 sp = uShadowMatrix * vec4(p, 1.0);
    if (sp.w <= 1.0) return 0.0;
    sp.xyz /= sp.w;
    if (any(lessThan(sp.xy, vec2(0.002))) || any(greaterThan(sp.xy, vec2(0.998)))) return 0.0;
    return texture(sShadow, vec4(sp.xy, 0.0, clamp(sp.z, 0.0, 1.0)));
}
// The light shafts (volumetric light): along the ray from the eye the main light's light scattered toward the eye by
// the dust in the air, where the shadow map says the light gets there. Brighter looking toward the light (the dust
// scatters forward), streaked along the light's way (the dust's density, the same all along a beam), a point light
// fading out far from it. Evenly spaced steps up to uFogF.y.
vec3 rk_shafts(vec3 dir, float D, vec3 cam) {
    vec4 L = uLightPos[0];
    if (uFogS.w <= 0.0 || dot(uLightCol[0].xyz, vec3(1.0)) <= 0.0) return vec3(0.0);
    float Ds = min(D, uFogF.y);
    int Ns = int(clamp(6.0 + Ds / 260.0, 6.0, 26.0));
    float dt = Ds / float(Ns);
    float R = L.w > 0.5 ? max(3000.0, 0.8 * length(L.xyz)) : 1.0;
    float acc = 0.0;
    for (int i = 0; i < Ns; i++) {   // (a bound the compiler cannot unroll: the copies compile in a fraction)
        vec3 p = dir * (dt * (float(i) + 0.5));
        float vis = rk_lit(p);
        if (vis <= 0.0) continue;
        vec3 l = L.w > 0.5 ? L.xyz - p : L.xyz;
        float dl = max(length(l), 1.0);
        l /= dl;
        float att = L.w > 0.5 ? 1.0 / (1.0 + dl * dl / (R * R)) : 1.0;
        float cs = max(dot(l, dir), 0.0);
        float ph = 0.3 + 1.5 * cs * cs * cs * cs;
        vec3 w = p + cam;
        float st = 0.45 + 1.1 * textureLod(uFogNoise, (w - l * dot(w, l)) * (1.0 / 7000.0), 0.0).r;
        acc += vis * att * ph * st * st;
    }
    return uFogS.rgb * (uFogS.w * uFogF.x * dt * acc);
}
vec4 rk_fog_vol(vec3 p) {
    if (uFogO.w < 0.5) return vec4(0.0, 0.5, 0.5, 0.5);
    vec3 t = vec3((p.x - uFogO.x) / (1024.0 * uFogN.x), ((p.y - uFogO.y) / 128.0 + 0.5) / uFogN.y,
                  (p.z - uFogO.z) / (1024.0 * uFogN.z));
    return textureLod(uFogVol, t, 0.0);
}
// one copy of the clumps: flattened (mist lies in layers); the fine octave fades out with `near` (1 close by, 0 from
// the reach on)
float rk_fog_layer(vec3 q, float near) {
    q *= vec3(1.0, 1.8, 1.0);
    float n = textureLod(uFogNoise, q * (1.0 / 3200.0), 0.0).r;
    if (near > 0.0) {
        float f = textureLod(uFogNoise, q * (1.0 / 760.0) + vec3(0.31, 0.57, 0.13), 0.0).r;
        n = mix(n, 0.62 * n + 0.38 * f, near);
    }
    return n;
}
// how near Lara is, as much as she moves (0 when she stands)
float rk_fog_lara(vec3 p) {
    vec3 dl = p - uFogD.xyz;
    return uFogD.w * exp(-dot(dl, dl) * (1.0 / (700.0 * 700.0)));
}
// the clumps at p, moved by the air (v: the volume there)
float rk_fog_n(vec3 p, float near, vec4 v) {
    const float T = 8.0;
    float f0 = fract(uFogC.x / T), f1 = fract(uFogC.x / T + 0.5);
    float w0 = 1.0 - abs(2.0 * f0 - 1.0);
    // (the noise tile holds 8 cells: one cell is 1/8 of the scale below; here about 2500 units)
    float ang = textureLod(uFogNoise, p * (1.0 / 20000.0) + vec3(0.0, uFogC.x * 0.002, 0.0), 0.0).r * 9.42;
    float lit = smoothstep(0.15, 0.85, v.g);
    vec3 drift = vec3(cos(ang), -0.12, sin(ang)) * mix(4.0, 26.0, lit);   // (y is down: it rises a little)
    vec2 gd = v.ba * 2.0 - 1.0;
    vec3 gust = vec3(gd.x, 0.0, gd.y) * mix(25.0, 130.0, lit);
    vec3 q0 = p - drift * (f0 * T) - gust * uFogC.y;
    vec3 q1 = p - drift * (f1 * T) - gust * uFogC.z + vec3(517.0, 211.0, 333.0);
    float k = rk_fog_lara(p);
    if (k > 0.01) {   // Lara stirs it: a swirl (cells of about 750 units, moved at most 100: no folding), carried her way
        vec3 s = p * (1.0 / 6000.0);
        vec3 sw = vec3(textureLod(uFogNoise, s + uFogC.x * vec3(0.11, 0.07, 0.09), 0.0).r,
                       textureLod(uFogNoise, s + uFogC.x * vec3(-0.08, 0.10, 0.05) + 0.4, 0.0).r,
                       textureLod(uFogNoise, s + uFogC.x * vec3(0.06, -0.09, 0.12) + 0.7, 0.0).r) - 0.5;
        vec3 wv = (sw * 200.0 - uFogE.xyz * 240.0) * k;
        q0 += wv;
        q1 += wv;
    }
    return mix(rk_fog_layer(q1, near), rk_fog_layer(q0, near), w0);
}
// rel: the point from the eye (world axes). rgb: the light the fog puts in, a: how much of the point's own gets through
vec4 rk_cold_fog(vec3 rel) {
    if (uFogA.w < 0.5) return vec4(0.0, 0.0, 0.0, 1.0);
    float D = length(rel);
    if (D < 1.0) return vec4(0.0, 0.0, 0.0, 1.0);
    vec3 cam = vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);
    vec3 dir = rel / D;
    float Dm = min(D, 10000.0);
    int N = int(clamp(4.0 + Dm / 600.0, 4.0, 14.0));
    float T = 1.0, lg = 0.5;
    vec3 S = vec3(0.0);
    for (int i = 0; i < 14; i++) {
        if (i >= N) break;
        float a = float(i) / float(N), b = float(i + 1) / float(N);
        float e0 = Dm * a * a, e1 = Dm * b * b;   // closer together near the eye
        float t = 0.5 * (e0 + e1);   // (no per-pixel jitter: without the game smoothing over frames it shows as a grid)
        vec3 p = cam + dir * t;
        vec4 v = rk_fog_vol(p);
        lg = v.g;
        float n = t < 2.5 * uFogC.w ? rk_fog_n(p, 1.0 - smoothstep(0.4 * uFogC.w, uFogC.w, t), v) : 0.5;
        // the haze; the mist (thick in its clumps; cleared a little around Lara while she moves); the wisps, mostly
        // low down, more of them while a gust blows in where it is lit
        float gusty = 1.0 + 0.6 * uFogE.w * smoothstep(0.15, 0.85, v.g);
        float sig = uFogA.x * 0.2e-4 + uFogA.y * 1.1e-3 * v.r * (0.3 + 1.4 * n * n) * (1.0 - 0.4 * rk_fog_lara(p))
                  + uFogA.z * 0.3e-3 * smoothstep(0.56, 0.82, n) * (0.12 + v.r) * gusty;
        // lit by the air's light: dark where the room is dark, glowing where it is lit; the mist a little whiter
        vec3 c = uFogB.rgb * (0.03 + 0.65 * uFogB.w * v.g) * (1.0 + 0.2 * v.r);
        float st = exp(-sig * (e1 - e0));
        S += T * (1.0 - st) * c;
        T *= st;
    }
    if (D > Dm) {   // further on: the haze alone
        float st = exp(-uFogA.x * 0.2e-4 * (D - Dm));
        S += T * (1.0 - st) * uFogB.rgb * (0.03 + 0.65 * uFogB.w * lg);
        T *= st;
    }
    // the shafts, seen through about half the haze in front of them
    S += rk_shafts(dir, D, cam) * exp(-uFogA.x * 0.1e-4 * min(D, uFogF.y));
    return vec4(S, T);
}
)GLSL";

// The fog put onto a pixel (f: rk_cold_fog's answer). mode: 0 premultiplied colour, 1 opaque, 2 added light (it fades
// to black), 3 multiplied (it fades to white); the draw's own blending (uFogN.w) wins over the game's line.
const char* const kFogApply = R"GLSL(
vec4 rk_fog_apply(vec4 d, vec4 f, int mode) {
    if (uFogN.w > 1.5) mode = int(uFogN.w + 0.5);
    if (mode == 0) d.xyz = d.xyz * f.a + f.rgb * d.w;
    else if (mode == 1) d.xyz = d.xyz * f.a + f.rgb;
    else if (mode == 2) d.xyz *= f.a;
    else d.xyz = mix(vec3(d.w), d.xyz, f.a);
    return d;
}
)GLSL";

// Water. Under the surface the game shades everything by a slow noise (shadeUW: d *= 0.25 + k * 2); that becomes
// caustics: the net of light the waves focus onto the floor, moving all the time, sharp near the surface and fading
// with depth, stretched on the walls. Along the edge the stone is wet (darker, with a sheen) up to a ragged line above
// the water, and on the walls just above it the light thrown off the water plays. On the surface: rings spreading from
// Lara (swimming, climbing in or out, falling in), the main light glinting, foam along the edges where the water meets
// the stone. The water map (built from the rooms as they are now, flipped rooms too) says where the water is.
const char* const kWater = R"GLSL(
uniform vec4 uWater;    // x caustics, y the surface (rings, glints, foam), z wet stone, w seconds
uniform vec4 uWaterO;   // the water map: x z its corner (world), z w its cells across x and z (1024 units each)
uniform sampler2D uWaterMap;   // per cell: r the water's surface (y) here or next to it, g how far from water (cells,
                               // 0 water), b which sides meet the stone (1 -x, 2 +x, 4 -z, 8 +z), a its depth (0: no water)
uniform vec4 uRipple[8];       // rings: x z where, y when (seconds), w how strong (0 none)
uniform sampler2D uWaveTex;    // the waves around Lara, 256 x 256: r the height (units), g the light their caustics
                               // bring to the floor below (1 as on still water)
uniform vec4 uWaveO;           // x z the grid's corner (world), z units per cell, w 1 while it runs
// the waves' own caustics at a point of the floor (1 where they bring nothing)
float rk_wave_caustic(vec2 xz) {
    if (uWaveO.w < 0.5) return 1.0;
    const float N = 256.0;
    vec2 t = (xz - uWaveO.xy) / uWaveO.z;
    if (any(lessThan(t, vec2(2.0))) || any(greaterThan(t, vec2(N - 3.0)))) return 1.0;
    float edge = smoothstep(2.0, 30.0, min(min(t.x, t.y), min(N - t.x, N - t.y)));
    return mix(1.0, textureLod(uWaveTex, t / N, 0.0).g, edge);
}
vec4 rk_water_cell(vec2 xz) {
    if (uWaterO.z < 1.0) return vec4(0.0, 9.0, 0.0, 0.0);
    ivec2 c = ivec2(floor((xz - uWaterO.xy) * (1.0 / 1024.0)));
    if (any(lessThan(c, ivec2(0))) || c.x >= int(uWaterO.z) || c.y >= int(uWaterO.w)) return vec4(0.0, 9.0, 0.0, 0.0);
    return texelFetch(uWaterMap, c, 0);
}
// cells of moving points: the distances to the nearest two
vec2 rk_cw(vec2 p, float t) {
    vec2 i = floor(p), f = p - i;
    float f1 = 9.0, f2 = 9.0;
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            vec2 c = vec2(float(x), float(y));
            vec3 h = rk_hash(vec3(i + c, 7.0)) * 0.5 + 0.5;
            vec2 o = 0.5 + 0.36 * vec2(sin(t * (0.55 + 0.45 * h.z) + 6.2831853 * h.x),
                                       cos(t * (0.5 + 0.45 * h.x) + 6.2831853 * h.y));
            vec2 r = c + o - f;
            float d = dot(r, r);
            if (d < f1) { f2 = f1; f1 = d; } else if (d < f2) { f2 = d; }
        }
    return sqrt(vec2(f1, f2));
}
// the caustic net at a point of the floor (0 dark .. about 2 where two nets cross)
float rk_caustic(vec2 xz, float t) {
    vec2 w = xz * (1.0 / 380.0);
    w += 0.25 * vec2(sin(w.y * 1.7 + t * 0.7), cos(w.x * 1.5 - t * 0.6));
    vec2 F = rk_cw(w, t);
    float c1 = 1.0 - smoothstep(0.0, 0.12, F.y - F.x);
    vec2 G = rk_cw(xz * (1.0 / 230.0) + 11.3, t * 1.3 + 4.0);
    float c2 = 1.0 - smoothstep(0.0, 0.10, G.y - G.x);
    return c1 * c1 * 0.75 + c2 * c2 * 0.45 + 0.8 * c1 * c2;
}
// what the game's underwater shading multiplies by (h: depth below the surface, k: the game's slow noise there)
float rk_uw_light(vec3 wp, float h, float k) {
    float orig = 0.25 + k * 2.0;
    if (uWater.x <= 0.0) return orig;
    vec3 cam = vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);
    float far = 1.0 - smoothstep(5000.0, 11000.0, length(wp - cam));
    float deep = exp(-max(h, 0.0) / 2600.0);
    float c = rk_caustic(wp.xz + vec2(0.35, 0.2) * max(h, 0.0), uWater.w) * far;   // (cast slantwise: stretched on walls)
    float mine = rk_wave_caustic(wp.xz);   // Lara's own waves focusing the light: brighter lines, darker gaps
    float lit = (0.45 + 0.45 * k + max(uWater.x, 0.0) * (2.5 * deep + 0.3) * c) * max(0.25, 1.0 + 1.6 * (mine - 1.0) * deep);
    // (the game shades Lara this way all over while she swims at the surface: no caustics on what is above it)
    return mix(orig, lit, min(uWater.x, 1.0) * smoothstep(-24.0, 40.0, h));
}
// Wet stone by the water: x how wet (0..1), y the light off the water playing here (walls just above it)
vec2 rk_wet(vec3 wp, vec3 n) {
    if (uWater.z <= 0.0) return vec2(0.0);
    vec4 m = rk_water_cell(wp.xz);
    if (m.g > 1.5) return vec2(0.0);
    float above = m.r - wp.y;   // (y grows downward) how far above the water
    if (above < -60.0) return vec2(0.0);   // under it: the game's underwater shading
    float edge = 60.0 + 45.0 * rk_noise(wp * (1.0 / 150.0)) + 15.0 * rk_noise(wp * (1.0 / 37.0));
    float wet = (1.0 - smoothstep(edge, edge + 120.0, above)) * (m.g > 0.5 ? 0.85 : 1.0);
    float play = (1.0 - smoothstep(30.0, 600.0, above)) * smoothstep(-50.0, -10.0, above) * (1.0 - abs(n.y));
    return vec2(min(wet * uWater.z, 1.0), play * uWater.z);
}
// the light off the water on a wall: the caustic net, upright
float rk_water_play(vec3 wp) {
    return rk_caustic(vec2(wp.x + wp.z, wp.y * 1.7), uWater.w * 1.2);
}
// The surface: the slopes of the rings at a point
vec2 rk_ripple_slope(vec2 xz) {
    vec2 s = vec2(0.0);
    for (int i = 0; i < 8; i++) {
        vec4 r = uRipple[i];
        if (r.w <= 0.0) continue;
        float age = uWater.w - r.y;
        if (age < 0.0 || age > 4.5) continue;
        vec2 dv = xz - r.xz;
        float d = length(dv);
        float x = d - (50.0 + age * 300.0);
        float env = exp(-x * x * (1.0 / (2.0 * 110.0 * 110.0))) * exp(-age * 0.8) * r.w / (1.0 + d * (1.0 / 450.0));
        s += dv / max(d, 1.0) * (cos(x * (6.2831853 / 52.0)) * env);
    }
    return s;
}
// The water's own waves around Lara: a wave equation solved on a grid of 8-unit cells that follows her (the CPU,
// 60 steps a second), stirred by her hands, feet and body where they move through the surface, by her falling in
// and climbing out, and thrown back by the pool's walls. The slope of its height field.
vec2 rk_wave_slope(vec2 xz) {
    if (uWaveO.w < 0.5) return vec2(0.0);
    const float N = 256.0;
    vec2 t = (xz - uWaveO.xy) / uWaveO.z;
    if (any(lessThan(t, vec2(2.0))) || any(greaterThan(t, vec2(N - 3.0)))) return vec2(0.0);
    vec2 uv = t / N;
    float e = 1.0 / N;
    float hx = textureLod(uWaveTex, uv + vec2(e, 0.0), 0.0).r - textureLod(uWaveTex, uv - vec2(e, 0.0), 0.0).r;
    float hz = textureLod(uWaveTex, uv + vec2(0.0, e), 0.0).r - textureLod(uWaveTex, uv - vec2(0.0, e), 0.0).r;
    float edge = smoothstep(2.0, 30.0, min(min(t.x, t.y), min(N - t.x, N - t.y)));
    return vec2(hx, hz) * (edge / (2.0 * uWaveO.z));
}
// Screen-space reflections and refraction (the way UE's single-layer water and most AAA water do it): the scene drawn
// before the water (colour and depth, copied once a frame) is looked into. Below: the scene behind the surface, pushed
// aside by the waves' tilt as far as the water is deep there, and darkened toward the water's own colour with depth
// (Beer-Lambert). Above: a ray along the mirrored view, marched across the depth buffer (growing steps, then a binary
// search between the last two) until it passes behind what is drawn there; that colour, faded at the screen's edges
// and with distance; where it finds nothing, the game's own reflection of the room's ambient light. Mixed by Fresnel.
uniform sampler2D uSceneCol;
uniform sampler2D uSceneDep;
uniform vec4 uScene;    // the viewport: xy its corner, zw its size (pixels)
uniform vec4 uScene2;   // x 1: this frame's copy is there, y refraction, z reflections
mat4 rk_iP = mat4(1.0); // the projection, inverted (rk_ssr_water sets it)
vec3 rk_view(vec3 p) { return vec3(dot(uViewMatrix[0].xyz, p), dot(uViewMatrix[1].xyz, p), dot(uViewMatrix[2].xyz, p)); }
vec3 rk_unview(vec3 v) { return v.x * uViewMatrix[0].xyz + v.y * uViewMatrix[1].xyz + v.z * uViewMatrix[2].xyz; }
// the scene's point at uv (from the eye, world axes)
vec3 rk_scene_at(vec2 uv) {
    float d = textureLod(uSceneDep, uv, 0.0).r;
    vec4 q = rk_iP * vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
    return rk_unview(q.xyz / q.w);
}
// a point (from the eye) on the screen: uv, and w > 0 when it is in front of the eye
vec3 rk_on_screen(vec3 p) {
    vec4 c = uProjMatrix * vec4(rk_view(p), 1.0);
    return vec3(c.xy / max(abs(c.w), 1e-4) * 0.5 + 0.5, c.w);
}
vec4 rk_ssr_water(vec3 p, vec3 n, vec3 fallback) {
    rk_iP = inverse(uProjMatrix);
    vec2 uv0 = (gl_FragCoord.xy - uScene.xy) / uScene.zw;
    vec3 V = normalize(p);
    vec3 nn = dot(n, V) > 0.0 ? -n : n;   // facing the eye
    float lp = length(p);
    float F = 0.02 + 0.98 * pow(1.0 - clamp(dot(-V, nn), 0.0, 1.0), 5.0);
    // refraction
    float deep = max(length(rk_scene_at(uv0)) - lp, 0.0);
    vec3 vt = rk_view(nn - vec3(0.0, -1.0, 0.0));   // the waves' tilt (a still surface's normal is (0, -1, 0))
    vec2 uvr = clamp(uv0 + vt.xy * (0.05 * uScene2.y * clamp(deep / 500.0, 0.0, 1.0)), vec2(0.001), vec2(0.999));
    float dr = length(rk_scene_at(uvr)) - lp;
    if (dr < 0.0) { uvr = uv0; dr = deep; }   // (something in front of the water there: not that)
    vec3 T = exp(-max(dr, 0.0) * vec3(0.00040, 0.00014, 0.00010));
    vec3 refr = textureLod(uSceneCol, uvr, 0.0).rgb * T + fallback * 0.08 * (1.0 - T);
    // reflection
    vec3 refl = fallback;
    if (uScene2.z > 0.0) {
        vec3 R = reflect(V, nn);
        float t = 24.0, t0 = 0.0;
        vec2 uvh = vec2(0.0);
        float hit = 0.0;
        for (int i = 0; i < 28; i++) {
            vec3 s = rk_on_screen(p + R * t);
            if (s.z <= 0.0 || any(lessThan(s.xy, vec2(0.0))) || any(greaterThan(s.xy, vec2(1.0)))) break;
            float ls = length(rk_scene_at(s.xy)), lr = length(p + R * t);
            if (lr > ls && lr - ls < 90.0 + t * 0.12) {
                float a = t0, b = t;   // between the last step in front and this one behind
                for (int k = 0; k < 5; k++) {
                    float m = 0.5 * (a + b);
                    vec3 sm = rk_on_screen(p + R * m);
                    if (length(p + R * m) > length(rk_scene_at(sm.xy))) b = m; else a = m;
                }
                uvh = rk_on_screen(p + R * b).xy;
                t = b;
                hit = 1.0;
                break;
            }
            t0 = t;
            t = t * 1.2 + 16.0;
        }
        if (hit > 0.0) {
            float edge = smoothstep(0.0, 0.07, min(min(uvh.x, uvh.y), min(1.0 - uvh.x, 1.0 - uvh.y)));
            float k = edge * (1.0 - smoothstep(7000.0, 14000.0, t)) * smoothstep(-0.2, 0.15, R.y * -1.0 + 0.2);
            refl = mix(fallback, textureLod(uSceneCol, uvh, 0.0).rgb, k * uScene2.z);
        }
    }
    return vec4(mix(refr, refl, F), 1.0);
}
// the surface's slope: the simulated waves where they run, the drawn rings elsewhere
vec2 rk_surface_slope(vec2 xz) {
    vec2 s = rk_wave_slope(xz) * 3.0;
    if (uWaveO.w < 0.5) s += rk_ripple_slope(xz) * 0.2;
    return s * uWater.y;
}
// what the surface adds: the main light glinting off the waves, foam along the edges (lev: how bright it is around)
vec3 rk_water_add(vec3 wp, vec3 pos, vec3 n, float lev) {
    vec3 vv = normalize(-pos);
    vec4 L = uLightPos[0];
    vec3 l = normalize(L.xyz - pos * L.w);
    vec3 add = vec3(0.0);
    if (dot(n, vv) > 0.0 && dot(n, l) > 0.0) {
        float nh = max(dot(n, normalize(l + vv)), 0.0);
        float sp = pow(nh, 260.0) * 3.0 + pow(nh, 40.0) * 0.12;
        add += vec3(1.0, 0.97, 0.9) * sp * lev;
    }
    vec4 m = rk_water_cell(wp.xz);
    if (m.a > 0.5 && m.b > 0.5) {
        vec2 f = fract((wp.xz - uWaterO.xy) * (1.0 / 1024.0)) * 1024.0;
        int sides = int(m.b + 0.5);
        float d = 1e6;
        if ((sides & 1) != 0) d = min(d, f.x);
        if ((sides & 2) != 0) d = min(d, 1024.0 - f.x);
        if ((sides & 4) != 0) d = min(d, f.y);
        if ((sides & 8) != 0) d = min(d, 1024.0 - f.y);
        float nz = rk_noise(vec3(wp.xz * (1.0 / 42.0), uWater.w * 0.35)) * 0.6
                 + rk_noise(vec3(wp.xz * (1.0 / 13.0), uWater.w * 0.6)) * 0.3;
        float width = 85.0 + 35.0 * sin(uWater.w * 0.9 + dot(wp.xz, vec2(0.004, 0.003)));   // lapping
        float foam = (1.0 - smoothstep(width * 0.2, width, d + nz * 32.0)) * smoothstep(-0.35, 0.3, nz);
        add += vec3(0.82, 0.88, 0.92) * foam * 0.75 * lev;
    }
    return add * uWater.y;
}
)GLSL";

const char* const kTesMain = R"GLSL(
    precise vec3 w0 = tc_vWorldPos[0];
    precise vec3 w1 = tc_vWorldPos[1];
    precise vec3 w2 = tc_vWorldPos[2];
    precise vec3 wp = b.x * w0 + b.y * w1 + b.z * w2;
    vec3 n = normalize(b.x * tc_vNormal[0] + b.y * tc_vNormal[1] + b.z * tc_vNormal[2]);
    vec3 cam = vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);
    if (uIce.x > 0.5) {   // the crystal pass: the geometry shader only needs where the floor is
        vWorldPos = wp;
        vNormal = n;
        gl_Position = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }
    // the corners' shared normal and weight at this very point (a field of the position: closed at every T-junction)
    vec4 fc = rk_field(wp);
    vec3 an = fc.xyz;
    float k = fc.w;
    float al = length(an);
    vec3 dn = al > 0.05 ? an / al : n;
    float A = uRock.w > 0.5 ? rk_amp(dn) * k : 0.0;
    float seg = max(uRock3.x, length(wp - cam) * uRock3.y);
    float h = A > 0.5 ? rk_height(wp, seg) : 0.0;
    float fp = rk_flesh_pulse(wp);
    vec3 P = wp + dn * (h * A + fp);
    vec4 sw = vec4(0.0, 0.0, -1000.0, 0.0);
    if (uRock.w > 0.5) {   // the snow layer (y grows downward): a floor or a wall by the triangle itself
        vec3 tn = cross(w1 - w0, w2 - w0);
        float tl = length(tn);
        tn = tl > 1e-3 ? tn / tl : n;
        P.y -= rk_snow_field(wp, dot(tn, n) < 0.0 ? -tn : tn, sw);
    }
    vNormal = n;
    vFaceN = n;
    vRock = vec4(h * min(k, 1.0), 0.0, A, fp * (1.0 / 40.0));   // (w: how far the flesh swelled, -1..1)
    vSnowW = sw;
    vUndisp = wp;
    vAvgN = dn;
    vWorldPos = P;
    vec3 p = P - cam;
    vPos = p;
    vFog = clamp(exp(-((length(p) / 15000.0) * (length(p) / 15000.0))), 0.0, 1.0);
    vColdFog = rk_cold_fog(p);   // per point of the tessellation: finer near the eye, coarser far off
    gl_Position = uProjMatrix * vec4(dot(uViewMatrix[0].xyz, p), dot(uViewMatrix[1].xyz, p), dot(uViewMatrix[2].xyz, p), 1.0);
}
)GLSL";

// Pixel shader additions. Bumps: Mikkelsen's surface gradient from screen derivatives of a procedural height (no
// tangents needed). Octaves finer than the pixel footprint fade out, so far walls do not shimmer.
const char* const kFsFuncs = R"GLSL(
vec2 rk_worley(vec3 p) {
    vec3 i = floor(p);
    vec3 f = p - i;
    float f1 = 9.0, f2 = 9.0;
    for (int z = -1; z <= 1; z++)
    for (int y = -1; y <= 1; y++)
    for (int x = -1; x <= 1; x++) {
        vec3 c = vec3(float(x), float(y), float(z));
        vec3 r = c + rk_hash(i + c) * 0.42 + 0.5 - f;
        float d = dot(r, r);
        if (d < f1) { f2 = f1; f1 = d; } else if (d < f2) { f2 = d; }
    }
    return sqrt(vec2(f1, f2));
}
// 0..1, 1 in the middle of a crack. q in tiles, fw = pixel footprint in tiles.
float rk_crack(vec3 q, float fw) {
    vec3 w = vec3(rk_noise(q * 1.7), rk_noise(q * 1.7 + 19.1), rk_noise(q * 1.7 + 37.7)) * 0.3;
    vec2 F = rk_worley(q * 1.6 + w);
    float edge = F.y - F.x;
    float width = 0.022 * (0.5 + abs(rk_noise(q * 3.1 + 5.0)));
    float weff = max(width, fw * 1.6 * 3.0);   // thinner than ~3 pixels: wider and fainter, never a flickering line
    float c = (1.0 - smoothstep(0.0, weff, edge)) * (width / weff);
    return c * smoothstep(-0.1, 0.3, rk_noise(q * 0.9 + 71.0));
}
vec3 rk_bump(vec3 n, vec3 p, float h) {
    vec3 dpdx = dFdx(p), dpdy = dFdy(p);
    float dhdx = dFdx(h), dhdy = dFdy(h);
    vec3 r1 = cross(dpdy, n), r2 = cross(n, dpdx);
    float det = dot(dpdx, r1);
    if (abs(det) < 1e-8) return n;
    vec3 gr = (dhdx * r1 + dhdy * r2) * sign(det);
    return normalize(abs(det) * n - gr);
}
// an octave of this wavelength fades out well before a pixel covers a quarter of it (no crawling specks when moving)
float rk_oct(float fw, float len) { return 1.0 - smoothstep(len * 0.07, len * 0.18, fw); }
int rk_cls = 1;          // this pixel's texture class (set by rk_detail)
float rk_shade_k = 1.0;  // its relief shading multiplier
float rk_snowmask = 0.0; // how white and colourless its texture is (snow)
// ---- the snow layer at this pixel (set by rk_snow_surface before the face's own bumps)
float rk_sn_k = 0.0;          // the layer here (floors): 0 none .. 1 full
float rk_sn_kk = 0.0;         // the floor corners' weight (where the layer runs out)
float rk_sn_cover = 0.0;      // how much the layer hides the face's own texture
float rk_sn_sand = 0.0;       // 1 sand, 0 snow
float rk_sn_snow = 0.0;       // the pixel shows snow (white): glints, blue in the shade
vec3 rk_sn_col = vec3(0.82);  // the layer's own colour where it covers the face
// the surface with the pixel-sized detail: lumps in the pushed-up snow, the sole's lugs, sand ripples or fine snow
float rk_snow_hp(vec2 xz, float fw, float kk, float sand) {
    float e = rk_edge(xz, kk);
    if (e <= 0.0) return 0.0;
    float D = mix(uSnow.x, uSnow2.z, sand);
    vec4 d = rk_def(xz);
    float pr = uSnow.y * d.r;
    float lump = 1.0 + uSnow2.x * 0.35 * rk_noise(vec3(xz * (1.0 / 16.0), 1.7)) * rk_oct(fw, 16.0);
    float h = D * max(0.0, rk_drift(xz) + uSnow.z * uSnow.y * d.g * lump - 1.05 * pr);
    float inside = smoothstep(0.55, 0.9, pr);
    if (uSnow2.y > 0.0 && inside > 0.0) {   // the sole's lugs at the bottom of a print, along its heading
        ivec2 tc = clamp(ivec2((xz - uSnowO.xy) / uSnowO.z), ivec2(0), ivec2(int(uSnowO.w) - 1));
        vec4 tx = texelFetch(uSnowDef, tc, 0);
        float a = tx.b * 6.2831853;
        vec2 fwd = vec2(sin(a), cos(a));
        float u = dot(xz, fwd) * (1.0 / 12.0), v = dot(xz, vec2(fwd.y, -fwd.x)) * (1.0 / 10.0);
        float ru = abs(fract(u) - 0.5), rv = abs(fract(v + 0.5 * floor(u)) - 0.5);
        float lug = (1.0 - smoothstep(0.22, 0.3, ru)) * (1.0 - smoothstep(0.26, 0.34, rv));
        h -= uSnow2.y * 4.0 * lug * inside * tx.a * rk_oct(fw, 12.0);
    }
    if (sand > 0.5) {   // wind ripples, flattened where something pressed
        float ph = dot(xz, vec2(0.8, 0.6)) * (1.0 / 34.0) + 1.6 * rk_noise(vec3(xz * (1.0 / 260.0), 5.5));
        h += uSnow.w * 2.2 * sin(ph * 6.2831853) * (1.0 - clamp(pr * 1.4, 0.0, 1.0)) * rk_oct(fw, 34.0);
    } else {
        h += 0.6 * rk_noise(vec3(xz * (1.0 / 40.0), 9.1)) * (1.0 - 0.7 * clamp(pr, 0.0, 1.0)) * rk_oct(fw, 40.0);
    }
    return h * e;
}
// the prints alone (drifts left out): the hollows' shade and the shadows
float rk_ph(vec2 xz, float D) {
    vec4 d = rk_def_lin(xz);
    return D * max(-0.8, uSnow.y * (uSnow.z * d.g - 1.05 * d.r));
}
// how much the snow around stands above this point (mean slope up to the rims): the hollows' shade
float rk_cavity(vec2 xz, float p0, float D) {
    const vec2 K[8] = vec2[8](vec2(1.0, 0.0), vec2(0.0, 1.0), vec2(-1.0, 0.0), vec2(0.0, -1.0),
                              vec2(0.707, 0.707), vec2(-0.707, 0.707), vec2(-0.707, -0.707), vec2(0.707, -0.707));
    float occ = 0.0;
    for (int i = 0; i < 8; i++) {
        float r = i < 4 ? 18.0 : 40.0;
        occ += max(0.0, rk_ph(xz + K[i] * r, D) - p0) / r;
    }
    return occ * 0.125;
}
// the key light: the room's light, brought down toward the horizon by "low light" (so the prints read)
vec3 rk_key(vec3 pos) {
    vec3 lv = uLightPos[0].xyz - pos * uLightPos[0].w;
    vec3 L = dot(lv, lv) > 1.0 ? normalize(lv) : vec3(0.0, -1.0, 0.0);
    L = normalize(L + vec3(0.2, -0.9, 0.15));
    vec2 hz = normalize(L.xz + vec2(0.3, 0.2));
    float el = mix(asin(clamp(-L.y, 0.0, 1.0)), 0.3, uSnow3.y);
    return vec3(hz.x * cos(el), -sin(el), hz.y * cos(el));
}
// in the shadow of a pile or a trench wall: a few steps toward the light over the prints
float rk_shadow(vec2 xz, float p0, vec3 K, float D) {
    float hl = length(K.xz);
    if (hl < 0.05) return 0.0;
    vec2 dir = K.xz / hl;
    float tn = -K.y / hl, s = 0.0;
    for (int i = 1; i <= 5; i++) {
        float r = 8.0 * float(i) * (1.0 + 0.25 * float(i));
        s = max(s, smoothstep(0.0, 8.0, rk_ph(xz + dir * r, D) - p0 - r * tn));
    }
    return s;
}
// Glints: a few crystals (cells of 3 units), each a point that flashes when its facet mirrors the light to the eye;
// dimmer and gone where a pixel covers several cells (no flicker in the distance).
float rk_glint(vec3 x, vec3 n, vec3 V, vec3 K, float fw) {
    const float cell = 3.0;
    vec2 c = floor(x.xz / cell);
    vec3 r = rk_hash(vec3(c, 17.0));
    if (r.x * 0.5 + 0.5 > uSnow4.y * 0.1) return 0.0;
    vec3 f = normalize(rk_hash(vec3(c, 29.0)) * 0.55 + n);
    float g = smoothstep(0.975, 0.995, dot(f, normalize(V + K)));
    vec2 q = x.xz / cell - c - 0.5 - 0.3 * r.yz;
    float rad = max(0.3, 0.6 * fw / cell);
    g *= (1.0 - smoothstep(rad * 0.4, rad, length(q))) * min(1.0, 0.09 / (rad * rad));
    return g * (1.0 - smoothstep(cell * 0.8, cell * 2.0, fw));
}
// The layer at this pixel: how much it covers the face (the stone it spilled onto, rock painted in a snow texture, a
// wall lifted into it) and with what colour (snow or sand), and on floors its normal. x: the point before the layer
// lifted it, wp: after.
vec3 rk_snow_surface(vec3 x, vec3 wp, vec3 n, vec3 fn) {
    int layer = clamp(int(vLayer + 0.5), 0, 255);
    bool own = int(uLayerCls[layer >> 2][layer & 3] + 0.5) == 3;   // a snow / sand texture: the layer is its own
    vec3 a = texture(sTex0, vec3(vTexCoord.xy, vLayer)).rgb;
    float mx = max(a.r, max(a.g, a.b)), mn = min(a.r, min(a.g, a.b));
    float white = smoothstep(0.45, 0.65, mx) * (1.0 - smoothstep(0.07, 0.16, (mx - mn) / max(mx, 0.001)));
    float fw = length(fwidth(wp));
    bool wall = vSnowW.y > 1.5;
    rk_sn_sand = clamp(vSnowW.y - (wall ? 2.0 : 0.0), 0.0, 1.0);
    float sand = step(0.5, rk_sn_sand);
    if (wall) {   // white where the layer lifted it: the side of the layer over a drop, a lip where it meets a wall
        float ls = vSnowW.w, h = vSnowW.z + 10.0 * rk_noise(wp * (1.0 / 23.0));
        rk_sn_cover = smoothstep(0.5, 6.0, ls) * smoothstep(-34.0, -18.0, h) * (1.0 - smoothstep(ls + 2.0, ls + 18.0, h));
    } else {
        rk_sn_kk = clamp(vSnowW.x, 0.0, 1.0);
        float t = rk_edge_t(x.xz, rk_sn_kk);
        rk_sn_k = rk_sn_kk >= 0.999 ? 1.0 : smoothstep(0.0, 0.4, t);
        if (own) rk_sn_cover = sand > 0.5 ? 0.0 : (1.0 - white) * rk_sn_k;
        else rk_sn_cover = max(smoothstep(-0.04, 0.05, t), 0.85 * smoothstep(0.4, 0.62, rk_noise(vec3(x.xz * (1.0 / 38.0), 6.6)))
                                                                  * smoothstep(-0.28, -0.06, t));   // and a few patches
    }
    // the layer's colour: matched to the snow floors next to it in Caves, or sand, softly varied. Not the texture
    // page projected from above: a page holds other pictures too, and empty parts that are black.
    if (rk_sn_cover > 0.0)
        rk_sn_col = (sand > 0.5 ? vec3(0.66, 0.5, 0.3) : vec3(0.76, 0.77, 0.79))
                  * (1.0 + 0.05 * rk_noise(wp * (1.0 / 90.0)) + 0.03 * rk_noise(wp * (1.0 / 23.0) + 4.4));
    rk_sn_snow = (1.0 - sand) * max(own ? white : 0.0, rk_sn_cover);
    if (rk_sn_k <= 0.001) return n;
    float e = clamp(fw * 0.9, 2.0, 6.0);
    float h0 = rk_snow_hp(x.xz, fw, rk_sn_kk, sand);
    float hx = rk_snow_hp(x.xz + vec2(e, 0.0), fw, rk_sn_kk, sand);
    float hz = rk_snow_hp(x.xz + vec2(0.0, e), fw, rk_sn_kk, sand);
    // the surface is y = floor - h (y grows downward); its upward normal is (dh/dx, -1, dh/dz) negated in x and z
    vec3 ns = normalize(vec3(-(hx - h0) / e, -1.0, -(hz - h0) / e));
    return normalize(mix(n, ns, smoothstep(0.0, 0.3, max(rk_sn_k, rk_sn_cover))));
}
// The snow's light, gentle: the trench and the prints read, the snow stays bright and soft. Returns what the room's
// light is multiplied by; tint and add (sheen, glints) are added to.
vec3 rk_snow_light(vec3 x, vec3 n, vec3 fn, vec3 pos, inout vec3 tint, inout vec3 add) {
    float ks = rk_sn_k;
    float D = mix(uSnow.x, uSnow2.z, step(0.5, rk_sn_sand));
    vec3 K = rk_key(pos);
    float p0 = rk_ph(x.xz, D);
    float ao = 1.0 - clamp(uSnow3.z * 0.25 * rk_cavity(x.xz, p0, D), 0.0, 0.3);
    float sh = uSnow3.x > 0.0 && ks > 0.001 ? rk_shadow(x.xz, p0, K, D) : 0.0;
    float a = 0.5 + 0.5 * dot(n, K), b = 0.5 + 0.5 * dot(fn, K);
    float m = pow(clamp(a / max(b, 0.15), 0.3, 1.8), uSnow3.x) * mix(1.0, ao, ks) * (1.0 - 0.2 * min(uSnow3.x, 1.0) * sh * ks);
    vec3 mul = vec3(clamp(m, 0.62, 1.5));
    mul *= mix(vec3(1.0), vec3(0.88, 0.94, 1.0), clamp((sh * 0.8 + (1.0 - ao) * 1.2) * ks * rk_sn_snow, 0.0, 1.0));
    vec4 d = rk_def(x.xz);
    float pr = clamp(uSnow.y * d.r, 0.0, 1.0) * ks;
    vec3 pc = mix(vec3(0.84, 0.74, 0.62), vec3(0.88, 0.92, 0.98), rk_sn_snow);   // packed: sand darker, snow bluish
    tint *= max(mix(vec3(1.0), pc, pr * uSnow3.w), vec3(0.3));
    tint *= 1.0 + (0.04 + 0.05 * uSnow.y * d.g) * ks * rk_sn_snow;   // fresh snow a touch brighter, piles more
    vec3 V = normalize(-pos);
    float fw = length(fwidth(x));
    add += vec3(pow(max(dot(n, normalize(V + K)), 0.0), 48.0) * 0.25 * pr * min(uSnow3.w, 1.5) * rk_sn_snow);
    add += vec3(0.92, 0.96, 1.0) * rk_glint(x, n, V, K, fw) * uSnow4.x * 1.4 * ks * rk_sn_snow * (1.0 - pr);
    return mul;
}
vec3 rk_detail(vec3 wp, vec3 n, out float ao, out vec3 tint) {
    // the class of the texture this face shows, and how much of the look it gets
    int layer = clamp(int(vLayer + 0.5), 0, 255);
    rk_cls = int(uLayerCls[layer >> 2][layer & 3] + 0.5);
    vec4 k = uCls[clamp(rk_cls, 0, 7)];
    // snow on any texture (white, colourless): soft, no cracks, no colour patches or moss
    vec3 a = texture(sTex0, vec3(vTexCoord.xy, vLayer)).rgb;
    float mx = max(a.r, max(a.g, a.b)), mn = min(a.r, min(a.g, a.b));
    float snow = smoothstep(0.45, 0.65, mx) * (1.0 - smoothstep(0.07, 0.16, (mx - mn) / max(mx, 0.001)));
    rk_snowmask = snow;
    snow = max(snow, rk_sn_cover);   // under the snow layer's cover: no rock bumps, cracks, colour or moss
    vec3 q = wp * (1.0 / 1024.0);
    float fw = length(fwidth(wp));
    float h = 0.0;
    h += 7.0 * rk_noise(q * 5.1) * rk_oct(fw, 200.0);
    h += 3.5 * rk_noise(q * 12.0 + 5.0) * rk_oct(fw, 85.0);
    h += 1.6 * rk_noise(q * 28.0 + 9.0) * rk_oct(fw, 36.0);
    float rid = 1.0 - abs(rk_noise(q * 4.0 + 33.0));
    h += 5.0 * rid * rid * rk_oct(fw, 120.0);
    h *= uRock2.x * k.x * (1.0 - 0.75 * snow);
    float ck = uRock2.y * k.y * (1.0 - snow);
    float c = ck > 0.0 ? rk_crack(q, fw * (1.0 / 1024.0)) * ck : 0.0;
    h -= 12.0 * c;
    vec3 nb = rk_bump(n, wp, h);
    ao = clamp(1.0 + 0.45 * vRock.x + 0.025 * h - 0.6 * min(c, 1.0), 0.3, 1.15);
    float m = rk_noise(q * 0.8 + 101.0);
    vec3 t = mix(vec3(0.80, 0.78, 0.74), vec3(1.10, 1.07, 1.02), clamp(0.5 + 0.9 * m, 0.0, 1.0));
    float moss = smoothstep(0.6, 0.92, -nb.y) * smoothstep(0.1, 0.5, rk_noise(q * 1.9 + 57.0))
               * clamp(0.6 - vRock.x, 0.0, 1.0);
    t = mix(t, t * vec3(0.72, 0.9, 0.6), moss * 0.55);
    tint = mix(vec3(1.0), t, uRock2.w * k.w * (1.0 - snow));
    rk_shade_k = k.z;
    return nb;
}
float rk_light(vec3 n, vec3 nf, vec3 pos, float ao) {
    vec3 lv = uLightPos[0].xyz - pos * uLightPos[0].w;
    vec3 L = dot(lv, lv) > 1.0 ? normalize(lv) : vec3(0.0, -1.0, 0.0);
    L = normalize(L + vec3(0.2, -0.9, 0.15));
    float a = 0.5 + 0.5 * dot(n, L);
    float b = 0.5 + 0.5 * dot(nf, L);
    float s = clamp(a / max(b, 0.2), 0.45, 1.6);
    return mix(1.0, s, uRock2.z * rk_shade_k) * mix(1.0, ao, min(rk_shade_k, 1.0));
}
// the "texture classes" view: N blue, R grey, G brown, S white, M orange, O purple, P green, F pink
vec3 rk_class_colour(int c) {
    const vec3 col[8] = vec3[8](vec3(0.10, 0.12, 0.35), vec3(0.50, 0.50, 0.50), vec3(0.45, 0.30, 0.15),
                               vec3(0.92, 0.92, 0.95), vec3(0.85, 0.48, 0.12), vec3(0.55, 0.28, 0.70),
                               vec3(0.22, 0.62, 0.18), vec3(0.90, 0.45, 0.55));
    return col[clamp(c, 0, 7)];
}
// The shape's normal at this pixel, from the height field itself at the undisplaced point (not from the tessellated
// triangles, whose points slide as the tessellation changes with distance: lighting from them crawls).
vec3 rk_pixel_normal(vec3 x, vec3 dn, float A, vec3 fn, vec3 cam) {
    if (A < 0.5) return fn;
    vec3 t1 = normalize(cross(fn, abs(fn.y) < 0.95 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
    vec3 t2 = cross(fn, t1);
    float seg = max(uRock3.x, length(x - cam) * uRock3.y);
    float e = max(3.0, seg * 0.35);
    vec3 p0 = x + dn * (rk_height(x, seg) * A);
    vec3 pa = x + t1 * e + dn * (rk_height(x + t1 * e, seg) * A);
    vec3 pb = x + t2 * e + dn * (rk_height(x + t2 * e, seg) * A);
    vec3 nn = normalize(cross(pa - p0, pb - p0));
    return dot(nn, fn) < 0.0 ? -nn : nn;
}
// Where the shape turns a face far from its own direction (the sides of a bulge), its UV mapping stretches: there the
// texture is projected from the world on the three axes instead (triplanar, as terrain cliffs do in AAA engines),
// blended by how far the face turned. The game's own texture lookups in main() come here (the #define below).
float rk_tri_w = 0.0;
vec3 rk_tri_n = vec3(0.0, -1.0, 0.0);
vec3 rk_tri_p = vec3(0.0);
vec4 rk_tex(sampler2DArray s, vec3 c) {
    vec3 q = rk_tri_p * (1.0 / 1024.0);
    vec3 qx = dFdx(q), qy = dFdy(q);
    vec4 a = texture(s, c);
    if (rk_tri_w <= 0.001) return a;
    vec3 m = abs(rk_tri_n);
    m *= m;
    m *= m;
    m /= max(m.x + m.y + m.z, 1e-4);
    vec4 t = vec4(0.0);
    float used = 0.0;
    if (m.x > 0.02) { t += m.x * textureGrad(s, vec3(fract(q.zy), c.z), qx.zy, qy.zy); used += m.x; }
    if (m.y > 0.02) { t += m.y * textureGrad(s, vec3(fract(q.xz), c.z), qx.xz, qy.xz); used += m.y; }
    if (m.z > 0.02) { t += m.z * textureGrad(s, vec3(fract(q.xy), c.z), qx.xy, qy.xy); used += m.z; }
    return mix(a, t / max(used, 1e-4), rk_tri_w);
}
float rk_tex(sampler2DArrayShadow s, vec4 c) { return texture(s, c); }
vec4 rk_tex(sampler3D s, vec3 c) { return texture(s, c); }
)GLSL";

// Grass and leaves (geometry shader). Every room triangle passes through unchanged; on green parts of plant, ground and
// rock textures it adds blades. Where a blade stands comes from a world grid in the face's plane (12 units), not from
// the tessellation, so the same spot always has the same blade. Floors grow upright grass, walls broader leaves that
// grow out and hang down; each takes its colour from the texture where it grows (the pixel shader samples there) and
// sways a little in the wind.
const char* const kGsBladeTail = R"GLSL(
    vColdFog = b.x * te_vColdFog[0] + b.y * te_vColdFog[1] + b.z * te_vColdFog[2];   // the fog of the face it grows on
    vec3 cam = vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);
    vWorldPos = P;
    vec3 p = P - cam;
    vPos = p;
    vFog = clamp(exp(-((length(p) / 15000.0) * (length(p) / 15000.0))), 0.0, 1.0);
    vNormal = N;
    vFaceN = N;
    vRock = vec4(0.0, 1.0 + v, 0.0, 0.0);
    vUndisp = P;
    vAvgN = N;
    vSnowW = vec4(0.0, 0.0, -1000.0, 0.0);
    gl_Position = uProjMatrix * vec4(dot(uViewMatrix[0].xyz, p), dot(uViewMatrix[1].xyz, p), dot(uViewMatrix[2].xyz, p), 1.0);
    EmitVertex();
}
)GLSL";

// Ice crystals (diamond dust), drawn by a second draw of each opaque room draw (the crystal pass, uIce.x 1: light added
// on top, no depth written). The tessellation control keeps only floors near the eye, in pieces of 160 units or more;
// here each piece gets the air columns over a grid of 110 units whose foot lies in its ground plan (one piece owns each
// column, so no crystal comes twice), up to two crystals in each (three in four of them at full amount), sinking
// slowly through 900 units and coming round again, swaying. A soft sprite facing the eye, a few pixels across at any
// distance, lit by the air's light (the fog's volume), faint most of the time and glinting now and then; they fade out
// from 1500 to 2500 units (and right at the eye).
const char* const kIceGs = R"GLSL(
uniform vec4 uIce;      // x 1: the speck pass, y seconds, z how many (0..1), w how bright
uniform vec4 uIce2;     // x what floats: 1 ice, 2 dust, 3 pollen, 4 embers, 5 spores; y Lara's breath (0 none)
uniform vec4 uIceC;     // rgb their colour
uniform vec4 uBreath;   // xyz her mouth (world), w seconds since this breath began (< 0: none)
uniform vec4 uBreathD;  // xyz the way she faces, w where her feet are (y)
// Curl noise (Bridson et al. 2007): the curl of a noise vector field is divergence-free, so what it carries swirls in
// eddies like real air and never bunches up or thins out. Three noise potentials, the curl by central differences.
vec3 rk_curl(vec3 p) {
    const float e = 0.1;
    vec3 a = vec3(0.0, 31.4, 0.0), b = vec3(17.7, 0.0, 9.3), c = vec3(5.1, 13.9, 27.2);
    float dzy = rk_noise(p + c + vec3(0.0, e, 0.0)) - rk_noise(p + c - vec3(0.0, e, 0.0));
    float dyz = rk_noise(p + b + vec3(0.0, 0.0, e)) - rk_noise(p + b - vec3(0.0, 0.0, e));
    float dxz = rk_noise(p + a + vec3(0.0, 0.0, e)) - rk_noise(p + a - vec3(0.0, 0.0, e));
    float dzx = rk_noise(p + c + vec3(e, 0.0, 0.0)) - rk_noise(p + c - vec3(e, 0.0, 0.0));
    float dyx = rk_noise(p + b + vec3(e, 0.0, 0.0)) - rk_noise(p + b - vec3(e, 0.0, 0.0));
    float dxy = rk_noise(p + a + vec3(0.0, e, 0.0)) - rk_noise(p + a - vec3(0.0, e, 0.0));
    return vec3(dzy - dyz, dxz - dzx, dyx - dxy) * (1.0 / (2.0 * e));
}
// one sprite facing the eye: vUndisp the corner (-1..1), vRock x brightness, y glint (a cross of light), z 1 a soft puff;
// vFaceN its colour
void rk_ice_quad(vec3 c, float r, vec3 cam, float bright, float glint, float puff, vec3 col) {
    vec3 rt = uViewMatrix[0].xyz * r, up = uViewMatrix[1].xyz * r;
    for (int k = 0; k < 4; k++) {
        vec2 q = vec2((k & 1) == 1 ? 1.0 : -1.0, k >= 2 ? 1.0 : -1.0);
        vec3 p = c + rt * q.x + up * q.y - cam;
        vUndisp = vec3(q, 0.0);
        vRock = vec4(bright, glint, puff, 0.0);
        vFaceN = col;
        gl_Position = uProjMatrix * vec4(dot(uViewMatrix[0].xyz, p), dot(uViewMatrix[1].xyz, p),
                                         dot(uViewMatrix[2].xyz, p), 1.0);
        EmitVertex();
    }
    EndPrimitive();
}
// Lara's breath in the cold: a little cloud from her mouth every few seconds, drifting forward and up, spreading and
// fading. Drawn by the floor piece she stands on (one piece, one invocation).
int rk_breath(vec2 a0, vec2 a1, vec2 a2, float det, vec3 W0, vec3 W1, vec3 W2, vec3 cam) {
    if (gl_InvocationID != 0 || uIce2.y <= 0.0 || uBreath.w < 0.0 || uBreath.w > 2.2) return 0;
    vec2 pt = uBreath.xz;
    float l1 = ((pt.x - a0.x) * (a2.y - a0.y) - (a2.x - a0.x) * (pt.y - a0.y)) / det;
    float l2 = ((a1.x - a0.x) * (pt.y - a0.y) - (pt.x - a0.x) * (a1.y - a0.y)) / det;
    vec3 b = vec3(1.0 - l1 - l2, l1, l2);
    if (any(lessThan(b, vec3(0.0)))) return 0;
    if (abs(b.x * W0.y + b.y * W1.y + b.z * W2.y - uBreathD.w) > 200.0) return 0;
    float a = uBreath.w;
    float g = rk_fog_vol(uBreath.xyz).g;
    vec3 col = mix(vec3(0.85, 0.9, 1.0), uFogB.rgb, 0.3) * (0.25 + 0.75 * g);
    float alpha = smoothstep(0.0, 0.18, a) * (1.0 - smoothstep(0.45, 2.1, a)) * 0.075 * uIce2.y;
    int n = 0;
    for (int k = 0; k < 5; k++) {
        vec3 j = rk_hash(vec3(float(k), 3.7, 1.1));
        float kk = 0.7 + 0.15 * float(k);
        vec3 c = uBreath.xyz + uBreathD.xyz * (10.0 + a * 52.0 * kk) + vec3(0.0, -a * 16.0, 0.0) + j * (5.0 + a * 20.0);
        rk_ice_quad(c, 6.0 + a * 30.0 * kk, cam, alpha, 0.0, 1.0, col);
        ++n;
    }
    return n;
}
void rk_ice() {
    vec3 W0 = te_vWorldPos[0], W1 = te_vWorldPos[1], W2 = te_vWorldPos[2];
    vec3 cam = vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);
    vec2 a0 = W0.xz, a1 = W1.xz, a2 = W2.xz;
    float det = (a1.x - a0.x) * (a2.y - a0.y) - (a2.x - a0.x) * (a1.y - a0.y);
    if (abs(det) < 1.0) return;
    int made = rk_breath(a0, a1, a2, det, W0, W1, W2, cam);
    if (uIce.z <= 0.0) return;
    int kind = int(uIce2.x + 0.5);
    const float s = 110.0, H = 900.0;
    vec2 lo = min(a0, min(a1, a2)), hi = max(a0, max(a1, a2));
    ivec2 c0 = ivec2(floor(lo / s - 0.5)), c1 = ivec2(floor(hi / s - 0.5)) + 1;
    float t = uIce.y;
    for (int cz = c0.y; cz <= c1.y; ++cz) {
        for (int cx = c0.x; cx <= c1.x; ++cx) {
            if ((cx & 1) + 2 * (cz & 1) != gl_InvocationID) continue;
            vec2 pt = (vec2(float(cx), float(cz)) + 0.5) * s;
            float l1 = ((pt.x - a0.x) * (a2.y - a0.y) - (a2.x - a0.x) * (pt.y - a0.y)) / det;
            float l2 = ((a1.x - a0.x) * (pt.y - a0.y) - (pt.x - a0.x) * (a1.y - a0.y)) / det;
            vec3 b = vec3(1.0 - l1 - l2, l1, l2);
            if (any(lessThan(b, vec3(0.0)))) continue;
            float fy = b.x * W0.y + b.y * W1.y + b.z * W2.y;
            for (int k = 0; k < 2; k++) {
                if (made >= RK_ICE) return;
                vec3 h = rk_hash(vec3(float(cx), float(cz), 31.0 + 17.0 * float(k))) * 0.5 + 0.5;
                if (h.z > uIce.z * 0.75) continue;
                vec3 h2 = rk_hash(vec3(float(cz), float(cx), 97.0 + 5.0 * float(k))) * 0.5 + 0.5;
                // how each kind moves (y is down: up from the floor): ice sinks, dust hangs and turns, pollen falls
                // slowly, embers fly up, spores rise
                float up, sway, size;
                if (kind == 4) { up = mod(h.x * H + t * (45.0 + 55.0 * h2.x), H); sway = 26.0; size = 0.0042; }
                else if (kind == 5) { up = mod(h.x * H + t * (4.0 + 7.0 * h2.x), H); sway = 22.0; size = 0.0085; }
                else if (kind == 3) { up = mod(h.x * H - t * (3.0 + 5.0 * h2.x), H); sway = 40.0; size = 0.0050; }
                else if (kind == 2) { up = mod(h.x * H + t * (1.5 + 3.0 * h2.x) * (h2.z > 0.5 ? 1.0 : -1.0), H); sway = 30.0; size = 0.0030; }
                else { up = mod(h.x * H - t * (6.0 + 10.0 * h2.x), H); sway = 16.0; size = 0.0038; }
                float sp = kind == 4 ? 1.6 : 1.0;
                vec3 c = vec3(pt.x + (h.y - 0.5) * s * 0.7 + sway * sin(t * sp * (0.21 + 0.2 * h2.y) + 6.28 * h2.z),
                              fy - 25.0 - up,
                              pt.y + (h2.y - 0.5) * s * 0.7 + sway * cos(t * sp * (0.17 + 0.2 * h2.x) + 6.28 * h.y));
                // carried along eddies of the air (curl noise, slowly changing): they swirl round each other
                if (kind >= 2) c += rk_curl(c * (1.0 / 900.0) + vec3(t * 0.03, t * 0.05, -t * 0.02)) * (kind == 4 ? 45.0 : 70.0);
                float d = length(c - cam);
                float fade = smoothstep(0.0, 90.0, up) * (1.0 - smoothstep(H - 160.0, H, up)) *
                             (1.0 - smoothstep(1500.0, 2500.0, d)) * smoothstep(60.0, 160.0, d);
                if (fade <= 0.01) continue;
                float tw = pow(0.5 + 0.5 * sin(t * (1.3 + 2.6 * h2.z) + 40.0 * h.x), 14.0);   // a glint now and then
                float g = rk_fog_vol(c).g;
                float bright, glint = 0.0;
                vec3 col = uIceC.rgb;
                if (kind == 1) { bright = (0.12 + 0.88 * g) * (0.22 + 2.4 * tw); glint = tw; }
                else if (kind == 2 || kind == 3) {   // dust, pollen: lit where the light falls on them (the shafts),
                    vec3 cr = c - cam;                 // brightest looking toward the light (they scatter forward)
                    vec4 L = uLightPos[0];
                    vec3 l = normalize(L.w > 0.5 ? L.xyz - cr : L.xyz);
                    float cs = max(dot(l, normalize(cr)), 0.0);
                    float ph = 0.12 + 1.7 * cs * cs * cs * cs * cs * cs;
                    float lit = rk_lit(cr) * ph;
                    bright = kind == 2 ? (0.02 + 1.8 * lit) * (0.35 + 0.65 * g) * (0.6 + 1.2 * tw)
                                       : (0.12 + 0.6 * g) * (0.4 + 1.2 * lit) * (0.7 + 0.6 * tw);
                } else if (kind == 4) {   // embers glow by themselves and flicker
                    float fl = 0.5 + 0.5 * sin(t * (9.0 + 7.0 * h2.y) + 30.0 * h.y);
                    bright = 0.55 + 0.9 * fl * fl;
                    col = mix(col, vec3(1.0, 0.85, 0.45), fl * 0.5);
                } else bright = (0.1 + 0.4 * g) * (0.6 + 0.5 * sin(t * 0.7 + 20.0 * h.x));   // spores: a dim glow
                bright *= fade * uIce.w;
                float r = max(1.4, size * d) * (0.6 + 0.5 * h.y) * (1.0 + 0.8 * glint);
                rk_ice_quad(c, r, cam, bright, glint, 0.0, col);
                ++made;
            }
        }
    }
}
)GLSL";

const char* const kGsMain = R"GLSL(
vec2 rk_plane(vec3 w, int ax) { return ax == 1 ? w.xz : (ax == 0 ? w.zy : w.xy); }
// One blade, wound to face the camera the way the room's own faces are wound (the game culls back faces).
void rk_blade(vec3 b, vec3 base, vec3 fn, vec3 h, vec3 cam, float ws) {
    float flr = clamp(-fn.y, 0.0, 1.0);
    vec3 grow = normalize(mix(fn, vec3(0.0, -1.0, 0.0), 0.6 * flr));
    float r1 = h.x * 0.5 + 0.5, r2 = h.y * 0.5 + 0.5, r3 = fract(h.z * 7.13 + 0.37);
    float height = uGrass.y * mix(45.0, 115.0, r1 * r1) * mix(0.55, 1.0, flr);
    float width = mix(4.5, 8.0, r2) * mix(2.2, 1.0, flr);
    vec3 t0 = normalize(cross(grow, abs(grow.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
    float ang = r3 * 6.2831853;
    vec3 side = cos(ang) * t0 + sin(ang) * cross(grow, t0);
    vec3 lean = cross(side, grow);
    float bend = mix(0.15, 0.55, fract(r1 * 5.3 + r2));
    vec3 droop = vec3(0.0, 1.0, 0.0) * ((1.0 - flr) * 0.6 * height);
    float t = uGrass.w;
    float gust = 0.55 + 0.45 * rk_noise(vec3(base.xz * 0.0012, t * 0.2));
    float sway = sin(t * 1.9 + dot(base.xz, vec2(0.011, 0.007)) + r1 * 6.0) * gust * uGrass.z;
    vec3 wind = vec3(0.93, 0.0, 0.37) * (sway * height * 0.07);
    vec3 tip = base + grow * height + lean * (bend * height) + droop + wind;
    vec3 mid = base + grow * (height * 0.55) + lean * (bend * height * 0.22) + droop * 0.3 + wind * 0.3;
    vec3 tocam = cam - base;
    if (dot(cross(side, mid - base), tocam) * ws < 0.0) side = -side;
    vec3 N = normalize(grow + normalize(tocam) * 0.4);
    float w = width * 0.5;
    rk_blade_out(b, base - side * w, N, 0.0);
    rk_blade_out(b, base + side * w, N, 0.0);
    rk_blade_out(b, mid - side * (w * 0.6), N, 0.55);
    rk_blade_out(b, mid + side * (w * 0.6), N, 0.55);
    rk_blade_out(b, tip, N, 1.0);
    EndPrimitive();
}
void main() {
    if (uIce.x > 0.5) {   // the crystal pass: only the crystals
        rk_ice();
        return;
    }
    if (gl_InvocationID == 0) {
        rk_corner_out(0);
        rk_corner_out(1);
        rk_corner_out(2);
        EndPrimitive();
    }
    if (uGrass.x <= 0.0) return;
    int layer = clamp(int(te_vLayer[0] + 0.5), 0, 255);
    int cls = clamp(int(uLayerCls[layer >> 2][layer & 3] + 0.5), 0, 7);
    float cw = uGrassCls[cls >> 2][cls & 3] * uGrass.x;
    if (cw <= 0.0) return;
    vec3 W0 = te_vWorldPos[0], W1 = te_vWorldPos[1], W2 = te_vWorldPos[2];
    vec3 cam = vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);
    float lod = 1.0 - smoothstep(2500.0, 7000.0, length((W0 + W1 + W2) * (1.0 / 3.0) - cam));
    if (lod <= 0.0) return;
    vec3 fn = normalize(te_vFaceN[0] + te_vFaceN[1] + te_vFaceN[2]);
    vec3 an = abs(fn);
    int ax = an.y >= max(an.x, an.z) ? 1 : (an.x >= an.z ? 0 : 2);
    vec2 a0 = rk_plane(W0, ax), a1 = rk_plane(W1, ax), a2 = rk_plane(W2, ax);
    float det = (a1.x - a0.x) * (a2.y - a0.y) - (a2.x - a0.x) * (a1.y - a0.y);
    if (abs(det) < 1e-3) return;
    float ws = sign(dot(cross(W1 - W0, W2 - W0), fn));
    const float s = 12.0;
    vec2 lo = min(a0, min(a1, a2)), hi = max(a0, max(a1, a2));
    ivec2 c0 = ivec2(floor(lo / s)), c1 = ivec2(floor(hi / s));
    int made = 0, tried = 0;
    for (int cy = c0.y; cy <= c1.y; ++cy) {
        for (int cx = c0.x; cx <= c1.x; ++cx) {
            if ((cx & 1) + 2 * (cy & 1) != gl_InvocationID) continue;
            if (made >= RK_BLADES || ++tried > 160) return;
            vec3 h = rk_hash(vec3(float(cx), float(cy), float(ax) * 257.0 + 11.0));
            float keep = h.z * 0.5 + 0.5;
            if (keep > cw * lod) continue;
            vec2 pt = (vec2(float(cx), float(cy)) + 0.5 + 0.45 * h.xy) * s;
            float l1 = ((pt.x - a0.x) * (a2.y - a0.y) - (a2.x - a0.x) * (pt.y - a0.y)) / det;
            float l2 = ((a1.x - a0.x) * (pt.y - a0.y) - (pt.x - a0.x) * (a1.y - a0.y)) / det;
            vec3 b = vec3(1.0 - l1 - l2, l1, l2);
            if (any(lessThan(b, vec3(0.0)))) continue;
            vec2 uv = (b.x * te_vTexCoord[0] + b.y * te_vTexCoord[1] + b.z * te_vTexCoord[2]).xy;
            vec3 a = textureLod(sTex0, vec3(uv, te_vLayer[0]), 3.0).rgb;
            float green = smoothstep(0.01, 0.05, a.g - max(a.r, a.b));
            if (keep > cw * lod * green) continue;
            ++made;
            rk_blade(b, b.x * W0 + b.y * W1 + b.z * W2, fn, h, cam, ws);
        }
    }
}
)GLSL";

// ------------------------------------------------------------------------------------------------ program swap
struct Var { std::string type, name; };
struct Uni { GLint lp, lq; GLenum type; };
struct Swap {
    bool checked = false;
    GLuint q = 0;              // our program (0: not a room program, or it failed)
    bool sync = true;          // copy the game program's uniform values into q before its next use
    unsigned params_gen = 0;   // which g_params_gen q has
    std::vector<int> map;      // game program location -> q location (-1: none)
    std::vector<Uni> unis;
    // uRock, uRock2, uRock3, uShape, uLayerCls, uCls, uLatO, uRockLat, uGrass, uGrassCls, uSnow, uSnowO, uSnowLat,
    // uSnowDef, uSnow2, uSnow3, uSnow4
    GLint rock[17] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
    bool grass = false;   // the copy has the blade-growing geometry shader
    // still compiling on the driver's threads (the game's own program draws meanwhile): the program, its shaders, and
    // what the log line says once it is ready
    GLuint pending = 0;
    GLuint sh[5] = {};
    size_t n_outs = 0, n_vs = 0, n_fs = 0;
    // a room copy (tessellated: it draws patches) or a cold-fog copy of any other program that draws the world (the
    // game's own stages, the fog put in; it stands in only where the fog is on)
    bool tess = true;
    bool fog_tried = false;
    // uFogA, B, C, O, N, Vol, Noise, D, E, S, F, uWater, uWaterO, uWaterMap, uRipple, uFlesh, uFleshLat, uIce2, uIceC,
    // uBreath, uBreathD, uWaveTex, uWaveO, uSceneCol, uSceneDep, uScene, uScene2
    GLint fog[27] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
                     -1, -1, -1, -1};
    bool surface = false;   // the water surface's copy (screen-space reflections, its own blending)
    float fog_blend = 0.0f;   // what uFogN.w has: 0 the line's own way, 2 added light, 3 multiplied
    GLint ice = -1;           // uIce: a room copy with the crystal pass (it has the geometry shader)
    unsigned long long started = 0;   // when the copy's compile started (GetTickCount64)
};
std::unordered_map<GLuint, Swap> g_swaps;
// ARB_parallel_shader_compile: the copies compile in the background instead of stopping the game for a second or two
// each (at the start of a level, where the room programs are first used)
bool g_parallel = false;
constexpr GLenum GL_COMPLETION_STATUS_ARB = 0x91B1;
GLuint g_game_prog = 0;    // what the game thinks is bound
Swap* g_cur = nullptr;     // set while our copy stands in for it
bool g_gl_ready = false, g_gl_failed = false;
GLint g_gs_components = 1024, g_gs_vertices = 256;   // the geometry shader's output limits (GL)
// statistics, logged every 10 s while swapping
unsigned long long g_stat_t = 0;
unsigned g_stat_binds = 0, g_stat_patches = 0, g_stat_other = 0, g_stat_ice = 0;

template <typename T>
bool load(T& fn, const char* name) {
    static auto wgl = reinterpret_cast<PROC(WINAPI*)(LPCSTR)>(
        GetProcAddress(GetModuleHandleW(L"opengl32.dll"), "wglGetProcAddress"));
    PROC p = wgl ? wgl(name) : nullptr;
    fn = reinterpret_cast<T>(p);
    if (!p) log("rock: %s is missing", name);
    return p != nullptr;
}

bool gl_ready() {
    if (g_gl_ready) return true;
    if (g_gl_failed) return false;
    g_gl_failed = true;   // until everything below worked
    HMODULE ogl = GetModuleHandleW(L"opengl32.dll");
    g.GetString = reinterpret_cast<decltype(g.GetString)>(GetProcAddress(ogl, "glGetString"));
    g.GetIntegerv = reinterpret_cast<decltype(g.GetIntegerv)>(GetProcAddress(ogl, "glGetIntegerv"));
    g.IsEnabled = reinterpret_cast<decltype(g.IsEnabled)>(GetProcAddress(ogl, "glIsEnabled"));
    if (!g.GetString || !g.GetIntegerv || !g.IsEnabled) return false;
    const char* ver = reinterpret_cast<const char*>(g.GetString(GL_VERSION));
    const char* ren = reinterpret_cast<const char*>(g.GetString(GL_RENDERER));
    GLint maxtess = 0;
    g.GetIntegerv(GL_MAX_TESS_GEN_LEVEL, &maxtess);
    g.GetIntegerv(GL_MAX_GEOMETRY_TOTAL_OUTPUT_COMPONENTS, &g_gs_components);
    g.GetIntegerv(GL_MAX_GEOMETRY_OUTPUT_VERTICES, &g_gs_vertices);
    log("rock: GL %s on %s, max tessellation level %d", ver ? ver : "?", ren ? ren : "?", maxtess);
    if (maxtess < 16) {
        log("rock: no tessellation in this GL context; Rough Rock stays off");
        return false;
    }
    if (g_set.tess_max > static_cast<float>(maxtess)) g_set.tess_max = static_cast<float>(maxtess);
    bool ok = load(g.GetAttachedShaders, "glGetAttachedShaders") & load(g.GetShaderiv, "glGetShaderiv") &
              load(g.GetShaderSource, "glGetShaderSource") & load(g.CreateShader, "glCreateShader") &
              load(g.ShaderSource, "glShaderSource") & load(g.CompileShader, "glCompileShader") &
              load(g.GetShaderInfoLog, "glGetShaderInfoLog") & load(g.DeleteShader, "glDeleteShader") &
              load(g.CreateProgram, "glCreateProgram") & load(g.AttachShader, "glAttachShader") &
              load(g.DetachShader, "glDetachShader") & load(g.LinkProgram, "glLinkProgram") &
              load(g.GetProgramiv, "glGetProgramiv") & load(g.GetProgramInfoLog, "glGetProgramInfoLog") &
              load(g.BindAttribLocation, "glBindAttribLocation") & load(g.GetAttribLocation, "glGetAttribLocation") &
              load(g.GetActiveAttrib, "glGetActiveAttrib") & load(g.GetActiveUniform, "glGetActiveUniform") &
              load(g.GetUniformLocation, "glGetUniformLocation") & load(g.GetUniformfv, "glGetUniformfv") &
              load(g.GetUniformiv, "glGetUniformiv") & load(g.ProgramUniform1fv, "glProgramUniform1fv") &
              load(g.ProgramUniform2fv, "glProgramUniform2fv") & load(g.ProgramUniform3fv, "glProgramUniform3fv") &
              load(g.ProgramUniform4fv, "glProgramUniform4fv") & load(g.ProgramUniform1iv, "glProgramUniform1iv") &
              load(g.ProgramUniformMatrix4fv, "glProgramUniformMatrix4fv") &
              load(g.PatchParameteri, "glPatchParameteri") & load(g.TexImage3D, "glTexImage3D") &
              load(g.ActiveTexture, "glActiveTexture") & load(g.BindBuffer, "glBindBuffer") &
              load(g.IsProgram, "glIsProgram") & load(g.BlendFuncSeparate, "glBlendFuncSeparate");
    g.Enable = reinterpret_cast<decltype(g.Enable)>(GetProcAddress(ogl, "glEnable"));
    g.Disable = reinterpret_cast<decltype(g.Disable)>(GetProcAddress(ogl, "glDisable"));
    g.BlendFunc = reinterpret_cast<decltype(g.BlendFunc)>(GetProcAddress(ogl, "glBlendFunc"));
    g.DepthMask = reinterpret_cast<decltype(g.DepthMask)>(GetProcAddress(ogl, "glDepthMask"));
    g.GetBooleanv = reinterpret_cast<decltype(g.GetBooleanv)>(GetProcAddress(ogl, "glGetBooleanv"));
    ok = ok && g.Enable && g.Disable && g.BlendFunc && g.DepthMask && g.GetBooleanv;
    g.GenTextures = reinterpret_cast<decltype(g.GenTextures)>(GetProcAddress(ogl, "glGenTextures"));
    g.BindTexture = reinterpret_cast<decltype(g.BindTexture)>(GetProcAddress(ogl, "glBindTexture"));
    g.TexParameteri = reinterpret_cast<decltype(g.TexParameteri)>(GetProcAddress(ogl, "glTexParameteri"));
    g.PixelStorei = reinterpret_cast<decltype(g.PixelStorei)>(GetProcAddress(ogl, "glPixelStorei"));
    g.TexImage2D = reinterpret_cast<decltype(g.TexImage2D)>(GetProcAddress(ogl, "glTexImage2D"));
    g.TexSubImage2D = reinterpret_cast<decltype(g.TexSubImage2D)>(GetProcAddress(ogl, "glTexSubImage2D"));
    ok = ok && g.GenTextures && g.BindTexture && g.TexParameteri && g.PixelStorei && g.TexImage2D && g.TexSubImage2D;
    if (!ok) return false;
    g.ReadBuffer = reinterpret_cast<decltype(g.ReadBuffer)>(GetProcAddress(ogl, "glReadBuffer"));
    g.DrawBuffer = reinterpret_cast<decltype(g.DrawBuffer)>(GetProcAddress(ogl, "glDrawBuffer"));
    g.GetError = reinterpret_cast<decltype(g.GetError)>(GetProcAddress(ogl, "glGetError"));
    g_ssr_ok = load(g.GenFramebuffers, "glGenFramebuffers") & load(g.BindFramebuffer, "glBindFramebuffer") &
               load(g.FramebufferTexture2D, "glFramebufferTexture2D") & load(g.BlitFramebuffer, "glBlitFramebuffer") &
               load(g.CheckFramebufferStatus, "glCheckFramebufferStatus") &
               load(g.GetFramebufferAttachmentParameteriv, "glGetFramebufferAttachmentParameteriv");
    g_ssr_ok = g_ssr_ok && g.ReadBuffer && g.DrawBuffer && g.GetError;
    {
        static auto wgl = reinterpret_cast<PROC(WINAPI*)(LPCSTR)>(
            GetProcAddress(GetModuleHandleW(L"opengl32.dll"), "wglGetProcAddress"));
        PROC t = wgl ? wgl("glMaxShaderCompilerThreadsARB") : nullptr;
        if (!t && wgl) t = wgl("glMaxShaderCompilerThreadsKHR");
        if (t) {
            reinterpret_cast<void(RK_API*)(GLuint)>(t)(0xFFFFFFFFu);   // as many threads as the driver likes
            g_parallel = true;
        }
        log("rock: shaders compile %s", g_parallel ? "in the background (parallel shader compile)" : "on the spot");
    }
    g_gl_failed = false;
    g_gl_ready = true;
    return true;
}

std::string shader_source(GLuint s) {
    GLint len = 0;
    g.GetShaderiv(s, GL_SHADER_SOURCE_LENGTH, &len);
    if (len <= 1) return {};
    std::string src(static_cast<size_t>(len), '\0');
    GLsizei got = 0;
    g.GetShaderSource(s, len, &got, &src[0]);
    src.resize(static_cast<size_t>(got));
    return src;
}

// `out <type> <name>;` declarations of a vertex shader (outside any function: the game's shaders declare them at the top)
std::vector<Var> outputs(const std::string& src) {
    std::vector<Var> v;
    size_t main_at = src.find("void main");
    for (size_t i = src.find("out "); i != std::string::npos && i < main_at; i = src.find("out ", i + 4)) {
        if (i > 0 && !isspace(static_cast<unsigned char>(src[i - 1])) && src[i - 1] != ';') continue;
        size_t a = i + 4;
        while (a < src.size() && src[a] == ' ') ++a;
        size_t b = a;
        while (b < src.size() && (isalnum(static_cast<unsigned char>(src[b])) || src[b] == '_')) ++b;
        size_t c = b;
        while (c < src.size() && src[c] == ' ') ++c;
        size_t d = c;
        while (d < src.size() && (isalnum(static_cast<unsigned char>(src[d])) || src[d] == '_')) ++d;
        if (b == a || d == c) continue;
        size_t e = d;
        while (e < src.size() && src[e] == ' ') ++e;
        if (e >= src.size() || src[e] != ';') continue;
        v.push_back({src.substr(a, b - a), src.substr(c, d - c)});
    }
    return v;
}

bool has(const std::vector<Var>& v, const char* name) {
    for (const auto& x : v)
        if (x.name == name) return true;
    return false;
}

std::string without_version(const std::string& src) {
    if (src.compare(0, 8, "#version") != 0) return src;
    size_t nl = src.find('\n');
    return nl == std::string::npos ? std::string() : src.substr(nl + 1);
}

// the offline test's: a comment that makes the sources (all, or those of one stage) new to the driver's shader cache
std::string g_src_salt;
GLenum g_salt_only = 0;

GLuint compile(GLenum type, const std::string& src0, const char* what, GLuint game_prog) {
    GLuint s = g.CreateShader(type);
    const bool salt = !g_src_salt.empty() && (!g_salt_only || g_salt_only == type);
    const std::string src = salt ? src0 + "\n// " + g_src_salt + "\n" : src0;
    const char* p = src.c_str();
    g.ShaderSource(s, 1, &p, nullptr);
    g.CompileShader(s);
    if (g_parallel) return s;   // asking now would wait for it: errors show at the link (finish_build)
    GLint ok = 0;
    g.GetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char msg[2048] = {};
        g.GetShaderInfoLog(s, sizeof msg - 1, nullptr, msg);
        log("rock: program %u: the %s does not compile: %s", game_prog, what, msg);
        g.DeleteShader(s);
        return 0;
    }
    return s;
}

// Puts the cold fog into a pixel shader: its functions before `out vec4 fragColor;`, and after each of the game's fog
// lines (d.xyz = mix(<fog colour>, d.xyz, vFog);) the cold fog over that, by `rel` (the pixel from the eye, world axes).
// The game's fog colour says how the pixel is blended: premultiplied, opaque, added (black) or multiplied (white).
// False when the shader has no fog line (it does not draw the world: the HUD, the shadow maps...).
// rel nullptr: a room copy's pixel shader, whose fog the tessellation evaluation worked out (vColdFog).
bool inject_fog(std::string& f, const char* rel) {
    static const char* const kHead = "d.xyz = mix(";
    static const char* const kTail = ", d.xyz, vFog);";
    size_t ao = f.find("out vec4 fragColor;");
    if (ao == std::string::npos || f.find(kHead) == std::string::npos) return false;
    int lines = 0;
    for (size_t a = f.find(kHead); a != std::string::npos; a = f.find(kHead, a + 1)) {
        const size_t b = f.find(kTail, a);
        if (b == std::string::npos || b - a > 80) continue;
        const std::string arg = f.substr(a + strlen(kHead), b - a - strlen(kHead));
        int mode;
        if (arg == "uFogColor.xyz * d.w") mode = 0;
        else if (arg == "uFogColor.xyz") mode = 1;
        else if (arg == "vec3(0.0, 0.0, 0.0) * d.w") mode = 2;
        else if (arg == "vec3(1.0, 1.0, 1.0) * d.w") mode = 3;
        else continue;
        const size_t e = b + strlen(kTail);
        const std::string line = f.substr(a, e - a);
        // braces: the game's line may be the whole body of an if / else
        const std::string f_of = rel ? std::string("rk_cold_fog(") + rel + ")" : std::string("vColdFog");
        const std::string put = "{ " + line + " d = rk_fog_apply(d, " + f_of + ", " + std::to_string(mode) + "); }";
        f.replace(a, e - a, put);
        a += put.size() - 1;
        ++lines;
    }
    if (!lines) return false;
    if (!rel) {
        f.insert(ao, std::string("in vec4 vColdFog;\nuniform vec4 uFogN;\n") + kFogApply);
        return true;
    }
    const bool view = f.find("uViewMatrix") < ao;
    f.insert(ao, std::string(view ? "" : "uniform vec4 uViewMatrix[4];\n") + kFog + kFogApply);
    return true;
}

// Under water: the game's shadeUW multiplies by a slow noise (d.xyz *= 0.25 + k * 2.0;); that becomes rk_uw_light (the
// caustics), declared ahead of shadeUW (the caller puts kNoise + kWater in). False when the shader has no shadeUW.
bool inject_uw(std::string& f) {
    static const char* const kLine = "d.xyz *= 0.25 + k * 2.0;";
    const size_t kl = f.find(kLine), uw = f.find("vec4 shadeUW(");
    if (kl == std::string::npos || uw == std::string::npos || kl < uw) return false;
    f.replace(kl, strlen(kLine), "d.xyz *= rk_uw_light(wp, h, k);");
    f.insert(uw, "float rk_uw_light(vec3 wp, float h, float k);\n");
    return true;
}

// The water's surface (the game draws it as the light the waves reflect, added on top): rings around Lara tilt its
// normal, the main light glints, foam lies along the edges. False when this is not that shader.
bool inject_surface(std::string& f) {
    static const char* const kN = "n = -normalize(n);";
    static const char* const kColor = "vec4 color = vec4(ref * Fd * 2.0, 0.0);";
    const size_t a = f.find(kN), c = f.find(kColor), ao = f.find("out vec4 fragColor;");
    if (a == std::string::npos || c == std::string::npos || ao == std::string::npos || c < a || ao > a) return false;
    f.replace(c, strlen(kColor),
              "vec3 rk_cam = vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);\n"
              "    vec3 rk_wadd = rk_water_add(pos + rk_cam, pos, n, clamp(dot(ref, vec3(0.333)) * 4.0, 0.15, 1.2));\n"
              "    vec4 color = vec4(ref * Fd * 2.0 + rk_wadd, 0.0);\n"
              // seen from above with this frame's scene copy: the whole water, opaque (alpha 1 with the copy's blend:
              // one, one minus source alpha)
              "    if (uScene2.x > 0.5 && pos.y > 1.0) color = rk_ssr_water(pos, n, ref * 2.0) + vec4(rk_wadd, 0.0);");
    f.insert(a + strlen(kN),
             "\n    {\n"
             "        vec2 rk_s = rk_surface_slope(vPos.xz + vec2(uViewMatrix[0].w, uViewMatrix[2].w));\n"
             "        n = normalize(n + vec3(rk_s.x, 0.0, rk_s.y));\n"
             "    }");
    f.insert(f.find("out vec4 fragColor;"), std::string(kNoise) + kWater);
    return true;
}

// Starts the stand-in for game program `p` if it is a room program: compiled and linked into s.pending, finished by
// finish_build once the link is done. Returns false (nothing pending, s.q stays 0) otherwise.
bool build(GLuint p, Swap& s) {
    GLuint sh[8] = {};
    GLsizei n = 0;
    g.GetAttachedShaders(p, 8, &n, sh);
    std::string vs, fs;
    for (GLsizei i = 0; i < n; ++i) {
        GLint type = 0;
        g.GetShaderiv(sh[i], GL_SHADER_TYPE, &type);
        if (type == static_cast<GLint>(GL_VERTEX_SHADER)) vs = shader_source(sh[i]);
        else if (type == static_cast<GLint>(GL_FRAGMENT_SHADER)) fs = shader_source(sh[i]);
        else return false;
    }
    if (vs.empty() || fs.empty()) return false;
    // A room vertex shader: world position out, no skinning; a room pixel shader: the room shadow light.
    // (every shader declares the uJoints array; only skinned ones use it in main)
    if (vs.find("vWorldPos = wp;") == std::string::npos) return false;
    size_t vmain = vs.find("void main");
    if (vmain == std::string::npos || vs.find("uJoints[", vmain) != std::string::npos) return false;
    const char* anchor_n = "vec3 normal = normalize(vNormal);";
    const char* anchor_l = "d.xyz *= (pow(max((light)";
    size_t an = fs.find(anchor_n), al = fs.find(anchor_l), ao = fs.find("out vec4 fragColor;");
    // Every program that draws room geometry gets the shape (or its faces would stand apart from their neighbours);
    // the pixel effects go only into pixel shaders with the room lighting the injected code expects.
    const bool fs_rock = fs.find("GetRoomShadowLight(0, pos)") != std::string::npos && an != std::string::npos &&
                         al != std::string::npos && ao != std::string::npos && ao < an && an < al;
    if (ao == std::string::npos) return false;
    std::vector<Var> outs = outputs(vs);
    if (!has(outs, "vPos") || !has(outs, "vWorldPos") || !has(outs, "vNormal") || !has(outs, "vFog")) return false;

    // vertex shader: unchanged, its outputs renamed vs_*
    std::string v2 = "#version 400 core\n";
    for (const auto& o : outs) v2 += "#define " + o.name + " vs_" + o.name + "\n";
    v2 += without_version(vs);

    // tessellation control: copy through, edge levels from the undisplaced edge (same for both faces of an edge)
    // (the crystal pass, uIce.x 1: only floors within 2600 units of the eye, in pieces of 160 units or more; the rest
    // is dropped here, level 0)
    std::string tc = "#version 400 core\nlayout(vertices = 3) out;\nuniform vec4 uRock3;\nuniform vec4 uIce;\n";
    for (const auto& o : outs) tc += "in " + o.type + " vs_" + o.name + "[];\nout " + o.type + " tc_" + o.name + "[];\n";
    tc += "float rk_level(vec3 a, vec3 b) {\n"
          "    float seg = max(uRock3.x, length((a + b) * 0.5) * uRock3.y);\n"
          "    return clamp(distance(a, b) / seg, 1.0, uRock3.z);\n}\n"
          "float rk_ice_level(vec3 a, vec3 b) {\n"
          "    return clamp(distance(a, b) / max(160.0, length((a + b) * 0.5) * 0.06), 1.0, 16.0);\n}\nvoid main() {\n";
    for (const auto& o : outs) tc += "    tc_" + o.name + "[gl_InvocationID] = vs_" + o.name + "[gl_InvocationID];\n";
    tc += "    gl_out[gl_InvocationID].gl_Position = gl_in[gl_InvocationID].gl_Position;\n"
          "    if (gl_InvocationID == 0) {\n"
          "        float o0 = rk_level(vs_vPos[1], vs_vPos[2]);\n"
          "        float o1 = rk_level(vs_vPos[2], vs_vPos[0]);\n"
          "        float o2 = rk_level(vs_vPos[0], vs_vPos[1]);\n"
          "        if (uIce.x > 0.5) {\n"
          "            float near = min(length(vs_vPos[0]), min(length(vs_vPos[1]), length(vs_vPos[2])));\n"
          "            bool flr = vs_vNormal[0].y + vs_vNormal[1].y + vs_vNormal[2].y < -1.8;   // (y is down)\n"
          "            o0 = flr && near < 2600.0 ? rk_ice_level(vs_vPos[1], vs_vPos[2]) : 0.0;\n"
          "            o1 = flr && near < 2600.0 ? rk_ice_level(vs_vPos[2], vs_vPos[0]) : 0.0;\n"
          "            o2 = flr && near < 2600.0 ? rk_ice_level(vs_vPos[0], vs_vPos[1]) : 0.0;\n"
          "        }\n"
          "        gl_TessLevelOuter[0] = o0;\n        gl_TessLevelOuter[1] = o1;\n        gl_TessLevelOuter[2] = o2;\n"
          "        gl_TessLevelInner[0] = max(o0, max(o1, o2));\n    }\n}\n";

    // what the tessellation evaluation adds for the pixel shader (and the geometry shader passes on)
    const std::vector<Var> extra = {{"vec3", "vFaceN"}, {"vec4", "vRock"}, {"vec3", "vUndisp"}, {"vec3", "vAvgN"},
                                    {"vec4", "vSnowW"}, {"vec4", "vColdFog"}};
    auto comps = [](const std::string& t) { return t == "vec4" ? 4 : t == "vec3" ? 3 : t == "vec2" ? 2 : 1; };
    int per_vertex = 4;   // gl_Position
    for (const auto& o : outs) per_vertex += comps(o.type);
    for (const auto& o : extra) per_vertex += comps(o.type);
    const int max_vertices = g_gs_components / per_vertex < g_gs_vertices ? g_gs_components / per_vertex : g_gs_vertices;
    const int blades = (max_vertices - 3) / 5;
    const bool want_gs = blades >= 1 && fs_rock;   // blades are shaded by the injected pixel code

    // tessellation evaluation: interpolate, displace along the corners' shared normal, project
    auto make_te = [&](bool gs) {
        std::string te = std::string("#version 400 core\nlayout(triangles, fractional_odd_spacing, ") +
                         (g_set.cw ? "cw" : "ccw") + ") in;\n";
        if (gs) {   // its outputs go to the geometry shader, which hands the game's names on
            for (const auto& o : outs) te += "#define " + o.name + " te_" + o.name + "\n";
            for (const auto& o : extra) te += "#define " + o.name + " te_" + o.name + "\n";
        }
        te += "uniform mat4 uProjMatrix;\nuniform vec4 uViewMatrix[4];\nuniform vec4 uRock3;\nuniform vec4 uIce;\n";
        for (const auto& o : outs) te += "in " + o.type + " tc_" + o.name + "[];\nout " + o.type + " " + o.name + ";\n";
        for (const auto& o : extra) te += "out " + o.type + " " + o.name + ";\n";
        te += kNoise;
        te += kHeight;
        te += kLattice;
        te += kFlesh;
        te += kSnowMap;
        te += kSnowLat;
        te += kShadowDecl;
        te += kFog;
        te += "void main() {\n    vec3 b = gl_TessCoord;\n";
        for (const auto& o : outs) {
            if (o.name == "vPos" || o.name == "vWorldPos" || o.name == "vFog" || o.name == "vNormal") continue;
            bool integer = o.type[0] == 'i' || o.type[0] == 'u';
            if (integer) te += "    " + o.name + " = tc_" + o.name + "[0];\n";
            else te += "    " + o.name + " = b.x * tc_" + o.name + "[0] + b.y * tc_" + o.name + "[1] + b.z * tc_" + o.name + "[2];\n";
        }
        te += kTesMain;
        return te;
    };

    // geometry shader: the triangle through, blades of grass / leaves added
    std::string gsrc;
    if (want_gs) {
        gsrc = "#version 400 core\nlayout(triangles, invocations = 4) in;\nlayout(triangle_strip, max_vertices = " +
               std::to_string(3 + 5 * blades) + ") out;\nconst int RK_BLADES = " + std::to_string(blades) + ";\n" +
               "const int RK_ICE = " + std::to_string((3 + 5 * blades) / 4) + ";   // crystals per invocation\n" +
               "uniform mat4 uProjMatrix;\nuniform vec4 uViewMatrix[4];\nuniform sampler2DArray sTex0;\n"
               "uniform vec4 uLayerCls[64];\nuniform vec4 uGrass;   // x density (0 none), y height, z wind, w seconds\n"
               "uniform vec4 uGrassCls[2];   // how much each texture class grows\n";
        for (const auto& o : outs) gsrc += "in " + o.type + " te_" + o.name + "[];\nout " + o.type + " " + o.name + ";\n";
        for (const auto& o : extra) gsrc += "in " + o.type + " te_" + o.name + "[];\nout " + o.type + " " + o.name + ";\n";
        gsrc += kNoise;
        gsrc += "void rk_corner_out(int i) {\n";
        for (const auto& o : outs) gsrc += "    " + o.name + " = te_" + o.name + "[i];\n";
        for (const auto& o : extra) gsrc += "    " + o.name + " = te_" + o.name + "[i];\n";
        gsrc += "    gl_Position = gl_in[i].gl_Position;\n    EmitVertex();\n}\n";
        gsrc += "void rk_blade_out(vec3 b, vec3 P, vec3 N, float v) {\n";
        for (const auto& o : outs) {
            if (o.name == "vPos" || o.name == "vWorldPos" || o.name == "vFog" || o.name == "vNormal") continue;
            bool integer = o.type[0] == 'i' || o.type[0] == 'u';
            if (integer) gsrc += "    " + o.name + " = te_" + o.name + "[0];\n";
            else gsrc += "    " + o.name + " = b.x * te_" + o.name + "[0] + b.y * te_" + o.name + "[1] + b.z * te_" + o.name + "[2];\n";
        }
        gsrc += kGsBladeTail;
        gsrc += kShadowDecl;
        gsrc += kFog;      // (the volume: the specks' light; the shadow map: dust shows in the light)
        gsrc += kIceGs;
        gsrc += kGsMain;
    }

    // pixel shader: the game's, with the shape's normal, bumps, hollows, colour, triplanar and blades put in (a pixel
    // shader without the room lighting stays as it is)
    std::string f2 = "#version 400 core\n" + without_version(fs);
    if (fs_rock) {
    an = f2.find(anchor_n);
    al = f2.find(anchor_l);
    ao = f2.find("out vec4 fragColor;");
    std::string at_l = "if (rk_sn_cover > 0.0) d.xyz = mix(d.xyz, rk_sn_col, rk_sn_cover);\n"   // the snow layer's own colour
                       "    vec3 rk_add = vec3(0.0);\n"
                       "    if (vSnowW.y < 1.5 && (rk_sn_k > 0.001 || rk_sn_cover > 0.001))\n"   // a floor
                       "        light *= rk_snow_light(vUndisp, normal, normalize(vFaceN), vPos, rk_tint, rk_add);\n"
                       "    else light *= rk_light(normal, normalize(vFaceN), vPos, rk_ao);\n"
                       // wet by the water: darker, a sheen; the light off the water on the walls above it
                       "    if (vRock.y < 0.5) {\n"
                       // flesh that swells flushes a little redder and brighter, and glistens
                       "        if (rk_cls == 7 && vRock.w != 0.0) {\n"
                       "            rk_tint *= vec3(1.0 + 0.16 * vRock.w, 1.0 + 0.04 * vRock.w, 1.0 + 0.04 * vRock.w);\n"
                       "            vec3 rk_fl = normalize(uLightPos[0].xyz - pos * uLightPos[0].w);\n"
                       "            rk_add += light * (pow(max(dot(normal, normalize(rk_fl + normalize(-pos))), 0.0), 30.0) * 0.5\n"
                       "                               * (0.6 + 0.4 * vRock.w));\n"
                       "        }\n"
                       "        vec2 rk_w = rk_wet(rk_wp, normal);\n"
                       "        if (rk_w.x > 0.0) {\n"
                       "            vec3 rk_l = normalize(uLightPos[0].xyz - pos * uLightPos[0].w);\n"
                       "            float rk_nh = max(dot(normal, normalize(rk_l + normalize(-pos))), 0.0);\n"
                       "            rk_tint *= mix(1.0, 0.6, rk_w.x);\n"
                       "            rk_add += light * (pow(rk_nh, 45.0) * 1.6 * rk_w.x);\n"
                       "        }\n"
                       "        if (rk_w.y > 0.0) rk_add += (light + 0.15) * (rk_water_play(rk_wp) * 0.9 * rk_w.y);\n"
                       "    }\n"
                       "    light += rk_add;\n"
                       "    if (vRock.y > 0.5) { d.xyz *= mix(0.28, 1.15, clamp(vRock.y - 1.0, 0.0, 1.0)); d.w = 1.0; }\n"
                       // the two views ignore the texture's alpha (the snow textures' is near 0: they went black)
                       "    d.xyz = uRock3.w > 1.5 ? rk_class_colour(rk_cls)\n"
                       "          : (uRock3.w > 0.5 ? vec3(0.42) : d.xyz * rk_tint);\n    ";
    f2.insert(al, at_l);
    std::string at_n =
        "\n    vec3 rk_cam = vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);\n"
        "    vec3 rk_wp = vPos + rk_cam;\n"
        "    float rk_ao = 1.0; vec3 rk_tint = vec3(1.0);\n"
        "    if (vRock.y > 0.5) { rk_cls = 6; rk_shade_k = 0.0; }\n"
        "    else {\n"
        "        vec3 rk_fn = normalize(vFaceN);\n"
        "        vec3 rk_n = rk_pixel_normal(vUndisp, normalize(vAvgN), vRock.z, rk_fn, rk_cam);\n"
        // the triplanar texture follows the rock's turn only: under the snow the face keeps its own mapping (the
        // snow's slopes are not stretched texture, and a projected texture page shows its empty, black parts)
        "        rk_tri_n = rk_n;\n"
        "        rk_tri_p = rk_wp;\n"
        "        rk_tri_w = smoothstep(0.10, 0.30, 1.0 - dot(rk_n, rk_fn));\n"
        "        if (vSnowW.x > 0.002) {\n"
        "            rk_n = rk_snow_surface(vUndisp, rk_wp, rk_n, rk_fn);\n"
        "            rk_tri_w *= 1.0 - smoothstep(0.0, 0.3, max(rk_sn_k, rk_sn_cover));\n"
        "        }\n"
        "        normal = rk_detail(rk_wp, rk_n, rk_ao, rk_tint);\n"
        "    }\n";
    f2.insert(an + strlen(anchor_n), at_n);
    std::string decl = std::string("in vec3 vFaceN;\nin vec4 vRock;\nin vec3 vUndisp;\nin vec3 vAvgN;\nin vec4 vSnowW;\n"
                                   "uniform vec4 uRock2;   // x detail, y cracks, z relief shading, w colour\n"
                                   "uniform vec4 uRock3;   // tessellation x, y, z; w view: 1 grey, 2 texture classes\n"
                                   "uniform vec4 uLayerCls[64];   // texture class of each layer, four to an entry\n"
                                   "uniform vec4 uCls[8];         // per class: bumps, cracks, relief shading, colour\n") +
                       kNoise + kHeight + kSnowMap + kFsFuncs + kWater + "#define texture(s, c) rk_tex(s, c)\n";
    f2.insert(ao, decl);
    }
    // under water: caustics (the water's functions come with the rock's, or on their own)
    if (inject_uw(f2) && !fs_rock) f2.insert(f2.find("out vec4 fragColor;"), std::string(kNoise) + kWater);
    // the fog from the tessellation evaluation (worked out per pixel in this big shader, the driver took 0.6 s over
    // it at its first link-status query, past the parallel compile: the game stopped for that)
    inject_fog(f2, nullptr);
    // the crystal pass (programs with the geometry shader): a crystal is a soft glow, a cross of light when it glints;
    // its light is added on top (blend one, one)
    const size_t fm = f2.find("void main() {");
    if (want_gs && fm != std::string::npos) {
        f2.insert(fm + strlen("void main() {"),
                  "\n    if (uIce.x > 0.5) {\n"
                  "        vec2 rk_c = vUndisp.xy;\n"
                  "        float rk_r2 = dot(rk_c, rk_c);\n"
                  "        float rk_star = vRock.y * (exp(-abs(rk_c.x) * 16.0 - rk_c.y * rk_c.y * 1.2) +\n"
                  "                                   exp(-abs(rk_c.y) * 16.0 - rk_c.x * rk_c.x * 1.2));\n"
                  "        float rk_a = vRock.z > 0.5 ? exp(-rk_r2 * 3.0) * (1.0 - smoothstep(0.75, 1.0, rk_r2)) * vRock.x\n"
                  "                   : (exp(-rk_r2 * 6.0) + 0.7 * rk_star) * vRock.x * (1.0 - smoothstep(0.7, 1.0, rk_r2));\n"
                  "        if (rk_a < 0.002) discard;\n"
                  "        fragColor = vec4(vFaceN * rk_a, 0.0);\n"
                  "        return;\n"
                  "    }\n");
        f2.insert(f2.find("out vec4 fragColor;"), "uniform vec4 uIce;\n");
    }

    GLuint s_v = compile(GL_VERTEX_SHADER, v2, "vertex shader", p);
    GLuint s_c = s_v ? compile(GL_TESS_CONTROL_SHADER, tc, "tessellation control shader", p) : 0;
    GLuint s_g = s_c && want_gs ? compile(GL_GEOMETRY_SHADER, gsrc, "geometry shader (grass)", p) : 0;
    GLuint s_e = s_c ? compile(GL_TESS_EVALUATION_SHADER, make_te(s_g != 0), "tessellation evaluation shader", p) : 0;
    GLuint s_f = s_e ? compile(GL_FRAGMENT_SHADER, f2, "pixel shader", p) : 0;
    if (!s_f) {
        if (s_v) g.DeleteShader(s_v);
        if (s_c) g.DeleteShader(s_c);
        if (s_g) g.DeleteShader(s_g);
        if (s_e) g.DeleteShader(s_e);
        return false;
    }
    s.grass = s_g != 0;
    GLuint q = g.CreateProgram();
    g.AttachShader(q, s_v);
    g.AttachShader(q, s_c);
    g.AttachShader(q, s_e);
    if (s_g) g.AttachShader(q, s_g);
    g.AttachShader(q, s_f);
    // the same attribute slots as the game's program (its vertex arrays are set up for those)
    GLint na = 0;
    g.GetProgramiv(p, GL_ACTIVE_ATTRIBUTES, &na);
    for (GLint i = 0; i < na; ++i) {
        char name[128] = {};
        GLint size = 0;
        GLenum type = 0;
        g.GetActiveAttrib(p, static_cast<GLuint>(i), sizeof name, nullptr, &size, &type, name);
        GLint loc = g.GetAttribLocation(p, name);
        if (loc >= 0 && strncmp(name, "gl_", 3) != 0) g.BindAttribLocation(q, static_cast<GLuint>(loc), name);
    }
    g.LinkProgram(q);
    s.pending = q;
    s.started = GetTickCount64();
    const GLuint all[5] = {s_v, s_c, s_e, s_f, s_g};
    memcpy(s.sh, all, sizeof all);
    s.n_outs = outs.size();
    s.n_vs = vs.size();
    s.n_fs = fs.size();
    return true;
}

// Starts a cold-fog copy of game program `p` (any program that draws the world: Lara, creatures, items, effects, the
// rooms' other programs): its own two stages, the fog put into the pixel shader. The vertex shader's main runs as it
// is, then the point is taken back through the projection to where it lies from the eye (world axes), for the fog.
bool build_fog_copy(GLuint p, Swap& s) {
    GLuint sh[8] = {};
    GLsizei n = 0;
    g.GetAttachedShaders(p, 8, &n, sh);
    std::string vs, fs;
    for (GLsizei i = 0; i < n; ++i) {
        GLint type = 0;
        g.GetShaderiv(sh[i], GL_SHADER_TYPE, &type);
        if (type == static_cast<GLint>(GL_VERTEX_SHADER)) vs = shader_source(sh[i]);
        else if (type == static_cast<GLint>(GL_FRAGMENT_SHADER)) fs = shader_source(sh[i]);
        else return false;
    }
    if (vs.empty() || fs.empty() || vs.find("uProjMatrix") == std::string::npos ||
        vs.find("uViewMatrix") == std::string::npos)
        return false;
    const size_t vm = vs.find("void main(");
    if (vm == std::string::npos || vs.find("void main(", vm + 1) != std::string::npos) return false;
    std::string f2 = fs;
    std::string v2 = vs;
    if (inject_fog(f2, "rk_fp")) {
        f2.insert(f2.find("out vec4 fragColor;"), "in vec3 rk_fp;\n");
        if (inject_uw(f2)) f2.insert(f2.find("out vec4 fragColor;"), std::string(kNoise) + kWater);
        v2.replace(vm, strlen("void main("), "void rk_game_main(");
        v2 += "\nout vec3 rk_fp;\n"
              "void main() {\n"
              "    rk_game_main();\n"
              "    vec4 rk_v = inverse(uProjMatrix) * gl_Position;\n"
              "    rk_v.xyz /= rk_v.w;\n"
              "    rk_fp = rk_v.x * uViewMatrix[0].xyz + rk_v.y * uViewMatrix[1].xyz + rk_v.z * uViewMatrix[2].xyz;\n"
              "}\n";
    } else if (inject_surface(f2)) {
        s.surface = true;
    } else {
        return false;   // neither the world nor the water's surface (the HUD, shadow maps, the sky...)
    }
    GLuint s_v = compile(GL_VERTEX_SHADER, v2, "vertex shader", p);
    GLuint s_f = s_v ? compile(GL_FRAGMENT_SHADER, f2, "pixel shader", p) : 0;
    if (!s_f) {
        if (s_v) g.DeleteShader(s_v);
        return false;
    }
    GLuint q = g.CreateProgram();
    g.AttachShader(q, s_v);
    g.AttachShader(q, s_f);
    GLint na = 0;
    g.GetProgramiv(p, GL_ACTIVE_ATTRIBUTES, &na);
    for (GLint i = 0; i < na; ++i) {
        char name[128] = {};
        GLint size = 0;
        GLenum type = 0;
        g.GetActiveAttrib(p, static_cast<GLuint>(i), sizeof name, nullptr, &size, &type, name);
        GLint loc = g.GetAttribLocation(p, name);
        if (loc >= 0 && strncmp(name, "gl_", 3) != 0) g.BindAttribLocation(q, static_cast<GLuint>(loc), name);
    }
    g.LinkProgram(q);
    s.tess = false;
    s.pending = q;
    s.started = GetTickCount64();
    const GLuint all[5] = {s_v, 0, 0, s_f, 0};
    memcpy(s.sh, all, sizeof all);
    s.n_vs = vs.size();
    s.n_fs = fs.size();
    return true;
}

// The copy is linked (or failed): its shaders go, and its uniforms are mapped to the game program's. Waits for the
// link if it is still running.
bool finish_build(GLuint p, Swap& s) {
    const GLuint q = s.pending;
    s.pending = 0;
    GLint linked = 0;
    g.GetProgramiv(q, GL_LINK_STATUS, &linked);
    static const char* const kStage[5] = {"vertex shader", "tessellation control shader",
                                          "tessellation evaluation shader", "pixel shader", "geometry shader (grass)"};
    for (int i = 0; i < 5; ++i) {
        const GLuint x = s.sh[i];
        if (!x) continue;
        GLint ok = 1;
        if (!linked) g.GetShaderiv(x, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char msg[2048] = {};
            g.GetShaderInfoLog(x, sizeof msg - 1, nullptr, msg);
            log("rock: program %u: the %s does not compile: %s", p, kStage[i], msg);
        }
        g.DetachShader(q, x);
        g.DeleteShader(x);
        s.sh[i] = 0;
    }
    if (!linked) {
        char msg[2048] = {};
        g.GetProgramInfoLog(q, sizeof msg - 1, nullptr, msg);
        log("rock: program %u: link failed: %s", p, msg);
        g.DeleteProgram(q);
        return false;
    }
    // uniform locations: game program -> ours, element by element
    GLint nu = 0;
    g.GetProgramiv(p, GL_ACTIVE_UNIFORMS, &nu);
    for (GLint i = 0; i < nu; ++i) {
        char name[128] = {};
        GLint size = 0;
        GLenum type = 0;
        g.GetActiveUniform(p, static_cast<GLuint>(i), sizeof name, nullptr, &size, &type, name);
        std::string base = name;
        size_t br = base.find('[');
        if (br != std::string::npos) base.resize(br);
        for (GLint e = 0; e < size; ++e) {
            std::string el = size > 1 ? base + "[" + std::to_string(e) + "]" : std::string(name);
            GLint lp = g.GetUniformLocation(p, el.c_str());
            GLint lq = g.GetUniformLocation(q, el.c_str());
            if (lp < 0) continue;
            if (static_cast<size_t>(lp) >= s.map.size()) s.map.resize(static_cast<size_t>(lp) + 1, -1);
            s.map[static_cast<size_t>(lp)] = lq;
            if (lq >= 0) s.unis.push_back({lp, lq, type});
        }
    }
    s.rock[0] = g.GetUniformLocation(q, "uRock");
    s.rock[1] = g.GetUniformLocation(q, "uRock2");
    s.rock[2] = g.GetUniformLocation(q, "uRock3");
    s.rock[3] = g.GetUniformLocation(q, "uShape");
    s.rock[4] = g.GetUniformLocation(q, "uLayerCls");
    s.rock[5] = g.GetUniformLocation(q, "uCls");
    s.rock[6] = g.GetUniformLocation(q, "uLatO");
    s.rock[7] = g.GetUniformLocation(q, "uRockLat");
    s.rock[8] = g.GetUniformLocation(q, "uGrass");
    s.rock[9] = g.GetUniformLocation(q, "uGrassCls");
    s.rock[10] = g.GetUniformLocation(q, "uSnow");
    s.rock[11] = g.GetUniformLocation(q, "uSnowO");
    s.rock[12] = g.GetUniformLocation(q, "uSnowLat");
    s.rock[13] = g.GetUniformLocation(q, "uSnowDef");
    s.rock[14] = g.GetUniformLocation(q, "uSnow2");
    s.rock[15] = g.GetUniformLocation(q, "uSnow3");
    s.rock[16] = g.GetUniformLocation(q, "uSnow4");
    static const char* const kFogUni[27] = {"uFogA", "uFogB", "uFogC", "uFogO", "uFogN", "uFogVol", "uFogNoise",
                                            "uFogD", "uFogE", "uFogS", "uFogF", "uWater", "uWaterO", "uWaterMap",
                                            "uRipple", "uFlesh", "uFleshLat", "uIce2", "uIceC", "uBreath", "uBreathD",
                                            "uWaveTex", "uWaveO", "uSceneCol", "uSceneDep", "uScene", "uScene2"};
    for (int i = 0; i < 27; ++i) s.fog[i] = g.GetUniformLocation(q, kFogUni[i]);
    s.ice = s.grass ? g.GetUniformLocation(q, "uIce") : -1;
    s.q = q;
    if (s.tess)
        log("rock: program %u gets a rough-rock copy %u (%d uniforms, %zu outputs; vertex shader %zu chars, pixel %zu; "
            "grass %s; cold fog %s)", p, q, nu, s.n_outs, s.n_vs, s.n_fs, s.grass ? "yes" : "no", s.fog[0] >= 0 ? "yes" : "no");
    else
        log("rock: program %u gets a cold-fog copy %u (%d uniforms; vertex shader %zu chars, pixel %zu)", p, q, nu, s.n_vs,
            s.n_fs);
    return true;
}

// Is the copy's link done? (Without parallel compile, asking waits for it.) The program and each of its shaders are
// asked.
bool build_done(const Swap& s) {
    if (!g_parallel) return true;
    GLint done = 0;
    g.GetProgramiv(s.pending, GL_COMPLETION_STATUS_ARB, &done);
    for (GLuint x : s.sh)
        if (done && x) g.GetShaderiv(x, GL_COMPLETION_STATUS_ARB, &done);
    return done != 0;
}

void copy_uniforms(GLuint p, Swap& s) {
    for (const auto& u : s.unis) {
        float f[16];
        GLint iv[4];
        switch (u.type) {
        case GL_FLOAT: g.GetUniformfv(p, u.lp, f); g.ProgramUniform1fv(s.q, u.lq, 1, f); break;
        case GL_FLOAT_VEC2: g.GetUniformfv(p, u.lp, f); g.ProgramUniform2fv(s.q, u.lq, 1, f); break;
        case GL_FLOAT_VEC3: g.GetUniformfv(p, u.lp, f); g.ProgramUniform3fv(s.q, u.lq, 1, f); break;
        case GL_FLOAT_VEC4: g.GetUniformfv(p, u.lp, f); g.ProgramUniform4fv(s.q, u.lq, 1, f); break;
        case GL_FLOAT_MAT4: g.GetUniformfv(p, u.lp, f); g.ProgramUniformMatrix4fv(s.q, u.lq, 1, 0, f); break;
        case GL_INT:
        case GL_SAMPLER_3D:
        case GL_SAMPLER_2D_ARRAY:
        case GL_SAMPLER_2D_ARRAY_SHADOW: g.GetUniformiv(p, u.lp, iv); g.ProgramUniform1iv(s.q, u.lq, 1, iv); break;
        default: break;
        }
    }
}

// ------------------------------------------------------------------------------------------------ the level's textures
// From the level's own files (1\DATA\<level>.PHD and the remaster's .TEX), on the render thread when a level starts:
// the texture class of each texture layer (the layer is what the room shader samples), and per room corner the
// smallest shape weight of the faces that meet there, as a lattice of 1024 x 256 x 1024 cells (TR rooms are built on
// that grid; > 99 % of all room vertices of TR1 + UB sit on it).
const char* const kLevelFile[] = {"GYM", "LEVEL1", "LEVEL2", "LEVEL3A", "LEVEL3B", "LEVEL4", "LEVEL5", "LEVEL6",
                                  "LEVEL7A", "LEVEL7B", "LEVEL8A", "LEVEL8B", "LEVEL8C", "LEVEL10A", "LEVEL10B",
                                  "LEVEL10C", "UB\\EGYPT", "UB\\CAT", "UB\\END", "UB\\END2"};
// A room as the fog needs it: its sectors' floor and ceiling (in 256s; floor -127 a wall; below != 255: no floor, a
// way down), its ambient (0 bright .. 8191 dark) and lights, its flags (1: under water).
struct FogSector { uint8_t below; int8_t floor, ceil; };
struct FogLight { int x, y, z, intensity, fade; };
struct FogRoom {
    int rx = 0, rz = 0, snx = 0, snz = 0, ambient = 0, flags = 0;
    std::vector<FogSector> sec;
    std::vector<FogLight> lights;
};

struct Level {
    int number = -1000;
    bool ok = false;
    uint8_t layer_cls[256];                          // texture class per layer
    int x0 = 0, y0 = 0, z0 = 0, nx = 0, ny = 0, nz = 0;
    // a face corner: its lattice cell, the face's texture class and its inward normal (x127)
    // kind: 1 a snow texture, 2 a sand texture (class S); wall: 1 a wall's top corner, 2 its foot (0 not a wall)
    struct Corner { uint32_t cell; uint8_t cls; int8_t n[3]; uint8_t kind, wall; };
    std::vector<Corner> corners;
    // per cell, RGBA: the averaged inward normal of the faces meeting there (0.5 + 0.5 n) and the shape weight (255 =
    // the full shape). Displacing along this shared normal keeps the room closed and never slides points sideways.
    std::vector<uint8_t> weight;
    // per cell, RGBA: r 255 where a snow floor meets it, g a sand floor, b a wall's top, a a wall's foot
    std::vector<uint8_t> snow;
    // per cell: how many of the faces meeting there are Atlantis flesh (255 all)
    std::vector<uint8_t> flesh;
    int flesh_cells = 0;
    uint8_t layer_kind[256];   // per layer: 1 snow, 2 sand, 0 neither
    int snow_layer = -1, sand_layer = -1;   // the snow / sand texture most floors use (the layer's own look)
    // the cold fog's volume: texels of 1024 x 128 x 1024 units from (x0, y0, z0) (nx x fny x nz; the y texel j is
    // centred on y0 + 128 j), RGBA: the mist lying over the floors, the air's light, the way gusts blow (x, z: 0.5 +
    // 0.5 v); from the rooms (fog_maxy: their lowest point)
    int fny = 0;
    std::vector<uint8_t> fog;
    std::vector<FogRoom> fog_rooms;
    int fog_maxy = 0;
};
Level g_level;
GLuint g_lat_tex = 0;

bool read_file(const std::wstring& path, std::vector<uint8_t>& out) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") != 0 || !f) return false;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    out.resize(n > 0 ? static_cast<size_t>(n) : 0);
    size_t got = out.empty() ? 0 : fread(out.data(), 1, out.size(), f);
    fclose(f);
    return got == out.size() && !out.empty();
}

struct Rd {
    const uint8_t* p;
    size_t n, o = 0;
    bool bad = false;
    template <typename T>
    T get() {
        T v{};
        if (o + sizeof(T) > n) { bad = true; return v; }
        memcpy(&v, p + o, sizeof(T));
        o += sizeof(T);
        return v;
    }
    void skip(size_t k) { if (o + k > n) bad = true; else o += k; }
};

// The fog's volume from the rooms. Over every floor the mist, thick at the floor (on a snow floor: at the snow's top)
// and thinning out upward (to a third in 220 units), none under water; in every room's air the light an item there
// would get (ambient and the room's lights, as TR1 lights items), spread one texel into the walls around so the air
// next to a wall is not darkened. After weigh_corners (the snow floors' marks).
void build_fog_volume(Level& L) {
    if (!L.ok || L.snow.empty()) return;
    const std::vector<FogRoom>& rooms = L.fog_rooms;
    const int maxy = L.fog_maxy;
    const float snow_top = 0.8f * g_snow.depth;   // the layer's height at its usual drift
    L.fny = (maxy - L.y0) / 128 + 4;
    const size_t cells = static_cast<size_t>(L.nx) * L.fny * L.nz;
    L.fog.assign(cells * 4, 0);
    std::vector<uint8_t> inside(cells, 0);
    auto at = [&](int x, int y, int z) { return static_cast<size_t>(x) + L.nx * (static_cast<size_t>(y) + static_cast<size_t>(L.fny) * z); };
    double lsum = 0;
    size_t lcount = 0;
    for (const FogRoom& R : rooms) {
        const bool water = (R.flags & 1) != 0;
        const float amb = 1.0f - static_cast<float>(R.ambient < 0 ? 0 : (R.ambient > 8191 ? 8191 : R.ambient)) / 8191.0f;
        for (int sx = 0; sx < R.snx; ++sx)
            for (int sz = 0; sz < R.snz; ++sz) {
                const FogSector& s = R.sec[static_cast<size_t>(sz) + static_cast<size_t>(sx) * R.snz];
                if (s.floor == -127) continue;   // a wall
                const int fy = s.floor * 256, cy = s.ceil * 256;
                if (fy <= cy) continue;
                const int ix = (R.rx + 1024 * sx - L.x0) / 1024, iz = (R.rz + 1024 * sz - L.z0) / 1024;
                if (ix < 0 || ix >= L.nx || iz < 0 || iz >= L.nz) continue;
                const float wx = R.rx + 1024.0f * sx + 512.0f, wz = R.rz + 1024.0f * sz + 512.0f;
                // a snow floor (a snow mark at one of its corners): the mist lies on the snow's top
                bool snowy = false;
                const int jl = (fy - L.y0) / 256;
                for (int k = 0; k < 4 && jl >= 0 && jl < L.ny; ++k) {
                    const int X = ix + (k & 1), Z = iz + (k >> 1);
                    if (X < L.nx && Z < L.nz)
                        snowy = snowy || L.snow[(static_cast<size_t>(X) + L.nx * (static_cast<size_t>(jl) + static_cast<size_t>(L.ny) * Z)) * 4] > 0;
                }
                const float base = snowy ? snow_top : 0.0f;
                for (int j = 0; j < L.fny; ++j) {
                    const float yc = static_cast<float>(L.y0 + 128 * j);
                    if (yc < cy || yc > fy) continue;
                    const size_t c = at(ix, j, iz);
                    uint8_t* t = &L.fog[c * 4];
                    inside[c] = 1;
                    if (!water && s.below == 255) {
                        const float h = fy - yc - base;
                        const float m = h <= 0.0f ? 1.0f : expf(-h / 220.0f);
                        t[0] = static_cast<uint8_t>(max(static_cast<float>(t[0]), m * 255.0f + 0.5f));
                    }
                    float b = amb;
                    for (const FogLight& l : R.lights) {
                        const float dx = l.x - wx, dy = l.y - yc, dz = l.z - wz;
                        const float f2 = static_cast<float>(l.fade) * static_cast<float>(l.fade);
                        b += l.intensity / 8191.0f * f2 / (dx * dx + dy * dy + dz * dz + f2 + 1.0f);
                    }
                    b = b < 0 ? 0 : (b > 1 ? 1 : b);
                    t[1] = static_cast<uint8_t>(max(static_cast<float>(t[1]), b * 255.0f + 0.5f));
                    lsum += b;
                    ++lcount;
                }
            }
    }
    // the air's light spread into the texels around (walls, the rock between rooms): the filtering then does not
    // darken the air near them
    std::vector<uint8_t> g2(cells, 0);
    for (int z = 0; z < L.nz; ++z)
        for (int y = 0; y < L.fny; ++y)
            for (int x = 0; x < L.nx; ++x) {
                const size_t c = at(x, y, z);
                if (inside[c]) continue;
                int best = 0;
                const int nb[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
                for (const auto& o : nb) {
                    const int X = x + o[0], Y = y + o[1], Z = z + o[2];
                    if (X < 0 || Y < 0 || Z < 0 || X >= L.nx || Y >= L.fny || Z >= L.nz) continue;
                    const size_t d = at(X, Y, Z);
                    if (inside[d] && L.fog[d * 4 + 1] > best) best = L.fog[d * 4 + 1];
                }
                g2[c] = static_cast<uint8_t>(best);
            }
    for (size_t c = 0; c < cells; ++c)
        if (!inside[c]) L.fog[c * 4 + 1] = g2[c];
    // the way gusts blow (b, a): from the lit side into the dark, down the air's light smoothed over a few blocks
    // (each height on its own); as strong as the light changes there (by 0.1 a block or more: full)
    std::vector<float> lt(cells), tmp(cells);
    for (size_t c = 0; c < cells; ++c) lt[c] = L.fog[c * 4 + 1] / 255.0f;
    for (int pass = 0; pass < 3; ++pass) {
        for (int z = 0; z < L.nz; ++z)
            for (int y = 0; y < L.fny; ++y)
                for (int x = 0; x < L.nx; ++x)
                    tmp[at(x, y, z)] = (lt[at(max(x - 1, 0), y, z)] + lt[at(x, y, z)] + lt[at(min(x + 1, L.nx - 1), y, z)]) / 3.0f;
        for (int z = 0; z < L.nz; ++z)
            for (int y = 0; y < L.fny; ++y)
                for (int x = 0; x < L.nx; ++x)
                    lt[at(x, y, z)] = (tmp[at(x, y, max(z - 1, 0))] + tmp[at(x, y, z)] + tmp[at(x, y, min(z + 1, L.nz - 1))]) / 3.0f;
    }
    int gusty = 0;
    for (int z = 0; z < L.nz; ++z)
        for (int y = 0; y < L.fny; ++y)
            for (int x = 0; x < L.nx; ++x) {
                const float gx = 0.5f * (lt[at(min(x + 1, L.nx - 1), y, z)] - lt[at(max(x - 1, 0), y, z)]);
                const float gz = 0.5f * (lt[at(x, y, min(z + 1, L.nz - 1))] - lt[at(x, y, max(z - 1, 0))]);
                const float len = sqrtf(gx * gx + gz * gz);
                const float s = len * 10.0f > 1.0f ? 1.0f : len * 10.0f;
                const float vx = len > 1e-4f ? -gx / len * s : 0.0f, vz = len > 1e-4f ? -gz / len * s : 0.0f;
                uint8_t* t = &L.fog[at(x, y, z) * 4];
                t[2] = static_cast<uint8_t>((0.5f + 0.5f * vx) * 255.0f + 0.5f);
                t[3] = static_cast<uint8_t>((0.5f + 0.5f * vz) * 255.0f + 0.5f);
                gusty += inside[at(x, y, z)] && s > 0.5f;
            }
    int amin = INT_MAX, amax = INT_MIN, imin = INT_MAX, imax = INT_MIN, nlights = 0;
    for (const FogRoom& R : rooms) {
        amin = min(amin, R.ambient);
        amax = max(amax, R.ambient);
        for (const FogLight& l : R.lights) {
            imin = min(imin, l.intensity);
            imax = max(imax, l.intensity);
            ++nlights;
        }
    }
    log("rock: level %d: fog volume %d x %d x %d, the air's light %.2f on average (ambient %d..%d, %d lights %d..%d), "
        "%d texels in strong gusts", L.number, L.nx, L.fny, L.nz, lcount ? lsum / lcount : 0.0, amin, amax, nlights, imin,
        imax, gusty);
}

// Reads the level's files into L. False (and L.ok false) when they are not there or do not parse.
bool load_level(int number, Level& L) {
    L.ok = false;
    L.number = number;
    L.corners.clear();
    L.weight.clear();
    L.fog.clear();
    L.fog_rooms.clear();
    L.fny = 0;
    memset(L.layer_cls, 4, sizeof L.layer_cls);
    memset(L.layer_kind, 0, sizeof L.layer_kind);
    L.snow_layer = L.sand_layer = -1;
    if (number < 0 || number >= static_cast<int>(sizeof kLevelFile / sizeof kLevelFile[0])) return false;
    wchar_t name[32];
    MultiByteToWideChar(CP_UTF8, 0, kLevelFile[number], -1, name, 32);
    const std::wstring base = std::wstring(module_dir()) + L"\\DATA\\" + name;
    std::vector<uint8_t> phd, tex;
    if (!read_file(base + L".PHD", phd) || !read_file(base + L".TEX", tex)) {
        log("rock: level %d: %ls.PHD / .TEX not readable; no texture classes here", number, base.c_str());
        return false;
    }
    // .TEX: the HD texture ids (nonzero), then the layer of each object texture
    const size_t nw = tex.size() / 2;
    std::vector<uint16_t> w(nw);
    memcpy(w.data(), tex.data(), nw * 2);
    size_t nids = 0;
    while (nids < nw && w[nids]) ++nids;
    for (size_t i = 0; i < nids && i < 256; ++i) {
        L.layer_cls[i] = static_cast<uint8_t>(class_of_texture(w[i]));
        if (L.layer_cls[i] == 3) L.layer_kind[i] = texture_is_snow(w[i]) ? 1 : 2;
    }
    int floors_on[256] = {};   // floor faces per snow / sand layer
    std::vector<FogRoom> frooms;
    // .PHD: the rooms' vertices and faces
    Rd r{phd.data(), phd.size()};
    if (r.get<uint32_t>() != 0x20) return false;
    r.skip(static_cast<size_t>(r.get<uint32_t>()) * 65536);
    r.get<uint32_t>();
    const int nrooms = r.get<uint16_t>();
    struct Pt { int x, y, z; uint8_t cls; int8_t n[3]; uint8_t kind, wall; };
    std::vector<Pt> pts;
    int minx = INT_MAX, miny = INT_MAX, minz = INT_MAX, maxx = INT_MIN, maxy = INT_MIN, maxz = INT_MIN;
    for (int ri = 0; ri < nrooms && !r.bad; ++ri) {
        const int rx = r.get<int32_t>(), rz = r.get<int32_t>();
        r.get<int32_t>();
        r.get<int32_t>();
        const uint32_t nwords = r.get<uint32_t>();
        const size_t end = r.o + static_cast<size_t>(nwords) * 2;
        const int nv = r.get<int16_t>();
        std::vector<Pt> v(nv > 0 ? nv : 0);
        for (auto& p : v) {
            p.x = rx + r.get<int16_t>();
            p.y = r.get<int16_t>();
            p.z = rz + r.get<int16_t>();
            r.get<int16_t>();
        }
        for (int kind = 0; kind < 2 && !r.bad; ++kind) {   // quads, then triangles
            const int corners = kind == 0 ? 4 : 3;
            const int nf = r.get<int16_t>();
            for (int f = 0; f < nf && !r.bad; ++f) {
                uint16_t idx[4];
                for (int c = 0; c < corners; ++c) idx[c] = r.get<uint16_t>();
                const int t = r.get<uint16_t>() & 0x0FFF;
                const int layer = static_cast<size_t>(t) + nids < nw ? w[nids + t] : 0xFFFF;
                const uint8_t cls = layer < 256 ? L.layer_cls[layer] : 4;
                bool in = true;
                for (int c = 0; c < corners; ++c) in = in && idx[c] < v.size();
                if (!in) continue;
                // the face's normal: TR1 winds room faces so that cross(v1 - v0, v2 - v0) points out of the room
                // (checked on every floor of Caves, Vilcabamba and Palace Midas); quads use their diagonals
                const Pt &A = v[idx[0]], &B = v[idx[1]], &C = v[idx[2]], &D = corners == 4 ? v[idx[3]] : v[idx[2]];
                double e1[3], e2[3];
                if (corners == 4) {
                    e1[0] = C.x - A.x; e1[1] = C.y - A.y; e1[2] = C.z - A.z;
                    e2[0] = D.x - B.x; e2[1] = D.y - B.y; e2[2] = D.z - B.z;
                } else {
                    e1[0] = B.x - A.x; e1[1] = B.y - A.y; e1[2] = B.z - A.z;
                    e2[0] = C.x - A.x; e2[1] = C.y - A.y; e2[2] = C.z - A.z;
                }
                double fnv[3] = {-(e1[1] * e2[2] - e1[2] * e2[1]), -(e1[2] * e2[0] - e1[0] * e2[2]),
                                 -(e1[0] * e2[1] - e1[1] * e2[0])};
                const double len = sqrt(fnv[0] * fnv[0] + fnv[1] * fnv[1] + fnv[2] * fnv[2]);
                if (len < 1e-6) continue;
                int8_t n8[3];
                for (int k = 0; k < 3; ++k) n8[k] = static_cast<int8_t>(fnv[k] / len * 127.0);
                const uint8_t fkind = layer < 256 ? L.layer_kind[layer] : 0;
                const bool wall = n8[1] > -64 && n8[1] < 64;
                if (fkind && n8[1] < -88) ++floors_on[layer];
                for (int c = 0; c < corners; ++c) {
                    Pt p = v[idx[c]];
                    p.cls = cls;
                    p.kind = fkind;
                    memcpy(p.n, n8, 3);
                    // a wall corner is its top or its foot: the face's corner straight below or above it says which
                    p.wall = 0;
                    for (int o = 0; wall && o < corners; ++o) {
                        const Pt& q = v[idx[o]];
                        if (o != c && q.x == p.x && q.z == p.z && q.y != p.y) p.wall = q.y > p.y ? 1 : 2;
                    }
                    pts.push_back(p);
                    minx = min(minx, p.x); maxx = max(maxx, p.x);
                    miny = min(miny, p.y); maxy = max(maxy, p.y);
                    minz = min(minz, p.z); maxz = max(maxz, p.z);
                }
            }
        }
        r.o = end;
        r.skip(static_cast<size_t>(r.get<uint16_t>()) * 32);   // portals
        FogRoom fr;
        fr.rx = rx;
        fr.rz = rz;
        fr.snz = r.get<uint16_t>();
        fr.snx = r.get<uint16_t>();
        fr.sec.resize(static_cast<size_t>(fr.snz) * fr.snx);
        for (FogSector& s : fr.sec) {   // index z + x * snz: floor data, box, room below, floor, room above, ceiling
            r.get<uint16_t>();
            r.get<uint16_t>();
            s.below = r.get<uint8_t>();
            s.floor = r.get<int8_t>();
            r.get<uint8_t>();
            s.ceil = r.get<int8_t>();
        }
        fr.ambient = r.get<int16_t>();
        const int nl = r.get<uint16_t>();
        for (int li = 0; li < nl && !r.bad; ++li) {   // x, y, z, intensity, fade
            FogLight l;
            l.x = r.get<int32_t>();
            l.y = r.get<int32_t>();
            l.z = r.get<int32_t>();
            l.intensity = r.get<int16_t>();   // signed: a negative light darkens
            l.fade = static_cast<int>(r.get<uint32_t>());
            fr.lights.push_back(l);
        }
        r.skip(static_cast<size_t>(r.get<uint16_t>()) * 18);   // static meshes
        r.get<int16_t>();                                       // the alternate room
        fr.flags = r.get<int16_t>();
        frooms.push_back(std::move(fr));
    }
    if (r.bad || pts.empty()) {
        log("rock: level %d: %ls.PHD did not parse; no texture classes here", number, base.c_str());
        return false;
    }
    auto fl = [](int a, int step) { return a >= 0 ? a / step * step : -((-a + step - 1) / step) * step; };
    L.x0 = fl(minx, 1024);
    L.y0 = fl(miny, 256);
    L.z0 = fl(minz, 1024);
    L.nx = (maxx - L.x0) / 1024 + 2;
    L.ny = (maxy - L.y0) / 256 + 2;
    L.nz = (maxz - L.z0) / 1024 + 2;
    if (static_cast<long long>(L.nx) * L.ny * L.nz > 64ll * 1024 * 1024) {
        log("rock: level %d: lattice %d x %d x %d is too big", number, L.nx, L.ny, L.nz);
        return false;
    }
    int off = 0;
    L.corners.reserve(pts.size());
    for (const Pt& p : pts) {
        const int cx = (p.x - L.x0 + 512) / 1024, cy = (p.y - L.y0 + 128) / 256, cz = (p.z - L.z0 + 512) / 1024;
        off += (p.x - L.x0) % 1024 || (p.y - L.y0) % 256 || (p.z - L.z0) % 1024;
        L.corners.push_back({static_cast<uint32_t>(cx + L.nx * (cy + L.ny * cz)), p.cls, {p.n[0], p.n[1], p.n[2]},
                             p.kind, p.wall});
    }
    int best_snow = 0, best_sand = 0;
    for (int i = 0; i < 256; ++i) {
        if (L.layer_kind[i] == 1 && floors_on[i] > best_snow) { best_snow = floors_on[i]; L.snow_layer = i; }
        if (L.layer_kind[i] == 2 && floors_on[i] > best_sand) { best_sand = floors_on[i]; L.sand_layer = i; }
    }
    if (best_snow || best_sand)
        log("rock: level %d: the snow layer looks like layer %d (%d floor faces), the sand layer like layer %d (%d)",
            number, L.snow_layer, best_snow, L.sand_layer, best_sand);
    int per[8] = {};
    for (size_t i = 0; i < nids && i < 256; ++i) ++per[L.layer_cls[i]];
    log("rock: level %d (%s): %zu textures (N%d R%d G%d S%d M%d O%d P%d F%d), %d rooms, %zu face corners (%d off the "
        "grid), lattice %d x %d x %d", number, kLevelFile[number], nids, per[0], per[1], per[2], per[3], per[4], per[5],
        per[6], per[7], nrooms, pts.size(), off, L.nx, L.ny, L.nz);
    L.fog_rooms = std::move(frooms);
    L.fog_maxy = maxy;
    L.ok = true;
    return true;
}

// The corner weights from the face classes (again when the classes' shapes or the per-texture switch change).
void weigh_corners(Level& L) {
    if (!L.ok) return;
    const size_t cells = static_cast<size_t>(L.nx) * L.ny * L.nz;
    std::vector<float> sum(cells * 3, 0.0f);
    std::vector<uint8_t> wmin(cells, 255);
    uint8_t shape[8];
    for (int c = 0; c < 8; ++c) {
        const float s = g_per_texture ? g_cls[c].shape : 1.0f;
        shape[c] = static_cast<uint8_t>((s < 0 ? 0 : (s > 1 ? 1 : s)) * 255.0f + 0.5f);
    }
    L.snow.assign(cells * 4, 0);
    std::vector<uint16_t> fn(cells, 0), an(cells, 0);
    for (const auto& c : L.corners) {
        if (shape[c.cls] < wmin[c.cell]) wmin[c.cell] = shape[c.cls];
        for (int k = 0; k < 3; ++k) sum[c.cell * 3 + k] += c.n[k] / 127.0f;
        uint8_t* s = &L.snow[c.cell * 4];
        if (c.kind && c.n[1] < -88) s[c.kind - 1] = 255;   // a snow / sand floor (facing up) has a corner here
        if (c.wall) s[c.wall == 1 ? 2 : 3] = 255;
        if (an[c.cell] < 60000) { ++an[c.cell]; fn[c.cell] += c.cls == 7; }
    }
    L.flesh.assign(cells, 0);
    L.flesh_cells = 0;
    for (size_t i = 0; i < cells; ++i)
        if (fn[i]) {
            L.flesh[i] = static_cast<uint8_t>(255 * fn[i] / an[i]);
            ++L.flesh_cells;
        }
    L.weight.assign(cells * 4, 0);
    for (size_t i = 0; i < cells; ++i) {
        const float x = sum[i * 3], y = sum[i * 3 + 1], z = sum[i * 3 + 2];
        const float len = sqrtf(x * x + y * y + z * z);
        uint8_t* o = &L.weight[i * 4];
        if (len < 0.3f) {   // no face here, or faces turned against each other: no shape
            o[0] = o[1] = o[2] = 128;
            o[3] = 0;
            continue;
        }
        o[0] = static_cast<uint8_t>((x / len * 0.5f + 0.5f) * 255.0f + 0.5f);
        o[1] = static_cast<uint8_t>((y / len * 0.5f + 0.5f) * 255.0f + 0.5f);
        o[2] = static_cast<uint8_t>((z / len * 0.5f + 0.5f) * 255.0f + 0.5f);
        o[3] = wmin[i];
    }
}

// Runs `put` with texture unit `unit` active and `tex` (made if 0) bound to `target`, unpacking from client memory
// byte by byte, then leaves the game's texture state as it was.
template <typename F>
void with_texture(int unit, GLenum target, GLuint& tex, F put) {
    GLint active = 0, unpack = 0, align = 4;
    g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
    g.GetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpack);
    g.GetIntegerv(GL_UNPACK_ALIGNMENT, &align);
    g.ActiveTexture(GL_TEXTURE0 + unit);
    const bool fresh = tex == 0;
    if (fresh) g.GenTextures(1, &tex);
    g.BindTexture(target, tex);
    if (unpack) g.BindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    g.PixelStorei(GL_UNPACK_ALIGNMENT, 1);
    put();
    if (fresh) {   // filtered: the shaders read these as smooth fields of the position
        g.TexParameteri(target, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_LINEAR));
        g.TexParameteri(target, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_LINEAR));
        g.TexParameteri(target, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        g.TexParameteri(target, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        g.TexParameteri(target, GL_TEXTURE_WRAP_R, static_cast<GLint>(GL_CLAMP_TO_EDGE));
    }
    g.PixelStorei(GL_UNPACK_ALIGNMENT, align);
    if (unpack) g.BindBuffer(GL_PIXEL_UNPACK_BUFFER, static_cast<GLuint>(unpack));
    g.ActiveTexture(static_cast<GLenum>(active));
}

GLuint g_snow_lat_tex = 0;

// The corner normals / weights (unit kLatUnit) and the snow corners (kSnowLatUnit) as 3D textures.
void upload_lattice(const Level& L) {
    if (!L.ok || L.weight.empty()) return;
    with_texture(kLatUnit, GL_TEXTURE_3D, g_lat_tex, [&] {
        g.TexImage3D(GL_TEXTURE_3D, 0, static_cast<GLint>(GL_RGBA8), L.nx, L.ny, L.nz, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     L.weight.data());
    });
    with_texture(kSnowLatUnit, GL_TEXTURE_3D, g_snow_lat_tex, [&] {
        g.TexImage3D(GL_TEXTURE_3D, 0, static_cast<GLint>(GL_RGBA8), L.nx, L.ny, L.nz, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     L.snow.data());
    });
    static GLuint flesh_tex = 0;
    with_texture(10, GL_TEXTURE_3D, flesh_tex, [&] {   // (kFleshUnit)
        g.TexImage3D(GL_TEXTURE_3D, 0, static_cast<GLint>(GL_R8), L.nx, L.ny, L.nz, 0, GL_RED, GL_UNSIGNED_BYTE,
                     L.flesh.data());
    });
}

// Tiling gradient noise, 64^3 (two octaves: 8 and 16 cells across), 0..1 around 0.5: the fog's clumps.
float fog_grad(int x, int y, int z, int P, float dx, float dy, float dz) {
    static const int8_t G[12][3] = {{1, 1, 0}, {-1, 1, 0}, {1, -1, 0}, {-1, -1, 0}, {1, 0, 1}, {-1, 0, 1},
                                    {1, 0, -1}, {-1, 0, -1}, {0, 1, 1}, {0, -1, 1}, {0, 1, -1}, {0, -1, -1}};
    x = ((x % P) + P) % P;
    y = ((y % P) + P) % P;
    z = ((z % P) + P) % P;
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u +
                 static_cast<uint32_t>(z) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    const int8_t* g3 = G[(h ^ (h >> 16)) % 12];
    return g3[0] * dx + g3[1] * dy + g3[2] * dz;
}
float fog_perlin(float x, float y, float z, int P) {
    const int xi = static_cast<int>(floorf(x)), yi = static_cast<int>(floorf(y)), zi = static_cast<int>(floorf(z));
    const float fx = x - xi, fy = y - yi, fz = z - zi;
    auto fade = [](float t) { return t * t * t * (t * (t * 6 - 15) + 10); };
    const float u = fade(fx), v = fade(fy), w = fade(fz);
    float c[8];
    for (int k = 0; k < 8; ++k) {
        const int a = k & 1, b = (k >> 1) & 1, d = k >> 2;
        c[k] = fog_grad(xi + a, yi + b, zi + d, P, fx - a, fy - b, fz - d);
    }
    const float x00 = c[0] + (c[1] - c[0]) * u, x10 = c[2] + (c[3] - c[2]) * u;
    const float x01 = c[4] + (c[5] - c[4]) * u, x11 = c[6] + (c[7] - c[6]) * u;
    const float y0 = x00 + (x10 - x00) * v, y1 = x01 + (x11 - x01) * v;
    return y0 + (y1 - y0) * w;
}
GLuint g_fog_tex = 0, g_fog_noise_tex = 0;
void upload_fog(const Level& L) {
    if (!g_fog_noise_tex) {
        constexpr int N = 64;
        std::vector<uint8_t> nz(static_cast<size_t>(N) * N * N);
        for (int z = 0; z < N; ++z)
            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x) {
                    const float n = fog_perlin(x / 8.0f, y / 8.0f, z / 8.0f, 8) +
                                    0.5f * fog_perlin(x / 4.0f + 0.37f, y / 4.0f + 0.71f, z / 4.0f + 0.13f, 16);
                    const float v = 0.5f + 0.85f * n;
                    nz[static_cast<size_t>(x) + N * (static_cast<size_t>(y) + static_cast<size_t>(N) * z)] =
                        static_cast<uint8_t>((v < 0 ? 0 : (v > 1 ? 1 : v)) * 255.0f + 0.5f);
                }
        with_texture(kFogNoiseUnit, GL_TEXTURE_3D, g_fog_noise_tex, [&] {
            g.TexImage3D(GL_TEXTURE_3D, 0, static_cast<GLint>(GL_R8), N, N, N, 0, GL_RED, GL_UNSIGNED_BYTE, nz.data());
        });
        with_texture(kFogNoiseUnit, GL_TEXTURE_3D, g_fog_noise_tex, [&] {   // it tiles
            g.TexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_REPEAT));
            g.TexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_REPEAT));
            g.TexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, static_cast<GLint>(GL_REPEAT));
        });
    }
    if (!L.ok || L.fog.empty()) return;
    with_texture(kFogUnit, GL_TEXTURE_3D, g_fog_tex, [&] {
        g.TexImage3D(GL_TEXTURE_3D, 0, static_cast<GLint>(GL_RGBA8), L.nx, L.fny, L.nz, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     L.fog.data());
    });
}

// ------------------------------------------------------------------------------------------------ the snow map
// What Lara (and the wolves) did to the snow, in a map of 2048 x 2048 texels of 6 game units (about 28 m across) that
// follows her: r pressed down (1 = to the floor), g pushed up, b a print's heading, a its sole (where the tread shows).
// Game thread: snow_post stamps it every tick and lets it fill in again (the refill). Render thread: upload_prints
// sends the changed 32 x 32 tiles to the texture. The prints are kept for the level (the latest 8000); when the snow
// stays (refill 0) they are drawn again into ground that comes into the map as it moves along.
int level_number_now();
void upload_water();
void wave_frame();
constexpr int kDefN = 2048;
constexpr int kTile = 32, kTiles = kDefN / kTile;
constexpr float kDefCell = 6.0f;
struct Step {
    float x, z;       // the print's centre
    uint16_t yaw;
};
std::mutex g_def_mx;
std::vector<uint8_t> g_def;            // kDefN x kDefN x 4
std::vector<Step> g_steps;
int g_def_ox = INT_MIN, g_def_oz = 0;  // world x / z of texel (0, 0); INT_MIN: not placed yet
int g_def_level = -1000;
uint8_t g_tile_live[kTiles * kTiles];  // the tile has moved snow (the refill works on it)
uint8_t g_tile_dirty[kTiles * kTiles]; // the texture does not have it yet
uint8_t g_tile_tex[kTiles * kTiles];   // the texture's copy of it is not all zero
std::vector<int> g_dirty;              // the dirty tiles
float g_def_pending[4] = {0, 0, kDefCell, 0};   // the map's place, for the shaders once its tiles are uploaded
GLuint g_def_tex = 0;
float g_def_uniform[4] = {0, 0, kDefCell, 0};   // what the shaders get: corner x, z; units per texel; texels across
float g_refill_acc = 0.0f;

// The level's snow marks (a copy for the game thread, under g_def_mx): where Lara wades and where items sink.
struct Ground {
    int level = -1000;
    int x0 = 0, y0 = 0, z0 = 0, nx = 0, ny = 0, nz = 0;
    std::vector<uint8_t> m;   // RGBA per lattice corner, as the snow lattice
};
Ground g_ground;

// 1 snow, 2 sand, 0 neither at (x, y, z): the corners of its block at that height (both rows between, on a slope).
int ground_kind(int x, int y, int z) {
    const Ground& G = g_ground;
    if (G.level != g_def_level || G.m.empty()) return 0;
    const int cx = static_cast<int>(floorf((x - G.x0) / 1024.0f)), cz = static_cast<int>(floorf((z - G.z0) / 1024.0f));
    const float ry = (y - G.y0) / 256.0f;
    const int r0 = static_cast<int>(floorf(ry + 0.02f)), r1 = static_cast<int>(ceilf(ry - 0.02f));
    int snow = 0, sand = 0;
    for (int r = r0; r <= r1; ++r)
        for (int dz = 0; dz < 2; ++dz)
            for (int dx = 0; dx < 2; ++dx) {
                const int X = cx + dx, Z = cz + dz;
                if (X < 0 || X >= G.nx || r < 0 || r >= G.ny || Z < 0 || Z >= G.nz) continue;
                const uint8_t* p = &G.m[(static_cast<size_t>(X) + static_cast<size_t>(G.nx) * (r + static_cast<size_t>(G.ny) * Z)) * 4];
                snow += p[0] > 0;
                sand += p[1] > 0;
            }
    return snow == 0 && sand == 0 ? 0 : (snow >= sand ? 1 : 2);
}

float hash01(int x, int z, int s) {
    uint32_t n = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(z) * 668265263u +
                 static_cast<uint32_t>(s) * 982451653u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return static_cast<float>((n ^ (n >> 16)) & 0xFFFFFF) / 16777215.0f;
}
// smooth value noise of the ground, -1..1, features about one unit of (x, z)
float vnoise(float x, float z, int s) {
    const float x0 = floorf(x), z0 = floorf(z);
    const int xi = static_cast<int>(x0), zi = static_cast<int>(z0);
    float fx = x - x0, fz = z - z0;
    fx = fx * fx * (3.0f - 2.0f * fx);
    fz = fz * fz * (3.0f - 2.0f * fz);
    const float a = hash01(xi, zi, s), b = hash01(xi + 1, zi, s), c = hash01(xi, zi + 1, s), d = hash01(xi + 1, zi + 1, s);
    return 2.0f * ((a + (b - a) * fx) * (1.0f - fz) + (c + (d - c) * fx) * fz) - 1.0f;
}
float smooth01(float t) {
    t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    return t * t * (3.0f - 2.0f * t);
}

void def_touch(int t) {
    if (!g_tile_dirty[t]) {
        g_tile_dirty[t] = 1;
        g_dirty.push_back(t);
    }
}
// texels x0..x1, z0..x1 changed
void def_mark(int x0, int z0, int x1, int z1) {
    x0 = max(0, x0) / kTile;
    z0 = max(0, z0) / kTile;
    x1 = min(kDefN - 1, x1) / kTile;
    z1 = min(kDefN - 1, z1) / kTile;
    for (int tz = z0; tz <= z1; ++tz)
        for (int tx = x0; tx <= x1; ++tx) {
            g_tile_live[tz * kTiles + tx] = 1;
            def_touch(tz * kTiles + tx);
        }
}

// A stamp presses down what was there (old piles included); its own pile rises around it, but hardly inside a hollow.
void put(uint8_t* t, float press, float rim, uint8_t yaw8, uint8_t sole) {
    rim *= 1.0f - 0.8f * t[0] / 255.0f;
    const float kept = t[1] * (1.0f - press), r = rim * 255.0f;
    t[1] = static_cast<uint8_t>(min(255.0f, max(kept, r)));
    const float p = press * 255.0f;
    if (p > t[0] + 0.5f) {
        t[0] = static_cast<uint8_t>(min(255.0f, p));
        t[2] = yaw8;
        t[3] = sole;
    }
}

// Runs f(texel pointer, world x, world z) over the texels within `reach` of (x, z), and marks them changed.
template <typename F>
void each_texel(float x, float z, float reach, F f) {
    const int r = static_cast<int>(reach / kDefCell) + 2;
    const int cx = static_cast<int>(floorf((x - g_def_ox) / kDefCell)), cz = static_cast<int>(floorf((z - g_def_oz) / kDefCell));
    if (cx + r < 0 || cz + r < 0 || cx - r >= kDefN || cz - r >= kDefN) return;
    for (int tz = max(0, cz - r); tz <= min(kDefN - 1, cz + r); ++tz)
        for (int tx = max(0, cx - r); tx <= min(kDefN - 1, cx + r); ++tx)
            f(&g_def[(static_cast<size_t>(tz) * kDefN + tx) * 4], g_def_ox + (tx + 0.5f) * kDefCell,
              g_def_oz + (tz + 0.5f) * kDefCell);
    def_mark(cx - r, cz - r, cx + r, cz + r);
}

// One boot print (about 27 x 10 cm at size 1): forefoot and heel, the outline broken by a wobble and by the ground's
// noise, a slope about 24 units wide down to the bottom, the snow pushed up around it in lumps. Every print a little
// different (place, turn, size, depth), the same each time it is drawn (it all comes from where it lies).
void stamp_print(const Step& s) {
    const float rg = g_snow.ragged;
    const int hx = static_cast<int>(lroundf(s.x)), hz = static_cast<int>(lroundf(s.z));
    const float j1 = hash01(hx, hz, 7), j2 = hash01(hx, hz, 11), j3 = hash01(hx, hz, 13);
    const float a = s.yaw * (6.2831853f / 65536.0f) + (j2 - 0.5f) * 0.24f * rg;   // turned up to about 7 degrees
    const float fx = sinf(a), fz = cosf(a);
    const float scale = snow_size() * (1.0f + (j3 - 0.5f) * 0.14f * rg);
    const float L = 58.0f * scale, W = 22.0f * scale, deep = 1.0f - 0.12f * j1 * rg;
    const float x = s.x + (j2 - 0.5f) * 10.0f * rg, z = s.z + (j3 - 0.5f) * 10.0f * rg;
    const float p1 = j1 * 370.0f, p2 = j1 * 710.0f, p3 = j1 * 1130.0f;
    const uint8_t yaw8 = static_cast<uint8_t>(s.yaw >> 8);
    each_texel(x, z, L * 1.25f + 70.0f, [&](uint8_t* t, float wxw, float wzw) {
        const float wx = wxw - x, wz = wzw - z;
        const float u = wx * fx + wz * fz, v = wx * fz - wz * fx;   // along / across the foot
        float e = min(hypotf((u - 0.2f * L) / (0.8f * L), v / W), hypotf((u + 0.62f * L) / (0.38f * L), v / (0.8f * W)));
        const float th = atan2f(v / W, u / L);
        e *= 1.0f + rg * 0.2f * (0.5f * sinf(3 * th + p1) + 0.3f * sinf(5 * th + p2) + 0.2f * sinf(9 * th + p3));
        const float sd = (e - 1.0f) * W + rg * 6.0f * vnoise(wxw / 14.0f, wzw / 14.0f, 3);   // units outside the outline
        if (sd > 60.0f) return;
        const float press = deep * (sd < -10.0f ? 1.0f : smooth01((14.0f - sd) / 24.0f));
        const float q = (sd - 22.0f) / 16.0f;
        float rim = sd > -6.0f ? expf(-q * q) : 0.0f;
        if (rim > 0.0f)
            rim *= max(0.0f, 1.0f + rg * (0.45f * sinf(2 * th + p2 + 1.7f) * sinf(3 * th + p3) +
                                          0.35f * vnoise(wxw / 20.0f, wzw / 20.0f, 5)));
        put(t, press, rim, yaw8, 255);
    });
}

// Deep snow, the foot dragged from one print to the next: a trench along her path (snow_drag).
void stamp_drag(float x0, float z0, float x1, float z1, uint8_t yaw8) {
    const float dx = x1 - x0, dz = z1 - z0, len2 = dx * dx + dz * dz;
    if (g_snow.drag <= 0.0f || len2 < 1600.0f || len2 > 640000.0f) return;
    const float Wd = 34.0f * snow_size();
    const float len = sqrtf(len2);
    each_texel((x0 + x1) * 0.5f, (z0 + z1) * 0.5f, len * 0.5f + Wd + 70.0f, [&](uint8_t* t, float px, float pz) {
        const float k = min(1.0f, max(0.0f, ((px - x0) * dx + (pz - z0) * dz) / len2));
        const float sd = hypotf(x0 + dx * k - px, z0 + dz * k - pz) - Wd + g_snow.ragged * 8.0f * vnoise(px / 40.0f, pz / 40.0f, 9);
        if (sd > 60.0f) return;
        const float depth = g_snow.drag * (1.0f - 0.55f * sinf(3.14159265f * k));
        const float press = depth * (sd < -10.0f ? 1.0f : smooth01((14.0f - sd) / 24.0f));
        const float q = (sd - 22.0f) / 16.0f;
        put(t, press, g_snow.drag * 0.8f * expf(-q * q), yaw8, 0);
    });
}

// Deep snow, every tick on the ground, for a creature (and for Lara while her legs are not known, stamp_leg): the legs
// push the snow aside: one hole around them all, the snow shoved up ahead and to the sides (behind, the holes of the
// ticks before are the trench). Its edge wanders with the ground's noise and slopes down over about 44 units.
// scale: 1 Lara, smaller for a wolf.
void stamp_wade(float x, float z, float yaw, float speed, bool landing, float scale) {
    const float fx = sinf(yaw), fz = cosf(yaw);
    const float sp = min(1.0f, fabsf(speed) / 30.0f), big = landing ? 1.35f : 1.0f;
    const float Lh = (75.0f + 80.0f * sp) * snow_size() * big * scale, Wh = 62.0f * snow_size() * big * scale;
    const float rg = g_snow.ragged;
    each_texel(x, z, Lh + 110.0f, [&](uint8_t* t, float wxw, float wzw) {
        const float wx = wxw - x, wz = wzw - z;
        const float u = wx * fx + wz * fz, v = wx * fz - wz * fx;
        float sd = (hypotf(u / Lh, v / Wh) - 1.0f) * Wh;
        sd += rg * (16.0f * vnoise(wxw / 55.0f, wzw / 55.0f, 21) + 6.0f * vnoise(wxw / 17.0f, wzw / 17.0f, 23));
        if (sd > 100.0f) return;
        const float press = g_snow.wade * (sd < -14.0f ? 1.0f : smooth01((30.0f - sd) / 44.0f));
        const float ahead = u > 0.0f ? 1.0f + 1.2f * sp * min(1.0f, u / Lh) : max(0.3f, 1.0f + 0.7f * u / Lh);
        const float q = (sd - 44.0f) / 32.0f;
        float rim = sd > -10.0f ? min(1.0f, 0.6f * ahead * expf(-q * q)) : 0.0f;
        rim *= max(0.0f, 1.0f + 0.4f * rg * vnoise(wxw / 24.0f, wzw / 24.0f, 25));
        put(t, press, rim, 0, 0);
    });
}

float seg_dist(float px, float pz, float x0, float z0, float x1, float z1) {
    const float dx = x1 - x0, dz = z1 - z0, l2 = dx * dx + dz * dz;
    const float k = l2 > 1e-3f ? min(1.0f, max(0.0f, ((px - x0) * dx + (pz - z0) * dz) / l2)) : 0.0f;
    return hypotf(x0 + dx * k - px, z0 + dz * k - pz);
}

constexpr float kLegR = 34.0f;    // a leg's hole, game units out from the shin (about 8 cm) at print size 1
constexpr float kPlantH = 90.0f;  // a foot is down when its ankle is this close to the floor and it stays put
constexpr float kHeelFwd = 26.0f; // a print's middle lies this far ahead of the ankle (print size 1)

// Where a leg goes through the snow: its ankle, and the point where the shin comes out of the layer (top: the
// layer's top, y; the knee when that is in the snow too). in: the ankle is in the snow.
struct Leg { float ax, az, sx, sz; bool in; };
Leg leg_in_snow(const float* knee, const float* ankle, float top) {
    Leg lg{ankle[0], ankle[2], knee[0], knee[2], ankle[1] > top};
    if (knee[1] < top && ankle[1] > knee[1] + 1.0f) {
        const float t = (ankle[1] - top) / (ankle[1] - knee[1]);
        lg.sx = ankle[0] + (knee[0] - ankle[0]) * t;
        lg.sz = ankle[2] + (knee[2] - ankle[2]) * t;
    }
    return lg;
}

// Deep snow, every tick on the ground, for each of her legs: the leg pushes the snow aside, a hole around the shin
// from the ankle up to where it leaves the snow, swept from where the leg was the tick before (behind, those holes are
// the trench: a furrow for each leg, running into one where her feet go close together). The snow is shoved up
// around it, most ahead of her when she moves; its edge wanders with the ground's noise.
void stamp_leg(const Leg& was, const Leg& now, float yaw, float speed, bool landing) {
    const float fx = sinf(yaw), fz = cosf(yaw);
    const float sp = min(1.0f, fabsf(speed) / 30.0f);
    const float R = kLegR * snow_size() * (landing ? 1.3f : 1.0f), rg = g_snow.ragged, Lr = R + 40.0f;
    const float s[3][4] = {{was.ax, was.az, now.ax, now.az}, {now.ax, now.az, now.sx, now.sz},
                           {was.sx, was.sz, now.sx, now.sz}};
    float x0 = now.ax, x1 = now.ax, z0 = now.az, z1 = now.az;
    for (const auto& sg : s) {
        x0 = min(x0, min(sg[0], sg[2]));
        x1 = max(x1, max(sg[0], sg[2]));
        z0 = min(z0, min(sg[1], sg[3]));
        z1 = max(z1, max(sg[1], sg[3]));
    }
    each_texel((x0 + x1) * 0.5f, (z0 + z1) * 0.5f, max(x1 - x0, z1 - z0) * 0.5f + R + 80.0f,
               [&](uint8_t* t, float px, float pz) {
        float dist = 1e9f;
        for (const auto& sg : s) dist = min(dist, seg_dist(px, pz, sg[0], sg[1], sg[2], sg[3]));
        float sd = dist - R;
        sd += rg * (9.0f * vnoise(px / 40.0f, pz / 40.0f, 21) + 4.0f * vnoise(px / 13.0f, pz / 13.0f, 23));
        if (sd > 66.0f) return;
        const float press = g_snow.wade * (sd < -12.0f ? 1.0f : smooth01((16.0f - sd) / 28.0f));
        const float u = (px - now.ax) * fx + (pz - now.az) * fz;   // ahead of the ankle, along her heading
        const float ahead = u > 0.0f ? 1.0f + 1.2f * sp * min(1.0f, u / Lr) : max(0.3f, 1.0f + 0.7f * u / Lr);
        const float q = (sd - 26.0f) / 20.0f;
        float rim = sd > -8.0f ? min(1.0f, 0.6f * ahead * expf(-q * q)) : 0.0f;
        rim *= max(0.0f, 1.0f + 0.4f * rg * vnoise(px / 24.0f, pz / 24.0f, 25));
        put(t, press, rim, 0, 0);
    });
}

// An item lying in the snow sits in a hollow: down to the floor under it, a wide soft slope around (so it can be seen
// from where Lara's camera is), a little snow heaped at the rim.
void stamp_bowl(float x, float z, float depth) {
    const float r0 = 60.0f, r1 = r0 + max(70.0f, 1.15f * depth);
    each_texel(x, z, r1 + 40.0f, [&](uint8_t* t, float wxw, float wzw) {
        const float d = hypotf(wxw - x, wzw - z) +
                        g_snow.ragged * (26.0f * vnoise(wxw / 70.0f, wzw / 70.0f, 31) + 9.0f * vnoise(wxw / 23.0f, wzw / 23.0f, 33));
        if (d > r1 + 40.0f) return;
        const float press = d < r0 ? 1.0f : smooth01((r1 - d) / (r1 - r0));
        const float q = (d - r1 - 6.0f) / 14.0f;
        put(t, press, 0.12f * expf(-q * q), 0, 0);
    });
}

// The snow slides back: every tile with moved snow loses a little each tick (all of it after `refill` seconds).
void def_refill() {
    if (g_snow.refill <= 0.0f) return;
    g_refill_acc += 255.0f / (g_snow.refill * 30.0f);
    const int step = static_cast<int>(g_refill_acc);
    if (step <= 0) return;
    g_refill_acc -= static_cast<float>(step);
    for (int t = 0; t < kTiles * kTiles; ++t) {
        if (!g_tile_live[t]) continue;
        const int x0 = (t % kTiles) * kTile, z0 = (t / kTiles) * kTile;
        bool any = false;
        for (int z = z0; z < z0 + kTile; ++z) {
            uint8_t* p = &g_def[(static_cast<size_t>(z) * kDefN + x0) * 4];
            for (int x = 0; x < kTile; ++x, p += 4) {
                if (!(p[0] | p[1])) continue;
                p[0] = p[0] > step ? static_cast<uint8_t>(p[0] - step) : 0;
                p[1] = p[1] > step ? static_cast<uint8_t>(p[1] - step) : 0;
                any = true;
            }
        }
        def_touch(t);
        if (!any) g_tile_live[t] = 0;
    }
}

// The map placed around (x, z) again, in whole tiles, so what is in it moves along. Prints that come into it are
// drawn again when the snow stays.
void def_recentre(float x, float z) {
    const int half = static_cast<int>(kDefN * kDefCell / 2), step = static_cast<int>(kTile * kDefCell);
    const int nox = static_cast<int>(floorf((x - half) / step)) * step, noz = static_cast<int>(floorf((z - half) / step)) * step;
    const size_t bytes = static_cast<size_t>(kDefN) * kDefN * 4;
    const bool fresh = g_def_ox == INT_MIN || g_def.size() != bytes;
    const int oox = g_def_ox, ooz = g_def_oz;
    std::vector<uint8_t> old;
    old.swap(g_def);
    g_def.assign(bytes, 0);
    uint8_t live[kTiles * kTiles] = {};
    if (!fresh) {
        const int sx = (nox - oox) / static_cast<int>(kDefCell), sz = (noz - ooz) / static_cast<int>(kDefCell);
        const int ax = max(0, -sx), bx = min(kDefN, kDefN - sx);
        for (int tz = 0; tz < kDefN && ax < bx; ++tz) {
            const int oz = tz + sz;
            if (oz < 0 || oz >= kDefN) continue;
            memcpy(&g_def[(static_cast<size_t>(tz) * kDefN + ax) * 4], &old[(static_cast<size_t>(oz) * kDefN + ax + sx) * 4],
                   static_cast<size_t>(bx - ax) * 4);
        }
        const int tsx = sx / kTile, tsz = sz / kTile;
        for (int tz = 0; tz < kTiles; ++tz)
            for (int tx = 0; tx < kTiles; ++tx) {
                const int ox = tx + tsx, oz = tz + tsz;
                if (ox >= 0 && ox < kTiles && oz >= 0 && oz < kTiles) live[tz * kTiles + tx] = g_tile_live[oz * kTiles + ox];
            }
    }
    memcpy(g_tile_live, live, sizeof live);
    for (int t = 0; t < kTiles * kTiles; ++t)
        if (g_tile_live[t] || g_tile_tex[t]) def_touch(t);   // the texture gets the moved tiles, and loses the old ones
    g_def_ox = nox;
    g_def_oz = noz;
    if (g_snow.refill <= 0.0f) {   // the snow stays: prints that were outside the old map come back
        const float span = kDefN * kDefCell;
        for (const Step& s : g_steps) {
            const bool was_in = !fresh && s.x >= oox && s.x < oox + span && s.z >= ooz && s.z < ooz + span;
            if (!was_in) stamp_print(s);
        }
    }
    g_def_pending[0] = static_cast<float>(nox);
    g_def_pending[1] = static_cast<float>(noz);
    g_def_pending[3] = static_cast<float>(kDefN);
}

// A print where she stands (foot +1 right, -1 left), and the dragged foot's trench from where she was at the step before.
void add_step(float x, float z, uint16_t yaw, int foot, bool walking, float& plx, float& plz, bool& prev) {
    const float a = yaw * (6.2831853f / 65536.0f);
    const Step s{x + cosf(a) * foot * 30.0f, z - sinf(a) * foot * 30.0f, yaw};
    if (g_steps.size() >= 8000) g_steps.erase(g_steps.begin(), g_steps.begin() + 1000);
    g_steps.push_back(s);
    if (walking && prev) stamp_drag(plx, plz, x, z, static_cast<uint8_t>(yaw >> 8));
    stamp_print(s);
    if (walking) {
        plx = x;
        plz = z;
        prev = true;
    } else {
        prev = false;
    }
}

// Her legs come from the joint matrices of the last DrawLara (game_tr1.h, ITEM_JOINT_MATRICES): meshes 2 and 3 are
// the left shin and foot (their joints the knee and the ankle), 5 and 6 the right ones. World positions; foot_yaw is
// where each foot points. legs is false when they are not there (not drawn yet) or out of reach.
// A print where a foot of hers came down (centre x, z; the way the foot points), and the dragged foot's trench from
// that foot's print before when she walks (have_prev).
void add_print(float x, float z, uint16_t yaw, bool have_prev, float px, float pz) {
    const Step s{x, z, yaw};
    if (g_steps.size() >= 8000) g_steps.erase(g_steps.begin(), g_steps.begin() + 1000);
    g_steps.push_back(s);
    if (have_prev) stamp_drag(px, pz, x, z, static_cast<uint8_t>(yaw >> 8));
    stamp_print(s);
}

struct LaraNow {
    bool ok; int x, y, z; uint16_t yaw; bool air;
    bool legs; float knee[2][3], ankle[2][3]; uint16_t foot_yaw[2];
};
LaraNow lara_now() {
    LaraNow r{};
    __try {
        uint8_t* it = tr1::lara_item();
        if (!it) return r;
        r.x = *reinterpret_cast<int32_t*>(it + tr1::ITEM_POS_X);
        r.y = *reinterpret_cast<int32_t*>(it + tr1::ITEM_POS_Y);
        r.z = *reinterpret_cast<int32_t*>(it + tr1::ITEM_POS_Z);
        r.yaw = *reinterpret_cast<uint16_t*>(it + tr1::ITEM_ROT_Y);
        r.air = (*reinterpret_cast<uint16_t*>(it + tr1::ITEM_FLAGS) & 0x08) != 0;
        static const int kJoint[2][2] = {{2, 3}, {5, 6}};   // [left, right][knee, ankle]
        bool fine = true, any = false;
        for (int s = 0; s < 2; ++s)
            for (int k = 0; k < 2; ++k) {
                const int32_t* m =
                    reinterpret_cast<const int32_t*>(it + tr1::ITEM_JOINT_MATRICES + kJoint[s][k] * tr1::JOINT_STRIDE);
                const int t[3] = {m[3] >> 14, m[7] >> 14, m[11] >> 14};
                float* o = k ? r.ankle[s] : r.knee[s];
                for (int a = 0; a < 3; ++a) {
                    fine = fine && t[a] > -1200 && t[a] < 1200;
                    any = any || t[a] != 0;
                }
                o[0] = static_cast<float>(r.x + t[0]);
                o[1] = static_cast<float>(r.y + t[1]);
                o[2] = static_cast<float>(r.z + t[2]);
                if (k) r.foot_yaw[s] = static_cast<uint16_t>(lroundf(atan2f(static_cast<float>(m[2]), static_cast<float>(m[10])) *
                                                                     (65536.0f / 6.2831853f)) & 0xFFFF);
            }
        r.legs = fine && any;
        r.ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        r.ok = false;
    }
    return r;
}

// Items that leave a mark: pickups lying about (a hollow under them) and live creatures on the ground (they wade).
struct Thing { int x, y, z; uint16_t yaw; int16_t speed; uint8_t what; };   // what: 1 pickup, 2 creature
bool is_pickup(int obj) {
    switch (obj) {
        case tr1::O_PISTOLS: case tr1::O_SHOTGUN: case tr1::O_MAGNUMS: case tr1::O_UZIS: case tr1::O_SG_AMMO:
        case tr1::O_MAG_AMMO: case tr1::O_UZI_AMMO: case tr1::O_MEDI: case tr1::O_BIGMEDI: case tr1::O_LEADBAR:
        case tr1::O_PICKUP1: case tr1::O_PICKUP2:
            return true;
        default:
            return (obj >= tr1::O_PUZZLE1 && obj <= tr1::O_PUZZLE4) || (obj >= tr1::O_KEY1 && obj <= tr1::O_KEY4) ||
                   (obj >= tr1::O_SCION1 && obj <= tr1::O_SCION4);
    }
}
int scan_things(Thing* out, int max_n) {
    int n = 0;
    __try {
        uint8_t* rooms = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ROOMS_PTR);
        uint8_t* items = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR);
        const int nrooms = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_ROOM_COUNT);
        const uint8_t* lara = tr1::lara_item();
        if (!rooms || !items || nrooms <= 0) return 0;
        for (int r = 0; r < nrooms && r < 1024 && n < max_n; ++r) {
            int guard = 0;
            for (int16_t idx = *reinterpret_cast<int16_t*>(rooms + static_cast<size_t>(r) * tr1::ROOM_STRIDE + tr1::ROOM_ITEM_LIST);
                 idx >= 0 && guard < 512 && n < max_n; ++guard) {
                const uint8_t* it = items + static_cast<size_t>(idx) * tr1::ITEM_STRIDE;
                idx = *reinterpret_cast<const int16_t*>(it + tr1::ITEM_NEXT_ITEM);
                const uint16_t flags = *reinterpret_cast<const uint16_t*>(it + tr1::ITEM_FLAGS);
                if (it == lara || (flags & tr1::ITEM_STATUS_MASK) == tr1::ITEM_STATUS_MASK) continue;
                const int obj = *reinterpret_cast<const int16_t*>(it + tr1::ITEM_OBJECT);
                uint8_t what = 0;
                if (is_pickup(obj)) what = 1;
                else if (obj >= 6 && obj <= 34 && *reinterpret_cast<const int16_t*>(it + tr1::ITEM_HITPOINTS) > 0 &&
                         !(flags & 0x08))
                    what = 2;   // a creature (evil Lara .. the torso), alive, not in the air
                if (!what) continue;
                out[n++] = {*reinterpret_cast<const int32_t*>(it + tr1::ITEM_POS_X),
                            *reinterpret_cast<const int32_t*>(it + tr1::ITEM_POS_Y),
                            *reinterpret_cast<const int32_t*>(it + tr1::ITEM_POS_Z),
                            *reinterpret_cast<const uint16_t*>(it + tr1::ITEM_ROT_Y),
                            *reinterpret_cast<const int16_t*>(it + tr1::ITEM_SPEED), what};
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return n;
    }
    return n;
}

// Game thread, every tick after LaraControl. On snow she wades (a hole for each leg every tick, the trench behind), on
// snow and sand a print where a foot of hers comes down (from her legs; when they are not known: one every stride
// while she walks or runs, both feet when she lands or stands still); items sink in, wolves wade too; then
// everything fills in a little (the refill).
void snow_post() {
    static int lx = 0, ly = 0, lz = 0, still = 0, foot = 0;
    static bool lair = true, have = false;
    static float walk = 0, plx = 0, plz = 0;
    static bool prev = false;
    static unsigned ticks = 0;
    static Thing things[128];
    static Leg leg_was[2];                  // each leg the tick before (its hole is swept from there)
    static bool leg_was_ok = false;
    static float ank[2][2], prt[2][2], prt_px[2][2];   // each ankle the tick before; at each foot's last print; that print
    static bool ank_ok = false, prt_ok[2] = {};
    if (!rock_mod.on || !g_base || (g_snow.depth <= 0.0f && g_snow.sand <= 0.0f)) return;
    LaraNow l = lara_now();
    if (!l.ok) return;
    const int level = level_number_now();
    const int nthings = scan_things(things, 128);
    std::lock_guard<std::mutex> lock(g_def_mx);
    if (level != g_def_level) {
        g_def_level = level;
        g_steps.clear();
        g_def_ox = INT_MIN;
        have = false;
        prev = false;
        leg_was_ok = ank_ok = prt_ok[0] = prt_ok[1] = false;
    }
    const float half = kDefN * kDefCell / 2;
    if (g_def_ox == INT_MIN || fabsf(l.x - (g_def_ox + half)) > half * 0.5f || fabsf(l.z - (g_def_oz + half)) > half * 0.5f)
        def_recentre(static_cast<float>(l.x), static_cast<float>(l.z));
    const float dx = static_cast<float>(l.x - lx), dz = static_cast<float>(l.z - lz);
    float d = have ? sqrtf(dx * dx + dz * dz) : 0.0f;
    if (d > 300.0f) d = 0.0f;   // a jump in position (a new level, a flip, a teleport)
    if (d > 0.0f) {   // her legs are as the last frame drew them, at the tick before: from where she was then
        const float sh[3] = {dx, static_cast<float>(l.y - ly), dz};
        for (int s = 0; s < 2; ++s)
            for (int a = 0; a < 3; ++a) {
                l.knee[s][a] -= sh[a];
                l.ankle[s][a] -= sh[a];
            }
    }
    const float yaw = l.yaw * (6.2831853f / 65536.0f);
    const bool landed = have && lair && !l.air;
    const int kind = ground_kind(l.x, l.y, l.z);
    const float speed = dx * sinf(yaw) + dz * cosf(yaw) < 0.0f ? -d : d;
    if (!l.air && kind == 1 && g_snow.wade > 0.0f && g_snow.depth > 0.0f) {
        if (l.legs) {   // a hole for each leg
            const float top = static_cast<float>(l.y) - g_snow.depth;
            for (int s = 0; s < 2; ++s) {
                const Leg now = leg_in_snow(l.knee[s], l.ankle[s], top);
                const bool cont = leg_was_ok && leg_was[s].in && hypotf(now.ax - leg_was[s].ax, now.az - leg_was[s].az) < 200.0f;
                if (now.in) stamp_leg(cont ? leg_was[s] : now, now, yaw, speed, landed);
                leg_was[s] = now;
            }
            leg_was_ok = true;
        } else {
            stamp_wade(static_cast<float>(l.x), static_cast<float>(l.z), yaw, speed, landed, 1.0f);
            leg_was_ok = false;
        }
    } else {
        leg_was_ok = false;
    }
    if (!l.air && g_snow.prints > 0.0f && l.legs) {   // a print where a foot comes down
        for (int s = 0; s < 2; ++s) {
            const float ax = l.ankle[s][0], az = l.ankle[s][2];
            const bool down = l.ankle[s][1] > static_cast<float>(l.y) - kPlantH && ank_ok &&
                              hypotf(ax - ank[s][0], az - ank[s][1]) < 8.0f;
            if (down && (!prt_ok[s] || hypotf(ax - prt[s][0], az - prt[s][1]) > 60.0f)) {
                const float fa = l.foot_yaw[s] * (6.2831853f / 65536.0f), fwd = kHeelFwd * snow_size();
                const float px = ax + sinf(fa) * fwd, pz = az + cosf(fa) * fwd;
                add_print(px, pz, l.foot_yaw[s], prt_ok[s] && d > 0.5f, prt_px[s][0], prt_px[s][1]);
                prt[s][0] = ax;
                prt[s][1] = az;
                prt_px[s][0] = px;
                prt_px[s][1] = pz;
                prt_ok[s] = true;
            }
        }
    } else if (!l.air && g_snow.prints > 0.0f) {
        const float x = static_cast<float>(l.x), z = static_cast<float>(l.z);
        if (landed) {   // landed: both feet
            add_step(x, z, l.yaw, 1, false, plx, plz, prev);
            add_step(x, z, l.yaw, -1, false, plx, plz, prev);
            walk = 0;
        }
        walk += d;
        const float stride = d > 20.0f ? 300.0f : 190.0f;   // running / walking (per print, one foot)
        if (walk >= stride) {
            walk -= stride;
            foot ^= 1;
            add_step(x, z, l.yaw, foot ? 1 : -1, true, plx, plz, prev);
        }
        still = d < 0.5f ? still + 1 : 0;
        if (still == 10) {   // standing: both feet where she stands
            add_step(x, z, l.yaw, 1, false, plx, plz, prev);
            add_step(x, z, l.yaw, -1, false, plx, plz, prev);
        }
    }
    ++ticks;
    for (int i = 0; i < nthings; ++i) {
        const Thing& t = things[i];
        if (fabsf(t.x - (g_def_ox + half)) > half || fabsf(t.z - (g_def_oz + half)) > half) continue;
        const int k = ground_kind(t.x, t.y, t.z);
        if (!k) continue;
        if (t.what == 1 && (ticks & 3) == 0)
            stamp_bowl(static_cast<float>(t.x), static_cast<float>(t.z), k == 1 ? g_snow.depth : g_snow.sand);
        else if (t.what == 2 && k == 1 && g_snow.wade > 0.0f && g_snow.depth > 0.0f)
            stamp_wade(static_cast<float>(t.x), static_cast<float>(t.z), t.yaw * (6.2831853f / 65536.0f), t.speed, false,
                       0.85f);
    }
    def_refill();
    for (int s = 0; s < 2; ++s) {
        ank[s][0] = l.ankle[s][0];
        ank[s][1] = l.ankle[s][2];
    }
    ank_ok = l.legs;
    lx = l.x;
    ly = l.y;
    lz = l.z;
    lair = l.air;
    have = true;
}

// Render thread: the changed tiles of the snow map go to its texture (unit kSnowDefUnit), and with them the map's
// place for the shaders. Skipped while the game thread is stamping (the next bind does it).
constexpr GLenum GL_UNPACK_ROW_LENGTH = 0x0CF2, GL_UNPACK_SKIP_ROWS = 0x0CF3, GL_UNPACK_SKIP_PIXELS = 0x0CF4;
void upload_prints() {
    std::unique_lock<std::mutex> lock(g_def_mx, std::try_to_lock);
    if (!lock.owns_lock() || g_def.empty()) return;
    if (!g_def_tex) {
        with_texture(kSnowDefUnit, GL_TEXTURE_2D, g_def_tex, [&] {
            g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(GL_RGBA8), kDefN, kDefN, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                         g_def.data());
        });
        for (int t : g_dirty) g_tile_dirty[t] = 0;
        g_dirty.clear();
        memcpy(g_tile_tex, g_tile_live, sizeof g_tile_tex);
    } else if (!g_dirty.empty()) {
        with_texture(kSnowDefUnit, GL_TEXTURE_2D, g_def_tex, [&] {
            GLint rl = 0, sr = 0, sp = 0;
            g.GetIntegerv(GL_UNPACK_ROW_LENGTH, &rl);
            g.GetIntegerv(GL_UNPACK_SKIP_ROWS, &sr);
            g.GetIntegerv(GL_UNPACK_SKIP_PIXELS, &sp);
            g.PixelStorei(GL_UNPACK_ROW_LENGTH, kDefN);
            for (int t : g_dirty) {
                const int x0 = (t % kTiles) * kTile, z0 = (t / kTiles) * kTile;
                g.PixelStorei(GL_UNPACK_SKIP_PIXELS, x0);
                g.PixelStorei(GL_UNPACK_SKIP_ROWS, z0);
                g.TexSubImage2D(GL_TEXTURE_2D, 0, x0, z0, kTile, kTile, GL_RGBA, GL_UNSIGNED_BYTE, g_def.data());
                g_tile_dirty[t] = 0;
                g_tile_tex[t] = g_tile_live[t];
            }
            g.PixelStorei(GL_UNPACK_ROW_LENGTH, rl);
            g.PixelStorei(GL_UNPACK_SKIP_ROWS, sr);
            g.PixelStorei(GL_UNPACK_SKIP_PIXELS, sp);
        });
        g_dirty.clear();
    }
    memcpy(g_def_uniform, g_def_pending, sizeof g_def_uniform);
}

int level_number_now() {
    __try {
        return *reinterpret_cast<const int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

// Render thread, when a room program is about to be swapped in: a new level loads its data; changed weights upload.
void level_tick() {
    const int n = g_base ? level_number_now() : -1;
    if (n != g_level.number) {
        load_level(n, g_level);
        weigh_corners(g_level);
        upload_lattice(g_level);
        build_fog_volume(g_level);
        upload_fog(g_level);
        g_weights_dirty = false;
        ++g_params_gen;
        std::lock_guard<std::mutex> lock(g_def_mx);   // the snow marks for the game thread
        g_ground.level = n;
        g_ground.x0 = g_level.x0;
        g_ground.y0 = g_level.y0;
        g_ground.z0 = g_level.z0;
        g_ground.nx = g_level.nx;
        g_ground.ny = g_level.ny;
        g_ground.nz = g_level.nz;
        if (g_level.ok) g_ground.m = g_level.snow;
        else g_ground.m.clear();
    } else if (g_weights_dirty.exchange(false)) {
        weigh_corners(g_level);
        upload_lattice(g_level);
        ++g_params_gen;
    }
    upload_prints();
    upload_water();
    wave_frame();
}

void set_params(Swap& s) {
    const unsigned gen = g_params_gen;
    if (s.params_gen == gen) return;
    s.params_gen = gen;
    const Look& k = g_look[g_preset];
    const float r1[4] = {k.amp, k.vamp, k.flat_amp, 1.0f};
    const float r2[4] = {k.detail, k.cracks, k.relief, k.tint};
    const float r3[4] = {g_set.tess_min, g_set.tess_k, g_set.tess_max, static_cast<float>(g_view)};
    const float sh[4] = {k.strata, k.ridge, k.warp, 0.0f};
    if (s.rock[0] >= 0) g.ProgramUniform4fv(s.q, s.rock[0], 1, r1);
    if (s.rock[1] >= 0) g.ProgramUniform4fv(s.q, s.rock[1], 1, r2);
    if (s.rock[2] >= 0) g.ProgramUniform4fv(s.q, s.rock[2], 1, r3);
    if (s.rock[3] >= 0) g.ProgramUniform4fv(s.q, s.rock[3], 1, sh);
    float lc[256];
    for (int i = 0; i < 256; ++i) lc[i] = g_level.layer_cls[i];
    if (s.rock[4] >= 0) g.ProgramUniform4fv(s.q, s.rock[4], 64, lc);
    float cl[32];
    for (int c = 0; c < 8; ++c) {
        const bool per = g_per_texture;
        cl[c * 4 + 0] = per ? g_cls[c].detail : 1.0f;
        cl[c * 4 + 1] = per ? g_cls[c].cracks : 1.0f;
        cl[c * 4 + 2] = per ? g_cls[c].relief : 1.0f;
        cl[c * 4 + 3] = per ? g_cls[c].tint : 1.0f;
    }
    if (s.rock[5] >= 0) g.ProgramUniform4fv(s.q, s.rock[5], 8, cl);
    const float lo[4] = {static_cast<float>(g_level.x0), static_cast<float>(g_level.y0), static_cast<float>(g_level.z0),
                         g_level.ok && !g_level.weight.empty() ? 1.0f : 0.0f};
    if (s.rock[6] >= 0) g.ProgramUniform4fv(s.q, s.rock[6], 1, lo);
    const GLint unit = kLatUnit;
    if (s.rock[7] >= 0) g.ProgramUniform1iv(s.q, s.rock[7], 1, &unit);
    if (s.rock[9] >= 0) g.ProgramUniform4fv(s.q, s.rock[9], 2, kGrassClass);
    const GLint su = kSnowLatUnit, du = kSnowDefUnit;
    if (s.rock[12] >= 0) g.ProgramUniform1iv(s.q, s.rock[12], 1, &su);
    if (s.rock[13] >= 0) g.ProgramUniform1iv(s.q, s.rock[13], 1, &du);
}

// Every bind: the snow (the footprint map moves with Lara), then the blades' density, height, wind and clock.
void set_grass(Swap& s) {
    const Snow& w = g_snow;
    const float s1[4] = {w.depth, w.prints, w.rim, w.drift};
    const float s2[4] = {w.ragged, w.tread, w.sand, static_cast<float>(g_level.snow_layer)};
    const float s3[4] = {w.shade, w.slant, w.ao, w.packed};
    const float s4[4] = {w.sparkle, w.glints, static_cast<float>(g_level.sand_layer),
                         w.depth > 0.0f || w.sand > 0.0f ? 1.0f : 0.0f};
    if (s.rock[10] >= 0) g.ProgramUniform4fv(s.q, s.rock[10], 1, s1);
    if (s.rock[14] >= 0) g.ProgramUniform4fv(s.q, s.rock[14], 1, s2);
    if (s.rock[15] >= 0) g.ProgramUniform4fv(s.q, s.rock[15], 1, s3);
    if (s.rock[16] >= 0) g.ProgramUniform4fv(s.q, s.rock[16], 1, s4);
    if (s.rock[11] >= 0) g.ProgramUniform4fv(s.q, s.rock[11], 1, g_def_uniform);
    if (!s.grass || s.rock[8] < 0) return;
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    if (!g_t0.QuadPart) g_t0 = t;
    const float sec = static_cast<float>(static_cast<double>(t.QuadPart - g_t0.QuadPart) / f.QuadPart);
    const float gv[4] = {g_grass.density, g_grass.height, g_grass.wind, fmodf(sec, 3600.0f)};
    g.ProgramUniform4fv(s.q, s.rock[8], 1, gv);
}

// The cold fog: on in a level that has it while the game is in the level (not in the inventory ring, whose items are
// drawn by the same programs), its colour there. Set every glUseProgram (tick).
bool g_fog_on = false;
float g_fog_rgb[3] = {0.6f, 0.7f, 0.84f};

// How the air moves (kFog): its clock; gusts from outside now and then (one every 6 to 18 s, rising and dying away
// over 2.5 to 6 s, of random strength); how far the gusts carried each of the flow map's two copies since it was last
// put back (its phase came round), so the clumps settle when a gust dies down; and Lara: where she is (her middle),
// how much and which way she moves (rising in a quarter of a second, settling over about a second after she stops).
struct FogAir {
    double t = 0;
    double gust_start = 6.0, gust_len = 4.0, gust_peak = 0.8;
    float gust = 0;
    double carried[2] = {};
    float lara[3] = {}, move = 0, dir[3] = {0, 0, 1}, last[3] = {};
    bool have = false;
    uint32_t rng = 0x9E3779B9u;
};
FogAir g_air;
float air_rand() {
    g_air.rng = g_air.rng * 1664525u + 1013904223u;
    return static_cast<float>(g_air.rng >> 8) / 16777216.0f;
}
double fog_seconds() {
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    if (!g_t0.QuadPart) g_t0 = t;
    return static_cast<double>(t.QuadPart - g_t0.QuadPart) / f.QuadPart;
}
void air_tick() {
    FogAir& a = g_air;
    const double now = fog_seconds();
    double dt = now - a.t;
    if (dt < 0.005) return;
    a.t = now;
    if (dt > 0.1) dt = 0.1;   // (after a pause: no jump)
    if (now > a.gust_start + a.gust_len) {
        a.gust_start = now + 6.0 + 12.0 * air_rand();
        a.gust_len = 2.5 + 3.5 * air_rand();
        a.gust_peak = 0.45 + 0.55 * air_rand();
    }
    const double u = (now - a.gust_start) / a.gust_len;
    const double sn = sin(3.14159265 * u);
    a.gust = u > 0.0 && u < 1.0 ? static_cast<float>(a.gust_peak * sn * sn) : 0.0f;
    for (int i = 0; i < 2; ++i) {   // (the shader's phases: fract(seconds / 8 + i / 2))
        const double ph = fmod(now / 8.0 + 0.5 * i, 1.0), was = fmod((now - dt) / 8.0 + 0.5 * i, 1.0);
        if (ph < was) a.carried[i] = 0.0;
        a.carried[i] += a.gust * dt;
    }
    const LaraNow l = lara_now();
    if (!l.ok) {
        a.have = false;
        return;
    }
    const float p[3] = {static_cast<float>(l.x), static_cast<float>(l.y) - 420.0f, static_cast<float>(l.z)};
    float target = 0.0f;
    if (a.have) {
        const float vx = static_cast<float>((p[0] - a.last[0]) / dt), vz = static_cast<float>((p[2] - a.last[2]) / dt);
        const float sp = sqrtf(vx * vx + vz * vz);
        if (sp < 20000.0f) {   // (not a jump to another place)
            target = sp / 600.0f > 1.0f ? 1.0f : sp / 600.0f;
            if (sp > 60.0f) {
                const float k = static_cast<float>(dt * 6.0 > 1.0 ? 1.0 : dt * 6.0);
                a.dir[0] += (vx / sp - a.dir[0]) * k;
                a.dir[2] += (vz / sp - a.dir[2]) * k;
                const float n = sqrtf(a.dir[0] * a.dir[0] + a.dir[2] * a.dir[2]);
                if (n > 1e-3f) { a.dir[0] /= n; a.dir[2] /= n; }
            }
        }
    }
    const float rate = static_cast<float>(target > a.move ? dt * 4.0 : dt * 1.0);
    a.move += (target - a.move) * (rate > 1.0f ? 1.0f : rate);
    memcpy(a.last, p, sizeof p);
    memcpy(a.lara, p, sizeof p);
    a.have = true;
}

// ------------------------------------------------------------------------------------------------ water, breath
// The water map: per cell of 1024 x 1024 units over the level, where the water's surface is (a water room's sector
// with a dry room above it: its ceiling), which of its sides meet the stone (foam), and for the cells around the water
// how far it is and its height (wet stone). From the rooms as they are in memory now (flipped rooms swap water in and
// out: the Cistern), on the game thread when they change; the render thread uploads it (unit kWaterUnit).
constexpr int kWaterUnit = 9;    // the water map
constexpr int kFleshUnit = 10;   // the flesh corners
struct WaterMap {
    int level = -1000;
    uint32_t sig = 0;
    int x0 = 0, z0 = 0, nx = 0, nz = 0;
    std::vector<float> px;   // RGBA: surface y, distance (cells), sides, water
    bool dirty = false;
    int cells = 0;
};
WaterMap g_water;
std::mutex g_water_mx;
float g_water_o[4] = {0, 0, 0, 0};   // what the shaders get (render thread, after the upload)
GLuint g_water_tex = 0;
// rings on the water (x, when, z, strength), the game thread adds them
float g_ripple[8][4] = {};
int g_ripple_next = 0;
std::mutex g_ripple_mx;
// Lara's breath: where the current one left her mouth, which way she faced, where her feet were, when it began
struct Breath { float mouth[3], fwd[3], feet; double start; bool on; };
Breath g_breath = {};
std::mutex g_breath_mx;

void add_ripple(float x, float z, float strength) {
    std::lock_guard<std::mutex> lock(g_ripple_mx);
    float* r = g_ripple[g_ripple_next];
    g_ripple_next = (g_ripple_next + 1) & 7;
    r[0] = x;
    r[1] = static_cast<float>(fmod(fog_seconds(), 20000.0));
    r[2] = z;
    r[3] = strength;
}

// The rooms as they are in memory: position, size, water flag (and their sectors: floor, room above, ceiling, 3 bytes
// each, into sec). The number of rooms, 0 when they cannot be read.
struct RoomSnap { int x, z, sx, sz, water; size_t sec; };
int snapshot_rooms(RoomSnap* out, int max_rooms, uint8_t* sec, size_t sec_max) {
    __try {
        uint8_t* rooms = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ROOMS_PTR);
        const int n = *reinterpret_cast<int16_t*>(g_base + tr1::RVA_ROOM_COUNT);
        if (!rooms || n <= 0 || n > max_rooms) return 0;
        size_t used = 0;
        for (int i = 0; i < n; ++i) {
            const uint8_t* r = rooms + static_cast<size_t>(i) * tr1::ROOM_SIZE;
            RoomSnap& o = out[i];
            o.x = *reinterpret_cast<const int32_t*>(r + tr1::ROOM_X);
            o.z = *reinterpret_cast<const int32_t*>(r + tr1::ROOM_Z);
            o.sx = *reinterpret_cast<const int16_t*>(r + tr1::ROOM_NX);
            o.sz = *reinterpret_cast<const int16_t*>(r + tr1::ROOM_NZ);
            o.water = *reinterpret_cast<const uint16_t*>(r + tr1::ROOM_FLAGS) & 1;
            o.sec = used;
            const uint8_t* s = *reinterpret_cast<uint8_t* const*>(r + tr1::ROOM_SECTORS);
            if (o.sx <= 0 || o.sz <= 0 || o.sx > 256 || o.sz > 256 || !s) { o.sx = o.sz = 0; continue; }
            const size_t k = static_cast<size_t>(o.sx) * o.sz;
            if (used + k * 4 > sec_max) return 0;
            for (size_t j = 0; j < k; ++j) {
                sec[used + j * 4] = s[j * tr1::SECTOR_STRIDE + tr1::SECTOR_FLOOR];
                sec[used + j * 4 + 1] = s[j * tr1::SECTOR_STRIDE + tr1::SECTOR_SKY];
                sec[used + j * 4 + 2] = s[j * tr1::SECTOR_STRIDE + tr1::SECTOR_CEILING];
                sec[used + j * 4 + 3] = s[j * tr1::SECTOR_STRIDE + tr1::SECTOR_PIT];
            }
            used += k * 4;
        }
        return n;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

void water_build(int level) {
    static std::vector<RoomSnap> rs(1024);
    static std::vector<uint8_t> secs(4u << 20);
    const int n = snapshot_rooms(rs.data(), 1024, secs.data(), secs.size());
    if (n <= 0) return;
    uint32_t sig = 2166136261u;
    int minx = INT_MAX, minz = INT_MAX, maxx = INT_MIN, maxz = INT_MIN;
    for (int i = 0; i < n; ++i) {
        const RoomSnap& r = rs[i];
        const int v[5] = {r.x, r.z, r.sx, r.sz, r.water};
        for (int k : v) sig = (sig ^ static_cast<uint32_t>(k)) * 16777619u;
        if (r.sx <= 0) continue;
        minx = min(minx, r.x); minz = min(minz, r.z);
        maxx = max(maxx, r.x + r.sx * 1024); maxz = max(maxz, r.z + r.sz * 1024);
    }
    if (level == g_water.level && sig == g_water.sig) return;
    if (minx >= maxx || minz >= maxz) return;
    {
        const int gx = (maxx - minx) / 1024 + 1, gz = (maxz - minz) / 1024 + 1;
        if (gx * gz > 1 << 20) return;
        const float kNone = 1e9f;
        std::vector<float> surf(static_cast<size_t>(gx) * gz, kNone), depth(static_cast<size_t>(gx) * gz, 2048.0f);
        for (int i = 0; i < n; ++i) {
            const RoomSnap& r = rs[i];
            if (!r.water || r.sx <= 0) continue;
            for (int ix = 0; ix < r.sx; ++ix)
                for (int iz = 0; iz < r.sz; ++iz) {
                    const uint8_t* s = &secs[r.sec + (static_cast<size_t>(iz) + static_cast<size_t>(ix) * r.sz) * 4];
                    if (static_cast<int8_t>(s[0]) == tr1::SECTOR_WALL) continue;
                    const int above = s[1];
                    if (above == 255 || above >= n || rs[above].water) continue;   // more water above: not the surface
                    const int cx = (r.x + ix * 1024 - minx) / 1024, cz = (r.z + iz * 1024 - minz) / 1024;
                    if (cx < 0 || cz < 0 || cx >= gx || cz >= gz) continue;
                    float& o = surf[static_cast<size_t>(cz) * gx + cx];
                    const float sy = static_cast<float>(static_cast<int8_t>(s[2]) * 256);
                    if (sy < o) {
                        o = sy;   // the water's depth there: to this room's floor (a way further down: deep)
                        depth[static_cast<size_t>(cz) * gx + cx] =
                            s[3] == 255 ? max(64.0f, static_cast<int8_t>(s[0]) * 256.0f - sy) : 2048.0f;
                    }
                }
        }
        std::vector<float> px(static_cast<size_t>(gx) * gz * 4, 0.0f);
        int cells = 0;
        for (int cz = 0; cz < gz; ++cz)
            for (int cx = 0; cx < gx; ++cx) {
                float* o = &px[(static_cast<size_t>(cz) * gx + cx) * 4];
                const float s = surf[static_cast<size_t>(cz) * gx + cx];
                if (s < kNone) {   // water: which sides meet the stone
                    ++cells;
                    int sides = 0;
                    const int d[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
                    for (int k = 0; k < 4; ++k) {
                        const int x = cx + d[k][0], z = cz + d[k][1];
                        const float t = x >= 0 && z >= 0 && x < gx && z < gz ? surf[static_cast<size_t>(z) * gx + x] : kNone;
                        if (t >= kNone || fabsf(t - s) > 64.0f) sides |= 1 << k;
                    }
                    o[0] = s; o[1] = 0; o[2] = static_cast<float>(sides);
                    o[3] = depth[static_cast<size_t>(cz) * gx + cx];   // (> 0: water, its depth)
                    continue;
                }
                float best = kNone;
                int dist = 9;
                for (int r = 1; r <= 2 && best >= kNone; ++r)
                    for (int z = cz - r; z <= cz + r; ++z)
                        for (int x = cx - r; x <= cx + r; ++x) {
                            if (x < 0 || z < 0 || x >= gx || z >= gz) continue;
                            const float t = surf[static_cast<size_t>(z) * gx + x];
                            if (t < best) { best = t; dist = r; }
                        }
                o[0] = best < kNone ? best : 0.0f; o[1] = static_cast<float>(dist); o[2] = 0; o[3] = 0;
            }
        std::lock_guard<std::mutex> lock(g_water_mx);
        g_water.level = level;
        g_water.sig = sig;
        g_water.x0 = minx; g_water.z0 = minz; g_water.nx = gx; g_water.nz = gz;
        g_water.px.swap(px);
        g_water.cells = cells;
        g_water.dirty = true;
    }
}

int water_status_now() {
    __try {
        return *reinterpret_cast<const int16_t*>(tr1::lara_info() + tr1::INFO_WATER_STATUS);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
// her mouth and the way her head faces, from the head's joint (mesh 14: its z axis faces forward, its -y is up); the
// joint is relative to her position (x, y, z)
bool read_head(float x, float y, float z, float mouth[3], float fwd[3]) {
    __try {
        const uint8_t* it = tr1::lara_item();
        if (!it) return false;
        const int32_t* m = reinterpret_cast<const int32_t*>(it + tr1::ITEM_JOINT_MATRICES + 14 * tr1::JOINT_STRIDE);
        const float k = 1.0f / 16384.0f;
        const float up[3] = {-m[1] * k, -m[5] * k, -m[9] * k};
        for (int a = 0; a < 3; ++a) fwd[a] = m[2 + 4 * a] * k;
        const float piv[3] = {x + static_cast<float>(m[3] >> 14), y + static_cast<float>(m[7] >> 14),
                              z + static_cast<float>(m[11] >> 14)};
        for (int a = 0; a < 3; ++a) mouth[a] = piv[a] + up[a] * 55.0f + fwd[a] * 42.0f;
        return fabsf(mouth[0] - x) < 1500.0f && fabsf(mouth[2] - z) < 1500.0f && (m[3] | m[7] | m[11]) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// Render thread: the changed water map to its texture.
constexpr GLenum GL_RGBA32F = 0x8814;
void upload_water() {
    std::unique_lock<std::mutex> lock(g_water_mx, std::try_to_lock);
    if (!lock.owns_lock() || !g_water.dirty) return;
    g_water.dirty = false;
    with_texture(kWaterUnit, GL_TEXTURE_2D, g_water_tex, [&] {
        g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(GL_RGBA32F), g_water.nx, g_water.nz, 0, GL_RGBA, GL_FLOAT,
                     g_water.px.data());
    });
    g_water_o[0] = static_cast<float>(g_water.x0);
    g_water_o[1] = static_cast<float>(g_water.z0);
    g_water_o[2] = g_water.cells ? static_cast<float>(g_water.nx) : 0.0f;
    g_water_o[3] = static_cast<float>(g_water.nz);
    log("rock: level %d: water map %d x %d, %d cells of water surface", g_water.level, g_water.nx, g_water.nz, g_water.cells);
}

// Game thread, every tick: the water map when the rooms changed; rings where Lara swims, climbs in or out, falls in;
// her breath in the cold.
void water_post() {
    static unsigned ticks = 0;
    static int ws_was = 0;
    static float swim_acc = 0;
    static int lx = 0, lz = 0;
    static bool have = false;
    if (!rock_mod.on || !g_base) return;
    const int level = level_number_now();
    if ((ticks++ % 15) == 0 || level != g_water.level) water_build(level);
    const LaraNow l = lara_now();
    if (!l.ok) { have = false; return; }
    const int ws = water_status_now();
    const float d = have ? hypotf(static_cast<float>(l.x - lx), static_cast<float>(l.z - lz)) : 0.0f;
    const float x = static_cast<float>(l.x), z = static_cast<float>(l.z);
    if (have && d < 400.0f) {
        if (ws_was == 0 && ws != 0) add_ripple(x, z, 2.4f);          // in: a splash
        else if (ws_was == 2 && ws == 0) add_ripple(x, z, 1.3f);     // out
        else if (ws_was == 2 && ws == 1) add_ripple(x, z, 1.5f);     // under
        else if (ws_was == 1 && ws == 2) add_ripple(x, z, 1.2f);     // up for air
        if (ws == 2) {   // swimming on the surface: rings all the while, more when she moves
            swim_acc += 1.0f / 30.0f;
            const float every = d > 4.0f ? 0.3f : 1.2f;
            if (swim_acc >= every) {
                swim_acc = 0;
                add_ripple(x, z, d > 4.0f ? 1.0f : 0.45f);
            }
        }
    }
    ws_was = ws;
    lx = l.x;
    lz = l.z;
    have = true;
    // the breath: her head's joint (mesh 14; its z axis faces forward, its -y is up)
    const Atmos* at = atmos_of(level);
    if (!at || !at->breath || g_fog.breath <= 0.0f || ws == 1) {
        std::lock_guard<std::mutex> lock(g_breath_mx);
        g_breath.on = false;
        return;
    }
    float mouth[3], fwd[3];
    if (!read_head(x, static_cast<float>(l.y), z, mouth, fwd)) return;
    const double now = fog_seconds();
    std::lock_guard<std::mutex> lock(g_breath_mx);
    const double every = d > 20.0f ? 1.6 : 2.9;
    if (!g_breath.on || now - g_breath.start > every) {
        memcpy(g_breath.mouth, mouth, sizeof mouth);
        memcpy(g_breath.fwd, fwd, sizeof fwd);
        g_breath.feet = static_cast<float>(l.y);
        g_breath.start = now;
        g_breath.on = true;
    }
}

void rock_post() {
    water_post();
    snow_post();
}

// ------------------------------------------------------------------------------------------------ the water's waves
// A height field around Lara (256 x 256 cells of 8 units, about 2 km... 2048 units across), solved with the discrete
// wave equation (each cell: half the sum of its four neighbours minus its value a step ago, damped), 60 steps a
// second, on the render thread when a water copy binds. Only cells of the water surface at her water's level take
// part; the others are walls the waves bounce off. Stirred by: her body, hands and feet where they move through the
// surface (each by its own speed), the splashes water_post records (falling in, climbing out, diving, coming up), and
// creatures swimming. The heights go to a texture (unit kWaveUnit) the surface shader takes its slope from.
constexpr int kWaveN = 256;
constexpr float kWaveCell = 8.0f;
constexpr int kWaveUnit = 8;
constexpr GLenum GL_R32F = 0x822E;
struct Waves {
    std::vector<float> h, prev, tmp;
    std::vector<float> depth, caus, up;   // the water's depth per cell; the light reaching the floor; what is uploaded
    std::vector<uint8_t> wet;
    int ox = INT_MIN, oz = 0;          // world x, z of cell (0, 0)
    float level = 0;                    // the water's surface (y) the grid lies on
    uint32_t water_sig = 0;            // the water map it was masked from
    double t = 0, acc = 0, ripple_t = 0;
    float joint[6][3] = {};            // body, hands, feet the step before
    bool joint_ok = false;
    bool on = false;
    int level_no = -1000;
};
Waves g_wv;
float g_wave_o[4] = {0, 0, kWaveCell, 0};
GLuint g_wave_tex = 0;

// the joint's place (mesh j of Lara's model; relative to her position)
bool read_joint(int j, float x, float y, float z, float out[3]) {
    __try {
        const uint8_t* it = tr1::lara_item();
        if (!it) return false;
        const int32_t* m = reinterpret_cast<const int32_t*>(it + tr1::ITEM_JOINT_MATRICES + j * tr1::JOINT_STRIDE);
        out[0] = x + static_cast<float>(m[3] >> 14);
        out[1] = y + static_cast<float>(m[7] >> 14);
        out[2] = z + static_cast<float>(m[11] >> 14);
        return (m[3] | m[7] | m[11]) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// a dip of `depth` units, `r` units across, at (x, z) (where it is water)
void wave_push(float x, float z, float r, float depth) {
    Waves& w = g_wv;
    const float cx = (x - w.ox) / kWaveCell, cz = (z - w.oz) / kWaveCell, rc = r / kWaveCell;
    const int x0 = max(1, static_cast<int>(cx - rc * 2)), x1 = min(kWaveN - 2, static_cast<int>(cx + rc * 2) + 1);
    const int z0 = max(1, static_cast<int>(cz - rc * 2)), z1 = min(kWaveN - 2, static_cast<int>(cz + rc * 2) + 1);
    for (int zz = z0; zz <= z1; ++zz)
        for (int xx = x0; xx <= x1; ++xx) {
            const size_t i = static_cast<size_t>(zz) * kWaveN + xx;
            if (!w.wet[i]) continue;
            const float dx = xx - cx, dz = zz - cz;
            w.h[i] -= depth * expf(-(dx * dx + dz * dz) / (rc * rc + 0.25f));
        }
}

// which cells are water at the grid's level (from the water map)
void wave_mask() {
    Waves& w = g_wv;
    std::lock_guard<std::mutex> lock(g_water_mx);
    w.water_sig = g_water.sig;
    for (int zz = 0; zz < kWaveN; ++zz)
        for (int xx = 0; xx < kWaveN; ++xx) {
            const int cx = static_cast<int>(floorf((w.ox + (xx + 0.5f) * kWaveCell - g_water.x0) / 1024.0f));
            const int cz = static_cast<int>(floorf((w.oz + (zz + 0.5f) * kWaveCell - g_water.z0) / 1024.0f));
            bool wet = false;
            float d = 0.0f;
            if (cx >= 0 && cz >= 0 && cx < g_water.nx && cz < g_water.nz && !g_water.px.empty()) {
                const float* p = &g_water.px[(static_cast<size_t>(cz) * g_water.nx + cx) * 4];
                wet = p[3] > 0.5f && fabsf(p[0] - w.level) < 64.0f;
                d = p[3];
            }
            const bool edge = xx == 0 || zz == 0 || xx == kWaveN - 1 || zz == kWaveN - 1;
            w.wet[static_cast<size_t>(zz) * kWaveN + xx] = wet && !edge;
            w.depth[static_cast<size_t>(zz) * kWaveN + xx] = min(d, 1600.0f);
        }
}

// moves the grid by whole cells so it stays around (x, z)
void wave_recentre(float x, float z) {
    Waves& w = g_wv;
    const int nox = static_cast<int>(floorf(x / kWaveCell)) * static_cast<int>(kWaveCell) - kWaveN / 2 * static_cast<int>(kWaveCell);
    const int noz = static_cast<int>(floorf(z / kWaveCell)) * static_cast<int>(kWaveCell) - kWaveN / 2 * static_cast<int>(kWaveCell);
    if (w.ox == INT_MIN) {
        std::fill(w.h.begin(), w.h.end(), 0.0f);
        std::fill(w.prev.begin(), w.prev.end(), 0.0f);
    } else {
        const int sx = (nox - w.ox) / static_cast<int>(kWaveCell), sz = (noz - w.oz) / static_cast<int>(kWaveCell);
        for (std::vector<float>* f : {&w.h, &w.prev}) {
            for (int zz = 0; zz < kWaveN; ++zz)
                for (int xx = 0; xx < kWaveN; ++xx) {
                    const int fx = xx + sx, fz = zz + sz;
                    w.tmp[static_cast<size_t>(zz) * kWaveN + xx] =
                        fx >= 0 && fz >= 0 && fx < kWaveN && fz < kWaveN ? (*f)[static_cast<size_t>(fz) * kWaveN + fx] : 0.0f;
                }
            f->swap(w.tmp);
        }
    }
    w.ox = nox;
    w.oz = noz;
    wave_mask();
}

// Render thread, at a water copy's bind: the steps due since the last frame, then the upload.
void wave_frame() {
    Waves& w = g_wv;
    if (w.h.empty()) {
        const size_t n = static_cast<size_t>(kWaveN) * kWaveN;
        w.h.assign(n, 0.0f); w.prev.assign(n, 0.0f); w.tmp.assign(n, 0.0f); w.wet.assign(n, 0);
        w.depth.assign(n, 0.0f); w.caus.assign(n, 1.0f); w.up.assign(n * 2, 0.0f);
    }
    const double now = fog_seconds();
    double dt = now - w.t;
    if (dt < 1.0 / 60.0) return;
    w.t = now;
    if (dt > 0.1) dt = 0.1;
    const LaraNow l = lara_now();
    const int level = g_level.number;
    if (!l.ok || g_fog.ripples <= 0.0f || level != w.level_no) {
        w.level_no = level;
        w.on = false;
        w.ox = INT_MIN;
        w.joint_ok = false;
        g_wave_o[3] = 0.0f;
        return;
    }
    // the water near her: her own cell's surface, or one next to it within reach of her feet
    float level_y = 0;
    bool close_by = false;
    {
        std::lock_guard<std::mutex> lock(g_water_mx);
        const int cx = static_cast<int>(floorf((l.x - g_water.x0) / 1024.0f)), cz = static_cast<int>(floorf((l.z - g_water.z0) / 1024.0f));
        if (cx >= 0 && cz >= 0 && cx < g_water.nx && cz < g_water.nz && !g_water.px.empty()) {
            const float* p = &g_water.px[(static_cast<size_t>(cz) * g_water.nx + cx) * 4];
            if (p[1] < 1.5f && fabsf(p[0] - l.y) < 1400.0f) { close_by = true; level_y = p[0]; }
        }
    }
    if (!close_by && !w.on) { g_wave_o[3] = 0.0f; return; }
    if (close_by && (!w.on || fabsf(level_y - w.level) > 32.0f)) {   // a new water: start still
        w.level = level_y;
        w.ox = INT_MIN;
        w.on = true;
        w.ripple_t = fmod(now, 20000.0);
    }
    const float half = kWaveN * kWaveCell * 0.5f;
    if (w.ox == INT_MIN || fabsf(l.x - (w.ox + half)) > half * 0.4f || fabsf(l.z - (w.oz + half)) > half * 0.4f)
        wave_recentre(static_cast<float>(l.x), static_cast<float>(l.z));
    else if (w.water_sig != g_water.sig)
        wave_mask();
    // the splashes since the last frame
    {
        std::lock_guard<std::mutex> lock(g_ripple_mx);
        for (const float* r : g_ripple)
            if (r[3] > 0.0f && r[1] > w.ripple_t && r[1] <= static_cast<float>(fmod(now, 20000.0))) {
                wave_push(r[0], r[2], 46.0f + 14.0f * r[3], 9.0f * r[3]);
            }
        w.ripple_t = static_cast<float>(fmod(now, 20000.0));
    }
    // body, hands and feet through the surface: a push as deep as they move
    static const int kJ[6] = {0, 10, 13, 3, 6, 14};   // hips, hands, feet, head
    float jp[6][3];
    bool ok = true;
    for (int i = 0; i < 6; ++i) ok = ok && read_joint(kJ[i], static_cast<float>(l.x), static_cast<float>(l.y), static_cast<float>(l.z), jp[i]);
    if (ok && w.joint_ok) {
        for (int i = 0; i < 6; ++i) {
            const float dy = jp[i][1] - w.level;   // > 0: below the surface
            if (fabsf(dy) > 90.0f) continue;
            const float vx = jp[i][0] - w.joint[i][0], vy = jp[i][1] - w.joint[i][1], vz = jp[i][2] - w.joint[i][2];
            const float move = sqrtf(vx * vx + vz * vz) + fabsf(vy) * 1.5f;
            if (move < 0.5f || move > 300.0f) continue;
            const float k = (1.0f - fabsf(dy) / 90.0f) * (i == 0 ? 0.5f : 1.0f);
            wave_push(jp[i][0], jp[i][2], i == 0 ? 40.0f : 18.0f, k * min(move, 60.0f) * 0.12f);
        }
    }
    if (ok) memcpy(w.joint, jp, sizeof jp);
    w.joint_ok = ok;
    // the steps (fixed, 60 a second)
    w.acc += dt;
    int steps = 0;
    while (w.acc >= 1.0 / 60.0 && steps < 6) {
        w.acc -= 1.0 / 60.0;
        ++steps;
        float* h = w.h.data();
        float* p = w.prev.data();
        const uint8_t* m = w.wet.data();
        for (int zz = 1; zz < kWaveN - 1; ++zz) {
            const size_t row = static_cast<size_t>(zz) * kWaveN;
            for (int xx = 1; xx < kWaveN - 1; ++xx) {
                const size_t i = row + xx;
                if (!m[i]) { p[i] = 0.0f; continue; }
                const float n = (h[i - 1] + h[i + 1] + h[i - kWaveN] + h[i + kWaveN]) * 0.5f - p[i];
                p[i] = n * 0.988f;   // (the new heights go into the old array; then the two swap)
            }
        }
        w.h.swap(w.prev);
    }
    if (!steps) return;
    // Caustics from these very waves (forward photon splatting, the idea behind Wallace's area-ratio caustics): each
    // cell's share of the light falling straight in is bent by the surface's slope there (refraction into water: the
    // ray leans by about (1 - 1 / 1.33) of the slope) and carried down to the floor, the water's depth below; where the
    // shares pile up the floor is brighter (the bright lines), where they spread it is darker. On still water every
    // cell gets its own share back: 1 everywhere, nothing shows.
    {
        float* cs = w.caus.data();
        std::fill(w.caus.begin(), w.caus.end(), 0.0f);
        const float* h = w.h.data();
        const uint8_t* m = w.wet.data();
        for (int zz = 1; zz < kWaveN - 1; ++zz)
            for (int xx = 1; xx < kWaveN - 1; ++xx) {
                const size_t i = static_cast<size_t>(zz) * kWaveN + xx;
                if (!m[i]) { cs[i] += 1.0f; continue; }
                const float gx = (h[i + 1] - h[i - 1]) * (0.5f / kWaveCell), gz = (h[i + kWaveN] - h[i - kWaveN]) * (0.5f / kWaveCell);
                const float k = 0.25f * w.depth[i] / kWaveCell;
                const float fx = xx + gx * k, fz = zz + gz * k;
                const int x0 = static_cast<int>(floorf(fx)), z0 = static_cast<int>(floorf(fz));
                if (x0 < 0 || z0 < 0 || x0 >= kWaveN - 1 || z0 >= kWaveN - 1) continue;
                const float ax = fx - x0, az = fz - z0;
                const size_t j = static_cast<size_t>(z0) * kWaveN + x0;
                cs[j] += (1 - ax) * (1 - az);
                cs[j + 1] += ax * (1 - az);
                cs[j + kWaveN] += (1 - ax) * az;
                cs[j + kWaveN + 1] += ax * az;
            }
        for (size_t i = 0; i < w.caus.size(); ++i) {
            w.up[i * 2] = w.h[i];
            w.up[i * 2 + 1] = cs[i];
        }
    }
    with_texture(kWaveUnit, GL_TEXTURE_2D, g_wave_tex, [&] {
        g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(0x8230 /*GL_RG32F*/), kWaveN, kWaveN, 0, GL_RG, GL_FLOAT, w.up.data());
    });
    g_wave_o[0] = static_cast<float>(w.ox);
    g_wave_o[1] = static_cast<float>(w.oz);
    g_wave_o[2] = kWaveCell;
    g_wave_o[3] = 1.0f;
}

void fog_tick() {
    const bool ring = game_polling(400) && game_poll_caller() == tr1::RVA_RING_POLL_RET;
    const Atmos* at = g_level.ok ? atmos_of(g_level.number) : nullptr;
    const bool on = rock_mod.on && at && !g_level.fog.empty() && !ring;
    if (on) memcpy(g_fog_rgb, at->rgb, sizeof g_fog_rgb);
    g_fog_on = on;
    if (on) air_tick();
}

// Every bind of a copy with the fog: its amounts, colour, how the air moves, and the volume.
// the specks' amount and brightness in this level (uIce z, w)
void speck_amounts(const Atmos* at, float* amount, float* bright) {
    const float k = at ? at->specks : 0.0f;
    *amount = (g_fog.ice < 1.0f ? g_fog.ice : 1.0f) * k;
    *bright = g_fog.ice > 1.0f ? g_fog.ice : 1.0f;
}
bool breath_now(float* b, float* bd) {
    std::lock_guard<std::mutex> lock(g_breath_mx);
    if (!g_breath.on) return false;
    b[0] = g_breath.mouth[0]; b[1] = g_breath.mouth[1]; b[2] = g_breath.mouth[2];
    b[3] = static_cast<float>(fog_seconds() - g_breath.start);
    bd[0] = g_breath.fwd[0]; bd[1] = g_breath.fwd[1]; bd[2] = g_breath.fwd[2];
    bd[3] = g_breath.feet;
    return true;
}

void set_fog(Swap& s) {
    const FogAir& w = g_air;
    const Atmos* at = atmos_of(g_level.number);
    const Atmos none = {{0.5f, 0.5f, 0.5f}, 0, 0, 0, 1, SP_NONE, 0, 0, {1, 1, 1}, false, 0};
    if (!at) at = &none;
    const float sec = static_cast<float>(fmod(w.t, 20000.0));   // (20000 s: a whole number of 8 s phases)
    auto put = [&](int i, const float* v, int n = 1) { if (s.fog[i] >= 0) g.ProgramUniform4fv(s.q, s.fog[i], n, v); };
    auto unit = [&](int i, GLint u) { if (s.fog[i] >= 0) g.ProgramUniform1iv(s.q, s.fog[i], 1, &u); };
    const float a[4] = {g_fog.haze * at->haze, g_fog.mist * at->mist, g_fog.wisps * at->wisps, g_fog_on ? 1.0f : 0.0f};
    const float b[4] = {g_fog_rgb[0], g_fog_rgb[1], g_fog_rgb[2], g_fog.light * at->light};
    const float c[4] = {sec, static_cast<float>(w.carried[0]), static_cast<float>(w.carried[1]), 2600.0f};
    const float d[4] = {w.lara[0], w.lara[1], w.lara[2], w.have ? w.move : 0.0f};
    const float e[4] = {w.dir[0], 0.0f, w.dir[2], w.gust};
    const float o[4] = {static_cast<float>(g_level.x0), static_cast<float>(g_level.y0), static_cast<float>(g_level.z0),
                        g_level.ok && !g_level.fog.empty() ? 1.0f : 0.0f};
    const float n[4] = {static_cast<float>(g_level.nx), static_cast<float>(g_level.fny), static_cast<float>(g_level.nz),
                        0.0f};
    const float sh[4] = {at->shaft_rgb[0], at->shaft_rgb[1], at->shaft_rgb[2], g_fog.shafts * at->shafts};
    const float sf[4] = {0.7e-4f, 7000.0f, 0.0f, 0.0f};
    const float wa[4] = {g_fog.caustics, g_fog.ripples, g_fog.wet, sec};
    const float fl[4] = {g_fog.flesh * at->flesh, sec, 0.0f, 0.0f};
    put(0, a); put(1, b); put(2, c); put(3, o); put(4, n); put(7, d); put(8, e); put(9, sh); put(10, sf); put(11, wa);
    put(12, g_water_o); put(15, fl); put(22, g_wave_o);
    unit(5, kFogUnit); unit(6, kFogNoiseUnit); unit(13, kWaterUnit); unit(16, kFleshUnit); unit(21, 8);   // (kWaveUnit)
    if (s.fog[14] >= 0) {
        float rp[8][4];
        {
            std::lock_guard<std::mutex> lock(g_ripple_mx);
            memcpy(rp, g_ripple, sizeof rp);
        }
        g.ProgramUniform4fv(s.q, s.fog[14], 8, &rp[0][0]);
    }
    if (s.ice >= 0) {   // (x 0: the ordinary draw; the speck pass sets it to 1 for its own)
        float amount, bright;
        speck_amounts(at, &amount, &bright);
        const float ice[4] = {0.0f, sec, amount, bright};
        g.ProgramUniform4fv(s.q, s.ice, 1, ice);
        const float i2[4] = {static_cast<float>(at->speck), at->breath ? g_fog.breath : 0.0f, 0.0f, 0.0f};
        const float* rgb = kSpeckRgb[at->speck < 0 || at->speck > 5 ? 0 : at->speck];
        const float ic[4] = {rgb[0], rgb[1], rgb[2], 0.0f};
        put(17, i2); put(18, ic);
        float br[4] = {0, 0, 0, -1}, bd[4] = {0, 0, 1, 0};
        breath_now(br, bd);
        put(19, br); put(20, bd);
    }
    s.fog_blend = 0.0f;
}

// Every draw of a copy with the fog: how the game blends it. The game's fog line assumes premultiplied colour (its own
// fog colour is black in the dark levels, where that does not matter); light added on top (light shafts, glows,
// waterfalls) only fades in the cold fog, it gets none of its light, or each layer would glow.
constexpr GLenum GL_BLEND = 0x0BE2, GL_BLEND_DST_RGB = 0x80C8, GL_BLEND_SRC_RGB = 0x80C9;
constexpr GLint GL_ONE_ = 1, GL_SRC_COLOR_ = 0x0300, GL_DST_COLOR_ = 0x0306;
void fog_blend(Swap& s) {
    if (s.fog[4] < 0 || !g_fog_on) return;
    float m = 0.0f;
    if (g.IsEnabled(GL_BLEND)) {
        GLint src = 0, dst = 0;
        g.GetIntegerv(GL_BLEND_SRC_RGB, &src);
        g.GetIntegerv(GL_BLEND_DST_RGB, &dst);
        if (dst == GL_ONE_) m = 2.0f;
        else if (src == GL_DST_COLOR_ || dst == GL_SRC_COLOR_) m = 3.0f;
    }
    if (m == s.fog_blend) return;
    s.fog_blend = m;
    const float n[4] = {static_cast<float>(g_level.nx), static_cast<float>(g_level.fny), static_cast<float>(g_level.nz), m};
    g.ProgramUniform4fv(s.q, s.fog[4], 1, n);
}

int mapped(const Swap& s, GLint loc) {
    return loc >= 0 && static_cast<size_t>(loc) < s.map.size() ? s.map[static_cast<size_t>(loc)] : -1;
}

void log_preset(const char* why) {
    const Look& k = g_look[g_preset];
    log("rock: %s preset %d, %s: amp %.0f vamp %.0f flat_amp %.0f strata %.2f ridge %.2f warp %.2f detail %.2f "
        "cracks %.2f relief %.2f tint %.2f", why, g_preset, kPresetName[g_preset], k.amp, k.vamp, k.flat_amp, k.strata,
        k.ridge, k.warp, k.detail, k.cracks, k.relief, k.tint);
}

// Render thread, every glUseProgram: the switch (its copies take the game's uniform values again after being off) and
// the statistics line every 10 s.
bool g_was_on = false;
void tick() {
    const bool on = rock_mod.on;
    if (on && !g_was_on)
        for (auto& kv : g_swaps) kv.second.sync = true;   // the game kept setting its own while off
    g_was_on = on;
    unsigned long long now = GetTickCount64();
    if (g_stat_t == 0) g_stat_t = now;
    if (now - g_stat_t >= 10000) {
        if (g_stat_binds || g_stat_patches || g_stat_other)
            log("rock: last 10 s: %u swapped binds, %u tessellated draws, %u other draws with the game's program, %u crystal "
                "passes",
                g_stat_binds, g_stat_patches, g_stat_other, g_stat_ice);
        g_stat_binds = g_stat_patches = g_stat_other = g_stat_ice = 0;
        g_stat_t = now;
    }
}

// Room copies ahead of time. The driver compiles a new room copy (the cold fog in it) in the background but finishes
// it only when asked for its link status, which held the game about 0.5 s per copy at the start of the level (once
// per new shader: the next start takes it from the driver's cache). So at the first program use (the title screens)
// every room program there is gets its copy started, and the copies are finished there, a few each 100 ms, while
// nothing is played yet.
bool g_ahead = false;
void ahead_start() {
    g_ahead = true;
    int n = 0, nf = 0, progs = 0;
    std::vector<GLuint> game;   // the game's programs (first all of them: the copies made below are programs too)
    for (GLuint p = 1; p < 4096; ++p)
        if (g.IsProgram(p)) game.push_back(p);
    for (GLuint p : game) {
        ++progs;
        Swap& s = g_swaps[p];
        if (s.checked) continue;
        s.checked = true;
        if (build(p, s)) {
            ++n;
        } else if (!s.fog_tried) {   // the air's and the water's copies of the others
            s.fog_tried = true;
            nf += build_fog_copy(p, s);
        }
    }
    log("rock: %d programs; %d room copies and %d others started ahead", progs, n, nf);
}
void ahead_finish(GLuint now_bound) {
    static ULONGLONG last = 0;
    const ULONGLONG t = GetTickCount64();
    if (t - last < 100) return;
    last = t;
    for (auto& kv : g_swaps) {
        Swap& s = kv.second;
        if (kv.first == now_bound || !s.pending || !build_done(s)) continue;
        LARGE_INTEGER t0, t1, fq;
        QueryPerformanceCounter(&t0);
        if (finish_build(kv.first, s) && s.tess) g.PatchParameteri(GL_PATCH_VERTICES, 3);
        QueryPerformanceCounter(&t1);
        QueryPerformanceFrequency(&fq);
        log("rock: program %u: its %s copy finished ahead (%.0f ms)", kv.first, s.tess ? "room" : "air / water",
            1000.0 * (t1.QuadPart - t0.QuadPart) / fq.QuadPart);
        return;   // one each time
    }
}

// ------------------------------------------------------------------------------------------------ hooks
void RK_API hk_use_program(GLuint p) {
    g_game_prog = p;
    g_cur = nullptr;
    tick();
    if (p && rock_mod.on && gl_ready()) {
        fog_tick();
        if (!g_ahead) ahead_start();
        ahead_finish(p);
        Swap& s = g_swaps[p];
        LARGE_INTEGER t0, t1, fq;
        if (!s.checked) {
            s.checked = true;
            QueryPerformanceCounter(&t0);
            build(p, s);   // starts the copy's compile; the game's program draws until it is done
            QueryPerformanceCounter(&t1);
            QueryPerformanceFrequency(&fq);
            const double ms = 1000.0 * (t1.QuadPart - t0.QuadPart) / fq.QuadPart;
            if (ms > 30.0) log("rock: program %u: starting its copy held the game %.0f ms", p, ms);
        }
        if (!s.q && !s.pending && !s.fog_tried && g_fog_on) {   // not a room program: a cold-fog copy, if it draws the world
            s.fog_tried = true;
            QueryPerformanceCounter(&t0);
            build_fog_copy(p, s);
            QueryPerformanceCounter(&t1);
            QueryPerformanceFrequency(&fq);
            const double ms = 1000.0 * (t1.QuadPart - t0.QuadPart) / fq.QuadPart;
            if (ms > 30.0) log("rock: program %u: starting its cold-fog copy held the game %.0f ms", p, ms);
        }
        if (s.pending && build_done(s)) {
            QueryPerformanceCounter(&t0);
            if (finish_build(p, s) && s.tess) g.PatchParameteri(GL_PATCH_VERTICES, 3);
            QueryPerformanceCounter(&t1);
            QueryPerformanceFrequency(&fq);
            const double ms = 1000.0 * (t1.QuadPart - t0.QuadPart) / fq.QuadPart;
            if (ms > 30.0) log("rock: program %u: finishing its copy held the game %.0f ms", p, ms);
        }
        if (s.q && !s.tess && !g_fog_on) s.sync = true;   // the game's own draws while the fog is off: take its values again
        if (s.q && (s.tess || g_fog_on)) {
            level_tick();
            g.UseProgram(s.q);
            if (s.sync) {
                copy_uniforms(p, s);
                s.sync = false;
            }
            if (s.tess) {
                set_params(s);
                set_grass(s);
            }
            set_fog(s);
            g_cur = &s;
            ++g_stat_binds;
            return;
        }
    }
    g.UseProgram(p);
}

void RK_API hk_delete_program(GLuint p) {
    auto it = g_swaps.find(p);
    if (it != g_swaps.end()) {
        if (g_cur == &it->second) g_cur = nullptr;
        if (it->second.q) g.DeleteProgram(it->second.q);
        if (it->second.pending) {   // never finished: its shaders and program go
            for (GLuint& x : it->second.sh)
                if (x) { g.DetachShader(it->second.pending, x); g.DeleteShader(x); x = 0; }
            g.DeleteProgram(it->second.pending);
        }
        g_swaps.erase(it);
    }
    g.DeleteProgram(p);
}

void RK_API hk_uniform4fv(GLint loc, GLsizei n, const GLfloat* v) {
    if (g_cur) {
        g.ProgramUniform4fv(g_game_prog, loc, n, v);
        int l = mapped(*g_cur, loc);
        if (l >= 0) g.Uniform4fv(l, n, v);
        return;
    }
    g.Uniform4fv(loc, n, v);
}

void RK_API hk_uniform1iv(GLint loc, GLsizei n, const GLint* v) {
    if (g_cur) {
        g.ProgramUniform1iv(g_game_prog, loc, n, v);
        int l = mapped(*g_cur, loc);
        if (l >= 0) g.Uniform1iv(l, n, v);
        return;
    }
    g.Uniform1iv(loc, n, v);
}

void RK_API hk_uniform_matrix4fv(GLint loc, GLsizei n, GLboolean tr, const GLfloat* v) {
    if (g_cur) {
        g.ProgramUniformMatrix4fv(g_game_prog, loc, n, tr, v);
        int l = mapped(*g_cur, loc);
        if (l >= 0) g.UniformMatrix4fv(l, n, tr, v);
        return;
    }
    g.UniformMatrix4fv(loc, n, tr, v);
}

// The crystal pass: the same room draw again with uIce.x 1 (only floors near the eye get through the tessellation
// control; the geometry shader makes the crystals), their light added (one, one), no depth written, faces not culled
// (the sprites face the eye either way); the game's state put back after.
constexpr GLenum GL_CULL_FACE = 0x0B44, GL_DEPTH_WRITEMASK = 0x0B72, GL_BLEND_SRC_ALPHA = 0x80CB,
                 GL_BLEND_DST_ALPHA = 0x80CA;
void ice_pass(Swap& s, GLsizei count, GLenum type, const void* idx) {
    if (s.ice < 0 || !g_fog_on || g.IsEnabled(GL_BLEND)) return;   // (opaque room draws only)
    float amount, bright;
    speck_amounts(atmos_of(g_level.number), &amount, &bright);
    bool breath;
    {
        std::lock_guard<std::mutex> lock(g_breath_mx);
        breath = g_breath.on;
    }
    if (amount <= 0.0f && !breath) return;
    GLint src = 0, dst = 0, srca = 0, dsta = 0;
    g.GetIntegerv(GL_BLEND_SRC_RGB, &src);
    g.GetIntegerv(GL_BLEND_DST_RGB, &dst);
    g.GetIntegerv(GL_BLEND_SRC_ALPHA, &srca);
    g.GetIntegerv(GL_BLEND_DST_ALPHA, &dsta);
    GLboolean depth_write = 1;
    g.GetBooleanv(GL_DEPTH_WRITEMASK, &depth_write);
    const GLboolean cull = g.IsEnabled(GL_CULL_FACE);
    g.Enable(GL_BLEND);
    g.BlendFunc(1, 1);   // GL_ONE, GL_ONE
    g.DepthMask(0);
    if (cull) g.Disable(GL_CULL_FACE);
    const float sec = static_cast<float>(fmod(g_air.t, 20000.0));
    const float on[4] = {1.0f, sec, amount, bright}, off[4] = {0.0f, sec, amount, bright};
    g.ProgramUniform4fv(s.q, s.ice, 1, on);
    g.DrawElements(GL_PATCHES, count, type, idx);
    g.ProgramUniform4fv(s.q, s.ice, 1, off);
    if (cull) g.Enable(GL_CULL_FACE);
    g.DepthMask(depth_write);
    g.BlendFuncSeparate(static_cast<GLenum>(src), static_cast<GLenum>(dst), static_cast<GLenum>(srca),
                        static_cast<GLenum>(dsta));
    g.Disable(GL_BLEND);
    ++g_stat_ice;
}

// ------------------------------------------------------------------------------------------------ the scene copy
// For the water's screen-space reflections and refraction: the scene as drawn so far (colour and depth of the game's
// own framebuffer, the viewport's rectangle), copied into textures of our own at the first water surface of each
// frame (later surfaces in the same frame use it). The depth copy needs the game's depth format (a blit does not
// convert depth); it is read from the framebuffer. Units 6 and 7 hold the copies while the surface draws.
constexpr GLenum GL_FRAMEBUFFER_ = 0x8D40, GL_READ_FRAMEBUFFER_ = 0x8CA8, GL_DRAW_FRAMEBUFFER_ = 0x8CA9,
                 GL_DRAW_FRAMEBUFFER_BINDING_ = 0x8CA6, GL_READ_FRAMEBUFFER_BINDING_ = 0x8CAA,
                 GL_COLOR_ATTACHMENT0_ = 0x8CE0, GL_DEPTH_ATTACHMENT_ = 0x8D00, GL_DEPTH_STENCIL_ATTACHMENT_ = 0x821A,
                 GL_DEPTH_ = 0x1801, GL_BACK_ = 0x0405, GL_NONE_ = 0, GL_READ_BUFFER_ = 0x0C02,
                 GL_ATT_DEPTH_SIZE = 0x8216, GL_ATT_STENCIL_SIZE = 0x8217, GL_ATT_COMPONENT_TYPE = 0x8211,
                 GL_DEPTH24_STENCIL8_ = 0x88F0, GL_DEPTH32F_STENCIL8_ = 0x8CAD, GL_DEPTH_COMPONENT24_ = 0x81A6,
                 GL_DEPTH_COMPONENT32F_ = 0x8CAC, GL_DEPTH_COMPONENT16_ = 0x81A5, GL_DEPTH_STENCIL_ = 0x84F9,
                 GL_DEPTH_COMPONENT_ = 0x1902, GL_UNSIGNED_INT_24_8_ = 0x84FA, GL_FLOAT_32_24_8_REV_ = 0x8DAD,
                 GL_RGBA16F_ = 0x881A, GL_HALF_FLOAT_ = 0x140B, GL_VIEWPORT_ = 0x0BA2, GL_FRAMEBUFFER_COMPLETE_ = 0x8CD5,
                 GL_TEXTURE_BINDING_2D_ = 0x8069, GL_TEXTURE_COMPARE_MODE_ = 0x884C, GL_UNSIGNED_INT = 0x1405;
struct SceneCopy {
    GLuint fbo = 0, col = 0, dep = 0;
    int w = 0, h = 0;
    GLenum fmt = 0;
    double t = -1;
    bool ok = false, broken = false;
    GLint vp[4] = {};
};
SceneCopy g_sc;
bool scene_copy() {
    SceneCopy& c = g_sc;
    const double now = fog_seconds();
    if (now - c.t < 0.003 && now >= c.t) return c.ok;   // (this frame's)
    c.t = now;
    c.ok = false;
    if (!g_ssr_ok || c.broken) return false;
    while (g.GetError()) {}
    GLint vp[4] = {}, drawfb = 0, readfb = 0;
    g.GetIntegerv(GL_VIEWPORT_, vp);
    g.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING_, &drawfb);
    g.GetIntegerv(GL_READ_FRAMEBUFFER_BINDING_, &readfb);
    if (vp[2] < 16 || vp[3] < 16) return false;
    g.BindFramebuffer(GL_READ_FRAMEBUFFER_, static_cast<GLuint>(drawfb));
    GLint ds = 0, ss = 0, ct = 0, rb = 0;
    const GLenum att = drawfb ? GL_DEPTH_ATTACHMENT_ : GL_DEPTH_;
    g.GetFramebufferAttachmentParameteriv(GL_READ_FRAMEBUFFER_, att, GL_ATT_DEPTH_SIZE, &ds);
    g.GetFramebufferAttachmentParameteriv(GL_READ_FRAMEBUFFER_, att, GL_ATT_STENCIL_SIZE, &ss);
    g.GetFramebufferAttachmentParameteriv(GL_READ_FRAMEBUFFER_, att, GL_ATT_COMPONENT_TYPE, &ct);
    g.GetIntegerv(GL_READ_BUFFER_, &rb);
    const GLenum fmt = ds == 32 && ct == static_cast<GLint>(GL_FLOAT) ? (ss ? GL_DEPTH32F_STENCIL8_ : GL_DEPTH_COMPONENT32F_)
                     : ds == 24 ? (ss ? GL_DEPTH24_STENCIL8_ : GL_DEPTH_COMPONENT24_)
                     : ds == 16 ? GL_DEPTH_COMPONENT16_ : 0;
    auto restore = [&] {
        g.BindFramebuffer(GL_READ_FRAMEBUFFER_, static_cast<GLuint>(readfb));
        g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, static_cast<GLuint>(drawfb));
    };
    if (!fmt) {
        log("rock: water reflections off: the game's depth buffer is %d bits (stencil %d, type %X), not one a copy can take",
            ds, ss, ct);
        c.broken = true;
        restore();
        return false;
    }
    if (c.w != vp[2] || c.h != vp[3] || c.fmt != fmt || !c.fbo) {   // (re)made at the viewport's size
        GLint active = 0, bound = 0;
        g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
        g.ActiveTexture(GL_TEXTURE0 + 7);
        g.GetIntegerv(GL_TEXTURE_BINDING_2D_, &bound);
        GLint unpack = 0;
        g.GetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpack);
        if (unpack) g.BindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
        if (!c.col) g.GenTextures(1, &c.col);
        if (!c.dep) g.GenTextures(1, &c.dep);
        g.BindTexture(GL_TEXTURE_2D, c.col);
        g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(GL_RGBA16F_), vp[2], vp[3], 0, GL_RGBA, GL_HALF_FLOAT_, nullptr);
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_LINEAR));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_LINEAR));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        g.BindTexture(GL_TEXTURE_2D, c.dep);
        const bool st = fmt == GL_DEPTH24_STENCIL8_ || fmt == GL_DEPTH32F_STENCIL8_;
        const GLenum type = fmt == GL_DEPTH24_STENCIL8_ ? GL_UNSIGNED_INT_24_8_ : fmt == GL_DEPTH32F_STENCIL8_ ? GL_FLOAT_32_24_8_REV_
                          : fmt == GL_DEPTH_COMPONENT32F_ ? GL_FLOAT : GL_UNSIGNED_INT;
        g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(fmt), vp[2], vp[3], 0, st ? GL_DEPTH_STENCIL_ : GL_DEPTH_COMPONENT_, type,
                     nullptr);
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_NEAREST));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_NEAREST));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE_, 0);
        g.BindTexture(GL_TEXTURE_2D, static_cast<GLuint>(bound));
        if (unpack) g.BindBuffer(GL_PIXEL_UNPACK_BUFFER, static_cast<GLuint>(unpack));
        g.ActiveTexture(static_cast<GLenum>(active));
        if (!c.fbo) g.GenFramebuffers(1, &c.fbo);
        g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, c.fbo);
        g.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER_, GL_COLOR_ATTACHMENT0_, GL_TEXTURE_2D, c.col, 0);
        g.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER_, st ? GL_DEPTH_STENCIL_ATTACHMENT_ : GL_DEPTH_ATTACHMENT_, GL_TEXTURE_2D,
                               c.dep, 0);
        g.DrawBuffer(GL_COLOR_ATTACHMENT0_);
        const GLenum status = g.CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER_);
        c.w = vp[2];
        c.h = vp[3];
        c.fmt = fmt;
        log("rock: water reflections: scene copy %d x %d, depth format %X (%d bits, stencil %d), game framebuffer %d, %s",
            vp[2], vp[3], fmt, ds, ss, drawfb, status == GL_FRAMEBUFFER_COMPLETE_ ? "ready" : "NOT COMPLETE");
        if (status != GL_FRAMEBUFFER_COMPLETE_) {
            c.broken = true;
            restore();
            return false;
        }
    }
    g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, c.fbo);
    if (rb == GL_NONE_) g.ReadBuffer(drawfb ? GL_COLOR_ATTACHMENT0_ : GL_BACK_);
    g.BlitFramebuffer(vp[0], vp[1], vp[0] + vp[2], vp[1] + vp[3], 0, 0, vp[2], vp[3], 0x4000 /*colour*/, GL_NEAREST);
    g.BlitFramebuffer(vp[0], vp[1], vp[0] + vp[2], vp[1] + vp[3], 0, 0, vp[2], vp[3], 0x100 /*depth*/, GL_NEAREST);
    if (rb == GL_NONE_) g.ReadBuffer(GL_NONE_);
    restore();
    const GLenum e = g.GetError();
    if (e) {
        log("rock: water reflections off: copying the scene gave GL error %X", e);
        c.broken = true;
        return false;
    }
    memcpy(c.vp, vp, sizeof vp);
    c.ok = true;
    return true;
}

// The water surface's copy: the scene copy on units 6 and 7, blending one / one minus source alpha (the shader's
// alpha 0 adds light as the game's own does; alpha 1 is the whole water, reflected and refracted), then the game's
// state back.
void surface_draw(Swap& s, GLsizei count, GLenum type, const void* idx) {
    const bool ok = g_fog.reflect > 0.0f && scene_copy();
    GLint active = 0, b6 = 0, b7 = 0, src = 0, dst = 0, srca = 0, dsta = 0;
    const GLboolean blend = g.IsEnabled(GL_BLEND);
    g.GetIntegerv(GL_BLEND_SRC_RGB, &src);
    g.GetIntegerv(GL_BLEND_DST_RGB, &dst);
    g.GetIntegerv(GL_BLEND_SRC_ALPHA, &srca);
    g.GetIntegerv(GL_BLEND_DST_ALPHA, &dsta);
    if (ok) {
        g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
        g.ActiveTexture(GL_TEXTURE0 + 6);
        g.GetIntegerv(GL_TEXTURE_BINDING_2D_, &b6);
        g.BindTexture(GL_TEXTURE_2D, g_sc.col);
        g.ActiveTexture(GL_TEXTURE0 + 7);
        g.GetIntegerv(GL_TEXTURE_BINDING_2D_, &b7);
        g.BindTexture(GL_TEXTURE_2D, g_sc.dep);
        g.ActiveTexture(static_cast<GLenum>(active));
        const GLint u6 = 6, u7 = 7;
        if (s.fog[23] >= 0) g.ProgramUniform1iv(s.q, s.fog[23], 1, &u6);
        if (s.fog[24] >= 0) g.ProgramUniform1iv(s.q, s.fog[24], 1, &u7);
        const float sv[4] = {static_cast<float>(g_sc.vp[0]), static_cast<float>(g_sc.vp[1]), static_cast<float>(g_sc.vp[2]),
                             static_cast<float>(g_sc.vp[3])};
        if (s.fog[25] >= 0) g.ProgramUniform4fv(s.q, s.fog[25], 1, sv);
    }
    const float s2[4] = {ok ? 1.0f : 0.0f, g_fog.reflect, g_fog.reflect, 0.0f};
    if (s.fog[26] >= 0) g.ProgramUniform4fv(s.q, s.fog[26], 1, s2);
    g.Enable(GL_BLEND);
    g.BlendFuncSeparate(1, 0x0303, 1, 0x0303);   // one, one minus source alpha
    g.DrawElements(GL_TRIANGLES, count, type, idx);
    g.BlendFuncSeparate(static_cast<GLenum>(src), static_cast<GLenum>(dst), static_cast<GLenum>(srca), static_cast<GLenum>(dsta));
    if (!blend) g.Disable(GL_BLEND);
    if (ok) {
        g.ActiveTexture(GL_TEXTURE0 + 6);
        g.BindTexture(GL_TEXTURE_2D, static_cast<GLuint>(b6));
        g.ActiveTexture(GL_TEXTURE0 + 7);
        g.BindTexture(GL_TEXTURE_2D, static_cast<GLuint>(b7));
        g.ActiveTexture(static_cast<GLenum>(active));
    }
}

void RK_API hk_draw_elements(GLenum mode, GLsizei count, GLenum type, const void* idx) {
    if (g_cur) fog_blend(*g_cur);
    if (g_cur && g_cur->surface && g_fog_on && mode == GL_TRIANGLES) {
        surface_draw(*g_cur, count, type, idx);
        return;
    }
    if (g_cur && g_cur->tess) {   // (a cold-fog copy draws what the game asks, as it asks)
        if (mode == GL_TRIANGLES) {
            g.DrawElements(GL_PATCHES, count, type, idx);
            ++g_stat_patches;
            ice_pass(*g_cur, count, type, idx);
            return;
        }
        // not a triangle list: the game's own program draws it
        g.UseProgram(g_game_prog);
        g.DrawElements(mode, count, type, idx);
        g.UseProgram(g_cur->q);
        ++g_stat_other;
        return;
    }
    g.DrawElements(mode, count, type, idx);
}

template <typename T>
bool hook_slot(uint8_t* exe, uint32_t rva, T hook, T* orig, const char* name) {
    auto* slot = reinterpret_cast<T*>(exe + rva);
    if (!*slot) {
        log("rock: %s is not loaded yet", name);
        return false;
    }
    DWORD old = 0;
    if (!VirtualProtect(slot, sizeof(T), PAGE_READWRITE, &old)) {
        log("rock: %s: VirtualProtect failed (%lu)", name, GetLastError());
        return false;
    }
    *orig = *slot;
    *slot = hook;
    VirtualProtect(slot, sizeof(T), old, &old);
    return true;
}

float cfg_f(const wchar_t* key, float def, float lo, float hi, float scale) {
    float v = static_cast<float>(cfg_int(L"rock", key, static_cast<int>(def * scale + 0.5f))) / scale;
    return v < lo ? lo : (v > hi ? hi : v);
}

bool init() {
    if (!cfg_int(L"rock", L"enabled", 1)) return false;
    auto* exe = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(exe);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(exe + dos->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != EXE_TIMESTAMP || nt->OptionalHeader.SizeOfImage != EXE_IMAGE_SIZE) {
        log("rock: tomb123.exe is not the supported build (time stamp %08lX, size %lX); Rough Rock off",
            nt->FileHeader.TimeDateStamp, nt->OptionalHeader.SizeOfImage);
        return false;
    }
    Look& c = g_look[0];   // "custom": trr.ini, defaults = the owner's tuning
    c.amp = cfg_f(L"amp", c.amp, 0.0f, 300.0f, 1.0f);
    c.vamp = cfg_f(L"vamp", c.vamp, 0.0f, 200.0f, 1.0f);
    c.flat_amp = cfg_f(L"flat_amp", c.flat_amp, 0.0f, 200.0f, 1.0f);
    c.strata = cfg_f(L"strata", c.strata, 0.0f, 3.0f, 100.0f);
    c.ridge = cfg_f(L"ridge", c.ridge, 0.0f, 3.0f, 100.0f);
    c.warp = cfg_f(L"warp", c.warp, 0.0f, 3.0f, 100.0f);
    c.detail = cfg_f(L"detail", c.detail, 0.0f, 3.0f, 100.0f);
    c.cracks = cfg_f(L"cracks", c.cracks, 0.0f, 3.0f, 100.0f);
    c.relief = cfg_f(L"relief", c.relief, 0.0f, 3.0f, 100.0f);
    c.tint = cfg_f(L"tint", c.tint, 0.0f, 3.0f, 100.0f);
    g_grass.density = cfg_f(L"grass", 1.0f, 0.0f, 2.0f, 100.0f);
    g_grass.height = cfg_f(L"grass_length", 1.0f, 0.0f, 2.0f, 100.0f);
    g_grass.wind = cfg_f(L"grass_wind", 1.0f, 0.0f, 3.0f, 100.0f);
    for (const SnowKey& k : kSnowKeys) g_snow.*k.field = cfg_f(k.key, g_snow.*k.field, k.lo, k.hi, k.scale);
    for (const FogKey& k : kFogKeys) g_fog.*k.field = cfg_f(k.key, g_fog.*k.field, k.lo, k.hi, 100.0f);
    g_preset = cfg_int(L"rock", L"preset", 0);
    if (g_preset < 0 || g_preset >= PRESETS) g_preset = 0;
    g_set.tess_min = cfg_f(L"tess_min", 14.0f, 4.0f, 512.0f, 1.0f);
    g_set.tess_k = cfg_f(L"tess_dist", 0.02f, 0.001f, 0.5f, 1000.0f);
    g_set.tess_max = cfg_f(L"tess_max", 64.0f, 1.0f, 64.0f, 1.0f);
    g_set.cw = cfg_int(L"rock", L"cw", 0) != 0;
    g_per_texture = cfg_int(L"rock", L"per_texture", 1) != 0;
    for (int ci = 0; ci < 8; ++ci) {   // class_<letter>=shape,bumps,cracks,shade,colour (percent)
        wchar_t key[16], val[64];
        swprintf_s(key, L"class_%c", rocktex::kClassLetters[ci]);
        cfg_str(L"rock", key, L"", val, 64);
        int v[5];
        if (swscanf_s(val, L"%d,%d,%d,%d,%d", &v[0], &v[1], &v[2], &v[3], &v[4]) == 5)
            g_cls[ci] = {v[0] / 100.0f, v[1] / 100.0f, v[2] / 100.0f, v[3] / 100.0f, v[4] / 100.0f};
    }
    // in the TRR set (Customize; the menu saves default_on), start_on from the first sample build still counts
    rock_mod.on = cfg_int(L"rock", L"default_on", cfg_int(L"rock", L"start_on", 1)) != 0;
    bool ok = hook_slot(exe, EXE_GL_USEPROGRAM, &hk_use_program, &g.UseProgram, "glUseProgram") &&
              hook_slot(exe, EXE_GL_DELETEPROGRAM, &hk_delete_program, &g.DeleteProgram, "glDeleteProgram") &&
              hook_slot(exe, EXE_GL_UNIFORM4FV, &hk_uniform4fv, &g.Uniform4fv, "glUniform4fv") &&
              hook_slot(exe, EXE_GL_UNIFORM1IV, &hk_uniform1iv, &g.Uniform1iv, "glUniform1iv") &&
              hook_slot(exe, EXE_GL_UNIFORMMATRIX4FV, &hk_uniform_matrix4fv, &g.UniformMatrix4fv, "glUniformMatrix4fv") &&
              hook_slot(exe, EXE_IAT_DRAWELEMENTS, &hk_draw_elements, &g.DrawElements, "glDrawElements");
    if (!ok) {
        log("rock: hooks incomplete; Rough Rock off");
        return false;   // (a partly hooked table only passes calls through: g_cur never gets set without glUseProgram)
    }
    log("rock: hooks in place (%s, per texture %s)", rock_mod.on ? "on" : "off", g_per_texture ? "on" : "off");
    log_preset("starting with");
    return true;
}

// ------------------------------------------------------------------------------------------------ the panel's rows
enum { ROW_ON, ROW_LOOK, ROW_PER_TEXTURE, ROW_VIEW, ROW_FIRST_VALUE };
struct ValueRow {
    const wchar_t* name;
    const wchar_t* group;
    const wchar_t* desc;
    float Look::*field;   // a value of the look shown, or
    float max, step;
    bool units;           // game units (else a factor)
    float* global;        // a setting of its own (not part of the looks)
};
const ValueRow kValues[] = {
    {L"Walls", L"SHAPE", L"How far walls go in and out, in game units (a block is 1024, Lara is about 760 tall).",
     &Look::amp, 200, 4, true},
    {L"Floors and ceilings", nullptr,
     L"Rise and fall in the middle of floors and ceilings (none at their edges). Lara walks on the flat floor, so a "
     L"lot of it can hide her feet or lift them.", &Look::flat_amp, 200, 4, true},
    {L"Up and down", nullptr, L"A small rise and fall everywhere.", &Look::vamp, 60, 2, true},
    {L"Ledges", nullptr, L"Broken horizontal steps, like rock layers.", &Look::strata, 2, 0.1f, false},
    {L"Folds", nullptr, L"Sharp creases instead of round bulges.", &Look::ridge, 2, 0.1f, false},
    {L"Twist", nullptr, L"How much the shapes are bent so they never line up with the blocks.", &Look::warp, 2, 0.1f,
     false},
    {L"Bumps", L"SURFACE", L"Small bumps that show in the light.", &Look::detail, 3, 0.1f, false},
    {L"Cracks", nullptr, L"How deep and dark the cracks are.", &Look::cracks, 3, 0.1f, false},
    {L"Light and shade", nullptr, L"How strongly the bumps catch the light and shade the hollows.", &Look::relief, 2,
     0.05f, false},
    {L"Colour and moss", nullptr, L"Patches of colour and moss, different at every spot.", &Look::tint, 3, 0.1f, false},
    {L"Grass and leaves", L"PLANTS",
     L"Real blades where plant, grass and mossy textures are green: grass standing on floors, leaves hanging from "
     L"walls, coloured like the texture under them. 0 = none.", nullptr, 2, 0.1f, false, &g_grass.density},
    {L"Blade length", nullptr, L"How long the grass and leaves grow.", nullptr, 2, 0.1f, false, &g_grass.height},
    {L"Wind", nullptr, L"How much they sway.", nullptr, 3, 0.1f, false, &g_grass.wind},
    {L"Snow depth", L"SNOW",
     L"Deep snow on snow floors, in game units (180 is about shin-deep on Lara). She wades through it. 0 = none.",
     nullptr, 300, 10, true, &g_snow.depth},
    {L"Wading", nullptr,
     L"How deep she digs a trench through the snow, pushing it up ahead and to the sides (wolves too). 0 = off: "
     L"footprints only.", nullptr, 1, 0.05f, false, &g_snow.wade},
    {L"Refill (seconds)", nullptr,
     L"The trench and the prints fill in again over this many seconds. 0 = they stay while you are in the level.",
     nullptr, 30, 1, true, &g_snow.refill},
    {L"Drifts", nullptr, L"Soft rises and dips, as if the wind had piled the snow. On sand: the ripples.", nullptr, 2,
     0.05f, false, &g_snow.drift},
    {L"Footprints", nullptr, L"How deep a print presses: to the floor at 1.", nullptr, 1, 0.05f, false, &g_snow.prints},
    {L"Pushed-up snow", nullptr, L"How high the snow piles up around the prints and the trench.", nullptr, 1.5f, 0.05f,
     false, &g_snow.rim},
    {L"Ragged edges", nullptr,
     L"Broken, lumpy edges and every print a little different, instead of smooth ovals.", nullptr, 1.5f, 0.05f,
     false, &g_snow.ragged},
    {L"Boot tread", nullptr, L"The sole's pattern at the bottom of a print (seen up close).", nullptr, 1, 0.05f, false,
     &g_snow.tread},
    {L"Dragged feet", nullptr, L"A furrow from one print to the next, as when the feet drag through deep snow.",
     nullptr, 1, 0.05f, false, &g_snow.drag},
    {L"Print size", nullptr, L"The size of the boot prints (1 is about 26 cm).", nullptr, 1.6f, 0.05f, false,
     &g_snow.size},
    {L"Sand depth", nullptr, L"A thin layer on sand floors that takes prints (no trench), in game units. 0 = none.",
     nullptr, 120, 2, true, &g_snow.sand},
    {L"Light and shade", L"SNOW LIGHT",
     L"How much the trench, the prints and the piles shade in the light. Low keeps the snow soft and bright.", nullptr,
     3, 0.05f, false, &g_snow.shade},
    {L"Low light", nullptr, L"The light comes more from the side, so the prints and piles cast small shadows.",
     nullptr, 1, 0.05f, false, &g_snow.slant},
    {L"Hollows", nullptr, L"How much the bottom of the trench and the prints darken.", nullptr, 2, 0.05f, false,
     &g_snow.ao},
    {L"Packed snow", nullptr, L"Pressed snow a little bluish with a soft sheen; pressed sand darker.", nullptr, 2,
     0.05f, false, &g_snow.packed},
    {L"Sparkle", nullptr, L"How bright the few glinting snow crystals are.", nullptr, 2, 0.05f, false, &g_snow.sparkle},
    {L"Glints", nullptr, L"How many of the crystals can glint.", nullptr, 1, 0.05f, false, &g_snow.glints},
    {L"Haze", L"AIR",
     L"Every level has its own air (cold blue in Caves, warm dust in Egypt, damp in the Cistern, red heat in "
     L"Atlantis), in the level itself: Lara, creatures and effects sit in it too. Haze: things fade into it with "
     L"distance. 1 = as made for each level, 0 = none.", nullptr, 3, 0.05f, false, &g_fog.haze},
    {L"Ground mist", nullptr,
     L"Mist (or dust) lying low over the floors, thick at the floor and thinning out upward, drifting.", nullptr, 3,
     0.05f, false, &g_fog.mist},
    {L"Drifting wisps", nullptr, L"Clumps of mist or dust drifting through the air on a slow draught.", nullptr, 3,
     0.05f, false, &g_fog.wisps},
    {L"Light in the air", nullptr,
     L"How much the rooms' light shows in the air: low keeps it dark, high lets lit places glow.", nullptr, 3, 0.05f,
     false, &g_fog.light},
    {L"Light shafts", nullptr,
     L"The main light falling through the dusty air in beams, cut by everything that casts a shadow (walls, pillars, "
     L"Lara). 0 = none.", nullptr, 3, 0.05f, false, &g_fog.shafts},
    {L"Specks in the air", nullptr,
     L"What floats in the air near you: ice crystals in Caves, dust shining where the light falls, pollen in the Lost "
     L"Valley, spores in Atlantis, embers by the lava. Up to 1: how many; above: brighter. 0 = none.", nullptr, 2,
     0.05f, false, &g_fog.ice},
    {L"Breath", nullptr, L"Lara's breath shows in the cold (Caves). 0 = none.", nullptr, 2, 0.05f, false,
     &g_fog.breath},
    {L"Breathing walls", nullptr, L"Atlantis: the flesh walls slowly swell and sink back. 0 = still.", nullptr, 3,
     0.05f, false, &g_fog.flesh},
    {L"Caustics", L"WATER",
     L"Under water the light the waves focus dances on the floor and the walls in a moving net, bright near the "
     L"surface, fading with depth. 0 = the game's own.", nullptr, 3, 0.05f, false, &g_fog.caustics},
    {L"Reflections", nullptr,
     L"The surface mirrors what stands around it (walls, pillars, Lara) and shows what lies below, bent by the waves "
     L"and fading into the water's colour with depth. 0 = the game's own.", nullptr, 2, 0.05f, false, &g_fog.reflect},
    {L"Waves", nullptr,
     L"The water moves: waves stirred by Lara's hands, feet and body as she swims, wades, climbs in or out or falls "
     L"in, bouncing off the walls; the light glinting off them; foam along the edges. 0 = the game's own.", nullptr, 3,
     0.05f, false, &g_fog.ripples},
    {L"Wet stone", nullptr,
     L"The stone along the water is wet, darker and shiny up to a ragged line, and the light thrown off the water plays "
     L"on the walls just above it. 0 = none.", nullptr, 3, 0.05f, false, &g_fog.wet},
};
constexpr int kValueRows = sizeof kValues / sizeof kValues[0];
const wchar_t* const kPresetLabel[PRESETS] = {L"My look", L"Default", L"Rough cliffs", L"Subtle", L"Near original"};
const wchar_t* const kViewLabel[3] = {L"Normal", L"Shapes only", L"Texture classes"};

}  // namespace

Mod rock_mod = {"rock", "Rough Rock", init, nullptr, rock_post, nullptr, false, false};

int rock_panel_rows() { return ROW_FIRST_VALUE + kValueRows; }

void rock_panel_row(int i, RockRowInfo* r) {
    *r = RockRowInfo{};
    switch (i) {
        case ROW_ON:
            r->name = L"Rough Rock";
            r->desc = L"Switch it off and on to compare. The game waits behind this panel and shows every change at once.";
            r->kind = 0;
            r->on = rock_mod.on;
            return;
        case ROW_LOOK:
            r->name = L"Look";
            r->desc = L"My look is the values below. The others are ready-made; changing a value below starts My look "
                      L"from the one shown.";
            r->kind = 1;
            wcscpy_s(r->value, kPresetLabel[g_preset]);
            return;
        case ROW_PER_TEXTURE:
            r->name = L"Per texture";
            r->desc = L"Each texture its own way: rock and ground rough, snow and sand soft, buildings and carvings keep "
                      L"their edges, water and lava untouched. Off: everything as rock.";
            r->kind = 0;
            r->on = g_per_texture;
            return;
        case ROW_VIEW:
            r->name = L"View";
            r->desc = L"Shapes only: no textures, to see the shapes. Texture classes: rock grey, ground brown, snow and "
                      L"sand white, masonry orange, carvings and wood purple, plants green, flesh pink, none blue.";
            r->kind = 1;
            wcscpy_s(r->value, kViewLabel[g_view]);
            return;
        default: break;
    }
    const int k = i - ROW_FIRST_VALUE;
    if (k < 0 || k >= kValueRows) return;
    const ValueRow& v = kValues[k];
    const float x = v.global ? *v.global : g_look[g_preset].*v.field;
    r->name = v.name;
    r->group = v.group;
    r->desc = v.desc;
    r->kind = 2;
    r->frac = x / v.max;
    if (v.units) swprintf_s(r->value, L"%.0f", x);
    else swprintf_s(r->value, L"%.2f\u00D7", x);
}

void rock_panel_step(int i, int dir) {
    switch (i) {
        case ROW_ON:
            rock_mod.on = !rock_mod.on;
            log("mod 'rock' %s (Rough Rock panel)", rock_mod.on ? "ON" : "OFF");
            return;
        case ROW_LOOK:
            g_preset = (g_preset + (dir < 0 ? PRESETS - 1 : 1)) % PRESETS;
            ++g_params_gen;
            log_preset("now");
            return;
        case ROW_PER_TEXTURE:
            g_per_texture = !g_per_texture;
            g_weights_dirty = true;
            ++g_params_gen;
            log("rock: per texture %s", g_per_texture ? "on" : "off");
            return;
        case ROW_VIEW:
            g_view = (g_view + (dir < 0 ? 2 : 1)) % 3;
            ++g_params_gen;
            log("rock: view %ls", kViewLabel[g_view]);
            return;
        default: break;
    }
    const int k = i - ROW_FIRST_VALUE;
    if (k < 0 || k >= kValueRows || dir == 0) return;
    const ValueRow& v = kValues[k];
    if (!v.global && g_preset != 0) {   // a ready-made look becomes My look, then changes
        g_look[0] = g_look[g_preset];
        g_preset = 0;
    }
    float& x = v.global ? *v.global : g_look[0].*v.field;
    x += dir * v.step;
    x = x < 0 ? 0 : (x > v.max ? v.max : x);
    x = static_cast<float>(static_cast<int>(x / v.step + 0.5f)) * v.step;   // no drift from repeated steps
    ++g_params_gen;
}

void rock_panel_closed() {
    const Look& c = g_look[0];
    cfg_set_int(L"rock", L"preset", g_preset);
    cfg_set_int(L"rock", L"per_texture", g_per_texture ? 1 : 0);
    cfg_set_int(L"rock", L"amp", static_cast<int>(c.amp + 0.5f));
    cfg_set_int(L"rock", L"vamp", static_cast<int>(c.vamp + 0.5f));
    cfg_set_int(L"rock", L"flat_amp", static_cast<int>(c.flat_amp + 0.5f));
    cfg_set_int(L"rock", L"strata", static_cast<int>(c.strata * 100 + 0.5f));
    cfg_set_int(L"rock", L"ridge", static_cast<int>(c.ridge * 100 + 0.5f));
    cfg_set_int(L"rock", L"warp", static_cast<int>(c.warp * 100 + 0.5f));
    cfg_set_int(L"rock", L"detail", static_cast<int>(c.detail * 100 + 0.5f));
    cfg_set_int(L"rock", L"cracks", static_cast<int>(c.cracks * 100 + 0.5f));
    cfg_set_int(L"rock", L"relief", static_cast<int>(c.relief * 100 + 0.5f));
    cfg_set_int(L"rock", L"tint", static_cast<int>(c.tint * 100 + 0.5f));
    cfg_set_int(L"rock", L"grass", static_cast<int>(g_grass.density * 100 + 0.5f));
    cfg_set_int(L"rock", L"grass_length", static_cast<int>(g_grass.height * 100 + 0.5f));
    cfg_set_int(L"rock", L"grass_wind", static_cast<int>(g_grass.wind * 100 + 0.5f));
    for (const SnowKey& k : kSnowKeys)
        cfg_set_int(L"rock", k.key, static_cast<int>(g_snow.*k.field * k.scale + 0.5f));
    for (const FogKey& k : kFogKeys) cfg_set_int(L"rock", k.key, static_cast<int>(g_fog.*k.field * 100.0f + 0.5f));
    log_preset("saved:");
}

}  // namespace trmod
