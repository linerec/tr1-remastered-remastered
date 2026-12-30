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
// Settings: the Graphics panel (Customize, the Graphics row, Enter; or [rock] key) and the World panel it opens change
// them live while the game waits behind them, and save them to [rock] in trr.ini when Graphics closes. The look's ten values match the browser tuning
// sample; presets: custom (trr.ini), default, rough cliffs, subtle, near original.
#include "tide_bay.h" // JOY tide
#include "museum_play.h"
#include "plane.h" // JOY strip
#include "strip_mesh.h" // JOY strip
#include "torch.h"
#include <memory>
#include <thread>
#include "home_tone.h"
#include "screen_film.h"
#include "sea_show.h"
#include "rescue.h" // JOY rescue
#include "common.h"
#include "beacon.h" // JOY beacon
#include "film_menu.h"
#include "engine.h"
#include "gaze.h"
#include "strip_share.h" // JOY strip
#include "hook.h"
#include "hook_draw.h"
#include "junctions.h"
#include "testctl.h"
#include "froth.h"
#include "surf.h"
#include "sea_glow.h"
#include "whale.h"
#include "flat.h"
#include "surf_shaders.h"
#include <fstream>
#include <sstream>
#include "room_visibility.h"
#include "model.h"
#include "relief.h"
#include "rock_tex.h"
#include "rock_tex2.h"
#include "sha256.h"
#include "swap_pick.h"
#include "overlap.h"
#include "stage_images.h"
#include "stages.h"
#include "wide_tex.h"
#include "home_props.h"
#include "air_law.h"
#include "hook_kept.h"
#include "keys.h" // railway signal
#include "hook_model.h"
#include "dagger_door.h" // DAGGER door
#include "lamp_picture.h"
#include "own_things.h" // JOY torch
#include "lamp_kept.h"
#include "house_doors.h"
#include "grip.h"
#include "home_daylight.h"
#include "home_land.h"
#include "land_tiles.h"
#include "stall.h"
#include "mist_volume.h"
#include "home_weather.h"
#include "sky_atmo.h"
#include "sky_events.h"
#include "sky_moon.h"
#include "clouds.h"
#include "clouds_sky.h"
#include "home_sky_glsl.h"
#include "ocean_spec.h"
#include "home_ocean_glsl.h"
#include "weather.h"
#include "litter.h" // JOY leaves
#include "airborne.h"
#include "mist.h" // JOY mist
#include "murk.h"
#include "swash.h"
#include "air_law.h"
#include "year.h"
#include "city_fame.h"
#include "year_post.h"
#include "snow_tracks.h"
#include "home_objectives.h"
#include "dialogue_pose.h"
#include "vehicle_render.h"
#include "home_stability.h"
#include "look.h"
#include "menu_words.h"
#include "editor.h"
#include "city_gl.h"
#include "boat_water.h" // JOY boat
#include "boat.h"
#include "ropeway.h" // JOY rope
#include "nights.h" // JOY night
#include "city_sea_cues.h"
#include "city_far.h"
#include "city_fog_over.h"
#include "city_actor.h"
#include "card_clock.h"
#include "mem_note.h"
#include "shortage.h"
#include "governor.h"
#include "city_rooms.h"
#include "city_nods.h"
#include "city_game.h"
#include "city_climb.h"
#include "film_home.h"
#include "home_gate.h"
#include "film_play.h"
#include "film_shoot.h"
#include "film_stage.h"
#include "machines.h"
#include "city_mind_play.h"
#include "city_outcry.h"
#include "city_hum.h"
#include "feelsound.h" // JOY sound
#include "city_body.h" // BODY
#include "city_people.h"
#include "city_sound.h"
#include "year_show.h"
#include "country_floor.h"
#include "country_join.h"
#include "country_year.h"

#include <algorithm>
#include <atomic>
#include <climits>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <string>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace trmod {
// (city_rooms_gl.h, machine_gl.h and year_gl.h do not go together with what is in here)
namespace roomgl { int ahead(city::Loader); }
namespace machgl { int ahead(city::Loader); }
namespace yeargl { int ahead(city::Loader); }
namespace tr1 = both;            // (what is read of the engine, in the game that is on: engine.h)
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
constexpr int kReliefUnit = 22;    // the relief maps of masonry and carvings (above the picture's 18..21)
constexpr int kFogAirUnit = 23;    // the rooms' air (where the light shafts can go)
constexpr int kSkyTopUnit = 32;    // Lara's Home: the topmost surface over each column (the weather's snow)
constexpr int kPavedUnit = 33;     // Lara's Home: what one walks on in the country, and where it is a road (GYM.LND)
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
    void(RK_API* ProgramUniform4uiv)(GLuint, GLint, GLsizei, const GLuint*) = nullptr;
    void(RK_API* ProgramUniform1iv)(GLuint, GLint, GLsizei, const GLint*) = nullptr;
    void(RK_API* ProgramUniformMatrix4fv)(GLuint, GLint, GLsizei, GLboolean, const GLfloat*) = nullptr;
    void(RK_API* PatchParameteri)(GLenum, GLint) = nullptr;
    void(RK_API* TexImage3D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) = nullptr;
    void(RK_API* TexSubImage3D)(GLenum, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLenum, const void*) = nullptr;
    void(RK_API* ActiveTexture)(GLenum) = nullptr;
    void(RK_API* BindBuffer)(GLenum, GLuint) = nullptr;
    GLboolean(RK_API* IsProgram)(GLuint) = nullptr;
    // the crystal pass's blending (opengl32's own, and glBlendFuncSeparate from the driver)
    void(RK_API* Enable)(GLenum) = nullptr;
    void(RK_API* Disable)(GLenum) = nullptr;
    void(RK_API* BlendFunc)(GLenum, GLenum) = nullptr;
    void(RK_API* BlendFuncSeparate)(GLenum, GLenum, GLenum, GLenum) = nullptr;
    void(RK_API* DepthMask)(GLboolean) = nullptr;
    void(RK_API* DepthFunc)(GLenum) = nullptr;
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
    void(RK_API* GenerateMipmap)(GLenum) = nullptr;                          // (optional: the sky haze)
    void(RK_API* ClearBufferData)(GLenum, GLenum, GLenum, GLenum, const void*) = nullptr;
    void(RK_API* ClearBufferfv)(GLenum, GLint, const float*) = nullptr;      // (optional: the sky haze)
    void(RK_API* GetFramebufferAttachmentParameteriv)(GLenum, GLenum, GLenum, GLint*) = nullptr;
    void(RK_API* ReadBuffer)(GLenum) = nullptr;
    void(RK_API* DrawBuffer)(GLenum) = nullptr;
    GLenum(RK_API* GetError)() = nullptr;
    // the game's sampler objects (anisotropic filtering) and the frame timer (timestamps): optional
    void(RK_API* GetFloatv)(GLenum, GLfloat*) = nullptr;
    GLboolean(RK_API* IsSampler)(GLuint) = nullptr;
    void(RK_API* GetSamplerParameteriv)(GLuint, GLenum, GLint*) = nullptr;
    void(RK_API* GetSamplerParameterfv)(GLuint, GLenum, GLfloat*) = nullptr;
    void(RK_API* SamplerParameteri)(GLuint, GLenum, GLint) = nullptr;
    void(RK_API* SamplerParameterf)(GLuint, GLenum, GLfloat) = nullptr;
    void(RK_API* GenQueries)(GLsizei, GLuint*) = nullptr;
    void(RK_API* QueryCounter)(GLuint, GLenum) = nullptr;
    void(RK_API* GetQueryObjectiv)(GLuint, GLenum, GLint*) = nullptr;
    void(RK_API* GetQueryObjectui64v)(GLuint, GLenum, unsigned long long*) = nullptr;
    // the air's volume (froxels): our own small passes (compute where supported, else layered draws)
    void(RK_API* GenVertexArrays)(GLsizei, GLuint*) = nullptr;
    void(RK_API* BindVertexArray)(GLuint) = nullptr;
    void(RK_API* DrawArraysInstanced)(GLenum, GLint, GLsizei, GLsizei) = nullptr;
    void(RK_API* FramebufferTexture)(GLenum, GLenum, GLuint, GLint) = nullptr;
    void(RK_API* Viewport)(GLint, GLint, GLsizei, GLsizei) = nullptr;
    void(RK_API* DispatchCompute)(GLuint, GLuint, GLuint) = nullptr;
    void(RK_API* BindImageTexture)(GLuint, GLuint, GLint, GLboolean, GLint, GLenum, GLenum) = nullptr;
    void(RK_API* MemoryBarrier)(GLuint) = nullptr;
    // zero-GS grass pass (SSBO + glDrawArraysIndirect)
    void(RK_API* VertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*) = nullptr;
    void(RK_API* EnableVertexAttribArray)(GLuint) = nullptr;
    void(RK_API* GetVertexAttribiv)(GLuint, GLenum, GLint*) = nullptr;
    void(RK_API* GetVertexAttribPointerv)(GLuint, GLenum, void**) = nullptr;
    void(RK_API* VertexAttribIPointer)(GLuint, GLint, GLenum, GLsizei, const void*) = nullptr;
    void(RK_API* GenBuffers)(GLsizei, GLuint*) = nullptr;
    void(RK_API* DeleteBuffers)(GLsizei, const GLuint*) = nullptr;
    void(RK_API* BufferData)(GLenum, ptrdiff_t, const void*, GLenum) = nullptr;
    void(RK_API* BindBufferBase)(GLenum, GLuint, GLuint) = nullptr;
    void(RK_API* DrawArraysIndirect)(GLenum, const void*) = nullptr;
    // persistent program binary cache (avoids synchronous shader compile stalls on drivers without parallel compile)
    void(RK_API* GetProgramBinary)(GLuint, GLsizei, GLsizei*, GLenum*, void*) = nullptr;
    void(RK_API* ProgramBinary)(GLuint, GLenum, const void*, GLsizei) = nullptr;
    void(RK_API* ProgramParameteri)(GLuint, GLenum, GLint) = nullptr;
    // the game's own calls of these (its import table points here): what they held before
    void(RK_API* GameEnable)(GLenum) = nullptr;
    void(RK_API* GameDisable)(GLenum) = nullptr;
    void(RK_API* GameBlendFunc)(GLenum, GLenum) = nullptr;
    void(RK_API* GameDepthMask)(GLboolean) = nullptr;
    void(RK_API* GameClear)(unsigned) = nullptr;
    void(RK_API* GameViewport)(GLint, GLint, GLsizei, GLsizei) = nullptr;
    BOOL(WINAPI* SwapBuffers)(HDC) = nullptr;
    void(RK_API* Finish)() = nullptr;
} g;
int g_sight_fade = 90;  // percent at the centre of the view corridor
int g_swap_mode = 2, g_swap_full = 1;   // [rock] swap_mode, swap_full: see swap_before
bool g_swap_pick = true;               // [rock] swap_pick: the game's own way instead where that is faster (swap_pick.h)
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
constexpr uint32_t EXE_GL_BINDFRAMEBUFFER = 0xC6AB8A0;
constexpr uint32_t EXE_IAT_DRAWELEMENTS = 0x66438;
// More of its imports (opengl32 / gdi32), so the GL state it sets is known without asking GL (a glGet waits for the
// driver's thread on most drivers) and the end of every frame is seen.
constexpr uint32_t EXE_IAT_ENABLE = 0x664A0;
constexpr uint32_t EXE_IAT_DISABLE = 0x66440;
constexpr uint32_t EXE_IAT_BLENDFUNC = 0x66478;
constexpr uint32_t EXE_IAT_DEPTHMASK = 0x66490;
constexpr uint32_t EXE_IAT_VIEWPORT = 0x664B0;
constexpr uint32_t EXE_IAT_CLEAR = 0x66400;
constexpr uint32_t EXE_IAT_SWAPBUFFERS = 0x66008;
constexpr uint32_t EXE_SWAP_INTERVAL = 0xF0B70;   // int32: the wglSwapIntervalEXT value the game set last (0xF7FE)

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

// Quality: how much work the graphics card gets. Every tier keeps the look (the same shapes, snow, air and water);
// lower ones tessellate coarser (a piece is more pixels long on the screen), take fewer steps through the air, leave
// out the light shafts, the specks and the grass (their own pass with a geometry shader, the costliest part on many
// cards), the per-pixel shape normal (one height lookup with screen derivatives instead of three), the cracks, the
// triplanar texture and the fine detail. Each tier is its own set of shaders (#define RK_Q), so the work left out is
// not in them at all. Auto picks a tier from the graphics card, then measures the card's time per frame (timestamps)
// in a level and steps down while it cannot hold the monitor's rate, 60 a second at most. Lowest is for older built-in graphics:
// the shapes barely tessellated, no bumps of its own on the rock (its colour patches stay), no water waves, a small
// air volume, the cheapest picture finish. The shaders' RK_Q is the tier less one (Lowest -1, Low 0 ... Ultra 3).
enum { Q_LOWEST, Q_LOW, Q_MEDIUM, Q_HIGH, Q_ULTRA, Q_TIERS };
struct Tier {
    const char* name;
    float px;          // a tessellation piece's length on the screen (pixels)
    float min_seg;     // and in the world, at the least (units)
    float max_level;   // most pieces per edge
    float aniso;       // anisotropic filtering of the game's textures
    bool extras;       // grass and the specks in the air (and Lara's breath): their pass with the geometry shader
};
const Tier kTier[Q_TIERS] = {
    {"Lowest", 64.0f, 192.0f, 4.0f, 2.0f, false},
    {"Low", 30.0f, 48.0f, 16.0f, 4.0f, false},
    {"Medium", 18.0f, 24.0f, 32.0f, 16.0f, true},
    {"High", 12.0f, 14.0f, 64.0f, 16.0f, true},
    {"Ultra", 8.0f, 10.0f, 64.0f, 16.0f, true},
};
const wchar_t* const kQualityLabel[Q_TIERS + 1] = {L"Auto", L"Lowest", L"Low", L"Medium", L"High", L"Ultra"};
volatile int g_quality = 0;        // [rock] quality: 0 auto, 1 lowest, 2 low .. 5 ultra
std::atomic<int> g_tier{Q_HIGH};   // the tier the shaders are built for
std::atomic<bool> g_rebuild{false};   // the tier changed: every copy is made again (render thread)
float g_dyn_tess = 1.0f;           // smooth dynamic tessellation scale (1.0 .. 2.5) without shader recompilation
int g_auto_tier = Q_HIGH;          // what auto picked for this card (and lowered to, when slow)
char g_gpu[128] = "?";             // the GL renderer
wchar_t g_gpu_desc[400] = L"";     // the Quality row's description: the card in use (and a hint)
// textures: sharper texels up close (0..2) and the fine detail on natural surfaces up close (0..2)
float g_sharpen = 1.0f, g_fine = 1.0f;
int tier_now() { const int t = g_tier; return t < 0 ? 0 : (t >= Q_TIERS ? Q_TIERS - 1 : t); }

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
// Snow that fell with the weather (Lara's Home): it lies as the levels' own deep snow does, a layer with a thickness
// that grows with weather::snow_cover(). g_wsnow_depth is that layer's depth now (< 0: no weather snow, the level's own
// depth applies); g_wsnow_marks says the snow corners were worked out for it (every open floor under the sky).
std::atomic<float> g_wsnow_depth{-1.0f};
std::atomic<bool> g_wsnow_marks{false};
float g_wsnow_full = 90.0f;   // [weather] snow_depth: the layer at full cover, in game units (the Lara's Home panel)
int level_number_now();
float sdepth() { const float w = g_wsnow_depth.load(); return w >= 0.0f ? w : g_snow.depth; }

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
                          // and by the rock (it comes into a room only through its openings)
    // water
    float caustics = 1.0f;   // the light's net dancing on everything under water
    float ripples = 1.0f;    // the surface: rings around Lara, the light's glints, foam along the edges
    float wet = 1.0f;        // stone wet along the water's edge, the light off the water playing on the walls above it
    float reflect = 1.0f;    // the surface mirrors the scene and shows what is below, bent by the waves (screen space)
    float breath = 1.0f;     // Lara's breath in the cold
    float flesh = 1.0f;      // Atlantis: the flesh walls breathe
    float gunfire = 10.0f;   // what her shots do to the air: 1 a real cartridge, 10 as if ten times the powder (rk_shot)
};
Fog g_fog;
struct FogKey { const wchar_t* key; float Fog::*field; float lo, hi; };
const FogKey kFogKeys[] = {
    {L"fog_haze", &Fog::haze, 0, 3},         {L"fog_mist", &Fog::mist, 0, 3},     {L"fog_wisps", &Fog::wisps, 0, 3},
    {L"fog_light", &Fog::light, 0, 3},       {L"fog_ice", &Fog::ice, 0, 2},       {L"fog_shafts", &Fog::shafts, 0, 3},
    {L"water_caustics", &Fog::caustics, 0, 3}, {L"water_ripples", &Fog::ripples, 0, 3}, {L"water_wet", &Fog::wet, 0, 3},
    {L"fog_breath", &Fog::breath, 0, 2},     {L"flesh_breathe", &Fog::flesh, 0, 3},
    {L"water_reflect", &Fog::reflect, 0, 2}, {L"fog_gunfire", &Fog::gunfire, 0, 30},
};

// How far the view reaches (Graphics panel, DISTANCE; [rock] view_dist / fog_dist, blocks of 1024 units).
// Render distance: the engine's own cut (its far z, tomb1.dll 0x2CB8DC, set to 64 blocks by its window set-up at 0x75980
// and tested by the rooms' portals 0xE0A0, the objects' boxes 0x64840 and the sprites): rooms and things further off
// are not drawn at all. Its view math is 32-bit, z in 1/16384 units, so 128 blocks (2^31) is as far as it can go.
// Fog distance: how far the air lets you see, about two thirds gone at that distance (Auto: as made for each level,
// the game's own exp(-(d / 15000)^2) where the level says nothing). The shaders' fog and the sky haze both follow it;
// where the sky haze is (Lara's Home) the air fades by distance alone (exp(-d / F), as real air does) and the last part
// before the render distance fades into the sky behind, so the world never ends in a hard edge.
struct Far {
    float view = 128.0f;   // render distance, blocks (16..128)
    float fog = 0.0f;      // fog distance, blocks; 0 Auto
};
Far g_far;
constexpr float kFarMinBlocks = 16.0f, kFarMaxBlocks = 128.0f;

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
    // the sea's surface (world y; the sky haze: faces below it are seen through the sea, which takes the sky's own
    // picture as it goes, kPostFix); 0 none
    float sea_y = 0.0f;
    // how far the air lets you see (blocks: about two thirds gone there), when the Fog distance setting is Auto; 0 the
    // game's own fog (exp(-(d / 15000)^2))
    float fog_far = 0.0f;
    // how much less haze, and how much weaker light shafts, in the rooms under a roof (0 .. 1; a level that is mostly
    // outdoors: its air is the open country's)
    float in_haze = 0.0f, in_shafts = 0.0f;
};
const Atmos kAtmos[] = {
    // 0 Lara's Home: still indoor air, a little dust in the light from the windows; the sea of the coast (trr_home
    // coastland.py SLY) at 5120; outdoors the hills, the country and the coast seen far off through a light haze; in
    // the house and the church next to none of it, and fainter shafts (they lay like fog over dark beams and paintings)
    {{0.78f, 0.76f, 0.72f}, 0.25f, 0.0f, 0.0f, 1.0f, SP_DUST, 0.5f, 1.0f, {1.00f, 0.93f, 0.80f}, false, 0.0f, 5120.0f,
     460.0f, 0.8f, 0.7f},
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
// Tomb Raider II, 1 The Great Wall: a gorge in the hills early in the day, damp and cool, mist over its floor
const Atmos kAirWall = {{0.62f, 0.72f, 0.74f}, 0.45f, 0.7f, 0.45f, 1.0f, SP_DUST, 0.5f, 1.2f, {0.97f, 0.97f, 0.90f}, false, 0.0f};
const Atmos* atmos_of(int n) {
    if (n >= eng::TWO_LEVELS) return n == eng::TWO_LEVELS + 1 ? &kAirWall : nullptr;
    return n >= 0 && n < kAtmosLevels ? &kAtmos[n] : nullptr;
}
// The air as it is shown. It is the level's own, but when she walks from one stage into the next (stage_looks.inl) it
// turns into that of the new one over some seconds, and a stage that is only looked at through the hall is seen in the
// air she stands in. Render thread, once a frame.
Atmos g_shown_air = kAtmos[0];
int g_shown_level = -1000;
bool g_shown_walk = false;     // the change was a walk
float g_home_share = 1.0f;     // how far the air is Home's, whose colours go by the hour: 0 in the cave in its mountain
const Atmos* air_of(int n) {
    const Atmos* const own = atmos_of(n);
    return own && g_shown_level > -1000 ? &g_shown_air : own;
}
void air_follow(int n) {
    const int whose = n < 0 || n >= eng::TWO_LEVELS ? n : stages::air_level();
    const Atmos* const to = atmos_of(whose);
    static int whose_was = -1000;
    static double was = 0.0;
    LARGE_INTEGER t, f;
    QueryPerformanceCounter(&t);
    QueryPerformanceFrequency(&f);
    const double now = static_cast<double>(t.QuadPart) / static_cast<double>(f.QuadPart);
    const float dt = static_cast<float>((std::min)(0.1, now - was));
    was = now;
    if (!to) { g_shown_level = -1000; return; }
    const float home = whose == 0 ? 1.0f : 0.0f;
    if (n != g_shown_level && !g_shown_walk) g_shown_air = *to, g_home_share = home;
    else if (whose != whose_was) g_shown_walk = true;                      // out of the hall, or into it
    g_home_share += (home - g_home_share) * (1.0f - expf(-dt / 1.4f));
    whose_was = whose;
    g_shown_level = n;
    if (!g_shown_walk) return;
    Atmos& a = g_shown_air;
    const float k = 1.0f - expf(-dt / 1.4f);
    float rest = 0.0f;
    auto ease = [&](float& v, float goal) {
        v += (goal - v) * k;
        rest = (std::max)(rest, fabsf(goal - v));
    };
    for (int i = 0; i < 3; ++i) {
        ease(a.rgb[i], to->rgb[i]);
        ease(a.shaft_rgb[i], to->shaft_rgb[i]);
    }
    ease(a.haze, to->haze);
    ease(a.mist, to->mist);
    ease(a.wisps, to->wisps);
    ease(a.light, to->light);
    ease(a.shafts, to->shafts);
    ease(a.flesh, to->flesh);
    ease(a.in_haze, to->in_haze);
    ease(a.in_shafts, to->in_shafts);
    if (a.speck != to->speck) {                    // one kind of speck goes, then the other comes
        ease(a.specks, -0.05f);
        if (a.specks <= 0.0f) a.specks = 0.0f, a.speck = to->speck;
    } else {
        ease(a.specks, to->specks);
    }
    a.breath = to->breath;
    a.sea_y = to->sea_y;
    a.fog_far = to->fog_far;
    if (rest < 0.004f) a = *to, g_shown_walk = false;
}
// the colour of what floats in the air, per kind
const float kSpeckRgb[6][3] = {{0, 0, 0}, {0.80f, 0.90f, 1.00f}, {1.00f, 0.92f, 0.78f}, {1.00f, 0.95f, 0.70f},
                               {1.00f, 0.55f, 0.18f}, {1.00f, 0.78f, 0.52f}};
// Which snow / sand (class S) textures are snow: the white ones (average colour about 210, 211, 212: Caves' plain snow
// 64 and its paw-print ones); the rest are yellow sand (average colours measured from the DDS files). 80, half snow and
// half bare ground, is class R: deep snow on it would bury its bare half; its corners shared with snow faces still
// lift, so the drift thins out across it.
bool texture_is_snow(int id) {
    switch (id) {
        case 64: case 75: case 76: case 77: case 78: case 79: case 85: return true;
        default: return false;
    }
}

int class_of_texture(int id) {
    if (id < 0 || id >= rocktex::kTextureCount) return 4;
    const char* p = strchr(rocktex::kClassLetters, rocktex::kTextureClass[id]);
    return p ? static_cast<int>(p - rocktex::kClassLetters) : 4;
}

// The class of a texture of the remastered room meshes, for their pixels (class_of_texture() is the classic faces', for
// the shape: there everything above the table is masonry, which keeps its place).
int look_of_texture(int id) {
    if (id >= 0 && id < rocktex::kTextureCount) return class_of_texture(id);
    for (const auto& r : rocktex::kMoreTextures)
        if (id >= r.from && id <= r.to) return static_cast<int>(strchr(rocktex::kClassLetters, r.cls) - rocktex::kClassLetters);
    return 5;   // O
}

// ------------------------------------------------------------------------------------------------ GLSL
// Integer hash (pcg3d, Jarzynski & Olano 2020): the same numbers on every GPU and driver.
#include "home_night.inl"
#include "home_rain.inl"
#include "home_snow.inl"
#include "vehicle_fx_gl.inl"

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
// gradient noise + exact analytical 3D gradient (x = value, yzw = dn/dp) in one 8-hash evaluation
vec4 rk_noise_d(vec3 p) {
    vec3 i = floor(p);
    vec3 f = p - i;
    vec3 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    vec3 du = 30.0 * f * f * (f * (f - 2.0) + 1.0);
    vec3 g000 = rk_hash(i);
    vec3 g100 = rk_hash(i + vec3(1.0, 0.0, 0.0));
    vec3 g010 = rk_hash(i + vec3(0.0, 1.0, 0.0));
    vec3 g110 = rk_hash(i + vec3(1.0, 1.0, 0.0));
    vec3 g001 = rk_hash(i + vec3(0.0, 0.0, 1.0));
    vec3 g101 = rk_hash(i + vec3(1.0, 0.0, 1.0));
    vec3 g011 = rk_hash(i + vec3(0.0, 1.0, 1.0));
    vec3 g111 = rk_hash(i + vec3(1.0, 1.0, 1.0));
    float n000 = dot(g000, f);
    float n100 = dot(g100, f - vec3(1.0, 0.0, 0.0));
    float n010 = dot(g010, f - vec3(0.0, 1.0, 0.0));
    float n110 = dot(g110, f - vec3(1.0, 1.0, 0.0));
    float n001 = dot(g001, f - vec3(0.0, 0.0, 1.0));
    float n101 = dot(g101, f - vec3(1.0, 0.0, 1.0));
    float n011 = dot(g011, f - vec3(0.0, 1.0, 1.0));
    float n111 = dot(g111, f - vec3(1.0, 1.0, 1.0));
    vec3 g = mix(mix(mix(g000, g100, u.x), mix(g010, g110, u.x), u.y),
                 mix(mix(g001, g101, u.x), mix(g011, g111, u.x), u.y), u.z);
    float k0 = n000, k1 = n100 - n000, k2 = n010 - n000, k3 = n001 - n000;
    float k4 = n000 - n100 - n010 + n110;
    float k5 = n000 - n010 - n001 + n011;
    float k6 = n000 - n100 - n001 + n101;
    float k7 = -n000 + n100 + n010 - n110 + n001 - n101 - n011 + n111;
    float val = k0 + k1 * u.x + k2 * u.y + k3 * u.z + k4 * u.x * u.y + k5 * u.y * u.z + k6 * u.z * u.x + k7 * u.x * u.y * u.z;
    vec3 d = g + du * vec3(k1 + k4 * u.y + k6 * u.z + k7 * u.y * u.z,
                           k2 + k5 * u.z + k4 * u.x + k7 * u.z * u.x,
                           k3 + k6 * u.x + k5 * u.y + k7 * u.x * u.y);
    return 1.6 * vec4(val, d);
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
// The tessellation's piece length at this distance from the eye (units): uRock3.x at the least, else uRock3.y pixels'
// worth on the screen (uRock3.y = the piece's pixels x 2 / the viewport's height; the projection gives the angle).
float rk_seg_at(float dist) { return max(uRock3.x, dist * uRock3.y / max(abs(uProjMatrix[1][1]), 0.05)); }
float rk_height(vec3 wp, float seg) {
    vec3 q = wp * (1.0 / 1024.0);
    vec3 w = vec3(rk_noise(q * 0.6 + vec3(3.1, 7.7, 1.3)),
                  rk_noise(q * 0.6 + vec3(17.3, 2.9, 11.1)),
                  rk_noise(q * 0.6 + vec3(29.9, 13.7, 5.3)));
    vec3 r = q + w * 0.8 * uShape.z;
    float h = rk_noise(r * 1.4);
    // (octaves finer than the tessellation there are left out: not worked out at all)
    float b = rk_band(seg, 310.0);
    if (b > 0.0) h += 0.5 * rk_noise(r * 3.3 + 7.0) * b;
    b = rk_band(seg, 130.0);
    if (b > 0.0) h += 0.25 * rk_noise(r * 7.9 + 3.0) * b;
    b = rk_band(seg, 460.0) * uShape.y;
    if (b > 0.0) {
        float rid = 1.0 - abs(rk_noise(r * 2.2 + 61.0));
        h += 0.55 * (rid * rid - 0.45) * b;
    }
    // broken ledges: a soft step every ~260 units of height, only in places
    b = rk_band(seg, 260.0) * uShape.x;
    if (b > 0.0) {
        float sy = wp.y * (1.0 / 260.0) + 2.5 * rk_noise(q * vec3(0.7, 0.15, 0.7) + 91.0);
        float st = smoothstep(0.45, 0.98, fract(sy)) - 0.5;
        float sa = smoothstep(0.0, 0.35, rk_noise(q * 0.45 + 13.0));
        h += 0.7 * st * sa * b;
    }
    return h;
}
// Analytical dh/d(wp) in one pass (1/3rd the hashes of 3-tap finite differences, exact smooth surface gradient)
vec3 rk_height_grad(vec3 wp, float seg) {
    vec3 q = wp * (1.0 / 1024.0);
    vec4 wx = rk_noise_d(q * 0.6 + vec3(3.1, 7.7, 1.3));
    vec4 wy = rk_noise_d(q * 0.6 + vec3(17.3, 2.9, 11.1));
    vec4 wz = rk_noise_d(q * 0.6 + vec3(29.9, 13.7, 5.3));
    float ks = 0.8 * uShape.z;
    vec3 r = q + vec3(wx.x, wy.x, wz.x) * ks;
    vec3 gr = 1.4 * rk_noise_d(r * 1.4).yzw;
    float b = rk_band(seg, 310.0);
    if (b > 0.0) gr += (0.5 * 3.3 * b) * rk_noise_d(r * 3.3 + 7.0).yzw;
    b = rk_band(seg, 130.0);
    if (b > 0.0) gr += (0.25 * 7.9 * b) * rk_noise_d(r * 7.9 + 3.0).yzw;
    b = rk_band(seg, 460.0) * uShape.y;
    if (b > 0.0) {
        vec4 nr = rk_noise_d(r * 2.2 + 61.0);
        float sgn = nr.x * inversesqrt(nr.x * nr.x + 1e-4);
        float rid = 1.0 - abs(nr.x);
        gr -= (1.1 * 2.2 * b * rid * sgn) * nr.yzw;
    }
    vec3 gq = gr + (0.6 * ks) * (gr.x * wx.yzw + gr.y * wy.yzw + gr.z * wz.yzw);
    b = rk_band(seg, 260.0) * uShape.x;
    if (b > 0.0) {
        vec4 nsa = rk_noise_d(q * 0.45 + 13.0);
        if (nsa.x > 0.0) {
            float tsa = clamp(nsa.x * (1.0 / 0.35), 0.0, 1.0);
            float sa = tsa * tsa * (3.0 - 2.0 * tsa);
            vec3 dsa = (6.0 * tsa * (1.0 - tsa) * (0.45 / 0.35)) * nsa.yzw;
            vec4 nsy = rk_noise_d(q * vec3(0.7, 0.15, 0.7) + 91.0);
            float sy = wp.y * (1.0 / 260.0) + 2.5 * nsy.x;
            vec3 dsy = vec3(0.0, 1024.0 / 260.0, 0.0) + 2.5 * vec3(0.7, 0.15, 0.7) * nsy.yzw;
            float fsy = fract(sy);
            float ww = max(0.02, seg * (0.35 / 260.0));
            float tst = clamp((fsy - 0.45) * (1.0 / 0.53), 0.0, 1.0);
            float st = tst * tst * (3.0 - 2.0 * tst) - 0.5;
            float dst = 6.0 * tst * (1.0 - tst) * (1.0 / 0.53);
            // Smooth finite-width wrap pulse across fract(sy) = 1 -> 0 matching e-spaced finite difference
            float wrap = min(fsy, 1.0 - fsy);
            if (wrap < ww) dst -= (1.0 - wrap / ww) / ww;
            gq += (0.7 * b) * (sa * dst * dsy + st * dsa);
        }
    }
    return gq * (1.0 / 1024.0);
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
uniform vec4 uSnowPlants; // Home hedge, ivy cards and lawn tufts, by actual HD layer
bool rk_planted(float layer) {
    return uSnowPlants.w > .5 && any(lessThan(abs(uSnowPlants.xyz - vec3(layer)),vec3(.45)));
}
uniform vec4 uSnowO;   // the map: xy its corner, z units per texel, w texels across + 8192 x how often the level's
                       // places are turned a quarter before the corner is taken off (map_uniform)
uniform vec4 uSnowCol; // rgb the layer's colour on snow (its texture's average), w that texture's layer (-1 none, -2 snow
                       // that fell with the weather: it covers white paint as well)
uniform vec4 uSandCol; // rgb on sand, w its layer
uniform sampler2D uSnowDef;   // r pressed down (1 = to the floor), g pushed up, b the print's heading, a sole
float rk_map_turns() { return floor(uSnowO.w / 8192.0); }
float rk_map_n() { return uSnowO.w - 8192.0 * rk_map_turns(); }
vec2 rk_map_at(vec2 xz) {   // in texels
    float k = rk_map_turns();
    return ((k < 0.5 ? xz : k < 1.5 ? vec2(xz.y, -xz.x) : k < 2.5 ? -xz : vec2(-xz.y, xz.x)) - uSnowO.xy) / uSnowO.z;
}
// Wheel tracks in the weather's snow on the manor's drive (nothing else has that snow): from the court through the arch along
// the avenue, round the bend and north to the road, and out of the coach house. r pressed down, g pushed up beside it.
vec2 rk_rut(float across, float along, float deep) {      // units from the way's middle, and along it
    float a = across + 70.0 * rk_noise(vec3(along * (1.0 / 5200.0), 3.7, deep)) + 9.0 * rk_noise(vec3(along * (1.0 / 700.0), 8.1, deep));
    float w = abs(abs(a) - 312.0);                        // two wheels, 1.44 m apart
    float worn = clamp(deep + 0.22 * rk_noise(vec3(along * (1.0 / 900.0), a * (1.0 / 260.0), 5.9)), 0.0, 1.0);
    return vec2(1.0 - smoothstep(30.0, 66.0, w), exp(-(w - 84.0) * (w - 84.0) * (1.0 / 700.0)) * 0.55) * worn;
}
// Somebody has swept: a straight path from where the cars stop to the front door, and the snow of it in heaps on both sides.
// x how far down to the ground, y how much higher than the snow lies (in snow depths)
vec2 rk_swept(vec2 xz) {
    vec2 b = xz - vec2(64.9, 40.0) * 1024.0;
    if (uSnowCol.w > -1.5 || b.x > 1000.0 || b.x < -8100.0 || abs(b.y) > 1000.0) return vec2(0.0);
    float off = length(vec2(max(b.x, 0.0), b.y + 26.0 * rk_noise(vec3(b.x * (1.0 / 1500.0), 5.3, 1.9))));
    off += 20.0 * rk_noise(vec3(xz * (1.0 / 130.0), 9.4));       // a broom leaves no ruler's edge
    float lump = 0.5 + 0.5 * rk_noise(vec3(xz.x * (1.0 / 420.0), sign(b.y) * 3.0, 6.2));
    float open = 1.0 - smoothstep(-200.0, 60.0, b.x);            // (no heap where one comes from the car)
    float h = (off - 500.0 - 50.0 * lump) * (1.0 / 105.0);
    return vec2(1.0 - smoothstep(305.0, 365.0, off), exp(-h * h) * (0.55 + 0.95 * lump + 0.25 * rk_noise(vec3(xz * (1.0 / 190.0), 2.6))) * open);
}
vec2 rk_ruts(vec2 xz) {
    if (uSnowCol.w > -1.5 || xz.x < 56.0 * 1024.0 || xz.x > 92.5 * 1024.0 || xz.y < 38.0 * 1024.0 || xz.y > 77.0 * 1024.0) return vec2(0.0);
    float broom = xz.x < 66.0 * 1024.0 ? 1.25 * rk_swept(xz).x : 0.0;
    if (xz.x < 64.6 * 1024.0) return vec2(broom, 0.0);           // the wheels' tracks begin at the path's end
    vec2 b = xz - vec2(86.0, 43.5) * 1024.0;              // the bend's middle; 3.5 blocks round it
    float across, along;
    if (b.x > 0.0 && b.y < 0.0) { across = length(b) - 3584.0; along = 3584.0 * atan(b.x, -b.y); }
    else if (b.y >= 0.0) { across = b.x - 3584.0; along = 5630.0 + b.y; }
    else { across = -b.y - 3584.0; along = b.x; }
    vec2 r = vec2(0.0);
    if (abs(across) < 700.0) {
        r = rk_rut(across, along, 0.82);
        r = max(r, rk_rut(across + 150.0, along, 0.5));   // and once more beside it, half snowed in again
    }
    vec2 c = xz - vec2(79.2, 44.6) * 1024.0;              // out of the coach house's first bay, a quarter round into the avenue
    if (c.x < 0.0 && c.y < 700.0) {
        float o = c.y < 0.0 ? length(c) - 4710.0 : -c.x - 4710.0;
        if (abs(o) < 600.0) r = max(r, rk_rut(o, 90000.0 + (c.y < 0.0 ? 4710.0 * atan(-c.y, -c.x) : -c.y), 0.62) * min(1.0, c.x * (-1.0 / 2200.0)));   // (it is lost in the others' before it ends)
    }
    r *= smoothstep(64.6 * 1024.0, 65.1 * 1024.0, xz.x);
    r.x = max(r.x, broom);
    return r;
}
vec4 rk_and_ruts(vec4 d, vec2 xz) {
    vec2 r = rk_ruts(xz);
    d.r = max(d.r, r.x);
    d.g = max(d.g, r.y * (1.0 - d.r));
    return d;
}
vec4 rk_def_lin_map(vec2 xz) {
    if (uSnowO.w < 1.0) return vec4(0.0);
    vec2 t = rk_map_at(xz) / rk_map_n();
    if (any(lessThan(t, vec2(0.0))) || any(greaterThan(t, vec2(1.0)))) return vec4(0.0);
    return textureLod(uSnowDef, t, 0.0);
}
vec4 rk_def_lin(vec2 xz) { return rk_and_ruts(rk_def_lin_map(xz), xz); }
// smooth: a cubic B-spline of the map from four bilinear taps (no 6-unit texel steps in the slopes)
vec4 rk_def_map(vec2 xz) {
    if (uSnowO.w < 1.0) return vec4(0.0);
    float N = rk_map_n();
    vec2 t = rk_map_at(xz) - 0.5;
    if (any(lessThan(t, vec2(1.0))) || any(greaterThan(t, vec2(N - 2.0)))) return vec4(0.0);
    vec2 i = floor(t), f = t - i, f2 = f * f, f3 = f2 * f;
    vec2 w0 = (1.0 - 3.0 * f + 3.0 * f2 - f3) / 6.0, w1 = (4.0 - 6.0 * f2 + 3.0 * f3) / 6.0, w3 = f3 / 6.0;
    vec2 w2 = 1.0 - w0 - w1 - w3;
    vec2 g0 = w0 + w1, g1 = w2 + w3;
    vec2 c0 = (i - 0.5 + w1 / g0) / N, c1 = (i + 1.5 + w3 / g1) / N;
    return g0.y * (g0.x * textureLod(uSnowDef, c0, 0.0) + g1.x * textureLod(uSnowDef, vec2(c1.x, c0.y), 0.0))
         + g1.y * (g0.x * textureLod(uSnowDef, vec2(c0.x, c1.y), 0.0) + g1.x * textureLod(uSnowDef, c1, 0.0));
}
vec4 rk_def(vec2 xz) { return rk_and_ruts(rk_def_map(xz), xz); }
// the map softened over ~10 units, for the geometry (tessellation pieces are 16 units at best)
vec4 rk_def_soft(vec2 xz) {
    return 0.25 * (rk_def(xz + vec2(5.0, 5.0)) + rk_def(xz + vec2(-5.0, 5.0)) + rk_def(xz + vec2(5.0, -5.0))
                 + rk_def(xz + vec2(-5.0, -5.0)));
}
float rk_drift(vec2 xz) {
    return 0.8 + uSnow.w * (0.3 * rk_noise(vec3(xz * (1.0 / 900.0), 7.7)) + 0.08 * rk_noise(vec3(xz * (1.0 / 210.0), 3.1))) + rk_swept(xz).y;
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
// Lara's Home's weather snow lies only where nothing of the level is over it. uSkyTop: the topmost surface's height
// (y + 32768, over 65535) over each column of uSkyO.z units from (uSkyO.x, uSkyO.y); uSkyO.w 1: in use
uniform sampler2D uSkyTop;
uniform vec4 uSkyO;
// 1: open sky over this point (it is the topmost surface there, a ledge of 40 units allowed), 0: a roof, a ceiling,
// anything of the level over it
float rk_sky_open(vec3 p) {
    if (uSkyO.w < 0.5) return 1.0;
    ivec2 sz = textureSize(uSkyTop, 0);
    ivec2 c = ivec2(floor((p.xz - uSkyO.xy) / uSkyO.z));
    if (c.x < 0 || c.y < 0 || c.x >= sz.x || c.y >= sz.y) return 1.0;
    float top = floor(texelFetch(uSkyTop, c, 0).r * 4095.9375 + 0.01) * 16.0 - 32768.0;
    return p.y <= top + 40.0 ? 1.0 : 0.0;
}
// 1 at the edge of a roof one can walk under, 0 from two metres on
float rk_eaves(vec2 xz) {
    if (uSkyO.w < 0.5) return 0.0;
    vec2 t = (xz - uSkyO.xy) / uSkyO.z - 0.5, f = fract(t);
    ivec2 i = ivec2(floor(t)), m = textureSize(uSkyTop, 0) - 2;
    if (any(lessThan(i, ivec2(0))) || any(greaterThan(i, m))) return 0.0;
    vec4 v = vec4(texelFetch(uSkyTop, i, 0).r, texelFetch(uSkyTop, i + ivec2(1, 0), 0).r,
                  texelFetch(uSkyTop, i + ivec2(0, 1), 0).r, texelFetch(uSkyTop, i + 1, 0).r);
    v = mod(floor(v * 65535.0 + 0.5), 16.0) * (1.0 / 15.0);
    return mix(mix(v.x, v.y, f.x), mix(v.z, v.w, f.x), f.y);
}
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
    if (c0.x >= size.x || c0.y >= size.z || c0.x + 1 < 0 || c0.y + 1 < 0 || j0 >= size.y || j0 + 3 < 0) return 0.0;
    // Fast 2-tap hardware trilinear check covering all 16 [c0..c0+1] x [j0..j0+3] x [c0..c0+1] corners:
    // if both 2x2x2 blocks average < 0.5/8, none of the 16 texels can have t.x + t.y > 0.5.
    vec3 invSz = 1.0 / vec3(size);
    vec2 tc_xz = (clamp(vec2(c0) + 0.5, vec2(0.0), vec2(size.xz) - 1.0) + 0.5) * invSz.xz;
    float jy0 = (clamp(float(j0) + 0.5, 0.0, float(size.y) - 1.0) + 0.5) * invSz.y;
    float jy1 = (clamp(float(j0) + 2.5, 0.0, float(size.y) - 1.0) + 0.5) * invSz.y;
    vec2 s0 = textureLod(uSnowLat, vec3(tc_xz.x, jy0, tc_xz.y), 0.0).rg;
    vec2 s1 = textureLod(uSnowLat, vec3(tc_xz.x, jy1, tc_xz.y), 0.0).rg;
    if ((s0.x + s0.y + s1.x + s1.y) < 0.005) return 0.0;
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
    float dy = p.y - (uLatO.y + 256.0 * ky / kk);   // > 0: below the floor's level
    float eaves = rk_eaves(p.xz);                   // before an arch it runs out: here a tongue reaches in, there it stops short
    if (eaves > 0.0) eaves = clamp(eaves + 0.6 * rk_noise(vec3(p.xz * (1.0 / 780.0), 6.4)) * min(1.0, 5.0 * eaves), 0.0, 1.0);
    k *= 1.0 - eaves;
    kk = k.x + k.y;
    if (kk < 0.002) return 0.0;
    float ls = rk_snow_h(p.xz, k);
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

// What the air's passes share (the froxel volume below; the specks' and the grass's pass): the cold fog's volume (the
// mist lying over the floors, the air's light, the way gusts blow), the clumps moving with the air (the noise) and the
// game's shadow map of its main light (where the shafts show).
// Textures only through textureLod (the room pixel shader redefines texture()).
//
// How the air moves (a flow map: two copies of the clumps, each carried along for 8 s and then put back while the
// other is seen, so every place can move its own way without the clumps tearing):
//   * its own drift: a direction that wanders from place to place and slowly with time; it creeps in the dark and goes
//     faster where it is lit (where the outside comes in);
//   * gusts from outside now and then: from the lit side into the dark (the volume's b, a), strongest where it is lit;
//     how far a gust has carried each copy comes from the CPU (uFogC.y / z), so it settles when the gust dies down.
// Lara does not move it: it looks the same whether she runs or stands. (It used to swirl, follow her and clear around
// her while she moved: the fog seemed to churn whenever she ran.) Her shots do, a little and briefly: each bullet
// drags the air along its line and warms it, each muzzle's hot gas carries a puff of powder smoke forward that dries
// the mist it takes in and rises (rk_shot).
const char* const kFog =
#include "torch_beam.inl" // JOY torch
R"GLSL(
uniform vec4 uFogA;   // x haze, y ground mist, z wisps, w on
uniform vec4 uFogB;   // rgb the fog's colour, w how much the air's light shows in it
uniform vec4 uFogC;   // x seconds, y z how far the gusts carried the two copies (s at full strength), w the reach
                      // of the near detail (units)
uniform vec4 uFogE;   // x the entries in uShot (rk_shot), y 1 when the rooms' air is there (uFogAir), w the gust
                      // now (0..1)
uniform vec4 uFogO;   // the volume's corner (world), w 1 when it is there
uniform vec4 uFogN;   // its texels across x, y, z (1024 x 128 x 1024 units each)
uniform vec4 uFogK;   // this stage's places into those of the first one of its chain: w quarter turns, then xyz (what
                      // is made from noise by place goes on unbroken where she walks from one stage into the next)
uniform vec4 uFogS;   // the light shafts: rgb their colour, w how strong (0 none)
uniform vec4 uFogF;   // x the dust that shows them, y how far they are followed (units), z w how much less haze and how
                      // much weaker shafts under a roof (rk_roof)
uniform vec4 uFlashP; // chest flashlight: xyz world pos, w power (0 off .. 1 full)
uniform vec4 uFlashD; // chest flashlight: xyz unit beam direction, w ray hit distance
uniform sampler3D uFogVol;     // r the ground mist, g the air's light, b a the way gusts blow (x, z; 0.5 none)
uniform sampler3D uFogNoise;   // tiling noise, 0..1, around 0.5 (64 texels a tile, with its mip levels)
// Is the point (from the eye) in the main light, not in a shadow? The game's own shadow map of its main light (the
// one shadows are cast from: walls, pillars, Lara, creatures all in it); outside its view: no light. Toward the edge
// of its view the light fades out (the outer 18 %): cut off there, every slice of the air's volume ended at the
// map's edge in a rectangle of its own size, and the slices stacked into a staircase of nested rectangles around
// the light (looking out of a cave mouth at the day, say).
float rk_lit(vec3 p) {
    vec4 sp = uShadowMatrix * vec4(p, 1.0);
    if (sp.w <= 1.0) return 0.0;
    sp.xyz /= sp.w;
    vec2 e = smoothstep(vec2(0.002), vec2(0.18), min(sp.xy, 1.0 - sp.xy));
    float edge = e.x * e.y;
    if (edge <= 0.0) return 0.0;
    return edge * texture(sShadow, vec4(sp.xy, 0.0, clamp(sp.z, 0.0, 1.0)));
}
uniform sampler3D uFogAir;   // r the rooms' air, 1 outdoors, 0.63 under a roof; 0 the rock (texels as uFogVol's; read
                             // one by one)
// Is the point (world) under a roof: 1, or 0 outdoors? (Just over a floor the texel is the floor's: the one above tells.)
float rk_roof(vec3 p) {
    if (uFogE.y < 0.5) return 0.0;
    ivec3 c = ivec3(floor((p - uFogO.xyz) * vec3(1.0 / 1024.0, 1.0 / 128.0, 1.0 / 1024.0) + vec3(0.0, 0.5, 0.0)));
    if (any(lessThan(c, ivec3(0))) || any(greaterThanEqual(c, ivec3(uFogN.xyz + 0.5)))) return 0.0;
    float a = texelFetch(uFogAir, c, 0).r;
    if (a < 0.5 && c.y > 0) a = texelFetch(uFogAir, c - ivec3(0, 1, 0), 0).r;
    return a > 0.8 ? 0.0 : 1.0;
}
// Does the light at lw reach p through the rooms' air (world points; point false: lw the way toward the light)? The
// game's shadow map lets through a light set behind the rock (above a cave's ceiling, say), so a shaft came down
// through solid stone; this walks the texels on the line from p to the light (a sector across, half a click high) and
// gives 0 at the first one in the rock: light comes into a room only through its openings. The light's own texel does
// not count (one set into a ceiling or a wall still shines from its face). The walk starts a little toward the light:
// the air just over a floor is in the floor's texel, and under a shaft it would have stayed dark.
float rk_air_reach(vec3 p, vec3 lw, bool point) {
    if (uFogE.y < 0.5) return 1.0;
    const vec3 k = vec3(1.0 / 1024.0, 1.0 / 128.0, 1.0 / 1024.0);
    vec3 w = point ? lw - p : lw;
    float lw_d = max(length(w), 1e-3);
    w /= lw_d;
    p += w * (point ? min(96.0, 0.5 * lw_d) : 96.0);
    vec3 a = (p - uFogO.xyz) * k + vec3(0.0, 0.5, 0.0);   // (in texels)
    vec3 v = (point ? lw - p : w * 30000.0) * k;
    ivec3 n = ivec3(uFogN.xyz + 0.5);
    ivec3 c = ivec3(floor(a)), e = ivec3(floor(a + v)), st = ivec3(sign(v));
    vec3 dt = 1.0 / max(abs(v), vec3(1e-6));
    // (the share of the line to the next texel boundary on each axis)
    vec3 tm = mix(a - vec3(c), vec3(c) + 1.0 - a, step(0.0, v)) * dt;
    for (int i = 0; i < 64; ++i) {
        if (c == e) return 1.0;
        if (any(lessThan(c, ivec3(0))) || any(greaterThanEqual(c, n))) return point ? 0.0 : 1.0;
        if (texelFetch(uFogAir, c, 0).r < 0.5) return 0.0;
        float t = min(tm.x, min(tm.y, tm.z));
        if (t > 1.0) return 1.0;
        if (tm.x == t) { c.x += st.x; tm.x += dt.x; }
        else if (tm.y == t) { c.y += st.y; tm.y += dt.y; }
        else { c.z += st.z; tm.z += dt.z; }
    }
    return point ? 0.0 : 1.0;
}
vec4 rk_fog_vol(vec3 p) {
    if (uFogO.w < 0.5) return vec4(0.0, 0.5, 0.5, 0.5);
    vec3 t = vec3((p.x - uFogO.x) / (1024.0 * uFogN.x), ((p.y - uFogO.y) / 128.0 + 0.5) / uFogN.y,
                  (p.z - uFogO.z) / (1024.0 * uFogN.z));
    return textureLod(uFogVol, t, 0.0);
}
vec3 rk_base_dir(vec3 v) {
    return uFogK.w < 0.5 ? v : uFogK.w < 1.5 ? vec3(v.z, v.y, -v.x) : uFogK.w < 2.5 ? vec3(-v.x, v.y, -v.z) : vec3(-v.z, v.y, v.x);
}
vec3 rk_base(vec3 p) {
    const float s = 1024.0;
    vec3 t = uFogK.w < 0.5 ? vec3(0.0) : uFogK.w < 1.5 ? vec3(0.0, 0.0, s) : uFogK.w < 2.5 ? vec3(s, 0.0, s) : vec3(s, 0.0, 0.0);
    return rk_base_dir(p) + t + uFogK.xyz;
}
vec3 rk_unbase(vec3 q) {
    q -= uFogK.xyz;
    return uFogK.w < 0.5 ? q : uFogK.w < 1.5 ? vec3(1024.0 - q.z, q.y, q.x) : uFogK.w < 2.5 ? vec3(1024.0 - q.x, q.y, 1024.0 - q.z)
                                                                                 : vec3(q.z, q.y, 1024.0 - q.x);
}
// The mip level of the noise at `scale` that averages about w units (a tile is 64 texels): what a value stands for
// is the average over the stretch of air it covers, so a cell that slides through the clumps as the camera moves
// changes smoothly instead of catching another clump every frame.
float rk_noise_lod(float w, float scale) {
    return max(log2(w * (64.0 / scale)), 0.0);
}
// one copy of the clumps: flattened (mist lies in layers); the fine octave fades out with `near` (1 close by, 0 from
// the reach on). w: the stretch of air the value stands for (units, flattened like q).
float rk_fog_layer(vec3 q, float near, float w) {
    q *= vec3(1.0, 1.8, 1.0);
    float n = textureLod(uFogNoise, q * (1.0 / 3200.0), rk_noise_lod(w, 3200.0)).r;
#if RK_Q >= 1
    if (near > 0.0) {
        float f = textureLod(uFogNoise, q * (1.0 / 760.0) + vec3(0.31, 0.57, 0.13), rk_noise_lod(w, 760.0)).r;
        n = mix(n, 0.62 * n + 0.38 * f, near);
    }
#endif
    return n;
}
// the clumps at p, moved by the air (v: the volume there; w as above)
float rk_fog_n(vec3 p, float near, vec4 v, float w) {
    p = rk_base(p);
    const float T = 8.0;
    float f0 = fract(uFogC.x / T), f1 = fract(uFogC.x / T + 0.5);
    float w0 = 1.0 - abs(2.0 * f0 - 1.0);
    // (the noise tile holds 8 cells: one cell is 1/8 of the scale below; here about 2500 units)
    float ang = textureLod(uFogNoise, p * (1.0 / 20000.0) + vec3(0.0, uFogC.x * 0.002, 0.0), 0.0).r * 9.42;
    float lit = smoothstep(0.15, 0.85, v.g);
    vec3 drift = vec3(cos(ang), -0.12, sin(ang)) * mix(4.0, 26.0, lit);   // (y is down: it rises a little)
    vec2 gd = v.ba * 2.0 - 1.0;
    vec3 gust = rk_base_dir(vec3(gd.x, 0.0, gd.y)) * mix(25.0, 130.0, lit);
    vec3 q0 = p - drift * (f0 * T) - gust * uFogC.y;
    vec3 q1 = p - drift * (f1 * T) - gust * uFogC.z + vec3(517.0, 211.0, 333.0);
    return mix(rk_fog_layer(q1, near, w), rk_fog_layer(q0, near, w), w0);
}
// Gunfire (gunfire_air on the CPU): the air Lara's shots have moved and warmed, for a few seconds after each. uFogE x
// how many entries: each a bullet's wake or a muzzle's puff (shots close together share one puff), 3 vec4: [0] xyz
// where it starts (the muzzle), w its age (s); [1] xyz the way the bullet went, w how far it flew; [2] a wake: x its
// strength Q (units), y the bullet's speed (units/s), z the mist its heat dries H (g/m^3 units^2), w 0; a puff: x how
// far it gets forward (units at 1 s), y how far it rises (units at 1 s), z the mist its heat dries V (g/m^3 units^3),
// w its smoke S (how much light it takes out: units^2, more than 0).
uniform vec4 uShot[48];
// E1(x) + ln(x): the exponential integral less its pole at 0 (Abramowitz & Stegun 5.1.53 below 1, 5.1.56 above)
float rk_e1l(float x) {
    if (x < 1.0)
        return ((((0.00107857 * x - 0.00976004) * x + 0.05519968) * x - 0.24991055) * x + 0.99999193) * x - 0.57721566;
    return exp(-x) / x * ((x + 2.334733) * x + 0.250621) / ((x + 3.330657) * x + 1.681534) + log(x);
}
// How gunfire has changed the air at p: xyz how far it moved it (the air now at p was at p - xyz), w the stretch it
// has stirred it over (units: its clumps are mixed there, as the noise's mip levels average them); dm.x how much of
// the mist's water its heat has evaporated there (g/m^3; rk_frox_at takes it out of the fog), dm.y the powder smoke
// there (how much light it takes out a unit, as the fog's thickness).
//   * the bullet's wake: its drag hands the air on its line momentum (Cd A U / 2 a unit of length, over the air's
//     density), which spreads out sideways by turbulent diffusion (eddy viscosity nu); the air r from the line has
//     moved x(r, t) = Q (E1(r^2/c^2) - E1(r^2/r0^2)) along it, Q = Cd A U / (8 pi nu), c^2 = r0^2 + 4 nu t, t counted from
//     when the bullet went by (it flies at U: the wake runs out along the path behind it); it is stirred over
//     sqrt(2 nu t) near the line. The drag's work ends up as heat in the wake, which dries the mist it spreads through
//     (the water it took spreads as the heat does: H / (pi c^2) e^(-r^2/c^2));
//   * the muzzle's puff: the powder gas leaves the barrel as a turbulent puff that takes in the air around and carries
//     it along; such a puff gets X(t) = c (I / rho)^(1/4) t^(1/4) from the muzzle (I: the gas's momentum) and is about
//     0.3 X across: the air in it has come from the muzzle, well stirred. Its heat dries the mist it takes in and makes
//     it a thermal that rises Z(t) = (3 / (2 pi a^3))^(1/4) B^(1/4) t^(1/2) (B: its buoyancy, a = 0.25: it is a Z
//     across), and the cave's own slow stirring (kappa) spreads it further. It carries the powder's smoke, which is
//     what of a shot shows in the air: S spread over the puff, S e^(-g^2) / (pi^(3/2) R^3) a unit (through its middle:
//     S / (pi R^2)), and dragged along by the wakes of the bullets that went through it.
// The wakes fade into the drifting clumps over their last second, the puffs (dried out, risen and spread thin by then)
// over a second and a half.
vec4 rk_shot(vec3 p, out vec2 dm) {
    vec4 r = vec4(0.0);
    dm = vec2(0.0);
    int n = int(uFogE.x + 0.5);
    // 0.04 m^2/s in units^2/s; the wake's first width (8 units), squared; the cave's air: 0.01 m^2/s
    const float nu = 7569.0, r02 = 64.0, kappa = 1892.0;
    for (int i = 0; i < n; ++i) {   // the bullets' wakes
        vec4 A = uShot[3 * i], B = uShot[3 * i + 1], K = uShot[3 * i + 2];
        if (K.w > 0.5) continue;
        vec3 rel = p - A.xyz;
        float fw = 1.0 - smoothstep(1.2, 2.2, A.w);
        float s = clamp(dot(rel, B.xyz), 0.0, B.w);
        float t = A.w - s / K.y;
        if (t > 0.0 && fw > 0.0) {
            vec3 off = rel - B.xyz * s;
            float r2 = dot(off, off), c2 = r02 + 4.0 * nu * t;
            if (r2 < 9.0 * c2) {
                float x = r2 / c2, e = exp(-x);
                r.xyz += B.xyz * (fw * K.x * (rk_e1l(x) - rk_e1l(r2 / r02) + log(c2 / r02)));
                float m = fw * e;
                r.w += m * m * 2.0 * nu * t;
                dm.x += fw * K.z * e / (3.14159265 * c2);
            }
        }
    }
    vec3 wake = r.xyz;   // (the smoke here came from p - wake)
    for (int i = 0; i < n; ++i) {   // the muzzles' puffs
        vec4 A = uShot[3 * i], B = uShot[3 * i + 1], K = uShot[3 * i + 2];
        if (K.w < 0.5) continue;
        float fp = 1.0 - smoothstep(3.5, 5.0, A.w);
        float X = min(K.x * (pow(A.w + 0.002, 0.25) - 0.2115), B.w);   // (from t = 2 ms: the gas is out)
        float Z = K.y * sqrt(A.w);
        float a = 4.0 + 0.3 * X, b = 0.25 * Z;
        float R2 = a * a + b * b + 4.0 * kappa * A.w;
        vec3 mv = B.xyz * X - vec3(0.0, Z, 0.0);   // (y is down)
        vec3 dc = p - wake - A.xyz - mv;
        float g2 = dot(dc, dc) / R2;
        if (g2 < 9.0 && fp > 0.0) {
            float e = exp(-g2), g = fp * e;
            r.xyz += mv * g;
            r.w += 0.36 * R2 * g * g;
            vec2 per = fp * e / (5.5683280 * R2 * sqrt(R2)) * K.zw;   // (pi^(3/2) R^3)
            dm += per;
        }
    }
    return vec4(r.xyz, sqrt(r.w));
}
vec3 rk_shot_move(vec3 p) {
    vec2 dm;
    return rk_shot(p, dm).xyz;
}
)GLSL";

// The fog put onto a pixel (f: rk_air's answer). mode: 0 premultiplied colour, 1 opaque, 2 added light (it fades
// to black), 3 multiplied (it fades to white), 4 added light that the game's own fog fades too (fog_blend); the
// draw's own blending (uFogN.w) wins over the game's line.
const char* const kFogApply = R"GLSL(
vec4 rk_fog_apply(vec4 d, vec4 f, int mode) {
    // (1: an opaque draw, whatever the texture's alpha: the snow textures' is near 0, and taken as premultiplied the
    // snow got no fog light, only darker, beside faces that did)
    if (uFogN.w > 0.5) mode = int(uFogN.w + 0.5);
    if (mode == 0) d.xyz = d.xyz * f.a + f.rgb * d.w;
    else if (mode == 1) d.xyz = d.xyz * f.a + f.rgb;
    else if (mode == 2 || mode == 4) d.xyz *= f.a;
    else d.xyz = mix(vec3(d.w), d.xyz, f.a);
    return d;
}
)GLSL";

// The air as everything that draws the world takes it (rooms, grass, Lara, creatures, items, effects): the froxel
// volume (below) looked up at the pixel's place on the screen and its distance from the eye, one filtered lookup per
// pixel, so the fog and the light shafts are the same smooth field on every surface, whatever its triangles. Beyond the
// volume's far end the haze goes on alone, worked out here.
const char* const kFroxUse =
#include "torch_beam.inl" // JOY torch
R"GLSL(
uniform vec4 uFogA;          // x haze, w on
uniform vec4 uFogB;          // rgb the fog's colour, w how much the air's light shows in it
uniform vec4 uFogN;          // w how the draw blends (rk_fog_apply)
uniform sampler3D uFrox;     // the air integrated from the eye: rgb the light it puts in, a what gets through
uniform vec4 uFroxO;         // the viewport it was made for: x y its corner, z w its size (pixels)
uniform vec4 uFroxD;         // x its near end, y log(far / near), z slices, w 1 when it is there
uniform vec4 uFlashP;        // chest flashlight: xyz world pos, w power (0 off .. 1 full)
uniform vec4 uFlashD;        // chest flashlight: xyz unit beam direction, w ray hit distance (<0: pos valid, light off)
uniform vec4 uGuard[2];
)GLSL"
#include "lamp_light.inl"
R"GLSL(
vec3 rk_flash_obj(vec3 wp) {
    vec3 res = vec3(0.0);
    if(uGuard[0].w>0.){
        vec3 face=cross(dFdx(wp),dFdy(wp));
        res=guard_light(wp,face*inversesqrt(max(dot(face,face),1e-12)),uGuard[0],uGuard[1])*.65;
    }
    vec3 to_p = wp - uFlashP.xyz;
    float d = length(to_p);
    // Soft character fill around Lara so she stays readable instead of a dark backlit silhouette. The same with the
    // lamp on or off: it lights her from every side, and growing with the lamp it lit her back, hair and arms.
    if (uFlashP.w > 0.001 || uFlashD.w < -0.5) {
        float lara_zone = 1.0 - smoothstep(130.0, 290.0, d);
        if (lara_zone > 0.001) {
            float fill = lara_zone * 0.34;
            res += vec3(0.98, 0.96, 0.92) * fill;
        }
    }
    if (uFlashP.w <= 0.001 || d < 55.0 || d > (uHalogen!=0 ? 19530. : 4340.)) return res;
    float ca = dot(to_p / d, uFlashD.xyz);
    if (ca < 0.56) return res;
    // Broad, even cave-exploring beam (gentle center lift, no harsh overexposed hotspot)
    float beam = smoothstep(0.56, 0.89, ca) * 0.62 + smoothstep(0.84, 0.985, ca) * 0.22;
    float eff_d = max(d, 360.0);
    float att = (1.0 / (1.0 + (eff_d * 0.00046) * (eff_d * 0.00046))) * (1.0 - smoothstep(3200.0, 4340.0, d));
    float nf = smoothstep(65.0, 165.0, d);
    float occ = 1.0 - smoothstep(uFlashD.w + 96., uFlashD.w + 224., d);
    vec3 col = mix(vec3(1.00, 0.93, 0.82), vec3(1.03, 0.99, 0.92), smoothstep(0.76, 0.95, ca));
    vec3 fl = col * (beam * att * nf * occ * uFlashP.w * 1.15);
    fl += vec3(1.,.75,.46)*(2.4*torch_hot(ca,d/434.)*nf*occ*uFlashP.w); // JOY torch
    return res + fl / (vec3(1.0) + fl * 0.45);
}
vec3 rk_flash_surf(vec3 wp, vec3 n, vec3 fn, vec3 cur_light) {
    if (uFlashP.w <= 0.001) return vec3(0.0);
    vec3 to_p = wp - uFlashP.xyz;
    float d = length(to_p);
    if (d > (uHalogen!=0 ? 19530. : 4340.)) return vec3(0.0);
    vec3 v = to_p / max(d, 1.0);
    float ca = dot(v, uFlashD.xyz);
    if (ca < 0.54) return vec3(0.0);
    // Broad, even illumination profile with soft highlight shoulder so close walls/snow never overexpose
    float beam = smoothstep(0.54, 0.88, ca) * 0.66 + smoothstep(0.83, 0.985, ca) * 0.22
               + exp(-pow((ca - 0.72) * 14.0, 2.0)) * 0.04;
    float eff_d = max(d, 380.0);
    float att = (1.0 / (1.0 + (eff_d * 0.00045) * (eff_d * 0.00045))) * (1.0 - smoothstep(3200.0, 4340.0, d));
    float occ = 1.0 - smoothstep(uFlashD.w + 96., uFlashD.w + 224., d);
    float ndl = max(dot(n, -v), 0.0);
    float fndl = smoothstep(-0.14, 0.26, dot(fn, -v));
    float lit = (ndl * 0.82 + 0.18 * fndl) * fndl;
    vec3 col = mix(vec3(1.00, 0.92, 0.80), vec3(1.03, 0.99, 0.92), smoothstep(0.75, 0.95, ca));
    vec3 fl = col * (beam * att * occ * lit * uFlashP.w * 1.25);
    fl += vec3(1.,.75,.46)*(3.8*torch_hot(ca,d/434.)*lit*occ*uFlashP.w); // JOY torch
    return fl / (vec3(1.0) + max(cur_light, vec3(0.0)) * 0.55 + fl * 0.40);
}
vec4 rk_air(vec3 rel) {
    if (uFogA.w < 0.5 || uFroxD.w < 0.5) return vec4(0.0, 0.0, 0.0, 1.0);
    float d = length(rel);
    vec2 uv = (gl_FragCoord.xy - uFroxO.xy) / uFroxO.zw;
    float t = log(max(d, uFroxD.x) / uFroxD.x) / uFroxD.y * uFroxD.z;   // slices from the eye (texel k: up to k + 1)
    vec4 f = textureLod(uFrox, vec3(uv, clamp((t - 0.5) / uFroxD.z, 0.0, 1.0)), 0.0);
    float far = uFroxD.x * exp(uFroxD.y);
    if (d > far) {   // further on: the haze alone
        float st = exp(-uFogA.x * 0.14e-4 * (d - far));
        f.rgb += f.a * (1.0 - st) * uFogB.rgb * (0.015 + 0.2 * uFogB.w);
        f.a *= st;
    }
    return f;
}
)GLSL";

// The froxel volume (the way modern engines draw fog and light shafts, after Wronski 2014 and Hillaire 2015): cells
// that follow the camera, a grid over the screen by slices of distance from the eye (closer together near it), worked
// out once a frame before the world is drawn. Pass 1, each cell: how thick the air is there (haze, the mist over the
// floors, the drifting wisps, as they move) and the light it scatters toward the eye (the air's own light from the
// rooms, and the main light where the game's shadow map says it reaches: the shafts, cut by walls, pillars and Lara).
// Pass 2, each cell: that integrated from the eye to the cell's far side (light gathered, light getting through).
// Both draw one triangle into every slice at once (the geometry shader picks the slice).
const char* const kFroxVs = R"GLSL(
#version 400 core
flat out int vSlice;
void main() {
    vec2 p = vec2(float((gl_VertexID & 1) * 4 - 1), float((gl_VertexID >> 1) * 4 - 1));
    gl_Position = vec4(p, 0.0, 1.0);
    vSlice = gl_InstanceID;
}
)GLSL";
const char* const kFroxGs = R"GLSL(
#version 400 core
layout(triangles) in;
layout(triangle_strip, max_vertices = 3) out;
flat in int vSlice[];
flat out int gSlice;
void main() {
    for (int i = 0; i < 3; ++i) {
        gl_Position = gl_in[i].gl_Position;
        gl_Layer = vSlice[0];
        gSlice = vSlice[0];
        EmitVertex();
    }
    EndPrimitive();
}
)GLSL";
// (after kShadowDecl, uViewMatrix / uProjMatrix and kFog)
const char* const kFroxAt = R"GLSL(
// The air at distance d along dir (cam: the eye): rgb the light it scatters toward the eye, a how thick it is. w: the
// stretch of air the point stands for (rk_fog_layer).
vec4 rk_frox_at(vec3 dir, vec3 cam, float d, float w) {
    vec3 p = cam + dir * d;
    vec4 v = rk_fog_vol(p);
    float n = 0.5;
    vec2 dm = vec2(0.0);
    if (d < 2.5 * uFogC.w) {
        // what gunfire did to the air here: moved it, stirred it (mixed over sh.w), dried it, smoked it
        vec4 sh = rk_shot(p, dm);
        n = rk_fog_n(p - sh.xyz, 1.0 - smoothstep(0.4 * uFogC.w, uFogC.w, d), v, sqrt(w * w + sh.w * sh.w));
    }
    float gusty = 1.0 + 0.6 * uFogE.w * smoothstep(0.15, 0.85, v.g);
    float roof = uFogF.z + uFogF.w > 0.0 ? rk_roof(p) : 0.0;
    // (thinner than it first was: up close the textures must still read through it; it builds up with distance)
    float sig = uFogA.x * (1.0 - uFogF.z * roof) * 0.14e-4 + uFogA.y * 0.42e-3 * v.r * (0.25 + 1.5 * n * n)
              + uFogA.z * 0.16e-3 * smoothstep(0.56, 0.82, n) * (0.12 + v.r) * gusty;
    // what the shots' heat evaporated: the water the mist holds here, from how thick it is (fog's droplets, Kunkel
    // 1984: extinction 144.7 LWC^0.88 a km, LWC in g/m^3; a unit is 1/435 m), less that, as thick as what is left
    if (dm.x > 0.0) {
        float lwc = pow(sig * (435000.0 / 144.7), 1.0 / 0.88);
        sig *= pow(max(1.0 - dm.x / max(lwc, 1e-6), 0.0), 0.88);
    }
    sig += dm.y;   // and the powder smoke they left, lit as the mist is
    // lit by the air's light there (the rooms' ambient and lights): squared, so a dark cave keeps a dark fog and only
    // where the light comes in does the air glow
    vec3 L = sig * uFogB.rgb * (0.015 + 0.8 * uFogB.w * v.g * v.g) * (1.0 + 0.2 * v.r);
#if RK_Q >= 1 && (RK_CUT & 2) == 0
    // the shafts: dust lit by the main light where it gets there, brighter looking toward the light
    vec4 Lp = uLightPos[0];
    if (uFogS.w > 0.0 && d < uFogF.y && dot(uLightCol[0].xyz, vec3(1.0)) > 0.0) {
        vec3 q = dir * d;   // (from the eye, as the shadow map takes it)
        float vis = rk_lit(q);
        if (vis > 0.0) vis *= rk_air_reach(p, Lp.w > 0.5 ? cam + Lp.xyz : Lp.xyz, Lp.w > 0.5);
        if (vis > 0.0) {
            vec3 l = Lp.w > 0.5 ? Lp.xyz - q : Lp.xyz;
            float dl = max(length(l), 1.0);
            l /= dl;
            float R = Lp.w > 0.5 ? max(3000.0, 0.8 * length(Lp.xyz)) : 1.0;
            float att = Lp.w > 0.5 ? 1.0 / (1.0 + dl * dl / (R * R)) : 1.0;
            // dust scatters forward: the beams show looking toward the light and hardly at all across it (a weak
            // isotropic part keeps them from vanishing); lit air everywhere was a grey veil over the whole cave
            float cs = max(dot(l, dir), 0.0);
            float c2 = cs * cs, c4 = c2 * c2;
            float ph = 0.05 + 1.8 * c4 * c4;
            float st = 0.7 + 0.6 * textureLod(uFogNoise, (p - l * dot(p, l)) * (1.0 / 7000.0), rk_noise_lod(w, 7000.0)).r;
            float lum = clamp(dot(uLightCol[0].xyz, vec3(0.3, 0.5, 0.2)), 0.25, 1.5);
            L += uFogS.rgb * (uFogS.w * (1.0 - uFogF.w * roof) * uFogF.x * 0.55 * lum * vis * att * ph * st * st) *
                 (1.0 - smoothstep(0.8 * uFogF.y, uFogF.y, d));
        }
    }
#endif
    // chest-mounted flashlight volumetric cone cutting through the cave mist
    if (uFlashP.w > 0.001) {
        vec3 fp = p - uFlashP.xyz;
        float fd = length(fp);
        float fmax = min(uFlashD.w + 200., uHalogen!=0 ? 19530. : 4340.);
        if (fd > 24.0 && fd < fmax) {
            float ca = dot(fp / fd, uFlashD.xyz);
            if (ca > 0.64) {
                float cone = smoothstep(0.66, 0.90, ca) * 0.62 + smoothstep(0.86, 0.985, ca) * 0.24;
                float att = (1.0 / (1.0 + (fd * 0.00095) * (fd * 0.00095))) * (1.0 - smoothstep(fmax * 0.55, fmax, fd));
                float nf = smoothstep(45.0, 170.0, fd);
                float phase = 0.72 + 0.45 * (1.0 - abs(dot(dir, uFlashD.xyz)) * 0.5);
                float scatter = (sig * 0.72 + 0.00018) * (cone * att + .18*torch_hot(ca,fd/434.)) * nf * phase * uFlashP.w;
                L += mix(vec3(1.,.95,.86),vec3(1.,.75,.46),float(uHalogen)) * (scatter * 0.92);
            }
        }
    }
    return vec4(L, sig);
}
)GLSL";
const char* const kFroxScatter = R"GLSL(
uniform mat4 uFroxIP;    // the projection, inverted
uniform vec4 uFroxD;     // x near end, y log(far / near), z slices
uniform vec4 uFroxC;     // x y cells across the screen, z w a cell's width and height at 1 unit from the eye
flat in int gSlice;
out vec4 fragColor;
void main() {
    vec2 uv = gl_FragCoord.xy / uFroxC.xy;
    vec4 c = uFroxIP * vec4(uv * 2.0 - 1.0, 1.0, 1.0);
    c.xyz /= c.w;
    vec3 dir = normalize(c.x * uViewMatrix[0].xyz + c.y * uViewMatrix[1].xyz + c.z * uViewMatrix[2].xyz);
    vec3 cam = vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);
    float k = float(gSlice);
    float d0 = gSlice == 0 ? 0.0 : uFroxD.x * exp(uFroxD.y * k / uFroxD.z);
    float d1 = uFroxD.x * exp(uFroxD.y * (k + 1.0) / uFroxD.z);
    // A cell is what its whole slice holds, not what one point in it happens to catch: the cells stay with the camera,
    // so while it moves their points slide through the air, and with one point a cell the clumps flickered in and out
    // (the fog seemed to boil while Lara ran and sat still while she stood). Two points, a quarter and three quarters
    // through the slice, each taking the noise averaged over its half of the slice or the cell's width (the clumps
    // flattened as the noise is: y 1.8 times), whichever is more.
    float dm = 0.5 * (d0 + d1);
    float w = max(0.5 * (d1 - d0) * length(dir * vec3(1.0, 1.8, 1.0)), dm * max(uFroxC.z, 1.8 * uFroxC.w));
    fragColor = 0.5 * (rk_frox_at(dir, cam, mix(d0, d1, 0.25), w) + rk_frox_at(dir, cam, mix(d0, d1, 0.75), w));
}
)GLSL";
const char* const kFroxIntegrate = R"GLSL(
#version 400 core
uniform sampler3D uFroxS;   // pass 1's cells
uniform vec4 uFroxD;
flat in int gSlice;
out vec4 fragColor;
void main() {
    ivec2 c = ivec2(gl_FragCoord.xy);
    vec3 S = vec3(0.0);
    float T = 1.0;
    for (int j = 0; j <= gSlice; ++j) {
        vec4 f = texelFetch(uFroxS, ivec3(c, j), 0);
        float d0 = j == 0 ? 0.0 : uFroxD.x * exp(uFroxD.y * float(j) / uFroxD.z);
        float d1 = uFroxD.x * exp(uFroxD.y * float(j + 1) / uFroxD.z);
        float dt = d1 - d0;
        float st = exp(-f.a * dt);
        S += T * (f.a > 1e-7 ? f.rgb * ((1.0 - st) / f.a) : f.rgb * dt);
        T *= st;
    }
    fragColor = vec4(S, T);
}
)GLSL";
// Single-pass compute froxel volume (used whenever GL_ARB_compute_shader + GL_ARB_shader_image_load_store are present,
// e.g. Intel Arc): one thread per (x, y) column marches slices 0..D-1 once (O(D) instead of O(D^2)), with no geometry
// shader and no intermediate 3D scatter render target.
const char* const kFroxCsBody = R"GLSL(
layout(local_size_x = 8, local_size_y = 8) in;
layout(rgba16f, binding = 0) writeonly uniform image3D uFroxOut;
uniform mat4 uFroxIP;
uniform vec4 uFroxD;   // x near end, y log(far / near), z slices
uniform vec4 uFroxC;   // x y cells across the screen, z w a cell's width and height at 1 unit from the eye
void main() {
    ivec2 ci = ivec2(gl_GlobalInvocationID.xy);
    int slices = int(uFroxD.z + 0.5);
    if (ci.x >= int(uFroxC.x + 0.5) || ci.y >= int(uFroxC.y + 0.5) || slices <= 0) return;
    vec2 uv = (vec2(ci) + 0.5) / uFroxC.xy;
    vec4 c = uFroxIP * vec4(uv * 2.0 - 1.0, 1.0, 1.0);
    c.xyz /= c.w;
    vec3 dir = normalize(c.x * uViewMatrix[0].xyz + c.y * uViewMatrix[1].xyz + c.z * uViewMatrix[2].xyz);
    vec3 cam = vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);
    float dir_flat = length(dir * vec3(1.0, 1.8, 1.0));
    float cell_flat = max(uFroxC.z, 1.8 * uFroxC.w);
    float stepMul = exp(uFroxD.y / uFroxD.z);
    float d0 = 0.0, d1 = uFroxD.x * stepMul;
    vec3 S = vec3(0.0);
    float T = 1.0;
    for (int k = 0; k < slices; ++k) {
        float dm = 0.5 * (d0 + d1);
        float dt = d1 - d0;
        float w = max(0.5 * dt * dir_flat, dm * cell_flat);
        vec4 f = 0.5 * (rk_frox_at(dir, cam, mix(d0, d1, 0.25), w) + rk_frox_at(dir, cam, mix(d0, d1, 0.75), w));
        float st = exp(-f.a * dt);
        S += T * (f.a > 1e-7 ? f.rgb * ((1.0 - st) / f.a) : f.rgb * dt);
        T *= st;
        imageStore(uFroxOut, ivec3(ci, k), vec4(S, T));
        d0 = d1;
        d1 = d0 * stepMul;
    }
}
)GLSL";

// The picture's finish (the post-processing of modern games), drawn over the world once it is done and before the
// game's HUD: ambient occlusion from the depth (the light kept out of creases, corners, under ledges and around Lara's
// feet), bloom (bright light glowing softly past its edges), contrast-adaptive sharpening of the whole picture (AMD's
// CAS), grading toward the level's own air and light (the shadows take its colour, the highlights its light's), a
// little more colour and contrast, a vignette and a fine film grain. Every pass draws one triangle over its target.
const char* const kPostVs = R"GLSL(
#version 400 core
out vec2 vUV;
void main() {
    vec2 p = vec2(float((gl_VertexID & 1) * 4 - 1), float((gl_VertexID >> 1) * 4 - 1));
    vUV = p * 0.5 + 0.5;
    gl_Position = vec4(p, 0.0, 1.0);
}
)GLSL";
// the occlusion, half size: around each point a spiral of samples in its half sphere, as far as the radius
const char* const kPostAo = R"GLSL(
#version 400 core
uniform sampler2D uDep;
uniform mat4 uP, uIP;
uniform vec4 uAo;     // x radius (units), y samples, z where it fades out (units)
uniform vec4 uRes;    // xy one full-size pixel (uv)
in vec2 vUV;
out vec4 fragColor;
vec3 rk_vpos(vec2 uv) {
    float d = textureLod(uDep, uv, 0.0).r;
    vec4 v = uIP * vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
    return v.xyz / v.w;
}
void main() {
    float d = textureLod(uDep, vUV, 0.0).r;
    if (d >= 0.99999) { fragColor = vec4(1.0); return; }
    vec3 P = rk_vpos(vUV);
    float lp = length(P);
    // (past where it fades out: none, and no work. A face seen edge on far out, a wave's crest over its trough, gave
    // no normal: not a number, which the blur spread into black blots over the sea)
    if (!(lp < uAo.z)) { fragColor = vec4(1.0); return; }
    vec3 px = rk_vpos(vUV + vec2(uRes.x * 2.0, 0.0)) - P, nx = P - rk_vpos(vUV - vec2(uRes.x * 2.0, 0.0));
    vec3 py = rk_vpos(vUV + vec2(0.0, uRes.y * 2.0)) - P, ny = P - rk_vpos(vUV - vec2(0.0, uRes.y * 2.0));
    vec3 cr = cross(dot(px, px) < dot(nx, nx) ? px : nx, dot(py, py) < dot(ny, ny) ? py : ny);   // (not across edges)
    float cl = dot(cr, cr);
    if (!(cl > 1e-12 && cl < 1e30)) { fragColor = vec4(1.0); return; }
    vec3 N = cr * inversesqrt(cl);
    if (dot(N, P) > 0.0) N = -N;   // toward the eye
    float a0 = 6.2831853 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    vec3 T = normalize(cross(N, abs(N.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
    vec3 B = cross(N, T);
    float R = uAo.x;
    int n = int(uAo.y);
    float occ = 0.0;
    for (int i = 0; i < 16; ++i) {
        if (i >= n) break;
        float f = (float(i) + 0.5) / float(n);
        float ang = a0 + float(i) * 2.39996;   // (the golden angle)
        float rr = sqrt(f);
        vec3 s = P + (T * (cos(ang) * rr) + B * (sin(ang) * rr) + N * sqrt(max(1.0 - f, 0.0))) * (R * (0.15 + 0.85 * f * f));
        vec4 c = uP * vec4(s, 1.0);
        vec2 suv = c.xy / c.w * 0.5 + 0.5;
        if (any(lessThan(suv, vec2(0.0))) || any(greaterThan(suv, vec2(1.0)))) continue;
        vec3 q = rk_vpos(suv);
        float lq = length(q);
        if (!(lq < 1e30)) continue;   // (the sky's depth)
        float range = 1.0 - smoothstep(0.6 * R, 2.0 * R, abs(lp - lq));
        occ += step(0.03 * R, length(s) - lq) * range;   // (what is drawn there stands in front of the sample)
    }
    float ao = 1.0 - occ / float(max(n, 1));
    fragColor = vec4(mix(1.0, ao, 1.0 - smoothstep(0.5 * uAo.z, uAo.z, lp)), 0.0, 0.0, 1.0);
}
)GLSL";
// the occlusion smoothed, 4 x 4, across what lies at about the same distance only
const char* const kPostBlur = R"GLSL(
#version 400 core
uniform sampler2D uAoTex;
uniform sampler2D uDep;
uniform mat4 uIP;
uniform vec4 uRes;    // zw one half-size pixel (uv)
in vec2 vUV;
out vec4 fragColor;
float rk_vd(vec2 uv) {
    float d = textureLod(uDep, uv, 0.0).r;
    vec4 v = uIP * vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
    return length(v.xyz / v.w);
}
void main() {
    float z0 = rk_vd(vUV), s = 0.0, w = 0.0;
    for (int y = -2; y <= 1; ++y)
        for (int x = -2; x <= 1; ++x) {
            vec2 uv = vUV + (vec2(float(x), float(y)) + 0.5) * uRes.zw;
            float k = exp(-abs(rk_vd(uv) - z0) / max(z0 * 0.03, 6.0)), o = textureLod(uAoTex, uv, 0.0).r;
            if (!(k >= 0.0 && k <= 1.0 && o >= 0.0 && o <= 1.0)) continue;   // (the sky's depth: nothing)
            s += o * k;
            w += k;
        }
    fragColor = vec4(w > 1e-4 ? s / w : 1.0, 0.0, 0.0, 1.0);
}
)GLSL";
// bloom: what is brighter than the threshold (a soft knee), half size; then down the chain (Kawase's dual filter);
// then up again, each level added onto the next larger one (a tent)
const char* const kPostBright = R"GLSL(
#version 400 core
uniform sampler2D uCol;
uniform vec4 uBloom;   // x threshold, y knee
in vec2 vUV;
out vec4 fragColor;
void main() {
    vec3 c = textureLod(uCol, vUV, 0.0).rgb;
    float br = max(c.r, max(c.g, c.b));
    float soft = clamp(br - uBloom.x + uBloom.y, 0.0, 2.0 * uBloom.y);
    soft = soft * soft / (4.0 * uBloom.y + 1e-4);
    fragColor = vec4(c * (max(soft, br - uBloom.x) / max(br, 1e-4)), 1.0);
}
)GLSL";
const char* const kPostDown = R"GLSL(
#version 400 core
uniform sampler2D uSrc;
uniform vec4 uRes;     // xy one source pixel (uv)
in vec2 vUV;
out vec4 fragColor;
void main() {
    vec3 c = textureLod(uSrc, vUV, 0.0).rgb * 4.0;
    c += textureLod(uSrc, vUV + uRes.xy * vec2(-1.0, -1.0), 0.0).rgb + textureLod(uSrc, vUV + uRes.xy * vec2(1.0, -1.0), 0.0).rgb;
    c += textureLod(uSrc, vUV + uRes.xy * vec2(-1.0, 1.0), 0.0).rgb + textureLod(uSrc, vUV + uRes.xy, 0.0).rgb;
    fragColor = vec4(c * 0.125, 1.0);
}
)GLSL";
const char* const kPostUp = R"GLSL(
#version 400 core
uniform sampler2D uSrc;
uniform vec4 uRes;     // xy one source pixel (uv), z weight
in vec2 vUV;
out vec4 fragColor;
void main() {
    vec2 t = uRes.xy;
    vec3 c = textureLod(uSrc, vUV, 0.0).rgb * 4.0;
    c += (textureLod(uSrc, vUV + vec2(t.x, 0.0), 0.0).rgb + textureLod(uSrc, vUV - vec2(t.x, 0.0), 0.0).rgb +
          textureLod(uSrc, vUV + vec2(0.0, t.y), 0.0).rgb + textureLod(uSrc, vUV - vec2(0.0, t.y), 0.0).rgb) * 2.0;
    c += textureLod(uSrc, vUV + t, 0.0).rgb + textureLod(uSrc, vUV - t, 0.0).rgb +
         textureLod(uSrc, vUV + vec2(t.x, -t.y), 0.0).rgb + textureLod(uSrc, vUV + vec2(-t.x, t.y), 0.0).rgb;
    fragColor = vec4(c * (uRes.z / 16.0), 1.0);
}
)GLSL";
// the pinholes: where the game's faces do not quite meet (a long edge beside two short ones), single pixels look
// through the crack at something far behind, a dark dot the grading then turns black. A pixel much farther than most
// of the pixels around it takes their colour.
// The sky haze first (uHaze.x 1: the sky was drawn again behind everything this frame, sky_capture): the shaders fade
// what is far toward one flat colour (rk_far_t of the surface left), so where the world ends against the sky dome its
// last faces showed as a pale band with a hard edge. Here the colour they faded toward gives way, by the same amount,
// to two colours: what the air took (1 - exp(-d / F)) becomes the sky's broad colour that way, the horizon's haze (a
// far hill goes pale and blue but stays a solid hill, as through real air: aerial perspective); what the edge of the
// drawn world took (the last stretch before the render distance) becomes the sky's own picture behind, so the world
// ends in the painted distance, not on a band.
const char* const kPostFix = R"GLSL(
#version 400 core
uniform sampler2D uCol;
uniform sampler2D uDep;
uniform sampler2D uSky;   // the sky behind everything (sRGB texture: reads linear)
uniform mat4 uIP;
uniform vec4 uRes;     // xy one pixel (uv)
uniform vec4 uHaze;    // x 1 on, y the fog distance, z the sky picture's mip level, w the sea's surface (world y; 0 none)
uniform vec4 uHazeE;   // xy where the drawn world's edge fades out, z the fog's falloff power, w the air colour's mip level
uniform vec4 uHazeC;   // rgb the game's fog colour (linear), w how far one sees by the town's own shaders (less than 0: she is not in it, and only the country beyond it goes by that)
uniform vec4 uHazeV[4];   // the game's view (rows: xyz the axes, w the eye's place)
uniform vec4 uHazeT;      // x how far the town is drawn (0: it is not)
uniform vec4 uHazeI;   // x how much the eye is indoors (0: uHaze and uHazeE are the fog as it is; then the shaders' fog
                       // reaches further or not at all, and here are the real ones:) y the fog distance, zw the edge
uniform sampler2D uFogLight;   // the town's fog as a body of air (city_fog_shaders.h): its light, what comes through it; and how far off that was seen
uniform sampler2D uFogFar;
uniform float uFogOn;
uniform sampler3D uAir;   // the rooms' air: 0 the rock, 0.63 indoors, 1 outdoors (1024 x 128 x 1024 units a texel)
uniform vec4 uAirO;    // its corner (world)
uniform vec4 uAirN;    // its texels
uniform vec4 uThin;    // the law of the air round the town (air_law.h)
in vec2 vUV;
out vec4 fragColor;
)GLSL" AIR_LAW R"GLSL(
// How much of the look along w (world, unit) up to d is still inside the building the eye is in: up to the first air
// that is outdoors. (A wall's own texels, a window's frame, count as inside; the last bit before the surface does not
// count: a wall between a room and the open has no thickness.)
float rk_in_len(vec3 w, float d) {
    vec3 k = vec3(1.0 / 1024.0, 1.0 / 128.0, 1.0 / 1024.0);
    vec3 o = (vec3(uHazeV[0].w, uHazeV[1].w, uHazeV[2].w) - uAirO.xyz) * k + vec3(0.0, 0.5, 0.0);
    vec3 v = w * k;
    ivec3 n = ivec3(uAirN.xyz + 0.5);
    float end = d - 48.0, a = 0.0, b = 0.0;
    for (int i = 0; i < 64; ++i) {
        if (b >= end) return d;
        a = b;
        b = min(b + 384.0, end);
        ivec3 c = ivec3(floor(o + v * b));
        if (any(lessThan(c, ivec3(0))) || any(greaterThanEqual(c, n))) return a;
        if (texelFetch(uAir, c, 0).r > 0.8) {
            for (int j = 0; j < 4; ++j) {
                float m = 0.5 * (a + b);
                if (texelFetch(uAir, ivec3(floor(o + v * m)), 0).r > 0.8) b = m; else a = m;
            }
            return b;
        }
    }
    return b;
}
)GLSL" CITY_FOG_OVER R"GLSL(
float rk_l(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
float rk_vd_d(vec2 uv, float d) {
    vec4 v = uIP * vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
    return length(v.xyz / v.w);
}
vec3 rk_dec(vec3 c) { return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c)); }
vec3 rk_enc(vec3 l) { return mix(l * 12.92, 1.055 * pow(l, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), l)); }
vec3 rk_fogged(vec3 c, float d) {
    if (uFogOn < 0.5) return c;
    vec4 f = fog_over(vUV, d);
    float grain = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5;
    return rk_enc(max(rk_dec(c) * f.a + f.rgb, vec3(0.0))) + grain * (1.0 - f.a) / 220.0;      // (wide even fields: no steps in them)
}
void main() {
    vec3 c0 = textureLod(uCol, vUV, 0.0).rgb;
    float d0 = textureLod(uDep, vUV, 0.0).r;
    if (d0 <= 1e-5) { fragColor = vec4(c0, rk_l(c0)); return; }
    float o = 0.0;   // (the sea drawn to the horizon, home_ocean.inl: this pixel on it)
    // (depth 1: the sky itself, nothing in front of it. The air's colour is the sky taken blurred, its broad colour,
    // or a pillar against the clouds showed them through itself; the far edge takes it sharp, the picture of the sea
    // going on where the faces end. Under the sea's surface both are taken sharp: the blur brought the bright sky over
    // the horizon down onto the water, a pale sheen under the sun.)
    if (d0 >= 0.9999999 && (uAtm[0].x > .5 || uHomeTime.x > 0.)) {
        vec3 ray = rk_look((uIP * vec4(vUV*2.-1.,.5,1.)).xyz);
        if (uAtm[0].x > .5) {   // (the sky by the hour and the weather: home_sky_glsl.h)
            float det = uHaze.x > .5 && uHaze.z > 0. ? rk_atm_detail(rk_dec(c0), textureLod(uSky, vUV, uHazeE.w - 2.).rgb) : 1.;
            c0 = rk_atm_sky(c0, ray, det);
            if (uHazeI.x < .5) c0 = rk_enc(rk_beam_on(rk_dec(c0), rk_beams(vec3(ray.x, -ray.y, ray.z), 60000.).rgb));
        } else
            c0 = rk_enc(max(vec3(0.),rk_clouds(rk_dec(c0),ray) + rk_stars(ray)));
        c0 = rk_fogged(c0, 2e7);
        c0 = rk_snowfall(c0,d0);
    c0 = rk_weather(c0,d0);
        fragColor = vec4(c0, rk_l(c0));
        return;
    }
    if (uHaze.x > 0.5 && d0 < 0.9999999) {
        vec3 fog = rk_horizon(uHazeC.rgb);
        vec4 v = uIP * vec4(vUV * 2.0 - 1.0, d0 * 2.0 - 1.0, 1.0);
        v.xyz /= v.w;
        float d = length(v.xyz);
        float wy = uHazeV[1].w + v.x * uHazeV[0].y + v.y * uHazeV[1].y + v.z * uHazeV[2].y;
        // the sea drawn to the horizon (home_ocean.inl), and what lies at its level: its own haze, thinner past the
        // drawn world's reach, and no edge there to fade into the sky's picture
        o = uOcean.x > 0.5 ? smoothstep(uOcean.y - 2200.0, uOcean.y - 1300.0, wy) : 0.0;
        // In the town its shaders have laid their own haze over the picture (city_shaders.h, finish): exactly that much of the fog's colour is changed
        // for the air's. By the shorter distance of the country it was more than there is, and roofs a street away stood in milk.
        // It ends where the town's own reach does, too: by the country's, which is a quarter of that, the sky was laid over every tower
        // further off than it, and they stood there like glass.
        vec2 plot = vec2(uHazeV[0].w + v.x * uHazeV[0].x + v.y * uHazeV[1].x + v.z * uHazeV[2].x,
                         uHazeV[2].w + v.x * uHazeV[0].z + v.y * uHazeV[1].z + v.z * uHazeV[2].z) / 1024.0 - vec2(-180.0, 488.0);
        // (from the quays' level: the town's own square, and the hill's behind it, which is as long and twice as wide)
        bool town = uHazeT.x > 0.0 && plot.x > 0.0 && plot.y > 0.0 && plot.y < 1024.0 && plot.x < (plot.y < 512.0 ? 512.0 : 1024.0);
        if (o > 0.0 && plot.y > -40.0 && plot.y < 330.0 && plot.x > 0.0) {      // the town's bay: only what really lies on the water of this hour (not the pier's legs, nor the sands)
            float k_ = clamp(max((plot.y - 112.0) / 46.0, (-34.0 - plot.y) / 46.0), 0.0, 1.0), high_ = uOcean.y - 434.0 * uHazeT.z * (1.0 - k_ * k_ * (3.0 - 2.0 * k_));
            o = smoothstep(high_ - mix(440.0, 2200.0, uHazeT.w), high_ - mix(190.0, 1300.0, uHazeT.w), wy);
        }
        float clear = uHazeC.w > 1.0 ? uHazeC.w : uHaze.y;
        float a = town ? air_left(air_way(d, 10240.0 - wy - uHazeV[1].w, uThin), uThin) : exp(-pow(d / clear, uHazeE.z));
        // Home's country from here (wide_air)
        float wide = !town && plot.x > 0.0 && plot.x < 512.0 && plot.y <= 0.0 && plot.y > -640.0 ? uHazeT.y : 0.0;
        a = mix(a, air_left(air_way(d, 10240.0 - wy - uHazeV[1].w, uThin), uThin), wide);
        a = mix(a, rk_ocean_a(d, uHaze.y, uHazeE.z), o);
        vec2 end_ = town ? vec2(.86, .98) * uHazeT.x : uHazeE.xy;
        float e = mix(end_.y > end_.x ? 1.0 - smoothstep(end_.x, end_.y, d) : 1.0, 1.0, max(o, wide));
        float ga = 1.0 - a, ge = a * (1.0 - e);
        // the eye indoors: what the shaders left out (or put in, on the way through a door) changed for the fog of the
        // stretch outdoors (c0 = the surface x av + the fog's colour x (1 - av))
        float av = a * e;
        if (uHazeI.x > 0.001) {
            vec3 w = vec3(dot(v.xyz, vec3(uHazeV[0].x, uHazeV[1].x, uHazeV[2].x)),
                          dot(v.xyz, vec3(uHazeV[0].y, uHazeV[1].y, uHazeV[2].y)),
                          dot(v.xyz, vec3(uHazeV[0].z, uHazeV[1].z, uHazeV[2].z))) / max(d, 1.0);
            float dout = max(d - uHazeI.x * rk_in_len(w, d), 0.0);
            a = town ? air_left(air_way(dout, 10240.0 - wy - uHazeV[1].w, uThin), uThin) : exp(-pow(dout / uHazeI.y, uHazeE.z));
            a = mix(a, air_left(air_way(dout, 10240.0 - wy - uHazeV[1].w, uThin), uThin), wide);
            a = mix(a, rk_ocean_a(dout, uHazeI.y, uHazeE.z), o);
            if (!town) e = mix(uHazeI.w > uHazeI.z ? 1.0 - smoothstep(uHazeI.z, uHazeI.w, d) : 1.0, 1.0, max(o, wide));
            ga = 1.0 - a;
            ge = a * (1.0 - e);
            c0 = rk_enc(max((rk_dec(c0) - fog * (1.0 - av)) * min(a * e / max(av, 1e-4), 1.0) +
                            fog * (ga + ge), vec3(0.0)));
        }
        // The country beyond the town (city_far.inl) keeps its own law of the air, which leaves far hills to be seen, and draws its depth
        // together at the end of the view: the true distance back out of it, then as much of the air's colour as that law has put there.
        float far_ = d, own = 1.0 - o;                       // how far it truly is; 1 what was painted without knowing of the clouds
        if (plot.x > 0.0 && plot.x < 1024.0 && plot.y > 512.0 && plot.y < 1024.0) own = 0.0;
        if (uAtm[9].w > 1.5 && o < 1.0) {
            vec4 last = uIP * vec4(0.0, 0.0, 1.0, 1.0);
            float end = .63 * abs(last.z / last.w), seen = max(abs(v.z), 1.0);
            float real = seen > end ? end * pow(max((end / .63 / seen - 1.0) / .5873, 1e-6), -1.4925) : seen;
            vec3 w = v.xyz * (real / seen);
            vec2 at = vec2(uHazeV[0].w + dot(w, vec3(uHazeV[0].x, uHazeV[1].x, uHazeV[2].x)),
                           uHazeV[2].w + dot(w, vec3(uHazeV[0].z, uHazeV[1].z, uHazeV[2].z))) / 1024.0;
            vec2 beyond = max(vec2(-180.0, -152.0) - at, at - vec2(332.0, 1000.0)), over = max(vec2(-180.0, 1000.0) - at, at - vec2(844.0, 1512.0));
            float downs = (1.0 - o) * step(0.0, min(max(beyond.x, beyond.y), max(over.x, over.y)));     // (exactly where its first field begins)
            float up = uHazeV[1].w + dot(w, vec3(uHazeV[0].y, uHazeV[1].y, uHazeV[2].y));
            float thick = 1.0 - air_left(air_way(length(w), 10240.0 - up - uHazeV[1].w, uThin), uThin);
            ga = mix(ga, thick, downs);
            ge *= 1.0 - downs; own *= 1.0 - downs; far_ = mix(d, length(w), downs);
        }
        if (ga + ge > 0.002) {
            float sea = uHaze.w != 0.0 ? smoothstep(uHaze.w - 48.0, uHaze.w + 48.0, wy) : 0.0;
            vec3 air = textureLod(uSky, vUV, uHazeE.w * (1.0 - sea)).rgb; vec4 beam = vec4(0.0, 0.0, 0.0, 1.0); float patch_ = 1.0;
            vec3 sky = ge > 0.002 ? textureLod(uSky, vUV, uHaze.z * (1.0 - sea)).rgb : air;
            if (uAtm[0].x > .5) {   // (the photograph as the air is now: the broad colour cheaply, the edge in full)
                vec3 ray = rk_look(v.xyz);
                air = rk_atm_haze(air, ray);
                beam = rk_beams(vec3(ray.x, -ray.y, ray.z), far_ / 434.0) * vec4(vec3(1.0 - uHazeI.x), 1.0);
                air = mix(min(air, ATM_AMB.rgb * .95), air, beam.w);
                if (own > 0.0 && uHazeI.x < 0.5) patch_ = mix(1.0, rk_cloud_patch(vec3(plot.x, (5120.0 - wy) / 1024.0, plot.y) * 2.35945, town ? uCloudSet[0].w : 1.0), own * (town ? smoothstep(26000.0, 70000.0, d) : 1.0));
                if (o > 0.0) air = mix(air, rk_ocean_air(ray), o);   // (the air over the sea: the horizon's)
                if (ge > 0.002) sky = rk_dec(rk_atm_sky(rk_enc(sky), ray, 1.));
                else sky = air;
            } else if (uHomeTime.x > 0.) {
                vec3 ray = rk_look(v.xyz);
                air = rk_clouds(air,ray);
                sky = rk_clouds(sky,ray) + (1.-sea)*rk_stars(ray);
            }
            // The game's fog out first, never below nothing: what was drawn without it (a far house's window frames and gutter)
            // came out less than black where the night's air is darker than that fog, and stood in the fog as black lines.
            c0 = rk_enc(rk_beam_on(max(rk_dec(c0) - (ga + ge) * fog, vec3(0.0)) * patch_ + max(ga * air + ge * sky, vec3(0.0)), beam.rgb));
        }
    }
    if (uFogOn > 0.5) c0 = rk_fogged(c0, d0 >= 0.9999999 ? 2e7 : rk_vd_d(vUV, d0));
    c0 = rk_snowfall(c0,d0);
    c0 = rk_weather(c0,d0);
    // A pixel can only have >= 5 of 8 neighbours closer than z0 - gap if at least 1 of its 4 cardinal neighbours has
    // strictly smaller raw depth. Checking raw cardinal depths first skips 99%+ of pixels with zero matrix math.
    float dW = textureLod(uDep, vUV - vec2(uRes.x, 0.0), 0.0).r;
    float dE = textureLod(uDep, vUV + vec2(uRes.x, 0.0), 0.0).r;
    float dS = textureLod(uDep, vUV - vec2(0.0, uRes.y), 0.0).r;
    float dN = textureLod(uDep, vUV + vec2(0.0, uRes.y), 0.0).r;
    int card = int(dW < d0 - 1e-6) + int(dE < d0 - 1e-6) + int(dS < d0 - 1e-6) + int(dN < d0 - 1e-6);
    // (the sea has no cracks: a trough behind a crest is no pinhole, and its neighbours' colours here are still without
    // the haze, the game's black fog)
    if (card < 1 || o > 0.0 || uFogOn > 0.5) { fragColor = vec4(c0, rk_l(c0)); return; }
    float z0 = rk_vd_d(vUV, d0), gap = max(32.0, z0 * 0.04);
    vec3 s = vec3(0.0);
    int n = 0;
    if (dW < d0 && rk_vd_d(vUV - vec2(uRes.x, 0.0), dW) < z0 - gap) { s += textureLod(uCol, vUV - vec2(uRes.x, 0.0), 0.0).rgb; ++n; }
    if (dE < d0 && rk_vd_d(vUV + vec2(uRes.x, 0.0), dE) < z0 - gap) { s += textureLod(uCol, vUV + vec2(uRes.x, 0.0), 0.0).rgb; ++n; }
    if (dS < d0 && rk_vd_d(vUV - vec2(0.0, uRes.y), dS) < z0 - gap) { s += textureLod(uCol, vUV - vec2(0.0, uRes.y), 0.0).rgb; ++n; }
    if (dN < d0 && rk_vd_d(vUV + vec2(0.0, uRes.y), dN) < z0 - gap) { s += textureLod(uCol, vUV + vec2(0.0, uRes.y), 0.0).rgb; ++n; }
    if (n >= 1) {
        const vec2 kDiag[4] = vec2[4](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(-1.0, 1.0), vec2(1.0, 1.0));
        for (int i = 0; i < 4; ++i) {
            if (n + (4 - i) < 5) break;
            vec2 uv = vUV + kDiag[i] * uRes.xy;
            float dd = textureLod(uDep, uv, 0.0).r;
            if (dd < d0 && rk_vd_d(uv, dd) < z0 - gap) { s += textureLod(uCol, uv, 0.0).rgb; ++n; }
        }
    }
    vec3 outc = n >= 5 ? s / float(n) : c0;
    fragColor = vec4(outc, rk_l(outc));
}
)GLSL";
// anti-aliasing (the edge search of FXAA's quality version, by its idea): where the brightness steps across a pixel, the
// edge's direction (along x or y), how far it runs both ways until it ends (in steps that grow), and from that how far
// this pixel lies along the stair: the colour is taken that far across the edge, so the stairs become a slope. Small
// single-pixel details are softened a little (y). The copy holds the stored (encoded) values: the brightness is as seen.
const char* const kPostAa = R"GLSL(
#version 400 core
uniform sampler2D uCol;
uniform vec4 uRes;     // xy one pixel (uv)
uniform vec4 uAa;      // x the least step that counts, y the share of the brightest neighbour's, z small details, w luma in .a
in vec2 vUV;
out vec4 fragColor;
float rk_l(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
float rk_lt(vec2 uv) {
    vec4 t = textureLod(uCol, uv, 0.0);
    return uAa.w > 0.5 ? t.a : rk_l(t.rgb);
}
void main() {
    vec2 px = uRes.xy;
    vec4 tM = textureLod(uCol, vUV, 0.0);
    vec3 cM = tM.rgb;
    float lM = uAa.w > 0.5 ? tM.a : rk_l(cM);
    float lS = rk_lt(vUV - vec2(0.0, px.y)), lN = rk_lt(vUV + vec2(0.0, px.y));
    float lW = rk_lt(vUV - vec2(px.x, 0.0)), lE = rk_lt(vUV + vec2(px.x, 0.0));
    float lo = min(lM, min(min(lS, lN), min(lW, lE))), hi = max(lM, max(max(lS, lN), max(lW, lE)));
    float range = hi - lo;
    if (range < max(uAa.x, hi * uAa.y)) { fragColor = vec4(cM, 1.0); return; }
    float lSW = rk_lt(vUV - px), lNE = rk_lt(vUV + px);
    float lNW = rk_lt(vUV + vec2(-px.x, px.y)), lSE = rk_lt(vUV + vec2(px.x, -px.y));
    float lSN = lS + lN, lWE = lW + lE;
    float cW = lSW + lNW, cS = lSW + lSE, cE = lSE + lNE, cN = lNE + lNW;
    float eh = abs(-2.0 * lW + cW) + abs(-2.0 * lM + lSN) * 2.0 + abs(-2.0 * lE + cE);
    float ev = abs(-2.0 * lN + cN) + abs(-2.0 * lM + lWE) * 2.0 + abs(-2.0 * lS + cS);
    bool horiz = eh >= ev;   // (the edge runs along x: the step is across y)
    float l1 = horiz ? lS : lW, l2 = horiz ? lN : lE;
    float g1 = l1 - lM, g2 = l2 - lM;
    bool steep1 = abs(g1) >= abs(g2);
    float gs = 0.25 * max(abs(g1), abs(g2));
    float stepLen = horiz ? px.y : px.x;
    float avg;
    if (steep1) { stepLen = -stepLen; avg = 0.5 * (l1 + lM); } else avg = 0.5 * (l2 + lM);
    vec2 uv = vUV;
    if (horiz) uv.y += stepLen * 0.5; else uv.x += stepLen * 0.5;
    vec2 off = horiz ? vec2(px.x, 0.0) : vec2(0.0, px.y);
    vec2 uv1 = uv - off, uv2 = uv + off;
    float e1 = rk_lt(uv1) - avg, e2 = rk_lt(uv2) - avg;
    bool r1 = abs(e1) >= gs, r2 = abs(e2) >= gs;
    if (!r1) uv1 -= off;
    if (!r2) uv2 += off;
    const float kStep[12] = float[12](1.0, 1.0, 1.0, 1.0, 1.0, 1.5, 2.0, 2.0, 2.0, 2.0, 4.0, 8.0);
    for (int i = 2; i < 12; ++i) {
        if (r1 && r2) break;
        if (!r1) e1 = rk_lt(uv1) - avg;
        if (!r2) e2 = rk_lt(uv2) - avg;
        r1 = abs(e1) >= gs;
        r2 = abs(e2) >= gs;
        if (!r1) uv1 -= off * kStep[i];
        if (!r2) uv2 += off * kStep[i];
    }
    float d1 = horiz ? vUV.x - uv1.x : vUV.y - uv1.y, d2 = horiz ? uv2.x - vUV.x : uv2.y - vUV.y;
    bool dir1 = d1 < d2;
    float span = d1 + d2;
    float pixOff = -min(d1, d2) / max(span, 1e-6) + 0.5;
    bool good = ((dir1 ? e1 : e2) < 0.0) != (lM < avg);   // (the end that is nearer steps the same way as here)
    float fin = good ? pixOff : 0.0;
    float la = (2.0 * (lSN + lWE) + cW + cE) / 12.0;   // small details: how far this pixel stands out of its 3 x 3
    float s1 = clamp(abs(la - lM) / range, 0.0, 1.0);
    float s2 = (-2.0 * s1 + 3.0) * s1 * s1;
    fin = max(fin, s2 * s2 * uAa.z);
    vec2 fuv = vUV;
    if (horiz) fuv.y += fin * stepLen; else fuv.x += fin * stepLen;
    fragColor = vec4(textureLod(uCol, fuv, 0.0).rgb, 1.0);
}
)GLSL";
// the frame-rate readout, over the finished frame: light text with a soft shadow on a dark glass plate (uTex: the
// text's coverage, drawn top down; uRes.xy one texel). Premultiplied: blended with ONE, ONE_MINUS_SRC_ALPHA.
const char* const kPostHud = R"GLSL(
#version 400 core
uniform sampler2D uTex; uniform vec4 uRes;
in vec2 vUV; out vec4 fragColor;
void main() {
    vec2 uv = vec2(vUV.x, 1.0 - vUV.y);
    float a = textureLod(uTex, uv, 0.0).g;
    float s = textureLod(uTex, uv - uRes.xy, 0.0).g;
    float back = max(0.42, 0.85 * s);
    fragColor = vec4(vec3(0.96, 0.94, 0.88) * a, a + (1.0 - a) * back);
}
)GLSL";
const char* const kPostUi = R"GLSL(
#version 400 core
uniform sampler2D uTex;
in vec2 vUV; out vec4 fragColor;
void main() {
    vec4 c = textureLod(uTex, vec2(vUV.x, 1.0 - vUV.y), 0.0);
    fragColor = vec4(c.bgr * c.a, c.a);
}
)GLSL";
// the finish, into the game's own framebuffer
const char* const kPostFinal = R"GLSL(
#version 400 core
uniform sampler2D uCol;
uniform sampler2D uAoTex;
uniform sampler2D uBloomTex;
uniform vec4 uGlass;
uniform vec4 uPost;    // x ambient occlusion, y bloom, z grading, w vignette
uniform vec4 uPost2;   // x sharpen, y grain, z seconds, w width / height
uniform vec4 uTintS;   // rgb the shadows' tint (the level's air, its brightness 1)
uniform vec4 uTintH;   // rgb the highlights' tint (its main light)
uniform vec4 uRes;     // xy one pixel (uv)
in vec2 vUV;
out vec4 fragColor;
void main() {
    vec3 c = textureLod(uCol, vUV, 0.0).rgb;
    // Pull from the actor to a virtual rain pane. Hold each drop in
    // glass space while the dolly moves, with a narrow refracted rim.
    if (uGlass.x >= 0.0) {
        float sec = uGlass.x, rack = smoothstep(1.4, 3.9, sec) * (1.0 - smoothstep(6.0, 9.5, sec));
        vec2 pane = vUV + vec2(min(sec, 10.0)*0.012, 0.0);
        vec3 soft = vec3(0.0);
        for (int i=0; i<16; ++i) {
            float a = 2.39996*float(i);
            vec2 d = vec2(cos(a)/uPost2.w,sin(a))*sqrt(float(i)+.5)*.0038*rack;
            soft += textureLod(uCol, clamp(vUV+d,0.001,0.999),0.0).rgb;
        }
        c = mix(c, soft/16.0, .95);
        for (int i=0; i<9; ++i) {
            float k=float(i), age=sec-1.25-k*.91;
            vec2 centre=vec2(fract(.52+k*.38197),.68+.16*sin(2.67*k)-.022*max(0.0,age-1.25));
            vec2 d=(pane-centre)*vec2(uPost2.w, .82);
            float r=(.007+.003*cos(k))*smoothstep(0.,.22,age);
            float edge=length(d)/max(.0001,r);
            if (age>0.0 && edge<1.25) {
                float f=1.0-smoothstep(.8,1.25,edge);
                vec3 glass=textureLod(uCol,clamp(vUV-4.2*d,0.001,0.999),0.0).rgb;
                c=mix(c,glass*.87+.08,f);
                c+=.48*f*smoothstep(.18,.87,edge)*max(0.,dot(d/r,vec2(-.45,.91)));
            }
        }
        // The near sash is intentionally out of focus at the start.
        float sash=abs(fract(pane.x*1.82+.13)-.5);
        c=mix(c*vec3(.88,.96,1.04)+vec3(.012,.019,.032),vec3(.065,.048,.041),
              .93*(1.-smoothstep(.015,.029+.015*(1.-rack),sash)));
    } else if (uPost2.x > 0.0) {   // CAS: sharpened by the cross around, the less the more contrast there is already
        vec3 a = textureLod(uCol, vUV - vec2(0.0, uRes.y), 0.0).rgb, b = textureLod(uCol, vUV - vec2(uRes.x, 0.0), 0.0).rgb;
        vec3 d = textureLod(uCol, vUV + vec2(uRes.x, 0.0), 0.0).rgb, e = textureLod(uCol, vUV + vec2(0.0, uRes.y), 0.0).rgb;
        vec3 mn = min(min(min(a, b), min(c, d)), e), mx = max(max(max(a, b), max(c, d)), e);
        vec3 amp = sqrt(clamp(min(mn, 1.0 - mx) / max(mx, vec3(1e-4)), 0.0, 1.0));
        vec3 w = amp * (-1.0 / mix(8.0, 5.0, clamp(uPost2.x * 0.5, 0.0, 1.0)));
        c = clamp((c + (a + b + d + e) * w) / (1.0 + 4.0 * w), 0.0, 1.0);
    }
    vec3 lin = pow(max(c, vec3(0.0)), vec3(2.2));
    lin *= mix(1.0, textureLod(uAoTex, vUV, 0.0).r, uPost.x);
    lin += pow(max(textureLod(uBloomTex, vUV, 0.0).rgb, vec3(0.0)), vec3(2.2)) * uPost.y;
    float lum = dot(lin, vec3(0.2126, 0.7152, 0.0722));
    float sw = 1.0 - smoothstep(0.0, 0.2, lum), hw = smoothstep(0.2, 0.8, lum);
    lin *= mix(vec3(1.0), uTintS.rgb, 0.32 * sw * uPost.z) * mix(vec3(1.0), uTintH.rgb, 0.18 * hw * uPost.z);
    lum = dot(lin, vec3(0.2126, 0.7152, 0.0722));
    lin = max(mix(vec3(lum), lin, 1.0 + 0.12 * uPost.z), vec3(0.0));
    lin = 0.18 * pow(lin / 0.18, vec3(1.0 + 0.08 * uPost.z));   // (a little more contrast about middle grey)
    c = pow(min(lin, vec3(1.0)), vec3(1.0 / 2.2));
    vec2 v = (vUV - 0.5) * vec2(uPost2.w, 1.0);
    c *= 1.0 - uPost.w * 0.3 * smoothstep(0.12, 0.75, dot(v, v));
    float n = fract(sin(dot(gl_FragCoord.xy + fract(uPost2.z * 7.13) * 97.0, vec2(12.9898, 78.233))) * 43758.5453);
    c += (n - 0.5) * (0.03 * uPost2.y);
    if (uGlass.y>0.) c *= 1.-smoothstep(.457,.465,length(v)); // JOY beacon
    fragColor = vec4(c, 1.0);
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
float rk_caustic(vec2 xz, float t, float detail) {
    vec2 w = xz * (1.0 / 380.0);
    w += 0.25 * vec2(sin(w.y * 1.7 + t * 0.7), cos(w.x * 1.5 - t * 0.6));
    vec2 F = rk_cw(w, t);
    float c1 = 1.0 - smoothstep(0.0, 0.12, F.y - F.x);
#if RK_Q >= 1
    if (detail > 0.01) {
        vec2 G = rk_cw(xz * (1.0 / 230.0) + 11.3, t * 1.3 + 4.0);
        float c2 = (1.0 - smoothstep(0.0, 0.10, G.y - G.x)) * detail;
        return c1 * c1 * mix(0.975, 0.75, detail) + c2 * c2 * 0.45 + 0.8 * c1 * c2;
    }
    return c1 * c1 * 0.975;
#else
    c1 *= 1.3;
    return c1 * c1 * 0.75;
#endif
}
// what the game's underwater shading multiplies by (h: depth below the surface, k: the game's slow noise there)
float rk_uw_light(vec3 wp, float h, float k) {
    float orig = 0.25 + k * 2.0;
    if (uWater.x <= 0.0 || h <= -24.0) return orig;
    vec3 cam = vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);
    float dist = length(wp - cam);
    float far = 1.0 - smoothstep(5000.0, 11000.0, dist);
    float deep = exp(-max(h, 0.0) / 2600.0);
    float c = far > 0.001 ? rk_caustic(wp.xz + vec2(0.35, 0.2) * max(h, 0.0), uWater.w, 1.0 - smoothstep(4200.0, 7200.0, dist)) * far : 0.0;
    float mine = rk_wave_caustic(wp.xz);   // Lara's own waves focusing the light: brighter lines, darker gaps
    // (the net softer than it first was: at full strength it read as white veins, harshest on the walls)
    float lit = (0.5 + 0.45 * k + max(uWater.x, 0.0) * (1.6 * deep + 0.25) * c) * max(0.3, 1.0 + 1.4 * (mine - 1.0) * deep);
    // (the game shades Lara this way all over while she swims at the surface: no caustics on what is above it)
    return mix(orig, lit, min(uWater.x, 1.0) * smoothstep(-24.0, 40.0, h));
}
// Wet stone by the water: x how wet (0..1), y the light off the water playing here (walls just above it)
vec2 rk_wet(vec3 wp, vec3 n) {
    if (uWater.z <= 0.0) return vec2(0.0);
    vec4 m = rk_water_cell(wp.xz);
    if (m.g > 1.5) return vec2(0.0);
    float above = m.r - wp.y;   // (y grows downward) how far above the water
    if (above < -60.0 || above > 600.0) return vec2(0.0);   // under it or far above it: nothing
    float wet = 0.0;
    if (above < 260.0) {
        float edge = 60.0 + 45.0 * rk_noise(wp * (1.0 / 150.0)) + 15.0 * rk_noise(wp * (1.0 / 37.0));
        wet = (1.0 - smoothstep(edge, edge + 120.0, above)) * (m.g > 0.5 ? 0.85 : 1.0);
    }
    float play = (1.0 - smoothstep(30.0, 600.0, above)) * smoothstep(-50.0, -10.0, above) * (1.0 - abs(n.y));
    return vec2(min(wet * uWater.z, 1.0), play * uWater.z);
}
// the light off the water on a wall: the caustic net, upright
float rk_water_play(vec3 wp) {
    return rk_caustic(vec2(wp.x + wp.z, wp.y * 1.7), uWater.w * 1.2, 1.0);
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
uniform mat4 uWaterIP;  // inverse(uProjMatrix) precomputed once per frame on CPU
uniform vec4 uScene3;   // x 1 when uWaterIP is valid
mat4 rk_iP = mat4(1.0); // the projection, inverted (rk_ssr_water sets it)
// the reflection's march per quality tier: steps, and how fast they grow (about as far in all: ~17000 units)
#if RK_Q >= 3
#define RK_SSR_N 28
#define RK_SSR_G 1.2
#elif RK_Q == 2
#define RK_SSR_N 22
#define RK_SSR_G 1.26
#elif RK_Q == 1
#define RK_SSR_N 14
#define RK_SSR_G 1.44
#else
#define RK_SSR_N 0
#define RK_SSR_G 1.44
#endif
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
    rk_iP = uScene3.x > 0.5 ? uWaterIP : inverse(uProjMatrix);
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
    vec3 below = textureLod(uSceneCol, uvr, 0.0).rgb;
    if (uScene2.w > 0.5) below = pow(below, vec3(2.2));   // (the copy holds the stored, sRGB-encoded values)
    vec3 refr = below * T + fallback * 0.08 * (1.0 - T);
    // reflection
    vec3 refl = fallback;
    if (uScene2.z > 0.0 && RK_SSR_N > 0) {
        vec3 R = reflect(V, nn);
        float t = 24.0, t0 = 0.0;
        vec2 uvh = vec2(0.0);
        float hit = 0.0;
        for (int i = 0; i < RK_SSR_N; i++) {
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
            t = t * RK_SSR_G + 16.0;
        }
        if (hit > 0.0) {
            float edge = smoothstep(0.0, 0.07, min(min(uvh.x, uvh.y), min(1.0 - uvh.x, 1.0 - uvh.y)));
            float k = edge * (1.0 - smoothstep(7000.0, 14000.0, t)) * smoothstep(-0.2, 0.15, R.y * -1.0 + 0.2);
            vec3 seen = textureLod(uSceneCol, uvh, 0.0).rgb;
            if (uScene2.w > 0.5) seen = pow(seen, vec3(2.2));
            refl = mix(fallback, seen, k * uScene2.z);
        }
    }
    return vec4(mix(refr, refl, F), 1.0);
}
// the surface's slope: the simulated waves where they run, the drawn rings elsewhere
vec2 rk_surface_slope(vec2 xz) {
    vec2 s = rk_wave_slope(xz) * 9.0;   // (at 3 they hardly showed next to the game's own ripples)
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

// The fog every vertex takes (vFog: how much of the surface is left), in place of the game's exp(-(d / 15000)^2):
// x the fog distance (units), y and z where the edge of the drawn world fades out (units), w the falloff's power
// (2 the game's, 1 air). Unset (0): the game's own.
// uRkWide: seen from Kingsmere the country in between is under the town's own law of the air (x: twice the eye's height over the sea; y: how much so).
const char* const kFarFog = AIR_LAW R"GLSL(
uniform vec4 uRkFar;
uniform vec4 uRkThin;
uniform vec4 uRkWide;
float rk_far_t(vec3 q) {
    float d = length(q);
    float f = uRkFar.x > 0.0 ? uRkFar.x : 15000.0;
    float s = uRkFar.w > 0.0 ? uRkFar.w : 2.0;
    float e = uRkFar.z > uRkFar.y ? 1.0 - smoothstep(uRkFar.y, uRkFar.z, d) : 1.0;
    float left = clamp(exp(-pow(d / f, s)) * e, 0.0, 1.0);
    return uRkWide.y > 0.0 ? mix(left, air_left(air_way(d, uRkWide.x - q.y, uRkThin), uRkThin), uRkWide.y) : left;
}
// (the game's other fog, a straight fade from 12 to 20 blocks: stretched the same way)
float rk_far_lin(vec3 q) {
    float d = length(q);
    float k = uRkFar.x > 0.0 ? 15000.0 / uRkFar.x : 1.0;
    float e = uRkFar.z > uRkFar.y ? 1.0 - smoothstep(uRkFar.y, uRkFar.z, d) : 1.0;
    return (1.0 - clamp((d * k - 12288.0) / 8192.0, 0.0, 1.0)) * e;
}
)GLSL";

const char* const kTesMain = R"GLSL(
    precise vec3 w0 = tc_vWorldPos[0];
    precise vec3 w1 = tc_vWorldPos[1];
    precise vec3 w2 = tc_vWorldPos[2];
    precise vec3 wp = b.x * w0 + b.y * w1 + b.z * w2;
    vec3 n = normalize(b.x * tc_vNormal[0] + b.y * tc_vNormal[1] + b.z * tc_vNormal[2]);
    vec3 cam = vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);
    // the corners' shared normal and weight at this very point (a field of the position: closed at every T-junction)
    vec4 fc = rk_field(wp);
    vec3 an = fc.xyz;
    float k = fc.w;
    float al = length(an);
    vec3 dn = al > 0.05 ? an / al : n;
    float A = uRock.w > 0.5 ? rk_amp(dn) * k : 0.0;
    float seg = rk_seg_at(length(wp - cam));
    float h = A > 0.5 ? rk_height(wp, seg) : 0.0;
    float fp = rk_flesh_pulse(wp);
    vec3 P = wp + dn * (h * A + fp);
    vec4 sw = vec4(0.0, 0.0, -1000.0, 0.0);
    // Leaves are thin, overlapping cards. Raising each triangle as a
    // separate snow floor tears their edges away from the hedge beneath.
    if (uRock.w > 0.5 && !rk_planted(rk_room_layer)) {
        vec3 tn = cross(w1 - w0, w2 - w0);
        float tl = length(tn);
        tn = tl > 1e-3 ? tn / tl : n;
        tn = dot(tn, n) < 0.0 ? -tn : tn;
        float lift = rk_snow_field(wp, tn, sw);
        // the weather's snow: none under a roof or a ceiling. The point is asked a step into its own face and out
        // to its open side, so a corner on a wall's line belongs to the room it is in.
        if (lift != 0.0 || sw.x > 0.0) {
            vec3 cen = (w0 + w1 + w2) * (1.0 / 3.0);
            vec3 tq = wp + tn * 12.0 + (cen - wp) * min(1.0, 12.0 / max(length(cen - wp), 0.001));
            if (rk_sky_open(tq) < 0.5) {
                lift = 0.0;
                sw = vec4(0.0, sw.y, -1000.0, 0.0);
            }
        }
        P.y -= lift;
    }
#if RK_Q <= 0
    // Low: the shape's normal here, per point of the tessellation (the pixel shader takes it interpolated instead of
    // working it out per pixel from three heights)
    vec3 sn = n;
    if (A > 0.5) {
        vec3 t1 = normalize(cross(dn, abs(dn.y) < 0.95 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
        vec3 t2 = cross(dn, t1);
        float e = max(6.0, seg * 0.5);
        vec3 p0 = wp + dn * (h * A);
        vec3 pa = wp + t1 * e + dn * (rk_height(wp + t1 * e, seg) * A);
        vec3 pb = wp + t2 * e + dn * (rk_height(wp + t2 * e, seg) * A);
        sn = normalize(cross(pa - p0, pb - p0));
        if (dot(sn, n) < 0.0) sn = -sn;
    }
    vShapeN = sn;
#endif
    vNormal = n;
    vFaceN = n;
    // Both triangles of an axis-aligned sash have the same bounds. Use the
    // centre before displacement so changing tessellation never flickers.
    vec3 mid = .5 * (min(w0,min(w1,w2)) + max(w0,max(w1,w2)));
    float pane = fract(dot(floor(mid/64.),vec3(.3721,.2653,.7187)));
    vRock = vec4(h * min(k, 1.0), pane, A, fp * (1.0 / 40.0));
    vSnowW = sw;
    vUndisp = wp;
    vAvgN = dn;
    vWorldPos = P;
    vec3 p = P - cam;
    vPos = p;
    vFog = rk_far_t(p);
    gl_Position = uProjMatrix * vec4(dot(uViewMatrix[0].xyz, p), dot(uViewMatrix[1].xyz, p), dot(uViewMatrix[2].xyz, p), 1.0);
}
)GLSL";

// Pixel shader additions. Bumps: Mikkelsen's surface gradient from screen derivatives of a procedural height (no
// tangents needed). Octaves finer than the pixel footprint fade out, so far walls do not shimmer.
// The parallax of masonry and carvings (relief occlusion mapping, as games have done since the late 2000s): the joints
// between stones are grooves in a height map made from the texture itself (relief.cpp). The ray to the eye is followed
// down into the map until it meets the surface and the texture is read there, so the stones stand out and the joints
// sink as the view moves; the map's slope tilts the normal (the light catches the stones' rounded edges) and the stones
// shade the grooves from the light above. Close up only (uRelief.z), High and up (Medium: the light only, no parallax).
// The per-layer table (layers 0..2047, wide_tex.h): 16 bits a layer, eight to an entry: the texture class (3 bits),
// grass may grow (1), its relief map's slice + 1 (11; 0 none). (Until 2026-12-15 three vec4[64] tables of 256 layers.)
const char* const kLayerTab =
    "uniform uvec4 uLayerTab[256];\n"
    "uint rk_lt(int l) { l = clamp(l, 0, 2047); uint w = uLayerTab[l >> 3][(l >> 1) & 3];"
    " return (l & 1) == 0 ? (w & 0xFFFFu) : (w >> 16u); }\n"
    "float rk_lcls(int l) { return float(rk_lt(l) & 7u); }\n"
    "float rk_lgrass(int l) { return float((rk_lt(l) >> 3u) & 1u); }\n"
    "float rk_lrelief(int l) { return float((rk_lt(l) >> 4u) & 2047u); }\n";
constexpr int kLayers = wide::MAX_LAYER + 1;

const char* const kRelief = R"GLSL(
uniform sampler2DArray sRelief;   // the maps: 1 the top of a stone .. 0 the bottom of the deepest groove
uniform vec4 uRelief;             // x the deepest groove (units), y on, z how far it reaches (units), w its shadows
bool rk_pom = false;              // the lookups of this face's own texture are shifted by rk_pom_ofs
vec2 rk_pom_ofs = vec2(0.0);
vec2 rk_pom_dx = vec2(0.0), rk_pom_dy = vec2(0.0);   // the texture coordinates' slope across the screen
vec3 rk_pom_g = vec3(0.0);        // the relief's slope where the ray met it (world): it tilts the normal
float rk_pom_gloss = 0.0;
float rk_pom_light = 1.0;         // the stones' shadow in the grooves and the grooves' dark
float rk_rh(vec2 uv, float sl) { return textureGrad(sRelief, vec3(uv, sl), rk_pom_dx, rk_pom_dy).r; }
// pos: the pixel from the camera, fn: the face's normal, k: 0 .. 1 how much (none under the snow layer)
void rk_relief(vec3 pos, vec3 fn, float k) {
    vec3 dp1 = dFdx(pos), dp2 = dFdy(pos);   // (the slopes first, outside any branch)
    rk_pom_dx = dFdx(vTexCoord.xy);
    rk_pom_dy = dFdy(vTexCoord.xy);
#if RK_Q >= 1 && (RK_CUT & 1024) == 0
    int l = clamp(int(vLayer + 0.5), 0, 2047);
    float rs = rk_lrelief(l);
    float dist = length(pos);
    // The broader highlight on polished glass outlives the individual grooves.
    float gloss = k * uRelief.y * (1.0 - smoothstep(uRelief.z, 2.0 * uRelief.z, dist));
    k *= uRelief.y * (1.0 - smoothstep(uRelief.z * 0.6, uRelief.z, dist));
    // none where a texel of the map is under a pixel or so: nothing would show
    vec2 tx = vec2(textureSize(sRelief, 0).xy);
    vec2 ax = rk_pom_dx * tx, ay = rk_pom_dy * tx;
    k *= 1.0 - smoothstep(0.7, 2.0, 0.5 * log2(max(max(dot(ax, ax), dot(ay, ay)), 1e-8)));
    if (rs < 0.5 || gloss <= 0.001) return;
    float sl = rs - 1.0;
    if (k <= 0.001) {
        rk_pom_gloss = gloss * textureGrad(sRelief, vec3(vTexCoord.xy, sl), rk_pom_dx, rk_pom_dy).g;
        return;
    }
    vec3 V = -pos / max(dist, 1e-3);
    vec3 N = dot(fn, V) < 0.0 ? -fn : fn;
    vec3 c2 = cross(dp2, N), c1 = cross(N, dp1);
    float det = dot(dp1, c2);
    if (abs(det) < 1e-12) return;
    vec3 gu = (c2 * rk_pom_dx.x + c1 * rk_pom_dy.x) / det;   // the texture coordinates' gradients (per unit)
    vec3 gv = (c2 * rk_pom_dx.y + c1 * rk_pom_dy.y) / det;
    int cl = int(rk_lcls(l) + 0.5);
    float D = uRelief.x * k * (cl == 4 ? 1.0 : 0.7);   // masonry deep, carvings and wood less
    vec2 uv0 = vTexCoord.xy;
    float t = 0.0;   // where the ray meets the surface: its depth, 0 the top .. 1 the bottom
#if RK_Q >= 2
    float NV = max(dot(N, V), 0.2);
    vec2 dir = -vec2(dot(gu, V), dot(gv, V)) * (D / NV);   // the texture coordinates along the ray, per depth 0 .. 1
    float dt = 1.0 / mix(RK_Q >= 3 ? 30.0 : 18.0, 6.0, NV);   // (more steps where it is seen at a slant)
    float sd = 1.0 - rk_rh(uv0, sl);   // the surface's depth under the ray
    float pt = 0.0, ps = sd;
    for (int i = 0; i < 32 && t < sd; ++i) {
        pt = t;
        ps = sd;
        t = min(t + dt, 1.0);
        sd = 1.0 - rk_rh(uv0 + dir * t, sl);
    }
    if (t > 0.0) {   // between the last two steps, where the ray crossed the surface
        float a = ps - pt, b = sd - t;
        t = mix(pt, t, clamp(a / max(a - b, 1e-5), 0.0, 1.0));
    }
    rk_pom_ofs = dir * t;
    rk_pom = true;
#else
    t = 1.0 - rk_rh(uv0, sl);   // (Medium: no parallax)
#endif
    vec2 uvh = uv0 + rk_pom_ofs;
    rk_pom_gloss = gloss * textureGrad(sRelief, vec3(uvh, sl), rk_pom_dx, rk_pom_dy).g;
    float e = 1.0 / tx.x;
    float hx = rk_rh(uvh + vec2(e, 0.0), sl) - rk_rh(uvh - vec2(e, 0.0), sl);
    float hy = rk_rh(uvh + vec2(0.0, e), sl) - rk_rh(uvh - vec2(0.0, e), sl);
    rk_pom_g = (D * 0.5 / e) * (hx * gu + hy * gv);
    float sh = 0.0;
#if RK_Q >= 2
    vec3 lv = uLightPos[0].xyz - pos * uLightPos[0].w;
    vec3 L = dot(lv, lv) > 1.0 ? normalize(lv) : vec3(0.0, -1.0, 0.0);
    L = normalize(L + vec3(0.2, -0.9, 0.15));   // (as rk_light: the light mostly from above)
    float NL = dot(N, L);
    if (NL < 0.35) {   // (a wall that faces away: the light still comes over its top)
        L = normalize(L + N * (0.35 - NL));
        NL = dot(N, L);
    }
    if (uRelief.w > 0.0 && t > 0.02) {
        vec2 ld = vec2(dot(gu, L), dot(gv, L)) * (D / NL);   // the texture coordinates toward the light, per depth risen
        for (int j = 1; j <= 8; ++j) {
            float r = t * float(j) * 0.125;
            float over = (t - r) - (1.0 - rk_rh(uvh + ld * r, sl));   // the surface over the ray (> 0: its shadow)
            sh = max(sh, over * (1.0 - float(j) * 0.1));
        }
    }
#endif
    rk_pom_light = (1.0 - uRelief.w * k * clamp(sh * 5.0, 0.0, 0.75)) * (1.0 - 0.2 * t * k);
#endif
}
)GLSL";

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
    if (fw * 4.8 > 0.48) return 0.0;
    float mask = smoothstep(-0.1, 0.3, rk_noise(q * 0.9 + 71.0));
    if (mask <= 0.001) return 0.0;
    vec3 w = vec3(rk_noise(q * 1.7), rk_noise(q * 1.7 + 19.1), rk_noise(q * 1.7 + 37.7)) * 0.3;
    vec2 F = rk_worley(q * 1.6 + w);
    float edge = F.y - F.x;
    float fw_min = fw * 4.8;
    if (edge >= max(0.046, fw_min)) return 0.0;
    float width = 0.022 * (0.5 + abs(rk_noise(q * 3.1 + 5.0)));
    float weff = max(width, fw_min);   // thinner than ~3 pixels: wider and fainter, never a flickering line
    float c = (1.0 - smoothstep(0.0, weff, edge)) * (width / weff);
    return c * mask;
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
float rk_det_w = 0.0;    // how much fine detail its texture gets up close (set by rk_detail)
float rk_shade_k = 1.0;  // its relief shading multiplier
float rk_snowmask = 0.0; // how white and colourless its texture is (snow)
// ---- the snow layer at this pixel (set by rk_snow_surface before the face's own bumps)
float rk_sn_k = 0.0;          // the layer here (floors): 0 none .. 1 full
float rk_sn_kk = 0.0;         // the floor corners' weight (where the layer runs out)
float rk_sn_cover = 0.0;      // how much the layer hides the face's own texture
float rk_sn_sand = 0.0;       // 1 sand, 0 snow
float rk_sn_snow = 0.0;       // the pixel shows snow (white): glints, blue in the shade
vec3 rk_sn_col = vec3(0.82);  // the layer's own colour where it covers the face
bool rk_uv_flat = false;      // the face shows one flat colour (the same picture point all over it)
bool rk_sn_hide = false;      // a road marking under the weather's snow: not drawn (the floor's snow under it shows)
vec3 rk_lbase = vec3(0.0);    // the game's light from the vertices (sun in the room's shadow, and the ambient colour)
float rk_cao = 1.0;           // the game's contact shade here (Lara's and things' soft shadows), kept under the layer
vec4 rk_base_tex = vec4(0.0); // cached base sTex0 sample for this pixel (avoids 3 duplicate fetches)
bool rk_have_base = false;
vec4 rk_sn_def = vec4(0.0);   // cached snow footprint map sample at x.xz
bool rk_have_sndef = false;
vec4 rk_get_base() {
    if (!rk_have_base) {
        rk_base_tex = rk_pom ? textureGrad(sTex0, vec3(fract(vTexCoord.xy + rk_pom_ofs), vLayer), rk_pom_dx, rk_pom_dy)
                             : texture(sTex0, vec3(vTexCoord.xy, vLayer));
        rk_have_base = true;
    }
    return rk_base_tex;
}
// the surface with the pixel-sized detail: lumps in the pushed-up snow, the sole's lugs, sand ripples or fine snow
// (e: where the layer runs out, dr: its drifts; both slow, so worked out once for the three lookups of the normal)
float rk_snow_hp_d(vec2 xz, float fw, float e, float dr, float sand, vec4 d) {
    if (e <= 0.0) return 0.0;
    float D = mix(uSnow.x, uSnow2.z, sand);
    float pr = uSnow.y * d.r;
#if RK_Q >= 1
    float lump = 1.0 + uSnow2.x * 0.35 * rk_noise(vec3(xz * (1.0 / 16.0), 1.7)) * rk_oct(fw, 16.0);
#else
    float lump = 1.0;   // (Low: no lumps in the pushed-up snow)
#endif
    // (pressed right down, a thin packed layer stays over the floor: no flat face lying on the floor fights with it)
    float h = max(D * (dr + uSnow.z * uSnow.y * d.g * lump - 1.05 * pr), min(10.0, 0.25 * D));
    float inside = smoothstep(0.55, 0.9, pr);
    if (uSnow2.y > 0.0 && inside > 0.0) {   // the sole's lugs at the bottom of a print, along its heading
        ivec2 tc = clamp(ivec2(rk_map_at(xz)), ivec2(0), ivec2(int(rk_map_n()) - 1));
        vec4 tx = texelFetch(uSnowDef, tc, 0);
        float a = (tx.b - 0.25 * rk_map_turns()) * 6.2831853;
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
#if RK_Q >= 1
        h += 0.6 * rk_noise(vec3(xz * (1.0 / 40.0), 9.1)) * (1.0 - 0.7 * clamp(pr, 0.0, 1.0)) * rk_oct(fw, 40.0);
#endif
    }
    return h * e;
}
float rk_snow_hp(vec2 xz, float fw, float e, float dr, float sand) {
    return e <= 0.0 ? 0.0 : rk_snow_hp_d(xz, fw, e, dr, sand, rk_def(xz));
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
// A road marking's pixel: the lattice's b marks the cells where markings lie (flat colours just over a floor).
bool rk_decal(vec3 x) {
    ivec3 size = textureSize(uSnowLat, 0);
    ivec3 c = ivec3(floor((x - uLatO.xyz + vec3(512.0, 128.0, 512.0)) / vec3(1024.0, 256.0, 1024.0)));
    if (any(lessThan(c, ivec3(0))) || any(greaterThanEqual(c, size))) return false;
    return texelFetch(uSnowLat, c, 0).b > 0.5;
}
// The layer at this pixel: how much it covers the face (the stone it spilled onto, rock painted in a snow texture, a
// wall lifted into it) and with what colour (snow or sand), and on floors its normal. x: the point before the layer
// lifted it, wp: after.
vec3 rk_snow_surface(vec3 x, vec3 wp, vec3 n, vec3 fn) {
    int layer = clamp(int(vLayer + 0.5), 0, 2047);
    bool own = int(rk_lcls(layer) + 0.5) == 3;   // a snow / sand texture: the layer is its own
    vec3 a = rk_get_base().rgb;
    float mx = max(a.r, max(a.g, a.b)), mn = min(a.r, min(a.g, a.b));
    float white = smoothstep(0.45, 0.65, mx) * (1.0 - smoothstep(0.07, 0.16, (mx - mn) / max(mx, 0.001)));
    // Fresh weather snow buries road markings and anything else painted white. A level's own snow keeps them.
    float keeps = uSnowCol.w < -1.5 ? 0.0 : 1.0;
    float fw = length(fwidth(wp));
    // the layer here, worked out for this very pixel from the position field (the tessellation's points carry it too,
    // but interpolated over its triangles the layer's edges came out as saw teeth where the pieces are big)
    // (on walls only: the layer's side and lip are where that showed; floors take the points' values, which is cheap)
    bool wall = vSnowW.y > 1.5;
    vec4 sw = vSnowW;
    if (wall) {
        rk_snow_field(x, vec3(1.0, 0.0, 0.0), sw);
        if (rk_sky_open(x + fn * 12.0) < 0.5) sw = vec4(0.0, sw.y, -1000.0, 0.0);   // (under a roof: no layer)
    }
    rk_sn_sand = clamp(sw.y - (wall ? 2.0 : 0.0), 0.0, 1.0);
    float sand = step(0.5, rk_sn_sand);
    if (wall) {   // white where the layer lifted it: the side of the layer over a drop, a lip where it meets a wall
        float ls = sw.w, h = sw.z + 10.0 * rk_noise(wp * (1.0 / 23.0));
        rk_sn_cover = smoothstep(0.5, 6.0, ls) * smoothstep(-34.0, -18.0, h) * (1.0 - smoothstep(ls + 2.0, ls + 18.0, h));
    } else {
        rk_sn_kk = clamp(sw.x, 0.0, 1.0);
        float t = rk_edge_t(x.xz, rk_sn_kk);
        rk_sn_k = rk_sn_kk >= 0.999 ? 1.0 : smoothstep(0.0, 0.4, t);
        if (own) rk_sn_cover = sand > 0.5 ? 0.0 : (1.0 - white * keeps) * rk_sn_k;
        else rk_sn_cover = max(smoothstep(-0.04, 0.05, t), 0.85 * smoothstep(0.4, 0.62, rk_noise(vec3(x.xz * (1.0 / 38.0), 6.6)))
                                                                  * smoothstep(-0.28, -0.06, t))   // and a few patches
                         // (a face painted white already keeps its own snow: covered, it stood out as a flat slab)
                         * (1.0 - white * (1.0 - sand) * keeps);
        // in a wheel's track the ground shows through, in pieces
        if (!own && keeps < 0.5) {
            float rut = uSnow.y * rk_ruts(x.xz).x;
            rk_sn_cover *= 1.0 - 0.9 * smoothstep(0.55, 0.95, rut + 0.20 * rk_noise(vec3(x.xz * (1.0 / 47.0), 7.3)) + 0.42 * rk_noise(vec3(x.xz * (1.0 / 520.0), 2.9)));
        }
        // a road marking under the weather's snow is not drawn: the snow on the floor under it shows (its own colour
        // would only be the snow's with the paint's brightness). Any snow at all hides it (a thin edge too: the paint
        // would ride on the layer's slope); on bare ground it keeps its paint
        if (keeps < 0.5 && rk_uv_flat && rk_decal(x)) {
            rk_sn_hide = rk_sn_cover > 0.02 || sw.w > 0.5 || rk_sn_k > 0.02;
            rk_sn_cover = 0.0;
        }
    }
    // the layer's colour: the level's own snow (or sand) texture, the one most of its floors show, laid from above one
    // picture a block as the floors have it (on a wall along the wall), so a covered face looks like the snow floors
    // next to it, grain and all; without one, that texture's average (a flat colour, softly varied)
    if (rk_sn_cover > 0.0) {
        float tl = sand > 0.5 ? uSandCol.w : uSnowCol.w;
        float v = 1.0 + 0.03 * rk_noise(wp * (1.0 / 90.0));
        if (tl >= 0.0) {
            vec2 tuv = (wall ? vec2(dot(x.xz, normalize(vec2(-fn.z, fn.x) + vec2(1e-4, 0.0))), x.y) : x.xz) * (1.0 / 1024.0);
            rk_sn_col = textureGrad(sTex0, vec3(fract(tuv), tl), dFdx(tuv), dFdy(tuv)).rgb * v;
        } else
            rk_sn_col = (sand > 0.5 ? uSandCol.rgb : uSnowCol.rgb) * (v + 0.02 * rk_noise(wp * (1.0 / 23.0) + 4.4));
    }
    rk_sn_snow = (1.0 - sand) * max(own ? white : 0.0, rk_sn_cover);
    if (rk_sn_k <= 0.001) return n;
    float e = clamp(fw * 0.9, 2.0, 6.0);
    float se = rk_edge(x.xz, rk_sn_kk), sd = rk_drift(x.xz);
    rk_sn_def = rk_def(x.xz);
    rk_have_sndef = true;
    float h0 = rk_snow_hp_d(x.xz, fw, se, sd, sand, rk_sn_def);
    float heap = rk_swept(x.xz).y;   // (the drifts are too flat to be seen in the light, the heaps beside the path are not)
    float hx = rk_snow_hp(x.xz + vec2(e, 0.0), fw, se, sd + rk_swept(x.xz + vec2(e, 0.0)).y - heap, sand);
    float hz = rk_snow_hp(x.xz + vec2(0.0, e), fw, se, sd + rk_swept(x.xz + vec2(0.0, e)).y - heap, sand);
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
#if RK_Q >= 1
    float ao = uSnow3.z > 0.0 && ks > 0.001 ? 1.0 - clamp(uSnow3.z * 0.25 * rk_cavity(x.xz, p0, D), 0.0, 0.3) : 1.0;
    float sh = uSnow3.x > 0.0 && ks > 0.001 ? rk_shadow(x.xz, p0, K, D) : 0.0;
#else
    float ao = 1.0, sh = 0.0;   // (no hollows' shade or shadows)
#endif
    float a = 0.5 + 0.5 * dot(n, K), b = 0.5 + 0.5 * dot(fn, K);
    float m = pow(clamp(a / max(b, 0.15), 0.3, 1.8), uSnow3.x) * mix(1.0, ao, ks) * (1.0 - 0.2 * min(uSnow3.x, 1.0) * sh * ks);
    vec3 mul = vec3(clamp(m, 0.62, 1.5));
    mul *= mix(vec3(1.0), vec3(0.88, 0.94, 1.0), clamp((sh * 0.8 + (1.0 - ao) * 1.2) * ks * rk_sn_snow, 0.0, 1.0));
    vec4 d = rk_have_sndef ? rk_sn_def : rk_def(x.xz);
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
)GLSL";
// (one literal can hold only so much: the rest of the pixel shader's functions)
const char* const kFsFuncs2 = R"GLSL(
// The weather's snow on what stands about in the manor's court and out of its layer's reach: the tops of hedges and box
// balls, window ledges, walls, roofs. Only a colour; nothing is lifted. x: the place, n: the pixel's normal (up is -y)
bool rk_sn_rests = false;
void rk_snow_rests(vec3 x, vec3 n) {
    vec2 b = x.xz * (1.0 / 1024.0);
    if (uSnowCol.w > -1.5 || uSnow4.w < 0.5 || b.x < 56.9 || b.x > 80.5 || b.y < 30.0 || b.y > 49.5) return;
    float y = (2560.0 - x.y) * (1.0 / 434.0), up = -n.y, w = 0.0;       // metres over the court
    float m = rk_noise(x * (1.0 / 60.0)), far = rk_noise(x * (1.0 / 420.0));
    if (rk_planted(vLayer)) {
        float cap = y < 1.0 ? smoothstep(0.55, 0.68, y + 0.05 * m + 0.03 * far) : smoothstep(0.10, 0.62, (y - 1.25) * (1.0 / 0.6) + 0.25 * m);
        w = max(cap, smoothstep(0.35, 0.80, up + 0.30 * m) * smoothstep(0.1, 0.4, y));
    } else if (up > 0.35) {
        w = y > 0.25 ? smoothstep(0.45, 0.75, up + 0.10 * m + 0.08 * far) : 0.0;
    } else if (abs(up) < 0.3 && int(rk_lcls(clamp(int(vLayer + 0.5), 0, 2047)) + 0.5) != 6) {     // the ledges are painted on the house: plinth and course under its windows
        float at = y - (y < 5.0 ? 1.18 : 8.85), mid = abs(b.y - 40.0);
        if (abs(at) < 0.2 && b.x < 60.6 && mid > 1.05 && mid < 8.45) {
            float along = b.x + b.y, high = 0.075 + 0.035 * rk_noise(vec3(along * 2.3, at > 5.0 ? 1.0 : 4.0, 0.7)) + 0.012 * m;
            w = smoothstep(-0.045, -0.025, at) * (1.0 - smoothstep(high - 0.012, high + 0.012, at));
        }
    }
    if (w < 0.004 || rk_sky_open(x + vec3(n.x, 0.0, n.z) * 14.0) < 0.5) return;
    w *= smoothstep(0.0, 25.0, uSnow.x);
    if (w <= rk_sn_cover) return;
    rk_sn_cover = w;
    rk_sn_snow = w;
    rk_sn_col = uSnowCol.rgb * (1.0 + 0.03 * far + 0.02 * m);
    rk_sn_rests = true;
}
vec3 rk_detail(vec3 wp, vec3 n, out float ao, out vec3 tint) {
    // the class of the texture this face shows, and how much of the look it gets
    int layer = clamp(int(vLayer + 0.5), 0, 2047);
    rk_cls = int(rk_lcls(layer) + 0.5);
    vec4 k = uCls[clamp(rk_cls, 0, 7)];
    // snow on any texture (white, colourless): soft, no cracks, no colour patches or moss
    vec3 a = rk_get_base().rgb;
    float mx = max(a.r, max(a.g, a.b)), mn = min(a.r, min(a.g, a.b));
    float snow = smoothstep(0.45, 0.65, mx) * (1.0 - smoothstep(0.07, 0.16, (mx - mn) / max(mx, 0.001)));
    rk_snowmask = snow;
    snow = max(snow, rk_sn_cover);   // under the snow layer's cover: no rock bumps, cracks, colour or moss
    vec3 q = wp * (1.0 / 1024.0);
    float fw = length(fwidth(wp));
    // the fine detail texture up close: natural rock and ground, flesh (not snow or sand: their textures are too even,
    // the grain only showed the compression; not carvings, walls, plants)
    rk_det_w = rk_cls == 1 || rk_cls == 2 || rk_cls == 7 ? 1.0 - snow : 0.0;
    float h = 0.0;
    float bh = uRock2.x * k.x * (1.0 - 0.75 * snow);
#if RK_Q >= 0   // (Lowest: no bumps of its own; the shape and the colour patches stay)
    if (bh > 0.001 && fw < 36.0) {
        float o = rk_oct(fw, 200.0);
        if (o > 0.0) h += 7.0 * rk_noise(q * 5.1) * o;
        o = rk_oct(fw, 85.0);
        if (o > 0.0) h += 3.5 * rk_noise(q * 12.0 + 5.0) * o;
#if RK_Q >= 1
        o = rk_oct(fw, 36.0);
        if (o > 0.0) h += 1.6 * rk_noise(q * 28.0 + 9.0) * o;
        o = rk_oct(fw, 120.0);
        if (o > 0.0) {
            float rid = 1.0 - abs(rk_noise(q * 4.0 + 33.0));
            h += 5.0 * rid * rid * o;
        }
#endif
#if RK_Q >= 2
        o = rk_oct(fw, 15.0);
        if (o > 0.0) h += 0.8 * rk_noise(q * 68.0 + 21.0) * o;
#endif
        h *= bh;
    }
#endif
    float ck = uRock2.y * k.y * (1.0 - snow);
#if RK_Q >= 1
    float c = ck > 0.001 ? rk_crack(q, fw * (1.0 / 1024.0)) * ck : 0.0;
#else
    float c = 0.0;   // (no cracks)
#endif
    h -= 12.0 * c;
    vec3 nb = rk_bump(n, wp, h);
    ao = clamp(1.0 + 0.45 * vRock.x + 0.025 * h - 0.6 * min(c, 1.0), 0.3, 1.15);
    float tw = uRock2.w * k.w * (1.0 - snow);
    if (tw > 0.001) {
        float m = rk_noise(q * 0.8 + 101.0);
        vec3 t = mix(vec3(0.80, 0.78, 0.74), vec3(1.10, 1.07, 1.02), clamp(0.5 + 0.9 * m, 0.0, 1.0));
#if RK_Q >= 1
        float upness = smoothstep(0.6, 0.92, -nb.y) * clamp(0.6 - vRock.x, 0.0, 1.0);
        float moss = upness > 0.001 ? upness * smoothstep(0.1, 0.5, rk_noise(q * 1.9 + 57.0)) : 0.0;
#else
        float moss = 0.0;   // (Low: no moss)
#endif
        t = mix(t, t * vec3(0.72, 0.9, 0.6), moss * 0.55);
        tint = mix(vec3(1.0), t, tw);
    } else {
        tint = vec3(1.0);
    }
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
    float seg = rk_seg_at(length(x - cam));
#if RK_Q >= 2
    if (A < 0.5) return fn;
    vec3 t1 = normalize(cross(fn, abs(fn.y) < 0.95 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
    vec3 t2 = cross(fn, t1);
    vec3 gh = rk_height_grad(x, seg) * A;
    vec3 da = t1 + dn * dot(gh, t1);
    vec3 db = t2 + dn * dot(gh, t2);
    vec3 nn = normalize(cross(da, db));
    return dot(nn, fn) < 0.0 ? -nn : nn;
#elif RK_Q == 1
    // one height lookup; its slope across the screen (two by two pixels) tilts the face's normal: a third of the work
    float h = A > 0.5 ? rk_height(x, seg) * A : 0.0;
    vec3 nb = rk_bump(fn, x, h);   // (the derivatives outside any branch)
    return A > 0.5 ? nb : fn;
#else
    // Low: the tessellation's points worked it out (vShapeN)
    return A > 0.5 ? normalize(vShapeN) : fn;
#endif
}
// Where the shape turns a face far from its own direction (the sides of a bulge), its UV mapping stretches: there the
// texture is projected from the world on the three axes instead (triplanar, as terrain cliffs do in AAA engines),
// blended by how far the face turned. The game's own texture lookups in main() come here (the #define below).
// The texture itself, sharper and finer where it is seen up close (the game's are 512 texels to a block, so a wall at
// arm's length shows each texel over several pixels, softly):
//   * sharpened: the texel-sized detail (this mip less the next coarser one) brought up a little, as the sharpening of
//     AAA games' upscalers does; strongest where a texel covers pixels, gone from 4 pixels a texel down;
//   * fine detail (High and Ultra) on natural surfaces: the same texture four times smaller, projected from the world
//     along the face's main axis, its small-scale light and dark laid on as grain where the texture is magnified.
float rk_tri_w = 0.0;
vec3 rk_tri_n = vec3(0.0, -1.0, 0.0);
vec3 rk_tri_p = vec3(0.0);
vec4 rk_tex(sampler2DArray s, vec3 c) {
#if (RK_CUT & 128) != 0
    return texture(s, c);
#endif
    vec3 q = rk_tri_p * (1.0 / 1024.0);
    vec3 qx = dFdx(q), qy = dFdy(q);
    vec2 gx = dFdx(c.xy), gy = dFdy(c.xy);
    bool own = abs(c.z - vLayer) < 0.01 && dot(abs(c.xy - vTexCoord.xy), vec2(1.0)) < 1e-5;   // the face's own texture
    if (own && rk_pom) c.xy = fract(c.xy + rk_pom_ofs);   // (the relief: where the ray met the surface)
    vec4 a = own && rk_pom ? textureGrad(s, c, gx, gy) : texture(s, c);
    bool wantSharp = uRock4.z > 0.0;
#if RK_Q >= 2
    bool wantDet = uRock4.w * rk_det_w > 0.0;
#else
    bool wantDet = false;
#endif
    if (wantSharp || wantDet) {
        vec2 tsz = vec2(textureSize(s, 0).xy);
        vec2 gxs = gx * tsz, gys = gy * tsz;
        float lod = 0.5 * log2(max(max(dot(gxs, gxs), dot(gys, gys)), 1e-8));
        float ks = uRock4.z * (1.0 - smoothstep(-0.5, 1.5, lod));
        if (ks > 0.0) {
            vec3 b = textureLod(s, c, max(lod, 0.0) + 1.0).rgb;
            vec3 hp = a.rgb - b;
            float gate = smoothstep(0.025, 0.07, max(abs(hp.r), max(abs(hp.g), abs(hp.b))));
            a.rgb = max(a.rgb + clamp(hp * (ks * gate), vec3(-0.1), vec3(0.1)), vec3(0.0));
        }
#if RK_Q >= 2
        float kd = uRock4.w * rk_det_w * (1.0 - smoothstep(-1.2, 0.4, lod));
        if (kd > 0.0) {
            vec3 am = abs(rk_tri_n);
            vec2 u = q.xy, ux = qx.xy, uy = qy.xy;
            if (am.x >= am.y && am.x >= am.z) { u = q.zy; ux = qx.zy; uy = qy.zy; }
            else if (am.y >= am.z) { u = q.xz; ux = qx.xz; uy = qy.xz; }
            vec3 cd = vec3(fract(u * 4.0 + 0.37), c.z);
            float t1 = dot(textureGrad(s, cd, ux * 4.0, uy * 4.0).rgb, vec3(0.333));
            float t2 = dot(textureLod(s, cd, 4.0).rgb, vec3(0.333));
            a.rgb *= 1.0 + kd * clamp((t1 - t2) / max(t2, 0.05) * 0.45, -0.3, 0.3);
        }
#endif
    }
#if RK_Q <= 0
    return a;   // (no triplanar)
#else
    if (rk_tri_w <= 0.001) return a;
    vec3 m = abs(rk_tri_n);
    m *= m;
    m *= m;
    m *= m;   // (narrow blends: less of two pictures over each other)
    m /= max(m.x + m.y + m.z, 1e-4);
    vec4 t = vec4(0.0);
    float used = 0.0;
    if (m.x > 0.02) { t += m.x * textureGrad(s, vec3(fract(q.zy), c.z), qx.zy, qy.zy); used += m.x; }
    if (m.y > 0.02) { t += m.y * textureGrad(s, vec3(fract(q.xz), c.z), qx.xz, qy.xz); used += m.y; }
    if (m.z > 0.02) { t += m.z * textureGrad(s, vec3(fract(q.xy), c.z), qx.xy, qy.xy); used += m.z; }
    return mix(a, t / max(used, 1e-4), rk_tri_w);
#endif
}
float rk_tex(sampler2DArrayShadow s, vec4 c) { return texture(s, c); }
vec4 rk_tex(sampler3D s, vec3 c) { return texture(s, c); }
)GLSL";

// Grass and leaves (geometry shader). Every room triangle passes through unchanged; on green parts of plant, ground and
// rock textures it adds blades. Where a blade stands comes from a world grid in the face's plane (12 units), not from
// the tessellation, so the same spot always has the same blade. Floors grow upright grass, walls broader leaves that
// grow out and hang down; each takes its colour from the texture where it grows (the pixel shader samples there) and
// sways a little in the wind.
// The zero-GS way (blades gathered into a list, then drawn): how many fit, a frame and a draw. A lawn can ask for far more
// than any list holds, and which of them got in would then differ from frame to frame: the grass flickered and whole tiles
// went bare. So the blades get sparser with the distance (full up to RK_GRASS_FULL, then as the square of the distance, as
// many on every bit of the screen) and a little wider; a blade at the edge of being kept is short, so none pops up. If the
// list still fills, the reset before the next frame thins them all (rk_thin, kGrassResetCs).
constexpr int kBladesFrame = 131072, kBladesDraw = 32768;
const char* const kBladeLimits = "const uint RK_BLADES_FRAME = 131072u, RK_BLADES_DRAW = 32768u;\n";
const std::string kBladeThin = std::string(kBladeLimits) + R"GLSL(
#if RK_Q >= 2
const float RK_GRASS_FULL = 1500.0, RK_GRASS_FAR = 7000.0;
#else
const float RK_GRASS_FULL = 900.0, RK_GRASS_FAR = 3800.0;
#endif
float rk_blade_thin(float d, float thin) {
    return thin * min(RK_GRASS_FULL * RK_GRASS_FULL / max(d * d, 1.0), 1.0) * (1.0 - smoothstep(0.6 * RK_GRASS_FAR, RK_GRASS_FAR, d));
}
)GLSL";
// The builders tinted the country's turf green in its corners' colours, and no picture of winter gets past that: as the turf goes
// pale (uYear.y) the light on what grows loses that hue. The same grey as the weather's snow measures it by.
const char* const kPaleLight =
    "        vec3 rk_h = clamp(vColor / pow(vec3(120.0, 124.0, 131.0) / 255.0, vec3(2.2)), vec3(0.1), vec3(2.5));\n"
    "        rk_h = clamp(rk_h / dot(rk_h, vec3(1.0 / 3.0)), vec3(0.4), vec3(2.0));\n"
    "        light /= mix(vec3(1.0), rk_h, 0.75 * uYear.y);\n";
// Is the triangle on a lawn that has tufts of its own?
const char* const kOwnGrass =
    "uniform vec4 uGrassOwn[16];\n"
    "bool rk_own_grass(vec3 p) {\n"
    "    for (int i = 0; i < 16 && uGrassOwn[i].w > 0.5; i += 2)\n"
    "        if (all(greaterThan(p, uGrassOwn[i].xyz)) && all(lessThan(p, uGrassOwn[i + 1].xyz))) return true;\n"
    "    return false;\n}\n";

// Has a road been laid over this spot? The country's turf runs on under its roads, lanes and yards, a hand's breadth down, and
// a blade is longer than that. uGrassTop: heights over the street by z and x, the lowest bit set where a way is.
const char* const kPavedGrass = R"GLSL(
uniform isampler2D uGrassTop;
uniform vec4 uGrassTopO;      // the first sample's z and x, samples a unit, w on
bool rk_paved(vec3 p) {
    if (uGrassTopO.w <= 0.0) return false;
    vec2 q = (p.zx - uGrassTopO.xy) * uGrassTopO.z;
    ivec2 i = ivec2(floor(q));
    if (any(lessThan(i, ivec2(0))) || any(greaterThanEqual(i + 1, textureSize(uGrassTop, 0)))) return false;
    ivec4 t = ivec4(texelFetch(uGrassTop, i, 0).r, texelFetch(uGrassTop, i + ivec2(1, 0), 0).r,
                    texelFetch(uGrassTop, i + ivec2(0, 1), 0).r, texelFetch(uGrassTop, i + ivec2(1, 1), 0).r);
    if (((t.x | t.y | t.z | t.w) & 1) == 0 || any(equal(t, ivec4(-32768)))) return false;
    q -= vec2(i);
    vec4 h = vec4(t);
    return p.y > 2564.0 - mix(mix(h.x, h.y, q.x), mix(h.z, h.w, q.x), q.y);
}
)GLSL";

const char* const kGsBladeTail = R"GLSL(
    vec3 cam = vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);
    vWorldPos = P;
    vec3 p = P - cam;
    vPos = p;
    vFog = rk_far_t(p);
    vNormal = N;
    vBladeV = v;
    gl_Position = uProjMatrix * vec4(dot(uViewMatrix[0].xyz, p), dot(uViewMatrix[1].xyz, p), dot(uViewMatrix[2].xyz, p), 1.0);
    EmitVertex();
}
)GLSL";

// Specks in the air (ice crystals, dust, pollen, embers, spores) and Lara's breath: drawn once per frame by a single
// instanced triangle-strip draw (no tessellation, no geometry shader, no re-submission of the room meshes). Instances
// 0..4 emit Lara's 5 breath puffs; instances 5.. cover the 48 x 48 grid of 110-unit air columns within 2600 units of
// the camera (up to 2 specks and 2 stacked floor levels per column, reading dry floor heights from uSpeckFloor).
const char* const kSpeckVsBody = R"GLSL(
uniform vec4 uIce;            // y seconds, z how many (0..1), w how bright
uniform vec4 uIce2;           // x what floats: 1 ice, 2 dust, 3 pollen, 4 embers, 5 spores; y Lara's breath (0 none)
uniform vec4 uIceC;           // rgb their colour
uniform vec4 uBreath;         // xyz her mouth (world), w seconds since this breath began (< 0: none)
uniform vec4 uBreathD;        // xyz the way she faces, w where her feet are (y)
uniform sampler2D uSpeckFloor;
out vec2 vCorner;
out vec3 vSpeck;
out vec3 vCol;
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
void rk_emit_quad(vec3 c, float r, vec3 cam, float bright, float glint, float puff, vec3 col) {
    vec3 rt = uViewMatrix[0].xyz * r, up = uViewMatrix[1].xyz * r;
    vec2 q = vec2((gl_VertexID & 1) == 1 ? 1.0 : -1.0, gl_VertexID >= 2 ? 1.0 : -1.0);
    vec3 p = c + rt * q.x + up * q.y - cam;
    vCorner = q;
    vSpeck = vec3(bright, glint, puff);
    vCol = col;
    gl_Position = uProjMatrix * vec4(dot(uViewMatrix[0].xyz, p), dot(uViewMatrix[1].xyz, p),
                                     dot(uViewMatrix[2].xyz, p), 1.0);
}
void main() {
    vCorner = vec2(0.0);
    vSpeck = vec3(0.0);
    vCol = vec3(0.0);
    vec3 cam = vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);
    if (gl_InstanceID < 5) {
        if (uIce2.y <= 0.0 || uBreath.w < 0.0 || uBreath.w > 2.2) {
            gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
            return;
        }
        int k = gl_InstanceID;
        float a = uBreath.w;
        float g = rk_fog_vol(uBreath.xyz).g;
        vec3 col = mix(vec3(0.85, 0.9, 1.0), uFogB.rgb, 0.3) * (0.25 + 0.75 * g);
        float alpha = smoothstep(0.0, 0.18, a) * (1.0 - smoothstep(0.45, 2.1, a)) * 0.075 * uIce2.y;
        vec3 j = rk_hash(vec3(float(k), 3.7, 1.1));
        float kk = 0.7 + 0.15 * float(k);
        vec3 c = uBreath.xyz + uBreathD.xyz * (10.0 + a * 52.0 * kk) + vec3(0.0, -a * 16.0, 0.0) + j * (5.0 + a * 20.0);
        if (uFogE.x > 0.5) c += rk_shot_move(c);
        rk_emit_quad(c, 6.0 + a * 30.0 * kk, cam, alpha, 0.0, 1.0, col);
        return;
    }
    if (uIce.z <= 0.0) { gl_Position = vec4(2.0, 2.0, 2.0, 1.0); return; }
    const float s = 110.0, H = 900.0;
    int idx = gl_InstanceID - 5;
    int which = idx & 1; idx >>= 1;
    int k = idx & 1; idx >>= 1;
    int gx = (idx % 48) - 24;
    int gz = (idx / 48) - 24;
    vec3 camb = rk_base(cam);          // (the columns lie in the chain's places: the specks stay when the stage changes)
    ivec2 base_c = ivec2(floor(camb.xz / s));
    int cx = base_c.x + gx, cz = base_c.y + gz;
    vec3 h = rk_hash(vec3(float(cx), float(cz), 31.0 + 17.0 * float(k))) * 0.5 + 0.5;
    if (h.z > uIce.z * 0.4) { gl_Position = vec4(2.0, 2.0, 2.0, 1.0); return; }
    vec2 pt = (vec2(float(cx), float(cz)) + 0.5) * s;
    vec2 dxz = pt - camb.xz;
    if (dot(dxz, dxz) > 2650.0 * 2650.0) { gl_Position = vec4(2.0, 2.0, 2.0, 1.0); return; }
    vec2 ptb = pt;
    pt = rk_unbase(vec3(ptb.x, 0.0, ptb.y)).xz;
    ivec2 ic = ivec2(floor((pt - uFogO.xz) * (1.0 / 1024.0)));
    if (ic.x < 0 || ic.y < 0 || ic.x >= int(uFogN.x + 0.5) || ic.y >= int(uFogN.z + 0.5)) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        return;
    }
    vec4 fl = texelFetch(uSpeckFloor, ic, 0);
    float fy = 1e8;
    int found = 0;
    for (int m = 0; m < 4; ++m) {
        float y = fl[m];
        if (y < 1e7 && y > cam.y - 1700.0 && y < cam.y + 3450.0) {
            if (found == which) { fy = y; break; }
            ++found;
        }
    }
    if (fy >= 1e7) { gl_Position = vec4(2.0, 2.0, 2.0, 1.0); return; }
    int kind = int(uIce2.x + 0.5);
    float t = uIce.y;
    vec3 h2 = rk_hash(vec3(float(cz), float(cx), 97.0 + 5.0 * float(k))) * 0.5 + 0.5;
    float up, sway, size;
    if (kind == 4) { up = mod(h.x * H + t * (45.0 + 55.0 * h2.x), H); sway = 26.0; size = 0.0042; }
    else if (kind == 5) { up = mod(h.x * H + t * (4.0 + 7.0 * h2.x), H); sway = 22.0; size = 0.0085; }
    else if (kind == 3) { up = mod(h.x * H - t * (3.0 + 5.0 * h2.x), H); sway = 40.0; size = 0.0050; }
    else if (kind == 2) { up = mod(h.x * H + t * (1.5 + 3.0 * h2.x) * (h2.z > 0.5 ? 1.0 : -1.0), H); sway = 30.0; size = 0.0030; }
    else { up = mod(h.x * H - t * (6.0 + 10.0 * h2.x), H); sway = 16.0; size = 0.0038; }
    float sp = kind == 4 ? 1.6 : 1.0;
    vec3 c = rk_unbase(vec3(ptb.x + (h.y - 0.5) * s * 0.7 + sway * sin(t * sp * (0.21 + 0.2 * h2.y) + 6.28 * h2.z), 0.0,
                            ptb.y + (h2.y - 0.5) * s * 0.7 + sway * cos(t * sp * (0.17 + 0.2 * h2.x) + 6.28 * h.y)));
    c.y = fy - 25.0 - up;
    if (kind >= 2) c += rk_curl(rk_base(c) * (1.0 / 900.0) + vec3(t * 0.03, t * 0.05, -t * 0.02)) * (kind == 4 ? 45.0 : 70.0);
    // In levels with indoor/outdoor air split (Lara's Home), dust specks belong indoors only so they never look like snow outdoors.
    if (uFogE.y > 0.5 && uFogF.z + uFogF.w > 0.0 && rk_roof(c) < 0.5) { gl_Position = vec4(2.0, 2.0, 2.0, 1.0); return; }
    if (uFogE.x > 0.5) c += rk_shot_move(c);   // moved with the air by gunfire (bullet wakes and muzzle puffs)
    float d = length(c - cam);
    float fade = smoothstep(0.0, 90.0, up) * (1.0 - smoothstep(H - 160.0, H, up)) *
                 (1.0 - smoothstep(1500.0, 2500.0, d)) * smoothstep(150.0, 450.0, d);
    if (fade <= 0.01) { gl_Position = vec4(2.0, 2.0, 2.0, 1.0); return; }
    float tw = pow(0.5 + 0.5 * sin(t * (1.3 + 2.6 * h2.z) + 40.0 * h.x), 14.0);
    float g = rk_fog_vol(c).g;
    float bright, glint = 0.0;
    vec3 col = uIceC.rgb;
    if (kind == 1) { bright = (0.08 + 0.6 * g) * (0.15 + 1.6 * tw); glint = tw; }
    else if (kind == 2 || kind == 3) {
        vec3 cr = c - cam;
        vec4 L = uLightPos[0];
        vec3 l = normalize(L.w > 0.5 ? L.xyz - cr : L.xyz);
        float cs = max(dot(l, normalize(cr)), 0.0);
        float ph = 0.12 + 1.7 * cs * cs * cs * cs * cs * cs;
        float lit = rk_lit(cr) * ph;
        if (lit > 0.0) lit *= rk_air_reach(c, L.w > 0.5 ? cam + L.xyz : L.xyz, L.w > 0.5);
        bright = kind == 2 ? (0.02 + 1.8 * lit) * (0.35 + 0.65 * g) * (0.6 + 1.2 * tw)
                           : (0.12 + 0.6 * g) * (0.4 + 1.2 * lit) * (0.7 + 0.6 * tw);
    } else if (kind == 4) {
        float flk = 0.5 + 0.5 * sin(t * (9.0 + 7.0 * h2.y) + 30.0 * h.y);
        bright = 0.55 + 0.9 * flk * flk;
        col = mix(col, vec3(1.0, 0.85, 0.45), flk * 0.5);
    } else bright = (0.1 + 0.4 * g) * (0.6 + 0.5 * sin(t * 0.7 + 20.0 * h.x));
    bright *= fade * uIce.w;
    float r = max(1.4, size * d) * (0.6 + 0.5 * h.y) * (1.0 + 0.8 * glint);
    rk_emit_quad(c, r, cam, bright, glint, 0.0, col);
}
)GLSL";

const char* const kSpeckFs = R"GLSL(
#version 400 core
in vec2 vCorner;
in vec3 vSpeck;
in vec3 vCol;
out vec4 fragColor;
void main() {
    vec2 rk_c = vCorner;
    float rk_r2 = dot(rk_c, rk_c);
    float rk_star = vSpeck.y * (exp(-abs(rk_c.x) * 16.0 - rk_c.y * rk_c.y * 1.2) +
                                exp(-abs(rk_c.y) * 16.0 - rk_c.x * rk_c.x * 1.2));
    float rk_a = vSpeck.z > 0.5 ? exp(-rk_r2 * 3.0) * (1.0 - smoothstep(0.75, 1.0, rk_r2)) * vSpeck.x
               : (exp(-rk_r2 * 6.0) + 0.7 * rk_star) * vSpeck.x * (1.0 - smoothstep(0.7, 1.0, rk_r2));
    if (rk_a < 0.002) discard;
    fragColor = vec4(vCol * rk_a, 0.0);
}
)GLSL";

const char* const kGsMain = R"GLSL(
vec2 rk_plane(vec3 w, int ax) { return ax == 1 ? w.xz : (ax == 0 ? w.zy : w.xy); }
// One blade, wound to face the camera the way the room's own faces are wound (the game culls back faces).
void rk_blade(vec3 b, vec3 base, vec3 fn, vec3 h, vec3 cam, float ws) {
    float flr = clamp(-fn.y, 0.0, 1.0);
    vec3 grow = normalize(mix(fn, vec3(0.0, -1.0, 0.0), 0.6 * flr));
    base -= grow * 2.5;   // (tucks the root slightly into the moss so it never floats on a rock bulge)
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
    float sway = sin(t * 1.65 + dot(base.xz, vec2(0.004, 0.003)) + r1 * 0.65) * gust * uGrass.z;
    vec3 wind = vec3(0.93, 0.0, 0.37) * (sway * height * 0.042);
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
// The grass program's geometry shader: drawn after opaque room draws when the level has grass-capable textures.
#if RK_Q >= 2
const float RK_GRASS_NEAR = 2500.0, RK_GRASS_FAR = 7000.0;
#else
const float RK_GRASS_NEAR = 1400.0, RK_GRASS_FAR = 3800.0;
#endif
void main() {
    if (uGrass.x <= 0.0) return;
    int layer = clamp(int(te_vLayer[0] + 0.5), 0, 2047);
    int cls = clamp(int(rk_lcls(layer) + 0.5), 0, 7);
    float cw = uGrassCls[cls >> 2][cls & 3] * uGrass.x;
    if (cw <= 0.0) return;
    vec3 W0 = te_vWorldPos[0], W1 = te_vWorldPos[1], W2 = te_vWorldPos[2];
    vec3 cam = vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);
    float lod = 1.0 - smoothstep(RK_GRASS_NEAR, RK_GRASS_FAR, length((W0 + W1 + W2) * (1.0 / 3.0) - cam));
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
            if (made >= RK_BLADES || ++tried > 64) return;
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
            if (keep > cw * lod * green || rk_paved(b.x * W0 + b.y * W1 + b.z * W2)) continue;
            ++made;
            rk_blade(b, b.x * W0 + b.y * W1 + b.z * W2, fn, h, cam, ws);
        }
    }
}
)GLSL";

// ------------------------------------------------------------------------------------------------ program swap
struct Var { std::string type, name; };
struct Uni { GLint lp, lq; GLenum type; };
constexpr unsigned long long kNever = ~0ull;
// One of our programs: its uniforms mapped from the game program's, and what was last put into them.
struct Prog {
    home_night::Uniforms home;
    veh_gl::Uniforms veh;
    GLint speech=-1, thin=-1, wide=-1;
    GLint joints = -1, origin = -1, lamps = -1;   // rock_actor.inl
    GLuint q = 0;              // 0: none
    bool sync = true;          // copy the game program's uniform values into q before its next use
    unsigned params_gen = 0;   // which g_params_gen q has
    std::vector<int> map;      // game program location -> q location (-1: none)
    std::vector<Uni> unis;
    // uRock, uRock2, uRock3, uShape, uLayerTab, uCls, uLatO, uRockLat, uGrass, uGrassCls, uSnow, uSnowO, uSnowLat,
    // uSnowDef, uSnow2, uSnow3, uSnow4, uRock4, uSnowPlants, uSnowCol, uSandCol, uRelief, (22 unused), sRelief, uGrassOwn,
    // uSkyTop, uSkyO, uGrassTop, uGrassTopO, uYear
    GLint rock[30] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
                      -1, -1};
    // uFogA, B, C, O, N, Vol, Noise, uShot, E, S, F, uWater, uWaterO, uWaterMap, uRipple, uFlesh, uFleshLat, uIce2, uIceC,
    // uBreath, uBreathD, uWaveTex, uWaveO, uSceneCol, uSceneDep, uScene, uScene2, uFrox, uFroxO, uFroxD, uFogAir, uRkFar
    GLint fog[33] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
                     -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
    // the game's uniforms the froxel pass takes from this program: uViewMatrix[0..3], uProjMatrix, uShadowMatrix,
    // uLightPos[0], uLightCol[0], sShadow (locations in q and in game program p, plus CPU-cached values)
    GLint cam[9] = {-1, -1, -1, -1, -1, -1, -1, -1, -1};
    GLint cam_p[9] = {-1, -1, -1, -1, -1, -1, -1, -1, -1};
    float c_view[16] = {}, c_proj[16] = {}, c_shm[16] = {}, c_lpos[4] = {}, c_lcol[4] = {};
    GLint c_shadow = -1;
    unsigned c_mask = 0;
    GLint ice = -1;            // uIce
    GLint water_ip = -1, scene3 = -1;
    GLint grass_slot = -1;     // uGrassSlot (zero-GS grass ring slot)
    GLint sight = -1;
    bool sight_ready = false;
    GLint guard = -1;
    GLint flash_p = -1, flash_d = -1, halogen = -1;   // uFlashP, uFlashD (chest flashlight)
    unsigned long long ip_frame = kNever;
    float fog_blend = -1.0f;   // what uFogN.w has: 0 the line's own way, 2 added light, 3 multiplied, 4 added light the game's fog fades too (-1 unknown)
    unsigned long long fog_frame = kNever, snow_frame = kNever;   // the frame its per-frame values are of
    float view_k = -1.0f;      // the uRock3 it has (the viewport's height goes into it)
    int turned = 0;            // its shadow map and main light are turned so often a quarter (turn_lights)
};
struct Swap {
    bool skinned = false;
    std::unique_ptr<Swap> town;
    bool checked = false;
    Prog m;   // the stand-in for the game's program (0: not one of the programs we change, or it failed)
    Prog x;   // room copies: the grass blade draw program (instanced VS+FS when nogs_grass, else GS fallback)
    Prog g;   // room copies: the zero-GS grass gather program (VS+TCS+dummy TES/FS, rasterizer discard)
    // still compiling on the driver's threads (the game's own program draws meanwhile): the programs, their shaders
    GLuint pending = 0, pending_x = 0, pending_g = 0;
    GLuint sh_q[4] = {}, sh_x[5] = {}, sh_g[4] = {};
    bool cached_q = false, cached_x = false, cached_g = false;
    bool nogs_grass = false;
    bool p_tess = true, p_nogs_grass = false, p_surface = false;
    int p_tier = -1;
    uint8_t key_q[32] = {}, key_x[32] = {}, key_g[32] = {};
    size_t n_outs = 0, n_vs = 0, n_fs = 0;
    // non-blocking background compilation (when !g_parallel && g_bg_ok): keeps active m/x/g drawing during tier switch
    bool bg_wait = false;
    bool bg_tess = false, bg_nogs = false, bg_surface = false;
    bool bg_want_x = false, bg_want_g = false;
    int bg_tier = -1;
    unsigned bg_gen = 0;
    uint8_t bg_key_q[32] = {}, bg_key_x[32] = {}, bg_key_g[32] = {};
    size_t bg_n_outs = 0, bg_n_vs = 0, bg_n_fs = 0;
    unsigned long long bg_started = 0;
    // a room copy (tessellated: it draws patches) or a cold-fog copy of any other program that draws the world (the
    // game's own stages, the fog put in; it stands in only where the fog is on)
    bool tess = true;
    bool fog_tried = false;
    bool surface = false;   // the water surface's copy (screen-space reflections, its own blending)
    int tier = -1;          // the quality tier its shaders are
    signed char mirrors = -1;   // the game's program reads a reflection picture (window glass, polish); -1 not asked yet
    unsigned long long started = 0;   // when the copy's compile started (GetTickCount64)
};
std::unordered_map<GLuint, Swap> g_swaps;
void samplers_tune();
void frox_reset();
bool frox_build();
void speck_reset();
bool speck_build();
bool eye_build();
bool post_build();
bool g_parallel = false;
bool g_bin_cache_ok = false;
bool g_grass_nogs_ok = false;
bool g_sight_storage = false;
GLuint g_sight_buffer = 0;
int g_sight_pixels = 0;
unsigned long long g_sight_frame = kNever;
bool g_bg_ok = false;
unsigned g_bg_gen = 1;
GLint g_gl_major = 3, g_gl_minor = 2, g_gl_profile = 1;
std::string g_gl_ver_str, g_gl_ren_str;
void bg_init();
const std::wstring& prog_cache_dir();
constexpr GLenum GL_COMPLETION_STATUS_ARB = 0x91B1;
constexpr GLenum GL_COMPUTE_SHADER_ = 0x91B9;
constexpr GLenum GL_SHADER_STORAGE_BUFFER_ = 0x90D2;
constexpr GLenum GL_DRAW_INDIRECT_BUFFER_ = 0x8F3F;
constexpr GLenum GL_RASTERIZER_DISCARD_ = 0x8C89;
constexpr GLenum GL_DYNAMIC_DRAW_ = 0x88E8;
constexpr GLuint GL_COMMAND_BARRIER_BIT_ = 0x00000040u;
constexpr GLuint GL_SHADER_STORAGE_BARRIER_BIT_ = 0x00002000u;
constexpr GLenum GL_PROGRAM_BINARY_RETRIEVABLE_HINT_ = 0x8257;
constexpr GLenum GL_PROGRAM_BINARY_LENGTH_ = 0x8741;
constexpr GLenum GL_NUM_PROGRAM_BINARY_FORMATS_ = 0x87FE;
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

// Auto's first tier, from the graphics card's name: integrated graphics and GeForce MX low, GTX and RTX laptop cards
// medium, other RTX and Radeon RX cards high (Ultra only when chosen). The frame timer lowers it later where needed.
// The Quality row's description says which card the game draws with, and warns when it is the processor's built-in
// graphics while this PC also has a graphics card (Windows decides per program: Settings > Display > Graphics).
void pick_auto_tier(const char* renderer) {
    strncpy_s(g_gpu, renderer, _TRUNCATE);
    std::string r = renderer;
    for (char& ch : r) ch = static_cast<char>(tolower(static_cast<unsigned char>(ch)));
    auto has_s = [&](const char* s) { return r.find(s) != std::string::npos; };
    int t = Q_MEDIUM;
    const bool intel = has_s("intel"), amd = has_s("radeon") || has_s("amd"), nv = has_s("geforce") || has_s("nvidia");
    const bool arc_dgpu_hi = has_s("arc(tm) a5") || has_s("arc(tm) a7") || has_s("arc(tm) b") ||
                             has_s("arc a5") || has_s("arc a7") || has_s("arc b") || has_s("arc(tm) pro") || has_s("arc pro");
    const bool arc_gpu = has_s("arc");   // Arc A3xx and Core Ultra built-in Arc Graphics / 130V / 140V / 140T
    const bool amd_strong_igpu = has_s("780m") || has_s("880m") || has_s("890m") || has_s("8060s") || has_s("8050s");
    const bool strong_igpu = has_s("iris") || has_s("680m") || amd_strong_igpu;
    if (intel) t = arc_dgpu_hi ? Q_HIGH : arc_gpu ? Q_MEDIUM : strong_igpu ? Q_LOW : Q_LOWEST;
    else if (amd) t = has_s(" rx ") || has_s("rx ") ? Q_HIGH : amd_strong_igpu ? Q_MEDIUM : strong_igpu ? Q_LOW : Q_LOWEST;
    else if (nv) t = has_s(" mx") ? Q_LOW : has_s("gtx") ? Q_MEDIUM : has_s("rtx") ? (has_s("laptop") ? Q_MEDIUM : Q_HIGH)
                                                                           : Q_MEDIUM;
    g_auto_tier = t;
    // the PC's display adapters: is there a graphics card the game does not use?
    std::wstring other;
    DISPLAY_DEVICEW dd;
    for (DWORD i = 0; i < 16; ++i) {
        dd = {};
        dd.cb = sizeof dd;
        if (!EnumDisplayDevicesW(nullptr, i, &dd, 0)) break;
        std::wstring s = dd.DeviceString;
        std::wstring l = s;
        for (wchar_t& ch : l) ch = static_cast<wchar_t>(towlower(ch));
        const bool card = l.find(L"geforce") != std::wstring::npos || l.find(L"nvidia") != std::wstring::npos ||
                          l.find(L" rx ") != std::wstring::npos || l.find(L"arc(tm) a") != std::wstring::npos ||
                          l.find(L"arc(tm) b") != std::wstring::npos;
        if (card && other.find(s) == std::wstring::npos) other = s;
    }
    const bool integrated = ((intel && !arc_dgpu_hi && ! has_s("arc(tm) a3") && !has_s("arc a3")) || (amd && !has_s(" rx ") && !has_s("rx ")));
    wchar_t gpu[128];
    MultiByteToWideChar(CP_UTF8, 0, renderer, -1, gpu, 128);
    if (integrated && !other.empty()) {
        swprintf_s(g_gpu_desc, L"The game draws with %ls, the built-in graphics, though this PC also has %ls. In Windows: "
                               L"Settings > Display > Graphics, give tomb123.exe High performance. Auto: lower tiers "
                               L"when slow.", gpu, other.c_str());
        log("rock: the game draws with %s, the built-in graphics, though this PC also has %ls: set tomb123.exe to High "
            "performance in Windows' graphics settings", renderer, other.c_str());
    } else {
        swprintf_s(g_gpu_desc, L"How much the graphics card does. Auto picks by the card (this game draws with %ls) and "
                               L"steps down while a level runs slow. Lowest and Low are for built-in graphics; Ultra adds "
                               L"finer shapes.", gpu);
    }
    if (g_quality == 0) g_tier = g_auto_tier;
    log("rock: quality %s: %s (auto would pick %s)", g_quality == 0 ? "auto" : "set", kTier[tier_now()].name,
        kTier[g_auto_tier].name);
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
              load(g.ProgramUniform4fv, "glProgramUniform4fv") & load(g.ProgramUniform4uiv, "glProgramUniform4uiv") & load(g.ProgramUniform1iv, "glProgramUniform1iv") &
              load(g.ProgramUniformMatrix4fv, "glProgramUniformMatrix4fv") &
              load(g.PatchParameteri, "glPatchParameteri") & load(g.TexImage3D, "glTexImage3D") & load(g.TexSubImage3D, "glTexSubImage3D") &
              load(g.ActiveTexture, "glActiveTexture") & load(g.BindBuffer, "glBindBuffer") &
              load(g.IsProgram, "glIsProgram") & load(g.BlendFuncSeparate, "glBlendFuncSeparate");
    g.Enable = reinterpret_cast<decltype(g.Enable)>(GetProcAddress(ogl, "glEnable"));
    g.Disable = reinterpret_cast<decltype(g.Disable)>(GetProcAddress(ogl, "glDisable"));
    g.BlendFunc = reinterpret_cast<decltype(g.BlendFunc)>(GetProcAddress(ogl, "glBlendFunc"));
    g.DepthMask = reinterpret_cast<decltype(g.DepthMask)>(GetProcAddress(ogl, "glDepthMask"));
    g.DepthFunc = reinterpret_cast<decltype(g.DepthFunc)>(GetProcAddress(ogl, "glDepthFunc"));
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
    g.Finish = reinterpret_cast<decltype(g.Finish)>(GetProcAddress(ogl, "glFinish"));
    g_ssr_ok = load(g.GenFramebuffers, "glGenFramebuffers") & load(g.BindFramebuffer, "glBindFramebuffer") &
               load(g.FramebufferTexture2D, "glFramebufferTexture2D") & load(g.BlitFramebuffer, "glBlitFramebuffer") &
               load(g.CheckFramebufferStatus, "glCheckFramebufferStatus") &
               load(g.GetFramebufferAttachmentParameteriv, "glGetFramebufferAttachmentParameteriv");
    g_ssr_ok = g_ssr_ok && g.ReadBuffer && g.DrawBuffer && g.GetError;
    {   // optional: the samplers' anisotropic filtering, the frame timer
        static auto wgl = reinterpret_cast<PROC(WINAPI*)(LPCSTR)>(
            GetProcAddress(GetModuleHandleW(L"opengl32.dll"), "wglGetProcAddress"));
        auto opt = [&](auto& fn, const char* name) { fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(wgl ? wgl(name) : nullptr); };
        g.GetFloatv = reinterpret_cast<decltype(g.GetFloatv)>(GetProcAddress(ogl, "glGetFloatv"));
        opt(g.IsSampler, "glIsSampler");
        opt(g.GetSamplerParameteriv, "glGetSamplerParameteriv");
        opt(g.GetSamplerParameterfv, "glGetSamplerParameterfv");
        opt(g.SamplerParameteri, "glSamplerParameteri");
        opt(g.SamplerParameterf, "glSamplerParameterf");
        opt(g.GenQueries, "glGenQueries");
        opt(g.GenerateMipmap, "glGenerateMipmap");
        opt(g.ClearBufferData, "glClearBufferData");
        opt(g.ClearBufferfv, "glClearBufferfv");
        opt(g.QueryCounter, "glQueryCounter");
        opt(g.GetQueryObjectiv, "glGetQueryObjectiv");
        opt(g.GetQueryObjectui64v, "glGetQueryObjectui64v");
        opt(g.GenVertexArrays, "glGenVertexArrays");
        opt(g.BindVertexArray, "glBindVertexArray");
        opt(g.DrawArraysInstanced, "glDrawArraysInstanced");
        opt(g.FramebufferTexture, "glFramebufferTexture");
        opt(g.DispatchCompute, "glDispatchCompute");
        opt(g.BindImageTexture, "glBindImageTexture");
        opt(g.MemoryBarrier, "glMemoryBarrier");
        opt(g.VertexAttribPointer, "glVertexAttribPointer");
        opt(g.EnableVertexAttribArray, "glEnableVertexAttribArray");
        opt(g.GetVertexAttribiv, "glGetVertexAttribiv");
        opt(g.GetVertexAttribPointerv, "glGetVertexAttribPointerv");
        opt(g.VertexAttribIPointer, "glVertexAttribIPointer");
        opt(g.GenBuffers, "glGenBuffers");
        opt(g.DeleteBuffers, "glDeleteBuffers");
        opt(g.BufferData, "glBufferData");
        opt(g.BindBufferBase, "glBindBufferBase");
        opt(g.DrawArraysIndirect, "glDrawArraysIndirect");
        opt(g.GetProgramBinary, "glGetProgramBinary");
        opt(g.ProgramBinary, "glProgramBinary");
        opt(g.ProgramParameteri, "glProgramParameteri");
        g.Viewport = reinterpret_cast<decltype(g.Viewport)>(GetProcAddress(ogl, "glViewport"));
    }
    g_gl_ver_str = ver ? ver : "";
    g_gl_ren_str = ren ? ren : "";
    g.GetIntegerv(0x821B /*GL_MAJOR_VERSION*/, &g_gl_major);
    g.GetIntegerv(0x821C /*GL_MINOR_VERSION*/, &g_gl_minor);
    g.GetIntegerv(0x9126 /*GL_CONTEXT_PROFILE_MASK*/, &g_gl_profile);
    for (int e = 0; e < 16 && g.GetError && g.GetError(); ++e) {}
    if (g.GetProgramBinary && g.ProgramBinary && g.ProgramParameteri) {
        GLint nbin = 0;
        g.GetIntegerv(GL_NUM_PROGRAM_BINARY_FORMATS_, &nbin);
        for (int e = 0; e < 16 && g.GetError && g.GetError(); ++e) {}
        g_bin_cache_ok = nbin > 0;
    }
    if (g_bin_cache_ok) (void)prog_cache_dir();   // initialize cache path once on the render thread
    if (g.DispatchCompute && g.MemoryBarrier && g.GenBuffers && g.DeleteBuffers && g.BufferData && g.BindBufferBase &&
        g.DrawArraysIndirect && g.GenVertexArrays && g.BindVertexArray) {
        GLint vs_ssbo = 0, tes_ssbo = 0, cs_ssbo = 0;
        g.GetIntegerv(0x90D6 /*GL_MAX_VERTEX_SHADER_STORAGE_BLOCKS*/, &vs_ssbo);
        g.GetIntegerv(0x90D9 /*GL_MAX_TESS_EVALUATION_SHADER_STORAGE_BLOCKS*/, &tes_ssbo);
        g.GetIntegerv(0x90DB /*GL_MAX_COMPUTE_SHADER_STORAGE_BLOCKS*/, &cs_ssbo);
        for (int e = 0; e < 16 && g.GetError && g.GetError(); ++e) {}
        g_grass_nogs_ok = g.ClearBufferData && g.BindBuffer && vs_ssbo >= 2 && tes_ssbo >= 2 && cs_ssbo >= 2;
    }
    // Remastered can expose a 3.2 context with newer extensions.
    if (g_grass_nogs_ok && g.ClearBufferData && g.BindBuffer) {
        const auto get_proc = reinterpret_cast<PROC(WINAPI*)(LPCSTR)>(
            GetProcAddress(GetModuleHandleW(L"opengl32.dll"), "wglGetProcAddress"));
        auto indexed = reinterpret_cast<const unsigned char*(RK_API*)(GLenum, GLuint)>(
            get_proc ? get_proc("glGetStringi") : nullptr);
        GLint count = 0, blocks = 0;
        g.GetIntegerv(0x821D /*GL_NUM_EXTENSIONS*/, &count);
        g.GetIntegerv(0x90DA /*GL_MAX_FRAGMENT_SHADER_STORAGE_BLOCKS*/, &blocks);
        bool storage = false, pack = false;
        for (GLint i = 0; indexed && i < count; ++i) {
            const char* name = reinterpret_cast<const char*>(indexed(0x1F03, GLuint(i)));
            if (!name) continue;
            storage |= strcmp(name, "GL_ARB_shader_storage_buffer_object") == 0;
            pack |= strcmp(name, "GL_ARB_shading_language_420pack") == 0;
        }
        g_sight_storage = storage && pack && blocks > 0;
    }
    pick_auto_tier(ren ? ren : "");
    {
        static auto wgl = reinterpret_cast<PROC(WINAPI*)(LPCSTR)>(
            GetProcAddress(GetModuleHandleW(L"opengl32.dll"), "wglGetProcAddress"));
        PROC t = wgl ? wgl("glMaxShaderCompilerThreadsARB") : nullptr;
        if (!t && wgl) t = wgl("glMaxShaderCompilerThreadsKHR");
        if (t) {
            reinterpret_cast<void(RK_API*)(GLuint)>(t)(0xFFFFFFFFu);   // as many threads as the driver likes
            g_parallel = true;
        }
        if (!g_parallel && g_bin_cache_ok) bg_init();
        log("rock: shaders compile %s (binary cache %s, compute %s, zero-GS grass %s)",
            g_parallel ? "in the background (parallel shader compile)"
                       : (g_bg_ok ? "in the background (worker contexts)" : "on the spot"),
            g_bin_cache_ok ? "on" : "off",
            (g.DispatchCompute && g.BindImageTexture && g.MemoryBarrier) ? "on" : "off",
            g_grass_nogs_ok ? "on" : "off");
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

// The measuring mode's cuts ([rock] debug_cut, with profile=1; bits): 1 no air in the rooms' tessellation, 2 no light
// shafts, 4 none of the rooms' pixel work (shape normal, bumps, cracks, snow), 8 no tessellation (one piece per
// face), 16 no air anywhere, 32 no grass / specks pass, 64 no water reflections, 128 the textures as the game samples
// them (no sharpening, detail, triplanar), 256 no snow on the surfaces, 512 no fine detail, 1024 no picture finish,
// 2048 no bloom, 4096 no occlusion, 8192 no grading / sharpening / vignette / grain, 16384 no anti-aliasing, 32768
// no pinhole filling, 65536 no sky haze (Lara's Home). Compiled into the shaders (RK_CUT) or checked by the draws.
volatile int g_cut = 0;
// The defines every shader of ours starts with: the quality tier and the cuts.
std::string rk_defs(int tier) {
    return "#define RK_Q " + std::to_string(tier - 1) + "\n#define RK_CUT " + std::to_string(g_cut) + "\n";
}
// ...put after a shader's #version line (or first, without one).
std::string with_tier(const std::string& src, int tier) {
    const std::string def = rk_defs(tier);
    if (src.compare(0, 8, "#version") != 0) return def + src;
    const size_t nl = src.find('\n');
    return nl == std::string::npos ? src + "\n" + def : src.substr(0, nl + 1) + def + src.substr(nl + 1);
}

// the offline test's: a comment that makes the sources (all, or those of one stage) new to the driver's shader cache
std::string g_src_salt;
GLenum g_salt_only = 0;

struct StageSrc { GLenum type; const std::string* src; };
struct AttribSlot { GLint loc; std::string name; };

std::vector<AttribSlot> prog_attribs(GLuint p) {
    std::vector<AttribSlot> out;
    GLint na = 0;
    g.GetProgramiv(p, GL_ACTIVE_ATTRIBUTES, &na);
    for (GLint i = 0; i < na; ++i) {
        char name[128] = {};
        GLint size = 0;
        GLenum type = 0;
        g.GetActiveAttrib(p, static_cast<GLuint>(i), sizeof name, nullptr, &size, &type, name);
        GLint loc = g.GetAttribLocation(p, name);
        if (loc >= 0 && strncmp(name, "gl_", 3) != 0) out.push_back({loc, name});
    }
    std::sort(out.begin(), out.end(), [](const AttribSlot& a, const AttribSlot& b) { return a.name < b.name; });
    return out;
}

void bind_attribs(GLuint q, const std::vector<AttribSlot>& att) {
    for (const auto& a : att) g.BindAttribLocation(q, static_cast<GLuint>(a.loc), a.name.c_str());
}

void prog_cache_key(const StageSrc* stages, size_t nstages, const std::vector<AttribSlot>* att, uint8_t key[32]) {
    Sha256 h;
    static const char kTag[] = "TRR-RKB1";
    h.update(kTag, sizeof kTag);
    h.update(g_gl_ver_str.data(), g_gl_ver_str.size() + 1);
    h.update(g_gl_ren_str.data(), g_gl_ren_str.size() + 1);
    for (size_t i = 0; i < nstages; ++i) {
        const uint32_t tp = static_cast<uint32_t>(stages[i].type);
        const uint32_t ln = static_cast<uint32_t>(stages[i].src->size());
        h.update(&tp, sizeof tp);
        h.update(&ln, sizeof ln);
        if (ln) h.update(stages[i].src->data(), ln);
    }
    if (att) {
        const uint32_t na = static_cast<uint32_t>(att->size());
        h.update(&na, sizeof na);
        for (const auto& a : *att) {
            const int32_t lc = static_cast<int32_t>(a.loc);
            h.update(&lc, sizeof lc);
            h.update(a.name.data(), a.name.size() + 1);
        }
    }
    h.finish(key);
}

const std::wstring& prog_cache_dir() {
    static std::wstring dir;
    static bool init_done = false;
    if (!init_done) {
        init_done = true;
        std::wstring d1 = std::wstring(module_dir()) + L"\\trr_shaders";
        CreateDirectoryW(d1.c_str(), nullptr);
        std::wstring probe = d1 + L"\\_w.tmp";
        FILE* f = nullptr;
        if (_wfopen_s(&f, probe.c_str(), L"wb") == 0 && f) {
            fclose(f);
            DeleteFileW(probe.c_str());
            dir = d1;
        } else {
            wchar_t app[MAX_PATH] = {};
            DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", app, MAX_PATH);
            if (n > 0 && n < MAX_PATH) {
                std::wstring d2 = std::wstring(app) + L"\\TRR";
                CreateDirectoryW(d2.c_str(), nullptr);
                d2 += L"\\shaders";
                CreateDirectoryW(d2.c_str(), nullptr);
                dir = d2;
            }
        }
    }
    return dir;
}

std::wstring prog_cache_path(const uint8_t key[32]) {
    const std::wstring& d = prog_cache_dir();
    if (d.empty()) return {};
    wchar_t hex[65];
    static const wchar_t kHex[] = L"0123456789abcdef";
    for (int i = 0; i < 32; ++i) {
        hex[i * 2] = kHex[key[i] >> 4];
        hex[i * 2 + 1] = kHex[key[i] & 15];
    }
    hex[64] = 0;
    return d + L"\\" + hex + L".bin";
}

std::string prog_key_hex(const uint8_t key[32]) {
    char hex[65];
    static const char kHex[] = "0123456789abcdef";
    for (int i = 0; i < 32; ++i) {
        hex[i * 2] = kHex[key[i] >> 4];
        hex[i * 2 + 1] = kHex[key[i] & 15];
    }
    hex[64] = 0;
    return std::string(hex, 64);
}

bool prog_cache_exists(const uint8_t key[32]) {
    if (!g_bin_cache_ok || !g_src_salt.empty()) return false;
    const std::wstring path = prog_cache_path(key);
    if (path.empty()) return false;
    const DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

GLuint prog_load_binary(GLenum fmt, const uint8_t* data, size_t len) {
    if (!g_bin_cache_ok || !data || !len) return 0;
    for (int e = 0; e < 16 && g.GetError && g.GetError(); ++e) {}
    GLuint q = g.CreateProgram();
    g.ProgramBinary(q, fmt, data, static_cast<GLsizei>(len));
    for (int e = 0; e < 16 && g.GetError && g.GetError(); ++e) {}
    GLint ok = 0;
    g.GetProgramiv(q, GL_LINK_STATUS, &ok);
    if (!ok) {
        g.DeleteProgram(q);
        return 0;
    }
    return q;
}

GLuint prog_cache_load(const uint8_t key[32]) {
    if (!g_bin_cache_ok || !g_src_salt.empty()) return 0;
    const std::wstring path = prog_cache_path(key);
    if (path.empty()) return 0;
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") != 0 || !f) return 0;
    fseek(f, 0, SEEK_END);
    const long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 12 || sz > (32 << 20)) { fclose(f); return 0; }
    uint32_t hdr[3] = {};
    if (fread(hdr, 1, 12, f) != 12 || hdr[0] != 0x31424B52u || hdr[2] == 0 || static_cast<long>(12 + hdr[2]) != sz) {
        fclose(f);
        return 0;
    }
    std::vector<uint8_t> bin(hdr[2]);
    if (fread(bin.data(), 1, bin.size(), f) != bin.size()) { fclose(f); return 0; }
    fclose(f);
    return prog_load_binary(static_cast<GLenum>(hdr[1]), bin.data(), bin.size());
}

bool prog_cache_save_bytes(const uint8_t key[32], GLenum fmt, const uint8_t* data, size_t len) {
    if (!g_bin_cache_ok || !g_src_salt.empty() || !data || !len) return false;
    const std::wstring path = prog_cache_path(key);
    if (path.empty()) return false;
    wchar_t suf[32];
    swprintf_s(suf, L".%lu.tmp", GetCurrentThreadId());
    const std::wstring tmp = path + suf;
    FILE* f = nullptr;
    if (_wfopen_s(&f, tmp.c_str(), L"wb") != 0 || !f) return false;
    const uint32_t hdr[3] = {0x31424B52u, static_cast<uint32_t>(fmt), static_cast<uint32_t>(len)};
    const bool ok = fwrite(hdr, 1, 12, f) == 12 && fwrite(data, 1, len, f) == len;
    fclose(f);
    if (!ok) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    if (!MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return true;
}

void prog_cache_save(const uint8_t key[32], GLuint q) {
    if (!g_bin_cache_ok || !g_src_salt.empty() || !q) return;
    GLint len = 0;
    g.GetProgramiv(q, GL_PROGRAM_BINARY_LENGTH_, &len);
    if (len <= 0 || len > (32 << 20)) return;
    std::vector<uint8_t> bin(static_cast<size_t>(len));
    GLsizei got = 0;
    GLenum fmt = 0;
    for (int e = 0; e < 16 && g.GetError && g.GetError(); ++e) {}
    g.GetProgramBinary(q, len, &got, &fmt, bin.data());
    if ((g.GetError && g.GetError()) || got <= 0 || static_cast<size_t>(got) > bin.size()) return;
    prog_cache_save_bytes(key, fmt, bin.data(), static_cast<size_t>(got));
}

// Background shader compiler for drivers without GL_ARB/KHR_parallel_shader_compile (e.g. Intel Arc OpenGL):
// independent off-screen WGL contexts compile GLSL on worker threads, extract the program binary via glGetProgramBinary,
// persist it atomically to disk, and hand it back to the render thread for ~1 ms glProgramBinary loading (zero freeze).
struct BgStage { GLenum type; std::string src; std::string what; };
struct BgJob {
    std::string hex;
    uint8_t key[32] = {};
    std::vector<BgStage> stages;
    std::vector<AttribSlot> att;
    GLuint game_prog = 0;
    unsigned gen = 0;
};
struct BgResult {
    bool ok = false;
    bool on_disk = false;
    GLenum fmt = 0;
    std::vector<uint8_t> bin;
    std::string err;
};
struct BgCompiler {
    std::mutex mu;
    std::condition_variable cv;
    std::deque<BgJob> q;
    std::unordered_set<std::string> inflight;
    std::unordered_map<std::string, BgResult> done;
    bool paused = false;
    std::atomic<unsigned> cur_gen{1};
    std::atomic<int> active_jobs{0};
    std::atomic<int> batch_done{0};
    std::atomic<int> batch_total{0};
    std::atomic<unsigned> done_gen{0};
    unsigned seen_gen = 0;
    HANDLE ready_ev = nullptr;
    std::atomic<int> ready_ok{0};
    std::atomic<int> ready_left{0};
};
BgCompiler* g_bg = nullptr;

struct BgGl {
    GLuint(RK_API* CreateShader)(GLenum) = nullptr;
    void(RK_API* ShaderSource)(GLuint, GLsizei, const GLchar* const*, const GLint*) = nullptr;
    void(RK_API* CompileShader)(GLuint) = nullptr;
    void(RK_API* GetShaderiv)(GLuint, GLenum, GLint*) = nullptr;
    void(RK_API* GetShaderInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*) = nullptr;
    void(RK_API* DeleteShader)(GLuint) = nullptr;
    GLuint(RK_API* CreateProgram)() = nullptr;
    void(RK_API* AttachShader)(GLuint, GLuint) = nullptr;
    void(RK_API* DetachShader)(GLuint, GLuint) = nullptr;
    void(RK_API* BindAttribLocation)(GLuint, GLuint, const GLchar*) = nullptr;
    void(RK_API* ProgramParameteri)(GLuint, GLenum, GLint) = nullptr;
    void(RK_API* LinkProgram)(GLuint) = nullptr;
    void(RK_API* GetProgramiv)(GLuint, GLenum, GLint*) = nullptr;
    void(RK_API* GetProgramInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*) = nullptr;
    void(RK_API* GetProgramBinary)(GLuint, GLsizei, GLsizei*, GLenum*, void*) = nullptr;
    void(RK_API* DeleteProgram)(GLuint) = nullptr;
    GLenum(RK_API* GetError)() = nullptr;
};

DWORD WINAPI bg_worker_entry(LPVOID param) {
    const bool notify = param != nullptr;
    HMODULE ogl = GetModuleHandleW(L"opengl32.dll");
    using WglCreate = HGLRC(WINAPI*)(HDC);
    using WglMakeCurrent = BOOL(WINAPI*)(HDC, HGLRC);
    using WglDelete = BOOL(WINAPI*)(HGLRC);
    using WglGetProc = PROC(WINAPI*)(LPCSTR);
    using WglCreateAttribs = HGLRC(WINAPI*)(HDC, HGLRC, const int*);
    auto wglCreate = ogl ? reinterpret_cast<WglCreate>(GetProcAddress(ogl, "wglCreateContext")) : nullptr;
    auto wglMake = ogl ? reinterpret_cast<WglMakeCurrent>(GetProcAddress(ogl, "wglMakeCurrent")) : nullptr;
    auto wglDel = ogl ? reinterpret_cast<WglDelete>(GetProcAddress(ogl, "wglDeleteContext")) : nullptr;
    auto wglProc = ogl ? reinterpret_cast<WglGetProc>(GetProcAddress(ogl, "wglGetProcAddress")) : nullptr;
    auto getErr = ogl ? reinterpret_cast<GLenum(RK_API*)()>(GetProcAddress(ogl, "glGetError")) : nullptr;
    HINSTANCE hinst = GetModuleHandleW(nullptr);
    HWND hwnd = CreateWindowExW(0, L"TRR_RK_BGGL", L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, hinst, nullptr);
    HDC hdc = hwnd ? GetDC(hwnd) : nullptr;
    HGLRC rc = nullptr;
    BgGl gl{};
    bool ok = false;
    if (hdc && wglCreate && wglMake && wglDel && wglProc) {
        PIXELFORMATDESCRIPTOR pfd{};
        pfd.nSize = sizeof pfd;
        pfd.nVersion = 1;
        pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        pfd.iPixelType = PFD_TYPE_RGBA;
        pfd.cColorBits = 32;
        pfd.cDepthBits = 24;
        const int pf = ChoosePixelFormat(hdc, &pfd);
        if (pf && SetPixelFormat(hdc, pf, &pfd)) {
            HGLRC tmp = wglCreate(hdc);
            if (tmp && wglMake(hdc, tmp)) {
                rc = tmp;
                auto wglAttribs = reinterpret_cast<WglCreateAttribs>(wglProc("wglCreateContextAttribsARB"));
                if (wglAttribs && g_gl_major >= 3) {
                    const int attr[] = {0x2091 /*MAJOR*/, g_gl_major, 0x2092 /*MINOR*/, g_gl_minor,
                                        0x9126 /*PROFILE*/, g_gl_profile ? g_gl_profile : 1, 0};
                    HGLRC core = wglAttribs(hdc, nullptr, attr);
                    if (core && wglMake(hdc, core)) {
                        wglDel(tmp);
                        rc = core;
                    } else if (core) {
                        wglDel(core);
                    }
                }
                auto ld = [&](auto& fn, const char* nm) {
                    fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(wglProc(nm));
                    return fn != nullptr;
                };
                gl.GetError = getErr;
                ok = ld(gl.CreateShader, "glCreateShader") & ld(gl.ShaderSource, "glShaderSource") &
                     ld(gl.CompileShader, "glCompileShader") & ld(gl.GetShaderiv, "glGetShaderiv") &
                     ld(gl.GetShaderInfoLog, "glGetShaderInfoLog") & ld(gl.DeleteShader, "glDeleteShader") &
                     ld(gl.CreateProgram, "glCreateProgram") & ld(gl.AttachShader, "glAttachShader") &
                     ld(gl.DetachShader, "glDetachShader") & ld(gl.BindAttribLocation, "glBindAttribLocation") &
                     ld(gl.ProgramParameteri, "glProgramParameteri") & ld(gl.LinkProgram, "glLinkProgram") &
                     ld(gl.GetProgramiv, "glGetProgramiv") & ld(gl.GetProgramInfoLog, "glGetProgramInfoLog") &
                     ld(gl.GetProgramBinary, "glGetProgramBinary") & ld(gl.DeleteProgram, "glDeleteProgram");
            } else if (tmp) {
                wglDel(tmp);
            }
        }
    }
    if (notify) {
        if (ok) g_bg->ready_ok.fetch_add(1, std::memory_order_release);
        if (g_bg->ready_left.fetch_sub(1, std::memory_order_acq_rel) == 1 && g_bg->ready_ev)
            SetEvent(g_bg->ready_ev);
    }
    if (!ok) {
        if (rc && wglMake && wglDel) { wglMake(nullptr, nullptr); wglDel(rc); }
        if (hdc && hwnd) ReleaseDC(hwnd, hdc);
        if (hwnd) DestroyWindow(hwnd);
        return 0;
    }
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    for (;;) {
        BgJob job;
        {
            std::unique_lock<std::mutex> lk(g_bg->mu);
            g_bg->cv.wait(lk, [] { return !g_bg->paused && !g_bg->q.empty(); });
            job = std::move(g_bg->q.front());
            g_bg->q.pop_front();
        }
        BgResult res;
        const bool stale = job.gen != 0 && job.gen != g_bg->cur_gen.load(std::memory_order_acquire);
        if (stale) {
            std::lock_guard<std::mutex> lk(g_bg->mu);
            g_bg->inflight.erase(job.hex);
            g_bg->active_jobs.fetch_sub(1, std::memory_order_acq_rel);
            continue;
        }
        if (prog_cache_exists(job.key)) {
            res.ok = true;
            res.on_disk = true;
        } else if (!shortage::spare(shortage::Shaders, [&] {
            std::vector<GLuint> shs;
            bool compiled = true;
            for (const auto& st : job.stages) {
                GLuint sh = gl.CreateShader(st.type);
                const char* srcp = st.src.c_str();
                gl.ShaderSource(sh, 1, &srcp, nullptr);
                gl.CompileShader(sh);
                GLint st_ok = 0;
                gl.GetShaderiv(sh, GL_COMPILE_STATUS, &st_ok);
                if (!st_ok) {
                    char msg[1024] = {};
                    gl.GetShaderInfoLog(sh, sizeof msg - 1, nullptr, msg);
                    res.err = "the " + st.what + " does not compile: " + msg;
                    gl.DeleteShader(sh);
                    compiled = false;
                    break;
                }
                shs.push_back(sh);
            }
            if (compiled) {
                GLuint q = gl.CreateProgram();
                for (GLuint sh : shs) gl.AttachShader(q, sh);
                for (const auto& a : job.att) gl.BindAttribLocation(q, static_cast<GLuint>(a.loc), a.name.c_str());
                gl.ProgramParameteri(q, GL_PROGRAM_BINARY_RETRIEVABLE_HINT_, 1);
                gl.LinkProgram(q);
                GLint lnk = 0;
                gl.GetProgramiv(q, GL_LINK_STATUS, &lnk);
                for (GLuint sh : shs) { gl.DetachShader(q, sh); gl.DeleteShader(sh); }
                shs.clear();
                if (!lnk) {
                    char msg[1024] = {};
                    gl.GetProgramInfoLog(q, sizeof msg - 1, nullptr, msg);
                    res.err = std::string("link failed: ") + msg;
                } else {
                    GLint len = 0;
                    gl.GetProgramiv(q, GL_PROGRAM_BINARY_LENGTH_, &len);
                    if (len > 0 && len <= (32 << 20)) {
                        res.bin.resize(static_cast<size_t>(len));
                        GLsizei got = 0;
                        GLenum fmt = 0;
                        for (int e = 0; e < 16 && gl.GetError && gl.GetError(); ++e) {}
                        gl.GetProgramBinary(q, len, &got, &fmt, res.bin.data());
                        if (!(gl.GetError && gl.GetError()) && got > 0 && static_cast<size_t>(got) <= res.bin.size()) {
                            res.bin.resize(static_cast<size_t>(got));
                            res.fmt = fmt;
                            res.ok = true;
                            res.on_disk = prog_cache_save_bytes(job.key, fmt, res.bin.data(), res.bin.size());
                        } else {
                            res.bin.clear();
                            res.err = "glGetProgramBinary failed";
                        }
                    } else {
                        res.err = "program binary length zero";
                    }
                }
                gl.DeleteProgram(q);
            } else {
                for (GLuint sh : shs) gl.DeleteShader(sh);
            }
        })) {
            res = BgResult();                                               // the game's own program draws on
            res.err = "no memory";
        }
        {
            std::lock_guard<std::mutex> lk(g_bg->mu);
            g_bg->inflight.erase(job.hex);
            shortage::spare(shortage::Shaders, [&] { g_bg->done[job.hex] = std::move(res); });
            if (job.gen == g_bg->cur_gen.load(std::memory_order_acquire))
                g_bg->batch_done.fetch_add(1, std::memory_order_release);
            g_bg->active_jobs.fetch_sub(1, std::memory_order_acq_rel);
            g_bg->done_gen.fetch_add(1, std::memory_order_release);
        }
    }
}

void bg_pause(bool p) {
    if (!g_bg) return;
    {
        std::lock_guard<std::mutex> lk(g_bg->mu);
        g_bg->paused = p;
    }
    if (!p) g_bg->cv.notify_all();
}

void bg_init() {
    if (g_bg) return;
    WNDCLASSW wc{};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"TRR_RK_BGGL";
    RegisterClassW(&wc);
    g_bg = new BgCompiler();
    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    // 2 worker contexts keep Intel IGC's internal multi-threading saturated without contending on the ICD lock
    const int n_workers = si.dwNumberOfProcessors >= 4 ? 2 : 1;
    g_bg->ready_ev = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_bg->ready_left.store(n_workers, std::memory_order_release);
    int spawned = 0;
    for (int i = 0; i < n_workers; ++i) {
        HANDLE h = CreateThread(nullptr, 0, &bg_worker_entry, reinterpret_cast<LPVOID>(1), 0, nullptr);
        if (h) { CloseHandle(h); ++spawned; }
    }
    if (spawned < n_workers) {
        const int rem = g_bg->ready_left.fetch_sub(n_workers - spawned, std::memory_order_acq_rel) - (n_workers - spawned);
        if (rem <= 0 && g_bg->ready_ev) SetEvent(g_bg->ready_ev);
    }
    if (g_bg->ready_ev) {
        WaitForSingleObject(g_bg->ready_ev, 4000);
        CloseHandle(g_bg->ready_ev);
        g_bg->ready_ev = nullptr;
    }
    if (g_bg->ready_ok.load(std::memory_order_acquire) >= 1) g_bg_ok = true;
}

void bg_submit(const uint8_t key[32], std::vector<BgStage> stages, const std::vector<AttribSlot>* att,
               GLuint game_prog, bool front = true) {
    if (!g_bg_ok || !g_bg) return;
    if (prog_cache_exists(key)) {
        g_bg->done_gen.fetch_add(1, std::memory_order_release);
        return;
    }
    const std::string hex = prog_key_hex(key);
    std::lock_guard<std::mutex> lk(g_bg->mu);
    if (g_bg->done.count(hex)) {
        g_bg->done_gen.fetch_add(1, std::memory_order_release);
        return;
    }
    if (g_bg->inflight.count(hex)) return;
    g_bg->inflight.insert(hex);
    BgJob job;
    job.hex = hex;
    memcpy(job.key, key, 32);
    job.stages = std::move(stages);
    if (att) job.att = *att;
    job.game_prog = game_prog;
    job.gen = g_bg_gen;
    if (front) g_bg->q.push_front(std::move(job));
    else g_bg->q.push_back(std::move(job));
    g_bg->active_jobs.fetch_add(1, std::memory_order_acq_rel);
    g_bg->batch_total.fetch_add(1, std::memory_order_release);
    g_bg->cv.notify_one();
}

// 0: still compiling, 1: ready (on disk or in done), -1: failed
int bg_key_state(const uint8_t key[32]) {
    if (prog_cache_exists(key)) return 1;
    if (!g_bg) return -1;
    const std::string hex = prog_key_hex(key);
    std::lock_guard<std::mutex> lk(g_bg->mu);
    auto it = g_bg->done.find(hex);
    if (it != g_bg->done.end()) return it->second.ok ? 1 : -1;
    return g_bg->inflight.count(hex) ? 0 : -1;
}

GLuint bg_take_program(const uint8_t key[32], std::string* err_out = nullptr) {
    if (g_bg) {
        const std::string hex = prog_key_hex(key);
        GLenum fmt = 0;
        std::vector<uint8_t> bin;
        bool has_mem = false;
        {
            std::lock_guard<std::mutex> lk(g_bg->mu);
            auto it = g_bg->done.find(hex);
            if (it != g_bg->done.end()) {
                if (!it->second.ok) {
                    if (err_out) *err_out = it->second.err;
                    return 0;
                }
                if (!it->second.bin.empty()) {
                    fmt = it->second.fmt;
                    if (it->second.on_disk) bin = std::move(it->second.bin);
                    else bin = it->second.bin;
                    has_mem = true;
                }
            }
        }
        if (has_mem) {
            GLuint q = prog_load_binary(fmt, bin.data(), bin.size());
            if (q) return q;
        }
    }
    return prog_cache_load(key);
}

// A program of ours that is wanted now: at the first start on a new PC the driver needs seconds for some of them. The window goes on
// asking for its messages meanwhile (none is taken or sent on), or Windows calls the game hung and offers to close it.
void linked(GLuint q, const char* what) {
    const unsigned long long t0 = GetTickCount64();
    MSG m;
    for (GLint done = 0;;) {
        PeekMessageW(&m, nullptr, 0, 0, PM_NOREMOVE | PM_QS_INPUT);
        if (!g_parallel) break;                          // the question after it waits by itself
        g.GetProgramiv(q, GL_COMPLETION_STATUS_ARB, &done);
        if (done || GetTickCount64() - t0 > 180000) break;
        Sleep(3);
    }
    const unsigned long long ms = GetTickCount64() - t0;
    if (ms > 700) log("rock: %s: the driver needed %llu ms", what, ms);
}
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

// Capture only the nearest obstructing surface, then composite it once over
// the finished scene. This avoids sorting a vehicle's windows, cabin and shell.
void sight_shader(std::string& fs) {
    if (!g_sight_storage) return;
    const size_t version = fs.find("#version");
    const size_t end = version == std::string::npos ? 0 : fs.find('\n', version) + 1;
    fs.insert(end, "#extension GL_ARB_shader_storage_buffer_object : require\n"
                   "#extension GL_ARB_shading_language_420pack : require\n"
                   "#define RK_SIGHT_LAYER 1\n");
}

constexpr const char* kSightCover = R"GLSL(
uniform vec4 uSightTarget;  // feet relative to the camera, maximum coverage removed
float rk_cover(vec3 rel) {
    // A negative weight marks the shortened driving corridor.
    bool driving = uSightTarget.w < 0.0;
    if (uSightTarget.w == 0.0) return 0.0;
    vec3 toFeet = uSightTarget.xyz;
    vec3 delta = toFeet - rel;
    float d2 = dot(toFeet.xz, toFeet.xz);
    if (d2 < 490000.0 || d2 > 67108864.0) return 0.0;
    float t = dot(rel.xz, toFeet.xz) / d2;
    if (t <= 0.0 || t >= 1.0) return 0.0;
    float dist = sqrt(d2);
    float gap = (1.0 - t) * dist;
    // Leave the player, her backpack, feet and the ground intact.
    if (gap <= 245.0 || delta.y < 105.0) return 0.0;
    vec3 off = rel - t * toFeet;
    off.y += clamp(-off.y, 125.0*t, 680.0*t);
    float r = max(t, 0.095);
    float reach = clamp(0.47*dist, 800.0, 1780.0);
    float edge = driving ? 1.0 - smoothstep(410.0*r+145.0, 1250.0*r+345.0, length(off))
                         : 1.0 - smoothstep(190.0*r, reach*r, length(off));
    if (edge <= 0.0) return 0.0;
    float fade = edge * smoothstep(245.0, 460.0, gap)
                      * smoothstep(105.0, 205.0, delta.y)
                      * smoothstep(700.0, 1060.0, dist) * abs(uSightTarget.w);
    return fade;
}
)GLSL";

constexpr const char* kSightFade = R"GLSL(
#ifdef RK_SIGHT_LAYER
layout(std430, binding=5) buffer SightLayer { uint rk_layer[]; };
#endif
bool rk_obstructs(vec3 rel, vec3 colour) {
    float fade = rk_cover(rel);
    if (fade < 0.008) return false;
#ifdef RK_SIGHT_LAYER
    // 14 bits distance (half a unit) separate glass and bodywork. Rebuild
    // coverage in the final pass so the rest can hold 6 bits per channel.
    // Atomic min is independent of primitive order and has no readback.
    ivec2 p = ivec2(gl_FragCoord.xy - uFroxO.xy);
    ivec2 size = ivec2(uFroxO.zw);
    if (any(lessThan(p, ivec2(0))) || any(greaterThanEqual(p, size))) return false;
    int at = p.y * size.x + p.x;
    if (at >= rk_layer.length()) return false;
    // Encode dark colours with extra precision before quantisation.
    uvec3 c = uvec3(sqrt(clamp(colour, 0., 1.)) * 63. + 0.5);
    uint code = (uint(min(16382., length(rel) * 2.)) << 18u) |
                (c.r << 12u) | (c.g << 6u) | c.b;
    atomicMin(rk_layer[at], code);
    return true;
#else
    // Stationary screen-door fallback on older hardware.
    float threshold = fract(52.9829189 * fract(dot(floor(gl_FragCoord.xy), vec2(0.06711056, 0.00583715))));
    return threshold < fade;
#endif
}
)GLSL";

// Puts the cold fog into a pixel shader: its functions before `out vec4 fragColor;`, and after each of the game's fog
// lines (d.xyz = mix(<fog colour>, d.xyz, vFog);) the cold fog over that, by `rel` (the pixel from the eye, world axes).
// The game's fog colour says how the pixel is blended: premultiplied, opaque, added (black) or multiplied (white).
// False when the shader has no fog line (it does not draw the world: the HUD, the shadow maps...).
// rel nullptr: a room copy's pixel shader, whose fog the tessellation evaluation worked out (vColdFog).
bool inject_fog(std::string& f, const char* rel, bool room = false) {
    static const char* const kHead = "d.xyz = mix(";
    static const char* const kTail = ", d.xyz, vFog);";
    size_t ao = f.find("out vec4 fragColor;");
    if (ao == std::string::npos || f.find(kHead) == std::string::npos) return false;
    // Keep shadow maps, sky, HUD, and water out.
    bool sight = false;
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
        std::string line = f.substr(a, e - a);
        std::string home;
        if (mode == 0 || mode == 1) {
            line.replace(line.find("uFogColor.xyz"), strlen("uFogColor.xyz"), "rk_horizon(uFogColor.xyz)");
            if (room) home = "d.xyz = rk_lantern(d.xyz); ";
            else if (rel) home = "d.xyz = rk_lenses(d.xyz * rk_local_light(rk_fwp,vec3(0.),true),rk_fwp); ";
            else if (f.find("in vec3 vWorldPos;") != std::string::npos)
                home = "d.xyz = rk_lenses(d.xyz * rk_local_light(vWorldPos,vec3(0.,-1.,0.),false),vWorldPos); ";
            if (!home.empty()) home = "if ((uHomeTime.x > 0. || uShowers.x > 0. || uShowers.w > 0. || uCityGlow.w > .5) && uFogN.w < 1.5) { " + home + "} ";
        }
        if (room && f.find("in vec3 vWorldPos;") != std::string::npos) // JOY strip: Mill Lea above the turf
            home += "if(uHomeInfo.x>0. && abs(vWorldPos.x-3584.)<4608. && abs(vWorldPos.z-105472.)<1450. && vWorldPos.y<365.+.063*vWorldPos.x) discard; ";
        // braces: the game's line may be the whole body of an if / else
        const std::string f_of = std::string("rk_air(") + (rel ? rel : "vPos") + ")";
        // The flashlight and the fill round Lara light what the draw covers, not light added on top (uFogN.w 2) or
        // multiplied (3): an added sprite's texture is opaque over its whole square (black where it shows nothing),
        // so each sprite near Lara showed as a pale square, a stack of nested rectangles round her head.
        const std::string fl_hit = rel && (mode == 0 || mode == 1)
                                       ? " if (uFogN.w < 1.5) { vec3 rk_fl = rk_flash_obj(rk_fwp); d.xyz = d.xyz * (1.0 + rk_fl * 1.55) + rk_fl * (0.045 * d.w); }"
                                       : "";
        // (uFogN.w 4: added light the game's line fades to nothing instead of toward its fog colour, fog_blend)
        if (!room && (mode == 0 || mode == 1)) sight = true;
        const std::string put = "{ " + home + "if (uFogN.w > 3.5) d.xyz *= vFog; else { " + line + " }" + fl_hit +
                                " d = rk_fog_apply(d, " + f_of + ", " + std::to_string(mode) + "); }";
        f.replace(a, e - a, put);
        a += put.size() - 1;
        ++lines;
    }
    if (!lines) return false;
    f.insert(ao, std::string(kFroxUse) + kFogApply + (sight ? std::string(kSightCover) + kSightFade : "") + home_night::common + home_night::surface +
                 (room ? home_night::windows : ""));   // (the air from the froxel volume, per pixel)
    if (sight) sight_shader(f);
    return true;
}

// Run after the game's alpha test and all tinting. A transparent leaf texel
// must not reserve a depth in the foreground buffer.
void wrap_sight(std::string& f, const char* position) {
    if (f.find("bool rk_obstructs(") == std::string::npos) return;
    const size_t main_at = f.rfind("void main(");
    if (main_at == std::string::npos) return;
    f.replace(main_at, strlen("void main("), "void rk_surface_base(");
    f += std::string("\nvoid main() { rk_surface_base(); if (uFogN.w < 1.5 && rk_obstructs(") +
        position + ", fragColor.rgb)) discard; }\n";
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
              "    ref = rk_horizon(ref);\n"
              "    rk_wadd *= mix(1.0, .34, uHomeTime.x);\n"
              "    vec4 color = vec4(ref * Fd * 2.0 + rk_wadd, 0.0);\n"
              // seen from above with this frame's scene copy: the whole water, opaque (alpha 1 with the copy's blend:
              // one, one minus source alpha)
              "    if (uScene2.x > 0.5 && pos.y > 1.0) color = rk_ssr_water(pos, n, ref * 2.0) + vec4(rk_wadd, 0.0);");
    f.insert(a + strlen(kN),
             "\n    {\n"
             "        vec2 rk_s = rk_surface_slope(vPos.xz + vec2(uViewMatrix[0].w, uViewMatrix[2].w));\n"
             "        n = normalize(n + vec3(rk_s.x, 0.0, rk_s.y));\n"
             "    }");
    f.insert(f.find("out vec4 fragColor;"), std::string(kNoise) + kWater + home_night::common);
    return true;
}

// The game's vertex fog in a copy of one of its vertex shaders (exp(-(d / 15000)^2), and the straight fade from 12 to
// 20 blocks some of them use) swapped for kFarFog's, which follows the Fog and Render distances. False: none there.
bool far_fog_vs(std::string& vs) {
    static const char* const kGauss =
        "exp(-((length(p.xyz) / ((30.0 * 1000.0) / 2))*(length(p.xyz) / ((30.0 * 1000.0) / 2))))";
    static const char* const kLin = "(1.0 - clamp((length(p.xyz) - 12288.0) / 8192.0, 0.0, 1.0))";
    if (vs.find("void main(") == std::string::npos) return false;
    bool any = false;
    for (int k = 0; k < 2; ++k) {
        const std::string from = k ? kLin : kGauss, to = k ? "rk_far_lin(p.xyz)" : "rk_far_t(p.xyz)";
        for (size_t at = vs.find(from); at != std::string::npos; at = vs.find(from, at + to.size())) {
            vs.replace(at, from.size(), to);
            any = true;
        }
    }
    if (any) vs.insert(vs.find("void main("), kFarFog);
    return any;
}

// Starts the stand-in for game program `p` if it is a room program: compiled and linked into s.pending, finished by
// finish_build once the link is done. Returns false (nothing pending, s.q stays 0) otherwise.
bool build(GLuint p, Swap& s, bool cache_only = false) {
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

    // vertex shader: unchanged but for its fog (the evaluation stage's own decides; the same), its outputs renamed vs_*
    std::string v2 = "#version 400 core\n";
    for (const auto& o : outs) v2 += "#define " + o.name + " vs_" + o.name + "\n";
    std::string vs_far = vs;
    far_fog_vs(vs_far);
    v2 += without_version(vs_far);

    // tessellation control: copy through, edge levels from the undisplaced edge (same for both faces of an edge, sorted
    // lexicographically so shared edges are 100% bit-identical in both windings), so many pixels long on the screen.
    // Flat architectural faces (masonry, carvings, tiles, metal, water) where all lattice corners have zero shape weight,
    // no flesh pulse and no nearby snow/sand stay at tessellation level 1.0 instead of subdividing into thousands of
    // micro-triangles. Patches wholly outside the view (with margin uRock4.x) are dropped (level 0).
    const bool layer = has(outs, "vLayer");
    const int tier = tier_now();
    const std::string clip_helpers =
        "vec4 rk_clip(vec3 p) {\n"
        "    return uProjMatrix * vec4(dot(uViewMatrix[0].xyz, p), dot(uViewMatrix[1].xyz, p), dot(uViewMatrix[2].xyz, p), 1.0);\n}\n"
        "bool rk_outside(float m) {\n"
        "    vec4 a = rk_clip(vs_vPos[0]), b = rk_clip(vs_vPos[1]), c = rk_clip(vs_vPos[2]);\n"
        "    mat4 P = uProjMatrix;\n"
        "    float aw = abs(P[0][3]) + abs(P[1][3]) + abs(P[2][3]);\n"
        "    float mx = m * (abs(P[0][0]) + abs(P[1][0]) + abs(P[2][0]) + aw);\n"
        "    float my = m * (abs(P[0][1]) + abs(P[1][1]) + abs(P[2][1]) + aw);\n"
        "    float mz = m * (abs(P[0][2]) + abs(P[1][2]) + abs(P[2][2]) + aw);\n"
        "    if (max(a.x + a.w, max(b.x + b.w, c.x + c.w)) < -mx) return true;\n"
        "    if (min(a.x - a.w, min(b.x - b.w, c.x - c.w)) > mx) return true;\n"
        "    if (max(a.y + a.w, max(b.y + b.w, c.y + c.w)) < -my) return true;\n"
        "    if (min(a.y - a.w, min(b.y - b.w, c.y - c.w)) > my) return true;\n"
        "    return max(a.z + a.w, max(b.z + b.w, c.z + c.w)) < -mz;\n}\n";
    std::string tc = "#version 400 core\n" + rk_defs(tier) +
                     "layout(vertices = 3) out;\nuniform vec4 uRock;\nuniform vec4 uRock3;\nuniform vec4 uRock4;\n"
                     "uniform vec4 uSnow4;\nuniform sampler3D uSnowLat;\nuniform vec4 uFlesh;\nuniform sampler3D uFleshLat;\n"
                     "uniform mat4 uProjMatrix;\nuniform vec4 uViewMatrix[4];\n" + kLattice;
    for (const auto& o : outs) tc += "in " + o.type + " vs_" + o.name + "[];\nout " + o.type + " tc_" + o.name + "[];\n";
    tc += "float rk_level(vec3 a, vec3 b) {\n"
          "    float seg = max(uRock3.x, length((a + b) * 0.5) * uRock3.y / max(abs(uProjMatrix[1][1]), 0.05));\n"
          "    return clamp(distance(a, b) / seg, 1.0, uRock3.z);\n}\n"
          "bool rk_point_flat(vec3 w) {\n"
          "    if (uLatO.w < 0.5) return true;\n"
          "    if (uRock.w > 0.5 && rk_field(w).w > 0.001) return false;\n"
          "    if (uFlesh.x > 0.0) {\n"
          "        vec3 fsz = vec3(textureSize(uFleshLat, 0));\n"
          "        vec3 fc = (w - uLatO.xyz) / vec3(1024.0, 256.0, 1024.0);\n"
          "        if (all(greaterThanEqual(fc, vec3(-0.5))) && all(lessThanEqual(fc, fsz - 0.5)))\n"
          "            if (textureLod(uFleshLat, (fc + 0.5) / fsz, 0.0).r >= 0.005) return false;\n"
          "    }\n"
          "    if (uRock.w > 0.5 && uSnow4.w >= 0.5) {\n"
          "        ivec3 ssz = textureSize(uSnowLat, 0);\n"
          "        vec3 g = (w - uLatO.xyz) / vec3(1024.0, 256.0, 1024.0);\n"
          "        ivec2 c0 = ivec2(floor(g.xz));\n"
          "        int j0 = int(floor(g.y)) - 1;\n"
          "        if (c0.x < ssz.x && c0.y < ssz.z && c0.x + 1 >= 0 && c0.y + 1 >= 0 && j0 < ssz.y && j0 + 3 >= 0) {\n"
          "            vec3 invSz = 1.0 / vec3(ssz);\n"
          "            vec2 tc_xz = (clamp(vec2(c0) + 0.5, vec2(0.0), vec2(ssz.xz) - 1.0) + 0.5) * invSz.xz;\n"
          "            float jy0 = (clamp(float(j0) + 0.5, 0.0, float(ssz.y) - 1.0) + 0.5) * invSz.y;\n"
          "            float jy1 = (clamp(float(j0) + 2.5, 0.0, float(ssz.y) - 1.0) + 0.5) * invSz.y;\n"
          "            vec2 s0 = textureLod(uSnowLat, vec3(tc_xz.x, jy0, tc_xz.y), 0.0).rg;\n"
          "            vec2 s1 = textureLod(uSnowLat, vec3(tc_xz.x, jy1, tc_xz.y), 0.0).rg;\n"
          "            if ((s0.x + s0.y + s1.x + s1.y) >= 0.01) return false;\n"
          "        }\n"
          "    }\n"
          "    return true;\n}\n"
          "float rk_edge_level(vec3 pa, vec3 pb, vec3 wa, vec3 wb) {\n"
          "    if (wa.x > wb.x || (wa.x == wb.x && (wa.y > wb.y || (wa.y == wb.y && wa.z > wb.z)))) {\n"
          "        vec3 tw = wa; wa = wb; wb = tw;\n"
          "        vec3 tp = pa; pa = pb; pb = tp;\n"
          "    }\n"
          "    vec3 d = abs(wb - wa);\n"
          "    int n = clamp(int(ceil(max(d.y * (1.0 / 128.0), max(d.x, d.z) * (1.0 / 512.0)))), 1, 16);\n"
          "    bool flat_e = true;\n"
          "    for (int i = 0; i <= n; ++i) {\n"
          "        if (!rk_point_flat(mix(wa, wb, float(i) / float(n)))) { flat_e = false; break; }\n"
          "    }\n"
          "    return flat_e ? 1.0 : rk_level(pa, pb);\n}\n" +
          clip_helpers +
          "void main() {\n";
    for (const auto& o : outs) tc += "    tc_" + o.name + "[gl_InvocationID] = vs_" + o.name + "[gl_InvocationID];\n";
    tc += "    gl_out[gl_InvocationID].gl_Position = gl_in[gl_InvocationID].gl_Position;\n"
          "    if (gl_InvocationID == 0) {\n"
          "        if (rk_outside(uRock4.x)) {\n"
          "            gl_TessLevelOuter[0] = 0.0; gl_TessLevelOuter[1] = 0.0; gl_TessLevelOuter[2] = 0.0;\n"
          "            gl_TessLevelInner[0] = 0.0;\n"
          "        } else {\n"
          "#if (RK_CUT & 8) != 0\n"
          "            gl_TessLevelOuter[0] = 1.0; gl_TessLevelOuter[1] = 1.0; gl_TessLevelOuter[2] = 1.0;\n"
          "            gl_TessLevelInner[0] = 1.0;\n"
          "#else\n"
          "            float o0 = rk_edge_level(vs_vPos[1], vs_vPos[2], vs_vWorldPos[1], vs_vWorldPos[2]);\n"
          "            float o1 = rk_edge_level(vs_vPos[2], vs_vPos[0], vs_vWorldPos[2], vs_vWorldPos[0]);\n"
          "            float o2 = rk_edge_level(vs_vPos[0], vs_vPos[1], vs_vWorldPos[0], vs_vWorldPos[1]);\n"
          "            float inn = max(o0, max(o1, o2));\n"
          "            if (inn <= 1.0 && !rk_point_flat((vs_vWorldPos[0] + vs_vWorldPos[1] + vs_vWorldPos[2]) * (1.0 / 3.0)))\n"
          "                inn = max(rk_level(vs_vPos[1], vs_vPos[2]), max(rk_level(vs_vPos[2], vs_vPos[0]), rk_level(vs_vPos[0], vs_vPos[1])));\n"
          "            gl_TessLevelOuter[0] = o0; gl_TessLevelOuter[1] = o1; gl_TessLevelOuter[2] = o2;\n"
          "            gl_TessLevelInner[0] = inn;\n"
          "#endif\n"
          "        }\n    }\n}\n";

    // what the tessellation evaluation adds for the room pixel shader
    std::vector<Var> extra = {{"vec3", "vFaceN"}, {"vec4", "vRock"}, {"vec3", "vUndisp"}, {"vec3", "vAvgN"},
                              {"vec4", "vSnowW"}};
    if (tier <= Q_LOW) extra.push_back({"vec3", "vShapeN"});   // (Low, Lowest: the shape's normal per point)
    auto comps = [](const std::string& t) { return t == "vec4" ? 4 : t == "vec3" ? 3 : t == "vec2" ? 2 : 1; };
    int per_vertex = 5;   // gl_Position (4) + vBladeV (1)
    for (const auto& o : outs) per_vertex += comps(o.type);
    const int max_vertices = g_gs_components / per_vertex < g_gs_vertices ? g_gs_components / per_vertex : g_gs_vertices;
    int blades = max_vertices / 5;
    if (blades > 8) blades = 8;
    const bool want_grass = fs_rock && layer && has(outs, "vTexCoord") && kTier[tier].extras;
    // Check whether outs can pack into 6 x vec4 (24 floats) for the zero-GS SSBO + glDrawArraysIndirect grass path.
    auto out_info = [](const std::string& t, int& nc, char& kind) -> bool {
        if (t == "float") { nc = 1; kind = 'f'; return true; }
        if (t == "vec2")  { nc = 2; kind = 'f'; return true; }
        if (t == "vec3")  { nc = 3; kind = 'f'; return true; }
        if (t == "vec4")  { nc = 4; kind = 'f'; return true; }
        if (t == "int")   { nc = 1; kind = 'i'; return true; }
        if (t == "ivec2") { nc = 2; kind = 'i'; return true; }
        if (t == "ivec3") { nc = 3; kind = 'i'; return true; }
        if (t == "ivec4") { nc = 4; kind = 'i'; return true; }
        if (t == "uint")  { nc = 1; kind = 'u'; return true; }
        if (t == "uvec2") { nc = 2; kind = 'u'; return true; }
        if (t == "uvec3") { nc = 3; kind = 'u'; return true; }
        if (t == "uvec4") { nc = 4; kind = 'u'; return true; }
        return false;
    };
    int blade_floats = 12;   // wp.xyz (3), n.xyz (3), h.xyz (3), snow_tn*ws_scale (3)
    bool pack_ok = true;
    for (const auto& o : outs) {
        if (o.name == "vPos" || o.name == "vWorldPos" || o.name == "vFog" || o.name == "vNormal") continue;
        int nc = 0; char kind = 0;
        if (!out_info(o.type, nc, kind)) { pack_ok = false; break; }
        blade_floats += nc;
    }
    const bool use_nogs = want_grass && g_grass_nogs_ok && pack_ok && blade_floats <= 24;
    const bool want_gs = want_grass && !use_nogs && blades >= 1;

    // tessellation evaluation: interpolate, displace along the corners' shared normal, project
    auto make_te = [&](bool gs) {
        std::string te = "#version 400 core\n" + rk_defs(tier) +
                         "layout(triangles, fractional_odd_spacing, " + (g_set.cw ? "cw" : "ccw") + ") in;\n";
        if (gs) {   // its outputs go to the grass geometry shader (slimmed: only game outs + te_vFaceN)
            for (const auto& o : outs) te += "#define " + o.name + " te_" + o.name + "\n";
            for (const auto& o : extra) te += "#define " + o.name + " te_" + o.name + "\n";
        }
        te += "uniform mat4 uProjMatrix;\nuniform vec4 uViewMatrix[4];\nuniform vec4 uRock3;\n";
        for (const auto& o : outs) te += "in " + o.type + " tc_" + o.name + "[];\nout " + o.type + " " + o.name + ";\n";
        if (gs) te += "out vec3 te_vFaceN;\n";
        else for (const auto& o : extra) te += "out " + o.type + " " + o.name + ";\n";
        te += kNoise;
        te += kFarFog;
        te += kHeight;
        te += kLattice;
        te += kFlesh;
        te += kSnowMap;
        te += kSnowLat;
        te += "void main() {\n    vec3 b = gl_TessCoord;\n";
        if (gs) te += "    vec4 te_vRock, te_vSnowW; vec3 te_vUndisp, te_vAvgN, te_vShapeN;\n";
        for (const auto& o : outs) {
            if (o.name == "vPos" || o.name == "vWorldPos" || o.name == "vFog" || o.name == "vNormal") continue;
            bool integer = o.type[0] == 'i' || o.type[0] == 'u';
            if (integer) te += "    " + o.name + " = tc_" + o.name + "[0];\n";
            else te += "    " + o.name + " = b.x * tc_" + o.name + "[0] + b.y * tc_" + o.name + "[1] + b.z * tc_" + o.name + "[2];\n";
        }
        te += layer ? "    float rk_room_layer = tc_vLayer[0];\n" : "    float rk_room_layer = -2.0;\n";
        te += kTesMain;
        return te;
    };

    // dedicated grass pipeline: zero-GS SSBO gather + indirect instanced 5-vertex strip VS on GL 4.3+ (eliminates Intel
    // Arc's Geometry Shader EmitVertex serialization bottleneck), with automatic fallback to the slimmed GS pipeline.
    std::string v2_g, tc_gather, te_dummy, fs_dummy, vs_blade, tc_g, te_g, gsrc, fg;
    if (use_nogs || want_gs) {
        fg = std::string(use_nogs ? "#version 430 core\n" : "#version 400 core\n") + rk_defs(tier) + without_version(fs);
        const size_t gl_at = fg.find(anchor_l);
        if (gl_at != std::string::npos) {
            fg.insert(gl_at,
                      "d.xyz *= mix(0.28, 1.15, clamp(vBladeV, 0.0, 1.0)); d.w = 1.0;\n"
                      "    d.xyz = mix(d.xyz, vec3(0.56, 0.61, 0.66), uYear.x * (0.22 + 0.26 * clamp(vBladeV, 0.0, 1.0)));\n"
                      + std::string(has(outs, "vColor") ? std::string("    if (uYear.y > 0.0) {\n") + kPaleLight + "    }\n" : std::string()) +
                      "    light += rk_flash_obj(vWorldPos) * 0.85;\n"
                      "    if (uRock3.w > 0.5) d.xyz = uRock3.w > 1.5 ? vec3(0.22, 0.62, 0.18) : vec3(0.42);\n    ");
        }
        fg.insert(fg.find("out vec4 fragColor;"), "in float vBladeV;\nuniform vec4 uRock3;\nuniform vec4 uYear;\n");
        if (inject_uw(fg)) fg.insert(fg.find("out vec4 fragColor;"), std::string(kNoise) + kWater);
        if (inject_fog(fg, nullptr)) wrap_sight(fg, "vPos");
    }
    if (use_nogs) {
        const int n_vec4 = (blade_floats + 3) / 4;
        std::string pack_code, unpack_code;
        int fi = 12;
        static const char* const kSwz[4] = {".x", ".y", ".z", ".w"};
        for (const auto& o : outs) {
            if (o.name == "vPos" || o.name == "vWorldPos" || o.name == "vFog" || o.name == "vNormal") continue;
            int nc = 0; char kind = 0;
            out_info(o.type, nc, kind);
            if (kind == 'f') {
                if (nc == 1) {
                    if (o.name == "vLayer") pack_code += "        bf[" + std::to_string(fi) + "] = tc_vLayer[0];\n";
                    else pack_code += "        bf[" + std::to_string(fi) + "] = b.x * tc_" + o.name + "[0] + b.y * tc_" + o.name + "[1] + b.z * tc_" + o.name + "[2];\n";
                    unpack_code += "    " + o.name + " = bf[" + std::to_string(fi) + "];\n";
                } else {
                    pack_code += "        {\n            " + o.type + " rk_t = b.x * tc_" + o.name + "[0] + b.y * tc_" + o.name + "[1] + b.z * tc_" + o.name + "[2];\n";
                    unpack_code += "    " + o.name + " = " + o.type + "(";
                    for (int c = 0; c < nc; ++c) {
                        pack_code += "            bf[" + std::to_string(fi + c) + "] = rk_t" + kSwz[c] + ";\n";
                        unpack_code += (c ? ", " : "") + std::string("bf[") + std::to_string(fi + c) + "]";
                    }
                    pack_code += "        }\n";
                    unpack_code += ");\n";
                }
            } else {
                const char* to_f = kind == 'i' ? "intBitsToFloat(" : "uintBitsToFloat(";
                const char* fr_f = kind == 'i' ? "floatBitsToInt(" : "floatBitsToUint(";
                if (nc == 1) {
                    pack_code += "        bf[" + std::to_string(fi) + "] = " + to_f + "tc_" + o.name + "[0]);\n";
                    unpack_code += "    " + o.name + " = " + fr_f + "bf[" + std::to_string(fi) + "]);\n";
                } else {
                    unpack_code += "    " + o.name + " = " + o.type + "(";
                    for (int c = 0; c < nc; ++c) {
                        pack_code += "        bf[" + std::to_string(fi + c) + "] = " + to_f + "tc_" + o.name + "[0]" + kSwz[c] + ");\n";
                        unpack_code += (c ? ", " : "") + std::string(fr_f) + "bf[" + std::to_string(fi + c) + "])";
                    }
                    unpack_code += ");\n";
                }
            }
            fi += nc;
        }
        for (int r = blade_floats; r < n_vec4 * 4; ++r)
            pack_code += "        bf[" + std::to_string(r) + "] = 0.0;\n";
        std::string store_vec4, load_vec4;
        for (int k = 0; k < n_vec4; ++k) {
            const std::string ks = std::to_string(k);
            store_vec4 += "        rk_b4[ofs + " + ks + "u] = vec4(bf[" + std::to_string(k * 4) + "], bf[" +
                          std::to_string(k * 4 + 1) + "], bf[" + std::to_string(k * 4 + 2) + "], bf[" +
                          std::to_string(k * 4 + 3) + "]);\n";
            load_vec4 += "    { vec4 rv = rk_b4[ofs + " + ks + "u]; bf[" + std::to_string(k * 4) + "] = rv.x; bf[" +
                         std::to_string(k * 4 + 1) + "] = rv.y; bf[" + std::to_string(k * 4 + 2) + "] = rv.z; bf[" +
                         std::to_string(k * 4 + 3) + "] = rv.w; }\n";
        }

        v2_g = "#version 430 core\n" + v2.substr(strlen("#version 400 core\n"));
        fs_dummy = "#version 430 core\nout vec4 fragColor;\nvoid main() { fragColor = vec4(0.0); }\n";

        tc_gather = "#version 430 core\n" + rk_defs(tier) +
                    "layout(vertices = 3) out;\n"
                    "uniform mat4 uProjMatrix;\nuniform vec4 uViewMatrix[4];\n"
                    "uniform vec4 uRock4;\n"
                    + std::string(kLayerTab) +
                    "uniform vec4 uGrass;\nuniform vec4 uGrassCls[2];\n"
                    "patch out vec4 pGrassInfo;\n"
                    "patch out vec3 pStw;\n"
                    "patch out vec3 pFnAvg;\n";
        for (const auto& o : outs)
            tc_gather += "in " + o.type + " vs_" + o.name + "[];\nout " + o.type + " tc_" + o.name + "[];\n";
        tc_gather += clip_helpers;
        tc_gather += kOwnGrass;
        tc_gather +=
            "vec2 rk_plane(vec3 w, int ax) { return ax == 1 ? w.xz : (ax == 0 ? w.zy : w.xy); }\n"
            "#if RK_Q >= 2\n"
            "const float RK_GRASS_FAR = 7000.0;\n"
            "#else\n"
            "const float RK_GRASS_FAR = 3800.0;\n"
            "#endif\n"
            "void main() {\n";
        for (const auto& o : outs) tc_gather += "    tc_" + o.name + "[gl_InvocationID] = vs_" + o.name + "[gl_InvocationID];\n";
        tc_gather +=
            "    gl_out[gl_InvocationID].gl_Position = gl_in[gl_InvocationID].gl_Position;\n"
            "    if (gl_InvocationID == 0) {\n"
            "        gl_TessLevelOuter[0] = 0.0; gl_TessLevelOuter[1] = 0.0; gl_TessLevelOuter[2] = 0.0;\n"
            "        gl_TessLevelInner[0] = 0.0;\n"
            "        if (uGrass.x <= 0.0) return;\n"
            "        int layer = clamp(int(vs_vLayer[0] + 0.5), 0, 2047);\n"
            "        if (rk_lgrass(layer) <= 0.5) return;\n"
            "        int cls = clamp(int(rk_lcls(layer) + 0.5), 0, 7);\n"
            "        float cw = uGrassCls[cls >> 2][cls & 3] * uGrass.x;\n"
            "        if (cw <= 0.0) return;\n"
            "        float near_d = min(length(vs_vPos[0]), min(length(vs_vPos[1]), length(vs_vPos[2])));\n"
            "        float max_e = max(distance(vs_vPos[0], vs_vPos[1]), max(distance(vs_vPos[1], vs_vPos[2]), distance(vs_vPos[2], vs_vPos[0])));\n"
            "        if (near_d - max_e >= RK_GRASS_FAR || rk_outside(uRock4.x + 260.0)) return;\n"
            "        vec3 w0 = vs_vWorldPos[0], w1 = vs_vWorldPos[1], w2 = vs_vWorldPos[2];\n"
            "        if (rk_own_grass((w0 + w1 + w2) / 3.0)) return;\n"
            "        vec3 tn_raw = cross(w1 - w0, w2 - w0);\n"
            "        float tl = length(tn_raw);\n"
            "        if (tl < 1e-3) return;\n"
            "        vec3 tn = tn_raw / tl;\n"
            "        vec3 nsum = vs_vNormal[0] + vs_vNormal[1] + vs_vNormal[2];\n"
            "        float nl = length(nsum);\n"
            "        vec3 fn_avg = nl > 1e-3 ? nsum / nl : tn;\n"
            "        vec3 snow_tn = dot(tn, fn_avg) < 0.0 ? -tn : tn;\n"
            "        float ws = dot(tn_raw, fn_avg) < 0.0 ? -1.0 : 1.0;\n"
            "        vec3 an_ax = abs(fn_avg);\n"
            "        int ax = an_ax.y >= max(an_ax.x, an_ax.z) ? 1 : (an_ax.x >= an_ax.z ? 0 : 2);\n"
            "        vec2 a0 = rk_plane(w0, ax), a1 = rk_plane(w1, ax), a2 = rk_plane(w2, ax);\n"
            "        float det = (a1.x - a0.x) * (a2.y - a0.y) - (a2.x - a0.x) * (a1.y - a0.y);\n"
            "        if (abs(det) < 1e-3) return;\n"
            "        float cells = 0.5 * abs(det) * (1.0 / 144.0);\n"
            "        int L = clamp(int(ceil(sqrt(cells * (4.0 / 3.0)))), 1, 64);\n"
            "        int hm = (L & 1) != 0 ? ((L + 1) >> 1) : (L >> 1);\n"
            "        int K = (L & 1) != 0 ? (3 * hm * hm) : (3 * hm * (hm + 1) + 1);\n"
            "        int reps = clamp(int(ceil(cells / float(K))), 1, 16);\n"
            "        float cw_eff = cw * min(cells / float(K * reps), 1.0);\n"
            "        pGrassInfo = vec4(float(L), float(reps), cw_eff, 0.0);\n"
            "        pStw = snow_tn * (ws < 0.0 ? 2.0 : 1.0);\n"
            "        pFnAvg = fn_avg;\n"
            "        float lf = float(L);\n"
            "        gl_TessLevelOuter[0] = lf; gl_TessLevelOuter[1] = lf; gl_TessLevelOuter[2] = lf;\n"
            "        gl_TessLevelInner[0] = lf;\n"
            "    }\n}\n";

        te_dummy = "#version 430 core\n" + rk_defs(tier) +
                   "layout(triangles, equal_spacing, point_mode) in;\n"
                   "struct RkIndirectCmd { uint count, instanceCount, first, baseInstance; };\n"
                   "layout(std430, binding = 6) coherent buffer RkGrassCtrl {\n"
                   "    RkIndirectCmd rk_cmd[512];\n"
                   "    uint rk_head[2];\n"
                   "    float rk_thin; uint rk_peak;\n"
                   "    uint rk_idx[];\n"
                   "};\n"
                   "layout(std430, binding = 7) writeonly buffer RkBladeBuf { vec4 rk_b4[]; };\n"
                   "uniform vec4 uGrassSlot;\n"
                   "uniform vec4 uViewMatrix[4];\nuniform sampler2DArray sTex0;\n"
                   "patch in vec4 pGrassInfo;\n"
                   "patch in vec3 pStw;\n"
                   "patch in vec3 pFnAvg;\n";
        for (const auto& o : outs) te_dummy += "in " + o.type + " tc_" + o.name + "[];\n";
        te_dummy += kNoise;
        te_dummy +=
            kBladeThin + std::string(kPavedGrass) +
            "void main() {\n"
            "    gl_Position = vec4(0.0);\n"
            "    vec3 w0 = tc_vWorldPos[0], w1 = tc_vWorldPos[1], w2 = tc_vWorldPos[2];\n"
            "    vec3 cam = vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);\n"
            "    vec3 b0 = gl_TessCoord;\n"
            "    vec3 wp0 = b0.x * w0 + b0.y * w1 + b0.z * w2;\n"
            "    float jit = 0.55 / max(pGrassInfo.x, 1.0);\n"
            "    int reps = int(pGrassInfo.y + 0.5);\n"
            "    float cw_eff = pGrassInfo.z;\n"
            "    int slot = int(uGrassSlot.x + 0.5);\n"
            "    uint fs = uint(int(uGrassSlot.z + 0.5)) & 1u;\n"
            "    for (int r = 0; r < reps; ++r) {\n"
            "        vec3 h = rk_hash(floor(wp0 * 2.0 + 0.5) + vec3(float(r) * 173.0, float(r) * 97.0, 11.0));\n"
            "        float keep = h.z * 0.5 + 0.5;\n"
            "        if (keep > cw_eff) continue;\n"
            "        vec3 b = abs(b0 + jit * vec3(h.x, h.y, -h.x - h.y));\n"
            "        b /= max(b.x + b.y + b.z, 1e-5);\n"
            "        vec3 wp = b.x * w0 + b.y * w1 + b.z * w2;\n"
            "        float dist = length(wp - cam);\n"
            "        float thr = cw_eff * rk_blade_thin(dist, rk_thin);\n"
            "        if (keep >= thr || rk_paved(wp)) continue;\n"
            "        vec2 uv = (b.x * tc_vTexCoord[0] + b.y * tc_vTexCoord[1] + b.z * tc_vTexCoord[2]).xy;\n"
            "        vec3 tex_a = textureLod(sTex0, vec3(uv, tc_vLayer[0]), 3.0).rgb;\n"
            "        float green = smoothstep(0.01, 0.05, tex_a.g - max(tex_a.r, tex_a.b));\n"
            "        thr *= green;\n"
            "        if (keep >= thr) continue;\n"
            "        float grown = min((thr - keep) / (0.3 * thr), 1.0);\n"
            "        uint gidx = atomicAdd(rk_head[fs], 1u);\n"   // (counted past the limits: the reset sees how many too many)
            "        uint lidx = atomicAdd(rk_cmd[slot].instanceCount, 1u);\n"
            "        if ((lidx & 127u) == 0u) atomicMax(rk_peak, lidx + 1u);\n"
            "        if (lidx >= RK_BLADES_DRAW) continue;\n"
            "        uint dst = gidx < RK_BLADES_FRAME ? fs * RK_BLADES_FRAME + gidx : 0xFFFFFFFFu;\n"
            "        rk_idx[uint(slot) * RK_BLADES_DRAW + lidx] = dst;\n"
            "        if (gidx >= RK_BLADES_FRAME) continue;\n"
            "        vec3 nraw = b.x * tc_vNormal[0] + b.y * tc_vNormal[1] + b.z * tc_vNormal[2];\n"
            "        float nrl = length(nraw);\n"
            "        vec3 n = nrl > 1e-3 ? nraw / nrl : pFnAvg;\n"
            "        float bf[24];\n"
            "        bf[0] = wp.x; bf[1] = wp.y; bf[2] = wp.z;\n"
            "        n *= 1.0 + grown;\n"
            "        bf[3] = n.x; bf[4] = n.y; bf[5] = n.z;\n"
            "        bf[6] = h.x; bf[7] = h.y; bf[8] = h.z;\n"
            "        bf[9] = pStw.x; bf[10] = pStw.y; bf[11] = pStw.z;\n" +
            pack_code +
            "        uint ofs = dst * 6u;\n" +
            store_vec4 +
            "    }\n}\n";

        vs_blade = "#version 430 core\n" + rk_defs(tier) +
                   "struct RkIndirectCmd { uint count, instanceCount, first, baseInstance; };\n"
                   "layout(std430, binding = 6) readonly buffer RkGrassCtrl {\n"
                   "    RkIndirectCmd rk_cmd[512];\n"
                   "    uint rk_head[2];\n"
                   "    float rk_thin; uint rk_peak;\n"
                   "    uint rk_idx[];\n"
                   "};\n"
                   "layout(std430, binding = 7) readonly buffer RkBladeBuf { vec4 rk_b4[]; };\n"
                   "uniform mat4 uProjMatrix;\nuniform vec4 uViewMatrix[4];\n"
                   "uniform vec4 uRock3;\nuniform vec4 uGrass;\nuniform vec4 uGrassSlot;\n";
        for (const auto& o : outs) {
            bool integer = o.type[0] == 'i' || o.type[0] == 'u';
            vs_blade += (integer ? "flat out " : "out ") + o.type + " " + o.name + ";\n";
        }
        vs_blade += "out float vBladeV;\n";
        vs_blade += kBladeThin;
        vs_blade += kNoise;
        vs_blade += kFarFog;
        vs_blade += kHeight;
        vs_blade += kLattice;
        vs_blade += kFlesh;
        vs_blade += kSnowMap;
        vs_blade += kSnowLat;
        vs_blade +=
            "void main() {\n"
            "    int slot = int(uGrassSlot.x + 0.5);\n"
            "    uint lidx = uint(gl_InstanceID);\n"
            "    uint dst = lidx < RK_BLADES_DRAW ? rk_idx[uint(slot) * RK_BLADES_DRAW + lidx] : 0xFFFFFFFFu;\n"
            "    if (dst >= 2u * RK_BLADES_FRAME) {\n"
            "        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);\n"
            "        vBladeV = 0.0;\n"
            "        return;\n"
            "    }\n"
            "    uint ofs = dst * 6u;\n"
            "    float bf[24];\n" +
            load_vec4 +
            "    vec3 wp = vec3(bf[0], bf[1], bf[2]);\n"
            "    vec3 fn = vec3(bf[3], bf[4], bf[5]);\n"
            "    float grown = clamp(length(fn) - 1.0, 0.0, 1.0);\n"
            "    fn = normalize(fn);\n"
            "    vec3 h = vec3(bf[6], bf[7], bf[8]);\n"
            "    vec3 stw = vec3(bf[9], bf[10], bf[11]);\n"
            "    float ws = dot(stw, stw) > 2.0 ? -1.0 : 1.0;\n"
            "    vec3 snow_tn = ws < 0.0 ? stw * 0.5 : stw;\n" +
            unpack_code +
            "    vec3 cam = vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);\n"
            "    float dist = length(wp - cam);\n"
            "    vec4 fc = rk_field(wp);\n"
            "    float al = length(fc.xyz);\n"
            "    vec3 dn = al > 0.05 ? fc.xyz / al : fn;\n"
            "    float A = uRock.w > 0.5 ? rk_amp(dn) * fc.w : 0.0;\n"
            "    float seg = rk_seg_at(dist);\n"
            "    float rh = A > 0.5 ? rk_height(wp, seg) : 0.0;\n"
            "    float fp = rk_flesh_pulse(wp);\n"
            "    vec3 base = wp + dn * (rh * A + fp);\n"
            "    vec4 sw;\n"
            // Roots stay anchored to the soil. Deep snow bends grass under the surface.
            "    float cover = 0.0;\n"
            "    if (uRock.w > 0.5) {\n"
            "        float lift = rk_snow_field(wp, snow_tn, sw);\n"
            "        cover = smoothstep(0.6, 0.95, -fn.y) * (1.0 - clamp(sw.y, 0.0, 1.0));\n"
            "        base.y -= lift * (1.0 - cover);\n"
            "        cover *= smoothstep(4.0, 68.0, lift);\n"
            "    }\n"
            "    float flr = clamp(-fn.y, 0.0, 1.0);\n"
            "    vec3 grow = normalize(mix(fn, vec3(0.0, -1.0, 0.0), 0.6 * flr));\n"
            "    base -= grow * 2.5;\n"
            "    float r1 = h.x * 0.5 + 0.5, r2 = h.y * 0.5 + 0.5, r3 = fract(h.z * 7.13 + 0.37);\n"
            "    float height = uGrass.y * mix(45.0, 115.0, r1 * r1) * mix(0.55, 1.0, flr) * grown * (1.0 - 0.78 * cover);\n"
            "    float width = mix(4.5, 8.0, r2) * mix(2.2, 1.0, flr) * clamp(dist / RK_GRASS_FULL, 1.0, 2.2);\n"
            "    vec3 t0 = normalize(cross(grow, abs(grow.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));\n"
            "    float ang = r3 * 6.2831853;\n"
            "    vec3 side = cos(ang) * t0 + sin(ang) * cross(grow, t0);\n"
            "    vec3 lean = cross(side, grow);\n"
            "    float bend = mix(0.15, 0.55, fract(r1 * 5.3 + r2));\n"
            "    vec3 droop = vec3(0.0, 1.0, 0.0) * ((1.0 - flr) * 0.6 * height);\n"
            "    float t = uGrass.w;\n"
            "    float gust = 0.55 + 0.45 * rk_noise(vec3(base.xz * 0.0012, t * 0.2));\n"
            "    float sway = sin(t * 1.65 + dot(base.xz, vec2(0.004, 0.003)) + r1 * 0.65) * gust * uGrass.z;\n"
            "    vec3 wind = vec3(0.93, 0.0, 0.37) * (sway * height * 0.042);\n"
            "    vec3 tip = base + grow * height + lean * (bend * height) + droop + wind;\n"
            "    vec3 mid = base + grow * (height * 0.55) + lean * (bend * height * 0.22) + droop * 0.3 + wind * 0.3;\n"
            "    vec3 tocam = cam - base;\n"
            "    if (dot(cross(side, mid - base), tocam) * ws < 0.0) side = -side;\n"
            "    vec3 N = normalize(grow + normalize(tocam) * 0.4);\n"
            "    float w = width * 0.5;\n"
            "    vec3 P;\n"
            "    float v;\n"
            "    int vid = gl_VertexID;\n"
            "    if (vid == 0) { P = base - side * w; v = 0.0; }\n"
            "    else if (vid == 1) { P = base + side * w; v = 0.0; }\n"
            "    else if (vid == 2) { P = mid - side * (w * 0.6); v = 0.55; }\n"
            "    else if (vid == 3) { P = mid + side * (w * 0.6); v = 0.55; }\n"
            "    else { P = tip; v = 1.0; }\n"
            "    vWorldPos = P;\n"
            "    vec3 p = P - cam;\n"
            "    vPos = p;\n"
            "    vFog = rk_far_t(p);\n"
            "    vNormal = N;\n"
            "    vBladeV = v;\n"
            "    gl_Position = uProjMatrix * vec4(dot(uViewMatrix[0].xyz, p), dot(uViewMatrix[1].xyz, p), dot(uViewMatrix[2].xyz, p), 1.0);\n"
            "}\n";
    } else if (want_gs) {
        tc_g = "#version 400 core\n" + rk_defs(tier) +
               "layout(vertices = 3) out;\nuniform vec4 uRock4;\nuniform mat4 uProjMatrix;\nuniform vec4 uViewMatrix[4];\n"
               "uniform vec4 uGrassCls[2];\nuniform vec4 uGrass;\n" + std::string(kLayerTab);
        for (const auto& o : outs) tc_g += "in " + o.type + " vs_" + o.name + "[];\nout " + o.type + " tc_" + o.name + "[];\n";
        tc_g += "float rk_grass_level(vec3 a, vec3 b) {\n"
                "    float seg = max(48.0, length((a + b) * 0.5) * 0.032 / max(abs(uProjMatrix[1][1]) * 0.577, 0.05));\n"
                "    return clamp(distance(a, b) / seg, 1.0, 22.0);\n}\n" +
                clip_helpers + kOwnGrass +
                "void main() {\n";
        for (const auto& o : outs) tc_g += "    tc_" + o.name + "[gl_InvocationID] = vs_" + o.name + "[gl_InvocationID];\n";
        tc_g += "    gl_out[gl_InvocationID].gl_Position = gl_in[gl_InvocationID].gl_Position;\n"
                "    if (gl_InvocationID == 0) {\n"
                "        int layer = clamp(int(vs_vLayer[0] + 0.5), 0, 2047);\n"
                "        int cls = clamp(int(rk_lcls(layer) + 0.5), 0, 7);\n"
                "        float near = min(length(vs_vPos[0]), min(length(vs_vPos[1]), length(vs_vPos[2])));\n"
                "        float edge = max(distance(vs_vPos[0], vs_vPos[1]), max(distance(vs_vPos[1], vs_vPos[2]), distance(vs_vPos[2], vs_vPos[0])));\n"
                "        bool keep = uGrass.x > 0.0 && uGrassCls[cls >> 2][cls & 3] > 0.0 && rk_lgrass(layer) > 0.5\n"
                "                 && near - edge < (RK_Q >= 2 ? 7000.0 : 3800.0);\n"
                "        if (!keep || rk_outside(uRock4.x + 260.0)\n"
                "            || rk_own_grass((vs_vWorldPos[0] + vs_vWorldPos[1] + vs_vWorldPos[2]) / 3.0)) {\n"
                "            gl_TessLevelOuter[0] = 0.0; gl_TessLevelOuter[1] = 0.0; gl_TessLevelOuter[2] = 0.0;\n"
                "            gl_TessLevelInner[0] = 0.0;\n"
                "        } else {\n"
                "#if (RK_CUT & 8) != 0\n"
                "            float o0 = 1.0, o1 = 1.0, o2 = 1.0;\n"
                "#else\n"
                "            float o0 = rk_grass_level(vs_vPos[1], vs_vPos[2]);\n"
                "            float o1 = rk_grass_level(vs_vPos[2], vs_vPos[0]);\n"
                "            float o2 = rk_grass_level(vs_vPos[0], vs_vPos[1]);\n"
                "#endif\n"
                "            gl_TessLevelOuter[0] = o0; gl_TessLevelOuter[1] = o1; gl_TessLevelOuter[2] = o2;\n"
                "            gl_TessLevelInner[0] = max(o0, max(o1, o2));\n"
                "        }\n    }\n}\n";
        te_g = make_te(true);

        gsrc = "#version 400 core\n" + rk_defs(tier) +
               "layout(triangles, invocations = 4) in;\nlayout(triangle_strip, max_vertices = " +
               std::to_string(5 * blades) + ") out;\nconst int RK_BLADES = " + std::to_string(blades) + ";\n"
               "uniform mat4 uProjMatrix;\nuniform vec4 uViewMatrix[4];\nuniform sampler2DArray sTex0;\n"
               "uniform vec4 uGrass;\nuniform vec4 uGrassCls[2];\n" + std::string(kLayerTab);
        for (const auto& o : outs) gsrc += "in " + o.type + " te_" + o.name + "[];\nout " + o.type + " " + o.name + ";\n";
        gsrc += "in vec3 te_vFaceN[];\nout float vBladeV;\n";
        gsrc += kNoise;
        gsrc += kPavedGrass;
        gsrc += kFarFog;
        gsrc += "void rk_blade_out(vec3 b, vec3 P, vec3 N, float v) {\n";
        for (const auto& o : outs) {
            if (o.name == "vPos" || o.name == "vWorldPos" || o.name == "vFog" || o.name == "vNormal") continue;
            bool integer = o.type[0] == 'i' || o.type[0] == 'u';
            if (integer) gsrc += "    " + o.name + " = te_" + o.name + "[0];\n";
            else gsrc += "    " + o.name + " = b.x * te_" + o.name + "[0] + b.y * te_" + o.name + "[1] + b.z * te_" + o.name + "[2];\n";
        }
        gsrc += kGsBladeTail;
        gsrc += kGsMain;
    }

    // pixel shader: the game's, with the shape's normal, bumps, hollows, colour, triplanar put in (a pixel
    // shader without the room lighting stays as it is)
    std::string f2 = "#version 400 core\n" + rk_defs(tier) + without_version(fs);
    if (fs_rock) {
    an = f2.find(anchor_n);
    al = f2.find(anchor_l);
    ao = f2.find("out vec4 fragColor;");
    std::string at_l = "if (rk_sn_hide) discard;\n"
                       "    if (uYear.y > 0.0 && rk_cls == 6) {\n" + std::string(kPaleLight) +
                       "        float rk_far = rk_noise(rk_wp * (1.0 / 1900.0));\n"      // or a pasture is one sheet from afar
                       "        d.xyz *= mix(vec3(1.0), vec3(1.0 + 0.16 * rk_far, 1.0 + 0.08 * rk_far, 1.0 - 0.06 * rk_far), uYear.y);\n"
                       "    }\n"
                       "    if (uYear.x > 0.0 && rk_cls == 6) {\n"          // turf from above, leaves and hedges along their upper sides
                       // thin and everywhere, a little more in the shade, where it also stays longest
                       "        float rk_sh = 1.0 - clamp(dot(rk_lbase - vColor, vec3(1.0)) / max(dot(vLight, vec3(1.0)), 0.001), 0.0, 1.0);\n"
                       "        float rk_hoar = pow(uYear.x, mix(1.7, 0.6, rk_sh)) * mix(0.10, 0.40, smoothstep(0.25, 0.9, -normal.y))\n"
                       "                      * (0.80 + 0.20 * rk_sh) * (0.80 + 0.20 * rk_noise(rk_wp * (1.0 / 420.0)));\n"
                       // (a picture's colour comes multiplied with how solid it is: rime on the clear part of a card stood there as a grey pane)
                       "        d.xyz = mix(d.xyz, vec3(0.80, 0.86, 0.92) * ((0.62 + 0.9 * dot(d.xyz, vec3(0.3, 0.55, 0.15))) * d.w), rk_hoar);\n"
                       "    }\n"
                       // the snow layer's own colour. Lara's Home's builders bake each material's tint into both
                       // vertex lights (the road dark and blue, the pavement light and warm): the weather's snow over
                       // them is one white. The tint is the ambient colour over the builders' grey ambient; the snow's
                       // colour (only: the floor showing through a thin layer keeps its light) gets what the light
                       // without the tint would give it.
                       "    if (rk_sn_cover > 0.0) {\n"
                       "        vec3 rk_sc = rk_sn_col * rk_cao;\n"
                       "        if (rk_sn_rests) rk_sc *= d.w;\n"      // (a leaf's clear part stays clear)
                       "        if (uSnowCol.w < -1.5) {\n"
                       "            vec3 rk_amb = pow(vec3(120.0, 124.0, 131.0) / 255.0, vec3(2.2));\n"
                       "            vec3 rk_t = clamp(vColor / rk_amb, vec3(0.1), vec3(2.5));\n"
                       // (and the sun white on it, a touch warm: the builders' sun is orange, and on the snow's
                       // bumps the lit sides came out peach)
                       "            vec3 rk_sun = max(rk_lbase - vColor, vec3(0.0)) / rk_t;\n"
                       // and held: a slope in the sun was white from edge to edge, no step or drift to be seen in it. It comes
                       // out near 240 now, with room for the bumps; while snow falls (uYear.z) half of the sun is gone, near 205
                       "            float rk_sl = dot(rk_sun, vec3(0.2126, 0.7152, 0.0722));\n"
                       "            rk_sl *= (1.0 - 0.5 * uYear.z) / sqrt(1.0 + rk_sl * rk_sl * 10.4);\n"
                       "            rk_sun = rk_sl * vec3(1.0, 0.98, 0.94);\n"
                       "            vec3 rk_l2 = mix(light, light - rk_lbase + rk_sun + vColor / rk_t,\n"
                       "                             smoothstep(0.002, 0.006, dot(vColor, vec3(1.0 / 3.0))));\n"
                       "            float rk_b = uBrightness.x;\n"
                       "            vec3 rk_f1 = pow(max(light, vec3(0.0)), vec3(rk_b)) + max(light, vec3(0.0)) * (1.0 - rk_b) * 2.0;\n"
                       "            vec3 rk_f2 = pow(max(rk_l2, vec3(0.0)), vec3(rk_b)) + max(rk_l2, vec3(0.0)) * (1.0 - rk_b) * 2.0;\n"
                       "            rk_sc *= clamp(rk_f2 / max(rk_f1, vec3(1e-4)), vec3(0.2), vec3(12.0));\n"
                       "        }\n"
                       "        d.xyz = mix(d.xyz, rk_sc, rk_sn_cover);\n"
                       "    }\n"
                       "    vec3 rk_add = vec3(0.0);\n"
                       "    if (vSnowW.y < 1.5 && (rk_sn_k > 0.001 || rk_sn_cover > 0.001))\n"   // a floor
                       "        light *= rk_snow_light(vUndisp, normal, normalize(vFaceN), vPos, rk_tint, rk_add);\n"
                       "    else light *= rk_light(normal, normalize(vFaceN), vPos, rk_ao);\n"
                       "    light *= rk_pom_light;\n"
                       "    if (rk_pom_gloss > 0.001) {\n"
                       "        vec3 lv = uLightPos[0].xyz - pos * uLightPos[0].w;\n"
                       "        vec3 L = dot(lv, lv) > 1.0 ? normalize(lv) : vec3(0.0, -1.0, 0.0);\n"
                       "        vec3 V = -pos / max(length(pos), 0.001);\n"
                       "        vec3 h = L + V;\n"
                       "        float nh = clamp(dot(normal, h) / max(length(h), 0.001), 0.0, 1.0);\n"
                       "        float spec = max(dot(normal, L), 0.0) * pow(nh, mix(10.0, 90.0, rk_pom_gloss));\n"
                       // Dielectric surfaces pick up more ambient light at grazing angles, even over dark paint.
                       "        float edge = pow(1.0 - clamp(abs(dot(normal, V)), 0.0, 1.0), 5.0);\n"
                       "        float sky = smoothstep(-0.18, 0.72, -reflect(-V, normal).y);\n"
                       "        float polish = rk_pom_gloss * rk_pom_gloss;\n"
                       "        vec3 hemi = mix(vec3(0.22, 0.19, 0.17), vec3(0.53, 0.67, 0.82), sky);\n"
                       "        d.xyz = mix(d.xyz, hemi, polish * (0.04 + 0.32 * edge));\n"
                       "        d.xyz += vec3(0.38 * spec * rk_pom_gloss);\n"
                       "    }\n"
                       // wet by the water: darker, a sheen; the light off the water on the walls above it
                       "    {\n"
                       // flesh that swells flushes a little redder and brighter, and glistens
                       "        if (rk_cls == 7 && vRock.w != 0.0) {\n"
                       "            rk_tint *= vec3(1.0 + 0.16 * vRock.w, 1.0 + 0.04 * vRock.w, 1.0 + 0.04 * vRock.w);\n"
                       "            vec3 rk_fl = normalize(uLightPos[0].xyz - pos * uLightPos[0].w);\n"
                       "            rk_add += light * (pow(max(dot(normal, normalize(rk_fl + normalize(-pos))), 0.0), 30.0) * 0.5\n"
                       "                               * (0.6 + 0.4 * vRock.w));\n"
                       "        }\n"
                       "        vec2 rk_w = rk_wet(rk_wp, normal);\n"
#include "city_shore_pond.inl"
                       "        if (rk_w.x > 0.0) {\n"
                       "            vec3 rk_l = normalize(uLightPos[0].xyz - pos * uLightPos[0].w);\n"
                       "            float rk_nh = max(dot(normal, normalize(rk_l + normalize(-pos))), 0.0);\n"
                       "            rk_tint *= mix(1.0, 0.6, rk_w.x);\n"
                       "            rk_add += light * (pow(rk_nh, 45.0) * 1.6 * rk_w.x);\n"
                       "        }\n"
                       "        if (rk_w.y > 0.0) rk_add += (light + 0.15) * (rk_water_play(rk_wp) * 0.9 * rk_w.y);\n"
                       "    }\n"
                       "    if (uHomeTime.x > 0. || uShowers.x > 0. || uShowers.w > 0.) {\n"
                       "        rk_sunny = clamp((rk_lbase - vColor) / max(rk_lbase, vec3(1e-4)), vec3(0.0), vec3(1.0));\n"
                       "        rk_sunlight = vLight;\n"
                       "        rk_golden = 1.0 - rk_sn_cover;\n"           // (fresh snow has a white of its own, above)
                       "        vec3 rk_lux = rk_local_light(rk_wp, normal, false);\n"
                       "        light *= rk_lux; rk_add *= rk_lux;\n"
                       "    }\n"
                       "    rk_add += guard_light(rk_wp,normal,uGuard[0],uGuard[1])*.48;\n"
                       "    rk_add += rk_flash_surf(rk_wp, normal, normalize(vFaceN), light + rk_add);\n"
                       "    light += rk_add;\n"
                       // the two views ignore the texture's alpha (the snow textures' is near 0: they went black)
                       "    d.xyz = uRock3.w > 1.5 ? rk_class_colour(rk_cls)\n"
                       "          : (uRock3.w > 0.5 ? vec3(0.42) : d.xyz * rk_tint);\n    ";
    f2.insert(al, at_l);
    std::string at_n =
        "\n    vec3 rk_cam = vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);\n"
        "    vec3 rk_wp = vPos + rk_cam;\n"
        "    float rk_ao = 1.0; vec3 rk_tint = vec3(1.0);\n"
        "    rk_uv_flat = dot(fwidth(vTexCoord.xy), vec2(1.0)) < 1e-6;\n"   // (here: derivatives need every pixel)
        "#if (RK_CUT & 4) != 0\n"
        "    rk_shade_k = 0.0;\n"
        "#else\n"
        "    {\n"
        "        vec3 rk_fn = normalize(vFaceN);\n"
        "        rk_relief(vPos, rk_fn, 1.0 - smoothstep(0.0, 0.01, vSnowW.x));\n"
        "        rk_get_base();\n"
        "#if RK_Q >= 2\n"   // (under a full snow floor the rock's shape normal would only be thrown away: not worked out)
        "        vec3 rk_n = vSnowW.x > 0.999 && vSnowW.y < 1.5 ? rk_fn\n"
        "                  : rk_pixel_normal(vUndisp, normalize(vAvgN), vRock.z, rk_fn, rk_cam);\n"
        "#else\n"
        "        vec3 rk_n = rk_pixel_normal(vUndisp, normalize(vAvgN), vRock.z, rk_fn, rk_cam);\n"
        "#endif\n"
        "        rk_tri_n = rk_n;\n"
        "        rk_tri_p = rk_wp;\n"
        "        rk_tri_w = smoothstep(0.10, 0.30, 1.0 - dot(rk_n, rk_fn));\n"
        "#if (RK_CUT & 256) == 0\n"
        "        if (vSnowW.x > 0.002) {\n"
        "            rk_n = rk_snow_surface(vUndisp, rk_wp, rk_n, rk_fn);\n"
        "            rk_tri_w *= 1.0 - smoothstep(0.0, 0.3, max(rk_sn_k, rk_sn_cover));\n"
        "        }\n"
        "        rk_snow_rests(vUndisp, rk_n);\n"
        "#endif\n"
        "#if (RK_CUT & 512) == 0\n"
        "        normal = rk_detail(rk_wp, rk_n, rk_ao, rk_tint);\n"
        "#else\n"
        "        normal = rk_n;\n"
        "#endif\n"
        "        normal = normalize(normal - rk_pom_g);\n"
        "    }\n"
        "#endif\n";
    f2.insert(an + strlen(anchor_n), at_n);
    std::string decl = std::string("in vec3 vFaceN;\nin vec4 vRock;\nin vec3 vUndisp;\nin vec3 vAvgN;\nin vec4 vSnowW;\n") +
                       (tier <= Q_LOW ? "in vec3 vShapeN;\n" : "") + std::string(
                                   "uniform vec4 uRock2;   // x detail, y cracks, z relief shading, w colour\n"
                                   "uniform vec4 uRock3;   // tessellation x, y, z; w view: 1 grey, 2 texture classes\n"
                                   "uniform vec4 uRock4;   // x the culling margin, z sharpen the texture, w fine detail\n"
                                   "uniform vec4 uCls[8];         // per class: bumps, cracks, relief shading, colour\n"
                                   "uniform vec4 uYear;           // what grows at Home (country_year.h): x hoar frost, y how pale it is, z how hard it snows\n") + kLayerTab +
                       kNoise + kHeight + kLattice + kSnowMap + kSnowLat + kRelief + kFsFuncs + kFsFuncs2 + kWater +
                       "#define texture(s, c) rk_tex(s, c)\n";
    f2.insert(ao, decl);
    // the game's contact shade kept aside, so the snow layer (which replaces the colour) can keep it
    const char* const cao = "d.xyz *= getContactAO(pos, normal);";
    const size_t ci = f2.find(cao);
    if (ci != std::string::npos) f2.replace(ci, strlen(cao), "rk_cao = getContactAO(pos, normal); d.xyz *= rk_cao;");
    // ...and its light from the vertices kept aside (the weather's snow takes the materials' tint out of it)
    const char* const lc = "light += color;";
    const size_t li = f2.find(lc);
    if (li != std::string::npos && f2.find(lc, li + 1) == std::string::npos)
        f2.replace(li, strlen(lc), "light += color; rk_lbase = light;");
    }
    // under water: caustics (the water's functions come with the rock's, or on their own)
    if (inject_uw(f2) && !fs_rock) f2.insert(f2.find("out vec4 fragColor;"), std::string(kNoise) + kWater);
    // Room geometry owns the depth of walls and door frames. Keep sight
    // fading on the separate object, vehicle and grass programs only.
    inject_fog(f2, nullptr, fs_rock);

    const std::string te_room = make_te(false);
    const std::vector<AttribSlot> att = prog_attribs(p);
    uint8_t key_q[32] = {}, key_g[32] = {}, key_x[32] = {};
    const StageSrc st_q[4] = {{GL_VERTEX_SHADER, &v2}, {GL_TESS_CONTROL_SHADER, &tc},
                              {GL_TESS_EVALUATION_SHADER, &te_room}, {GL_FRAGMENT_SHADER, &f2}};
    prog_cache_key(st_q, 4, &att, key_q);
    if (use_nogs) {
        const StageSrc st_g[4] = {{GL_VERTEX_SHADER, &v2_g}, {GL_TESS_CONTROL_SHADER, &tc_gather},
                                  {GL_TESS_EVALUATION_SHADER, &te_dummy}, {GL_FRAGMENT_SHADER, &fs_dummy}};
        prog_cache_key(st_g, 4, &att, key_g);
        const StageSrc st_x[2] = {{GL_VERTEX_SHADER, &vs_blade}, {GL_FRAGMENT_SHADER, &fg}};
        prog_cache_key(st_x, 2, nullptr, key_x);
    } else if (want_gs) {
        const StageSrc st_x[5] = {{GL_VERTEX_SHADER, &v2}, {GL_TESS_CONTROL_SHADER, &tc_g},
                                  {GL_TESS_EVALUATION_SHADER, &te_g}, {GL_GEOMETRY_SHADER, &gsrc},
                                  {GL_FRAGMENT_SHADER, &fg}};
        prog_cache_key(st_x, 5, &att, key_x);
    }
    const bool has_q = prog_cache_exists(key_q);
    const bool has_g = !use_nogs || prog_cache_exists(key_g);
    const bool has_x = (!use_nogs && !want_gs) || prog_cache_exists(key_x);
    const bool files_ready = has_q && has_g && has_x;
    if (cache_only && !files_ready) return false;
    GLuint q = files_ready ? prog_cache_load(key_q) : 0;
    GLuint qg = (files_ready && use_nogs) ? prog_cache_load(key_g) : 0;
    GLuint qx = (files_ready && (use_nogs || want_gs)) ? prog_cache_load(key_x) : 0;
    const bool all_cached = q && (!use_nogs || (qg && qx)) && (!want_gs || qx);
    if (cache_only && !all_cached) {
        if (q) g.DeleteProgram(q);
        if (qg) g.DeleteProgram(qg);
        if (qx) g.DeleteProgram(qx);
        return false;
    }
    if (!all_cached && !g_parallel && g_bg_ok && g_src_salt.empty()) {
        if (q) g.DeleteProgram(q);
        if (qg) g.DeleteProgram(qg);
        if (qx) g.DeleteProgram(qx);
        if (!has_q || !q)
            bg_submit(key_q, {{GL_VERTEX_SHADER, v2, "vertex shader"},
                              {GL_TESS_CONTROL_SHADER, tc, "tessellation control shader"},
                              {GL_TESS_EVALUATION_SHADER, te_room, "tessellation evaluation shader"},
                              {GL_FRAGMENT_SHADER, f2, "pixel shader"}}, &att, p, true);
        if (use_nogs) {
            if (!has_g || !qg)
                bg_submit(key_g, {{GL_VERTEX_SHADER, v2_g, "grass gather vertex shader"},
                                  {GL_TESS_CONTROL_SHADER, tc_gather, "grass gather control shader"},
                                  {GL_TESS_EVALUATION_SHADER, te_dummy, "grass gather evaluation shader"},
                                  {GL_FRAGMENT_SHADER, fs_dummy, "grass gather pixel shader"}}, &att, p, true);
            if (!has_x || !qx)
                bg_submit(key_x, {{GL_VERTEX_SHADER, vs_blade, "grass blade vertex shader"},
                                  {GL_FRAGMENT_SHADER, fg, "grass pixel shader"}}, nullptr, p, true);
        } else if (want_gs && (!has_x || !qx)) {
            bg_submit(key_x, {{GL_VERTEX_SHADER, v2, "vertex shader"},
                              {GL_TESS_CONTROL_SHADER, tc_g, "grass tessellation control shader"},
                              {GL_TESS_EVALUATION_SHADER, te_g, "grass tessellation evaluation shader"},
                              {GL_GEOMETRY_SHADER, gsrc, "grass geometry shader"},
                              {GL_FRAGMENT_SHADER, fg, "grass pixel shader"}}, &att, p, true);
        }
        s.bg_wait = true;
        s.bg_tess = true;
        s.bg_nogs = use_nogs;
        s.bg_surface = false;
        s.bg_want_x = use_nogs || want_gs;
        s.bg_want_g = use_nogs;
        s.bg_tier = tier;
        s.bg_gen = g_bg_gen;
        memcpy(s.bg_key_q, key_q, 32);
        memcpy(s.bg_key_g, key_g, 32);
        memcpy(s.bg_key_x, key_x, 32);
        s.bg_n_outs = outs.size();
        s.bg_n_vs = vs.size();
        s.bg_n_fs = fs.size();
        s.bg_started = GetTickCount64();
        return true;
    }

    memcpy(s.key_q, key_q, 32);
    memcpy(s.key_g, key_g, 32);
    memcpy(s.key_x, key_x, 32);
    s.cached_q = q != 0;
    s.cached_g = qg != 0;
    s.cached_x = qx != 0;
    s.p_tess = true;
    s.p_nogs_grass = use_nogs;
    s.p_surface = false;
    s.p_tier = tier;
    memset(s.sh_q, 0, sizeof s.sh_q);
    memset(s.sh_x, 0, sizeof s.sh_x);
    memset(s.sh_g, 0, sizeof s.sh_g);

    if (!q) {
        GLuint sv = compile(GL_VERTEX_SHADER, v2, "vertex shader", p);
        GLuint sc = sv ? compile(GL_TESS_CONTROL_SHADER, tc, "tessellation control shader", p) : 0;
        GLuint se = sc ? compile(GL_TESS_EVALUATION_SHADER, te_room, "tessellation evaluation shader", p) : 0;
        GLuint sf = se ? compile(GL_FRAGMENT_SHADER, f2, "pixel shader", p) : 0;
        if (!sf) {
            for (GLuint x : {sv, sc, se}) if (x) g.DeleteShader(x);
            if (qx) g.DeleteProgram(qx);
            if (qg) g.DeleteProgram(qg);
            return false;
        }
        q = g.CreateProgram();
        g.AttachShader(q, sv);
        g.AttachShader(q, sc);
        g.AttachShader(q, se);
        g.AttachShader(q, sf);
        bind_attribs(q, att);
        if (g_bin_cache_ok && g_src_salt.empty()) g.ProgramParameteri(q, GL_PROGRAM_BINARY_RETRIEVABLE_HINT_, 1);
        g.LinkProgram(q);
        s.sh_q[0] = sv; s.sh_q[1] = sc; s.sh_q[2] = se; s.sh_q[3] = sf;
    }
    if (use_nogs) {
        if (!qg) {
            GLuint gv = compile(GL_VERTEX_SHADER, v2_g, "grass gather vertex shader", p);
            GLuint gc = gv ? compile(GL_TESS_CONTROL_SHADER, tc_gather, "grass gather control shader", p) : 0;
            GLuint ge = gc ? compile(GL_TESS_EVALUATION_SHADER, te_dummy, "grass gather evaluation shader", p) : 0;
            GLuint gf = ge ? compile(GL_FRAGMENT_SHADER, fs_dummy, "grass gather pixel shader", p) : 0;
            if (gf) {
                qg = g.CreateProgram();
                g.AttachShader(qg, gv);
                g.AttachShader(qg, gc);
                g.AttachShader(qg, ge);
                g.AttachShader(qg, gf);
                bind_attribs(qg, att);
                if (g_bin_cache_ok && g_src_salt.empty()) g.ProgramParameteri(qg, GL_PROGRAM_BINARY_RETRIEVABLE_HINT_, 1);
                g.LinkProgram(qg);
                s.sh_g[0] = gv; s.sh_g[1] = gc; s.sh_g[2] = ge; s.sh_g[3] = gf;
            } else {
                for (GLuint x : {gv, gc, ge}) if (x) g.DeleteShader(x);
            }
        }
        if (qg && !qx) {
            GLuint xv = compile(GL_VERTEX_SHADER, vs_blade, "grass blade vertex shader", p);
            GLuint xf = xv ? compile(GL_FRAGMENT_SHADER, fg, "grass pixel shader", p) : 0;
            if (xf) {
                qx = g.CreateProgram();
                g.AttachShader(qx, xv);
                g.AttachShader(qx, xf);
                if (g_bin_cache_ok && g_src_salt.empty()) g.ProgramParameteri(qx, GL_PROGRAM_BINARY_RETRIEVABLE_HINT_, 1);
                g.LinkProgram(qx);
                s.sh_x[0] = xv; s.sh_x[4] = xf;
            } else if (xv) {
                g.DeleteShader(xv);
            }
        }
    } else if (want_gs && !qx) {
        GLuint xv = compile(GL_VERTEX_SHADER, v2, "vertex shader", p);
        GLuint xc = xv ? compile(GL_TESS_CONTROL_SHADER, tc_g, "grass tessellation control shader", p) : 0;
        GLuint xe = xc ? compile(GL_TESS_EVALUATION_SHADER, te_g, "grass tessellation evaluation shader", p) : 0;
        GLuint xg = xe ? compile(GL_GEOMETRY_SHADER, gsrc, "grass geometry shader", p) : 0;
        GLuint xf = xg ? compile(GL_FRAGMENT_SHADER, fg, "grass pixel shader", p) : 0;
        if (xf) {
            qx = g.CreateProgram();
            g.AttachShader(qx, xv);
            g.AttachShader(qx, xc);
            g.AttachShader(qx, xe);
            g.AttachShader(qx, xg);
            g.AttachShader(qx, xf);
            bind_attribs(qx, att);
            if (g_bin_cache_ok && g_src_salt.empty()) g.ProgramParameteri(qx, GL_PROGRAM_BINARY_RETRIEVABLE_HINT_, 1);
            g.LinkProgram(qx);
            s.sh_x[0] = xv; s.sh_x[1] = xc; s.sh_x[2] = xe; s.sh_x[3] = xg; s.sh_x[4] = xf;
        } else {
            for (GLuint x : {xv, xc, xe, xg}) if (x) g.DeleteShader(x);
        }
    }
    s.pending = q;
    s.pending_x = qx;
    s.pending_g = qg;
    s.started = GetTickCount64();
    s.n_outs = outs.size();
    s.n_vs = vs.size();
    s.n_fs = fs.size();
    return true;
}

// Starts a cold-fog copy of game program `p` (any program that draws the world: Lara, creatures, items, effects, the
// rooms' other programs): its own two stages, the fog put into the pixel shader. The vertex shader's main runs as it
// is, then the point is taken back through the pre-inverted projection to where it lies from the eye (world axes).
#include "npc_speech_gl.inl"

bool build_fog_copy(GLuint p, Swap& s, bool cache_only = false, bool town = false) {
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
    far_fog_vs(v2);   // (its fog: kFarFog's)
    bool is_surf = false;
    if (inject_fog(f2, "rk_fp")) {
        add_speech(v2,f2);
        if (::trmod::veh_rt::vehicles_enabled()) veh_gl::inject_vehicle_shader(v2, f2);
        f2.insert(f2.find("out vec4 fragColor;"), "in vec3 rk_fp;\nin vec3 rk_fwp;\n");
        if (inject_uw(f2)) f2.insert(f2.find("out vec4 fragColor;"), std::string(kNoise) + kWater);
        v2.replace(v2.find("void main("), strlen("void main("), "void rk_game_main(");
        v2 += "\nuniform mat4 uWaterIP;\nuniform vec4 uScene3;\nout vec3 rk_fp;\nout vec3 rk_fwp;\n"
              "void main() {\n"
              "    rk_game_main();\n"
              "    mat4 rk_ip = uScene3.x > 0.5 ? uWaterIP : inverse(uProjMatrix);\n"
              "    vec4 rk_v = rk_ip * gl_Position;\n"
              "    rk_v.xyz /= rk_v.w;\n"
              "    rk_fp = rk_v.x * uViewMatrix[0].xyz + rk_v.y * uViewMatrix[1].xyz + rk_v.z * uViewMatrix[2].xyz;\n"
              "    rk_fwp = rk_fp + vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);\n"
              "}\n";
    } else if (inject_surface(f2)) {
        is_surf = true;
    } else {
        return false;   // neither the world nor the water's surface (the HUD, shadow maps, the sky...)
    }
    const int tier = tier_now();
    if (town) {
        if (!city::actor::patch(v2,f2)) return false;
    } else s.skinned = !is_surf && vs.find("uJoints[", vm) != std::string::npos;
    wrap_sight(f2, "rk_fp");
    f2 = with_tier(f2, tier);
    const std::vector<AttribSlot> att = prog_attribs(p);
    uint8_t key_q[32] = {};
    const StageSrc st_q[2] = {{GL_VERTEX_SHADER, &v2}, {GL_FRAGMENT_SHADER, &f2}};
    prog_cache_key(st_q, 2, &att, key_q);
    const bool has_q = prog_cache_exists(key_q);
    if (cache_only && !has_q) return false;
    GLuint q = has_q ? prog_cache_load(key_q) : 0;
    if (cache_only && !q) return false;
    if (!town && !q && !g_parallel && g_bg_ok && g_src_salt.empty()) {
        bg_submit(key_q, {{GL_VERTEX_SHADER, v2, "vertex shader"},
                          {GL_FRAGMENT_SHADER, f2, "pixel shader"}}, &att, p, false);
        s.bg_wait = true;
        s.bg_tess = false;
        s.bg_nogs = false;
        s.bg_surface = is_surf;
        s.bg_want_x = false;
        s.bg_want_g = false;
        s.bg_tier = tier;
        s.bg_gen = g_bg_gen;
        memcpy(s.bg_key_q, key_q, 32);
        s.bg_n_outs = 0;
        s.bg_n_vs = vs.size();
        s.bg_n_fs = fs.size();
        s.bg_started = GetTickCount64();
        return true;
    }
    memcpy(s.key_q, key_q, 32);
    s.cached_q = q != 0;
    s.cached_x = false;
    s.cached_g = false;
    GLuint s_v = 0, s_f = 0;
    if (!q) {
        s_v = compile(GL_VERTEX_SHADER, v2, "vertex shader", p);
        s_f = s_v ? compile(GL_FRAGMENT_SHADER, f2, "pixel shader", p) : 0;
        if (!s_f) {
            if (s_v) g.DeleteShader(s_v);
            return false;
        }
        q = g.CreateProgram();
        g.AttachShader(q, s_v);
        g.AttachShader(q, s_f);
        bind_attribs(q, att);
        if (g_bin_cache_ok && g_src_salt.empty()) g.ProgramParameteri(q, GL_PROGRAM_BINARY_RETRIEVABLE_HINT_, 1);
        g.LinkProgram(q);
    }
    s.p_tess = false;
    s.p_nogs_grass = false;
    s.p_surface = is_surf;
    s.p_tier = tier;
    s.pending = q;
    s.pending_x = 0;
    s.pending_g = 0;
    s.started = GetTickCount64();
    memset(s.sh_q, 0, sizeof s.sh_q);
    memset(s.sh_x, 0, sizeof s.sh_x);
    memset(s.sh_g, 0, sizeof s.sh_g);
    s.sh_q[0] = s_v;
    s.sh_q[3] = s_f;
    s.n_vs = vs.size();
    s.n_fs = fs.size();
    return true;
}

// Our own uniforms of the air and the water in program q (and the game's that the froxel pass reads from it).
void fog_locations(GLuint q, Prog& r) {
    r.home.locate(q);
    r.veh.locate(q);
    static const char* const kFogUni[33] = {"uFogA", "uFogB", "uFogC", "uFogO", "uFogN", "uFogVol", "uFogNoise",
                                            "uShot" /* (gunfire; was uFogD) */, "uFogE", "uFogS", "uFogF",
                                            "uWater", "uWaterO", "uWaterMap",
                                            "uRipple", "uFlesh", "uFleshLat", "uIce2", "uIceC", "uBreath", "uBreathD",
                                            "uWaveTex", "uWaveO", "uSceneCol", "uSceneDep", "uScene", "uScene2",
                                            "uFrox", "uFroxO", "uFroxD", "uFogAir", "uRkFar", "uFogK"};
    for (int i = 0; i < 33; ++i) r.fog[i] = g.GetUniformLocation(q, kFogUni[i]);
    static const char* const kCam[9] = {"uViewMatrix[0]", "uViewMatrix[1]", "uViewMatrix[2]", "uViewMatrix[3]",
                                        "uProjMatrix", "uShadowMatrix", "uLightPos[0]", "uLightCol[0]", "sShadow"};
    for (int i = 0; i < 9; ++i) r.cam[i] = g.GetUniformLocation(q, kCam[i]);
    r.ice = g.GetUniformLocation(q, "uIce");
    r.water_ip = g.GetUniformLocation(q, "uWaterIP");
    r.scene3 = g.GetUniformLocation(q, "uScene3");
    r.speech = g.GetUniformLocation(q, "uSpeech[0]");
    r.thin = g.GetUniformLocation(q, "uRkThin");
    r.wide = g.GetUniformLocation(q, "uRkWide");
    const GLint gripUnit=7, grip=g.GetUniformLocation(q,"uGrip");
    if(grip>=0)g.ProgramUniform1iv(q,grip,1,&gripUnit);
    r.grass_slot = g.GetUniformLocation(q, "uGrassSlot");
    r.sight = g.GetUniformLocation(q, "uSightTarget");
    r.guard = g.GetUniformLocation(q,"uGuard[0]");
    r.halogen = g.GetUniformLocation(q, "uHalogen"); // JOY torch
    r.flash_p = g.GetUniformLocation(q, "uFlashP");
    r.flash_d = g.GetUniformLocation(q, "uFlashD");
    r.q = q;
}

// A linked program of ours: its uniform locations, game program -> ours, element by element; and our own uniforms.
int map_uniforms(GLuint p, GLuint q, Prog& r) {
    r = Prog{};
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
            if (static_cast<size_t>(lp) >= r.map.size()) r.map.resize(static_cast<size_t>(lp) + 1, -1);
            r.map[static_cast<size_t>(lp)] = lq;
            if (lq >= 0) r.unis.push_back({lp, lq, type});
        }
    }
    static const char* const kRockUni[30] = {"uRock", "uRock2", "uRock3", "uShape", "uLayerTab", "uCls", "uLatO",
                                             "uRockLat", "uGrass", "uGrassCls", "uSnow", "uSnowO", "uSnowLat",
                                             "uSnowDef", "uSnow2", "uSnow3", "uSnow4", "uRock4", "uSnowPlants",
                                             "uSnowCol", "uSandCol", "uRelief", "uLayerRelief", "sRelief",
                                             "uGrassOwn", "uSkyTop", "uSkyO", "uGrassTop", "uGrassTopO", "uYear"};
    for (int i = 0; i < 30; ++i) r.rock[i] = g.GetUniformLocation(q, kRockUni[i]);
    fog_locations(q, r);
    static const char* const kCam[9] = {"uViewMatrix[0]", "uViewMatrix[1]", "uViewMatrix[2]", "uViewMatrix[3]",
                                        "uProjMatrix", "uShadowMatrix", "uLightPos[0]", "uLightCol[0]", "sShadow"};
    for (int i = 0; i < 9; ++i) r.cam_p[i] = g.GetUniformLocation(p, kCam[i]);
    return nu;
}

// The copy is linked (or failed): its shaders go, and its uniforms are mapped to the game program's. Waits for the
// link if it is still running. (The grass program failing only loses the grass.)
bool finish_build(GLuint p, Swap& s) {
    const GLuint q = s.pending, qx = s.pending_x, qg = s.pending_g;
    s.pending = s.pending_x = s.pending_g = 0;
    GLint linked = 0, linked_x = 0, linked_g = 0;
    g.GetProgramiv(q, GL_LINK_STATUS, &linked);
    if (qx) g.GetProgramiv(qx, GL_LINK_STATUS, &linked_x);
    if (qg) g.GetProgramiv(qg, GL_LINK_STATUS, &linked_g);
    auto clean_stages = [&](GLuint prog, GLint prog_ok, bool cached, GLuint* arr, int n, const char* const* names) {
        for (int i = 0; i < n; ++i) {
            const GLuint x = arr[i];
            if (!x) continue;
            if (!prog_ok) {
                GLint ok = 1;
                g.GetShaderiv(x, GL_COMPILE_STATUS, &ok);
                if (!ok) {
                    char msg[2048] = {};
                    g.GetShaderInfoLog(x, sizeof msg - 1, nullptr, msg);
                    log("rock: program %u: the %s does not compile: %s", p, names[i], msg);
                }
            }
            if (prog && !cached) g.DetachShader(prog, x);
            g.DeleteShader(x);
            arr[i] = 0;
        }
    };
    static const char* const kStQ[4] = {"vertex shader", "tessellation control shader",
                                        "tessellation evaluation shader", "pixel shader"};
    static const char* const kStX[5] = {"grass vertex shader", "grass tessellation control shader",
                                        "grass tessellation evaluation shader", "grass geometry shader",
                                        "grass pixel shader"};
    static const char* const kStG[4] = {"grass gather vertex shader", "grass gather control shader",
                                        "grass gather evaluation shader", "grass gather pixel shader"};
    clean_stages(q, linked, s.cached_q, s.sh_q, 4, kStQ);
    clean_stages(qx, linked_x, s.cached_x, s.sh_x, 5, kStX);
    clean_stages(qg, linked_g, s.cached_g, s.sh_g, 4, kStG);
    if (qx && !linked_x) {
        char msg[2048] = {};
        g.GetProgramInfoLog(qx, sizeof msg - 1, nullptr, msg);
        log("rock: program %u: the grass program does not link: %s", p, msg);
        g.DeleteProgram(qx);
    }
    if (qg && !linked_g) {
        char msg[2048] = {};
        g.GetProgramInfoLog(qg, sizeof msg - 1, nullptr, msg);
        log("rock: program %u: the grass gather program does not link: %s", p, msg);
        g.DeleteProgram(qg);
    }
    if (!linked) {
        char msg[2048] = {};
        g.GetProgramInfoLog(q, sizeof msg - 1, nullptr, msg);
        log("rock: program %u: link failed: %s", p, msg);
        g.DeleteProgram(q);
        if (qx && linked_x) g.DeleteProgram(qx);
        if (qg && linked_g) g.DeleteProgram(qg);
        return false;
    }
    if (!s.cached_q) prog_cache_save(s.key_q, q);
    const bool grass_ok = s.p_nogs_grass ? (qx && linked_x && qg && linked_g) : (qx && linked_x);
    if (grass_ok) {
        if (!s.cached_x) prog_cache_save(s.key_x, qx);
        if (s.p_nogs_grass && !s.cached_g) prog_cache_save(s.key_g, qg);
    } else {
        if (qx && linked_x) g.DeleteProgram(qx);
        if (qg && linked_g) g.DeleteProgram(qg);
    }
    // Replace any previous tier's programs seamlessly (zero flash during mid-game quality changes)
    if (s.m.q || s.x.q || s.g.q) {
        if (g_cur == &s) g_cur = nullptr;
        g.UseProgram(0);
        if (s.m.q) g.DeleteProgram(s.m.q);
        if (s.x.q) g.DeleteProgram(s.x.q);
        if (s.g.q) g.DeleteProgram(s.g.q);
    }
    s.tess = s.p_tess;
    s.surface = s.p_surface;
    s.tier = s.p_tier;
    s.nogs_grass = grass_ok && s.p_nogs_grass;
    const int nu = map_uniforms(p, q, s.m);
    if (grass_ok) {
        map_uniforms(p, qx, s.x);
        if (s.nogs_grass) map_uniforms(p, qg, s.g);
        else s.g = Prog{};
    } else {
        s.x = Prog{};
        s.g = Prog{};
    }
    if (s.tess)
        log("rock: program %u gets a rough-rock copy %u (%s; %d uniforms, %zu outputs; vertex shader %zu chars, pixel %zu; "
            "grass %s; cold fog %s%s)", p, q, kTier[s.tier < 0 ? 0 : s.tier].name, nu, s.n_outs, s.n_vs, s.n_fs,
            s.x.q ? (s.nogs_grass ? "yes (zero-GS)" : "yes") : "no", s.m.fog[0] >= 0 ? "yes" : "no",
            s.cached_q ? "; cached" : "");
    else
        log("rock: program %u gets a cold-fog copy %u (%d uniforms; vertex shader %zu chars, pixel %zu%s)", p, q, nu, s.n_vs,
            s.n_fs, s.cached_q ? "; cached" : "");
    return true;
}

// Is the copy's link done? (Without parallel compile, asking waits for it.) The programs and each of their shaders
// are asked.
bool build_done(const Swap& s) {
    if (!g_parallel) return true;
    GLint done = 1;
    if (!s.cached_q) g.GetProgramiv(s.pending, GL_COMPLETION_STATUS_ARB, &done);
    if (done && s.pending_x && !s.cached_x) g.GetProgramiv(s.pending_x, GL_COMPLETION_STATUS_ARB, &done);
    if (done && s.pending_g && !s.cached_g) g.GetProgramiv(s.pending_g, GL_COMPLETION_STATUS_ARB, &done);
    for (GLuint x : s.sh_q) if (done && x) g.GetShaderiv(x, GL_COMPLETION_STATUS_ARB, &done);
    for (GLuint x : s.sh_x) if (done && x) g.GetShaderiv(x, GL_COMPLETION_STATUS_ARB, &done);
    for (GLuint x : s.sh_g) if (done && x) g.GetShaderiv(x, GL_COMPLETION_STATUS_ARB, &done);
    return done != 0;
}

void copy_uniforms(GLuint p, Prog& s) {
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
        case 0x8B5E /*GL_SAMPLER_2D*/:
        case 0x8B60 /*GL_SAMPLER_CUBE*/:
        case 0x8B62 /*GL_SAMPLER_2D_SHADOW*/:
        case GL_SAMPLER_3D:
        case GL_SAMPLER_2D_ARRAY:
        case GL_SAMPLER_2D_ARRAY_SHADOW: g.GetUniformiv(p, u.lp, iv); g.ProgramUniform1iv(s.q, u.lq, 1, iv); break;
        default: break;
        }
    }
    for (int i = 0; i < 4; ++i)
        if (s.cam_p[i] >= 0) { g.GetUniformfv(p, s.cam_p[i], s.c_view + i * 4); s.c_mask |= (1u << i); }
    if (s.cam_p[4] >= 0) { g.GetUniformfv(p, s.cam_p[4], s.c_proj); s.c_mask |= (1u << 4); }
    if (s.cam_p[5] >= 0) { g.GetUniformfv(p, s.cam_p[5], s.c_shm); s.c_mask |= (1u << 5); }
    if (s.cam_p[6] >= 0) { g.GetUniformfv(p, s.cam_p[6], s.c_lpos); s.c_mask |= (1u << 6); }
    if (s.cam_p[7] >= 0) { g.GetUniformfv(p, s.cam_p[7], s.c_lcol); s.c_mask |= (1u << 7); }
    if (s.cam_p[8] >= 0) { g.GetUniformiv(p, s.cam_p[8], &s.c_shadow); s.c_mask |= (1u << 8); }
}

// ------------------------------------------------------------------------------------------------ the level's textures
// From the level's own files (1\DATA\<level>.PHD and the remaster's .TEX), on the render thread when a level starts:
// the texture class of each texture layer (the layer is what the room shader samples), and per room corner the
// smallest shape weight of the faces that meet there, as a lattice of 1024 x 256 x 1024 cells (TR rooms are built on
// that grid; > 99 % of all room vertices of TR1 + UB sit on it).
const char* const kLevelFile[] = {"GYM", "LEVEL1", "LEVEL2", "LEVEL3A", "LEVEL3B", "LEVEL4", "LEVEL5", "LEVEL6",
                                  "LEVEL7A", "LEVEL7B", "LEVEL8A", "LEVEL8B", "LEVEL8C", "LEVEL10A", "LEVEL10B",
                                  "LEVEL10C", "UB\\EGYPT", "UB\\CAT", "UB\\END", "UB\\END2"};
// Tomb Raider II's, by its own number (0 there: a stage this file does not know: it is drawn as the game draws it). Its .TEX and
// .TRG are laid out as the first game's; the .TR2 has the .PHD's rooms with a second light on each corner, lamp and thing.
const char* const kTwoFile[] = {nullptr, "WALL"};
const char* level_file(int number) {
    const int n = number - eng::TWO_LEVELS;
    if (n >= 0) return n < static_cast<int>(sizeof kTwoFile / sizeof kTwoFile[0]) ? kTwoFile[n] : nullptr;
    return number >= 0 && number < static_cast<int>(sizeof kLevelFile / sizeof kLevelFile[0]) ? kLevelFile[number] : nullptr;
}
// A room as the fog needs it: its sectors' floor and ceiling (in 256s; floor -127 a wall; below != 255: no floor, a
// way down), its ambient (0 bright .. 8191 dark) and lights, its flags (1: under water).
struct FogSector { uint8_t below, above; int8_t floor, ceil; };   // (below, above: the room through it; 255 none)
struct FogLight { int x, y, z, intensity, fade; };
struct FogRoom {
    int rx = 0, rz = 0, snx = 0, snz = 0, ambient = 0, flags = 0;
    bool snow = false;         // of a stage next to this one (stage_near.inl): its floors are snow
    std::vector<FogSector> sec;
    std::vector<FogLight> lights;
};

// what a texel of Level::air holds: the air of a room under a roof, the air outdoors (0: the rock)
constexpr uint8_t kAirIn = 160, kAirOut = 255;

// A camera independent exterior mesh. Only TRG static outdoor surfaces
// are retained, never items, animated doors, water or resident positions.
struct DistantScene {
    struct Vertex { float x,y,z,layer; uint8_t light[4], tint[4]; };
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    struct Tile { int room; size_t first, last; float center[3], radius; };
    std::vector<Tile> tiles;
};
struct Level {
    DistantScene distant;
    home_night::Map home;
    int number = -1000;
    bool ok = false;
    float snow_plants[3] = {-1.f,-1.f,-1.f};
    uint8_t layer_cls[kLayers];                      // texture class per layer
    std::vector<uint16_t> tex_ids;                   // the HD texture (1\TEX\<id>.DDS) of each layer
    int x0 = 0, y0 = 0, z0 = 0, nx = 0, ny = 0, nz = 0;
    // a face corner: its lattice cell, the face's texture class and its inward normal (x127)
    // kind: 1 a snow texture, 2 a sand texture (class S); wall: 1 a wall's top corner, 2 its foot (0 not a wall)
    struct Corner { uint32_t cell; uint8_t cls; int8_t n[3]; uint8_t kind, wall; };
    std::vector<Corner> corners;
    // Lara's Home: the topmost surface over each 128 x 128 column from (x0, z0) (y + 32768; 65535 nothing over it),
    // sky_nx x sky_nz: the weather's snow lies only on it (rk_sky_open). decal_cells: the lattice cells over the road
    // markings (flat faces lying just over a floor; rk_decal)
    int sky_nx = 0, sky_nz = 0;
    std::vector<uint16_t> sky_top;        // the low 4 bits: how near a roof over a floor is (15 under it .. 0)
    std::vector<uint32_t> decal_cells;
    std::vector<uint32_t> exposed_snow;   // floor cells open to the sky; independent of weather
    // per cell, RGBA: the averaged inward normal of the faces meeting there (0.5 + 0.5 n) and the shape weight (255 =
    // the full shape). Displacing along this shared normal keeps the room closed and never slides points sideways.
    std::vector<uint8_t> weight;
    bool shaped = false, misted = false;   // weight and flesh, or fog, were made: they are let go again once the card has them (spare)
    // per cell, RGBA: r 255 where a snow floor meets it, g a sand floor, b a wall's top, a a wall's foot
    std::vector<uint8_t> snow;
    // per cell: how many of the faces meeting there are Atlantis flesh (255 all)
    std::vector<uint8_t> flesh;
    int flesh_cells = 0;
    uint8_t layer_kind[kLayers];   // per layer: 1 snow, 2 sand, 0 neither
    uint8_t layer_grass[kLayers];  // per layer: 1 its texture has green parts where grass can grow (class R, G, P)
    bool grass = false;        // some layer has
    // Where the level has tufts of its own the mod grows none: pairs (low corner, 1), (high corner, 0); w 0: no more
    float own_grass[16][4];
    bool has_snow = false, has_sand = false;   // at least one upward floor corner uses snow / sand
    int snow_layer = -1, sand_layer = -1;   // the snow / sand texture most floors use (the layer's own look)
    float snow_rgb[3] = {0.815f, 0.823f, 0.83f}, sand_rgb[3] = {0.66f, 0.5f, 0.3f};   // their average colours
    // the cold fog's volume: texels of 1024 x 128 x 1024 units from (x0, y0, z0) (nx x fny x nz; the y texel j is
    // centred on y0 + 128 j), RGBA: the mist lying over the floors, the air's light, the way gusts blow (x, z: 0.5 +
    // 0.5 v); from the rooms (fog_maxy: their lowest point)
    int fny = 0;
    std::vector<uint8_t> fog;
    // per texel of the fog's volume: kAirIn / kAirOut in a room's air, 0 in the rock. A texel on a floor or a ceiling
    // is rock (two rooms one over the other share theirs, the rock between them as thin as nothing), unless the rooms
    // open into each other there; the light shafts are not let through it (rk_air_reach)
    std::vector<uint8_t> air;
    std::vector<FogRoom> fog_rooms, near_rooms;   // (near: of the stages next to it, stage_near.inl)
    std::vector<float> speck_floors;   // nx x nz x 4: up to 4 floor heights (y) per 1024 x 1024 column (1e8f = none)
    // Lara's Home: the old sea (the .TRG's additive layers lying at the sea's level; home_ocean.inl draws a real one in
    // their place): their draws ((byte offset of the run's first index << 32) | its count, sorted), and the cells
    // (x, z pairs of 1024 x 1024 units, world) under them
    std::vector<uint64_t> sea_draws, twigs;   // (twigs: SeaFound)
    std::vector<int> sea_cells;
    int fog_maxy = 0;
    // Lara's Home: the draw of the walls round each of the house's doors (its key as in sea_draws; 0: none), and the run
    // of indices in it that are the front door's leaves as the level has them, open (home_doors.inl)
    struct HouseDraw { uint64_t key = 0; uint32_t cut0 = 0, cut1 = 0; } house[doors::kShapes];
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

// Which rooms are indoors: those the game does not draw the sky for (room flag 0x100), unless a fair part of the room
// opens upward into one it does (a hedge maze's lanes, a pit: the rooms over them have the sky, not they).
std::vector<uint8_t> rooms_indoors(const std::vector<FogRoom>& rooms) {
    std::vector<uint8_t> in(rooms.size(), 0);
    for (size_t i = 0; i < rooms.size(); ++i) in[i] = !(rooms[i].flags & 0x100);
    for (bool again = true; again;) {
        again = false;
        for (size_t i = 0; i < rooms.size(); ++i) {
            if (!in[i]) continue;
            int cells = 0, open = 0;
            for (const FogSector& s : rooms[i].sec) {
                if (s.floor == -127) continue;
                ++cells;
                open += s.above != 255 && s.above < rooms.size() && !in[s.above];
            }
            if (open * 5 >= cells && open) { in[i] = 0; again = true; }
        }
    }
    return in;
}

// The fog's volume from the rooms. Over every floor the mist, thick at the floor (on a snow floor: at the snow's top)
// and thinning out upward (to a third in 220 units), none under water; in every room's air the light an item there
// would get (ambient and the room's lights, as TR1 lights items), spread one texel into the walls around so the air
// next to a wall is not darkened. After weigh_corners (the snow floors' marks).
void build_fog_volume(Level& L) {
    if (!L.ok || L.snow.empty()) return;
    std::vector<FogRoom> rooms = L.fog_rooms;
    rooms.insert(rooms.end(), L.near_rooms.begin(), L.near_rooms.end());
    const int maxy = L.fog_maxy;
    const float snow_top = 0.8f * sdepth();   // the layer's height at its usual drift
    L.fny = (maxy - L.y0) / 128 + 4;
    const size_t cells = static_cast<size_t>(L.nx) * L.fny * L.nz;
    L.fog.assign(cells * 4, 0);
    L.air.assign(cells, 0);
    std::vector<uint8_t> inside(cells, 0);
    std::vector<uint8_t> own(L.number == 0 ? cells : 0, 0);   // Home: this air is some room's own, not a neighbour's border
    auto at = [&](int x, int y, int z) { return static_cast<size_t>(x) + L.nx * (static_cast<size_t>(y) + static_cast<size_t>(L.fny) * z); };
    double lsum = 0;
    size_t lcount = 0;
    std::vector<uint8_t> indoors = rooms_indoors(L.fog_rooms);
    for (const FogRoom& R : L.near_rooms) indoors.push_back(L.number == 0 || !(R.flags & 0x100));   // (what lies in Home's mountain)
    for (const FogRoom& R : rooms) {
        const bool water = (R.flags & 1) != 0;
        const uint8_t air = indoors[static_cast<size_t>(&R - rooms.data())] ? kAirIn : kAirOut;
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
                const float base = snowy ? snow_top : R.snow ? 0.8f * g_snow.depth : 0.0f;
                // its air: off the floor and the ceiling (their texels are the rock), into the room below or above
                // where it opens into one
                const bool up = s.above != 255, down = s.below != 255;
                for (int j = 0; j < L.fny; ++j) {
                    const float yc = static_cast<float>(L.y0 + 128 * j);
                    if ((up ? yc >= cy : yc > cy + 32) && (down ? yc <= fy : yc < fy - 32)) {
                        const size_t k = at(ix, j, iz);
                        uint8_t& a = L.air[k];
                        // (where rooms meet: outdoors. But a room's border is a block of the next room: behind the manor's
                        // front door it rained on the last block of the hall)
                        const bool border = !own.empty() && (!sx || !sz || sx == R.snx - 1 || sz == R.snz - 1);
                        if (!border && !own.empty() && !own[k]) { own[k] = 1; a = air; }
                        else if (!border || !own[k]) a = max(a, air);
                    }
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
    const mist::Volume all = {L.fog.data(), inside.data(), L.nx, L.fny, L.nz};
    mist::light_into_rock(all);
    const int gusty = mist::gusts(all);
    int amin = INT_MAX, amax = INT_MIN, imin = INT_MAX, imax = INT_MIN, nlights = 0;
    int lit_air = 0, lit_face = 0, lit_rock = 0;   // the lights: in the air, set into a floor, ceiling or wall, behind rock
    auto air_at = [&](int x, int y, int z) {
        return x >= 0 && y >= 0 && z >= 0 && x < L.nx && y < L.fny && z < L.nz && L.air[at(x, y, z)] != 0;
    };
    for (const FogRoom& R : rooms) {
        amin = min(amin, R.ambient);
        amax = max(amax, R.ambient);
        for (const FogLight& l : R.lights) {
            imin = min(imin, l.intensity);
            imax = max(imax, l.intensity);
            ++nlights;
            const int x = static_cast<int>(floorf((l.x - L.x0) / 1024.0f));
            const int y = static_cast<int>(floorf((l.y - L.y0) / 128.0f + 0.5f));
            const int z = static_cast<int>(floorf((l.z - L.z0) / 1024.0f));
            if (air_at(x, y, z)) ++lit_air;
            else if (air_at(x - 1, y, z) || air_at(x + 1, y, z) || air_at(x, y - 1, z) || air_at(x, y + 1, z) ||
                     air_at(x, y, z - 1) || air_at(x, y, z + 1)) ++lit_face;
            else ++lit_rock;
        }
    }
    L.misted = true;
    size_t nair = 0, nin = 0;
    for (uint8_t a : L.air) { nair += a != 0; nin += a == kAirIn; }
    log("rock: level %d: fog volume %d x %d x %d, the air's light %.2f on average (ambient %d..%d, %d lights %d..%d), "
        "%d texels in strong gusts; %zu texels of air, %zu of them indoors; the lights: %d in the air, %d set into a "
        "floor, ceiling or wall, %d behind rock", L.number, L.nx, L.fny, L.nz, lcount ? lsum / lcount : 0.0, amin, amax,
        nlights, imin, imax, gusty, nair, nin, lit_air, lit_face, lit_rock);
}

// HD texture `id` (1\TEX\<id>.DDS, or 2\TEX for a level of the second game; BC7 with mips): its 16 x 16 mip (the last 256 bytes or so of the file) decoded into
// 256 RGBA8 pixels (r in the low byte). False if the file is not one.
// Where a game's files are: both have a folder of their own beside the exe.
std::wstring files_of(int level) { return std::wstring(module_dir()) + (level >= eng::TWO_LEVELS ? L"\\..\\2" : L""); }
bool texture_mip16(int id, uint32_t out[256], int level = 0) {
    wchar_t path[MAX_PATH];
    swprintf_s(path, L"%s\\TEX\\%d.DDS", files_of(level).c_str(), id);
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    bool ok = false;
    uint8_t head[148] = {};
    DWORD got = 0;
    if (ReadFile(f, head, sizeof head, &got, nullptr) && got == sizeof head && memcmp(head, "DDS ", 4) == 0 &&
        memcmp(head + 84, "DX10", 4) == 0) {
        const uint32_t h = *reinterpret_cast<const uint32_t*>(head + 12), w = *reinterpret_cast<const uint32_t*>(head + 16);
        const uint32_t mips = *reinterpret_cast<const uint32_t*>(head + 28), fmt = *reinterpret_cast<const uint32_t*>(head + 128);
        if ((fmt == 98 || fmt == 99) && w >= 16 && h >= 16 && w <= 8192 && h <= 8192) {
            uint64_t off = sizeof head;
            uint32_t mw = w, mh = h;
            for (uint32_t m = 0; m < mips && (mw > 16 || mh > 16); ++m) {   // the mips before the 16 x 16 one
                off += static_cast<uint64_t>((mw + 3) / 4) * ((mh + 3) / 4) * 16;
                mw = mw > 1 ? mw / 2 : 1;
                mh = mh > 1 ? mh / 2 : 1;
            }
            const DWORD blocks = ((mw + 3) / 4) * ((mh + 3) / 4);
            std::vector<uint8_t> data(blocks * 16);
            LARGE_INTEGER at;
            at.QuadPart = static_cast<LONGLONG>(off);
            if (mw == 16 && mh == 16 && SetFilePointerEx(f, at, nullptr, FILE_BEGIN) &&
                ReadFile(f, data.data(), static_cast<DWORD>(data.size()), &got, nullptr) && got == data.size()) {
                for (DWORD b = 0; b < blocks; ++b) {   // (blocks row by row, 4 x 4 pixels each)
                    uint32_t px[16];
                    bc7_block(&data[b * 16], px);
                    const int bx = static_cast<int>(b % 4) * 4, by = static_cast<int>(b / 4) * 4;
                    for (int i = 0; i < 16; ++i) out[(by + i / 4) * 16 + bx + i % 4] = px[i];
                }
                ok = true;
            }
        }
    }
    CloseHandle(f);
    return ok;
}

// Does the texture have green parts, where the geometry shader grows blades? Green where g stands out over r and b,
// as the geometry shader tests; a few of the 256 pixels are enough. A texture with holes is a card of leaves (a tree's
// twigs, ivy), not ground: blades there stood in the air, and the trees of Lara's Home used up the list of blades, so
// that squares of its lawns stayed bare. The hedge of the maze has its leaves modelled (such cards) all over.
constexpr int kTexHedge = 3046, kTexTufts = 1142;   // (kTexTufts: the blades of the mansion's own lawns, trg_textures)
bool texture_green(int id, int level = 0) {
    if (level < eng::TWO_LEVELS && (id == kTexHedge || id == kTexTufts)) return false;
    uint32_t px[256];
    if (!texture_mip16(id, px, level)) return false;
    int n = 0, clear = 0;
    for (uint32_t c : px) {
        const int r = c & 0xFF, gg = (c >> 8) & 0xFF, bl = (c >> 16) & 0xFF, a = c >> 24;
        n += a > 64 && gg - (r > bl ? r : bl) > 6;
        clear += a < 128;
    }
    return n >= 4 && clear < 16;
}

// The texture's average colour (0..1), all its pixels (the snow textures' alpha is near 0, yet they are drawn whole).
// False if it cannot be read.
bool texture_average(int id, float rgb[3], int level = 0) {
    uint32_t px[256];
    if (!texture_mip16(id, px, level)) return false;
    double s[3] = {0, 0, 0};
    int n = 0;
    for (uint32_t c : px) {
        s[0] += c & 0xFF;
        s[1] += (c >> 8) & 0xFF;
        s[2] += (c >> 16) & 0xFF;
        ++n;
    }
    if (!n) return false;
    for (int i = 0; i < 3; ++i) rgb[i] = static_cast<float>(s[i] / n / 255.0);
    return true;
}

// A part of a room where the remastered mesh has tufts of grass of its own (the mansion's lawns): room, and the box
// around them in the room's coordinates.
struct OwnGrass { int room, lo[3], hi[3]; };

// The leaves that also show in the distance: the old trees', the country's trees, apples and standing corn.
bool country_far(int id) { return id == 867 || id == 6606 || id == 6613 || id == 6621; }

// The HD texture ids the remastered room meshes use, in the order of their layers (<LEVEL>.TRG: its own list, not the
// .TEX's). Read past the big blocks without loading them, unless the level has tufts of its own (Lara's Home): `own`.
// sea: where the old sea is (Lara's Home): its draws and the room cells under it (room, x, z: sectors from the room's
// corner), the additive layers whose every corner lies at sea_y. flats: the thin flat triangles of the HD mesh (room,
// x0, z0, x1, z1, y from the room's corner; the road markings drawn there only are among them)
// twigs: branches of the old garden that hang over its wall from trees that are not there; they stood in the sky by themselves
// undrawn: per room of the old level, 1 where the HD mesh has nothing at all: spare rooms of 1996, three of them right over
// the manor's court
struct SeaFound { int sea_y = 5120; std::vector<uint64_t> draws, twigs; std::vector<int> cells; std::vector<uint8_t> undrawn; Level::HouseDraw house[doors::kShapes]; };
bool trg_textures(const std::wstring& path, std::vector<uint16_t>& ids, std::vector<OwnGrass>& own, home_night::Map* home,
                  SeaFound* sea = nullptr, std::vector<int>* flats = nullptr, DistantScene* distant = nullptr) {
    ids.clear();
    own.clear();
    struct Part { int room; int32_t first, count, kind, family; };   // kind: of the first run only; family: of the record
    std::vector<Part> parts;
    struct Layer { int room; int32_t run[6]; };
    std::vector<Layer> added;   // (the additive layers: kind 1)
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") != 0 || !f) return false;
    bool ok = true;
    auto get = [&](void* p, size_t n) { ok = ok && fread(p, 1, n, f) == n; };
    auto skip = [&](int64_t n) { ok = ok && n >= 0 && _fseeki64(f, n, SEEK_CUR) == 0; };
    uint32_t head[2] = {};   // "TRG\3", sectors (24 bytes each)
    int16_t lights = 0;
    int8_t c1 = 0, c2 = 0;
    int32_t rooms = 0;
    get(head, 8);
    ok = ok && head[0] == 0x03475254;
    skip(static_cast<int64_t>(head[1]) * 24 + 24);
    get(&lights, 2);
    get(&c1, 1);
    get(&c2, 1);
    skip(static_cast<int64_t>(c1) * 40);
    skip(static_cast<int64_t>(c2) * 28);
    get(&rooms, 4);
    ok = ok && rooms > 0 && rooms <= 1024;
    for (int i = 0; ok && i < rooms; ++i) {
        int32_t n = 0;
        get(&n, 4);
        const size_t before = parts.size();
        for (int32_t k = 0; ok && k < n; ++k) {   // the meshes: a kind, a box, three runs of indices
            int32_t m[11] = {};
            get(m, sizeof m);
            for (int j = 5; j < 11; j += 2)
                if (m[j + 1] > 0) parts.push_back({i, m[j], m[j + 1], j==5 ? m[0] : -1, m[0]});
            if (sea && m[0] == 1) added.push_back({i, {m[5], m[6], m[7], m[8], m[9], m[10]}});
        }
        if (sea) sea->undrawn.push_back(i < 62 && parts.size() == before);   // (the city's are drawn by city_rooms.cpp)
        skip(4);   // the room's flags
        get(&n, 4);
        skip(static_cast<int64_t>(n) * 28);
    }
    uint16_t count[2] = {};
    get(count, 4);
    ok = ok && count[0] > 0 && count[0] <= wide::MAX_IDS;   // (over 255: wide_tex.h)
    if (ok) {
        ids.resize(count[0]);
        get(ids.data(), ids.size() * 2);
    }
    int tufts = 0;   // their layer
    for (size_t i = 0; ok && i < ids.size(); ++i)
        if (ids[i] == kTexTufts) tufts = static_cast<int>(i) + 1;
    if (home) {
        for (size_t i = 0; ok && i < ids.size(); ++i) {
            const int id = ids[i];
            if (id == home_night::bulb_id) home->bulbs = static_cast<int>(i) + 1;
            if (id < 6102 || id > 6111) continue;
            const auto j = std::find(ids.begin(), ids.end(), id + 210);
            uint32_t mip[256];
            if (j == ids.end() || !texture_mip16(id + 210, mip)) continue;
            const int slot = id - 6102;
            float* pair = &home->pairs[slot/2][(slot%2)*2];
            pair[0] = static_cast<float>(i + 1);
            pair[1] = static_cast<float>(j - ids.begin() + 1);
        }
    }
    if (tufts || (home && home->bulbs) || (sea && !added.empty()) || flats) {
        struct V { int16_t p[4]; uint8_t n[3], layer, rest[8]; };
        static_assert(sizeof(V) == 20, "a vertex of the .TRG");
        uint32_t size[2] = {};   // indices, vertices (the game takes up to 2 GiB of each: trg_size.h)
        bool more = (count[0] & 1) == 0 || _fseeki64(f, 2, SEEK_CUR) == 0;
        more = more && fread(size, 4, 2, f) == 2 && size[0] <= 0x7FFFFFFFu / 4 && size[1] <= 0x7FFFFFFFu / 20;
        std::vector<uint32_t> idx;
        std::vector<V> vtx;
        try {
            idx.resize(more ? size[0] : 0);
            vtx.resize(more ? size[1] : 0);
        } catch (const std::bad_alloc&) {
            log("rock: no memory to look through the .TRG's %u indices and %u vertices for its own tufts of grass",
                size[0], size[1]);
            more = false;
        }
        more = more && fread(idx.data(), 4, idx.size(), f) == idx.size() &&
               fread(vtx.data(), sizeof(V), vtx.size(), f) == vtx.size();
        if (home) rooms::extents().begin();
        for (const Part& a : parts) {
            if (!more || a.first < 0 || static_cast<size_t>(a.first) + a.count > idx.size()) continue;
            // solid, reflecting, gates and leaves; not the additive layers, which run out to sea
            const bool body = home && (a.family == 0 || a.family == 3 || (a.family >= 6 && a.family <= 8));
            for (int32_t k = 0; k < a.count; ++k) {
                const uint32_t v = idx[static_cast<size_t>(a.first) + k];
                if (v >= vtx.size()) continue;
                const int layer = wide::decode(vtx[v].layer, vtx[v].p[3], nullptr);
                const int16_t* q = vtx[v].p;
                if (body) rooms::extents().add(a.room, q);
                if (home && layer && layer == home->bulbs) home->add(a.room, q);
                if (!tufts || layer != tufts) continue;
                if (own.empty() || own.back().room != a.room) own.push_back({a.room, {q[0], q[1], q[2]}, {q[0], q[1], q[2]}});
                for (int c = 0; c < 3; ++c) {
                    own.back().lo[c] = min(own.back().lo[c], static_cast<int>(q[c]));
                    own.back().hi[c] = max(own.back().hi[c], static_cast<int>(q[c]));
                }
            }
        }
        if (home && more) rooms::extents().done(rooms);
        if (more && distant && rooms==::tr1::HOME_ROOMS) {
            // Index the large surfaces once while the original mesh is in
            // memory. Omit tiny fittings, decals and grass. The game still
            // provides the high detail layers through its room portals.
            DistantScene& dst=*distant;
            try {
                std::vector<uint32_t> used(vtx.size(),UINT32_MAX);
                for (const Part& a : parts) {
                    // The churchyard in the original countryside has the
                    // spire and the ridge visible above the east high street.
                    const bool skyline=a.room==86 && a.kind==0;
                    // The manor, fields and coastal path precede the town in the
                    // level. Keep their opaque shell when a native portal closes.
                    // Indoor rooms are rejected by the room flags at draw time.
                    const bool old_exterior = a.room < 62 || (a.room >= 76 && a.room <= 96);
                    if ((a.room<100 && (!old_exterior || a.kind!=0)) ||
                        a.room>=253 || (a.kind!=0 && a.kind!=7) ||
                        a.first<0 || size_t(a.first)+a.count>idx.size()) continue;
                    const size_t first=dst.indices.size();
                    for (int k=0; k+2<a.count; k+=3) {
                        const uint32_t* corner=idx.data()+a.first+k;
                        if (corner[0]>=vtx.size() || corner[1]>=vtx.size() || corner[2]>=vtx.size()) continue;
                        const V& v0=vtx[corner[0]];
                        const int layer=wide::decode(v0.layer,v0.p[3],nullptr);
                        if (layer<=0 || size_t(layer)>ids.size() || (a.kind==7 && !country_far(ids[layer-1]))) continue;   // the crowns of trees
                        const int16_t *p0=v0.p, *p1=vtx[corner[1]].p, *p2=vtx[corner[2]].p;
                        const float ax=float(p1[0]-p0[0]), ay=float(p1[1]-p0[1]), az=float(p1[2]-p0[2]);
                        const float bx=float(p2[0]-p0[0]), by=float(p2[1]-p0[1]), bz=float(p2[2]-p0[2]);
                        const float x=ay*bz-az*by, y=az*bx-ax*bz, z=ax*by-ay*bx;
                        const float min_area=skyline ? 1800.f : a.kind==7 ? 90000.f : 28000.f;
                        if (x*x+y*y+z*z < min_area*min_area) continue;
                        for (int j=0;j<3;++j) {
                            auto& ref=used[corner[j]];
                            if (ref==UINT32_MAX) {
                                if (dst.vertices.size()>=2750000 || dst.indices.size()>=9000000) throw std::bad_alloc();
                                const V& v=vtx[corner[j]];
                                ref=uint32_t(dst.vertices.size());
                                DistantScene::Vertex entry{float(v.p[0]),float(v.p[1]),float(v.p[2]),float(layer),{},{}};
                                memcpy(entry.light,v.rest,4);
                                memcpy(entry.tint,v.rest+4,4);
                                dst.vertices.push_back(entry);
                            }
                            dst.indices.push_back(ref);
                        }
                    }
                    if (first==dst.indices.size()) continue;
                    DistantScene::Tile tile{a.room,first,dst.indices.size(),{},0};
                    int lo[3]={32767,32767,32767}, hi[3]={-32768,-32768,-32768};
                    for (size_t n=first;n<tile.last;++n) {
                        const auto& v=dst.vertices[dst.indices[n]];
                        const int pos[]={int(v.x),int(v.y),int(v.z)};
                        for (int j=0;j<3;++j) {
                            if (pos[j]<lo[j]) lo[j]=pos[j];
                            if (pos[j]>hi[j]) hi[j]=pos[j];
                        }
                    }
                    for (int j=0;j<3;++j) {
                        tile.center[j]=(lo[j]+hi[j])*.5f;
                        const float half=(hi[j]-lo[j])*.5f;
                        tile.radius+=half*half;
                    }
                    tile.radius=sqrtf(tile.radius)+16.f;
                    dst.tiles.push_back(tile);
                }
                log("rock: Home exterior %zu sections, %zu vertices, %zu triangles",dst.tiles.size(),
                    dst.vertices.size(),dst.indices.size()/3);
            } catch (const std::bad_alloc&) {
                dst={};
                log("rock: no room for Home exterior");
            }
        }
        for (const Part& a : parts) {   // (lists of triangles)
            if (!flats || !more || a.first < 0 || static_cast<size_t>(a.first) + a.count > idx.size()) continue;
            for (int32_t k = 0; k + 2 < a.count; k += 3) {
                const int16_t* q[3] = {};
                bool in = true;
                for (int c = 0; c < 3 && in; ++c) {
                    const uint32_t v = idx[static_cast<size_t>(a.first) + k + c];
                    in = v < vtx.size();
                    if (in) q[c] = vtx[v].p;
                }
                if (!in) continue;
                int lo[3] = {q[0][0], q[0][1], q[0][2]}, hi[3] = {q[0][0], q[0][1], q[0][2]};
                for (int c = 1; c < 3; ++c)
                    for (int e = 0; e < 3; ++e) {
                        lo[e] = min(lo[e], static_cast<int>(q[c][e]));
                        hi[e] = max(hi[e], static_cast<int>(q[c][e]));
                    }
                const int dx = hi[0] - lo[0], dz = hi[2] - lo[2];
                if (hi[1] - lo[1] > 2 || min(dx, dz) > 320 || max(dx, dz) < 8) continue;   // (flat, thin, not a speck)
                flats->insert(flats->end(), {a.room, lo[0], lo[2], hi[0], hi[2], (lo[1] + hi[1]) / 2});
            }
        }
        for (int d = 0; d < doors::kShapes && more && sea; ++d) {       // the house's doors and its table: the walls they stand by
            const doors::Door& door = doors::kDoor[doors::kFront];
            const Part* walls = nullptr;
            for (const Part& a : parts) if (a.room == doors::kRoom[d] && a.kind == 0 && a.first >= 0 && a.count > 0 && (!walls || a.count > walls->count)) walls = &a;
            if (!walls || static_cast<size_t>(walls->first) + walls->count > idx.size()) continue;
            auto& h = sea->house[d];
            h.key = (static_cast<uint64_t>(walls->first) * 4u) << 32 | static_cast<uint32_t>(walls->count);
            if (d != doors::kFront) continue;
            // Its leaves as they were built, open: whatever lies within one of them. x and z here are from the corner of room 60.
            const float rx = 57344, rz = 32768;
            uint32_t first = 0, last = 0, n = 0;
            for (int32_t k = 0; k + 2 < walls->count; k += 3) {
                bool in = true;
                for (int c = 0; c < 3 && in; ++c) {
                    const uint32_t v = idx[static_cast<size_t>(walls->first) + k + c];
                    in = v < vtx.size();
                    if (!in) break;
                    const float x = vtx[v].p[0] + rx, y = vtx[v].p[1], z = vtx[v].p[2] + rz;
                    bool leaf = false;
                    for (int s = 0; s < 2 && !leaf; ++s) {
                        const doors::Turn t = doors::turn(door, s, 80.f / door.open);
                        const doors::P3 q{x - t.at.x, 0, z - t.at.z};
                        const float a = doors::dot(q, t.a), b = doors::dot(q, t.d);
                        leaf = a > -6 && a < 960 && b > -door.leaf[s].thick - 6 && b < 6 && y > door.top - 4 && y < door.bottom + 4;
                    }
                    in = leaf;
                }
                if (!in) continue;
                if (!n++) first = static_cast<uint32_t>(k);
                last = static_cast<uint32_t>(k) + 3;
            }
            if (n && last - first == n * 3) { h.cut0 = first; h.cut1 = last; }
            log("rock: Home: the front door as built: %u triangles, %s", n, h.cut1 ? "one run" : "not in one run; they stay");
        }
        for (const Part& a : parts) {   // (a whole crown has 10368)
            if (!more || a.room >= 98 || a.kind != 7 || a.count >= 1000 || a.first < 0 || size_t(a.first) + a.count > idx.size()) continue;
            const uint32_t v = idx[size_t(a.first)];
            const int layer = v < vtx.size() ? wide::decode(vtx[v].layer, vtx[v].p[3], nullptr) : 0;
            if (layer > 0 && size_t(layer) <= ids.size() && ids[size_t(layer) - 1] == 867)
                sea->twigs.push_back((static_cast<uint64_t>(a.first) * 4u) << 32 | static_cast<uint32_t>(a.count));
        }
        std::vector<uint32_t> cells;   // (room << 20 | (x + 512) << 10 | (z + 512))
        for (const Layer& a : added) {
            if (!more) break;
            bool flat = true, any = false;
            for (int j = 0; j < 6 && flat; j += 2) {
                if (a.run[j] < 0 || a.run[j + 1] < 0 || static_cast<size_t>(a.run[j]) + a.run[j + 1] > idx.size()) flat = false;
                for (int32_t k = 0; flat && k < a.run[j + 1]; ++k) {
                    const uint32_t v = idx[static_cast<size_t>(a.run[j]) + k];
                    flat = v < vtx.size() && vtx[v].p[1] == sea->sea_y;
                    any = true;
                }
            }
            if (!flat || !any) continue;
            for (int j = 0; j < 6; j += 2) {
                if (a.run[j + 1] <= 0) continue;
                sea->draws.push_back((static_cast<uint64_t>(a.run[j]) * 4u) << 32 | static_cast<uint32_t>(a.run[j + 1]));
                for (int32_t k = 0; k < a.run[j + 1]; ++k) {
                    const int16_t* q = vtx[idx[static_cast<size_t>(a.run[j]) + k]].p;
                    const int x = static_cast<int>(floorf(q[0] / 1024.0f)), z = static_cast<int>(floorf(q[2] / 1024.0f));
                    for (int dz = (q[2] % 1024 == 0 ? -1 : 0); dz <= 0; ++dz)
                        for (int dx = (q[0] % 1024 == 0 ? -1 : 0); dx <= 0; ++dx)
                            if (x + dx >= -512 && x + dx < 512 && z + dz >= -512 && z + dz < 512)
                                cells.push_back(static_cast<uint32_t>(a.room) << 20 | static_cast<uint32_t>(x + dx + 512) << 10 |
                                                static_cast<uint32_t>(z + dz + 512));
                }
            }
        }
        std::sort(cells.begin(), cells.end());
        cells.erase(std::unique(cells.begin(), cells.end()), cells.end());
        for (uint32_t c : cells) {
            sea->cells.push_back(static_cast<int>(c >> 20));
            sea->cells.push_back(static_cast<int>((c >> 10) & 1023u) - 512);
            sea->cells.push_back(static_cast<int>(c & 1023u) - 512);
        }
        std::sort(sea->draws.begin(), sea->draws.end());
    }
    fclose(f);
    if (!ok) ids.clear();
    return ok;
}

// Reads the level's files into L. False (and L.ok false) when they are not there or do not parse.
#include "stage_near.inl"

// `bare`: only the rooms and the face corners (stage_near.inl).
bool load_level(int number, Level& L, bool bare = false) {
    L.ok = false;
    L.number = number;
    L.corners.clear();
    L.exposed_snow.clear();
    L.weight.clear();
    L.fog.clear();
    L.shaped = L.misted = false;
    L.fog_rooms.clear();
    L.near_rooms.clear();
    L.speck_floors.clear();
    L.fny = 0;
    memset(L.layer_cls, 4, sizeof L.layer_cls);
    memset(L.layer_kind, 0, sizeof L.layer_kind);
    memset(L.layer_grass, 0, sizeof L.layer_grass);
    memset(L.own_grass, 0, sizeof L.own_grass);
    L.grass = false;
    L.has_snow = L.has_sand = false;
    L.snow_layer = L.sand_layer = -1;
    L.tex_ids.clear();
    L.home = {};
    L.distant = {};
    L.sea_draws.clear();
    L.twigs.clear();
    L.sea_cells.clear();
    const char* const file = level_file(number);
    if (!file) return false;
    const bool second = number >= eng::TWO_LEVELS;
    const auto face_class = [second](int id) { return second ? rocktex::class_of_two(id, true) : class_of_texture(id); };
    const auto snow_texture = [second](int id) { return !second && texture_is_snow(id); };
    wchar_t name[32];
    MultiByteToWideChar(CP_UTF8, 0, file, -1, name, 32);
    const std::wstring base = files_of(number) + L"\\DATA\\" + name;
    std::vector<uint8_t> phd, tex;
    if (!read_file(base + (second ? L".TR2" : L".PHD"), phd) || !read_file(base + L".TEX", tex)) {
        log("rock: level %d: %ls.%s / .TEX not readable; no texture classes here", number, base.c_str(), second ? "TR2" : "PHD");
        return false;
    }
    // .TEX (u16s): the count n, then n HD texture ids (1\TEX\<id>.DDS, the layers of the game's texture array in this
    // order; 0 is a real id, in GYM), then the layer of each object texture (0xFFFF none). Every TR1-3 .TEX is laid
    // out so (the table has exactly one entry per object texture of the .PHD). These are the layers of the .PHD's faces,
    // which give the shape. The remastered room meshes, whose pixels take bumps, relief and grass by their layer, have a
    // list of their own in the .TRG, and count its layers from 1. (Until 2026-12-13 the pixels took the .TEX's classes
    // by the .TRG's numbers: Lara's Home had the joints of bricks on a painting, half of Caves the class of another
    // texture. [rock] debug_layers=1 does that again, to compare.)
    const size_t nw = tex.size() / 2;
    std::vector<uint16_t> w(nw);
    memcpy(w.data(), tex.data(), nw * 2);
    const size_t nids = nw ? (static_cast<size_t>(w[0]) < nw ? static_cast<size_t>(w[0]) : nw - 1) : 0;
    const uint16_t* const ids = w.data() + 1;
    const size_t table = 1 + nids;   // where the object textures' layers start
    uint8_t face_cls[256], face_kind[256] = {};   // per .TEX layer
    memset(face_cls, 4, sizeof face_cls);
    for (size_t i = 0; i < nids && i < 256; ++i) {
        face_cls[i] = static_cast<uint8_t>(face_class(ids[i]));
        if (face_cls[i] == 3) face_kind[i] = snow_texture(ids[i]) ? 1 : 2;
    }
    std::vector<uint16_t> hd;
    std::vector<OwnGrass> own;
    size_t nown = 0;
    SeaFound sea;
    std::vector<int> tflat;   // (trg_textures: flats)
    if (const Atmos* at = atmos_of(number)) sea.sea_y = at->sea_y != 0.0f ? static_cast<int>(at->sea_y) : 5120;
    const bool own_list = !bare && cfg_int(L"rock", L"debug_layers", 0) == 0 &&
                          trg_textures(base + L".TRG", hd, own, number == 0 ? &L.home : nullptr, number == 0 ? &sea : nullptr,
                                       number == 0 ? &tflat : nullptr, number == 0 ? &L.distant : nullptr);
    if (own_list) { L.sea_draws = sea.draws; L.twigs = sea.twigs; }
    for (int d = 0; d < doors::kShapes; ++d) L.house[d] = own_list ? sea.house[d] : Level::HouseDraw{};
    if (number == 0) furniture::hallReady().store(L.house[doors::kTable].key != 0);
    if (!own_list) L.home = {};
    if (own_list) {
        L.tex_ids.assign(1, 0xFFFF);   // layer 0: none
        L.tex_ids.insert(L.tex_ids.end(), hd.begin(), hd.end());
        if (L.tex_ids.size() > static_cast<size_t>(kLayers)) L.tex_ids.resize(kLayers);   // (wide::MAX_IDS)
    } else {
        L.tex_ids.assign(ids, ids + (bare ? 0 : nids < 256 ? nids : 256));
        if (!bare) log("rock: level %d: the layers of the .TEX stand in for the .TRG's", number);
    }
    constexpr int plant_ids[] = {kTexHedge,1140,kTexTufts};
    for (int j=0; j<3; ++j) {
        L.snow_plants[j] = -1.f;
        if (number != 0 || !own_list) continue;
        const auto it=std::find(L.tex_ids.begin(), L.tex_ids.end(), plant_ids[j]);
        if (it != L.tex_ids.end()) L.snow_plants[j]=static_cast<float>(it-L.tex_ids.begin());
    }
    int green = 0;
    for (size_t i = own_list ? 1 : 0; i < L.tex_ids.size(); ++i) {
        L.layer_cls[i] = static_cast<uint8_t>(!own_list ? face_class(L.tex_ids[i]) : second ? rocktex::class_of_two(L.tex_ids[i], false) : look_of_texture(L.tex_ids[i]));
        if (L.layer_cls[i] == 3) L.layer_kind[i] = snow_texture(L.tex_ids[i]) ? 1 : 2;
        if (kGrassClass[L.layer_cls[i]] > 0.0f && texture_green(L.tex_ids[i], number)) {
            L.layer_grass[i] = 1;
            L.grass = true;
            ++green;
        }
    }
    if (!bare) log("rock: level %d: %d of %zu textures can grow grass", number, green, L.tex_ids.size() - (own_list ? 1 : 0));
    int floors_on[256] = {};   // floor faces per snow / sand layer
    std::vector<FogRoom> frooms;
    // .PHD: the rooms' vertices and faces
    Rd r{phd.data(), phd.size()};
    if (r.get<uint32_t>() != (second ? 0x2Du : 0x20u)) return false;
    if (second) r.skip(256 * 3 + 256 * 4);                         // the palettes
    const size_t pages = r.get<uint32_t>();
    r.skip(pages * (second ? 65536 + 131072 : 65536));             // (the second game has each page in 16 bits too)
    r.get<uint32_t>();
    const int nrooms = r.get<uint16_t>();
    struct Pt { int x, y, z; uint8_t cls; int8_t n[3]; uint8_t kind, wall; };
    struct FloorFace { int x0, z0, x1, z1, y; };
    std::vector<Pt> pts;
    std::vector<FloorFace> ffaces;
    struct SkyFace { int n; bool up; int x[4], y[4], z[4]; };
    std::vector<SkyFace> sfaces;   // Lara's Home: every face but the walls (the sky map, the road markings)
    for (size_t k = 0; k + 5 < tflat.size(); k += 6) tflat[k] = -1 - tflat[k];   // (the room loop moves them: room -1 - r)
    const auto undrawn = [&](int ri) { return own_list && static_cast<size_t>(ri) < sea.undrawn.size() && sea.undrawn[ri] != 0; };
    int minx = INT_MAX, miny = INT_MAX, minz = INT_MAX, maxx = INT_MIN, maxy = INT_MIN, maxz = INT_MIN;
    for (int ri = 0; ri < nrooms && !r.bad; ++ri) {
        const int rx = r.get<int32_t>(), rz = r.get<int32_t>();
        for (auto& l : L.home.lights) if (l.room == ri) { l.x += rx; l.z += rz; }
        for (size_t k = 0; k + 2 < sea.cells.size(); k += 3)
            if (sea.cells[k] == ri) {
                L.sea_cells.push_back(static_cast<int>(floorf(rx / 1024.0f)) + sea.cells[k + 1]);
                L.sea_cells.push_back(static_cast<int>(floorf(rz / 1024.0f)) + sea.cells[k + 2]);
            }
        for (size_t k = 0; k + 5 < tflat.size(); k += 6)
            if (tflat[k] == -1 - ri) {
                tflat[k] = ri;
                tflat[k + 1] += rx; tflat[k + 3] += rx;
                tflat[k + 2] += rz; tflat[k + 4] += rz;
            }
        for (const OwnGrass& o : own) {
            if (o.room != ri || nown == 8) continue;
            const float lo[4] = {rx + o.lo[0] - 64.0f, o.lo[1] - 64.0f, rz + o.lo[2] - 64.0f, 1.0f};
            const float hi[4] = {rx + o.hi[0] + 64.0f, o.hi[1] + 256.0f, rz + o.hi[2] + 64.0f, 0.0f};
            memcpy(L.own_grass[nown * 2], lo, sizeof lo);
            memcpy(L.own_grass[nown * 2 + 1], hi, sizeof hi);
            ++nown;
            log("rock: level %d: room %d has grass of its own (x %.0f..%.0f, z %.0f..%.0f)", number, ri, lo[0], hi[0],
                lo[2], hi[2]);
        }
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
            r.skip(second ? 6 : 2);                                    // its light; the second game: and how it changes
        }
        for (int kind = 0; kind < 2 && !r.bad; ++kind) {   // quads, then triangles
            const int corners = kind == 0 ? 4 : 3;
            const int nf = r.get<int16_t>();
            for (int f = 0; f < nf && !r.bad; ++f) {
                uint16_t idx[4];
                for (int c = 0; c < corners; ++c) idx[c] = r.get<uint16_t>();
                const int t = r.get<uint16_t>() & 0x0FFF;
                const int layer = table + static_cast<size_t>(t) < nw ? w[table + t] : 0xFFFF;
                const uint8_t cls = layer < 256 ? face_cls[layer] : 4;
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
                const uint8_t fkind = layer < 256 ? face_kind[layer] : 0;
                const bool wall = n8[1] > -64 && n8[1] < 64;
                if (number == 0 && !wall && !bare && !undrawn(ri)) {
                    SkyFace sf{corners, n8[1] < -88, {}, {}, {}};
                    for (int c = 0; c < corners; ++c) {
                        const Pt& q = v[idx[c]];
                        sf.x[c] = q.x; sf.y[c] = q.y; sf.z[c] = q.z;
                    }
                    sfaces.push_back(sf);
                }
                if (fkind && n8[1] < -88) ++floors_on[layer];
                if (n8[1] < -88) {
                    int fx0 = A.x, fx1 = A.x, fz0 = A.z, fz1 = A.z, fys = 0;
                    for (int c = 0; c < corners; ++c) {
                        const Pt& q = v[idx[c]];
                        fx0 = min(fx0, q.x); fx1 = max(fx1, q.x);
                        fz0 = min(fz0, q.z); fz1 = max(fz1, q.z);
                        fys += q.y;
                    }
                    ffaces.push_back({fx0, fz0, fx1, fz1, fys / corners});
                }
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
            s.above = r.get<uint8_t>();
            s.ceil = r.get<int8_t>();
        }
        fr.ambient = r.get<int16_t>();
        if (second) r.skip(4);                                     // (the other light, and what changes between them)
        const int nl = r.get<uint16_t>();
        for (int li = 0; li < nl && !r.bad; ++li) {   // x, y, z, intensity, fade
            FogLight l;
            l.x = r.get<int32_t>();
            l.y = r.get<int32_t>();
            l.z = r.get<int32_t>();
            l.intensity = r.get<int16_t>();   // signed: a negative light darkens
            if (second) r.skip(2);
            l.fade = static_cast<int>(r.get<uint32_t>());
            if (second) r.skip(4);
            fr.lights.push_back(l);
        }
        const size_t things = r.get<uint16_t>();
        r.skip(things * (second ? 20 : 18));                    // static meshes
        r.get<int16_t>();                                       // the alternate room
        fr.flags = r.get<int16_t>();
        if (second) fr.flags = (fr.flags & ~0x100) | (fr.flags & 8 ? 0x100 : 0);   // (open to the sky: Home says it with another bit)
        frooms.push_back(std::move(fr));
    }
    if (r.bad || pts.empty()) {
        log("rock: level %d: %ls: its rooms did not parse; no texture classes here", number, base.c_str());
        return false;
    }
    if (!bare) {
        NearRooms near_by;
        near_rooms(number, near_by);
        // (Lara's Home is as large as the lattice may be: what lies outside is left out)
        const bool grow = number != 0;
        for (const NearCorner& c : near_by.corners) {
            if (!grow && (c.x < minx || c.x > maxx || c.y < miny || c.y > maxy || c.z < minz || c.z > maxz)) continue;
            pts.push_back({c.x, c.y, c.z, c.cls, {c.n[0], c.n[1], c.n[2]}, c.kind, c.wall});
        }
        if (grow && !near_by.corners.empty()) {
            minx = min(minx, near_by.lo[0]); maxx = max(maxx, near_by.hi[0]);
            miny = min(miny, near_by.lo[1]); maxy = max(maxy, near_by.hi[1]);
            minz = min(minz, near_by.lo[2]); maxz = max(maxz, near_by.hi[2]);
        }
        L.near_rooms = std::move(near_by.rooms);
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
    // Lara's Home: the sky map (the topmost face's height at each column's centre) and the road markings (a flat face
    // whose middle lies 1 to 24 units over another floor face)
    L.sky_top.clear();
    L.decal_cells.clear();
    L.sky_nx = L.sky_nz = 0;
    if (!sfaces.empty()) {
        constexpr int T = 128;
        L.sky_nx = (maxx - L.x0) / T + 2;
        L.sky_nz = (maxz - L.z0) / T + 2;
        std::vector<int> top(static_cast<size_t>(L.sky_nx) * L.sky_nz, INT_MAX);
        // the height of triangle a b c of a face at (px, pz), if it covers that point (y grows downward)
        auto tri_at = [](const SkyFace& f, int a, int b, int c, double px, double pz, double& out) {
            const double bx = f.x[b] - f.x[a], bz = f.z[b] - f.z[a], cx = f.x[c] - f.x[a], cz = f.z[c] - f.z[a];
            const double d = bx * cz - cx * bz;
            if (fabs(d) < 1e-6) return false;
            const double qx = px - f.x[a], qz = pz - f.z[a];
            const double u = (qx * cz - cx * qz) / d, w = (bx * qz - qx * bz) / d;
            if (u < -1e-9 || w < -1e-9 || u + w > 1.0 + 1e-9) return false;
            out = f.y[a] + u * (f.y[b] - f.y[a]) + w * (f.y[c] - f.y[a]);
            return true;
        };
        auto face_at = [&](const SkyFace& f, double px, double pz, double& out) {
            return tri_at(f, 0, 1, 2, px, pz, out) || (f.n == 4 && tri_at(f, 0, 2, 3, px, pz, out));
        };
        for (const SkyFace& f : sfaces) {
            int fx0 = f.x[0], fx1 = f.x[0], fz0 = f.z[0], fz1 = f.z[0];
            for (int c = 1; c < f.n; ++c) {
                fx0 = min(fx0, f.x[c]); fx1 = max(fx1, f.x[c]);
                fz0 = min(fz0, f.z[c]); fz1 = max(fz1, f.z[c]);
            }
            const int i0 = max(0, static_cast<int>(ceil((fx0 - L.x0 - T / 2) / static_cast<double>(T))));
            const int i1 = min(L.sky_nx - 1, static_cast<int>(floor((fx1 - L.x0 - T / 2) / static_cast<double>(T))));
            const int k0 = max(0, static_cast<int>(ceil((fz0 - L.z0 - T / 2) / static_cast<double>(T))));
            const int k1 = min(L.sky_nz - 1, static_cast<int>(floor((fz1 - L.z0 - T / 2) / static_cast<double>(T))));
            for (int k = k0; k <= k1; ++k)
                for (int i = i0; i <= i1; ++i) {
                    double y;
                    if (!face_at(f, L.x0 + T * i + T / 2, L.z0 + T * k + T / 2, y)) continue;
                    int& at = top[static_cast<size_t>(k) * L.sky_nx + i];
                    at = min(at, static_cast<int>(floor(y)));
                }
        }
        // The coach house stands in the HD mesh only (laras_home/shire/sights.py): its roof, or it snows on her cars.
        for (int k = 0; k < L.sky_nz; ++k)
            for (int i = 0; i < L.sky_nx; ++i) {
                const float x = (L.x0 + T * i + T / 2) / 1024.0f, z = (L.z0 + T * k + T / 2) / 1024.0f;
                if (z > 48.72f) break;
                if (x > 71.0f && x < 80.0f && z > 44.98f) top[static_cast<size_t>(k) * L.sky_nx + i] = min(top[static_cast<size_t>(k) * L.sky_nx + i], 870);
            }
        L.sky_top.resize(top.size());
        for (size_t i = 0; i < top.size(); ++i)
            L.sky_top[i] = static_cast<uint16_t>(top[i] == INT_MAX ? 0xFFF0 : max(0, min(0xFFE0, top[i] + 32768 + 15)) & 0xFFF0);
        // Under an arch or a porch no snow lies, and beside it less and less. (A wall or a hedge is no roof: there is no
        // floor under its top. Nor is a house: with the floors indoors every front stood three metres in bare gravel.)
        constexpr int kEaves = 7;    // columns of 128: 2 m
        for (const FogRoom& R : frooms) {
            if (R.snx > 128 || !(R.flags & 0x100) || undrawn(static_cast<int>(&R - frooms.data()))) continue;
            for (int sx = 1; sx < R.snx - 1; ++sx)
                for (int sz = 1; sz < R.snz - 1; ++sz) {
                    const FogSector& f = R.sec[static_cast<size_t>(sz) + static_cast<size_t>(sx) * R.snz];
                    if (f.floor == -127 || f.below != 255) continue;
                    constexpr int n = 1024 / T;
                    const int ci = (R.rx + 1024 * sx - L.x0) / T, ck = (R.rz + 1024 * sz - L.z0) / T;
                    if (ci < 0 || ck < 0 || ci + n > L.sky_nx || ck + n > L.sky_nz) continue;
                    for (int k = ck; k < ck + n; ++k)
                        for (int i = ci; i < ci + n; ++i) {
                            const int roof = top[static_cast<size_t>(k) * L.sky_nx + i];
                            if (roof == INT_MAX || roof + 700 > f.floor * 256) continue;
                            const int reach = i == ci || k == ck || i == ci + n - 1 || k == ck + n - 1 ? kEaves : 0;
                            for (int z = max(0, k - reach); z <= min(L.sky_nz - 1, k + reach); ++z)
                                for (int x = max(0, i - reach); x <= min(L.sky_nx - 1, i + reach); ++x) {
                                    const float away = sqrtf(static_cast<float>((x - i) * (x - i) + (z - k) * (z - k))) / kEaves;
                                    const int near_ = static_cast<int>(15.0f * (1.0f - away) + 0.5f);
                                    uint16_t& v = L.sky_top[static_cast<size_t>(z) * L.sky_nx + x];
                                    if (near_ > (v & 15)) v = static_cast<uint16_t>((v & 0xFFF0) | near_);
                                }
                        }
                }
        }
        // the markings: each floor face's middle against the floor faces under it (found by 1024 x 1024 cell)
        const int cnx = (maxx - L.x0) / 1024 + 2, cnz = (maxz - L.z0) / 1024 + 2;
        std::vector<std::vector<uint32_t>> bins(static_cast<size_t>(cnx) * cnz);
        for (size_t fi = 0; fi < sfaces.size(); ++fi) {
            const SkyFace& f = sfaces[fi];
            if (!f.up) continue;
            int fx0 = f.x[0], fx1 = f.x[0], fz0 = f.z[0], fz1 = f.z[0];
            for (int c = 1; c < f.n; ++c) {
                fx0 = min(fx0, f.x[c]); fx1 = max(fx1, f.x[c]);
                fz0 = min(fz0, f.z[c]); fz1 = max(fz1, f.z[c]);
            }
            for (int k = (fz0 - L.z0) / 1024; k <= min(cnz - 1, (fz1 - L.z0) / 1024); ++k)
                for (int i = (fx0 - L.x0) / 1024; i <= min(cnx - 1, (fx1 - L.x0) / 1024); ++i)
                    bins[static_cast<size_t>(k) * cnx + i].push_back(static_cast<uint32_t>(fi));
        }
        int ndecal = 0;
        for (size_t fi = 0; fi < sfaces.size(); ++fi) {
            const SkyFace& f = sfaces[fi];
            if (!f.up) continue;
            double mx = 0, mz = 0, my;
            for (int c = 0; c < f.n; ++c) { mx += f.x[c]; mz += f.z[c]; }
            mx /= f.n; mz /= f.n;
            if (!face_at(f, mx, mz, my)) continue;
            const int bi = static_cast<int>((mx - L.x0) / 1024), bk = static_cast<int>((mz - L.z0) / 1024);
            if (bi < 0 || bk < 0 || bi >= cnx || bk >= cnz) continue;
            bool over = false;
            for (uint32_t gi : bins[static_cast<size_t>(bk) * cnx + bi]) {
                double gy;
                if (gi != fi && face_at(sfaces[gi], mx, mz, gy) && gy - my >= 1.0 && gy - my <= 24.0) { over = true; break; }
            }
            if (!over) continue;
            ++ndecal;
            int fx0 = f.x[0], fx1 = f.x[0], fz0 = f.z[0], fz1 = f.z[0];
            for (int c = 1; c < f.n; ++c) {
                fx0 = min(fx0, f.x[c]); fx1 = max(fx1, f.x[c]);
                fz0 = min(fz0, f.z[c]); fz1 = max(fz1, f.z[c]);
            }
            const int cy = (static_cast<int>(my) - L.y0 + 128) / 256;
            if (cy < 0 || cy >= L.ny) continue;
            for (int cz = (fz0 - L.z0 + 512) / 1024; cz <= (fz1 - L.z0 + 512) / 1024 && cz < L.nz; ++cz)
                for (int cx = (fx0 - L.x0 + 512) / 1024; cx <= (fx1 - L.x0 + 512) / 1024 && cx < L.nx; ++cx)
                    L.decal_cells.push_back(static_cast<uint32_t>(cx + L.nx * (cy + L.ny * cz)));
        }
        // the markings drawn in the HD mesh only: a thin flat triangle 1 to 24 units over the topmost face of the level
        int nhd = 0;
        for (size_t k = 0; k + 5 < tflat.size(); k += 6) {
            if (tflat[k] < 0) continue;
            const int ax = tflat[k + 1], az = tflat[k + 2], bx = tflat[k + 3], bz = tflat[k + 4], y = tflat[k + 5];
            const int i = ((ax + bx) / 2 - L.x0) / T, kk = ((az + bz) / 2 - L.z0) / T;
            if (i < 0 || kk < 0 || i >= L.sky_nx || kk >= L.sky_nz) continue;
            const int at = top[static_cast<size_t>(kk) * L.sky_nx + i];
            if (at == INT_MAX || at - y < 1 || at - y > 24) continue;
            ++nhd;
            const int cy = (y - L.y0 + 128) / 256;
            if (cy < 0 || cy >= L.ny) continue;
            for (int cz = max(0, (az - L.z0 + 512) / 1024); cz <= (bz - L.z0 + 512) / 1024 && cz < L.nz; ++cz)
                for (int cx = max(0, (ax - L.x0 + 512) / 1024); cx <= (bx - L.x0 + 512) / 1024 && cx < L.nx; ++cx)
                    L.decal_cells.push_back(static_cast<uint32_t>(cx + L.nx * (cy + L.ny * cz)));
        }
        int covered = 0;
        for (int v0 : top) covered += v0 != INT_MAX;
        log("rock: level %d: sky map %d x %d (%d columns under a face), %d road markings (%d more in the HD mesh of %zu "
            "thin flat triangles)", number, L.sky_nx, L.sky_nz, covered, ndecal, nhd, tflat.size() / 6);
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
        if (face_kind[i] == 1 && floors_on[i] > best_snow) { best_snow = floors_on[i]; L.snow_layer = i; }
        if (face_kind[i] == 2 && floors_on[i] > best_sand) { best_sand = floors_on[i]; L.sand_layer = i; }
    }
    // the same texture's layer in the room meshes' own list (the shaders read it from there)
    const int snow_id = L.snow_layer >= 0 ? ids[L.snow_layer] : -1, sand_id = L.sand_layer >= 0 ? ids[L.sand_layer] : -1;
    if (own_list) {
        auto hd_layer = [&](int id) {
            const auto at = std::find(hd.begin(), hd.end(), static_cast<uint16_t>(id));
            return id >= 0 && at != hd.end() ? static_cast<int>(at - hd.begin()) + 1 : -1;
        };
        L.snow_layer = hd_layer(snow_id);
        L.sand_layer = hd_layer(sand_id);
    }
    if (best_snow || best_sand)
        log("rock: level %d: the snow layer looks like layer %d (%d floor faces), the sand layer like layer %d (%d)",
            number, L.snow_layer, best_snow, L.sand_layer, best_sand);
    // the layer's colour where it covers other faces: these textures' own average (so a covered face does not stand
    // out next to a snow-textured one)
    L.snow_rgb[0] = 0.815f; L.snow_rgb[1] = 0.823f; L.snow_rgb[2] = 0.83f;
    L.sand_rgb[0] = 0.66f; L.sand_rgb[1] = 0.5f; L.sand_rgb[2] = 0.3f;
    if (snow_id >= 0) texture_average(snow_id, L.snow_rgb, number);
    if (sand_id >= 0) texture_average(sand_id, L.sand_rgb, number);
    if (best_snow || best_sand)
        log("rock: level %d: snow colour %.3f %.3f %.3f, sand %.3f %.3f %.3f", number, L.snow_rgb[0], L.snow_rgb[1],
            L.snow_rgb[2], L.sand_rgb[0], L.sand_rgb[1], L.sand_rgb[2]);
    int per[8] = {};
    for (size_t i = own_list ? 1 : 0; i < L.tex_ids.size(); ++i) ++per[L.layer_cls[i]];
    if (!bare) log("rock: level %d (%s): %zu textures (N%d R%d G%d S%d M%d O%d P%d F%d), %d rooms, %zu face corners (%d off the "
        "grid), lattice %d x %d x %d", number, file, L.tex_ids.size() - (own_list ? 1 : 0), per[0], per[1], per[2], per[3], per[4], per[5],
        per[6], per[7], nrooms, pts.size(), off, L.nx, L.ny, L.nz);
    L.fog_rooms = std::move(frooms);
    L.fog_maxy = maxy;
    L.speck_floors.assign(static_cast<size_t>(L.nx) * L.nz * 4, 1e8f);
    auto add_speck_floor = [&](int ix, int iz, float fy) {
        if (ix < 0 || iz < 0 || ix >= L.nx || iz >= L.nz) return;
        float* sl = &L.speck_floors[(static_cast<size_t>(iz) * L.nx + ix) * 4];
        for (int m = 0; m < 4; ++m) {
            if (sl[m] > 1e7f) { sl[m] = fy; return; }
            if (fabsf(sl[m] - fy) < 160.0f) return;
        }
    };
    for (const FloorFace& ff : ffaces) {
        const int ix0 = max(0, (ff.x0 + 64 - L.x0) / 1024), ix1 = min(L.nx - 1, (ff.x1 - 64 - L.x0) / 1024);
        const int iz0 = max(0, (ff.z0 + 64 - L.z0) / 1024), iz1 = min(L.nz - 1, (ff.z1 - 64 - L.z0) / 1024);
        for (int iz = iz0; iz <= iz1; ++iz)
            for (int ix = ix0; ix <= ix1; ++ix) add_speck_floor(ix, iz, static_cast<float>(ff.y));
    }
    for (const std::vector<FogRoom>* list : {&L.fog_rooms, &L.near_rooms})
      for (const FogRoom& R : *list) {
        if (R.flags & 1) continue;
        for (int sx = 0; sx < R.snx; ++sx)
            for (int sz = 0; sz < R.snz; ++sz) {
                const FogSector& s = R.sec[static_cast<size_t>(sz) + static_cast<size_t>(sx) * R.snz];
                if (s.floor == -127 || s.below != 255 || s.floor <= s.ceil) continue;
                add_speck_floor((R.rx + 1024 * sx - L.x0) / 1024, (R.rz + 1024 * sz - L.z0) / 1024, s.floor * 256.0f);
            }
    }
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
    for (uint32_t i : L.decal_cells)
        if (i < cells) L.snow[static_cast<size_t>(i) * 4 + 2] = 255;
    L.has_snow = L.has_sand = false;
    std::vector<uint16_t> fn(cells, 0), an(cells, 0);
    const bool home = L.number == 0;
    if (home && g_wsnow_marks.load()) {
        for (uint32_t i : L.exposed_snow) L.snow[size_t(i) * 4] = 255;
        L.has_snow = !L.exposed_snow.empty();
    }
    for (const auto& c : L.corners) {
        if (shape[c.cls] < wmin[c.cell]) wmin[c.cell] = shape[c.cls];
        for (int k = 0; k < 3; ++k) sum[c.cell * 3 + k] += c.n[k] / 127.0f;
        uint8_t* s = &L.snow[c.cell * 4];
        if (c.kind && c.n[1] < -88 && !(home && c.kind == 1)) {   // a snow / sand floor (facing up) has a corner here
            s[c.kind - 1] = 255;
            if (c.kind == 1) L.has_snow = true;
            else if (c.kind == 2) L.has_sand = true;
        }
        if (c.wall) s[3] = 255;   // (b is the road markings')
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
    near_edges(L);
    L.shaped = true;
}

// The floor-to-sky test depends on level geometry only. Do it once after
// building the air volume, not each time snow appears or melts.
void cache_snow_cells(Level& L) {
    if (!L.ok || L.number != 0 || L.air.empty() ||
        L.air.size() != static_cast<size_t>(L.nx) * L.fny * L.nz) return;
    auto open_above = [&](uint32_t cell) {
        const int cx = static_cast<int>(cell % L.nx), cy = static_cast<int>((cell / L.nx) % L.ny), cz = static_cast<int>(cell / (static_cast<uint32_t>(L.nx) * L.ny));
        bool out = false;
        for (int k = 0; k < 4; ++k) {
            const int x = cx - (k & 1), z = cz - (k >> 1);
            if (x < 0 || z < 0) continue;
            for (int j = 2 * cy - 1; j >= 2 * cy - 3 && j >= 0; --j) {
                if (j >= L.fny) continue;
                const uint8_t a = L.air[static_cast<size_t>(x) + L.nx * (static_cast<size_t>(j) + static_cast<size_t>(L.fny) * z)];
                if (a == kAirIn) return false;   // a roof over part of it: none (doorsteps, arcades)
                out = out || a == kAirOut;
            }
        }
        return out;
    };
    std::vector<bool> seen(L.snow.size() / 4);
    for (const auto& c : L.corners) {
        if (c.n[1] >= -88 || seen[c.cell]) continue;
        seen[c.cell] = true;
        if (open_above(c.cell)) L.exposed_snow.push_back(c.cell);
    }
    // The corners are the classic mesh's. Where that has no floor (the manor's forecourt), the rooms' own floors say where
    // the ground is; without them the snow on the drive broke off in one line, a block before the gap. Only at the height
    // of the grounds (ten clicks): the ledges of the house and the country keep what they had.
    const std::vector<bool> drawn = seen;
    size_t more = 0;
    for (const FogRoom& R : L.fog_rooms) {
        if (!(R.flags & 0x100) || (R.flags & 1) || R.snx > 128) continue;
        for (int sx = 1; sx < R.snx - 1; ++sx)
            for (int sz = 1; sz < R.snz - 1; ++sz) {
                const FogSector& f = R.sec[static_cast<size_t>(sz) + static_cast<size_t>(sx) * R.snz];
                if (f.floor == -127 || f.below != 255 || f.floor < 8) continue;
                const int x = (R.rx + 1024 * sx - L.x0) / 1024, y = (f.floor * 256 - L.y0) / 256, z = (R.rz + 1024 * sz - L.z0) / 1024;
                if (x < 0 || z < 0 || x + 1 >= L.nx || z + 1 >= L.nz || y < 3 || y + 2 >= L.ny) continue;
                uint32_t at[4];
                bool known = false;
                for (int k = 0; k < 4; ++k) {
                    at[k] = static_cast<uint32_t>(x + (k & 1) + L.nx * (y + L.ny * (z + (k >> 1))));
                    for (int j = -2; j <= 2; ++j) known = known || drawn[at[k] + L.nx * j];
                }
                for (int k = 0; k < 4 && !known; ++k) {
                    if (seen[at[k]]) continue;
                    seen[at[k]] = true;
                    if (open_above(at[k])) { L.exposed_snow.push_back(at[k]); ++more; }
                }
            }
    }
    log("rock: snow can lie on %zu corners, %zu of them on floors the classic mesh does not have", L.exposed_snow.size(), more);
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

GLuint g_snow_lat_tex = 0, g_sky_top_tex = 0, g_flesh_tex = 0;
void upload_snow_lattice(const Level& L) {
    with_texture(kSnowLatUnit, GL_TEXTURE_3D, g_snow_lat_tex, [&] {
        g.TexImage3D(GL_TEXTURE_3D, 0, static_cast<GLint>(GL_RGBA8), L.nx, L.ny, L.nz, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     L.snow.data());
    });
}

void upload_tops(const Level& L);
// The corner normals / weights (unit kLatUnit) and the snow corners (kSnowLatUnit) as 3D textures.
void upload_lattice(const Level& L) {
    if (!L.ok || L.weight.empty()) return;
    with_texture(kLatUnit, GL_TEXTURE_3D, g_lat_tex, [&] {
        g.TexImage3D(GL_TEXTURE_3D, 0, static_cast<GLint>(GL_RGBA8), L.nx, L.ny, L.nz, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     L.weight.data());
    });
    upload_snow_lattice(L);
    upload_tops(L);
}
void upload_tops(const Level& L) {
    with_texture(kSkyTopUnit, GL_TEXTURE_2D, g_sky_top_tex, [&] {   // (a texel of nothing elsewhere: uSkyO.w says)
        static const uint16_t none = 65535;
        const bool have = !L.sky_top.empty();
        g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(0x822A /*GL_R16*/), have ? L.sky_nx : 1, have ? L.sky_nz : 1, 0,
                     GL_RED, static_cast<GLenum>(0x1403 /*GL_UNSIGNED_SHORT*/), have ? static_cast<const void*>(L.sky_top.data()) : &none);
    });
    with_texture(10, GL_TEXTURE_3D, g_flesh_tex, [&] {   // (kFleshUnit)
        static const uint8_t none = 0;                           // (only Atlantis has any: elsewhere one texel says so, for Home's 20 MB)
        const bool any = L.flesh_cells > 0;
        g.TexImage3D(GL_TEXTURE_3D, 0, static_cast<GLint>(GL_R8), any ? L.nx : 1, any ? L.ny : 1, any ? L.nz : 1, 0, GL_RED, GL_UNSIGNED_BYTE,
                     any ? L.flesh.data() : &none);
    });
}

// The country's ways for the blades of grass (kPavedGrass), once for every GYM.LND that is read.
GLuint g_paved_tex = 0;
float g_paved_o[4] = {0, 0, 0, 0};
bool upload_paved() {
    static unsigned serial = 0;
    if (g_level.number != 0 || country::field_serial() == serial) return false;
    serial = country::field_serial();
    const country::Field& f = country::field();
    std::vector<int16_t> t(f.h.size());
    for (size_t i = 0; i < t.size(); ++i) {
        const uint8_t k = f.kind[i];
        const bool way = k == country::Asphalt || k == country::Track || k == country::Path || k == country::Wood;
        t[i] = f.h[i] == country::OWN ? f.h[i] : static_cast<int16_t>((f.h[i] & ~1) | (way ? 1 : 0));
    }
    const int16_t none = 0;
    with_texture(kPavedUnit, GL_TEXTURE_2D, g_paved_tex, [&] {
        g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(0x8233 /*GL_R16I*/), t.empty() ? 1 : f.nz, t.empty() ? 1 : f.nx, 0,
                     static_cast<GLenum>(0x8D94 /*GL_RED_INTEGER*/), static_cast<GLenum>(0x1402 /*GL_SHORT*/), t.empty() ? &none : t.data());
    });
    with_texture(kPavedUnit, GL_TEXTURE_2D, g_paved_tex, [&] {   // whole numbers are not filtered
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_NEAREST));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_NEAREST));
    });
    g_paved_o[0] = f.z0 * 1024.0f;
    g_paved_o[1] = f.x0 * 1024.0f;
    g_paved_o[2] = f.sub / 1024.0f;
    g_paved_o[3] = t.empty() ? 0.0f : 1.0f;
    return true;
}

// What only the card reads, given back: at Home 98 MB of shapes, 156 MB of mist.
void spare_shapes(Level& L) { std::vector<uint8_t>().swap(L.weight); std::vector<uint8_t>().swap(L.flesh); }
void spare_mist(Level& L) { std::vector<uint8_t>().swap(L.fog); }

// ------------------------------------------------------------------------------------------------ relief
// The parallax of masonry and carvings (the pixel shader's rk_relief): a height map of each of the level's masonry and
// carving textures (relief.cpp), made from its .DDS on worker threads when the level loads (about 5 ms a texture),
// then one R8 or RG8 texture array with its mips (unit kReliefUnit). A supplied height and gloss map overrides
// estimation on any layer. In its absence flat surfaces remain flat.
constexpr GLenum GL_TEXTURE_2D_ARRAY_ = 0x8C1A;
struct ReliefSet {
    int level = -1;
    int tried = 0, slices = 0, supplied = 0;
    double ms = 0.0;
    std::vector<std::vector<uint8_t>> mips;   // kReliefSize^2 x slices, then a quarter of that ... down to 1 x 1
    float slice_of[kLayers] = {};             // per layer: its slice + 1 (0: none)
};
std::mutex g_relief_mx;
std::vector<std::shared_ptr<ReliefSet>> g_relief_done;   // made, waiting for the render thread to upload them
std::atomic<int> g_relief_want{-1000};      // the level being made (a newer level stops an older job)
GLuint g_relief_tex = 0;
bool g_relief_ready = false;                // the array holds the current level's maps
float g_layer_relief[kLayers] = {};         // per layer: its relief map's slice + 1 (uLayerTab)
float g_relief = 1.0f;                      // the panel's depth: 0 off .. 2
constexpr float kReliefDepth = 28.0f;       // the deepest groove at 1, units (a block is 1024, Lara about 760 tall)
constexpr float kReliefFar = 5000.0f;       // how far from the camera it reaches, units

// The maps of a level's masonry (M) and carving (O) layers. Any thread; null when `stop` said so, or for no layers.
struct ReliefJob { int layer, id; bool infer; };
std::vector<ReliefJob> relief_todo(const Level& L) {
    std::vector<ReliefJob> todo;
    for (size_t i = 1; i < L.tex_ids.size() && i < kLayers; ++i)
        todo.push_back({static_cast<int>(i), L.tex_ids[i], L.layer_cls[i] == 4 || L.layer_cls[i] == 5});
    return todo;
}
std::shared_ptr<ReliefSet> relief_make(const std::vector<ReliefJob>& todo, int level, const std::wstring& dir,
                                       const std::function<bool()>& stop, unsigned threads) {
        if (todo.empty()) return nullptr;
        LARGE_INTEGER fq, t0, t1;
        QueryPerformanceFrequency(&fq);
        QueryPerformanceCounter(&t0);
        constexpr size_t S2 = static_cast<size_t>(kReliefSize) * kReliefSize;
        std::vector<std::vector<uint8_t>> maps(todo.size());
        std::atomic<int> supplied{0};
        std::atomic<size_t> next{0};
        auto work = [&] {
            for (size_t j; (j = next++) < todo.size();) {
                if (stop()) return;
                if (relief_material(dir.c_str(), todo[j].id, &maps[j])) {
                    ++supplied;
                    continue;
                }
                if (!todo[j].infer) continue;
                float grooves = 0.0f;
                std::vector<uint8_t> hm;
                // (under 2.5 % grooves: a plain texture; over 40 %: dark all over, the joints not found)
                if (relief_load(dir.c_str(), todo[j].id, &hm, &grooves) && grooves >= 0.025f && grooves <= 0.4f)
                    maps[j].swap(hm);
            }
        };
        std::atomic<bool> all{true};
        const auto hand = [&] { if (!shortage::spare(shortage::Relief, work)) { all = false; next = todo.size(); } };
        unsigned n = std::thread::hardware_concurrency();
        n = n > 2 ? (n - 1 < threads ? n - 1 : threads) : 1;
        std::vector<std::thread> pool;
        shortage::spare(shortage::Relief, [&] { pool.reserve(n); for (unsigned i = 1; i < n; ++i) pool.emplace_back(hand); });
        hand();
        for (auto& t : pool) t.join();
        if (!all || stop()) return nullptr;
        auto set = std::make_shared<ReliefSet>();
        set->level = level;
        set->tried = static_cast<int>(todo.size());
        for (size_t j = 0; j < todo.size(); ++j)
            if (!maps[j].empty()) set->slice_of[todo[j].layer] = static_cast<float>(++set->slices);
        if (set->slices) {
            std::vector<uint8_t> top;
            set->supplied = supplied.load();
            const size_t channels = set->supplied ? 2 : 1;
            top.reserve(S2 * set->slices * channels);
            for (auto& m : maps) {
                if (channels == 2 && m.size() == S2) {   // inferred maps have no gloss
                    const size_t base = top.size();
                    top.resize(base + S2 * 2);
                    for (size_t i = 0; i < S2; ++i) top[base + i * 2] = m[i];
                } else {
                    top.insert(top.end(), m.begin(), m.end());
                }
                std::vector<uint8_t>().swap(m);
            }
            set->mips.push_back(std::move(top));
            for (int w = kReliefSize / 2; w >= 1; w /= 2) {   // each texel the average of 2 x 2 of the one above
                const std::vector<uint8_t>& up = set->mips.back();
                const size_t uw = static_cast<size_t>(w) * 2;
                std::vector<uint8_t> m(static_cast<size_t>(w) * w * set->slices * channels);
                for (int sl = 0; sl < set->slices; ++sl)
                    for (int y = 0; y < w; ++y)
                        for (int x = 0; x < w; ++x) {
                            const size_t dst = (static_cast<size_t>(w) * (w * sl + y) + x) * channels;
                            const size_t src = (uw * (uw * sl + 2 * y) + 2 * x) * channels;
                            for (size_t c = 0; c < channels; ++c) {
                                const uint8_t* u = &up[src + c];
                                const size_t row = uw * channels;
                                m[dst + c] = static_cast<uint8_t>((u[0] + u[channels] + u[row] + u[row + channels] + 2) / 4);
                            }
                        }
                set->mips.push_back(std::move(m));
            }
        }
        QueryPerformanceCounter(&t1);
        set->ms = 1000.0 * (t1.QuadPart - t0.QuadPart) / fq.QuadPart;
        return set;
}
// Render thread, when a level loads: its maps are made in the background.
void relief_start(const Level& L) {
    g_relief_ready = false;
    memset(g_layer_relief, 0, sizeof g_layer_relief);
    g_relief_want = L.number;
    if (!L.ok) return;
    shortage::spare(shortage::Relief, [&] {
        std::thread([todo = relief_todo(L), level = L.number, dir = files_of(L.number)] {
            shortage::spare(shortage::Relief, [&] {
                const auto set = relief_make(todo, level, dir, [level] { return g_relief_want != level; }, 4);
                if (!set) return;
                std::lock_guard<std::mutex> lock(g_relief_mx);
                g_relief_done.push_back(set);
            });
        }).detach();
    });
}
// Render thread, every frame: the maps, once made, into a texture array of their own, some megabytes a picture (Home's 40 MB at
// once held one picture up for 149 ms). When it is whole it takes the place of the level's old one.
constexpr size_t kPortion = 8u << 20;       // bytes to the card in one picture while she plays
struct ReliefUp {
    std::shared_ptr<ReliefSet> set;
    GLuint tex = 0;
    size_t mip = 0;
    int slice = 0;
};
ReliefUp g_relief_up;
void look_relief(const std::shared_ptr<ReliefSet>& s, GLuint tex);     // stage_looks.inl
void relief_take(const std::shared_ptr<ReliefSet>& s, GLuint tex) {    // into the statics' level
    if (g_relief_tex) wide::delete_textures(1, &g_relief_tex);
    g_relief_tex = tex;
    memcpy(g_layer_relief, s->slice_of, sizeof g_layer_relief);
    g_relief_ready = true;
    ++g_params_gen;
}
void relief_bind() {
    GLint active = 0;
    g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
    g.ActiveTexture(GL_TEXTURE0 + kReliefUnit);
    g.BindTexture(GL_TEXTURE_2D_ARRAY_, g_relief_tex);
    g.ActiveTexture(static_cast<GLenum>(active));
}
void relief_poll() {
    ReliefUp& u = g_relief_up;
    if (!u.set) {
        {
            std::lock_guard<std::mutex> lock(g_relief_mx);
            if (g_relief_done.empty()) return;
            u.set.swap(g_relief_done.front());
            g_relief_done.erase(g_relief_done.begin());
        }
        u.tex = 0, u.mip = 0, u.slice = 0;
        log("rock: level %d: relief maps for %d of %d layers (%d supplied, %.0f ms)", u.set->level, u.set->slices, u.set->tried, u.set->supplied, u.set->ms);
        GLint units = 0, combined = 0;
        g.GetIntegerv(0x8872 /*GL_MAX_TEXTURE_IMAGE_UNITS*/, &units);
        g.GetIntegerv(0x8B4D /*GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS*/, &combined);
        if (units <= kReliefUnit || combined <= kReliefUnit) {
            log("rock: no relief here (texture units %d / %d)", units, combined);
            u.set.reset();
            return;
        }
        if (!u.set->slices) {
            u.set.reset();
            return;
        }
        with_texture(kReliefUnit, GL_TEXTURE_2D_ARRAY_, u.tex, [&] {
            for (size_t m = 0; m < u.set->mips.size(); ++m) {
                const GLsizei w = kReliefSize >> m;
                g.TexImage3D(GL_TEXTURE_2D_ARRAY_, static_cast<GLint>(m), static_cast<GLint>(u.set->supplied ? GL_RG8 : GL_R8),
                             w, w, u.set->slices, 0, u.set->supplied ? GL_RG : GL_RED, GL_UNSIGNED_BYTE, nullptr);
            }
        });
        with_texture(kReliefUnit, GL_TEXTURE_2D_ARRAY_, u.tex, [&] {   // the textures tile
            g.TexParameteri(GL_TEXTURE_2D_ARRAY_, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_REPEAT));
            g.TexParameteri(GL_TEXTURE_2D_ARRAY_, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_REPEAT));
            g.TexParameteri(GL_TEXTURE_2D_ARRAY_, GL_TEXTURE_MIN_FILTER, 0x2703 /*GL_LINEAR_MIPMAP_LINEAR*/);
            g.TexParameteri(GL_TEXTURE_2D_ARRAY_, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_LINEAR));
            g.TexParameteri(GL_TEXTURE_2D_ARRAY_, 0x813D /*GL_TEXTURE_MAX_LEVEL*/, static_cast<GLint>(u.set->mips.size()) - 1);
        });
        relief_bind();
        return;
    }
    const size_t channels = u.set->supplied ? 2 : 1;
    with_texture(kReliefUnit, GL_TEXTURE_2D_ARRAY_, u.tex, [&] {
        for (size_t left = kPortion; left && u.mip < u.set->mips.size();) {
            const GLsizei w = kReliefSize >> u.mip;
            const size_t one = static_cast<size_t>(w) * w * channels;
            const int n = static_cast<int>((std::min)(static_cast<size_t>(u.set->slices - u.slice), (std::max)(size_t(1), left / one)));
            g.TexSubImage3D(GL_TEXTURE_2D_ARRAY_, static_cast<GLint>(u.mip), 0, 0, u.slice, w, w, n, channels == 2 ? GL_RG : GL_RED,
                            GL_UNSIGNED_BYTE, u.set->mips[u.mip].data() + one * u.slice);
            left -= (std::min)(left, one * n);
            u.slice += n;
            if (u.slice >= u.set->slices) u.slice = 0, ++u.mip;
        }
    });
    if (u.mip >= u.set->mips.size()) {
        if (u.set->level == g_level.number) relief_take(u.set, u.tex);
        else look_relief(u.set, u.tex);                    // (a stage beside, or one she has left since)
        u.set.reset();
    }
    relief_bind();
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
GLuint g_fog_tex = 0, g_fog_noise_tex = 0, g_speck_floor_tex = 0, g_fog_air_tex = 0;
bool g_fog_air = false;   // the rooms' air is on its unit (the shafts stop at the rock)
void upload_specks(const Level& L);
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
        // its mip levels down to one texel, each the average of 2 x 2 x 2 of the one above: the air's cells take the
        // noise averaged over the stretch of air they stand for (rk_noise_lod)
        std::vector<std::vector<uint8_t>> mips(1, nz);
        for (int s = N / 2; s >= 1; s /= 2) {
            const std::vector<uint8_t>& up = mips.back();
            const int u = s * 2;
            std::vector<uint8_t> m(static_cast<size_t>(s) * s * s);
            for (int z = 0; z < s; ++z)
                for (int y = 0; y < s; ++y)
                    for (int x = 0; x < s; ++x) {
                        int sum = 0;
                        for (int k = 0; k < 8; ++k)
                            sum += up[static_cast<size_t>(2 * x + (k & 1)) +
                                      u * (static_cast<size_t>(2 * y + ((k >> 1) & 1)) + static_cast<size_t>(u) * (2 * z + (k >> 2)))];
                        m[static_cast<size_t>(x) + s * (static_cast<size_t>(y) + static_cast<size_t>(s) * z)] =
                            static_cast<uint8_t>((sum + 4) / 8);
                    }
            mips.push_back(std::move(m));
        }
        with_texture(kFogNoiseUnit, GL_TEXTURE_3D, g_fog_noise_tex, [&] {
            for (size_t l = 0; l < mips.size(); ++l) {
                const GLsizei s = N >> l;
                g.TexImage3D(GL_TEXTURE_3D, static_cast<GLint>(l), static_cast<GLint>(GL_R8), s, s, s, 0, GL_RED, GL_UNSIGNED_BYTE,
                             mips[l].data());
            }
        });
        with_texture(kFogNoiseUnit, GL_TEXTURE_3D, g_fog_noise_tex, [&] {   // it tiles
            g.TexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_REPEAT));
            g.TexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_REPEAT));
            g.TexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, static_cast<GLint>(GL_REPEAT));
            g.TexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, 0x2703 /*GL_LINEAR_MIPMAP_LINEAR*/);
        });
    }
    g_fog_air = false;
    if (!L.ok || L.fog.empty()) return;
    with_texture(kFogUnit, GL_TEXTURE_3D, g_fog_tex, [&] {
        g.TexImage3D(GL_TEXTURE_3D, 0, static_cast<GLint>(GL_RGBA8), L.nx, L.fny, L.nz, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     L.fog.data());
    });
    GLint combined = 0;
    g.GetIntegerv(0x8B4D /*GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS*/, &combined);
    if (L.air.size() == static_cast<size_t>(L.nx) * L.fny * L.nz && combined > kFogAirUnit) {
        with_texture(kFogAirUnit, GL_TEXTURE_3D, g_fog_air_tex, [&] {   // (read texel by texel: texelFetch)
            g.TexImage3D(GL_TEXTURE_3D, 0, static_cast<GLint>(GL_R8), L.nx, L.fny, L.nz, 0, GL_RED, GL_UNSIGNED_BYTE,
                         L.air.data());
        });
        g_fog_air = true;
    }
    upload_specks(L);
}
void upload_specks(const Level& L) {
    if (!L.speck_floors.empty()) {
        with_texture(18 /*kPostUnit*/, GL_TEXTURE_2D, g_speck_floor_tex, [&] {
            g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(0x8814 /*GL_RGBA32F*/), L.nx, L.nz, 0, GL_RGBA, GL_FLOAT,
                         L.speck_floors.data());
        });
        with_texture(18 /*kPostUnit*/, GL_TEXTURE_2D, g_speck_floor_tex, [&] {
            g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_NEAREST));
            g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_NEAREST));
        });
    }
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
unsigned long long g_look_epoch = 0;    // counts the changes of stage within the frames: what is set once a frame is set again
float g_def_uniform[4] = {0, 0, kDefCell, 0};   // what the shaders get: corner x, z; units per texel; texels across
float g_refill_acc = 0.0f;

// The level's snow marks (a copy for the game thread, under g_def_mx): where Lara wades and where items sink.
struct Ground {
    int level = -1000;
    int x0 = 0, y0 = 0, z0 = 0, nx = 0, ny = 0, nz = 0;
    bool has_snow = false, has_sand = false;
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

// The map lies in the places of the first stage of her chain (stages.h, to_base): when she walks from one stage into
// the next it stays as it is. Everything here says where in the places of g_def_level, the level she is in.
struct MapWay { int level = -1000; stages::Way to, from; } g_map_way;
const MapWay& map_way() {
    if (g_map_way.level != g_def_level) {
        g_map_way.level = g_def_level;
        g_map_way.to = stages::to_base(g_def_level);
        g_map_way.from = stages::inverse(g_map_way.to);
    }
    return g_map_way;
}
void by_way(const stages::Way& w, float& x, float& z) {
    for (int i = 0; i < w.k; ++i) {
        const float x0 = x;
        x = z;
        z = 1024.0f - x0;
    }
    x += w.x;
    z += w.z;
}
// uSnowO for the level that is drawn.
void map_uniform(int level, float* u) {
    const stages::Way w = stages::to_base(level);
    float x = 0.0f, z = 0.0f;
    by_way(w, x, z);
    u[0] = g_def_uniform[0] - x;
    u[1] = g_def_uniform[1] - z;
    u[2] = g_def_uniform[2];
    u[3] = g_def_uniform[3] < 1.0f ? 0.0f : g_def_uniform[3] + 8192.0f * w.k;
}

// A stamp presses down what was there (old piles included); its own pile rises around it, but hardly inside a hollow.
void put(uint8_t* t, float press, float rim, uint8_t yaw8, uint8_t sole) {
    rim *= 1.0f - 0.8f * t[0] / 255.0f;
    const float kept = t[1] * (1.0f - press), r = rim * 255.0f;
    t[1] = static_cast<uint8_t>(min(255.0f, max(kept, r)));
    const float p = press * 255.0f;
    if (p > t[0] + 0.5f) {
        t[0] = static_cast<uint8_t>(min(255.0f, p));
        t[2] = static_cast<uint8_t>(yaw8 + 64 * g_map_way.to.k);
        t[3] = sole;
    }
}

// Runs f(texel pointer, world x, world z) over the texels within `reach` of (x, z), and marks them changed.
template <typename F>
void each_texel(float x, float z, float reach, F f) {
    const MapWay& way = map_way();
    by_way(way.to, x, z);
    const int r = static_cast<int>(reach / kDefCell) + 2;
    const int cx = static_cast<int>(floorf((x - g_def_ox) / kDefCell)), cz = static_cast<int>(floorf((z - g_def_oz) / kDefCell));
    if (cx + r < 0 || cz + r < 0 || cx - r >= kDefN || cz - r >= kDefN) return;
    for (int tz = max(0, cz - r); tz <= min(kDefN - 1, cz + r); ++tz)
        for (int tx = max(0, cx - r); tx <= min(kDefN - 1, cx + r); ++tx) {
            float wx = g_def_ox + (tx + 0.5f) * kDefCell, wz = g_def_oz + (tz + 0.5f) * kDefCell;
            by_way(way.from, wx, wz);
            f(&g_def[(static_cast<size_t>(tz) * kDefN + tx) * 4], wx, wz);
        }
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

// Deep snow, between her legs: pushed down too, a little less than around them (a low saddle: she stands in one hole,
// not in two with a block of snow standing between them, flat-topped, which read as a slab under her)
void stamp_saddle(const Leg& a, const Leg& b) {
    const float R = kLegR * snow_size() * 0.8f, rg = g_snow.ragged;
    const float d = hypotf(b.ax - a.ax, b.az - a.az);
    if (d < 1.0f || d > 240.0f) return;
    each_texel((a.ax + b.ax) * 0.5f, (a.az + b.az) * 0.5f, d * 0.5f + R + 50.0f, [&](uint8_t* t, float px, float pz) {
        float sd = seg_dist(px, pz, a.ax, a.az, b.ax, b.az) - R;
        sd += rg * (9.0f * vnoise(px / 40.0f, pz / 40.0f, 21) + 4.0f * vnoise(px / 13.0f, pz / 13.0f, 23));
        if (sd > 40.0f) return;
        put(t, 0.8f * g_snow.wade * (sd < -12.0f ? 1.0f : smooth01((16.0f - sd) / 28.0f)), 0.0f, 0, 0);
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
// (x, z in the map's own places)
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
            float sx = s.x, sz = s.z;
            by_way(map_way().to, sx, sz);
            const bool was_in = !fresh && sx >= oox && sx < oox + span && sz >= ooz && sz < ooz + span;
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
    if (obj == tr1::O_PICKUP1 || obj == tr1::O_PICKUP2 || (obj >= tr1::O_PUZZLE1 && obj < tr1::O_PUZZLE1 + 4) || (obj >= tr1::O_KEY1 && obj < tr1::O_KEY1 + 4)) return true;
    if (eng::two()) return obj >= ::tr2::O_PISTOLS && obj <= ::tr2::O_FLARES;
    switch (obj) {
        case ::tr1::O_PISTOLS: case ::tr1::O_SHOTGUN: case ::tr1::O_MAGNUMS: case ::tr1::O_UZIS: case ::tr1::O_SG_AMMO:
        case ::tr1::O_MAG_AMMO: case ::tr1::O_UZI_AMMO: case ::tr1::O_MEDI: case ::tr1::O_BIGMEDI: case ::tr1::O_LEADBAR:
            return true;
        default:
            return obj >= ::tr1::O_SCION1 && obj <= ::tr1::O_SCION4;
    }
}
int scan_things(Thing* out, int max_n) {
    if (eng::three()) return 0;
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
                else if (!eng::two() && obj >= 6 && obj <= 34 && *reinterpret_cast<const int16_t*>(it + tr1::ITEM_HITPOINTS) > 0 &&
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
    if (!rock_mod.on || !g_base || (sdepth() <= 0.0f && g_snow.sand <= 0.0f)) return;
    const int level = level_number_now();
    {
        std::lock_guard<std::mutex> lock(g_def_mx);
        if (g_ground.level == level && !g_ground.has_snow && !g_ground.has_sand) return;
    }
    LaraNow l = lara_now();
    if (!l.ok) return;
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
    float hx = static_cast<float>(l.x), hz = static_cast<float>(l.z);
    by_way(map_way().to, hx, hz);
    if (g_def_ox == INT_MIN || fabsf(hx - (g_def_ox + half)) > half * 0.5f || fabsf(hz - (g_def_oz + half)) > half * 0.5f)
        def_recentre(hx, hz);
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
    if (!l.air && kind == 1 && g_snow.wade > 0.0f && sdepth() > 0.0f) {
        if (l.legs) {   // a hole for each leg
            const float top = static_cast<float>(l.y) - sdepth();
            Leg legs[2];
            for (int s = 0; s < 2; ++s) {
                const Leg now = legs[s] = leg_in_snow(l.knee[s], l.ankle[s], top);
                const bool cont = leg_was_ok && leg_was[s].in && hypotf(now.ax - leg_was[s].ax, now.az - leg_was[s].az) < 200.0f;
                if (now.in) stamp_leg(cont ? leg_was[s] : now, now, yaw, speed, landed);
                leg_was[s] = now;
            }
            if (legs[0].in && legs[1].in) stamp_saddle(legs[0], legs[1]);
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
        float tx = static_cast<float>(t.x), tz = static_cast<float>(t.z);
        by_way(map_way().to, tx, tz);
        if (fabsf(tx - (g_def_ox + half)) > half || fabsf(tz - (g_def_oz + half)) > half) continue;
        const int k = ground_kind(t.x, t.y, t.z);
        if (!k) continue;
        if (t.what == 1 && (ticks & 3) == 0)
            stamp_bowl(static_cast<float>(t.x), static_cast<float>(t.z), k == 1 ? sdepth() : g_snow.sand);
        else if (t.what == 2 && k == 1 && g_snow.wade > 0.0f && sdepth() > 0.0f)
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
        if (eng::three()) return -1;                  // no third graphics profile
        return tr1::level();                           // (Tomb Raider II's from eng::TWO_LEVELS on)
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

// ------------------------------------------------------------------------------------------------ measuring
// [rock] profile=1: where the frame's time goes, every 2 s in trr.log. On the card: a GL timestamp before and after
// every draw (read 4 frames later, never waited for), summed by what drew: the game's own programs, our rock rooms,
// the grass and specks passes, the air on everything else (Lara, creatures, items, effects), the water's surface (its
// scene copy too). On the processor: the time spent in this mod's hooks, compiling, and the level's uploads. And the
// frames: how many took over 25 ms, the longest. Always (profile or not): a frame of over 60 ms in a level is logged
// with what this mod did in it.
enum { GP_GAME, GP_ROOM, GP_GRASS, GP_SPECKS, GP_AIR, GP_WATER, GP_FROX, GP_POST, GP_N };
const char* const kGpName[GP_N] = {"game's own", "rock rooms", "grass", "specks", "air on things", "water surface",
                                   "air volume", "picture finish"};
enum { CP_HOOKS, CP_COMPILE, CP_LEVEL, CP_WAVES, CP_N };
const char* const kCpName[CP_N] = {"in the hooks", "compiling", "level uploads", "waves"};
constexpr GLenum GL_TIMESTAMP_ = 0x8E28, GL_QUERY_RESULT_ = 0x8866, GL_QUERY_RESULT_AVAILABLE_ = 0x8867;
struct Profile {
    bool on = false;
    std::vector<GLuint> q[4];      // per frame slot: two timestamps per draw
    std::vector<uint8_t> cat[4];   // what drew
    size_t n[4] = {};
    int slot = 0;
    double gpu[GP_N] = {};
    unsigned draws[GP_N] = {};
    unsigned gpu_frames = 0, frames = 0, slow = 0;
    double frame_sum = 0, frame_max = 0;
    double cpu[CP_N] = {};          // over the window
    double cpu_frame[CP_N] = {};    // this frame (the slow-frame line)
    ULONGLONG t0 = 0, cut_asked = 0;
};
Governor g_governor;            // what gives way when the card cannot keep up with the monitor
bool g_govern = true;            // [rock] governor=0: nothing does
bool g_city_whole = false;       // [city] one_program=1: Kingsmere as it was drawn before, the long way
Profile g_pf;
card::Clock g_clock;            // pass by pass, the city's with them
bool gp_ok() { return g_pf.on && g.QueryCounter && g.GenQueries; }
void gp_mark(int cat) {
    if (!gp_ok()) return;
    const int s = g_pf.slot;
    std::vector<GLuint>& q = g_pf.q[s];
    if (q.size() < (g_pf.n[s] + 1) * 2) {
        const size_t old = q.size();
        g_pf.cat[s].resize((old + 256) / 2);
        q.resize(old + 256);
        g.GenQueries(256, &q[old]);
    }
    g.QueryCounter(q[g_pf.n[s] * 2], GL_TIMESTAMP_);
    g_pf.cat[s][g_pf.n[s]] = static_cast<uint8_t>(cat);
}
void gp_done() {
    if (!gp_ok()) return;
    const int s = g_pf.slot;
    g.QueryCounter(g_pf.q[s][g_pf.n[s] * 2 + 1], GL_TIMESTAMP_);
    ++g_pf.n[s];
}
// processor time of a part of this mod (QueryPerformanceCounter), into the frame's and the window's sums
struct CpuSpan {
    int c;
    LARGE_INTEGER t0;
    explicit CpuSpan(int cat) : c(cat) { QueryPerformanceCounter(&t0); }
    ~CpuSpan() {
        LARGE_INTEGER t1;
        static LARGE_INTEGER fq = {};
        if (!fq.QuadPart) QueryPerformanceFrequency(&fq);
        QueryPerformanceCounter(&t1);
        const double ms = 1000.0 * (t1.QuadPart - t0.QuadPart) / fq.QuadPart;
        g_pf.cpu_frame[c] += ms;
        g_pf.cpu[c] += ms;
    }
};

// Render thread, when a room program is about to be swapped in: a new level loads its data; changed weights upload.
unsigned g_land_level = 0;
bool look_change(int level);
void looks_tick();
void level_tick() {
    const int n = g_base ? level_number_now() : -1;
    if (n != g_level.number && look_change(n)) {
        stable::home_hd().finish(false,false);
    } else if (n != g_level.number) {
        stable::home_hd().finish(false,false);
        static unsigned lands = 0;
        mem_note("before a level");
        shortage::anew(1u << shortage::Country);             // (the engine has asked for her floor before the first picture)
        g_land_level = ++lands;
        shortage::open(shortage::Shapes, n == 0 ? 850 : 150, [&] {
            load_level(n, g_level);
            mem_note("rooms and faces read");
            relief_start(g_level);
            g_wsnow_marks = false;
            weigh_corners(g_level);
            upload_lattice(g_level);
            build_fog_volume(g_level);
            cache_snow_cells(g_level);
            upload_fog(g_level);
            mem_note("shapes and mist made and on the card");
            spare_shapes(g_level);
            spare_mist(g_level);
            return true;
        }, [&] { g_level = Level(); });
        if (shortage::out(shortage::Shapes)) {                              // the game's own picture, plain; not asked for again every frame
            g_level.ok = false;
            g_level.number = n;
        }
        mem_note("ours of them given back");
        samplers_tune();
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
        g_ground.has_snow = g_level.has_snow;
        g_ground.has_sand = g_level.has_sand;
        if (g_level.ok && (g_level.has_snow || g_level.has_sand)) g_ground.m = g_level.snow;
        else g_ground.m.clear();
    } else if (g_weights_dirty.exchange(false)) {
        weigh_corners(g_level);
        upload_lattice(g_level);
        spare_shapes(g_level);
        ++g_params_gen;
        std::lock_guard<std::mutex> lock(g_def_mx);
        g_ground.has_snow = g_level.has_snow;
        g_ground.has_sand = g_level.has_sand;
        if (g_level.ok && (g_level.has_snow || g_level.has_sand)) g_ground.m = g_level.snow;
        else g_ground.m.clear();
    }
    if (upload_paved()) ++g_params_gen;
    relief_poll();
    looks_tick();
    if ((g_level.has_snow && sdepth() > 0.0f) || (g_level.has_sand && g_snow.sand > 0.0f) ||
        weather::snow_cover() > 0.03f)   // snow that fell with the weather keeps its tracks in the same map
        upload_prints();
    upload_water();
    CpuSpan wv(CP_WAVES);
    wave_frame();
}

// The viewport's height as the game set it last (its glViewport; 0: not seen, then GL is asked now and then).
int g_vp_h = 0;
int viewport_h();

// The tessellation's uRock3: x the shortest piece (units), y the piece's length on the screen (pixels x 2 / the
// viewport's height; the shaders divide by the projection's scale), z the most pieces per edge, w the view.
void set_view(Prog& s) {
    const Tier& t = kTier[tier_now()];
    const int h = viewport_h();
    const float give = (std::max)(g_dyn_tess, kLongerPieces[g_governor.step]);
    const float sc = give < 1.0f ? 1.0f : (give > 2.5f ? 2.5f : give);
    const float k = (t.px * sc) * 2.0f / static_cast<float>(h > 64 ? h : 1080);
    if (s.rock[2] < 0 || (k == s.view_k && s.params_gen == g_params_gen)) return;
    s.view_k = k;
    float tmax = t.max_level < g_set.tess_max ? t.max_level : g_set.tess_max;
    if (sc > 1.01f) {
        tmax = floorf(tmax / sc);
        if (tmax < 4.0f) tmax = 4.0f;
    }
    const float r3[4] = {t.min_seg * sc, k, tmax, static_cast<float>(g_view)};
    g.ProgramUniform4fv(s.q, s.rock[2], 1, r3);
}

void set_params(Prog& s) {
    const unsigned gen = g_params_gen;
    set_view(s);
    if (s.params_gen == gen) return;
    s.params_gen = gen;
    const Look& k = g_look[g_preset];
    const float r1[4] = {k.amp, k.vamp, k.flat_amp, 1.0f};
    const float r2[4] = {k.detail, k.cracks, k.relief, k.tint};
    const float sh[4] = {k.strata, k.ridge, k.warp, 0.0f};
    // how far the shape, the snow and the breathing walls can move a point: the culling's margin
    const float amp = (k.amp > k.flat_amp ? k.amp : k.flat_amp) + k.vamp;
    const float sn_d = g_level.has_snow ? sdepth() : 0.0f;
    const float sa_d = g_level.has_sand ? g_snow.sand : 0.0f;
    const float snow = sn_d > sa_d ? sn_d : sa_d;
    const float r4[4] = {amp * 0.75f * 3.0f + snow * 1.6f + 80.0f, 0.0f, g_sharpen * 0.4f, g_fine};
    if (s.rock[0] >= 0) g.ProgramUniform4fv(s.q, s.rock[0], 1, r1);
    if (s.rock[1] >= 0) g.ProgramUniform4fv(s.q, s.rock[1], 1, r2);
    if (s.rock[3] >= 0) g.ProgramUniform4fv(s.q, s.rock[3], 1, sh);
    if (s.rock[17] >= 0) g.ProgramUniform4fv(s.q, s.rock[17], 1, r4);
    if (s.rock[4] >= 0) {   // uLayerTab (kLayerTab)
        uint32_t tab[kLayers / 2] = {};
        for (int i = 0; i < kLayers; ++i) {
            const int rs = static_cast<int>(g_layer_relief[i] + 0.5f);
            const uint32_t v = (g_level.layer_cls[i] & 7u) | (g_level.layer_grass[i] ? 8u : 0u) |
                               static_cast<uint32_t>(rs < 0 ? 0 : rs > wide::MAX_LAYER ? wide::MAX_LAYER : rs) << 4;
            tab[i >> 1] |= v << ((i & 1) * 16);
        }
        // Bit 15 is spare above the 11-bit relief slice. Only these layers
        // need to inspect the night pairs in the fragment shader.
        auto mark = [&](int l) {
            if (l > 0 && l < kLayers) tab[l >> 1] |= 32768u << ((l & 1) * 16);
        };
        mark(g_level.home.bulbs);
        for (const auto& row : g_level.home.pairs) {
            mark(static_cast<int>(row[0]));
            mark(static_cast<int>(row[2]));
        }
        g.ProgramUniform4uiv(s.q, s.rock[4], kLayers / 8, tab);
    }
    if (s.rock[24] >= 0) g.ProgramUniform4fv(s.q, s.rock[24], 16, g_level.own_grass[0]);
    const GLint pu = kPavedUnit;
    const float po[4] = {g_paved_o[0], g_paved_o[1], g_paved_o[2], g_level.number == 0 ? g_paved_o[3] : 0.0f};
    if (s.rock[27] >= 0) g.ProgramUniform1iv(s.q, s.rock[27], 1, &pu);
    if (s.rock[28] >= 0) g.ProgramUniform4fv(s.q, s.rock[28], 1, po);
    const bool wsn = g_wsnow_marks.load();
    if (s.rock[18] >= 0) {
        const auto* a = g_level.snow_plants;
        const float plants[4] = {a[0],a[1],a[2],wsn && g_level.number == 0 ? 1.f : 0.f};
        g.ProgramUniform4fv(s.q, s.rock[18], 1, plants);
    }
    const float sc[4] = {wsn ? 0.80f : g_level.snow_rgb[0], wsn ? 0.82f : g_level.snow_rgb[1], wsn ? 0.86f : g_level.snow_rgb[2],
                         wsn ? -2.0f : static_cast<float>(g_level.snow_layer)};
    const float sa[4] = {g_level.sand_rgb[0], g_level.sand_rgb[1], g_level.sand_rgb[2], static_cast<float>(g_level.sand_layer)};
    if (s.rock[19] >= 0) g.ProgramUniform4fv(s.q, s.rock[19], 1, sc);
    const GLint ku = kSkyTopUnit;
    const float so[4] = {static_cast<float>(g_level.x0), static_cast<float>(g_level.z0), 128.0f,
                         wsn && !g_level.sky_top.empty() ? 1.0f : 0.0f};
    if (s.rock[25] >= 0) g.ProgramUniform1iv(s.q, s.rock[25], 1, &ku);
    if (s.rock[26] >= 0) g.ProgramUniform4fv(s.q, s.rock[26], 1, so);
    if (s.rock[20] >= 0) g.ProgramUniform4fv(s.q, s.rock[20], 1, sa);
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
                         g_level.ok && g_level.shaped ? 1.0f : 0.0f};
    if (s.rock[6] >= 0) g.ProgramUniform4fv(s.q, s.rock[6], 1, lo);
    const GLint unit = kLatUnit;
    if (s.rock[7] >= 0) g.ProgramUniform1iv(s.q, s.rock[7], 1, &unit);
    if (s.rock[9] >= 0) g.ProgramUniform4fv(s.q, s.rock[9], 2, kGrassClass);
    const GLint su = kSnowLatUnit, du = kSnowDefUnit;
    if (s.rock[12] >= 0) g.ProgramUniform1iv(s.q, s.rock[12], 1, &su);
    if (s.rock[13] >= 0) g.ProgramUniform1iv(s.q, s.rock[13], 1, &du);
    // the relief: x the deepest groove (units), y on, z how far it reaches, w its self-shadow
    const bool rl_on = g_relief_ready && g_relief > 0.0f;
    const float rl[4] = {kReliefDepth * g_relief, rl_on ? 1.0f : 0.0f, kReliefFar, 0.8f};
    if (s.rock[21] >= 0) g.ProgramUniform4fv(s.q, s.rock[21], 1, rl);
    const GLint ru = kReliefUnit;
    if (s.rock[23] >= 0 && rl_on) g.ProgramUniform1iv(s.q, s.rock[23], 1, &ru);
}

// Once a frame: the snow (the footprint map moves with Lara), then the blades' density, height, wind and clock.
unsigned long long frame_id();
void set_grass(Prog& s) {
    const unsigned long long fr = frame_id() + g_look_epoch;
    if (s.snow_frame == fr) return;
    s.snow_frame = fr;
    const Snow& w = g_snow;
    const float s1[4] = {sdepth(), w.prints, w.rim, w.drift};
    const float s2[4] = {w.ragged, w.tread, w.sand, static_cast<float>(g_level.snow_layer)};
    const float s3[4] = {w.shade, w.slant, w.ao, w.packed};
    const bool snow_on = (g_level.has_snow && sdepth() > 0.0f) || (g_level.has_sand && w.sand > 0.0f);
    const float s4[4] = {w.sparkle, w.glints, static_cast<float>(g_level.sand_layer), snow_on ? 1.0f : 0.0f};
    if (s.rock[10] >= 0) g.ProgramUniform4fv(s.q, s.rock[10], 1, s1);
    if (s.rock[14] >= 0) g.ProgramUniform4fv(s.q, s.rock[14], 1, s2);
    if (s.rock[15] >= 0) g.ProgramUniform4fv(s.q, s.rock[15], 1, s3);
    if (s.rock[16] >= 0) g.ProgramUniform4fv(s.q, s.rock[16], 1, s4);
    if (s.rock[11] >= 0) {
        float o[4];
        map_uniform(g_level.number, o);
        g.ProgramUniform4fv(s.q, s.rock[11], 1, o);
    }
    float hoar = 0.f, high = 1.f, pale = 0.f;
    if (g_level.number == 0) {
        high = country::stands(year::today());
        pale = country::pale(year::today());
        hoar = country::frost(year::today(), year::hour(), weather::wet(), weather::snow_cover());
    }
    const float yv[4] = {hoar, pale, g_level.number == 0 ? home_night::frame.snowfall : 0.f, 0.f};
    if (s.rock[29] >= 0) g.ProgramUniform4fv(s.q, s.rock[29], 1, yv);
    if (s.rock[8] < 0) return;                           // (the rooms' own programs have no blades, but they have a year)
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    if (!g_t0.QuadPart) g_t0 = t;
    const float sec = static_cast<float>(static_cast<double>(t.QuadPart - g_t0.QuadPart) / f.QuadPart);
    const float gv[4] = {g_grass.density, g_grass.height * high, g_grass.wind * (g_level.number == 0 ? .35f + 2.2f * weather::wind() : 1.f), fmodf(sec, 3600.0f)};
    g.ProgramUniform4fv(s.q, s.rock[8], 1, gv);
}

// The cold fog: on in a level that has it while the game is in the level (not in the inventory ring, whose items are
// drawn by the same programs), its colour there. Set every glUseProgram (tick).
bool g_fog_on = false;
float g_fog_rgb[3] = {0.6f, 0.7f, 0.84f};

// How the air moves (kFog): its clock; gusts from outside now and then (one every 6 to 18 s, rising and dying away
// over 2.5 to 6 s, of random strength); how far the gusts carried each of the flow map's two copies since it was last
// put back (its phase came round), so the clumps settle when a gust dies down.
struct FogAir {
    double t = 0;
    double gust_start = 6.0, gust_len = 4.0, gust_peak = 0.8;
    float gust = 0;
    double carried[2] = {};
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
    return filmshoot::seconds(static_cast<double>(t.QuadPart - g_t0.QuadPart) / f.QuadPart);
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
}

// ------------------------------------------------------------------------------------------------ gunfire in the air
// Lara's shots change the air (rk_shot in kFog has the physics), handed over by the FireWeapon hook (hitfx.cpp, game
// thread). Each shot leaves a wake along the bullet's path (2.2 s) and a puff at the muzzle (5 s; shots fired close
// together from about the same place share one: the two pistols, a burst, a blast's pellets). What each gun gives the
// air comes from real cartridges: the bullet's speed, calibre and drag coefficient (the wake: its drag, Cd A rho U^2 / 2
// a metre, handed over as momentum and, once the wake has stirred it into the air, as heat) and the powder's mass and
// the gas's speed (the puff: its momentum, its heat). The air is a cold cave's: 0 C, saturated, holding the droplets
// the fog's thickness says (rk_frox_at). Heat in such air evaporates droplets until it is saturated again: of heat Q,
// gamma / (1 + gamma) goes into that (gamma = L dqs/dT / cp, 0.68 at 0 C) and the rest warms it (the puff's buoyancy);
// the powder gas's own water (a fifth of the gas) takes back some. The gas carries the powder's smoke (a percent of it
// leaves as particles), which is what of a shot shows in the air: a pistol's heat dries some 0.05 g of the mist, a
// pocket of a metre or two that changes the cave's thin mist by less than a percent, while its few mg of smoke veil
// the puff for a moment.
// The wake takes one liberty: the air takes each bullet as kWiden times as wide as it is (a wake kWiden times as wide:
// A kWiden^3 times, as a turbulent wake grows like (Cd A x)^(1/3)). A real 9 mm bullet's wake moves the air a few
// centimetres in a tube some 20 cm across and dries it for a frame, too little to see. The puffs are as they are.
// fog_gunfire scales the charge: 1 is a real cartridge (as in life, a pistol's smoke hardly shows in this light and is
// gone within a few frames), 10 (the default) as if it held ten times the powder: ten times the smoke, the heat and the
// push, the puff going a fourth root of that (1.8 times) further and higher; then it shows, a little.
constexpr float kUnitsPerMetre = 435.0f;   // (Lara, about 1.75 m, is about 760 units tall)
constexpr float kShotNu = 0.04f;           // m^2/s, the wake's eddy viscosity (rk_shot: nu = 7569 units^2/s)
constexpr float kWiden = 2.0f;
constexpr float kAirRho = 1.27f, kAirCp = 1005.0f, kAirT = 273.0f;   // the air at 0 C: kg/m^3, J/(kg K), K
constexpr float kLatent = 2.5e6f, kGammaWet = 0.68f;                 // J/kg; L dqs/dT / cp at 0 C
// the powder: J/kg; the share of that the gas leaves the muzzle with as heat; water's share of the gas
constexpr float kPowderJ = 4.0e6f, kPowderGas = 0.4f, kPowderWater = 0.2f;
// its smoke: the share of the powder that leaves as particles (smokeless powder: about 1 %, a few mg a 9 mm round),
// and how much light a gram of fresh smoke takes out (m^2/g: its mass extinction)
constexpr float kSmokeShare = 0.01f, kSmokeExt = 5.0f;
struct GunAir { float speed, calibre_mm, cd, gas_g, gas_speed; };
const GunAir kGunAir[4] = {
    {360.0f, 9.0f, 0.30f, 0.35f, 540.0f},         // pistols: 9 mm Parabellum (m/s, mm, -, g of powder, m/s)
    {450.0f, 10.9f, 0.30f, 1.0f, 700.0f},         // magnums: .44 Magnum
    {390.0f, 9.0f, 0.30f, 0.35f, 590.0f},         // uzis: 9 mm from a longer barrel
    {400.0f, 8.4f, 0.47f, 2.0f / 6.0f, 600.0f},   // shotgun: a 00 buckshot pellet (a sphere drags more), a sixth of
                                                  // the charge (six a blast, sharing one puff)
};
struct AirShot {
    int kind;                // 0 none, 1 a wake, 2 a puff
    float m[3], d[3], len;   // where it starts, the way the bullet went, how far it flew
    float k[4];              // as uShot [2]
    float charge, push;      // a puff: its powder (kg, times fog_gunfire), its gas's momentum (kg m/s)
    double t0;
};
constexpr int kShots = 16;   // (uShot[48])
AirShot g_shots[kShots] = {};
std::mutex g_shot_mx;

bool shot_live(const AirShot& s, double now) {
    return s.kind != 0 && now - s.t0 <= (s.kind == 1 ? 2.2 : 5.0);
}

// A puff's reach, rise and drying, from its powder and its gas's momentum (rk_shot).
void puff_physics(AirShot& s) {
    // the reach after 1 s: c (I / rho)^(1/4), c about 2 (turbulent puffs)
    s.k[0] = 2.0f * powf(s.push / kAirRho, 0.25f) * kUnitsPerMetre;
    const float heat = kPowderGas * kPowderJ * s.charge;   // J
    const float dried = fmaxf(kGammaWet * heat / kLatent - kPowderWater * s.charge, 0.0f) / (1.0f + kGammaWet);   // kg
    const float buoyancy = 9.81f * (heat - kLatent * dried) / (kAirRho * kAirCp * kAirT);   // m^4/s^2
    s.k[1] = 2.351f * powf(buoyancy, 0.25f) * kUnitsPerMetre;   // the rise after 1 s: (3 / (2 pi 0.25^3))^(1/4) B^(1/4)
    s.k[2] = dried * 1000.0f * kUnitsPerMetre * kUnitsPerMetre * kUnitsPerMetre;   // g/m^3 units^3
    // the smoke S: how much light it takes out, all of it (m^2, in units^2)
    s.k[3] = s.charge * 1000.0f * kSmokeShare * kSmokeExt * kUnitsPerMetre * kUnitsPerMetre;
}

// The shots still changing the air now, as uShot takes them (3 vec4 each); how many. Render thread.
int shots_now(float* out) {
    const double now = g_air.t;
    std::lock_guard<std::mutex> lock(g_shot_mx);
    int n = 0;
    for (const AirShot& s : g_shots) {
        if (!shot_live(s, now)) continue;
        const double age = now - s.t0;
        float* o = out + 12 * n++;
        o[0] = s.m[0]; o[1] = s.m[1]; o[2] = s.m[2]; o[3] = age > 0.0 ? static_cast<float>(age) : 0.0f;
        o[4] = s.d[0]; o[5] = s.d[1]; o[6] = s.d[2]; o[7] = s.len;
        o[8] = s.k[0]; o[9] = s.k[1]; o[10] = s.k[2]; o[11] = s.kind == 2 ? s.k[3] : 0.0f;
    }
    return n;
}

// Where a new entry goes: a free one, else the one that matters least now: the oldest wake (its heat long spread
// out), else the oldest puff. Not `keep`.
AirShot& shot_slot(double now, const AirShot* keep) {
    AirShot* best = nullptr;
    double worth = -1.0;
    for (AirShot& s : g_shots) {
        if (&s == keep) continue;
        if (!shot_live(s, now)) return s;
        const double w = (s.kind == 1 ? 10.0 : 0.0) + (now - s.t0);
        if (w > worth) { worth = w; best = &s; }
    }
    return *best;
}

}  // namespace

bool gunfire_air_wanted() { return rock_mod.on && g_fog_on && g_fog.gunfire > 0.0f; }

void gunfire_air(int weapon, const float muzzle[3], const float dir[3], float length) {
    if (weapon < 1 || weapon > 4) return;
    const GunAir& gun = kGunAir[weapon - 1];
    const float gain = g_fog.gunfire;
    const double now = fog_seconds();
    std::lock_guard<std::mutex> lock(g_shot_mx);
    // the wake
    const float area = 3.14159265f * 0.25e-6f * gun.calibre_mm * gun.calibre_mm * kWiden * kWiden * kWiden;   // m^2
    const float drag = 0.5f * kAirRho * gun.speed * gun.speed * gun.cd * area;   // N: the J it leaves a metre
    AirShot& w = shot_slot(now, nullptr);
    w = {};
    w.kind = 1;
    for (int k = 0; k < 3; ++k) { w.m[k] = muzzle[k]; w.d[k] = dir[k]; }
    w.len = length;
    w.k[0] = gain * gun.cd * area * gun.speed / (8.0f * 3.14159265f * kShotNu) * kUnitsPerMetre;   // Q (units)
    w.k[1] = gun.speed * kUnitsPerMetre;
    // H: the water its heat evaporates a metre (g), times units^2 a m^2
    w.k[2] = gain * kGammaWet / (1.0f + kGammaWet) * drag / kLatent * 1000.0f * kUnitsPerMetre * kUnitsPerMetre;
    w.t0 = now;
    // the puff, or its share of one from about the same place just before (the other pistol, the burst so far, the
    // blast's other pellets): the gas mixes into the same air; it starts between them
    const float charge = gain * gun.gas_g * 1e-3f, push = charge * gun.gas_speed;
    for (AirShot& s : g_shots) {
        if (s.kind != 2 || now - s.t0 > 0.5 || s.charge <= 0.0f) continue;
        float d2 = 0.0f;
        for (int k = 0; k < 3; ++k) d2 += (s.m[k] - muzzle[k]) * (s.m[k] - muzzle[k]);
        if (d2 > 200.0f * 200.0f) continue;
        const float a = s.charge / (s.charge + charge);
        float dl = 0.0f;
        for (int k = 0; k < 3; ++k) {
            s.m[k] = a * s.m[k] + (1.0f - a) * muzzle[k];
            s.d[k] = a * s.d[k] + (1.0f - a) * dir[k];
            dl += s.d[k] * s.d[k];
        }
        dl = sqrtf(dl);
        if (dl > 1e-3f)
            for (float& c : s.d) c /= dl;
        s.len = fminf(s.len, length);
        s.charge += charge;
        s.push += push;
        puff_physics(s);
        return;
    }
    AirShot& p = shot_slot(now, &w);
    p = {};
    p.kind = 2;
    for (int k = 0; k < 3; ++k) { p.m[k] = muzzle[k]; p.d[k] = dir[k]; }
    p.len = length;
    p.charge = charge;
    p.push = push;
    p.t0 = now;
    puff_physics(p);
}

namespace {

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
    if (eng::three()) return 0;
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
    if (eng::three()) return 0;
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

#include "stage_looks.inl"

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
    if (level == g_level.number && ((ticks++ % 15) == 0 || level != g_water.level)) water_build(level);   // (its place is there)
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
    const Atmos* at = atmos_of(eng::two() ? level : stages::air_level());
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

#include "snow_tracks.inl"

void eyes_post();
void far_engine();
void rock_post() {
    rock_knows_stage() = atmos_of(level_number_now()) != nullptr;
    water_post();
    snow_post();
    snow_weather_post();
    eyes_post();
    far_engine();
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
    bool calm = true;                  // height field is all zero (no PDE/caustic/upload needed)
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
    if (fabsf(depth) <= 1e-5f) return;
    Waves& w = g_wv;
    const float cx = (x - w.ox) / kWaveCell, cz = (z - w.oz) / kWaveCell, rc = r / kWaveCell;
    const int x0 = max(1, static_cast<int>(cx - rc * 2)), x1 = min(kWaveN - 2, static_cast<int>(cx + rc * 2) + 1);
    const int z0 = max(1, static_cast<int>(cz - rc * 2)), z1 = min(kWaveN - 2, static_cast<int>(cz + rc * 2) + 1);
    bool touched = false;
    for (int zz = z0; zz <= z1; ++zz)
        for (int xx = x0; xx <= x1; ++xx) {
            const size_t i = static_cast<size_t>(zz) * kWaveN + xx;
            if (!w.wet[i]) continue;
            const float dx = xx - cx, dz = zz - cz;
            w.h[i] -= depth * expf(-(dx * dx + dz * dz) / (rc * rc + 0.25f));
            touched = true;
        }
    if (touched) w.calm = false;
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
        w.calm = true;
    } else if (!w.calm) {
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
    if (w.up.empty()) {                            // (the last one made: no memory half-way, and it is begun again)
        const size_t n = static_cast<size_t>(kWaveN) * kWaveN;
        w.h.assign(n, 0.0f); w.prev.assign(n, 0.0f); w.tmp.assign(n, 0.0f); w.wet.assign(n, 0);
        w.depth.assign(n, 0.0f); w.caus.assign(n, 1.0f); w.up.assign(n * 2, 0.0f);
        w.calm = true;
    }
    const double now = fog_seconds();
    double dt = now - w.t;
    if (dt < 1.0 / 60.0) return;
    w.t = now;
    if (dt > 0.1) dt = 0.1;
    const LaraNow l = lara_now();
    const int level = g_level.number;
    if (!l.ok || g_fog.ripples <= 0.0f || level != w.level_no || tier_now() == Q_LOWEST) {   // (Lowest: no waves)
        w.level_no = level;
        w.on = false;
        w.calm = true;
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
    if (!close_by && (!w.on || w.calm)) { w.on = false; g_wave_o[3] = 0.0f; return; }
    if (close_by && (!w.on || fabsf(level_y - w.level) > 32.0f)) {   // a new water: start still
        w.level = level_y;
        w.ox = INT_MIN;
        w.on = true;
        w.calm = true;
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
            wave_push(jp[i][0], jp[i][2], i == 0 ? 40.0f : 22.0f, k * min(move, 60.0f) * 0.2f);
        }
    }
    if (ok) memcpy(w.joint, jp, sizeof jp);
    w.joint_ok = ok;
    if (w.calm) {
        g_wave_o[3] = 0.0f;
        w.acc = 0.0;
        if (!close_by) w.on = false;
        return;
    }
    // the steps (fixed, 60 a second)
    w.acc += dt;
    int steps = 0;
    float max_h = 0.0f;
    while (w.acc >= 1.0 / 60.0 && steps < 6) {
        w.acc -= 1.0 / 60.0;
        ++steps;
        max_h = 0.0f;
        float* h = w.h.data();
        float* p = w.prev.data();
        const uint8_t* m = w.wet.data();
        for (int zz = 1; zz < kWaveN - 1; ++zz) {
            const size_t row = static_cast<size_t>(zz) * kWaveN;
            for (int xx = 1; xx < kWaveN - 1; ++xx) {
                const size_t i = row + xx;
                if (!m[i]) { p[i] = 0.0f; continue; }
                const float n = ((h[i - 1] + h[i + 1] + h[i - kWaveN] + h[i + kWaveN]) * 0.5f - p[i]) * 0.988f;
                p[i] = n;   // (the new heights go into the old array; then the two swap)
                const float an = fabsf(n);
                if (an > max_h) max_h = an;
            }
        }
        w.h.swap(w.prev);
    }
    if (!steps) return;
    if (max_h < 1e-4f) {
        std::fill(w.h.begin(), w.h.end(), 0.0f);
        std::fill(w.prev.begin(), w.prev.end(), 0.0f);
        w.calm = true;
        g_wave_o[3] = 0.0f;
        if (!close_by) w.on = false;
        return;
    }
    // Caustics from these very waves (forward photon splatting, the idea behind Wallace's area-ratio caustics)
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
    const bool first_alloc = g_wave_tex == 0;
    with_texture(kWaveUnit, GL_TEXTURE_2D, g_wave_tex, [&] {
        if (first_alloc)
            g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(0x8230 /*GL_RG32F*/), kWaveN, kWaveN, 0, GL_RG, GL_FLOAT, w.up.data());
        else
            g.TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, kWaveN, kWaveN, GL_RG, GL_FLOAT, w.up.data());
    });
    g_wave_o[0] = static_cast<float>(w.ox);
    g_wave_o[1] = static_cast<float>(w.oz);
    g_wave_o[2] = kWaveCell;
    g_wave_o[3] = 1.0f;
}

lamp::Light g_guard;
GLint g_halogen = 0; // JOY torch
float g_flash_p[4] = {0.0f, 0.0f, 0.0f, 0.0f};
float g_flash_d[4] = {0.0f, 0.0f, 1.0f, 4600.0f};

bool far_eye(float* eye);
float eye_x();
float eye_z();
namespace city_pass { float old_fog(); }   // (city_pass.inl)
#include "home_sky.inl"

float g_sight_target[4] = {};
// Render-thread diagnostics for the films of Home (F10).
bool g_weather_ready = false, g_weather_home = false;
struct HDTrace {
    int render=-1, swap=-1;
    bool injected=false, terrain=false, submitted=false;
    unsigned late=0;
} g_hd_trace;
void fog_tick() {
    const bool ring = game_polling(400) && game_poll_caller() == tr1::RVA_RING_POLL_RET.rva();
    if (!images::peeking()) air_follow(g_level.ok ? g_level.number : -1);
    const Atmos* at = g_level.ok ? air_of(g_level.number) : nullptr;
    const bool on = rock_mod.on && at && g_level.misted && !ring;
    auto& sun = home_night::light;
    static stable::World world;
    static stable::WeatherChoice choice;
    const double now = fog_seconds();
    // Loss of the fog inputs is not a level exit. Keep the last weather
    // through a brief gap, but never carry it into another level.
    const bool town = rock_mod.on && g_level.number == 0 && !eng::three() && g_base;
    const auto iface = town ? *reinterpret_cast<uint8_t* const*>(g_base+tr1::RVA_IFACE_PTR) : nullptr;
    g_hd_trace.render = iface ? int(iface[tr1::IFACE_FLAGS] & tr1::IFACE_NEW_GFX) : -1;
    g_hd_trace.terrain = at && g_level.misted;
    g_hd_trace.injected = false;
    if (town && cfg_testing()) {
        auto& gap = testctl::weather_gap();
        int left = gap.load();
        if (left > 0 && gap.compare_exchange_strong(left, left-1)) g_hd_trace.injected = true;
    }
    const bool reported = g_hd_trace.render==1 && !g_hd_trace.injected;
    const bool ready = g_hd_trace.terrain && stable::home_hd().resolve(town,reported);
    const bool home = world.sample(town, ready, now);
    g_weather_ready = ready;
    g_weather_home = home;
    if (!home) choice = {};
    g_sight_target[3] = 0.f;
    if (home && on && g_sight_fade > 0 && !editor_active() && !capture_mode() &&
        !quest_scene_on() && !acting::channel().on.load() && game_in_level()) {
        const LaraNow player = lara_now();
        if (player.ok) {
            g_sight_target[0] = float(player.x);
            g_sight_target[1] = float(player.y);
            g_sight_target[2] = float(player.z);
            g_sight_target[3] = float((std::min)(100, g_sight_fade)) * .01f;
        }
    }
    const int ticks=daylight::clock_ticks().load(std::memory_order_relaxed);
    {   // the player's weather and hour (weather.h) over the town's forecast and clock
        static double last = 0;
        const auto fc = year::now();
        static int moved = 0;                      // (the date or the hour was moved by hand: no waiting for the rain)
        if (moved != year::passing()) { moved = year::passing(); weather::state().hurry = true; }
        weather::feed(fc.rain, fc.wet, fc.snow, fc.cover);
        auto& ws = weather::state();
        ws.cloud = fc.cloud; ws.wind = fc.wind; ws.low = fc.low; ws.fret = fc.fret;
        ws.fog = fc.fog; ws.here = year::in_fret(fc.fret, eye_x() / 1024.f + 180.f);     // (the city's western side, city::kX)
        ws.top = fc.top; ws.creep = fc.creep; ws.warm = fc.warm; ws.damp = fc.damp(); ws.sort = fc.kind;
         ws.from_x = fc.from[0]; ws.from_z = fc.from[1];
        {   // what the thing in the fog brings with it (sea_show.h), whatever the day or the player has chosen
            auto it = home && on ? seashow::air() : seashow::Air{};
            if (home && on) rescue::weather(it,ws); // JOY rescue
            weather::state().visit = it.on;
            if (it.on) {
                // Under it lies what there was before: the day's own weather, or the one the player has chosen, so that neither its first nor its last second is a step.
                const int chosen = ws.mode.load(std::memory_order_relaxed);
                const bool day = chosen == weather::kAuto;
                const float hard = weather::strength(), thick = day ? fc.fog : chosen == weather::Fog ? .35f + .65f * hard : 0.f, by = day ? ws.here.load() : 1.f;
                const float here = thick * by, own = (std::min)(1.f, it.fog * 3), to = by + (1.f - by) * own;
                ws.here = to; ws.fog = (std::min)(1.f, (std::max)(here, it.fog) / (std::max)(to, .05f));
                ws.top = fc.top + ((std::max)(fc.top, 160.f) - fc.top) * own; ws.creep = (std::max)(fc.creep, .3f * own);
                ws.cloud = (std::max)(day ? fc.cloud : 0.f, it.cloud); ws.wind = (std::max)(fc.wind * (1 - it.hush), it.wind);
                const float falls = day ? fc.rain : chosen == weather::Rain ? hard : 0.f, flakes = day ? fc.snow : chosen == weather::Snow ? hard : 0.f;
                weather::feed((std::max)(falls, it.rain), (std::max)(day ? fc.wet : ws.wet.load(), (std::min)(1.f, it.rain * 1.6f)), flakes * (1 - it.cloud), day ? fc.cover : ws.cover.load());
            }
        }
        if (home && on) {
            const int selected = choice.sample(weather::mode(), weather::speed()==3, now);
            weather::tick(last > 0 ? static_cast<float>(now - last) : 0.f, selected);
        }
        last = now;
    }
    sun=home ? year::light(ticks) : daylight::Light{};
    if (const float dark = home && on ? (std::max)(seashow::air().gloom, .94f*rescue::gale.load()) : 0.f; dark > 0) { // JOY rescue
        // The day goes out of the sky and the lamps burn low before the thing in the fog comes; they waver a little, and take their time to come back.
        const float waver = .5f + .5f * std::sin(float(fmod(now, 4096.0)) * 1.9f) * std::sin(float(fmod(now, 4096.0)) * .73f + 1.f);
        sun.lamps *= 1.f - dark * (.42f + .14f * waver);
        sun.amber *= 1.f - .75f * dark;
        sun.night += (1.f - sun.night) * .62f * dark;
    }
    auto& streetLight=home_night::frame;
    streetLight.rain=home ? weather::effective(ticks) : weather::Fall{};
    streetLight.rain.wet*=weather::wet_scale();   // (as drawn: the panel's Wet ground and pools)
    // A scene that has its own shower has its own pools; else those that have run together (weather.h).
    streetLight.mist=home ? weather::low() : 0.f;
    streetLight.pools=home ? (weather::shower().load()>=0.f && weather::mode()==weather::kAuto ? streetLight.rain.wet : weather::pools()*weather::wet_scale()) : 0.f;
    streetLight.snowfall=home ? weather::snow() : 0.f;
    streetLight.cover=home ? weather::snow_cover() : 0.f;
    streetLight.seconds=float(fmod(now,4096.0));
    streetLight.lie[0]=0.f;   // (the flat cover of the post pass: off, the snow lies as a layer now)
    {
        const float cv = streetLight.cover;
        const bool want = cv > 0.004f;
        const float most = filmplay::snow_at_most();                       // a film in the live level is made for so much snow and no more
        g_wsnow_depth = !want ? -1.0f : most < 0 ? g_wsnow_full * cv : (std::min)(g_wsnow_full * cv, most * float(film_home::kMetre));
        if (want != g_wsnow_marks.exchange(want) && g_level.ok && g_level.number == 0) {
            // Only the snow channel changes. Re-uploading the entire normal,
            // flesh and sky textures here used to cost a full frame or more.
            Level& L = g_level;
            L.has_snow = want && !L.exposed_snow.empty();
            for (uint32_t i : L.exposed_snow) L.snow[size_t(i) * 4] = want ? 255 : 0;
            if (!L.exposed_snow.empty()) upload_snow_lattice(L);
            ++g_params_gen;
            std::lock_guard<std::mutex> lock(g_def_mx);
            g_ground.has_snow = L.has_snow;
            if (L.has_snow || L.has_sand) g_ground.m = L.snow;
            else g_ground.m.clear();
        }
    }
    streetLight.lie[1]=streetLight.snowfall;
    {   // the colour of the daylight, and from where it falls on her: in Kingsmere from the town's sun (home_tone.h)
        static float town_sun[3];
        static int day = -1;
        if (const int today = year::today(); home && today != day) city::sun_of(day = today, town_sun);
        streetLight.gold = tone::tick(g_base, home && !images::peeking(), home ? year::sky_hour(ticks) : 12.f, eye_z(), town_sun);
    }
    home_sky::tick(home, home ? year::sky_hour(ticks) : 12.f, streetLight.rain.rate, streetLight.snowfall, sun.lamps, streetLight.seconds);
    memcpy(streetLight.atm, home_sky::st.haze, sizeof streetLight.atm);
    memcpy(streetLight.veil, home_sky::st.veil, sizeof streetLight.veil);
    float eye[3];
    const float* camera=home && far_eye(eye) ? eye : nullptr;
    streetLight.traffic(camera);
    streetLight.select(g_level.home, camera);
    if (on) memcpy(g_fog_rgb, at->rgb, sizeof g_fog_rgb);
    if (streetLight.atm[3] > .5f)   // (the air's colour by the hour and the weather, as the sky's haze: home_sky.inl)
        for (int i = 0; i < 3; ++i) {
            const float in_fog = g_home_share * streetLight.veil[3];      // (and in fog it is the fog's)
            g_fog_rgb[i] = g_fog_rgb[i] * (1.f + g_home_share * (streetLight.atm[i] - 1.f)) * (1.f - in_fog) + streetLight.veil[i] * in_fog;
        }
    else if (sun.night > 0.f) {
        const float share = g_level.number == 0 ? g_home_share : 1.f;
        g_fog_rgb[0] *= 1.f + share * (-.942f*sun.night + .18f*sun.amber);
        g_fog_rgb[1] *= 1.f - share * .903f*sun.night;
        g_fog_rgb[2] *= 1.f - share * .818f*sun.night;
    }
    g_fog_on = on;
    if (on) air_tick();
    FlashlightState fl{};
    g_guard = ring ? lamp::Light{} : lamp::light(false);
    const bool fl_on = !ring && flashlight_state(&fl);
    g_halogen = fl_on && account::halogen;
    if (fl_on) {
        g_flash_p[0] = fl.pos[0]; g_flash_p[1] = fl.pos[1]; g_flash_p[2] = fl.pos[2]; g_flash_p[3] = fl.power;
        g_flash_d[0] = fl.dir[0]; g_flash_d[1] = fl.dir[1]; g_flash_d[2] = fl.dir[2]; g_flash_d[3] = fl.range;
    } else if (!ring && fl.range < -0.5f) {
        g_flash_p[0] = fl.pos[0]; g_flash_p[1] = fl.pos[1]; g_flash_p[2] = fl.pos[2]; g_flash_p[3] = 0.0f;
        g_flash_d[3] = -1.0f;
    } else {
        g_flash_p[3] = 0.0f;
        g_flash_d[3] = 0.0f;
    }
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

// the froxel volume as the drawing shaders take it (the pass below fills them): its texture's unit, the viewport it
// was made for, and its near end, log(far / near), slices, 1 when it is there
constexpr int kFroxUnit = 16, kFroxScatterUnit = 17;   // (the game uses the first few units; ours go from 6 up)
float g_frox_o[4] = {0, 0, 1, 1};
float shaft_share();     // how much of its lamp the air shows already (ShaftLamp)
float g_frox_d[4] = {60.0f, 5.3f, 64.0f, 0.0f};

// The view's reach in level `level` (Far): the fog distance and its falloff's power, and how far the world is drawn
// (units). Past what the fog hides (1/500 left) nothing is drawn (it would not show: the cheapest faces are the ones
// never drawn), but never short of the game's own 64 blocks unless the setting asks for it.
struct FarVals {
    float fog, shape, reach;
};
FarVals far_vals(int level) {
    const Atmos* at = atmos_of(level);           // (the stage's own, whatever air she is in: how far one sees)
    const bool air = at && at->fog_far > 0.0f;   // (a level that says how far its air lets you see: Lara's Home)
    const float blocks = g_far.fog > 0.0f ? g_far.fog : (air ? at->fog_far : 0.0f);
    FarVals v;
    v.fog = blocks > 0.0f ? blocks * 1024.0f : 15000.0f;
    v.shape = air ? 1.0f : 2.0f;
    const float hidden = v.fog * powf(logf(500.0f), 1.0f / v.shape);
    float view = g_far.view < kFarMinBlocks ? kFarMinBlocks : (g_far.view > kFarMaxBlocks ? kFarMaxBlocks : g_far.view);
    // Beyond the native signed 14-bit fixed-point range the outdoor
    // mesh stays in floating point. Honor shorter explicit settings.
    // A view from the high road can cross the full 260 by 500 block
    // estate. Keep the far plane stable across outdoor room transitions.
    if (level==0 && view==kFarMaxBlocks && !g_level.distant.tiles.empty()) view=576.f;
    const float asked = view * 1024.0f;
    v.reach = hidden > 65536.0f ? hidden : 65536.0f;
    if (v.reach > asked) v.reach = asked;
    if (level >= eng::TWO_LEVELS && v.reach > 65536.0f) v.reach = 65536.0f;       // (far_engine)
    return v;
}
// Indoors (Lara's Home): the fog stands for the open country's air, its colour the evening sky's, so no part of a look
// that is inside a building may take any (a hall's far wall, its dark roof beams had a golden veil). The shaders that
// draw the world only know how far a point is, so while the eye is indoors they leave the fog out, and the finish
// (kPostFix) puts it in for the stretch of each pixel's look that lies outdoors, what is seen through a window or a
// door. g_far_in: how much that is so, 0 (outdoors, the shaders' fog) .. 1; it turns over in half a second as the eye
// goes through a door, at once where the camera cuts. Only while the finish runs (g_haze_frame) and the rooms' air is
// there to tell the two apart.
float g_far_in = 0.0f;
float g_far_real[4] = {15000.0f, 0.0f, 0.0f, 2.0f};   // uRkFar as it is outdoors
unsigned long long g_haze_frame = ~0ull;             // the last frame the finish could do this
void far_indoors(unsigned long long frame) {
    static float was[3] = {}, want = 0.0f;
    static stable::Shelter shelter;
    static double at_t = 0.0;
    static bool fresh = true;
    const Atmos* at = atmos_of(g_level.ok ? g_level.number : -1);
    const Level& L = g_level;
    float eye[3];
    const bool town = L.ok && L.number==0;
    if(town && strip::flying) { g_far_in=0; shelter={}; fresh=true; return; } // JOY strip
    // Sky captures may be skipped indoors. The air grid is still valid for
    // weather and an absent capture is not evidence of an outdoor camera.
    if (!at || at->fog_far <= 0.0f || !g_fog_air ||
        (!town && (g_haze_frame == ~0ull || frame - g_haze_frame > 3)) || !far_eye(eye) ||
        L.air.size() != static_cast<size_t>(L.nx) * L.fny * L.nz) {
        if (town && shelter.valid && g_fog_air) { shelter.pending=0; return; }
        g_far_in = 0.0f;
        shelter = {};
        fresh = true;
        return;
    }
    // Kingsmere has no rooms' air: its streets are out of doors, its roofs are city::shelter()'s.
    if (town && city::ready() && eye[2] > city::kZ * 1024.f) { g_far_in = 0.0f; shelter = {}; fresh = true; return; }
    if (!town) shelter = {};
    int observed = -1;
    const int x = static_cast<int>(floorf((eye[0] - L.x0) / 1024.0f));
    const int y = static_cast<int>(floorf((eye[1] - L.y0) / 128.0f + 0.5f));
    const int z = static_cast<int>(floorf((eye[2] - L.z0) / 1024.0f));
    if (x >= 0 && y >= 0 && z >= 0 && x < L.nx && y < L.fny && z < L.nz) {
        const uint8_t a = L.air[static_cast<size_t>(x) + L.nx * (static_cast<size_t>(y) + static_cast<size_t>(L.fny) * z)];
        if (a) { observed = a == kAirIn ? 1 : 0; want = float(observed); }   // (in the rock, up against a ceiling: as it was)
    }
    const float dx = eye[0] - was[0], dy = eye[1] - was[1], dz = eye[2] - was[2];
    const bool cut = dx * dx + dy * dy + dz * dz > 1200.0f * 1200.0f;
    memcpy(was, eye, sizeof was);
    const double now = fog_seconds();
    const float step = static_cast<float>((now - at_t) * 2.0);
    at_t = now;
    if (town) g_far_in = shelter.sample(observed, .5*step,
        fresh || dx*dx + dy*dy + dz*dz > 6144.f*6144.f);
    else if (fresh || cut) g_far_in = want;
    else if (g_far_in < want) g_far_in = min(want, g_far_in + step);
    else g_far_in = max(want, g_far_in - step);
    fresh = false;
}

// uRkFar this frame: the fog distance, where the drawn world's edge fades out (from 86% to 98% of the way: what lies
// further may be cut by the engine, whose test is by depth, not distance), the falloff's power. Indoors all of them
// go out of reach (far_indoors).
float g_far_reach = 65536.0f;   // (render thread: how far the world is drawn this frame, units)
namespace city_pass { bool near_(); float vapour_share(); float old_fog(); float town_clear(unsigned long long now); bool vapour(bool lay, unsigned out[2]); }   // (city_pass.inl)
float g_ocean_far = 0.0f;       // while the sea is drawn (home_ocean.inl): the camera's far plane, past the horizon
const float* far_uniform() {
    static float u[4] = {15000.0f, 0.0f, 0.0f, 2.0f};
    static unsigned long long at_frame = ~0ull;
    const unsigned long long frame = frame_id();
    if (images::peeking()) {   // another stage seen through the hall: its own fog; the way into Home is indoors
        static float p[4];
        const FarVals v = far_vals(g_level.number);
        const float k = g_level.number == 0 ? 1e4f : 1.0f;
        p[0] = v.fog * k, p[1] = v.reach * 0.86f * k, p[2] = v.reach * 0.98f * k, p[3] = v.shape;
        return p;
    }
    static int at_level = -1000;       // (she may change over after the first look at it in a frame)
    if (at_frame == frame && at_level == g_level.number) return u;
    at_frame = frame;
    at_level = g_level.number;
    const FarVals v = far_vals(g_level.ok ? g_level.number : -1);
    const float thick = g_level.ok && g_level.number == 0 ? city_pass::old_fog() : 0.f;
    g_far_real[0] = v.fog;
    if (thick > .004f) g_far_real[0] = min(v.fog, year::sees(thick) * 434.f / powf(3.f, 1.f / v.shape));     // (what the city's own shaders say: a twentieth is left at that distance)
    g_far_real[0] *= film_home::clear_air();             // a film looks down from over the roofs (film_home.h)
    g_far_real[1] = v.reach * 0.86f;
    g_far_real[2] = v.reach * 0.98f;
    g_far_real[3] = v.shape;
    far_indoors(frame);
    const float k = 1.0f / max(1.0f - g_far_in, 1e-4f);
    for (int i = 0; i < 3; ++i) u[i] = g_far_real[i] * k;
    u[3] = v.shape;
    g_far_reach = v.reach;
    return u;
}

// Lara's Home and its country as one sees them from Kingsmere. At Home the air is the country's, which closes in within a walk; from the town, and
// from the hill above all, the same fields stood in a white square between the clear roofs and the clear downs. So the nearer the eye
// is to the town, the more the town's law (air_law.h) holds for them. Every program that draws there and the finish ask here.
struct WideAir { float thin[4], wide[4]; };
const WideAir& wide_air();

// The game's perspective projection reaches 64 blocks (far plane 65536): pushed out to the render distance, the same
// for every program (they share one depth buffer). A projection is known by its bottom row, (0, 0, -1, 0), and the
// game's camera by its far plane; others (the shadow map's) are left as they are. 24 bits of depth from 32 units
// out still part surfaces about 30 units apart at 128 blocks.
const GLfloat* far_proj(const GLfloat* v, GLboolean tr, GLfloat* out) {
    auto at = [tr](int r, int c) { return tr ? r * 4 + c : c * 4 + r; };
    if (v[at(3, 2)] != -1.0f || v[at(3, 3)] != 0.0f || v[at(3, 0)] != 0.0f || v[at(3, 1)] != 0.0f) return v;
    const float a = v[at(2, 2)], b = v[at(2, 3)];
    if (a >= -1.0f || b >= 0.0f) return v;
    const float zn = b / (a - 1.0f), zf = b / (a + 1.0f);
    if (zf < 65000.0f || zf > 66100.0f || zn <= 0.0f) return v;
    // Scale only the world camera. Leave the HUD and shadow maps alone.
    // Sample exactly once per present. Every world shader, including
    // transparent passes, must use the same projection as the depth buffer.
    static unsigned long long lens_frame = ~0ull;
    static float drive = 1.f;
    const auto frame = frame_id();
    if (frame != lens_frame) {
        lens_frame = frame;
        drive = g_level.ok && g_level.number==0 && veh_rt::active_in_level()
            ? stable::drive_scale().load(std::memory_order_relaxed) : 1.f;
        if (g_level.ok && g_level.number == 0) drive *= city::climb::projection();
    }
    const float scripted = acting::lens().load();
    const float zoom = scripted != 1.f ? scripted : drive * machines::hooks().lens.load(std::memory_order_relaxed) * hook::link().lens.load();
    if (rock_mod.on) far_uniform();
    float f = rock_mod.on && g_far_reach * 1.02f > 65536.0f ? g_far_reach * 1.02f : 65536.0f;
    if (rock_mod.on && g_ocean_far > f && g_level.number == 0) f = g_ocean_far;
    if (rock_mod.on && g_level.number == 0 && f < city::kFar && city_pass::near_()) f = city::kFar;
    if (f <= zf + 1.0f && zoom == 1.f) return v;
    memcpy(out, v, 16 * sizeof(GLfloat));
    out[at(0,0)] *= zoom;
    out[at(1,1)] *= zoom;
    if (f <= zf + 1.0f) return out;
    out[at(2, 2)] = -(f + zn) / (f - zn);
    out[at(2, 3)] = -2.0f * f * zn / (f - zn);
    return out;
}

// The engine's far z (game thread, after each step): the render distance while Graphics is on, the game's own (64
// blocks) when it is off. Its window set-up (0x75980: mov dword [far z], 0x40000000 at 0x759BA) puts the value back
// whenever it runs, so its immediate is changed too.
void far_engine() {
    static int checked = 0;   // 1 the code is the one expected, -1 not (then nothing is touched)
    static int32_t put = 0x40000000;
    // (Tomb Raider II keeps its 64 blocks: it reads its far z, 0x309A10, in other places than the first game does. far_vals)
    if (!g_base || eng::two() || eng::three()) return;
    uint8_t* ins = g_base + 0x759BA;
    if (!checked) {
        static const uint8_t kMov[10] = {0xC7, 0x05, 0x18, 0x5F, 0x25, 0x00, 0x00, 0x00, 0x00, 0x40};
        checked = memcmp(ins, kMov, sizeof kMov) == 0 ? 1 : -1;
        if (checked < 0) log("rock: the render distance: the engine's window set-up is not the one expected; left alone");
    }
    if (checked < 0) return;
    int32_t want = 0x40000000;
    const auto* iface = *reinterpret_cast<uint8_t* const*>(g_base + tr1::RVA_IFACE_PTR);
    const int raw = iface ? int(iface[tr1::IFACE_FLAGS] & tr1::IFACE_NEW_GFX) : -1;
    const bool town = g_level.ok && g_level.number==0;
    if (town) stable::home_hd().simulation.store(raw,std::memory_order_relaxed);
    const bool classic = iface && !stable::home_hd().resolve(town,raw==1);
    if (rock_mod.on && !classic) {
        const double z = static_cast<double>(far_vals(g_level.ok ? g_level.number : -1).reach) * 16384.0;
        want = z >= 2147483647.0 ? 0x7FFFFFFF : static_cast<int32_t>(z);
    }
    auto* far_z = reinterpret_cast<volatile int32_t*>(g_base + 0x2CB8DC);
    if (want != put) {
        DWORD old = 0;
        if (VirtualProtect(ins + 6, 4, PAGE_EXECUTE_READWRITE, &old)) {
            memcpy(ins + 6, &want, 4);
            VirtualProtect(ins + 6, 4, old, &old);
            FlushInstructionCache(GetCurrentProcess(), ins, 10);
        }
        log("rock: the render distance: %.1f blocks (the engine's far z %08X)", want / 16384.0 / 1024.0,
            static_cast<unsigned>(want));
        put = want;
    }
    if (*far_z != want) *far_z = want;
}

// The game works out its main light and the shadow map once a frame, round the eye and along the live stage's axes. A
// stage seen through the hall may lie the other way round (stages.h): for it both are turned.
void turn_lights(Prog& s) {
    const int k = images::peeking()
        ? stages::then(stages::to_base(images::here()), stages::inverse(stages::to_base(g_level.number))).k : 0;
    if (!k && !s.turned) return;
    s.turned = k;
    if (s.cam[5] >= 0 && (s.c_mask & (1u << 5))) {
        float m[16];
        memcpy(m, s.c_shm, sizeof m);
        for (int i = 0; i < k; ++i)                                        // (a point is turned back before it: x = -z', z = x')
            for (int r = 0; r < 4; ++r) {
                const float x = m[r];
                m[r] = m[8 + r];
                m[8 + r] = -x;
            }
        g.ProgramUniformMatrix4fv(s.q, s.cam[5], 1, 0, m);
    }
    if (s.rock[6] >= 0 && s.cam[6] >= 0 && (s.c_mask & (1u << 6))) {       // (the rooms': what stands in them has lights of its own)
        float l[4];
        memcpy(l, s.c_lpos, sizeof l);
        for (int i = 0; i < k; ++i) {
            const float x = l[0];
            l[0] = l[2];
            l[2] = -x;
        }
        g.ProgramUniform4fv(s.q, s.cam[6], 1, l);
    }
}

void set_fog(Prog& s) {
    const unsigned long long frame = frame_id();
    // Programs bound before the first world draw need a second upload
    // when the viewport and camera have become available.
    const bool ready = s.sight >= 0 && g_sight_frame == frame;
    if (s.fog_frame == frame + g_look_epoch && s.sight_ready == ready) return;
    s.sight_ready = ready;
    s.fog_frame = frame + g_look_epoch;
    turn_lights(s);
    static daylight::Light home_light = {};      // Home's hour when she was last there: so it is seen from Caves
    if (g_level.number == 0 && !images::peeking()) home_light = home_night::light;
    if (images::peeking()) {
        static const home_night::Frame plain;
        const daylight::Light now = home_night::light;
        home_night::light = g_level.number == 0 ? home_light : daylight::Light{};
        plain.apply(s.q, s.home, g_level.home, 1.0f);
        home_night::light = now;
    } else {
        home_night::frame.apply(s.q, s.home, g_level.home, g_far_in);
    }
    const FogAir& w = g_air;
    const Atmos* at = air_of(g_level.number);
    const Atmos none = {{0.5f, 0.5f, 0.5f}, 0, 0, 0, 1, SP_NONE, 0, 0, {1, 1, 1}, false, 0};
    if (!at) at = &none;
    const float sec = static_cast<float>(fmod(w.t, 20000.0));   // (20000 s: a whole number of 8 s phases)
    auto put = [&](int i, const float* v, int n = 1) { if (s.fog[i] >= 0) g.ProgramUniform4fv(s.q, s.fog[i], n, v); };
    auto unit = [&](int i, GLint u) { if (s.fog[i] >= 0) g.ProgramUniform1iv(s.q, s.fog[i], 1, &u); };
    // (out in the town the fog is a body of air of its own, laid over everything at the finish: city_fog.inl. The mist over the manor's
    // floors reached her there and her alone, in the colour of the fog, and her boots went pale.)
    const float country = 1.0f - (g_level.number == 0 && !images::peeking() ? city_pass::vapour_share() : 0.0f);
    const float a[4] = {g_fog.haze * at->haze * country, g_fog.mist * at->mist * country, g_fog.wisps * at->wisps * country, g_fog_on ? 1.0f : 0.0f};
    const float b[4] = {g_fog_rgb[0], g_fog_rgb[1], g_fog_rgb[2], g_fog.light * at->light};
    const float c[4] = {sec, static_cast<float>(w.carried[0]), static_cast<float>(w.carried[1]), 2600.0f};
    float shots[kShots * 12];
    const int nshots = s.fog[7] >= 0 && g_fog.gunfire > 0.0f ? shots_now(shots) : 0;
    const float e[4] = {static_cast<float>(nshots), g_fog_air ? 1.0f : 0.0f, 0.0f, w.gust};
    if (nshots > 0) put(7, shots, 3 * nshots);
    const float o[4] = {static_cast<float>(g_level.x0), static_cast<float>(g_level.y0), static_cast<float>(g_level.z0),
                        g_level.ok && g_level.misted ? 1.0f : 0.0f};
    const float n[4] = {static_cast<float>(g_level.nx), static_cast<float>(g_level.fny), static_cast<float>(g_level.nz),
                        0.0f};
    const float day = g_level.number == 0 ? (1.f - tone::of_the_hour()) * g_home_share : 0.f;      // shafts of white daylight (home_tone.h)
    const float sh[4] = {at->shaft_rgb[0], at->shaft_rgb[1] + (.985f - at->shaft_rgb[1]) * day, at->shaft_rgb[2] + (.955f - at->shaft_rgb[2]) * day, g_fog.shafts * at->shafts * (1.f - .94f*home_night::light.night) * shaft_share()};
    const float sf[4] = {0.7e-4f, 7000.0f, at->in_haze, at->in_shafts};
    const float wa[4] = {g_fog.caustics, g_fog.ripples, g_fog.wet, sec};
    const float fl[4] = {g_fog.flesh * at->flesh, sec, 0.0f, 0.0f};
    put(0, a); put(1, b); put(2, c); put(3, o); put(4, n); put(8, e); put(9, sh); put(10, sf); put(11, wa);
    put(12, g_water_o); put(15, fl); put(22, g_wave_o);
    unit(5, kFogUnit); unit(6, kFogNoiseUnit); unit(13, kWaterUnit); unit(16, kFleshUnit); unit(21, 8);   // (kWaveUnit)
    unit(27, kFroxUnit); put(28, g_frox_o); put(29, g_frox_d);
    put(31, far_uniform());
    if (s.wide >= 0) {
        const WideAir& w = wide_air();
        g.ProgramUniform4fv(s.q, s.wide, 1, w.wide);
        if (s.thin >= 0) g.ProgramUniform4fv(s.q, s.thin, 1, w.thin);
    }
    {
        static int of = -1000;
        static float k[4] = {0, 0, 0, 0};
        if (of != g_level.number) {
            const stages::Way base = stages::to_base(of = g_level.number);
            k[0] = static_cast<float>(base.x), k[1] = static_cast<float>(base.y), k[2] = static_cast<float>(base.z), k[3] = static_cast<float>(base.k);
        }
        put(32, k);
    }
    unit(30, g_fog_air ? kFogAirUnit : kFogUnit);
    if (s.sight >= 0) {
        const float off[4] = {};
        g.ProgramUniform4fv(s.q, s.sight, 1, g_sight_frame == frame ? g_sight_target : off);
    }
    if (s.guard >= 0) g.ProgramUniform4fv(s.q, s.guard, 2, g_guard.at);
    if (s.halogen >= 0) g.ProgramUniform1iv(s.q, s.halogen, 1, &g_halogen); // JOY torch
    if (s.flash_p >= 0) g.ProgramUniform4fv(s.q, s.flash_p, 1, g_flash_p);
    if (s.flash_d >= 0) g.ProgramUniform4fv(s.q, s.flash_d, 1, g_flash_d);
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

// ------------------------------------------------------------------------------------------------ the GL state
// What the game has set, as it sets it (its glEnable / glDisable / glBlendFunc / glDepthMask / glViewport come through
// here), so the draws need not ask GL: a glGet* waits for the driver's own thread to catch up on most drivers, and
// asking before every draw made the frames slow. Our own changes go through the st_* functions. Before the hooks see
// the first call (and once a frame, in case anything else changed it) the state is read from GL.
struct GlState {
    bool hooked = false;   // the game's calls come through the hooks
    bool known = false;    // the values below are what GL has
    bool blend = false, cull = false, depth_write = true;
    GLenum src = 1, dst = 0;
};
GlState g_st;
constexpr GLenum GL_BLEND = 0x0BE2, GL_BLEND_DST_RGB = 0x80C8, GL_BLEND_SRC_RGB = 0x80C9;
constexpr GLenum GL_CULL_FACE = 0x0B44, GL_DEPTH_WRITEMASK = 0x0B72, GL_BLEND_SRC_ALPHA = 0x80CB,
                 GL_BLEND_DST_ALPHA = 0x80CA, GL_VIEWPORT_ = 0x0BA2;
void st_read() {
    g_st.blend = g.IsEnabled(GL_BLEND) != 0;
    g_st.cull = g.IsEnabled(GL_CULL_FACE) != 0;
    GLint src = 1, dst = 0;
    g.GetIntegerv(GL_BLEND_SRC_RGB, &src);
    g.GetIntegerv(GL_BLEND_DST_RGB, &dst);
    g_st.src = static_cast<GLenum>(src);
    g_st.dst = static_cast<GLenum>(dst);
    GLboolean dw = 1;
    g.GetBooleanv(GL_DEPTH_WRITEMASK, &dw);
    g_st.depth_write = dw != 0;
    g_st.known = g_st.hooked;   // (without the hooks: asked again next time)
}
const GlState& st() {
    if (!g_st.known) st_read();
    return g_st;
}
void st_enable(GLenum cap, bool on) {
    if (on) g.Enable(cap);
    else g.Disable(cap);
    if (cap == GL_BLEND) g_st.blend = on;
    else if (cap == GL_CULL_FACE) g_st.cull = on;
}
void st_blend_func(GLenum src, GLenum dst) {
    g.BlendFunc(src, dst);
    g_st.src = src;
    g_st.dst = dst;
}
void st_depth_mask(bool on) {
    g.DepthMask(on ? 1 : 0);
    g_st.depth_write = on;
}
void RK_API hk_enable(GLenum cap) {
    g.GameEnable(cap);
    if (cap == GL_BLEND) g_st.blend = true;
    else if (cap == GL_CULL_FACE) g_st.cull = true;
}
void RK_API hk_disable(GLenum cap) {
    g.GameDisable(cap);
    if (cap == GL_BLEND) g_st.blend = false;
    else if (cap == GL_CULL_FACE) g_st.cull = false;
}
void RK_API hk_blend_func(GLenum src, GLenum dst) {
    g.GameBlendFunc(src, dst);
    g_st.src = src;
    g_st.dst = dst;
}
void RK_API hk_depth_mask(GLboolean on) {
    g.GameDepthMask(on);
    g_st.depth_write = on != 0;
}
void RK_API hk_viewport(GLint x, GLint y, GLsizei w, GLsizei h) {
    g.GameViewport(x, y, w, h);
    if (w > 0 && h > 0) g_vp_h = h;
}
int viewport_h() {
    if (g_vp_h > 0) return g_vp_h;
    static ULONGLONG asked = 0;
    static int h = 0;
    const ULONGLONG now = GetTickCount64();
    if (now - asked > 1000) {   // (no hook: GL is asked once a second)
        asked = now;
        GLint vp[4] = {};
        g.GetIntegerv(GL_VIEWPORT_, vp);
        if (vp[3] > 0) h = vp[3];
    }
    return h;
}

// Every draw of a copy with the fog: how the game blends it. The game's fog line assumes premultiplied colour (its own
// fog colour is black in the dark levels, where that does not matter); light added on top (light shafts, glows,
// waterfalls) only fades in the cold fog, it gets none of its light, or each layer would glow. In Lara's Home (4) the
// game's own fog fades it to nothing too: its fog colour is pale there, and the sea's added layers (water, foam, the
// sun's glints, 4 to 6 deep) each took some of it with distance, a white sheen over the far water.
constexpr GLint GL_ONE_ = 1, GL_SRC_COLOR_ = 0x0300, GL_DST_COLOR_ = 0x0306;
void fog_blend(Prog& s) {
    if (s.fog[4] < 0 || !g_fog_on) return;
    float m = 1.0f;   // opaque
    const GlState& t = st();
    if (t.blend) {
        const GLint src = static_cast<GLint>(t.src), dst = static_cast<GLint>(t.dst);
        m = 0.0f;   // the game's line: premultiplied
        if (dst == GL_ONE_) m = g_level.ok && g_level.number == 0 ? 4.0f : 2.0f;
        else if (src == GL_DST_COLOR_ || dst == GL_SRC_COLOR_) m = 3.0f;
    }
    if (m == s.fog_blend) return;
    s.fog_blend = m;
    const float n[4] = {static_cast<float>(g_level.nx), static_cast<float>(g_level.fny), static_cast<float>(g_level.nz), m};
    g.ProgramUniform4fv(s.q, s.fog[4], 1, n);
}

int mapped(const Prog& s, GLint loc) {
    return loc >= 0 && static_cast<size_t>(loc) < s.map.size() ? s.map[static_cast<size_t>(loc)] : -1;
}

// A program of ours about to draw: the game program's values if it missed them, then ours (each only when changed or
// once a frame).
void prog_ready(GLuint p, Prog& r, bool tess) {
    if (r.sync) {
        copy_uniforms(p, r);
        r.sync = false;
    }
    if (tess) {
        set_params(r);
        set_grass(r);
    }
    set_fog(r);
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
// the frames (SwapBuffers): how many, the last 10 s's count and time, the card's time over them
struct Frames {
    unsigned long long n = 0;            // frames since the start
    unsigned stat_frames = 0;            // in the 10 s of the statistics line
    double stat_gpu_ms = 0;              // the card's time over those frames (of those timed)
    unsigned stat_gpu_n = 0;
    bool hooked = false;                 // SwapBuffers comes through hk_swap_buffers
};
Frames g_fr;
unsigned long long frame_id() {
    // (without the SwapBuffers hook: a new "frame" every 4 ms, so the per-frame values still move)
    return g_fr.hooked ? g_fr.n : GetTickCount64() / 4;
}
void tick() {
    const bool on = rock_mod.on;
    if (on && !g_was_on)
        for (auto& kv : g_swaps) {
            kv.second.m.sync = kv.second.x.sync = kv.second.g.sync = true;   // the game kept setting its own while off
            if (kv.second.town) kv.second.town->m.sync = true;
        }
    g_was_on = on;
    unsigned long long now = GetTickCount64();
    if (g_stat_t == 0) g_stat_t = now;
    if (now - g_stat_t >= 10000) {
        if (g_stat_binds || g_stat_patches || g_stat_other) {
            char gpu[64] = "";
            if (g_fr.stat_gpu_n)
                sprintf_s(gpu, ", the card %.1f ms a frame", g_fr.stat_gpu_ms / g_fr.stat_gpu_n);
            mem_note("(ten seconds more)");
            log("rock: last 10 s: %u swapped binds, %u tessellated draws, %u other draws with the game's program, %u "
                "extras passes; %.1f frames a second%s; quality %s (%s)",
                g_stat_binds, g_stat_patches, g_stat_other, g_stat_ice, g_fr.stat_frames * 1000.0 / (now - g_stat_t), gpu,
                kTier[tier_now()].name, g_quality == 0 ? "auto" : "set");
        }
        g_stat_binds = g_stat_patches = g_stat_other = g_stat_ice = 0;
        g_fr.stat_frames = 0;
        g_fr.stat_gpu_ms = 0;
        g_fr.stat_gpu_n = 0;
        g_stat_t = now;
    }
}

// The quality tier changed: every copy goes (the game's own programs draw until the new ones are ready), the samplers
// get the tier's filtering. Render thread, at a glUseProgram.
bool g_ahead = false;
unsigned long long g_fog_tick_frame = kNever, g_level_tick_frame = kNever;
void samplers_tune();
// Copies dropped while the driver still compiles them (parallel shader compile: a quality change, say). Deleting a
// program the driver is still compiling waits for the compile to end, which held the game for seconds with nothing on
// the screen; they are kept here and deleted once a frame sees them done (grave_tick).
struct Grave {
    GLuint prog;
    GLuint sh[5];
    int n;
};
std::vector<Grave> g_grave;
bool grave_keep(GLuint prog, bool cached, GLuint* sh, int n) {
    if (!g_parallel || !prog || cached) return false;
    GLint done = 1;
    g.GetProgramiv(prog, GL_COMPLETION_STATUS_ARB, &done);
    if (done) return false;
    Grave gr{prog, {}, 0};
    for (int i = 0; i < n; ++i)
        if (sh[i]) {
            gr.sh[gr.n++] = sh[i];
            sh[i] = 0;
        }
    g_grave.push_back(gr);
    return true;
}
void grave_tick() {
    for (size_t i = 0; i < g_grave.size();) {
        Grave& gr = g_grave[i];
        GLint done = 1;
        g.GetProgramiv(gr.prog, GL_COMPLETION_STATUS_ARB, &done);
        if (!done) { ++i; continue; }
        for (int k = 0; k < gr.n; ++k) {
            g.DetachShader(gr.prog, gr.sh[k]);
            g.DeleteShader(gr.sh[k]);
        }
        g.DeleteProgram(gr.prog);
        gr = g_grave.back();
        g_grave.pop_back();
    }
}
void drop_pending(Swap& s) {
    if (grave_keep(s.pending, s.cached_q, s.sh_q, 4)) s.pending = 0;
    if (grave_keep(s.pending_g, s.cached_g, s.sh_g, 4)) s.pending_g = 0;
    if (grave_keep(s.pending_x, s.cached_x, s.sh_x, 5)) s.pending_x = 0;
    for (int i = 0; i < 4; ++i) {
        if (s.sh_q[i]) { if (s.pending && !s.cached_q) g.DetachShader(s.pending, s.sh_q[i]); g.DeleteShader(s.sh_q[i]); s.sh_q[i] = 0; }
        if (s.sh_g[i]) { if (s.pending_g && !s.cached_g) g.DetachShader(s.pending_g, s.sh_g[i]); g.DeleteShader(s.sh_g[i]); s.sh_g[i] = 0; }
    }
    for (int i = 0; i < 5; ++i) {
        if (s.sh_x[i]) { if (s.pending_x && !s.cached_x) g.DetachShader(s.pending_x, s.sh_x[i]); g.DeleteShader(s.sh_x[i]); s.sh_x[i] = 0; }
    }
    if (s.pending) { g.DeleteProgram(s.pending); s.pending = 0; }
    if (s.pending_x) { g.DeleteProgram(s.pending_x); s.pending_x = 0; }
    if (s.pending_g) { g.DeleteProgram(s.pending_g); s.pending_g = 0; }
    s.bg_wait = false;
}
void drop_swap(Swap& s) {
    if (s.town) { drop_swap(*s.town); s.town.reset(); }
    if (g_cur == &s) g_cur = nullptr;
    if (s.m.q) g.DeleteProgram(s.m.q);
    if (s.x.q) g.DeleteProgram(s.x.q);
    if (s.g.q) g.DeleteProgram(s.g.q);
    drop_pending(s);
}
// The card on the screen while the copies are made (precompile_draw): what it says.
struct CardText {
    int state = 0;          // 0 compiling, 1 warming the card up, 2 ready, 3 loading from the disk cache, 4 Kingsmere's programs
    int pct = 0;            // 0..100
    int eta_s = 0;          // seconds left (not when ready)
    double took_s = 0.0;    // how long it took (ready)
    wchar_t count[128] = {};
    bool same(const CardText& o) const {
        return state == o.state && pct == o.pct && eta_s == o.eta_s && wcscmp(count, o.count) == 0;
    }
};
// The copies made by the worker contexts (when the driver has no parallel compile): ahead_start counts them.
struct Precompile {
    bool active = false;
    int total = 0, done = 0;
    int rooms_total = 0, rooms_done = 0;
    int other_total = 0, other_done = 0;
    ULONGLONG t0 = 0;
    ULONGLONG finished_at = 0;
    int tier = -1;
    GLuint tex = 0;
    int tw = 0, th = 0;
    CardText drawn;          // (the card is painted again when its text changes, or every 250 ms)
    bool drawn_ok = false;
    ULONGLONG drawn_at = 0;
};
Precompile g_pc;
// Every other way of making the copies (parallel shader compile, the worker contexts' later copies, on the spot):
// the copies still pending, counted each frame, so the card shows them as well. A batch runs from the first copy
// pending to none; its card comes up at once if anything in it is compiled, or after a second if it only loads
// copies from the disk cache.
struct CompileWatch {
    bool on = false;         // a batch is under way
    bool shown = false;      // its card is up
    bool compiled = false;   // some of it is compiled (not only loaded from the cache)
    bool city = false;       // what is left are Kingsmere's (city_pass::title)
    int total = 0, done = 0, left = 0;
    int logged_q = 0;        // the last quarter written to trr.log
    ULONGLONG t0 = 0, finished_at = 0;
};
CompileWatch g_cw;
int g_ahead_left = 0;
// What the card shows, for the menus (rock_shader_progress, any thread): -1 nothing under way.
std::atomic<int> g_sp_state{-1}, g_sp_pct{0}, g_sp_eta{0}, g_sp_done{0}, g_sp_total{0};   // game programs ahead_start has still to look at (on the spot it takes a few each frame)
void warmup_program(GLuint prog, bool tess, bool bind_ssbo);

void rebuild_all() {
    const ULONGLONG t0 = GetTickCount64();
    ++g_bg_gen;
    if (g_bg) g_bg->cur_gen.store(g_bg_gen, std::memory_order_release);
    g_dyn_tess = 1.0f;
    ++g_params_gen;
    g_pc.active = false;
    g_pc.finished_at = 0;
    if (!g_parallel && g_bg_ok && g_src_salt.empty()) {
        // Keep active copies drawing seamlessly while the new tier loads from cache or compiles in the background
        for (auto& kv : g_swaps) {
            Swap& s = kv.second;
            if (s.town) { drop_swap(*s.town); s.town.reset(); }
            drop_pending(s);
            s.checked = false;
            s.fog_tried = false;
        }
    } else {
        g.UseProgram(0);   // (none of ours stays bound, so they go at once)
        for (auto& kv : g_swaps) drop_swap(kv.second);
        g_swaps.clear();
        g_cur = nullptr;
    }
    g_ahead = false;
    g_ahead_left = 0;
    g_cw = CompileWatch{};   // (the new quality's copies are a batch of their own)
    g_fog_tick_frame = g_level_tick_frame = kNever;
    frox_reset();
    speck_reset();
    samplers_tune();
    log("rock: quality now %s (%s): the copies are made again (the old ones let go in %llu ms; %zu still compiling)",
        kTier[tier_now()].name, g_quality == 0 ? "auto" : "set", GetTickCount64() - t0, g_grave.size());
}

// Room copies ahead of time. On the spot (no parallel compile, no worker contexts) each copy holds the game while it
// compiles, so they are made a slice of about 40 ms a frame: the frames in between show the card with how far it is.
std::vector<GLuint> g_game_progs;
void ahead_start() {
    static unsigned long long s_slice_frame = kNever;
    static int s_n = 0, s_nf = 0;
    static ULONGLONG s_first = 0;
    if (g_ahead_left > 0 && s_slice_frame == frame_id()) return;   // (one slice a frame)
    s_slice_frame = frame_id();
    if (g_ahead_left <= 0) { s_n = s_nf = 0; s_first = GetTickCount64(); }
    g_ahead = true;
    int n = 0, nf = 0, q_rooms = 0, q_other = 0, progs = 0, left = 0;
    if (g_game_progs.empty()) {
        for (GLuint p = 1; p < 4096; ++p)
            if (g.IsProgram(p)) g_game_progs.push_back(p);
    }
    const bool use_bg_precompile = !g_parallel && g_bin_cache_ok && g_bg_ok && g_src_salt.empty();
    const bool cache_only = !g_parallel && g_bin_cache_ok && !g_bg_ok && g_src_salt.empty();
    const bool on_spot = !use_bg_precompile && !cache_only && !g_parallel;
    if (on_spot) {   // the card needs the picture's finish; the rest are made here too, once (each tries once)
        frox_build();
        speck_build();
        eye_build();
        post_build();
    }
    // Pause background workers while inspecting game programs and compiling small helper shaders on the main thread
    // so Intel's ICD compiler lock never stalls startup.
    if (use_bg_precompile) {
        bg_pause(true);
        g_bg->cur_gen.store(g_bg_gen, std::memory_order_release);
        g_bg->batch_done.store(0, std::memory_order_release);
        g_bg->batch_total.store(0, std::memory_order_release);
    }
    const ULONGLONG t_start = GetTickCount64();
    for (GLuint p : g_game_progs) {
        if (!g.IsProgram(p)) continue;
        ++progs;
        Swap& s = g_swaps[p];
        if (s.checked) continue;
        if (use_bg_precompile) {
            s.checked = true;
            if (build(p, s, false)) {
                if (s.bg_wait) ++q_rooms;
                else {
                    if (finish_build(p, s) && s.tess) g.PatchParameteri(GL_PATCH_VERTICES, 3);
                    ++n;
                }
            } else if (!s.fog_tried) {
                s.fog_tried = true;
                if (build_fog_copy(p, s, false)) {
                    if (s.bg_wait) ++q_other;
                    else { finish_build(p, s); ++nf; }
                }
            }
            continue;
        }
        if (cache_only) {
            if (build(p, s, true)) {
                s.checked = true;
                if (finish_build(p, s) && s.tess) g.PatchParameteri(GL_PATCH_VERTICES, 3);
                ++n;
            } else if (!s.fog_tried && build_fog_copy(p, s, true)) {
                s.checked = true;
                s.fog_tried = true;
                finish_build(p, s);
                ++nf;
            }
            continue;
        }
        if (on_spot && GetTickCount64() - t_start >= 40) { ++left; continue; }   // (the next frame's slice)
        s.checked = true;
        if (build(p, s)) {
            ++n;
        } else if (!s.fog_tried) {   // the air's and the water's copies of the others
            s.fog_tried = true;
            nf += build_fog_copy(p, s);
        }
    }
    g_ahead_left = left;
    if (left > 0) {
        s_n += n;
        s_nf += nf;
        g_ahead = false;   // (called again next frame)
        return;
    }
    if (on_spot) {
        n += s_n;
        nf += s_nf;
    }
    frox_build();   // the air's volume, the specks, the glowing animal eyes, and the picture's finish
    speck_build();
    eye_build();
    post_build();
    const unsigned long long ms_ahead = GetTickCount64() - (on_spot ? s_first : t_start);
    if (use_bg_precompile) {
        if (q_rooms + q_other > 0) {
            g_pc.active = true;
            g_pc.total = q_rooms + q_other;
            g_pc.done = 0;
            g_pc.rooms_total = q_rooms;
            g_pc.rooms_done = 0;
            g_pc.other_total = q_other;
            g_pc.other_done = 0;
            g_pc.t0 = GetTickCount64();
            g_pc.finished_at = 0;
            g_pc.tier = tier_now();
            g_pc.drawn_ok = false;
            log("rock: %d programs (%llu ms); %d room and %d other cached; precompiling %d (%d room, %d other) in background",
                progs, ms_ahead, n, nf, g_pc.total, q_rooms, q_other);
        } else {
            g_pc.active = false;
            g_pc.finished_at = 0;
            log("rock: %d programs (%llu ms); %d room copies and %d others loaded from cache (ready)", progs, ms_ahead, n, nf);
        }
        bg_pause(false);
    } else if (cache_only) {
        log("rock: %d programs (%llu ms); %d room copies and %d others loaded from cache (uncached compile on demand)",
            progs, ms_ahead, n, nf);
    } else {
        log("rock: %d programs (%llu ms); %d room copies and %d others started ahead", progs, ms_ahead, n, nf);
    }
}
void bg_poll() {
    if (!g_bg_ok || !g_bg) return;
    // Phase 1 -> Phase 2 barrier: while background workers are actively compiling shaders in Intel's ICD, avoid
    // calling glProgramBinary / warmup_program on the main thread (which blocks on Intel's global compiler lock and
    // stalls the window). Once all background jobs finish (active_jobs == 0), Phase 2 loads & warms 1 program/frame
    // at 1..120 ms each with zero lock contention and 100% responsive UI.
    if (g_pc.active && g_bg->active_jobs.load(std::memory_order_acquire) > 0) return;
    static unsigned long long s_last_load_frame = kNever;
    const unsigned long long cur_frame = frame_id();
    if (s_last_load_frame == cur_frame) return;
    const unsigned cur_gen = g_bg->done_gen.load(std::memory_order_acquire);
    if (!g_pc.active && cur_gen == g_bg->seen_gen) return;
    LARGE_INTEGER fq, start_t, now_t;
    QueryPerformanceFrequency(&fq);
    QueryPerformanceCounter(&start_t);
    bool all_checked = true;
    auto pc_step = [&](bool is_room) {
        if (!g_pc.active) return;
        ++g_pc.done;
        if (is_room) ++g_pc.rooms_done;
        else ++g_pc.other_done;
        if (g_pc.done >= g_pc.total) {
            g_pc.active = false;
            g_pc.finished_at = GetTickCount64();
            log("rock: shader precompile complete (%d / %d in %.1f s)", g_pc.done, g_pc.total,
                (g_pc.finished_at - g_pc.t0) / 1000.0);
        }
    };
    for (auto& kv : g_swaps) {
        Swap& s = kv.second;
        if (!s.bg_wait) continue;
        if (s.bg_gen != g_bg_gen) { s.bg_wait = false; continue; }
        const int sq = bg_key_state(s.bg_key_q);
        const int sg = s.bg_want_g ? bg_key_state(s.bg_key_g) : 1;
        const int sx = s.bg_want_x ? bg_key_state(s.bg_key_x) : 1;
        if (sq == 0 || sg == 0 || sx == 0) continue;
        s.bg_wait = false;
        const bool is_room = s.bg_tess;
        if (sq < 0) {
            std::string err;
            (void)bg_take_program(s.bg_key_q, &err);
            log("rock: program %u: background compile failed: %s", kv.first, err.empty() ? "unknown error" : err.c_str());
            pc_step(is_room);
            continue;
        }
        LARGE_INTEGER t0, t1;
        QueryPerformanceCounter(&t0);
        std::string err;
        GLuint q = bg_take_program(s.bg_key_q, &err);
        if (!q) {
            log("rock: program %u: loading background binary failed%s%s", kv.first,
                err.empty() ? "" : ": ", err.c_str());
            pc_step(is_room);
            continue;
        }
        GLuint qg = (s.bg_want_g && sg > 0) ? bg_take_program(s.bg_key_g) : 0;
        GLuint qx = (s.bg_want_x && sx > 0) ? bg_take_program(s.bg_key_x) : 0;
        s.pending = q;
        s.pending_g = qg;
        s.pending_x = qx;
        s.cached_q = true;
        s.cached_g = qg != 0;
        s.cached_x = qx != 0;
        s.p_tess = s.bg_tess;
        s.p_nogs_grass = s.bg_nogs;
        s.p_surface = s.bg_surface;
        s.p_tier = s.bg_tier;
        s.n_outs = s.bg_n_outs;
        s.n_vs = s.bg_n_vs;
        s.n_fs = s.bg_n_fs;
        memset(s.sh_q, 0, sizeof s.sh_q);
        memset(s.sh_x, 0, sizeof s.sh_x);
        memset(s.sh_g, 0, sizeof s.sh_g);
        if (finish_build(kv.first, s)) {
            if (s.tess) g.PatchParameteri(GL_PATCH_VERTICES, 3);
            // Warm up GPU pipeline ISA right now so the first real draw in-game never stalls on Intel Arc
            warmup_program(s.m.q, s.tess, false);
            if (s.g.q) warmup_program(s.g.q, true, true);
            if (s.x.q) warmup_program(s.x.q, !s.nogs_grass, s.nogs_grass);
        }
        pc_step(is_room);
        QueryPerformanceCounter(&t1);
        const double load_ms = 1000.0 * (t1.QuadPart - t0.QuadPart) / fq.QuadPart;
        const double wall_s = (GetTickCount64() - s.bg_started) / 1000.0;
        log("rock: program %u: its %s copy ready from background (%.1f ms load+warm, %.1f s background)",
            kv.first, s.tess ? "room" : "air / water", load_ms, wall_s);
        QueryPerformanceCounter(&now_t);
        s_last_load_frame = cur_frame;
        if (g_pc.active || s.tess || 1000.0 * (now_t.QuadPart - start_t.QuadPart) / fq.QuadPart > 8.0) {
            all_checked = false;
            break;
        }
    }
    if (all_checked) g_bg->seen_gen = cur_gen;
}
void ahead_finish(GLuint now_bound) {
    bg_poll();
    static ULONGLONG last = 0;
    const ULONGLONG t = GetTickCount64();
    if (t - last < 100) return;
    last = t;
    LARGE_INTEGER fq, start;
    QueryPerformanceFrequency(&fq);
    QueryPerformanceCounter(&start);
    for (auto& kv : g_swaps) {
        Swap& s = kv.second;
        if (kv.first == now_bound || !s.pending || !build_done(s)) continue;
        LARGE_INTEGER t0, t1;
        QueryPerformanceCounter(&t0);
        if (finish_build(kv.first, s) && s.tess) g.PatchParameteri(GL_PATCH_VERTICES, 3);
        QueryPerformanceCounter(&t1);
        log("rock: program %u: its %s copy finished ahead (%.0f ms)", kv.first, s.tess ? "room" : "air / water",
            1000.0 * (t1.QuadPart - t0.QuadPart) / fq.QuadPart);
        // the ones done, until 4 ms are spent (the rest next time): one each time made 56 copies from the disk
        // cache take 6 s
        if (1000.0 * (t1.QuadPart - start.QuadPart) / fq.QuadPart >= 4.0) return;
    }
}

// ------------------------------------------------------------------------------------------------ hooks
#include "rock_actor.inl"
void use_program(GLuint p) {
    CpuSpan span(CP_HOOKS);
    g_game_prog = p;
    g_cur = nullptr;
    tick();
    if (p && rock_mod.on && gl_ready()) {
        if (g_rebuild.exchange(false)) {
            CpuSpan c(CP_COMPILE);
            rebuild_all();
        }
        const unsigned long long fr = frame_id();
        const bool level_changed = g_base && level_number_now() != g_level.number;
        if (images::peeking()) {
            // another stage, looked at through the hall: its things are in place (rock_stage_look), the frame is not its
        } else if (g_level_tick_frame != fr || level_changed || g_weights_dirty.load(std::memory_order_relaxed)) {
            g_level_tick_frame = fr;
            CpuSpan lv(CP_LEVEL);
            level_tick();
        }
        if (!images::peeking() && (g_fog_tick_frame != fr || level_changed)) {
            g_fog_tick_frame = fr;
            fog_tick();
        }
        {
            CpuSpan c(CP_COMPILE);
            if (!g_ahead) ahead_start();
            ahead_finish(p);
        }
        Swap& s = g_swaps[p];
        {
        CpuSpan compiling(CP_COMPILE);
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
        if ((!s.m.q || s.tier != tier_now()) && !s.pending && !s.bg_wait && !s.fog_tried && g_fog_on) {   // not a room program: a cold-fog copy, if it draws the world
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
        }   // (compiling)
        if (s.town && !g_fog_on) s.town->m.sync = true;
        if (s.m.q && !s.tess && !g_fog_on) s.m.sync = true;   // the game's own draws while the fog is off: take its values again
        if (s.m.q && (s.tess || g_fog_on)) {
            Swap& use = s.skinned ? town_actor::choose(p,s) : s;
            g.UseProgram(use.m.q);
            prog_ready(p, use.m, use.tess);
            g_cur = &use;
            ++g_stat_binds;
            return;
        }
    }
    g.UseProgram(p);
}
bool g_later_waits = false, g_overlap = false;   // a finished picture has not been handed over yet (overlap.inl)
void later_peek();
void later_tell();
void RK_API hk_use_program(GLuint p) {
    if (g_later_waits) later_peek();
    if (shortage::spare(shortage::Picture, [p] { use_program(p); })) return;
    g_cur = nullptr;
    g.UseProgram(p);
}

void RK_API hk_delete_program(GLuint p) {
    auto it = g_swaps.find(p);
    if (it != g_swaps.end()) {
        Swap& s = it->second;
        if (g_cur == &s) g_cur = nullptr;
        drop_swap(s);
        g_swaps.erase(it);
    }
    g.DeleteProgram(p);
}

// A uniform the game sets on its program: kept there (for when ours is not used), into ours (bound), cached on CPU so
// froxel_pass never calls glGetUniform*, and forwarded to the grass program only when grass is active in this level.
// The game submits one 32-joint palette before the HD face and its small overlay.
// Keep it only for this program and frame, and put it back after each draw.
struct FacePalette {
    GLuint program=0;
    GLint location=-1;
    unsigned long long frame=0;
    bool head=false;
    float pose[96*4]{};
};
static FacePalette facePalette;
struct ToolRoot {
    GLuint program=0;
    unsigned long long frame=kNever;
    float joint[3]={};
} toolRoot;

void do_uniform4fv(GLint loc, GLsizei n, const GLfloat* v) {
    // One marked sway batch per corner. Update both copies through the
    // usual uniform path, even when the player changes graphics presets.
    float signal[4];
    if (n==1 && v && v[1]==-723.f && v[3]==965.f && v[2]>=0 && v[2]<780 &&
        g_level.number==0 && !eng::three() && g_base) {
        const auto timer=*reinterpret_cast<const uint32_t*>(g_base+tr1::RVA_LEVEL_TIMER);
        junctions::installed().store(tr1::rooms(),std::memory_order_relaxed);
        signal[0]=v[0]; signal[1]=v[1]; signal[2]=float(junctions::mask(int(timer%780)+int(v[2])));
        signal[3]=v[3];
        v=signal;
    }
    if (n==96 && v && g_cur && g_cur->skinned && hook_kept::has())
        toolRoot={g_game_prog,frame_id(),{v[3],v[7],v[11]}};
    if (n==96 && v && (acting::channel().on.load(std::memory_order_acquire) || grip::tool().load(std::memory_order_relaxed))) {
        facePalette.program=g_game_prog;
        facePalette.location=loc;
        facePalette.frame=frame_id();
        facePalette.head=false;
        std::memcpy(facePalette.pose,v,sizeof(facePalette.pose));
    }
    if (g_cur) {
        g.ProgramUniform4fv(g_game_prog, loc, n, v);
        Prog& m = g_cur->m;
        int l = mapped(m, loc);
        if (l >= 0) g.Uniform4fv(l, n, v);
        if (n > 0 && v) {
            if (loc >= 0 && loc == m.joints && n >= 3) town_actor::joints(m,v,n);
            for (int i = 0; i < 4; ++i) {
                if (loc == m.cam_p[i]) {
                    const int cnt = n < (4 - i) ? n : (4 - i);
                    memcpy(m.c_view + i * 4, v, static_cast<size_t>(cnt) * 4 * sizeof(float));
                    for (int k = 0; k < cnt; ++k) m.c_mask |= (1u << (i + k));
                    break;
                }
            }
            if (loc == m.cam_p[6]) {
                memcpy(m.c_lpos, v, 4 * sizeof(float));
                m.c_mask |= (1u << 6);
                if (m.turned) turn_lights(m);
            }
            if (loc == m.cam_p[7]) { memcpy(m.c_lcol, v, 4 * sizeof(float)); m.c_mask |= (1u << 7); }
        }
        const bool grass_active = g_grass.density > 0.0f && g_level.grass;
        if (g_cur->x.q) {
            if (grass_active) {
                if ((l = mapped(g_cur->x, loc)) >= 0) g.ProgramUniform4fv(g_cur->x.q, l, n, v);
            } else {
                g_cur->x.sync = true;
            }
        }
        if (g_cur->g.q) {
            if (grass_active) {
                if ((l = mapped(g_cur->g, loc)) >= 0) g.ProgramUniform4fv(g_cur->g.q, l, n, v);
            } else {
                g_cur->g.sync = true;
            }
        }
        return;
    }
    g.Uniform4fv(loc, n, v);
}
void RK_API hk_uniform4fv(GLint loc, GLsizei n, const GLfloat* v) {
    if (!shortage::spare(shortage::Picture, [&] { do_uniform4fv(loc, n, v); })) g.Uniform4fv(loc, n, v);
}

void do_uniform1iv(GLint loc, GLsizei n, const GLint* v) {
    if (g_cur) {
        g.ProgramUniform1iv(g_game_prog, loc, n, v);
        Prog& m = g_cur->m;
        int l = mapped(m, loc);
        if (l >= 0) g.Uniform1iv(l, n, v);
        if (n > 0 && v && loc == m.cam_p[8]) { m.c_shadow = v[0]; m.c_mask |= (1u << 8); }
        const bool grass_active = g_grass.density > 0.0f && g_level.grass;
        if (g_cur->x.q) {
            if (grass_active) {
                if ((l = mapped(g_cur->x, loc)) >= 0) g.ProgramUniform1iv(g_cur->x.q, l, n, v);
            } else {
                g_cur->x.sync = true;
            }
        }
        if (g_cur->g.q) {
            if (grass_active) {
                if ((l = mapped(g_cur->g, loc)) >= 0) g.ProgramUniform1iv(g_cur->g.q, l, n, v);
            } else {
                g_cur->g.sync = true;
            }
        }
        return;
    }
    g.Uniform1iv(loc, n, v);
}
void RK_API hk_uniform1iv(GLint loc, GLsizei n, const GLint* v) {
    if (!shortage::spare(shortage::Picture, [&] { do_uniform1iv(loc, n, v); })) g.Uniform1iv(loc, n, v);
}

void do_uniform_matrix4fv(GLint loc, GLsizei n, GLboolean tr, const GLfloat* v) {
    GLfloat far_m[16];
    if (n == 1 && v && (rock_mod.on || acting::lens().load()!=1.f)) v = far_proj(v, tr, far_m);
    if (g_cur) {
        g.ProgramUniformMatrix4fv(g_game_prog, loc, n, tr, v);
        Prog& m = g_cur->m;
        int l = mapped(m, loc);
        if (l >= 0) g.UniformMatrix4fv(l, n, tr, v);
        if (n > 0 && v && (loc == m.cam_p[4] || loc == m.cam_p[5])) {
            float* dst = loc == m.cam_p[4] ? m.c_proj : m.c_shm;
            if (!tr) memcpy(dst, v, 16 * sizeof(float));
            else for (int r0 = 0; r0 < 4; ++r0) for (int c0 = 0; c0 < 4; ++c0) dst[c0 * 4 + r0] = v[r0 * 4 + c0];
            m.c_mask |= (1u << (loc == m.cam_p[4] ? 4 : 5));
            if (m.turned && dst == m.c_shm) turn_lights(m);
        }
        const bool grass_active = g_grass.density > 0.0f && g_level.grass;
        if (g_cur->x.q) {
            if (grass_active) {
                if ((l = mapped(g_cur->x, loc)) >= 0) g.ProgramUniformMatrix4fv(g_cur->x.q, l, n, tr, v);
            } else {
                g_cur->x.sync = true;
            }
        }
        if (g_cur->g.q) {
            if (grass_active) {
                if ((l = mapped(g_cur->g, loc)) >= 0) g.ProgramUniformMatrix4fv(g_cur->g.q, l, n, tr, v);
            } else {
                g_cur->g.sync = true;
            }
        }
        return;
    }
    g.UniformMatrix4fv(loc, n, tr, v);
}
void RK_API hk_uniform_matrix4fv(GLint loc, GLsizei n, GLboolean tr, const GLfloat* v) {
    if (!shortage::spare(shortage::Picture, [&] { do_uniform_matrix4fv(loc, n, tr, v); })) g.UniformMatrix4fv(loc, n, tr, v);
}

// Persistent GPU ring buffers and once-per-frame reset compute shader for the zero-GS grass pipeline.
struct GrassGpu {
    bool tried = false, ok = false;
    GLuint p_reset = 0, ctrl_buf = 0, blade_buf = 0, vao = 0;
    GLint u_slot = -1;
    int frame_draws = 0;
    unsigned long long reset_frame = kNever;
};
GrassGpu g_grass_gpu;

const char* const kGrassResetCs = R"GLSL(#version 430 core
layout(local_size_x = 64) in;
struct RkIndirectCmd { uint count, instanceCount, first, baseInstance; };
layout(std430, binding = 6) buffer RkGrassCtrl {
    RkIndirectCmd rk_cmd[512];
    uint rk_head[2];
    float rk_thin; uint rk_peak;
    uint rk_idx[];
};
uniform vec4 uGrassSlot;
void main() {
    uint tid = gl_GlobalInvocationID.x;
    if (tid >= 128u) return;
    uint fs = uint(int(uGrassSlot.z + 0.5)) & 1u;
    if (tid == 0u && uGrassSlot.w > 0.5) {   // how many the last frame had, and what that says about this one's density
        // Retain peak demand across every batch, even after the 128 command slots wrap.
        uint most = rk_peak;
        rk_peak = 0u;
        float load = max(float(rk_head[1u - fs]) / (0.85 * float(RK_BLADES_FRAME)), float(most) / (0.85 * float(RK_BLADES_DRAW)));
        float thin = rk_thin > 0.01 && rk_thin <= 1.0 ? rk_thin : 1.0;
        if (load > 1.0) thin *= 0.93 / load;
        else if (load < 0.72) thin *= 1.005;
        rk_thin = clamp(thin, 0.02, 1.0);
    }
    uint s = fs * 128u + tid;
    rk_cmd[s].count = 5u;
    rk_cmd[s].instanceCount = 0u;
    rk_cmd[s].first = 0u;
    rk_cmd[s].baseInstance = 0u;
    if (tid == 0u && uGrassSlot.w > 0.5) rk_head[fs] = 0u;
}
)GLSL";

bool grass_gpu_build() {
    GrassGpu& gg = g_grass_gpu;
    if (gg.tried) return gg.ok;
    gg.tried = true;
    if (!g_grass_nogs_ok || !g.ClearBufferData) return false;
    std::string cs_src = kGrassResetCs;
    cs_src.insert(cs_src.find("layout(std430"), kBladeLimits);
    uint8_t key[32];
    const StageSrc st_cs[1] = {{GL_COMPUTE_SHADER_, &cs_src}};
    prog_cache_key(st_cs, 1, nullptr, key);
    gg.p_reset = prog_cache_load(key);
    if (!gg.p_reset) {
        GLuint cs = compile(GL_COMPUTE_SHADER_, cs_src, "grass reset compute shader", 0);
        if (!cs) return false;
        GLuint q = g.CreateProgram();
        g.AttachShader(q, cs);
        if (g_bin_cache_ok && g_src_salt.empty()) g.ProgramParameteri(q, GL_PROGRAM_BINARY_RETRIEVABLE_HINT_, 1);
        g.LinkProgram(q);
        GLint ok = 0;
        g.GetProgramiv(q, GL_LINK_STATUS, &ok);
        g.DetachShader(q, cs);
        g.DeleteShader(cs);
        if (!ok) { g.DeleteProgram(q); return false; }
        prog_cache_save(key, q);
        gg.p_reset = q;
    }
    gg.u_slot = g.GetUniformLocation(gg.p_reset, "uGrassSlot");
    if (!gg.ctrl_buf) {
        g.GenBuffers(1, &gg.ctrl_buf);
        g.BindBuffer(GL_SHADER_STORAGE_BUFFER_, gg.ctrl_buf);
        const ptrdiff_t sz = static_cast<ptrdiff_t>(512 * 4 + 4 + 2 * 128 * kBladesDraw) * static_cast<ptrdiff_t>(sizeof(uint32_t));
        g.BufferData(GL_SHADER_STORAGE_BUFFER_, sz, nullptr, GL_DYNAMIC_DRAW_);
        const GLuint empty = 0;
        g.ClearBufferData(GL_SHADER_STORAGE_BUFFER_, 0x8236, 0x8D94, 0x1405, &empty);
    }
    if (!gg.blade_buf) {
        g.GenBuffers(1, &gg.blade_buf);
        g.BindBuffer(GL_SHADER_STORAGE_BUFFER_, gg.blade_buf);
        g.BufferData(GL_SHADER_STORAGE_BUFFER_, static_cast<ptrdiff_t>(2) * kBladesFrame * 6 * 16, nullptr, GL_DYNAMIC_DRAW_);
    }
    g.BindBuffer(GL_SHADER_STORAGE_BUFFER_, 0);
    if (!gg.vao) g.GenVertexArrays(1, &gg.vao);
    gg.ok = true;
    return true;
}

// Resets all 128 indirect grass command slots of this frame in a single compute dispatch (co-dispatched with froxel_pass
// before 3D draws start, so Intel Arc never switches between 3D and Compute pipelines mid-frame).
bool grass_frame_reset(unsigned long long frame, bool issue_barrier, bool reset_head = true) {
    if (!g_grass_nogs_ok || g_grass.density <= 0.0f || !g_level.grass || !kTier[tier_now()].extras || (g_cut & 32))
        return false;
    if (!grass_gpu_build()) return false;
    GrassGpu& gg = g_grass_gpu;
    gg.reset_frame = frame;
    gg.frame_draws = 0;
    const float slot_v[4] = {0.0f, 0.0f, static_cast<float>(frame & 1ull), reset_head ? 1.0f : 0.0f};
    g.BindBufferBase(GL_SHADER_STORAGE_BUFFER_, 6, gg.ctrl_buf);
    g.BindBufferBase(GL_SHADER_STORAGE_BUFFER_, 7, gg.blade_buf);
    g.UseProgram(gg.p_reset);
    if (gg.u_slot >= 0) g.ProgramUniform4fv(gg.p_reset, gg.u_slot, 1, slot_v);
    g.DispatchCompute(2, 1, 1);
    if (issue_barrier) g.MemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT_);
    return true;
}

// Grass pass after an opaque room draw (specks and breath draw once per frame via specks_pass).
void extras_pass(Swap& s, GLsizei count, GLenum type, const void* idx) {
    if (!s.x.q || g_grass.density <= 0.0f || !g_level.grass) return;
    if (st().blend) return;   // (opaque room draws only)
    if (s.nogs_grass && s.g.q && grass_gpu_build()) {
        GrassGpu& gg = g_grass_gpu;
        const unsigned long long frame = frame_id();
        gp_mark(GP_GRASS);
        if (gg.reset_frame != frame) grass_frame_reset(frame, true, true);
        else if (gg.frame_draws >= 128) grass_frame_reset(frame, true, false);
        const int cur_slot = static_cast<int>((frame & 1ull) * 128ull) + gg.frame_draws++;
        const float slot_v[4] = {static_cast<float>(cur_slot), 0.0f, static_cast<float>(frame & 1ull), 0.0f};
        GLint vao = 0;
        g.GetIntegerv(0x85B5 /*GL_VERTEX_ARRAY_BINDING*/, &vao);
        g.BindBufferBase(GL_SHADER_STORAGE_BUFFER_, 6, gg.ctrl_buf);
        g.BindBufferBase(GL_SHADER_STORAGE_BUFFER_, 7, gg.blade_buf);
        // 1. Gather visible green blade roots via 3-vertex TCS + point_mode TES (no 32-vertex URB stall, no GS)
        g.UseProgram(s.g.q);
        prog_ready(g_game_prog, s.g, true);
        if (s.g.grass_slot >= 0) g.ProgramUniform4fv(s.g.q, s.g.grass_slot, 1, slot_v);
        g.Enable(GL_RASTERIZER_DISCARD_);
        g.DrawElements(GL_PATCHES, count, type, idx);
        g.Disable(GL_RASTERIZER_DISCARD_);
        g.MemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT_ | GL_COMMAND_BARRIER_BIT_);
        // 2. Draw all gathered 5-vertex triangle-strip blades in one indirect instanced draw (zero GS)
        g.UseProgram(s.x.q);
        prog_ready(g_game_prog, s.x, true);
        if (s.x.grass_slot >= 0) g.ProgramUniform4fv(s.x.q, s.x.grass_slot, 1, slot_v);
        g.BindVertexArray(gg.vao);
        g.BindBuffer(GL_DRAW_INDIRECT_BUFFER_, gg.ctrl_buf);
        g.DrawArraysIndirect(0x0005 /*GL_TRIANGLE_STRIP*/,
                             reinterpret_cast<const void*>(static_cast<uintptr_t>(cur_slot) * 16));
        g.BindBuffer(GL_DRAW_INDIRECT_BUFFER_, 0);
        g.BindVertexArray(static_cast<GLuint>(vao));
        gp_done();
        g.UseProgram(s.m.q);
        ++g_stat_ice;
        return;
    }
    g.UseProgram(s.x.q);
    prog_ready(g_game_prog, s.x, true);
    gp_mark(GP_GRASS);
    g.DrawElements(GL_PATCHES, count, type, idx);
    gp_done();
    g.UseProgram(s.m.q);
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
                 GL_RGBA16F_ = 0x881A, GL_HALF_FLOAT_ = 0x140B, GL_FRAMEBUFFER_COMPLETE_ = 0x8CD5,
                 GL_TEXTURE_BINDING_2D_ = 0x8069, GL_TEXTURE_COMPARE_MODE_ = 0x884C, GL_UNSIGNED_INT = 0x1405;
struct SceneCopy {
    GLuint fbo = 0, col = 0, dep = 0;
    int w = 0, h = 0;
    GLint last_fb = -1;
    GLenum fmt = 0;
    double t = -1;
    unsigned long long copied = kNever;
    bool ok = false, broken = false;
    GLint vp[4] = {};
};
SceneCopy g_sc;
void specks_pass();
bool copy_frame(SceneCopy& c);
bool scene_copy() {
    SceneCopy& c = g_sc;
    if (g_level.number!=0) {
        const double now=fog_seconds();
        if (now-c.t<0.003 && now>=c.t) return c.ok;
        c.t=now;
        return copy_frame(c);
    }
    // Depth, the ocean and water reflections must agree on which
    // opaque pass they sample even if one of the draws stalls the GPU.
    const auto frame = frame_id();
    if (c.copied == frame) return c.ok;
    c.copied = frame;
    return copy_frame(c);
}
// The game's framebuffer as drawn so far (colour and depth, the viewport's rectangle) into c's textures (made or
// remade at the viewport's size and the game's depth format).
bool copy_frame(SceneCopy& c) {
    c.ok = false;
    if (!g_ssr_ok || c.broken) return false;
    GLint vp[4] = {}, drawfb = 0, readfb = 0;
    g.GetIntegerv(GL_VIEWPORT_, vp);
    g.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING_, &drawfb);
    g.GetIntegerv(GL_READ_FRAMEBUFFER_BINDING_, &readfb);
    if (vp[2] < 16 || vp[3] < 16) return false;
    g.BindFramebuffer(GL_READ_FRAMEBUFFER_, static_cast<GLuint>(drawfb));
    auto restore = [&] {
        g.BindFramebuffer(GL_READ_FRAMEBUFFER_, static_cast<GLuint>(readfb));
        g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, static_cast<GLuint>(drawfb));
    };
    GLint rb = 0;
    g.GetIntegerv(GL_READ_BUFFER_, &rb);
    const bool need_probe = !c.fbo || c.w != vp[2] || c.h != vp[3] || c.last_fb != drawfb || !c.fmt;
    GLenum fmt = c.fmt;
    GLint ds = 0, ss = 0, ct = 0;
    if (need_probe) {
        for (int e = 0; e < 16 && g.GetError(); ++e) {}
        const GLenum att = drawfb ? GL_DEPTH_ATTACHMENT_ : GL_DEPTH_;
        g.GetFramebufferAttachmentParameteriv(GL_READ_FRAMEBUFFER_, att, GL_ATT_DEPTH_SIZE, &ds);
        g.GetFramebufferAttachmentParameteriv(GL_READ_FRAMEBUFFER_, att, GL_ATT_STENCIL_SIZE, &ss);
        g.GetFramebufferAttachmentParameteriv(GL_READ_FRAMEBUFFER_, att, GL_ATT_COMPONENT_TYPE, &ct);
        fmt = ds == 32 && ct == static_cast<GLint>(GL_FLOAT) ? (ss ? GL_DEPTH32F_STENCIL8_ : GL_DEPTH_COMPONENT32F_)
            : ds == 24 ? (ss ? GL_DEPTH24_STENCIL8_ : GL_DEPTH_COMPONENT24_)
            : ds == 16 ? GL_DEPTH_COMPONENT16_ : 0;
        if (!fmt) {
            log("rock: water reflections off: the game's depth buffer is %d bits (stencil %d, type %X), not one a copy can take",
                ds, ss, ct);
            c.broken = true;
            restore();
            return false;
        }
        c.last_fb = drawfb;
    }
    bool check_err = false;
    if (c.w != vp[2] || c.h != vp[3] || c.fmt != fmt || !c.fbo) {   // (re)made at the viewport's size
        check_err = true;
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
        // RGBA8 matches the game's 8-bit sRGB framebuffer storage at half the memory bandwidth of RGBA16F.
        g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(GL_RGBA8), vp[2], vp[3], 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_LINEAR));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_LINEAR));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        g.BindTexture(GL_TEXTURE_2D, c.dep);
        const bool st_att = fmt == GL_DEPTH24_STENCIL8_ || fmt == GL_DEPTH32F_STENCIL8_;
        const GLenum type = fmt == GL_DEPTH24_STENCIL8_ ? GL_UNSIGNED_INT_24_8_ : fmt == GL_DEPTH32F_STENCIL8_ ? GL_FLOAT_32_24_8_REV_
                          : fmt == GL_DEPTH_COMPONENT32F_ ? GL_FLOAT : GL_UNSIGNED_INT;
        g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(fmt), vp[2], vp[3], 0, st_att ? GL_DEPTH_STENCIL_ : GL_DEPTH_COMPONENT_, type,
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
        g.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER_, st_att ? GL_DEPTH_STENCIL_ATTACHMENT_ : GL_DEPTH_ATTACHMENT_, GL_TEXTURE_2D,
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
    // A blit is clipped by the scissor, and the game narrows it to a water room's portal rectangle while it draws the
    // water surfaces: the copy was fresh only there, stale everywhere else (the post pass then painted the stale
    // frames back over the screen, graded again each time: the hall of mirrors around the gym's pool). The whole
    // viewport, always.
    const GLboolean scissor_was = g.IsEnabled(0x0C11 /*GL_SCISSOR_TEST*/);
    if (scissor_was) g.Disable(0x0C11);
    g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, c.fbo);
    if (rb == GL_NONE_) g.ReadBuffer(drawfb ? GL_COLOR_ATTACHMENT0_ : GL_BACK_);
    const GLboolean enc = g.IsEnabled(0x8DB9 /*GL_FRAMEBUFFER_SRGB*/);   // (the bytes as they are: a blit from the sheet would decode them)
    if (enc) g.Disable(0x8DB9);
    g.BlitFramebuffer(vp[0], vp[1], vp[0] + vp[2], vp[1] + vp[3], 0, 0, vp[2], vp[3], 0x4000 /*colour*/, GL_NEAREST);
    g.BlitFramebuffer(vp[0], vp[1], vp[0] + vp[2], vp[1] + vp[3], 0, 0, vp[2], vp[3], 0x100 /*depth*/, GL_NEAREST);
    if (enc) g.Enable(0x8DB9);
    if (rb == GL_NONE_) g.ReadBuffer(GL_NONE_);
    if (scissor_was) g.Enable(0x0C11);
    restore();
    if (check_err) {
        const GLenum e = g.GetError();
        if (e) {
            log("rock: water reflections off: copying the scene gave GL error %X", e);
            c.broken = true;
            return false;
        }
    }
    memcpy(c.vp, vp, sizeof vp);
    c.ok = true;
    return true;
}

// The water surface's copy: the scene copy on units 6 and 7, blending one / one minus source alpha (the shader's
// alpha 0 adds light as the game's own does; alpha 1 is the whole water, reflected and refracted), then the game's
// state back.
void surface_draw(Prog& s, GLsizei count, GLenum type, const void* idx) {
    const bool ok = g_fog.reflect > 0.0f && scene_copy();
    GLint active = 0, b6 = 0, b7 = 0;
    const GlState& t = st();
    const bool blend = t.blend;
    const GLenum src = t.src, dst = t.dst;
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
    // (w: the game writes through sRGB conversion, so the copy holds encoded values: the shader decodes them)
    const float s2[4] = {ok ? 1.0f : 0.0f, g_fog.reflect, g_fog.reflect, ok && g.IsEnabled(0x8DB9) ? 1.0f : 0.0f};
    if (s.fog[26] >= 0) g.ProgramUniform4fv(s.q, s.fog[26], 1, s2);
    st_enable(GL_BLEND, true);
    st_blend_func(1, 0x0303);   // one, one minus source alpha
    g.DrawElements(GL_TRIANGLES, count, type, idx);
    st_blend_func(src, dst);
    if (!blend) st_enable(GL_BLEND, false);
    if (ok) {
        g.ActiveTexture(GL_TEXTURE0 + 6);
        g.BindTexture(GL_TEXTURE_2D, static_cast<GLuint>(b6));
        g.ActiveTexture(GL_TEXTURE0 + 7);
        g.BindTexture(GL_TEXTURE_2D, static_cast<GLuint>(b7));
        g.ActiveTexture(static_cast<GLenum>(active));
    }
}

// ------------------------------------------------------------------------------------------------ the air's volume
// The froxel volume (kFroxUse / kFroxScatter / kFroxIntegrate): made once a frame, just before the first draw of a
// program of ours that takes the air (the rooms come first), with that program's camera, main light and shadow map
// (our copy holds the game's values; the shadow map is bound where its sampler says). Its size per tier; 60 to 12000
// units from the eye. Our own small framebuffers, programs and an empty vertex array; the game's state put back.
struct FroxSize { int w, h, d; };
const FroxSize kFroxSize[Q_TIERS] = {{64, 36, 24}, {96, 54, 32}, {128, 72, 48}, {160, 90, 64}, {192, 108, 80}};
constexpr float kFroxNear = 60.0f, kFroxFar = 12000.0f;
constexpr GLenum GL_TEXTURE_3D_BINDING_ = 0x806A, GL_VERTEX_ARRAY_BINDING_ = 0x85B5, GL_SCISSOR_TEST_ = 0x0C11,
                 GL_MAX_TEXTURE_IMAGE_UNITS_ = 0x8872, GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS_ = 0x8B4D;
struct Frox {
    bool tried = false, ok = false;
    GLuint cs = 0;                        // single-pass O(D) compute shader (where supported, e.g. Intel Arc)
    GLuint scatter = 0, integrate = 0;    // fallback two-pass programs
    Prog sp;                              // the volume program's air uniforms (set_fog fills them)
    GLint s_ip = -1, s_d = -1, s_c = -1, s_view = -1, s_proj = -1, s_shm = -1, s_lpos = -1, s_lcol = -1, s_sh = -1;
    GLint i_s = -1, i_d = -1;
    GLuint tex_s = 0, tex_i = 0, fbo_s = 0, fbo_i = 0, vao = 0;
    int w = 0, h = 0, d = 0;
    unsigned long long frame = kNever;
    float view[16] = {}, shm[16] = {}, lpos[4] = {}, lcol[4] = {};   // camera view, shadow matrix and main light
    GLint shadow_unit = -1;
    GLuint shadow_tex = 0;
};
Frox g_fx;
const WideAir& wide_air() {
    static WideAir w = {};
    static unsigned long long at = ~0ull;
    const unsigned long long frame = frame_id();
    if (at == frame && !images::peeking()) return w;
    w = {};
    if (images::peeking()) { at = ~0ull; return w; }
    at = frame;
    const float clear = g_level.ok && g_level.number == 0 ? std::fabs(city_pass::town_clear(frame)) : 0.f;
    if (clear <= 1.f) return w;
    const float t = min(1.f, max(0.f, (g_fx.view[11] / 1024.f - 420.f) / 84.f));
    air::law(clear, false, w.thin);
    w.wide[0] = 2.f * (5120.f - g_fx.view[7]);
    w.wide[1] = t * t * (3.f - 2.f * t) * (1.f - g_far_in);
    return w;
}
// The shafts and the motes in the air hang on one lamp, the one the game gives the shadow. When Lara runs into the next room it
// takes another, within a picture, and all the air lit up at once (the owner's film of 23 December, 15.33 s). The new lamp's share
// comes in over half a second instead; a cut of the camera is a cut for the air, too.
struct ShaftLamp {
    float at[4] = {}, eye[3] = {}, share = 1.0f;
    double when = -1.0;
    void follow(const float* lamp, const float* view, double now) {
        const float cam[3] = {view[3], view[7], view[11]};
        const bool hangs = lamp[3] > 0.5f;       // (the place of a lamp is given from the eye, the way of the sun as it is)
        float p[4] = {lamp[0], lamp[1], lamp[2], lamp[3]}, moved = 0, went = 0;
        for (int i = 0; i < 3; ++i) {
            if (hangs) p[i] += cam[i];
            moved += (p[i] - at[i]) * (p[i] - at[i]);
            went += (cam[i] - eye[i]) * (cam[i] - eye[i]);
        }
        const bool other = p[3] != at[3] || moved > (hangs ? 400.0f * 400.0f : 0.09f);
        const bool cut = when < 0.0 || now - when > 0.25 || went > 1500.0f * 1500.0f;
        const float dt = static_cast<float>(now - when);
        if (other && cfg_testing())
            log("rock: the lamp of the shafts: %.0f %.0f %.0f (%.0f) to %.0f %.0f %.0f (%.0f)%s", at[0], at[1], at[2], at[3], p[0], p[1], p[2], p[3],
                cut ? ", a cut" : "");
        share = cut ? 1.0f : other ? 0.0f : (std::min)(1.0f, share + dt / 0.5f);
        memcpy(at, p, sizeof at);
        memcpy(eye, cam, sizeof eye);
        when = now;
    }
    float in() const { return share * share * (3.0f - 2.0f * share); }
} g_shaft_lamp;
float shaft_share() { return g_shaft_lamp.in(); }
float g_cam_proj[16] = {}, g_cam_ip[16] = {};   // the main camera's projection and its inverse, as last read
unsigned long long g_cam_frame = kNever;        // the frame they are of
// where the main camera's eye was, as last read (world)
bool far_eye(float* eye) {
    if (g_cam_frame == kNever) return false;
    for (int i = 0; i < 3; ++i) eye[i] = g_fx.view[4 * i + 3];
    return true;
}

// a 4 x 4 matrix (column major, as GL has it) inverted; false if it has none
bool invert4(const float* m, float* o) {
    float inv[16];
    inv[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] + m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
    inv[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] - m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
    inv[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] + m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
    inv[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] - m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
    inv[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] - m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
    inv[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] + m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
    inv[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] - m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
    inv[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] + m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
    inv[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] + m[5] * m[3] * m[14] + m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
    inv[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] - m[4] * m[3] * m[14] - m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
    inv[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] + m[4] * m[3] * m[13] + m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
    inv[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] - m[4] * m[2] * m[13] - m[12] * m[1] * m[6] + m[12] * m[2] * m[5];
    inv[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] - m[5] * m[3] * m[10] - m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
    inv[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] + m[4] * m[3] * m[10] + m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
    inv[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] - m[4] * m[3] * m[9] - m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
    inv[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] + m[4] * m[2] * m[9] + m[8] * m[1] * m[6] - m[8] * m[2] * m[5];
    const float det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
    if (fabsf(det) < 1e-30f) return false;
    for (int i = 0; i < 16; ++i) o[i] = inv[i] / det;
    return true;
}

// everything of the volume gone (a new tier or new cuts: it is made again)
void frox_reset() {
    Frox& f = g_fx;
    if (f.cs) g.DeleteProgram(f.cs);
    if (f.scatter) g.DeleteProgram(f.scatter);
    if (f.integrate) g.DeleteProgram(f.integrate);
    f.cs = f.scatter = f.integrate = 0;
    f.tried = f.ok = false;
    f.frame = kNever;
    g_frox_d[3] = 0.0f;
}

// The programs, textures and framebuffers, at the tier's size. Once (again after frox_reset); false if this GL cannot.
bool frox_build() {
    Frox& f = g_fx;
    if (f.tried) return f.ok;
    f.tried = true;
    GLint units = 0, combined = 0;
    g.GetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS_, &units);
    g.GetIntegerv(GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS_, &combined);
    const bool can_cs = g.DispatchCompute && g.BindImageTexture && g.MemoryBarrier && units > kFroxUnit && combined > kFroxUnit;
    if (!can_cs && (!g.GenVertexArrays || !g.BindVertexArray || !g.DrawArraysInstanced || !g.FramebufferTexture ||
                    !g.Viewport || !g.GenFramebuffers || !g.BindFramebuffer || !g.CheckFramebufferStatus ||
                    units <= kFroxScatterUnit || combined <= kFroxScatterUnit)) {
        log("rock: the air's volume cannot be made here (texture units %d / %d); no fog", units, combined);
        return false;
    }
    const int tier = tier_now();
    if (can_cs) {
        const std::string cs_src = "#version 430 core\n" + rk_defs(tier) + kShadowDecl +
                                   "uniform vec4 uViewMatrix[4];\nuniform mat4 uProjMatrix;\n" + kFog + kFroxAt + kFroxCsBody;
        uint8_t key[32];
        const StageSrc st_cs[1] = {{GL_COMPUTE_SHADER_, &cs_src}};
        prog_cache_key(st_cs, 1, nullptr, key);
        f.cs = prog_cache_load(key);
        if (!f.cs) {
            GLuint cs = compile(GL_COMPUTE_SHADER_, cs_src, "air volume compute shader", 0);
            if (cs) {
                GLuint q = g.CreateProgram();
                g.AttachShader(q, cs);
                if (g_bin_cache_ok && g_src_salt.empty()) g.ProgramParameteri(q, GL_PROGRAM_BINARY_RETRIEVABLE_HINT_, 1);
                g.LinkProgram(q);
                linked(q, "a pass of ours");
                GLint ok = 0;
                g.GetProgramiv(q, GL_LINK_STATUS, &ok);
                g.DetachShader(q, cs);
                g.DeleteShader(cs);
                if (ok) {
                    prog_cache_save(key, q);
                    f.cs = q;
                } else {
                    g.DeleteProgram(q);
                }
            }
        }
    }
    if (!f.cs) {
        if (!g.GenVertexArrays || !g.BindVertexArray || !g.DrawArraysInstanced || !g.FramebufferTexture || !g.Viewport ||
            !g.GenFramebuffers || !g.BindFramebuffer || !g.CheckFramebufferStatus || units <= kFroxScatterUnit ||
            combined <= kFroxScatterUnit)
            return false;
        const std::string vs_s = kFroxVs, gs_s = kFroxGs;
        auto program = [&](const std::string& fs_src, const char* what) -> GLuint {
            uint8_t key[32];
            const StageSrc st_p[3] = {{GL_VERTEX_SHADER, &vs_s}, {GL_GEOMETRY_SHADER, &gs_s}, {GL_FRAGMENT_SHADER, &fs_src}};
            prog_cache_key(st_p, 3, nullptr, key);
            if (GLuint qc = prog_cache_load(key)) return qc;
            GLuint vs = compile(GL_VERTEX_SHADER, vs_s, "air volume vertex shader", 0);
            GLuint gs = compile(GL_GEOMETRY_SHADER, gs_s, "air volume geometry shader", 0);
            GLuint fs = compile(GL_FRAGMENT_SHADER, fs_src, what, 0);
            if (!vs || !gs || !fs) {
                if (vs) g.DeleteShader(vs);
                if (gs) g.DeleteShader(gs);
                if (fs) g.DeleteShader(fs);
                return 0;
            }
            GLuint q = g.CreateProgram();
            g.AttachShader(q, vs);
            g.AttachShader(q, gs);
            g.AttachShader(q, fs);
            if (g_bin_cache_ok && g_src_salt.empty()) g.ProgramParameteri(q, GL_PROGRAM_BINARY_RETRIEVABLE_HINT_, 1);
            g.LinkProgram(q);
            linked(q, what);
            GLint ok = 0;
            g.GetProgramiv(q, GL_LINK_STATUS, &ok);
            if (!ok) {
                char msg[2048] = {};
                g.GetProgramInfoLog(q, sizeof msg - 1, nullptr, msg);
                if (!msg[0]) for (GLuint x : {vs, gs, fs}) { g.GetShaderInfoLog(x, sizeof msg - 1, nullptr, msg); if (msg[0]) break; }
                log("rock: the air volume's %s does not link: %s", what, msg);
            }
            for (GLuint x : {vs, gs, fs}) { g.DetachShader(q, x); g.DeleteShader(x); }
            if (!ok) { g.DeleteProgram(q); return 0; }
            prog_cache_save(key, q);
            return q;
        };
        f.scatter = program("#version 400 core\n" + rk_defs(tier) + kShadowDecl +
                            "uniform vec4 uViewMatrix[4];\nuniform mat4 uProjMatrix;\n" + kFog + kFroxAt + kFroxScatter, "pass 1 (the cells)");
        f.integrate = program(kFroxIntegrate, "pass 2 (from the eye)");
        if (!f.scatter || !f.integrate) return false;
        f.i_s = g.GetUniformLocation(f.integrate, "uFroxS");
        f.i_d = g.GetUniformLocation(f.integrate, "uFroxD");
    }
    const GLuint main_p = f.cs ? f.cs : f.scatter;
    fog_locations(main_p, f.sp);
    f.s_ip = g.GetUniformLocation(main_p, "uFroxIP");
    f.s_d = g.GetUniformLocation(main_p, "uFroxD");
    f.s_c = g.GetUniformLocation(main_p, "uFroxC");
    f.s_view = g.GetUniformLocation(main_p, "uViewMatrix");
    f.s_proj = g.GetUniformLocation(main_p, "uProjMatrix");
    f.s_shm = g.GetUniformLocation(main_p, "uShadowMatrix");
    f.s_lpos = g.GetUniformLocation(main_p, "uLightPos");
    f.s_lcol = g.GetUniformLocation(main_p, "uLightCol");
    f.s_sh = g.GetUniformLocation(main_p, "sShadow");
    const FroxSize sz = kFroxSize[tier];
    if (sz.w != f.w || sz.h != f.h || sz.d != f.d || !f.tex_i || (!f.cs && !f.tex_s)) {
        GLint active = 0, bound = 0, unpack = 0;
        g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
        g.GetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpack);
        if (unpack) g.BindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
        g.ActiveTexture(GL_TEXTURE0 + kFroxUnit);
        g.GetIntegerv(GL_TEXTURE_3D_BINDING_, &bound);
        for (GLuint* t : {&f.tex_s, &f.tex_i}) {
            if (f.cs && t == &f.tex_s) continue;
            if (!*t) g.GenTextures(1, t);
            g.BindTexture(GL_TEXTURE_3D, *t);
            g.TexImage3D(GL_TEXTURE_3D, 0, static_cast<GLint>(GL_RGBA16F_), sz.w, sz.h, sz.d, 0, GL_RGBA, GL_HALF_FLOAT_, nullptr);
            const GLint filt = t == &f.tex_i ? static_cast<GLint>(GL_LINEAR) : static_cast<GLint>(GL_NEAREST);
            g.TexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, filt);
            g.TexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, filt);
            g.TexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_CLAMP_TO_EDGE));
            g.TexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_CLAMP_TO_EDGE));
            g.TexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        }
        g.BindTexture(GL_TEXTURE_3D, static_cast<GLuint>(bound));
        if (unpack) g.BindBuffer(GL_PIXEL_UNPACK_BUFFER, static_cast<GLuint>(unpack));
        g.ActiveTexture(static_cast<GLenum>(active));
        if (!f.cs) {
            GLint drawfb = 0;
            g.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING_, &drawfb);
            bool complete = true;
            for (int i = 0; i < 2; ++i) {
                GLuint& fb = i ? f.fbo_i : f.fbo_s;
                if (!fb) g.GenFramebuffers(1, &fb);
                g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, fb);
                g.FramebufferTexture(GL_DRAW_FRAMEBUFFER_, GL_COLOR_ATTACHMENT0_, i ? f.tex_i : f.tex_s, 0);
                g.DrawBuffer(GL_COLOR_ATTACHMENT0_);
                complete = complete && g.CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER_) == GL_FRAMEBUFFER_COMPLETE_;
            }
            g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, static_cast<GLuint>(drawfb));
            if (!complete) {
                log("rock: the air's volume: its framebuffers are not complete; no fog");
                return false;
            }
        }
        f.w = sz.w;
        f.h = sz.h;
        f.d = sz.d;
    }
    if (!f.cs && !f.vao) g.GenVertexArrays(1, &f.vao);
    f.ok = true;
    log("rock: the air's volume: %d x %d x %d cells, %.0f to %.0f units from the eye (%s)", f.w, f.h, f.d, kFroxNear,
        kFroxFar, f.cs ? "single-pass compute" : "layered");
    return true;
}

// Binding 5 is private, next to the two grass blocks. Clear on the GPU only
// when needed. On resize, never let a failed allocation address an old buffer.
void sight_begin(Prog& cur, const GLint* vp, unsigned long long frame) {
    if (g_sight_target[3] <= 0.f || (g_cut & (1024 | 32768))) return;
    // rk_cover rejects every fragment outside this distance range.
    // Avoid clearing and reading a full-size buffer (32 MiB at UHD) there.
    const float dx = g_sight_target[0] - g_fx.view[3], dz = g_sight_target[2] - g_fx.view[11];
    const float d2 = dx*dx + dz*dz;
    if (d2 <= 700.f*700.f || d2 > 8192.f*8192.f) return;
    if (!eng::three() && bike_riding()) {
        const float share = float(*reinterpret_cast<const int32_t*>(g_base + tr1::RVA_FRAME_FRAC)) / 256.f;
        const float own = weather::driving_cover(weather::drawn(weather::channel().read(), share), g_fx.view[3], g_fx.view[11]);
        if (own <= 0.f) return;
        // rk_cover adds another 245 units of clearance at this endpoint.
        const float shift = own / std::sqrt(d2);
        g_sight_target[0] -= dx * shift;
        g_sight_target[2] -= dz * shift;
        g_sight_target[3] = -g_sight_target[3];
    }
    if (g_sight_storage) {
        if (vp[2] <= 0 || vp[3] <= 0 || vp[2] > 16384 || vp[3] > 16384 ||
            int64_t(vp[2]) * vp[3] > 33554432) return;
        const int count = vp[2] * vp[3];
        if (!g_sight_buffer) g.GenBuffers(1, &g_sight_buffer);
        if (!g_sight_buffer) return;
        g.MemoryBarrier(0x200u /*GL_BUFFER_UPDATE_BARRIER_BIT*/);
        g.BindBuffer(GL_SHADER_STORAGE_BUFFER_, g_sight_buffer);
        if (count != g_sight_pixels) {
            g.BufferData(GL_SHADER_STORAGE_BUFFER_, ptrdiff_t(count) * 4, nullptr, GL_DYNAMIC_DRAW_);
            if (g.GetError && g.GetError()) { g.BindBuffer(GL_SHADER_STORAGE_BUFFER_, 0); g_sight_pixels = 0; return; }
            g_sight_pixels = count;
            log("rock: sight layer %dx%d", vp[2], vp[3]);
        }
        const GLuint empty = 0xffffffffu;
        g.ClearBufferData(GL_SHADER_STORAGE_BUFFER_, 0x8236 /*R32UI*/, 0x8D94 /*RED_INTEGER*/, GL_UNSIGNED_INT, &empty);
        g.BindBufferBase(GL_SHADER_STORAGE_BUFFER_, 5, g_sight_buffer);
        g.BindBuffer(GL_SHADER_STORAGE_BUFFER_, 0);
    }
    for (int i = 0; i < 3; ++i) g_sight_target[i] -= g_fx.view[4*i + 3];
    g_sight_frame = frame;
    if (cur.sight >= 0) g.ProgramUniform4fv(cur.q, cur.sight, 1, g_sight_target);
}

// Once a frame, before the first draw of `cur` (a program of ours that takes the air).
void froxel_pass(Prog& cur) {
    Frox& f = g_fx;
    const unsigned long long frame = frame_id();
    if (f.frame == frame) return;
    if ((g_cut & 16) || !frox_build()) {
        f.frame = frame;
        g_frox_d[3] = 0.0f;
        return;
    }
    // A pass without camera uniforms can come first when the visible rooms
    // change. Let the next world draw supply this frame's camera in that case.
    if (cur.cam[0] < 0 || cur.cam[4] < 0) { g_frox_d[3] = 0.0f; return; }
    // Read camera & light uniforms from Prog's CPU cache (zero glGetUniform* synchronization calls in steady state).
    float view[16], proj[16], ip[16];
    if ((cur.c_mask & 0x0Fu) == 0x0Fu) memcpy(view, cur.c_view, sizeof view);
    else for (int i = 0; i < 4; ++i) g.GetUniformfv(cur.q, cur.cam[i], view + i * 4);
    if (cur.c_mask & (1u << 4)) memcpy(proj, cur.c_proj, sizeof proj);
    else g.GetUniformfv(cur.q, cur.cam[4], proj);
    if (!invert4(proj, ip)) { g_frox_d[3] = 0.0f; return; }
    f.frame = frame;
    memcpy(f.view, view, sizeof view);
    memcpy(g_cam_proj, proj, sizeof proj);
    memcpy(g_cam_ip, ip, sizeof ip);
    g_cam_frame = frame;
    if (!eng::three() && testctl::camera_samples().load(std::memory_order_relaxed) > 0) {
        LARGE_INTEGER q;
        QueryPerformanceCounter(&q);
        log("viewtrace %lld %d %.3f %.3f %.3f %.5f %.5f %.5f %.7f %.7f %.4f %.4f %.4f %.4f", q.QuadPart,
            *reinterpret_cast<int32_t*>(g_base + tr1::RVA_FRAME_FRAC),
            view[3], view[7], view[11], view[2], view[6], view[10], proj[0],proj[5],
            home_night::frame.rain.rate,home_night::frame.snowfall,g_far_in,home_night::frame.cover);
    }
    {   // (once a level: where the game's projection clips, near and far; column-major, [10] -(f+n)/(f-n), [14] -2fn/(f-n))
        static int proj_level = -1000;
        if (g_level.ok && g_level.number != proj_level) {
            proj_level = g_level.number;
            const float a = proj[10], b = proj[14];
            log("rock: the camera's projection: near %.1f, far %.1f (%.5f %.2f %.2f %.2f)", b / (a - 1.0f),
                b / (a + 1.0f), a, b, proj[11], proj[15]);
        }
    }
    const bool shadow = cur.cam[5] >= 0 && cur.cam[6] >= 0 && cur.cam[7] >= 0 && cur.cam[8] >= 0;
    if (shadow) {
        if ((cur.c_mask & 0x1E0u) == 0x1E0u) {
            memcpy(f.shm, cur.c_shm, sizeof f.shm);
            memcpy(f.lpos, cur.c_lpos, sizeof f.lpos);
            memcpy(f.lcol, cur.c_lcol, sizeof f.lcol);
            f.shadow_unit = cur.c_shadow;
        } else {
            g.GetUniformfv(cur.q, cur.cam[5], f.shm);
            g.GetUniformfv(cur.q, cur.cam[6], f.lpos);
            g.GetUniformfv(cur.q, cur.cam[7], f.lcol);
            g.GetUniformiv(cur.q, cur.cam[8], &f.shadow_unit);
        }
    }
    if (shadow) g_shaft_lamp.follow(f.lpos, f.view, fog_seconds());
    gp_mark(GP_FROX);
    card::part(card::Froxels);
    GLint active = 0, vp[4] = {};
    g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
    g.GetIntegerv(GL_VIEWPORT_, vp);
    if (f.shadow_unit >= 0) {
        g.ActiveTexture(GL_TEXTURE0 + f.shadow_unit);
        GLint stex = 0;
        g.GetIntegerv(0x8C1D /*GL_TEXTURE_BINDING_2D_ARRAY*/, &stex);
        if (stex > 0) f.shadow_tex = static_cast<GLuint>(stex);
    }
    const float D[4] = {kFroxNear, logf((g_halogen ? 22000.f : kFroxFar) / kFroxNear), static_cast<float>(f.d), 1.0f};
    // (z w: a cell's width and height 1 unit from the eye, from the projection's scale on x and y)
    const float sx = fabsf(proj[0]), sy = fabsf(proj[5]);
    const float C[4] = {static_cast<float>(f.w), static_cast<float>(f.h), sx > 1e-6f ? 2.0f / (sx * f.w) : 0.0f,
                        sy > 1e-6f ? 2.0f / (sy * f.h) : 0.0f};
    if (f.cs) {
        g.UseProgram(f.cs);
        set_fog(f.sp);
        if (!shadow && f.shadow_unit < 0 && f.sp.fog[9] >= 0) {
            const float none[4] = {0, 0, 0, 0};
            g.ProgramUniform4fv(f.cs, f.sp.fog[9], 1, none);
        }
        g.ProgramUniformMatrix4fv(f.cs, f.s_ip, 1, 0, ip);
        g.ProgramUniform4fv(f.cs, f.s_d, 1, D);
        g.ProgramUniform4fv(f.cs, f.s_c, 1, C);
        g.ProgramUniform4fv(f.cs, f.s_view, 4, view);
        if (f.s_proj >= 0) g.ProgramUniformMatrix4fv(f.cs, f.s_proj, 1, 0, proj);
        g.ProgramUniformMatrix4fv(f.cs, f.s_shm, 1, 0, f.shm);
        g.ProgramUniform4fv(f.cs, f.s_lpos, 1, f.lpos);
        g.ProgramUniform4fv(f.cs, f.s_lcol, 1, f.lcol);
        if (f.shadow_unit >= 0 && f.s_sh >= 0) g.ProgramUniform1iv(f.cs, f.s_sh, 1, &f.shadow_unit);
        g.BindImageTexture(0, f.tex_i, 0, 1, 0, 0x88B9 /*GL_WRITE_ONLY*/, GL_RGBA16F_);
        g.DispatchCompute(static_cast<GLuint>((f.w + 7) / 8), static_cast<GLuint>((f.h + 7) / 8), 1);
        const bool gr_rst = grass_frame_reset(frame, false, true);
        g.MemoryBarrier(0x00000008u /*GL_TEXTURE_FETCH_BARRIER_BIT*/ | (gr_rst ? GL_SHADER_STORAGE_BARRIER_BIT_ : 0u));
        g.ActiveTexture(GL_TEXTURE0 + kFroxUnit);
        g.BindTexture(GL_TEXTURE_3D, f.tex_i);
        g.ActiveTexture(static_cast<GLenum>(active));
        g.UseProgram(cur.q);
    } else {
        GLint drawfb = 0, vao = 0;
        g.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING_, &drawfb);
        g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_, &vao);
        const GLboolean scissor = g.IsEnabled(GL_SCISSOR_TEST_);
        const GlState& t = st();
        const bool blend = t.blend, cull = t.cull;
        if (blend) st_enable(GL_BLEND, false);
        if (cull) st_enable(GL_CULL_FACE, false);
        if (scissor) g.Disable(GL_SCISSOR_TEST_);
        g.BindVertexArray(f.vao);
        g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, f.fbo_s);
        g.Viewport(0, 0, f.w, f.h);
        g.UseProgram(f.scatter);
        set_fog(f.sp);
        if (!shadow && f.shadow_unit < 0 && f.sp.fog[9] >= 0) {
            const float none[4] = {0, 0, 0, 0};
            g.ProgramUniform4fv(f.scatter, f.sp.fog[9], 1, none);
        }
        g.ProgramUniformMatrix4fv(f.scatter, f.s_ip, 1, 0, ip);
        g.ProgramUniform4fv(f.scatter, f.s_d, 1, D);
        g.ProgramUniform4fv(f.scatter, f.s_c, 1, C);
        g.ProgramUniform4fv(f.scatter, f.s_view, 4, view);
        g.ProgramUniformMatrix4fv(f.scatter, f.s_proj, 1, 0, proj);
        g.ProgramUniformMatrix4fv(f.scatter, f.s_shm, 1, 0, f.shm);
        g.ProgramUniform4fv(f.scatter, f.s_lpos, 1, f.lpos);
        g.ProgramUniform4fv(f.scatter, f.s_lcol, 1, f.lcol);
        if (f.shadow_unit >= 0) g.ProgramUniform1iv(f.scatter, f.s_sh, 1, &f.shadow_unit);
        g.DrawArraysInstanced(GL_TRIANGLES, 0, 3, f.d);
        g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, f.fbo_i);
        g.ActiveTexture(GL_TEXTURE0 + kFroxScatterUnit);
        g.BindTexture(GL_TEXTURE_3D, f.tex_s);
        g.UseProgram(f.integrate);
        const GLint su = kFroxScatterUnit;
        g.ProgramUniform1iv(f.integrate, f.i_s, 1, &su);
        g.ProgramUniform4fv(f.integrate, f.i_d, 1, D);
        g.DrawArraysInstanced(GL_TRIANGLES, 0, 3, f.d);
        g.ActiveTexture(GL_TEXTURE0 + kFroxUnit);
        g.BindTexture(GL_TEXTURE_3D, f.tex_i);
        g.ActiveTexture(static_cast<GLenum>(active));
        g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, static_cast<GLuint>(drawfb));
        g.Viewport(vp[0], vp[1], vp[2], vp[3]);
        g.BindVertexArray(static_cast<GLuint>(vao));
        g.UseProgram(cur.q);
        if (scissor) g.Enable(GL_SCISSOR_TEST_);
        if (cull) st_enable(GL_CULL_FACE, true);
        if (blend) st_enable(GL_BLEND, true);
    }
    gp_done();
    for (int i = 0; i < 4; ++i) g_frox_o[i] = static_cast<float>(vp[i]);
    memcpy(g_frox_d, D, sizeof D);
    sight_begin(cur, vp, frame);
    if (cur.fog[28] >= 0) g.ProgramUniform4fv(cur.q, cur.fog[28], 1, g_frox_o);
    if (cur.fog[29] >= 0) g.ProgramUniform4fv(cur.q, cur.fog[29], 1, g_frox_d);
}

// ------------------------------------------------------------------------------------------------ specks and breath
struct SpeckPass {
    bool tried = false, ok = false;
    GLuint prog = 0, vao = 0;
    Prog sp;
    GLint u_view = -1, u_proj = -1, u_shm = -1, u_lpos = -1, u_lcol = -1, u_sh = -1, u_floor = -1;
    unsigned long long done = kNever;
};
SpeckPass g_sp;

void speck_reset() {
    if (g_sp.prog) { g.DeleteProgram(g_sp.prog); g_sp.prog = 0; }
    g_sp.tried = g_sp.ok = false;
    g_sp.done = kNever;
}

bool speck_build() {
    SpeckPass& s = g_sp;
    if (s.tried) return s.ok;
    s.tried = true;
    if (!g.GenVertexArrays || !g.BindVertexArray || !g.DrawArraysInstanced) return false;
    const int tier = tier_now();
    if (!kTier[tier].extras) return false;
    const std::string vs_src = "#version 400 core\n" + rk_defs(tier) + kNoise + kShadowDecl +
                               "uniform vec4 uViewMatrix[4];\nuniform mat4 uProjMatrix;\n" + kFog + kSpeckVsBody;
    const std::string fs_src = kSpeckFs;
    uint8_t key[32];
    const StageSrc st_p[2] = {{GL_VERTEX_SHADER, &vs_src}, {GL_FRAGMENT_SHADER, &fs_src}};
    prog_cache_key(st_p, 2, nullptr, key);
    s.prog = prog_cache_load(key);
    if (!s.prog) {
        GLuint vs = compile(GL_VERTEX_SHADER, vs_src, "specks vertex shader", 0);
        GLuint fs = vs ? compile(GL_FRAGMENT_SHADER, fs_src, "specks pixel shader", 0) : 0;
        if (!fs) {
            if (vs) g.DeleteShader(vs);
            return false;
        }
        GLuint q = g.CreateProgram();
        g.AttachShader(q, vs);
        g.AttachShader(q, fs);
        if (g_bin_cache_ok && g_src_salt.empty()) g.ProgramParameteri(q, GL_PROGRAM_BINARY_RETRIEVABLE_HINT_, 1);
        g.LinkProgram(q);
        linked(q, "a pass of ours");
        GLint ok = 0;
        g.GetProgramiv(q, GL_LINK_STATUS, &ok);
        if (!ok) {
            char msg[2048] = {};
            g.GetProgramInfoLog(q, sizeof msg - 1, nullptr, msg);
            log("rock: the specks program does not link: %s", msg);
        }
        g.DetachShader(q, vs); g.DeleteShader(vs);
        g.DetachShader(q, fs); g.DeleteShader(fs);
        if (!ok) { g.DeleteProgram(q); return false; }
        prog_cache_save(key, q);
        s.prog = q;
    }
    fog_locations(s.prog, s.sp);
    s.u_view = g.GetUniformLocation(s.prog, "uViewMatrix");
    s.u_proj = g.GetUniformLocation(s.prog, "uProjMatrix");
    s.u_shm = g.GetUniformLocation(s.prog, "uShadowMatrix");
    s.u_lpos = g.GetUniformLocation(s.prog, "uLightPos");
    s.u_lcol = g.GetUniformLocation(s.prog, "uLightCol");
    s.u_sh = g.GetUniformLocation(s.prog, "sShadow");
    s.u_floor = g.GetUniformLocation(s.prog, "uSpeckFloor");
    if (!s.vao) g.GenVertexArrays(1, &s.vao);
    s.ok = true;
    return true;
}

void specks_pass() {
    SpeckPass& s = g_sp;
    const unsigned long long frame = frame_id();
    if (s.done == frame || g_cam_frame != frame) return;
    s.done = frame;
    if (!g_fog_on || (g_cut & 32) || !kTier[tier_now()].extras || !g_speck_floor_tex) return;
    float amount = 0.0f, bright = 1.0f;
    speck_amounts(air_of(g_level.number), &amount, &bright);
    bool breath = false;
    {
        std::lock_guard<std::mutex> lock(g_breath_mx);
        breath = g_breath.on;
    }
    if (amount <= 0.0f && !breath) return;
    if (!speck_build()) return;
    gp_mark(GP_SPECKS);
    GLint vao = 0, active = 0, prog = 0, b18 = 0, bsh = 0;
    g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_, &vao);
    g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
    g.GetIntegerv(0x8B8D /*GL_CURRENT_PROGRAM*/, &prog);
    g.ActiveTexture(GL_TEXTURE0 + 18 /*kPostUnit*/);
    g.GetIntegerv(GL_TEXTURE_BINDING_2D_, &b18);
    g.BindTexture(GL_TEXTURE_2D, g_speck_floor_tex);
    const bool rebind_sh = g_fx.shadow_unit >= 0 && g_fx.shadow_tex != 0;
    if (rebind_sh) {
        g.ActiveTexture(GL_TEXTURE0 + g_fx.shadow_unit);
        g.GetIntegerv(0x8C1D /*GL_TEXTURE_BINDING_2D_ARRAY*/, &bsh);
        if (static_cast<GLuint>(bsh) != g_fx.shadow_tex) g.BindTexture(0x8C1A /*GL_TEXTURE_2D_ARRAY*/, g_fx.shadow_tex);
    }
    const GLboolean depth_test = g.IsEnabled(0x0B71 /*GL_DEPTH_TEST*/);
    const GlState& t = st();
    const bool blend = t.blend, cull = t.cull, depth_write = t.depth_write;
    const GLenum src = t.src, dst = t.dst;
    if (!depth_test) g.Enable(0x0B71 /*GL_DEPTH_TEST*/);
    st_enable(GL_BLEND, true);
    st_blend_func(1, 1);   // GL_ONE, GL_ONE
    st_depth_mask(false);
    if (cull) st_enable(GL_CULL_FACE, false);
    g.BindVertexArray(s.vao);
    g.UseProgram(s.prog);
    set_fog(s.sp);
    const GLint u18 = 18;
    if (s.u_floor >= 0) g.ProgramUniform1iv(s.prog, s.u_floor, 1, &u18);
    if (s.u_view >= 0) g.ProgramUniform4fv(s.prog, s.u_view, 4, g_fx.view);
    if (s.u_proj >= 0) g.ProgramUniformMatrix4fv(s.prog, s.u_proj, 1, 0, g_cam_proj);
    if (s.u_shm >= 0) g.ProgramUniformMatrix4fv(s.prog, s.u_shm, 1, 0, g_fx.shm);
    if (s.u_lpos >= 0) g.ProgramUniform4fv(s.prog, s.u_lpos, 1, g_fx.lpos);
    {
        const float k = g_shaft_lamp.in(), lit[4] = {g_fx.lcol[0] * k, g_fx.lcol[1] * k, g_fx.lcol[2] * k, g_fx.lcol[3]};
        if (s.u_lcol >= 0) g.ProgramUniform4fv(s.prog, s.u_lcol, 1, lit);
    }
    if (g_fx.shadow_unit >= 0 && s.u_sh >= 0) g.ProgramUniform1iv(s.prog, s.u_sh, 1, &g_fx.shadow_unit);
    const GLsizei instances = amount > 0.0f ? (5 + 48 * 48 * 2 * 2) : 5;
    g.DrawArraysInstanced(0x0005 /*GL_TRIANGLE_STRIP*/, 0, 4, instances);
    if (rebind_sh && static_cast<GLuint>(bsh) != g_fx.shadow_tex) {
        g.ActiveTexture(GL_TEXTURE0 + g_fx.shadow_unit);
        g.BindTexture(0x8C1A /*GL_TEXTURE_2D_ARRAY*/, static_cast<GLuint>(bsh));
    }
    g.ActiveTexture(GL_TEXTURE0 + 18 /*kPostUnit*/);
    g.BindTexture(GL_TEXTURE_2D, static_cast<GLuint>(b18));
    g.ActiveTexture(static_cast<GLenum>(active));
    g.BindVertexArray(static_cast<GLuint>(vao));
    g.UseProgram(static_cast<GLuint>(prog));
    if (cull) st_enable(GL_CULL_FACE, true);
    st_depth_mask(depth_write);
    st_blend_func(src, dst);
    if (!blend) st_enable(GL_BLEND, false);
    if (!depth_test) g.Disable(0x0B71 /*GL_DEPTH_TEST*/);
    gp_done();
    ++g_stat_ice;
}

// ------------------------------------------------------------------------------------------------ glowing animal eyes
// Living animal / beast enemies (wolves, bears, bats, lions, panthers, crocs, gorillas, rats, raptors, T-Rex, mutants)
// get eerie glowing tapetum-lucidum eyes in dark caves that blaze brighter when Lara's chest flashlight sweeps across
// them. Drawn in 1 depth-tested additive instanced billboard pass right before post_pass() so bloom catches them.
constexpr int kMaxEyes = 64;
struct EyeSample {
    float p[4];   // xyz world pos, w billboard radius
    float d[4];   // xyz head facing unit dir, w shimmer phase
    float c[4];   // rgb eye colour, w base gain
};
std::mutex g_eyes_mx;
EyeSample g_eyes_buf[kMaxEyes];
int g_eyes_count = 0;
int8_t g_eye_head[256] = {};   // -2 unknown, -1 none, >=0 head mesh index
uint8_t* g_eyes_level = nullptr;

struct EyeSpec { bool ok; float r, g, b; float sep, fwd, up, sz; };
EyeSpec animal_eye_spec(int16_t obj) {
    switch (obj) {
    case 7:  return {true, 1.00f, 0.80f, 0.20f, 0.33f, 0.68f, 0.16f, 13.0f};   // wolf
    case 8:  return {true, 1.00f, 0.54f, 0.14f, 0.29f, 0.70f, 0.18f, 16.0f};   // bear
    case 9:  return {true, 1.00f, 0.16f, 0.10f, 0.28f, 0.58f, 0.08f, 10.0f};   // bat
    case 10:
    case 11: return {true, 0.70f, 1.00f, 0.18f, 0.35f, 0.52f, 0.26f, 14.0f};   // crocodile
    case 12:
    case 13:
    case 14: return {true, 1.00f, 0.86f, 0.24f, 0.33f, 0.70f, 0.17f, 15.0f};   // lion / lioness / panther
    case 15: return {true, 1.00f, 0.44f, 0.14f, 0.28f, 0.66f, 0.18f, 15.0f};   // gorilla
    case 16:
    case 17: return {true, 1.00f, 0.20f, 0.10f, 0.30f, 0.60f, 0.14f,  9.0f};   // rat
    case 18: return {true, 1.00f, 0.66f, 0.12f, 0.35f, 0.54f, 0.24f, 28.0f};   // T-Rex
    case 19: return {true, 0.80f, 1.00f, 0.18f, 0.34f, 0.60f, 0.20f, 16.0f};   // raptor
    case 20:
    case 21:
    case 22:
    case 23:
    case 24:
    case 25: return {true, 1.00f, 0.28f, 0.12f, 0.30f, 0.66f, 0.16f, 15.0f};   // Atlantean beasts / mummy / centaur
    default: return {false, 0, 0, 0, 0, 0, 0, 0};
    }
}

int eye_head_mesh(int16_t obj) {
    if (obj < 0 || obj >= 256) return 0;
    if (g_eye_head[obj] != -2) return g_eye_head[obj] >= 0 ? g_eye_head[obj] : 0;
    int head = 0;
    const uint8_t* o = g_base + tr1::RVA_OBJECTS + static_cast<size_t>(obj) * tr1::OBJECT_STRIDE;
    const int n = *reinterpret_cast<const int16_t*>(o + tr1::OBJECT_NMESHES);
    const int32_t* bones = *reinterpret_cast<const int32_t* const*>(g_base + tr1::RVA_BONES_PTR);
    if (n >= 2 && n <= 32 && bones) {
        const int32_t* b = bones + *reinterpret_cast<const int32_t*>(o + tr1::OBJECT_BONE_INDEX);
        for (int i = 1; i < n; ++i) {
            const uint32_t f = static_cast<uint32_t>(b[(i - 1) * 4]);
            if (f & 0x1C) head = i;
        }
    }
    g_eye_head[obj] = static_cast<int8_t>(head);
    return head;
}

int eyes_collect(EyeSample tmp[kMaxEyes]) {
    if (eng::two() || eng::three()) return 0;                            // (whose eyes shine is known by the first game's numbers)
    __try {
        uint8_t* lara = tr1::lara_item();
        if (lara != g_eyes_level) {
            g_eyes_level = lara;
            memset(g_eye_head, -2, sizeof g_eye_head);
        }
        if (!lara) return 0;
        uint8_t* items = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ITEMS_PTR);
        if (!items) return 0;
        using GetSpheresFn = int(__fastcall*)(uint8_t*, int32_t(*)[4], int);
        auto get_spheres = reinterpret_cast<GetSpheresFn>(g_base + tr1::RVA_GET_SPHERES);
        int cnt = 0;
        int16_t idx = *reinterpret_cast<const int16_t*>(g_base + tr1::RVA_NEXT_ITEM_ACTIVE);
        for (int guard = 0; idx >= 0 && guard < 512 && cnt + 2 <= kMaxEyes; ++guard) {
            uint8_t* it = items + static_cast<size_t>(idx) * tr1::ITEM_STRIDE;
            const int16_t next_idx = *reinterpret_cast<const int16_t*>(it + tr1::ITEM_NEXT_ACTIVE);
            const int16_t obj = *reinterpret_cast<const int16_t*>(it + tr1::ITEM_OBJECT);
            const int16_t hp = *reinterpret_cast<const int16_t*>(it + tr1::ITEM_HITPOINTS);
            const uint16_t flags = *reinterpret_cast<const uint16_t*>(it + tr1::ITEM_FLAGS);
            const EyeSpec sp = animal_eye_spec(obj);
            if (sp.ok && hp > 0 && (flags & tr1::ITEM_STATUS_MASK) != tr1::ITEM_STATUS_MASK) {
                const int hm = eye_head_mesh(obj);
                int32_t sph[32][4] = {};
                const int ns = get_spheres(it, sph, 1);
                if (ns > hm && sph[hm][3] > 8 && sph[hm][3] < 2000) {
                    const float hx = static_cast<float>(sph[hm][0]);
                    const float hy = static_cast<float>(sph[hm][1]);
                    const float hz = static_cast<float>(sph[hm][2]);
                    const float hr = static_cast<float>(sph[hm][3]);
                    const float yaw = static_cast<float>(*reinterpret_cast<const int16_t*>(it + tr1::ITEM_ROT_Y)) *
                                      (6.2831853f / 65536.0f);
                    float fx = sinf(yaw), fy = 0.0f, fz = cosf(yaw);
                    if (hm > 0 && ns > 0) {
                        const float dx = hx - static_cast<float>(sph[0][0]);
                        const float dz = hz - static_cast<float>(sph[0][2]);
                        const float dl = hypotf(dx, dz);
                        if (dl > 16.0f) {
                            const float bx = dx / dl, bz = dz / dl;
                            if (bx * fx + bz * fz > 0.25f) {
                                fx = fx * 0.65f + bx * 0.35f;
                                fz = fz * 0.65f + bz * 0.35f;
                                const float fl = hypotf(fx, fz);
                                if (fl > 1e-4f) { fx /= fl; fz /= fl; }
                            }
                        }
                    }
                    const float rx = fz, rz = -fx;
                    const float fwd_off = sp.fwd * hr + 16.0f;
                    const float sep_off = sp.sep * hr;
                    const float up_off = sp.up * hr;
                    const float phase = static_cast<float>(idx) * 1.73f;
                    for (int side = -1; side <= 1; side += 2) {
                        EyeSample& e = tmp[cnt++];
                        e.p[0] = hx + fx * fwd_off + rx * (sep_off * static_cast<float>(side));
                        e.p[1] = hy - up_off;
                        e.p[2] = hz + fz * fwd_off + rz * (sep_off * static_cast<float>(side));
                        e.p[3] = sp.sz;
                        e.d[0] = fx; e.d[1] = fy; e.d[2] = fz; e.d[3] = phase;
                        e.c[0] = sp.r; e.c[1] = sp.g; e.c[2] = sp.b; e.c[3] = 1.0f;
                    }
                }
            }
            idx = next_idx;
        }
        return cnt;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

void eyes_post() {
    if (!rock_mod.on || !g_base) return;
    EyeSample tmp[kMaxEyes];
    const int cnt = eyes_collect(tmp);
    std::lock_guard<std::mutex> lk(g_eyes_mx);
    g_eyes_count = cnt;
    if (cnt > 0) memcpy(g_eyes_buf, tmp, static_cast<size_t>(cnt) * sizeof(EyeSample));
}

const char* const kEyeVs = R"GLSL(#version 400 core
uniform vec4 uViewMatrix[4];
uniform mat4 uProjMatrix;
uniform vec4 uEyeP[64];
uniform vec4 uEyeD[64];
uniform vec4 uEyeC[64];
uniform vec4 uEyeT;      // x seconds
uniform vec4 uFogO;
uniform vec4 uFogN;
uniform sampler3D uFogVol;
uniform vec4 uFlashP;
uniform vec4 uFlashD;
out vec2 vUV;
out vec3 vPos;
out vec3 vCol;
out float vCore;
void main() {
    int id = gl_InstanceID;
    vec4 ep = uEyeP[id];
    vec4 ed = uEyeD[id];
    vec4 ec = uEyeC[id];
    vec3 cam = vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);
    vec3 rel = ep.xyz - cam;
    float dist = length(rel);
    vec3 to_cam = -rel / max(dist, 1.0);
    float facing = smoothstep(-0.15, 0.35, dot(ed.xyz, to_cam));
    if (facing <= 0.001 || dist < 30.0 || dist > 11000.0) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        vUV = vec2(0.0); vPos = vec3(0.0); vCol = vec3(0.0); vCore = 0.0;
        return;
    }
    // Darkness at the animal's position from the room ambient volume (bright in dark caves, subtle in bright rooms)
    float amb = 0.35;
    if (uFogO.w > 0.5) {
        vec3 tv = vec3((ep.x - uFogO.x) / (1024.0 * uFogN.x), ((ep.y - uFogO.y) / 128.0 + 0.5) / uFogN.y,
                       (ep.z - uFogO.z) / (1024.0 * uFogN.z));
        amb = textureLod(uFogVol, tv, 0.0).g;
    }
    float dark_k = mix(1.90, 0.32, smoothstep(0.18, 0.82, amb));
    // Tapetum lucidum eyeshine: flashes brightly when Lara's chest flashlight beam hits the eyes
    float shine = 0.0;
    if (uFlashP.w > 0.001) {
        vec3 fp = ep.xyz - uFlashP.xyz;
        float fd = length(fp);
        if (fd > 40.0 && fd < 5600.0) {
            float ca = dot(fp / fd, uFlashD.xyz);
            shine = smoothstep(0.70, 0.94, ca) * (1.0 - smoothstep(2600.0, 5600.0, fd)) * uFlashP.w;
        }
    }
    float shimmer = 0.92 + 0.08 * sin(uEyeT.x * 3.1 + ed.w);
    float gain = (dark_k + shine * 2.8) * facing * shimmer * (1.0 - smoothstep(7000.0, 11000.0, dist));
    vec2 c = vec2((gl_VertexID & 1) * 2 - 1, (gl_VertexID >> 1) * 2 - 1);
    float rad = max(ep.w, dist * 0.0046);
    vec3 P = ep.xyz + to_cam * 18.0 + (uViewMatrix[0].xyz * c.x + uViewMatrix[1].xyz * c.y) * rad;
    vec3 p = P - cam;
    vUV = c;
    vPos = p;
    vCol = ec.rgb * gain;
    vCore = 0.75 + shine * 1.1;
    gl_Position = uProjMatrix * vec4(dot(uViewMatrix[0].xyz, p), dot(uViewMatrix[1].xyz, p), dot(uViewMatrix[2].xyz, p), 1.0);
}
)GLSL";
const char* const kEyeFs = R"GLSL(#version 400 core
in vec2 vUV;
in vec3 vPos;
in vec3 vCol;
in float vCore;
out vec4 fragColor;
)GLSL";
const char* const kEyeFsMain = R"GLSL(
void main() {
    float r2 = dot(vUV, vUV);
    if (r2 > 1.0) discard;
    float core = exp(-r2 * 16.0) * vCore;
    float iris = exp(-r2 * 4.4) * 0.95;
    float halo = exp(-r2 * 1.6) * 0.24 * (1.0 - r2);
    vec3 col = vCol * (iris + halo) + mix(vCol, vec3(1.0, 0.98, 0.92), 0.65) * core;
    float trans = rk_air(vPos).a;
    fragColor = vec4(col * mix(0.28, 1.0, trans), 0.0);
}
)GLSL";

struct EyePass {
    bool tried = false, ok = false;
    GLuint prog = 0, vao = 0;
    Prog sp;
    GLint u_view = -1, u_proj = -1, u_p = -1, u_d = -1, u_c = -1, u_t = -1;
    unsigned long long done = kNever;
};
EyePass g_ep;

bool eye_build() {
    EyePass& e = g_ep;
    if (e.tried) return e.ok;
    e.tried = true;
    if (!g.GenVertexArrays || !g.BindVertexArray || !g.DrawArraysInstanced) return false;
    const std::string vs_src = kEyeVs;
    const std::string fs_src = std::string(kEyeFs) + kFroxUse + kEyeFsMain;
    uint8_t key[32];
    const StageSrc st_p[2] = {{GL_VERTEX_SHADER, &vs_src}, {GL_FRAGMENT_SHADER, &fs_src}};
    prog_cache_key(st_p, 2, nullptr, key);
    e.prog = prog_cache_load(key);
    if (!e.prog) {
        GLuint vs = compile(GL_VERTEX_SHADER, vs_src, "animal eyes vertex shader", 0);
        GLuint fs = vs ? compile(GL_FRAGMENT_SHADER, fs_src, "animal eyes pixel shader", 0) : 0;
        if (!fs) { if (vs) g.DeleteShader(vs); return false; }
        GLuint q = g.CreateProgram();
        g.AttachShader(q, vs);
        g.AttachShader(q, fs);
        if (g_bin_cache_ok && g_src_salt.empty()) g.ProgramParameteri(q, GL_PROGRAM_BINARY_RETRIEVABLE_HINT_, 1);
        g.LinkProgram(q);
        linked(q, "a pass of ours");
        GLint ok = 0;
        g.GetProgramiv(q, GL_LINK_STATUS, &ok);
        g.DetachShader(q, vs); g.DeleteShader(vs);
        g.DetachShader(q, fs); g.DeleteShader(fs);
        if (!ok) { g.DeleteProgram(q); return false; }
        prog_cache_save(key, q);
        e.prog = q;
    }
    fog_locations(e.prog, e.sp);
    e.u_view = g.GetUniformLocation(e.prog, "uViewMatrix");
    e.u_proj = g.GetUniformLocation(e.prog, "uProjMatrix");
    e.u_p = g.GetUniformLocation(e.prog, "uEyeP");
    e.u_d = g.GetUniformLocation(e.prog, "uEyeD");
    e.u_c = g.GetUniformLocation(e.prog, "uEyeC");
    e.u_t = g.GetUniformLocation(e.prog, "uEyeT");
    if (!e.vao) g.GenVertexArrays(1, &e.vao);
    e.ok = true;
    return true;
}

#include "home_props_gl.inl"
// The nearest skinned palette to Lara supplies the engine key for her equipment.
struct ToolLight {
    unsigned long long frame=kNever;
    float distance=0, pos[4]={}, rgb[4]={};
    void see(const Prog& m, unsigned long long now) {
        if ((m.c_mask&0xC7u)!=0xC7u || toolRoot.frame!=now || toolRoot.program!=g_game_prog) return;
        const auto* it=tr1::lara_item();
        if (!it) return;
        const auto* xyz=reinterpret_cast<const int32_t*>(it+tr1::ITEM_POS_X);
        float d=0;
        for (int i=0;i<3;++i) {
            const float a=m.c_view[i*4+3]+toolRoot.joint[i]-float(xyz[i])+(i==1 ? 400.f : 0.f);
            d+=a*a;
        }
        if (d>900*900 || (frame==now && d>=distance)) return;
        frame=now; distance=d;
        memcpy(pos,m.c_lpos,sizeof pos); memcpy(rgb,m.c_lcol,sizeof rgb);
    }
} toolLight;
#include "hook_model_pass.inl"
#include "museum_pass.inl"
#include "strip_pass.inl" // JOY strip
#include "lamp_pass.inl"
#define SURVEY_HOME // DAGGER door
#include "dagger_door_gl.inl"
#undef SURVEY_HOME
void editor_world_pass();   // (editor_gl.inl)
namespace city_pass { void draw(); bool stands(unsigned long long frame); bool streets(unsigned long long frame); void* gl_proc(const char* name); }   // (city_pass.inl)
namespace ocean { void behind(); void lens(unsigned long long frame); }     // (home_ocean.inl)
// The clouds over Home and the town (clouds.h), before anybody reads them: a strip of their sky, their shadows, their beams.
void clouds_pass() {
    static unsigned long long done = ~0ull; static int want = 1; static ULONGLONG asked = 0;
    const unsigned long long frame = frame_id(); if (done == frame || g_cam_frame != frame) return; done = frame;
    if (const ULONGLONG t = GetTickCount64(); t - asked >= 2000) { asked = t; want = cfg_int(L"weather", L"clouds", 1); }
    auto& h = home_sky::st;
    if (!want || !g_level.ok || g_level.number != 0 || images::peeking() || !home_sky::live() || !h.lut || !h.up_now) { clouds::none(); return; }
    static bool tried = false, fine = false; static std::string why;
    if (!tried) { tried = true; fine = clouds::open(&city_pass::gl_proc, why); if (!fine) log("clouds: %s", why.c_str()); }
    if (!fine) return;
    const auto& time = home_night::frame; const auto& w = weather::state();
    clouds::Air a = clouds::under(h.now, h.look, h.u, time.cover, time.rain.wet, weather::wind());
    a.eye[0] = (g_fx.view[3] - city::kX * 1024.f) / 434.f; a.eye[1] = (5120.f - g_fx.view[7]) / 434.f; a.eye[2] = (g_fx.view[11] - city::kZ * 1024.f) / 434.f;
    a.from[0] = w.from_x; a.from[1] = w.from_z; a.fog = weather::fog(); a.day = home_sky::today(); a.tier = tier_now(); a.lut = h.lut;
    clouds::turn(a);
}
void eyes_pass() {
    clouds_pass();
    city_pass::draw();
    ocean::behind();                              // if there was no town to wait for after all
    gallery_pass::draw();
    strip_pass::draw(); // JOY strip
    g_props.draw();
    life_station::draw();
    guard_case::draw();
    survey_draw::draw(); // DAGGER door
    filmplay::house_drawn();
    editor_world_pass();
    EyePass& e = g_ep;
    const unsigned long long frame = frame_id();
    if (e.done == frame || g_cam_frame != frame) return;
    e.done = frame;
    EyeSample local[kMaxEyes];
    int count = 0;
    {
        std::lock_guard<std::mutex> lk(g_eyes_mx);
        count = g_eyes_count;
        if (count > 0) memcpy(local, g_eyes_buf, static_cast<size_t>(count) * sizeof(EyeSample));
    }
    if (count <= 0 || !eye_build()) return;
    float p_arr[kMaxEyes * 4], d_arr[kMaxEyes * 4], c_arr[kMaxEyes * 4];
    for (int i = 0; i < count; ++i) {
        memcpy(p_arr + i * 4, local[i].p, 16);
        memcpy(d_arr + i * 4, local[i].d, 16);
        memcpy(c_arr + i * 4, local[i].c, 16);
    }
    GLint vao = 0, prog = 0;
    g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_, &vao);
    g.GetIntegerv(0x8B8D /*GL_CURRENT_PROGRAM*/, &prog);
    const GLboolean depth_test = g.IsEnabled(0x0B71 /*GL_DEPTH_TEST*/);
    const GlState& t = st();
    const bool blend = t.blend, cull = t.cull, depth_write = t.depth_write;
    const GLenum src = t.src, dst = t.dst;
    if (!depth_test) g.Enable(0x0B71 /*GL_DEPTH_TEST*/);
    st_enable(GL_BLEND, true);
    st_blend_func(1, 1);   // GL_ONE, GL_ONE
    st_depth_mask(false);
    if (cull) st_enable(GL_CULL_FACE, false);
    g.BindVertexArray(e.vao);
    g.UseProgram(e.prog);
    set_fog(e.sp);
    if (e.u_view >= 0) g.ProgramUniform4fv(e.prog, e.u_view, 4, g_fx.view);
    if (e.u_proj >= 0) g.ProgramUniformMatrix4fv(e.prog, e.u_proj, 1, 0, g_cam_proj);
    if (e.u_p >= 0) g.ProgramUniform4fv(e.prog, e.u_p, count, p_arr);
    if (e.u_d >= 0) g.ProgramUniform4fv(e.prog, e.u_d, count, d_arr);
    if (e.u_c >= 0) g.ProgramUniform4fv(e.prog, e.u_c, count, c_arr);
    const float tm[4] = {static_cast<float>(fmod(g_air.t, 10000.0)), 0.0f, 0.0f, 0.0f};
    if (e.u_t >= 0) g.ProgramUniform4fv(e.prog, e.u_t, 1, tm);
    g.DrawArraysInstanced(0x0005 /*GL_TRIANGLE_STRIP*/, 0, 4, count);
    g.BindVertexArray(static_cast<GLuint>(vao));
    g.UseProgram(static_cast<GLuint>(prog));
    if (cull) st_enable(GL_CULL_FACE, true);
    st_depth_mask(depth_write);
    st_blend_func(src, dst);
    if (!blend) st_enable(GL_BLEND, false);
    if (!depth_test) g.Disable(0x0B71 /*GL_DEPTH_TEST*/);
}

// ------------------------------------------------------------------------------------------------ the picture's finish
// kPostVs ... kPostFinal, once a frame in a level: just before the first blended draw of a program of the game's own
// after the world (that is the HUD: the world's own blended effects are our air copies), or at the end of the frame.
// Ambient occlusion from Medium up (8 / 12 / 16 samples), bloom from Low up (3 / 5 levels); the grading, vignette,
// sharpening and grain on every tier. The frame is copied (colour, depth) first; the passes read the copy.
struct PostLook { float aa = 1.0f, ao = 1.0f, bloom = 1.0f, grade = 0.6f, vignette = 0.5f, sharpen = 0.6f, grain = 0.3f; };
PostLook g_post;
constexpr int kPostUnit = 18;   // 18 colour, 19 depth, 20 occlusion, 21 bloom (ours from 6 up; the game uses the first)
constexpr GLenum GL_DEPTH_TEST_ = 0x0B71, GL_STENCIL_TEST_ = 0x0B90, GL_CURRENT_PROGRAM_ = 0x8B8D,
                 GL_FRAMEBUFFER_SRGB_ = 0x8DB9;
struct Post {
    bool tried = false, ok = false;
    GLuint p_ao = 0, p_blur = 0, p_bright = 0, p_down = 0, p_up = 0, p_fix = 0, p_aa = 0, p_final = 0, p_hud = 0, p_ui = 0, vao = 0;
    SceneCopy frame;                     // the picture as the world left it
    GLuint ao[2] = {}, ao_fb[2] = {};    // half size: the occlusion, then smoothed
    GLuint bl[5] = {}, bl_fb[5] = {};    // the bloom's chain: 1/2, 1/4 ...
    int bw[5] = {}, bh[5] = {};
    GLuint fix = 0, fix_fb = 0;          // the picture with its pinholes filled
    GLuint aa = 0, aa_fb = 0;            // and with its edges smoothed
    int w = 0, h = 0;
    unsigned long long done = kNever, world = kNever;   // the frame it was drawn in; the last frame with world draws
    GLint ao_dep = -1, ao_p = -1, ao_ip = -1, ao_ao = -1, ao_res = -1;
    GLint bu_ao = -1, bu_dep = -1, bu_ip = -1, bu_res = -1;
    GLint br_col = -1, br_bloom = -1, dn_src = -1, dn_res = -1, up_src = -1, up_res = -1;
    home_night::Uniforms home;
    GLint fx_sight = -1, fx_target = -1, fx_sun = -1;
    GLint fx_fog[3] = {-1, -1, -1};
    GLint fx_col = -1, fx_dep = -1, fx_ip = -1, fx_res = -1, fx_sky = -1, fx_haze = -1, fx_hazec = -1, fx_hazet = -1, fx_thin = -1, fx_hazev = -1,
          fx_hazee = -1, fx_hazei = -1, fx_air = -1, fx_airo = -1, fx_airn = -1, fx_atm = -1, fx_atm_lut = -1, fx_atm_photo = -1,
          fx_ocean = -1;
    GLint aa_col = -1, aa_res = -1, aa_aa = -1;
    GLint fi_glass = -1, fi_col = -1, fi_ao = -1, fi_bloom = -1, fi_post = -1, fi_post2 = -1, fi_ts = -1, fi_th = -1, fi_res = -1;
    GLint hu_tex = -1, hu_res = -1, ui_tex = -1;
};
Post g_pp;
constexpr int kSkyUnit = 24;   // the sky haze's picture of the sky (the finish's first pass)
struct SkyHaze {
    GLuint tex = 0, fb = 0;
    int w = 0, h = 0, level = -1000;
    unsigned long long frame = ~0ull;   // the frame it was drawn in
    unsigned long long fog_try = ~0ull;  // the frame the fog colour was last looked for
    GLuint prog = 0;                    // the game's program that draws the sky
    float fog[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    bool fog_ok = false, broken = false;
    float view[12] = {};
    unsigned long long view_frame = ~0ull;
};
SkyHaze g_sky;
float eye_x() { return g_fx.view[3]; }
float eye_z() { return g_fx.view[11]; }
#include "home_ocean.inl"
#include "home_distance.inl"
#include "city_pass.inl"
#include "country_season.inl"
#include "home_land.inl"
#define VEH_GL_PART2
#include "vehicle_fx_gl.inl"
#undef VEH_GL_PART2

void post_reset() {
    if (g_sight_buffer) {
        g.DeleteBuffers(1, &g_sight_buffer);
        g_sight_buffer = 0;
        g_sight_pixels = 0;
        g_sight_frame = kNever;
    }
    Post& p = g_pp;
    for (GLuint* q : {&p.p_ao, &p.p_blur, &p.p_bright, &p.p_down, &p.p_up, &p.p_fix, &p.p_aa, &p.p_final, &p.p_hud, &p.p_ui})
        if (*q) { g.DeleteProgram(*q); *q = 0; }
    p.tried = p.ok = false;
}

bool post_build() {
    Post& p = g_pp;
    if (p.tried) return p.ok;
    p.tried = true;
    GLint units = 0, combined = 0;
    g.GetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS_, &units);
    g.GetIntegerv(GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS_, &combined);
    if (!g_ssr_ok || !g.GenVertexArrays || !g.DrawArraysInstanced || !g.Viewport || units < kPostUnit + 4 ||
        combined < kPostUnit + 4) {
        log("rock: the picture's finish cannot be made here (texture units %d / %d)", units, combined);
        return false;
    }
    const std::string vs_s = kPostVs;
    auto program = [&](const char* fs_src, const char* what) -> GLuint {
        const std::string fs_s = fs_src;
        uint8_t key[32];
        const StageSrc st_p[2] = {{GL_VERTEX_SHADER, &vs_s}, {GL_FRAGMENT_SHADER, &fs_s}};
        prog_cache_key(st_p, 2, nullptr, key);
        if (GLuint qc = prog_cache_load(key)) return qc;
        GLuint vs = compile(GL_VERTEX_SHADER, vs_s, "finish vertex shader", 0);
        GLuint fs = compile(GL_FRAGMENT_SHADER, fs_s, what, 0);
        if (!vs || !fs) {
            if (vs) g.DeleteShader(vs);
            if (fs) g.DeleteShader(fs);
            return 0;
        }
        GLuint q = g.CreateProgram();
        g.AttachShader(q, vs);
        g.AttachShader(q, fs);
        if (g_bin_cache_ok && g_src_salt.empty()) g.ProgramParameteri(q, GL_PROGRAM_BINARY_RETRIEVABLE_HINT_, 1);
        g.LinkProgram(q);
        linked(q, what);
        GLint ok = 0;
        g.GetProgramiv(q, GL_LINK_STATUS, &ok);
        if (!ok) {
            char msg[2048] = {};
            g.GetProgramInfoLog(q, sizeof msg - 1, nullptr, msg);
            if (!msg[0]) for (GLuint x : {vs, fs}) { g.GetShaderInfoLog(x, sizeof msg - 1, nullptr, msg); if (msg[0]) break; }
            log("rock: the picture's finish: %s does not link: %s", what, msg);
        }
        for (GLuint x : {vs, fs}) { g.DetachShader(q, x); g.DeleteShader(x); }
        if (!ok) { g.DeleteProgram(q); return 0; }
        prog_cache_save(key, q);
        return q;
    };
    p.p_ao = program(kPostAo, "the occlusion");
    p.p_blur = program(kPostBlur, "its smoothing");
    p.p_bright = program(kPostBright, "the bloom's bright parts");
    p.p_down = program(kPostDown, "the bloom going down");
    p.p_up = program(kPostUp, "the bloom going up");
    std::string fix = kPostFix;
    fix.insert(fix.find("void main()"), std::string(home_night::common) + home_night::sky + sky_glsl::kGlsl + ocean_glsl::kFix +
                                            storm + snowfall);
    if (g_sight_storage) {
        sight_shader(fix);
        const size_t main_at = fix.rfind("void main()");
        fix.replace(main_at, strlen("void main()"), "void rk_background()");
        fix += kSightCover;
        fix += R"GLSL(
layout(std430, binding=5) readonly buffer SightLayer { uint rk_layer[]; };
uniform int uSight;
void main() {
    rk_background();
    if (uSight == 0) return;
    ivec2 size = textureSize(uCol, 0);
    ivec2 p = ivec2(gl_FragCoord.xy);
    uint code = rk_layer[p.y * size.x + p.x];
    if (code == 0xffffffffu) return;
    float d = texelFetch(uDep, p, 0).r;
    float range = float(code >> 18u) * 0.5;
    if (d < 1.0 && rk_vd_d(vUV, d) < range) return;
    vec3 front = vec3((code >> 12u) & 63u, (code >> 6u) & 63u, code & 63u) / 63.;
    vec3 ray = normalize((uIP * vec4(vUV * 2. - 1., 0., 1.)).xyz);
    vec3 rel = range * (ray.x * uHazeV[0].xyz + ray.y * uHazeV[1].xyz + ray.z * uHazeV[2].xyz);
    float fade = rk_cover(rel);
    // The scene copy holds the framebuffer's stored values. Match the
    // original hardware sRGB conversion before blending into that copy.
    front *= front;
    if (uSight == 2) front = rk_enc(front);
    fragColor.rgb = mix(front, fragColor.rgb, fade);
    fragColor.a = rk_l(fragColor.rgb);
}
)GLSL";
    }
    p.p_fix = program(fix.c_str(), "the pinholes' filling");
    p.p_aa = program(kPostAa, "the anti-aliasing");
    p.p_final = program(kPostFinal, "the finish");
    p.p_hud = program(kPostHud, "the frame-rate readout");
    p.p_ui = program(kPostUi, "the loading overlay");
    if (!p.p_ao || !p.p_blur || !p.p_bright || !p.p_down || !p.p_up || !p.p_fix || !p.p_aa || !p.p_final || !p.p_hud || !p.p_ui)
        return false;
    auto loc = [](GLuint q, const char* n) { return g.GetUniformLocation(q, n); };
    p.ao_dep = loc(p.p_ao, "uDep"); p.ao_p = loc(p.p_ao, "uP"); p.ao_ip = loc(p.p_ao, "uIP");
    p.ao_ao = loc(p.p_ao, "uAo"); p.ao_res = loc(p.p_ao, "uRes");
    p.bu_ao = loc(p.p_blur, "uAoTex"); p.bu_dep = loc(p.p_blur, "uDep"); p.bu_ip = loc(p.p_blur, "uIP");
    p.bu_res = loc(p.p_blur, "uRes");
    p.br_col = loc(p.p_bright, "uCol"); p.br_bloom = loc(p.p_bright, "uBloom");
    p.dn_src = loc(p.p_down, "uSrc"); p.dn_res = loc(p.p_down, "uRes");
    p.up_src = loc(p.p_up, "uSrc"); p.up_res = loc(p.p_up, "uRes");
    p.fx_sight = loc(p.p_fix, "uSight");
    p.fx_target = loc(p.p_fix, "uSightTarget");
    p.fx_col = loc(p.p_fix, "uCol"); p.fx_dep = loc(p.p_fix, "uDep"); p.fx_ip = loc(p.p_fix, "uIP");
    p.home.locate(p.p_fix);
    p.fx_res = loc(p.p_fix, "uRes"); p.fx_sky = loc(p.p_fix, "uSky"); p.fx_haze = loc(p.p_fix, "uHaze");
    p.fx_hazee = loc(p.p_fix, "uHazeE"); p.fx_hazei = loc(p.p_fix, "uHazeI"); p.fx_ocean = loc(p.p_fix, "uOcean");
    p.fx_air = loc(p.p_fix, "uAir"); p.fx_airo = loc(p.p_fix, "uAirO"); p.fx_airn = loc(p.p_fix, "uAirN");
    p.fx_fog[0] = loc(p.p_fix, "uFogLight"); p.fx_fog[1] = loc(p.p_fix, "uFogFar"); p.fx_fog[2] = loc(p.p_fix, "uFogOn");
    p.fx_hazet = loc(p.p_fix, "uHazeT"); p.fx_thin = loc(p.p_fix, "uThin"); p.fx_hazec = loc(p.p_fix, "uHazeC"); p.fx_hazev = loc(p.p_fix, "uHazeV");
    p.fx_sun = loc(p.p_fix, "uAtm[1]");
    p.fx_atm = loc(p.p_fix, "uAtm[0]"); p.fx_atm_lut = loc(p.p_fix, "uAtmLut"); p.fx_atm_photo = loc(p.p_fix, "uAtmPhoto");
    p.aa_col = loc(p.p_aa, "uCol"); p.aa_res = loc(p.p_aa, "uRes"); p.aa_aa = loc(p.p_aa, "uAa");
    p.fi_glass = loc(p.p_final,"uGlass");
    p.fi_col = loc(p.p_final, "uCol"); p.fi_ao = loc(p.p_final, "uAoTex"); p.fi_bloom = loc(p.p_final, "uBloomTex");
    p.fi_post = loc(p.p_final, "uPost"); p.fi_post2 = loc(p.p_final, "uPost2"); p.fi_ts = loc(p.p_final, "uTintS");
    p.fi_th = loc(p.p_final, "uTintH"); p.fi_res = loc(p.p_final, "uRes");
    p.hu_tex = loc(p.p_hud, "uTex"); p.hu_res = loc(p.p_hud, "uRes");
    p.ui_tex = loc(p.p_ui, "uTex");
    if (!p.vao) g.GenVertexArrays(1, &p.vao);
    p.ok = true;
    log("rock: the picture's finish is ready (anti-aliasing, occlusion, bloom, sharpening, grading, vignette, grain)");
    return true;
}

// its textures and framebuffers at the frame's size (w x h)
void post_targets(int w, int h) {
    Post& p = g_pp;
    if (p.w == w && p.h == h && p.ao[0] && p.aa && p.fix) return;
    GLint active = 0, bound = 0, unpack = 0, drawfb = 0;
    g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
    g.GetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpack);
    g.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING_, &drawfb);
    if (unpack) g.BindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    g.ActiveTexture(GL_TEXTURE0 + kPostUnit + 2);
    g.GetIntegerv(GL_TEXTURE_BINDING_2D_, &bound);
    auto make = [&](GLuint& tex, GLuint& fb, int tw, int th, GLint fmt, GLenum layout, GLenum type) {
        if (!tex) g.GenTextures(1, &tex);
        g.BindTexture(GL_TEXTURE_2D, tex);
        g.TexImage2D(GL_TEXTURE_2D, 0, fmt, tw, th, 0, layout, type, nullptr);
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_LINEAR));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_LINEAR));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        if (!fb) g.GenFramebuffers(1, &fb);
        g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, fb);
        g.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER_, GL_COLOR_ATTACHMENT0_, GL_TEXTURE_2D, tex, 0);
        g.DrawBuffer(GL_COLOR_ATTACHMENT0_);
    };
    const int hw = w / 2 > 1 ? w / 2 : 1, hh = h / 2 > 1 ? h / 2 : 1;
    for (int i = 0; i < 2; ++i) make(p.ao[i], p.ao_fb[i], hw, hh, static_cast<GLint>(GL_R8), GL_RED, GL_UNSIGNED_BYTE);
    for (int i = 0; i < 5; ++i) {
        p.bw[i] = w >> (i + 1) > 1 ? w >> (i + 1) : 1;
        p.bh[i] = h >> (i + 1) > 1 ? h >> (i + 1) : 1;
        make(p.bl[i], p.bl_fb[i], p.bw[i], p.bh[i], static_cast<GLint>(0x8C3A /*GL_R11F_G11F_B10F*/), 0x1907 /*GL_RGB*/, GL_FLOAT);
    }
    make(p.fix, p.fix_fb, w, h, static_cast<GLint>(GL_RGBA8), GL_RGBA, GL_UNSIGNED_BYTE);
    mem_note("before the finish's pictures");
    make(p.aa, p.aa_fb, w, h, static_cast<GLint>(GL_RGBA8), GL_RGBA, GL_UNSIGNED_BYTE);
    mem_note("the last of the finish's pictures");
    g.BindTexture(GL_TEXTURE_2D, static_cast<GLuint>(bound));
    g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, static_cast<GLuint>(drawfb));
    if (unpack) g.BindBuffer(GL_PIXEL_UNPACK_BUFFER, static_cast<GLuint>(unpack));
    g.ActiveTexture(static_cast<GLenum>(active));
    p.w = w;
    p.h = h;
}

// a level's grading colours: the shadows toward its air, the highlights toward its light (each at brightness 1)
void post_tints(float* ts, float* th) {
    const Atmos* at = air_of(g_level.number);
    float a[3] = {at ? at->rgb[0] : 1.0f, at ? at->rgb[1] : 1.0f, at ? at->rgb[2] : 1.0f};
    float l[3] = {at ? at->shaft_rgb[0] : 1.0f, at ? at->shaft_rgb[1] : 1.0f, at ? at->shaft_rgb[2] : 1.0f};
    if (g_level.number == 0) {                                 // Home: by day hardly a tint, the shadows a shade cool (home_tone.h)
        const float day = (1.0f - tone::of_the_hour()) * g_home_share;
        static const float air[3] = {0.755f, 0.76f, 0.775f}, sun[3] = {1.0f, 0.985f, 0.955f};
        for (int i = 0; i < 3; ++i) a[i] += (air[i] - a[i]) * day, l[i] += (sun[i] - l[i]) * day;
    }
    const float la = 0.2126f * a[0] + 0.7152f * a[1] + 0.0722f * a[2], ll = 0.2126f * l[0] + 0.7152f * l[1] + 0.0722f * l[2];
    for (int i = 0; i < 3; ++i) {
        ts[i] = a[i] / (la > 0.05f ? la : 0.05f);
        th[i] = l[i] / (ll > 0.05f ? ll : 0.05f);
    }
    ts[3] = th[3] = 0.0f;
}

// The sky haze (Lara's Home, outdoors): the game draws the sky dome after the world's solid faces, depth-tested, so
// it only fills what they left. Its draw is made once more first, into a picture of our own with no depth test: the
// whole sky as it would show behind every pixel. The finish's first pass (kPostFix) then lets the far world fade into
// that instead of the game's flat fog colour. Only Lara's Home (level 0) has a sky to do this with; its draw is the
// one the game makes itself (no copy of ours) after the world began, solid and without depth writes, depth-tested.
// The game's fog colour (uFogColor, linear) is read from the game's program of a world draw (the sky's has none), once
// a level (sky_fog_note). [rock] debug_cut 65536 leaves it out.
void sky_fog_note() {
    const unsigned long long frame = frame_id();
    if (!g_level.ok || g_level.number != 0 || (g_sky.fog_ok && g_sky.level == g_level.number) || g_sky.fog_try == frame)
        return;
    g_sky.fog_try = frame;
    const GLint lc = g.GetUniformLocation(g_game_prog, "uFogColor");
    if (lc < 0) return;
    float f[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    g.GetUniformfv(g_game_prog, lc, f);
    memcpy(g_sky.fog, f, sizeof f);
    g_sky.fog[3] = 0.0f;
    g_sky.fog_ok = true;
    g_sky.level = g_level.number;
    log("rock: the sky haze: the game's fog colour %.3f %.3f %.3f (program %u)", f[0], f[1], f[2], g_game_prog);
}
void sky_capture(GLenum mode, GLsizei count, GLenum type, const void* idx) {
    const unsigned long long frame = frame_id();
    if (g_sky.frame == frame || mode != GL_TRIANGLES || !g_fog_on || !g_level.ok || g_level.number != 0) return;
    if (g_pp.world != frame || (g_cut & 65536) || g_sky.broken) return;
    const GlState& t = st();
    if (t.blend || t.depth_write || !g.IsEnabled(GL_DEPTH_TEST_)) return;
    // (the program that drew the sky last time, unless it has not been seen for a while: then whichever comes first)
    if (g_sky.prog && g_sky.prog != g_game_prog && frame - g_sky.frame < 300) return;
    GLint vp[4] = {}, drawfb = 0, active = 0, bound = 0;
    g.GetIntegerv(GL_VIEWPORT_, vp);
    if (vp[2] < 16 || vp[3] < 16) return;
    if (!g_sky.fog_ok) return;   // (sky_fog_note: not yet read from a world draw)
    if (g_sky.prog != g_game_prog) {
        g_sky.prog = g_game_prog;
        log("rock: the sky haze: the sky is program %u", g_game_prog);
    }
    g.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING_, &drawfb);
    // The finish reads it at half its size and far less, but for the photographed sea's horizon. On a large picture it is drawn no
    // larger than it is read (half: post_pass takes a step off its mips).
    const int part = vp[3] > 1200 && g.GenerateMipmap && ocean::active(frame) && !(card::trial & 2) ? 2 : 1;
    const int sw = vp[2] / part, sh = vp[3] / part;
    if (!g_sky.tex || g_sky.w != sw || g_sky.h != sh) {
        g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
        g.ActiveTexture(GL_TEXTURE0 + kSkyUnit);
        g.GetIntegerv(GL_TEXTURE_BINDING_2D_, &bound);
        if (!g_sky.tex) g.GenTextures(1, &g_sky.tex);
        g.BindTexture(GL_TEXTURE_2D, g_sky.tex);
        g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(0x8C43 /*GL_SRGB8_ALPHA8*/), sw, sh, 0, GL_RGBA,
                     GL_UNSIGNED_BYTE, nullptr);
        if (g.GenerateMipmap) g.GenerateMipmap(GL_TEXTURE_2D);   // (the levels' storage)
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                        static_cast<GLint>(g.GenerateMipmap ? 0x2703 /*GL_LINEAR_MIPMAP_LINEAR*/ : GL_LINEAR));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_LINEAR));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        if (!g_sky.fb) g.GenFramebuffers(1, &g_sky.fb);
        g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, g_sky.fb);
        g.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER_, GL_COLOR_ATTACHMENT0_, GL_TEXTURE_2D, g_sky.tex, 0);
        g.DrawBuffer(GL_COLOR_ATTACHMENT0_);
        const bool complete = g.CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER_) == GL_FRAMEBUFFER_COMPLETE_;
        g.BindTexture(GL_TEXTURE_2D, static_cast<GLuint>(bound));
        g.ActiveTexture(static_cast<GLenum>(active));
        g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, static_cast<GLuint>(drawfb));
        if (!complete) {
            log("rock: the sky haze: its picture's framebuffer is not complete; off");
            g_sky.broken = true;
            return;
        }
        g_sky.w = sw;
        g_sky.h = sh;
    }
    card::part(card::SkyCopy);
    const GLboolean scissor = g.IsEnabled(GL_SCISSOR_TEST_);
    g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, g_sky.fb);
    g.Viewport(0, 0, sw, sh);
    if (scissor) g.Disable(GL_SCISSOR_TEST_);
    g.Disable(GL_DEPTH_TEST_);
    if (g.ClearBufferfv) {
        const float fog[4] = {g_sky.fog[0], g_sky.fog[1], g_sky.fog[2], 1.0f};   // (linear: the sRGB picture encodes it)
        g.ClearBufferfv(0x1800 /*GL_COLOR*/, 0, fog);
    }
    g.DrawElements(mode, count, type, idx);
    g.Enable(GL_DEPTH_TEST_);
    if (scissor) g.Enable(GL_SCISSOR_TEST_);
    if (g.GenerateMipmap) {
        g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
        g.ActiveTexture(GL_TEXTURE0 + kSkyUnit);
        g.GetIntegerv(GL_TEXTURE_BINDING_2D_, &bound);
        g.BindTexture(GL_TEXTURE_2D, g_sky.tex);
        g.GenerateMipmap(GL_TEXTURE_2D);
        g.BindTexture(GL_TEXTURE_2D, static_cast<GLuint>(bound));
        g.ActiveTexture(static_cast<GLenum>(active));
    }
    g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, static_cast<GLuint>(drawfb));
    g.Viewport(vp[0], vp[1], vp[2], vp[3]);
    g_sky.frame = frame;
    card::part(card::None);
}

// The sheet the game draws on (sheet_begin, below), if it is there and may be read as it lies: 0 colour if not.
struct Drawn { GLuint fb, colour, depth; int w, h; };
Drawn drawn_on();

// What flies in the air of the town and the hill (airborne.h), over the finished picture and before its edges are smoothed.
void air_pass(GLuint into, int w, int h, GLuint depth) {
    const unsigned long long frame = frame_id();
    const float clear = city_pass::town_clear(frame);        // negative: she is at Home or within walls
    auto& sky_ = home_sky::st;
    airborne::rest = filmplay::live() || clear <= 0.f || (g_cut & 32768);
    if (airborne::rest || !home_sky::live() || !sky_.lut) return;
    static bool tried = false, fine = false; static std::string why;
    if (!tried) { tried = true; fine = airborne::open(&city_pass::gl_proc, std::wstring(module_dir()) + L"\\trr_city", why); if (!fine) log("airborne: %s", why.c_str()); else log("airborne: ready"); std::string no; if (!whale::open(&city_pass::gl_proc, std::wstring(module_dir()) + L"\\trr_city\\whale.bin", no)) log("whale: %s", no.c_str()); }
    if (whale::on()) {
        const double corner[3] = {city::kX * 1024., 5120., city::kZ * 1024.}; const float* fu = far_uniform(); const float haze[4] = {fu[0], fu[3], 0, 0};
        whale::air(g_fx.view, g_cam_proj, g_cam_ip, corner, haze, into, w, h, depth, true);
    }
    if (murk::lens.in) return;                               // under the sea nothing of the air is seen
    if (!fine && !mist::wanted(frame)) return; // JOY mist
    const auto to = [](float* o, const sky::V3& a) { o[0] = a.x; o[1] = a.y; o[2] = a.z; };
    const auto& sun = home_night::light; const auto& time = home_night::frame; const auto& w_ = weather::state();
    airborne::View q; q.rows = g_fx.view; q.proj = g_cam_proj; q.corner[0] = city::kX * 1024.; q.corner[1] = 2560; q.corner[2] = city::kZ * 1024.;
    q.w = w; q.h = h; q.depth = depth; q.hour = sun.hour; q.night = sun.night; q.burn = sun.lamps; q.day = home_sky::today();
    to(q.sun, sky_.now.sun); to(q.sun_c, sky_.now.sun_c); to(q.amb, sky_.now.amb); to(q.moon, sky::moon_dir(sun.hour)); to(q.moonc, sky_.now.moon_c);
    q.open = clouds::here(); q.wind = weather::wind(); q.from[0] = w_.from_x; q.from[1] = w_.from_z;
    q.rain = time.rain.rate; q.snow = weather::snow(); q.lying = weather::street_cover(time.cover); q.wet = time.rain.wet; q.fog = weather::fog();
    air::law(clear, false, q.thin); q.tier = tier_now(); q.seconds = fog_seconds();
    if (mist::wanted(frame)) { // JOY mist
        g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, into);
        to(q.moon, sky_.now.moon);
        mist::paint(q);
    }
    if (!fine || !airborne::wanted(q)) return;
    city::look_down(q.seconds + 1);
    if (float at[4]; city::overhead(q.over, at)) std::copy_n(at, 4, q.over_at);
    city::lamp_lists(q.lamps, q.lit);
    g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, into); g.Viewport(0, 0, w, h);
    airborne::paint(q);
}

// The sea from within (murk.h), into the picture the pinholes were filled in.
void murk_pass(GLuint into, GLuint picture, int w, int h, GLuint depth) {
    ocean::lens(frame_id());
    if (!murk::near_() || !home_sky::live()) return;
    std::string why;
    if (!murk::open(&city_pass::gl_proc, why)) { if (!why.empty()) log("murk: %s", why.c_str()); return; }
    const auto to = [](float* o, const sky::V3& a) { o[0] = a.x; o[1] = a.y; o[2] = a.z; };
    const auto& sky_ = home_sky::st; const auto& sun = home_night::light;
    airborne::View q; q.rows = g_fx.view; q.proj = g_cam_proj; q.corner[0] = city::kX * 1024.; q.corner[1] = 5120; q.corner[2] = city::kZ * 1024.;
    q.w = w; q.h = h; q.depth = depth; q.hour = sun.hour; q.night = sun.night; q.day = home_sky::today();
    to(q.sun, sky_.now.sun); to(q.sun_c, sky_.now.sun_c); to(q.amb, sky_.now.amb); to(q.moon, sky::moon_dir(sun.hour)); to(q.moonc, sky_.now.moon_c);
    q.open = clouds::here(); q.wind = weather::wind(); q.seconds = fog_seconds();
    static float was[3] = {}; static double when = 0; static float quick = 0;
    float her[4] = {};
    if (const uint8_t* const item = tr1::lara_item()) {
        int32_t place[3]; memcpy(place, item + tr1::ITEM_POS_X, sizeof place); const int32_t x = place[0], y = place[1], z = place[2];
        her[0] = (float(x) - city::kX * 1024.f) / 434.f; her[1] = (5120.f - float(y)) / 434.f; her[2] = (float(z) - city::kZ * 1024.f) / 434.f;
        const double dt = q.seconds - when;
        if (dt > .001) { const float go = float(std::sqrt(double(her[0] - was[0]) * (her[0] - was[0]) + double(her[1] - was[1]) * (her[1] - was[1]) + double(her[2] - was[2]) * (her[2] - was[2])) / dt);
            quick += ((std::min)(go, 4.f) - quick) * float((std::min)(1., dt * 4)); std::copy_n(her, 3, was); when = q.seconds; }
        her[3] = quick;
    }
    float stand[4]; surf::stand(stand); const float shore[2] = {stand[0], surf::live() && city_pass::streets(frame_id()) ? 1.f : 0.f};
    if (shore[1] > 0) surf::bind();
    g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, into); g.Viewport(0, 0, w, h);
    murk::paint(q, picture, ocean::storm_share(), seaglow::now(), her, shore);
}

void post_pass() {
    Post& p = g_pp;
    const unsigned long long frame = frame_id();
    if (p.done == frame) return;
    if (g_cam_frame != frame || !post_build()) return;
    gp_mark(GP_POST);
    card::part(card::SceneCopy);
    const GLint drawfb_was = [] { GLint f = 0; g.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING_, &f); return f; }();
    unsigned fog_tex[2] = {};
    const bool fog_on = city_pass::vapour((g_cut & 32768) != 0, fog_tex) && !(g_cut & 32768);
    // The picture as the world left it. On the sheet it is a texture already, and the first pass writes into another one; without
    // our sheet, or without a pass between it and the last one, it is copied first.
    SceneCopy lent;
    const Drawn sheet = drawn_on();
    {
        GLint vp[4] = {};
        g.GetIntegerv(GL_VIEWPORT_, vp);
        if (sheet.colour && sheet.fb == static_cast<GLuint>(drawfb_was) && !vp[0] && !vp[1] && vp[2] == sheet.w && vp[3] == sheet.h &&
            !(g_cut & 32768) && !(card::trial & 2)) {
            lent.col = sheet.colour; lent.dep = sheet.depth; lent.w = sheet.w; lent.h = sheet.h;
            memcpy(lent.vp, vp, sizeof lent.vp);
        }
    }
    if (!lent.col && !copy_frame(p.frame)) { card::part(card::None); gp_done(); return; }
    const SceneCopy& seen = lent.col ? lent : p.frame;
    const int W = seen.w, H = seen.h;
    post_targets(W, H);
    GLint vao = 0, active = 0, prog = 0;
    g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_, &vao);
    g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
    g.GetIntegerv(0x8B8D /*GL_CURRENT_PROGRAM*/, &prog);
    const GLboolean depth_test = g.IsEnabled(GL_DEPTH_TEST_), stencil = g.IsEnabled(GL_STENCIL_TEST_),
                    scissor = g.IsEnabled(GL_SCISSOR_TEST_);
    const GlState& t = st();
    const bool blend = t.blend, cull = t.cull, depth_write = t.depth_write;
    const GLenum src = t.src, dst = t.dst;
    if (depth_test) g.Disable(GL_DEPTH_TEST_);
    if (stencil) g.Disable(GL_STENCIL_TEST_);
    if (scissor) g.Disable(GL_SCISSOR_TEST_);
    if (blend) st_enable(GL_BLEND, false);
    if (cull) st_enable(GL_CULL_FACE, false);
    if (depth_write) st_depth_mask(false);
    g.BindVertexArray(p.vao);
    auto bind = [](int unit, GLuint tex) { g.ActiveTexture(GL_TEXTURE0 + unit); g.BindTexture(GL_TEXTURE_2D, tex); };
    auto draw = [] { g.DrawArraysInstanced(GL_TRIANGLES, 0, 3, 1); };
    bind(kPostUnit, seen.col);
    bind(kPostUnit + 1, seen.dep);
    const GLint uc = kPostUnit, ud = kPostUnit + 1, ua = kPostUnit + 2, ub = kPostUnit + 3;
    const int tier = tier_now();
    const float px[4] = {1.0f / W, 1.0f / H, 2.0f / W, 2.0f / H};
    // the occlusion
    const bool ao = tier >= Q_MEDIUM && g_post.ao > 0.0f && !(g_cut & 4096);
    if (ao) {
        card::part(card::Occlusion);
        g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, p.ao_fb[0]);
        g.Viewport(0, 0, W / 2 > 1 ? W / 2 : 1, H / 2 > 1 ? H / 2 : 1);
        g.UseProgram(p.p_ao);
        const float aov[4] = {220.0f - 188.0f * machines::hooks().close.load(std::memory_order_relaxed), tier >= Q_ULTRA && !g_governor.step ? 16.0f : tier >= Q_HIGH && !g_governor.step ? 12.0f : 8.0f, 7000.0f, 0.0f};
        g.ProgramUniform1iv(p.p_ao, p.ao_dep, 1, &ud);
        g.ProgramUniformMatrix4fv(p.p_ao, p.ao_p, 1, 0, g_cam_proj);
        g.ProgramUniformMatrix4fv(p.p_ao, p.ao_ip, 1, 0, g_cam_ip);
        g.ProgramUniform4fv(p.p_ao, p.ao_ao, 1, aov);
        g.ProgramUniform4fv(p.p_ao, p.ao_res, 1, px);
        draw();
        g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, p.ao_fb[1]);
        bind(kPostUnit + 2, p.ao[0]);
        g.UseProgram(p.p_blur);
        g.ProgramUniform1iv(p.p_blur, p.bu_ao, 1, &ua);
        g.ProgramUniform1iv(p.p_blur, p.bu_dep, 1, &ud);
        g.ProgramUniformMatrix4fv(p.p_blur, p.bu_ip, 1, 0, g_cam_ip);
        g.ProgramUniform4fv(p.p_blur, p.bu_res, 1, px);
        draw();
    }
    // the bloom (after the pinholes' filling when the home's sky is drawn there: the picture before it still holds the
    // photograph, whose morning sun then glowed through the night and the rain)
    const int levels = g_post.bloom <= 0.0f || (g_cut & 2048) ? 0 : tier == Q_LOWEST ? 0 : tier == Q_LOW ? 3 : 5;
    const bool bloom_late = !(g_cut & 32768) && home_sky::live();
    auto bloom = [&] {
        card::part(card::Bloom);
        g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, p.bl_fb[0]);
        g.Viewport(0, 0, p.bw[0], p.bh[0]);
        g.UseProgram(p.p_bright);
        const float bv[4] = {0.9f - .11f * home_night::light.lamps * g_home_share, 0.08f, 0.0f, 0.0f};   // (only what is near white: the snow lit full on, lights)
        g.ProgramUniform1iv(p.p_bright, p.br_col, 1, &uc);
        g.ProgramUniform4fv(p.p_bright, p.br_bloom, 1, bv);
        draw();
        g.UseProgram(p.p_down);
        g.ProgramUniform1iv(p.p_down, p.dn_src, 1, &ub);
        for (int i = 1; i < levels; ++i) {
            g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, p.bl_fb[i]);
            g.Viewport(0, 0, p.bw[i], p.bh[i]);
            bind(kPostUnit + 3, p.bl[i - 1]);
            const float r[4] = {1.0f / p.bw[i - 1], 1.0f / p.bh[i - 1], 0.0f, 0.0f};
            g.ProgramUniform4fv(p.p_down, p.dn_res, 1, r);
            draw();
        }
        g.UseProgram(p.p_up);
        g.ProgramUniform1iv(p.p_up, p.up_src, 1, &ub);
        st_enable(GL_BLEND, true);
        st_blend_func(1, 1);
        for (int i = levels - 2; i >= 0; --i) {
            g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, p.bl_fb[i]);
            g.Viewport(0, 0, p.bw[i], p.bh[i]);
            bind(kPostUnit + 3, p.bl[i + 1]);
            const float r[4] = {1.0f / p.bw[i + 1], 1.0f / p.bh[i + 1], 1.0f, 0.0f};
            g.ProgramUniform4fv(p.p_up, p.up_res, 1, r);
            draw();
        }
        st_enable(GL_BLEND, false);
    };
    if (levels && !bloom_late) bloom();
    // the pinholes filled (the finish reads this picture from here on)
    if (!(g_cut & 32768)) {
        card::part(card::Fill);
        g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, p.fix_fb);
        g.Viewport(0, 0, W, H);
        g.UseProgram(p.p_fix);
        if (p.fx_sight >= 0) {
            const GLint use = g_sight_frame == frame && int64_t(W) * H == g_sight_pixels
                ? (g.IsEnabled(GL_FRAMEBUFFER_SRGB_) ? 2 : 1) : 0;
            if (use) g.MemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT_);
            g.ProgramUniform1iv(p.p_fix, p.fx_sight, 1, &use);
            if (use && p.fx_target >= 0) g.ProgramUniform4fv(p.p_fix, p.fx_target, 1, g_sight_target);
        }
        g.ProgramUniform1iv(p.p_fix, p.fx_col, 1, &uc);
        g.ProgramUniform1iv(p.p_fix, p.fx_dep, 1, &ud);
        if (p.fx_fog[0] >= 0) {                     // (where city_fog.inl has left them)
            static const GLint at[2] = {87, 88};
            const float on_ = fog_on ? 1.f : 0.f;
            for (int i = 0; i < 2; ++i) if (p.fx_fog[i] >= 0) g.ProgramUniform1iv(p.p_fix, p.fx_fog[i], 1, &at[i]);
            g.ProgramUniform1fv(p.p_fix, p.fx_fog[2], 1, &on_);
        }
        g.ProgramUniformMatrix4fv(p.p_fix, p.fx_ip, 1, 0, g_cam_ip);
        g.ProgramUniform4fv(p.p_fix, p.fx_res, 1, px);
        if (p.home.snowmap >= 0 && home_night::frame.lie[0] > 0.f) {   // the lying snow reads the tracks
            GLint was_unit = 0;
            const GLint unit = kSnowDefUnit;
            g.GetIntegerv(GL_ACTIVE_TEXTURE, &was_unit);
            g.ActiveTexture(GL_TEXTURE0 + kSnowDefUnit);
            if (g_def_tex) g.BindTexture(GL_TEXTURE_2D, g_def_tex);
            g.ActiveTexture(static_cast<GLenum>(was_unit));
            g.ProgramUniform1iv(p.p_fix, p.home.snowmap, 1, &unit);
            if (p.home.snowo >= 0) g.ProgramUniform4fv(p.p_fix, p.home.snowo, 1, g_def_uniform);
            home_night::frame.lie[3] = g_def_tex ? 1.f : 0.f;
        }
        home_night::frame.apply(p.p_fix, p.home, g_level.home, g_far_in);
        if (p.home.project>=0) g.ProgramUniformMatrix4fv(p.p_fix, p.home.project, 1, 0, g_cam_proj);
        if (g_sky.frame == frame) {
            memcpy(g_sky.view, g_fx.view, sizeof g_sky.view);
            g_sky.view_frame = frame;
        }
        const bool half_sky = g_sky.w==W/2 && g_sky.h==H/2;
        const bool haze = g_level.number==0 && g_sky.tex && !g_sky.broken && g_sky.level==0 &&
            (half_sky || (g_sky.w==W && g_sky.h==H)) && !(g_cut & 65536) && g_sky.view_frame==g_sky.frame &&
            g_sky.frame<=frame && stable::recent_sky(frame-g_sky.frame,g_fx.view,g_sky.view);
        const GLint us = kSkyUnit;
        if (haze) bind(kSkyUnit, g_sky.tex);
        const Atmos* at = air_of(g_level.number);
        const float* fu = far_uniform();
        const bool sea = ocean::shown(frame);   // (the sea drawn: no picture of one under the horizon to keep sharp)
        const float hz[4] = {haze ? 1.0f : 0.0f, fu[0], !g.GenerateMipmap ? 0.0f : half_sky ? 0.001f : 1.0f, at && !sea ? at->sea_y : 0.0f};
        const float oc[4] = {sea ? 1.0f : 0.0f, at ? at->sea_y : 5120.0f, g_far_reach,
                             ocean::thin()};
        if (p.fx_ocean >= 0) g.ProgramUniform4fv(p.p_fix, p.fx_ocean, 1, oc);
        const float he[4] = {fu[1], fu[2], fu[3], !g.GenerateMipmap ? 0.0f : half_sky ? 5.0f : 6.0f};
        g.ProgramUniform4fv(p.p_fix, p.fx_hazee, 1, he);
        g.ProgramUniform4fv(p.p_fix, p.fx_hazev, 4, g_fx.view);
        g.ProgramUniform1iv(p.p_fix, p.fx_sky, 1, &us);
        g.ProgramUniform4fv(p.p_fix, p.fx_haze, 1, hz);
        const float hc[4] = {g_sky.fog[0], g_sky.fog[1], g_sky.fog[2], city_pass::town_clear(frame)};
        g.ProgramUniform4fv(p.p_fix, p.fx_hazec, 1, hc);
        const float ht[4] = {city_pass::town_reach(frame), wide_air().wide[1], tide::now(), ocean::storm_share()};
        if (p.fx_hazet >= 0) g.ProgramUniform4fv(p.p_fix, p.fx_hazet, 1, ht);
        float thin[4];
        air::law(std::fabs(hc[3]) > 1.f ? std::fabs(hc[3]) : hz[1], false, thin);
        if (p.fx_thin >= 0) g.ProgramUniform4fv(p.p_fix, p.fx_thin, 1, thin);
        home_sky::apply(p.p_fix, p.fx_atm_lut, p.fx_atm_photo, p.fx_atm);   // (the sky by the hour)
        clouds::bind(p.p_fix);
        // indoors (far_indoors)
        const float hi[4] = {g_fog_air ? g_far_in : 0.0f, g_far_real[0], g_far_real[1], g_far_real[2]};
        const float ao4[4] = {static_cast<float>(g_level.x0), static_cast<float>(g_level.y0), static_cast<float>(g_level.z0), 0.0f};
        const float an[4] = {static_cast<float>(g_level.nx), static_cast<float>(g_level.fny), static_cast<float>(g_level.nz), 0.0f};
        const GLint uair = kFogAirUnit;
        g.ProgramUniform4fv(p.p_fix, p.fx_hazei, 1, hi);
        g.ProgramUniform4fv(p.p_fix, p.fx_airo, 1, ao4);
        g.ProgramUniform4fv(p.p_fix, p.fx_airn, 1, an);
        g.ProgramUniform1iv(p.p_fix, p.fx_air, 1, &uair);
        if (g_sky.fog_ok && g_sky.level == g_level.number && !g_sky.broken && !(g_cut & 65536)) g_haze_frame = frame;
        draw();
        murk_pass(p.fix_fb, p.fix, W, H, seen.dep);
        air_pass(p.fix_fb, W, H, seen.dep); g.BindVertexArray(p.vao);
        if (strip_pass::pass.late.on) {                                       // JOY strip: the aeroplane's lamps before that sky
            g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, p.aa_fb);
            if (strip_pass::shine(seen.dep, p.fix)) { std::swap(p.fix, p.aa); std::swap(p.fix_fb, p.aa_fb); }
            g.BindVertexArray(p.vao);
        }
        bind(kPostUnit, p.fix);
    }
    if (levels && bloom_late) bloom();
    // the anti-aliasing: the picture with its edges smoothed, which the finish then reads (before it sharpens)
    const bool aa = g_post.aa > 0.0f && !(g_cut & 16384);
    if (aa) {
        card::part(card::Smooth);
        g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, p.aa_fb);
        g.Viewport(0, 0, W, H);
        g.UseProgram(p.p_aa);
        const float av[4] = {0.0312f, 0.125f, (g_post.aa < 2.0f ? g_post.aa : 2.0f) * 0.375f,
                             !(g_cut & 32768) ? 1.0f : 0.0f};
        g.ProgramUniform1iv(p.p_aa, p.aa_col, 1, &uc);
        g.ProgramUniform4fv(p.p_aa, p.aa_res, 1, px);
        g.ProgramUniform4fv(p.p_aa, p.aa_aa, 1, av);
        draw();
        bind(kPostUnit, p.aa);
    }
    // the finish into the game's framebuffer (it draws with sRGB writes on, but the copy already holds the stored,
    // encoded values: written through the conversion they were encoded twice and the picture went pale)
    card::part(card::Finish);
    const GLboolean srgb = g.IsEnabled(GL_FRAMEBUFFER_SRGB_);
    if (srgb) g.Disable(GL_FRAMEBUFFER_SRGB_);
    static bool told = false;
    if (!told) {
        told = true;
        log("rock: the picture's finish: %d x %d, the game writes %s", W, H, srgb ? "through sRGB conversion" : "plainly");
    }
    g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, static_cast<GLuint>(drawfb_was));
    g.Viewport(seen.vp[0], seen.vp[1], seen.vp[2], seen.vp[3]);
    bind(kPostUnit + 2, ao ? p.ao[1] : lent.col ? p.fix : p.frame.col);
    bind(kPostUnit + 1, p.fix);             // (nobody reads the depth here, and it may hang on what is drawn on)
    bind(kPostUnit + 3, p.bl[0]);
    g.UseProgram(p.p_final);
    float ts[4], th[4];
    post_tints(ts, th);
    const bool plain = (g_cut & 8192) != 0;
    const float pv[4] = {ao ? 0.75f * g_post.ao : 0.0f, levels ? 0.2f * g_post.bloom : 0.0f, plain ? 0.0f : g_post.grade,
                         plain ? 0.0f : g_post.vignette};
    const float pv2[4] = {plain ? 0.0f : g_post.sharpen, plain ? 0.0f : g_post.grain,
                          static_cast<float>(fmod(g_air.t, 1000.0)), static_cast<float>(W) / static_cast<float>(H > 0 ? H : 1)};
    g.ProgramUniform1iv(p.p_final, p.fi_col, 1, &uc);
    g.ProgramUniform1iv(p.p_final, p.fi_ao, 1, &ua);
    g.ProgramUniform1iv(p.p_final, p.fi_bloom, 1, &ub);
    const float glass[4]={acting::pane().load(),beacon::scope_open().load()?1.f:0.f,0,0}; // JOY beacon
    g.ProgramUniform4fv(p.p_final,p.fi_glass,1,glass);
    g.ProgramUniform4fv(p.p_final, p.fi_post, 1, pv);
    g.ProgramUniform4fv(p.p_final, p.fi_post2, 1, pv2);
    g.ProgramUniform4fv(p.p_final, p.fi_ts, 1, ts);
    g.ProgramUniform4fv(p.p_final, p.fi_th, 1, th);
    g.ProgramUniform4fv(p.p_final, p.fi_res, 1, px);
    draw();
    // A failed early scene copy must still be retried at SwapBuffers.
    p.done = frame;
    // the game's state back
    if (srgb) g.Enable(GL_FRAMEBUFFER_SRGB_);
    g.ActiveTexture(static_cast<GLenum>(active));
    g.BindVertexArray(static_cast<GLuint>(vao));
    g.UseProgram(static_cast<GLuint>(prog));
    if (depth_write) st_depth_mask(true);
    if (cull) st_enable(GL_CULL_FACE, true);
    if (blend) { st_enable(GL_BLEND, true); st_blend_func(src, dst); }
    else st_blend_func(src, dst);
    if (scissor) g.Enable(GL_SCISSOR_TEST_);
    if (stencil) g.Enable(GL_STENCIL_TEST_);
    if (depth_test) g.Enable(GL_DEPTH_TEST_);
    card::part(card::None);
    card::part(card::None);
    gp_done();
}

// The measuring mode's trace: [rock] debug_trace=n (read every 2 s) logs every draw of the next whole frame: which
// program (ours or the game's), how, where (framebuffer, viewport), blending and depth writes.
int g_trace_want = 0, g_trace_done = 0, g_trace_lines = 0;
bool g_tracing = false;
void trace_draw(GLenum mode, GLsizei count) {
    if (!g_tracing || g_trace_lines >= 400) return;
    ++g_trace_lines;
    GLint fb = 0, vp[4] = {};
    g.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING_, &fb);
    g.GetIntegerv(GL_VIEWPORT_, vp);
    const char* kind = !g_cur ? "game" : g_cur->surface ? "water surface" : g_cur->tess ? "rock room" : "air copy";
    const GlState& t = st();
    log("rock: trace: program %u (%s) mode %u count %d; framebuffer %d, viewport %d,%d %dx%d, blend %s %X/%X, depth "
        "writes %s", g_game_prog, kind, mode, count, fb, vp[0], vp[1], vp[2], vp[3], t.blend ? "on" : "off", t.src, t.dst,
        t.depth_write ? "on" : "off");
}

// The game's blob shadow under a body (a flat patch on the floor, multiplied in): over a snow or sand layer the floor
// is under the layer, so it showed only where the layer was pressed down nearly to it, cut to the shape of that (a
// light / dark rectangle between Lara's feet). There the game's soft contact shade on the layer does its work.
unsigned long long g_layer_frame = kNever;   // the frame a room copy with the layer drew in
bool blob_under_layer() {
    const GlState& t = st();
    if (!t.blend || t.src != GL_DST_COLOR_ || t.dst != 0) return false;
    const bool town = town_actor::here();
    if (!town && g_layer_frame != frame_id()) return false;
    static GLuint prog = 0;
    static GLint lm[3], lv[3];
    if (prog != g_game_prog) {
        prog = g_game_prog;
        static const char* const kM[3] = {"uModelMatrix[0]", "uModelMatrix[1]", "uModelMatrix[2]"};
        static const char* const kV[3] = {"uViewMatrix[0]", "uViewMatrix[1]", "uViewMatrix[2]"};
        for (int i = 0; i < 3; ++i) {
            lm[i] = g.GetUniformLocation(prog, kM[i]);
            lv[i] = g.GetUniformLocation(prog, kV[i]);
        }
    }
    float p[3];
    for (int i = 0; i < 3; ++i) {   // its middle: the model's offset from the eye, and the eye (the view's w column)
        float m[4], v[4];
        if (lm[i] < 0 || lv[i] < 0) return false;
        g.GetUniformfv(prog, lm[i], m);
        g.GetUniformfv(prog, lv[i], v);
        p[i] = m[3] + v[3];
    }
    if (town && p[2] > 499712.f && town_actor::replaces(p)) return true;
    if (g_layer_frame != frame_id()) return false;
    return ground_kind(static_cast<int>(lroundf(p[0])), static_cast<int>(lroundf(p[1])), static_cast<int>(lroundf(p[2]))) != 0;
}

// The scissor narrowed to part of the viewport: the game does that only while it draws the water surfaces (a water
// room's portal rectangle, pass 2), so a blended draw then is not the HUD yet and the world is not finished; the
// specks and the post pass wait for the next one (or SwapBuffers).
bool partial_scissor() {
    if (!g.IsEnabled(0x0C11 /*GL_SCISSOR_TEST*/)) return false;
    GLint b[4] = {}, v[4] = {};
    g.GetIntegerv(0x0C10 /*GL_SCISSOR_BOX*/, b);
    g.GetIntegerv(GL_VIEWPORT_, v);
    return b[0] > v[0] || b[1] > v[1] || b[0] + b[2] < v[0] + v[2] || b[1] + b[3] < v[1] + v[3];
}

struct HomeDraws {
    unsigned rooms = 0, late = 0, clipped = 0;
} g_home_draws;

// The first water portal can have a small scissor or a stencil mask.
// World effects include real opaque geometry (e.g. locked doors) and run
// once for the entire view. Restore both tests before drawing the water.
void world_extras(unsigned long long frame) {
    static unsigned long long finished = kNever;
    if (g_cam_frame != frame || finished == frame) return;
    finished = frame;
    const bool home = g_level.ok && g_level.number == 0;
    const bool clip = home && g.IsEnabled(GL_SCISSOR_TEST_);
    const bool mask = home && g.IsEnabled(GL_STENCIL_TEST_);
    if (cfg_testing() && (mask || (clip && partial_scissor()))) ++g_home_draws.clipped;
    if (clip) g.Disable(GL_SCISSOR_TEST_);
    if (mask) g.Disable(GL_STENCIL_TEST_);
    specks_pass();
    eyes_pass();
    veh_gl::fx_pass().draw(frame);
    if(home && city_pass::boatFrame==frame) boat::draw(city_pass::fogged_.v); // JOY boat
#include "hook_pass.inl"
#include "flat_pass.inl"
    if (mask) g.Enable(GL_STENCIL_TEST_);
    if (clip) g.Enable(GL_SCISSOR_TEST_);
}

#include "home_doors.inl"

// The world of this frame stands: the country and the sea behind it, what hangs in its air, and the finish over it all.
void world_ends(unsigned long long frame) {
    if (g_level.number == 0 && !g_level.sea_draws.empty()) {
        card::part(card::Country); countryside::draw(frame); card::part(card::None); ocean::turn(frame);
    }
    world_extras(frame);
    if (!(g_cut & 1024) && g_pp.done != frame) post_pass();
}
// What she has just picked up is shown at the edge of the picture, a solid thing for which the game empties the depth in the middle of a frame.
// The finish waited for the first half transparent draw behind the world, which comes later: by then nothing had any depth, and at Home the hall
// was taken for sky, dark places blue and light ones for clouds; elsewhere the occlusion went. So whoever empties it behind a drawn world
// is told to wait until that world is finished. (Some draws must have been: a sky that is drawn first has its depth emptied, too.)
unsigned long long g_drawn_in = kNever;
int g_drawn = 0;                             // draws of the world in that frame
void RK_API hk_clear(unsigned mask) {
    if (g_later_waits) later_peek();
    const unsigned long long frame = frame_id();
    if ((mask & 0x100 /*GL_DEPTH_BUFFER_BIT*/) && g_fog_on && g_level.ok && g_pp.world == frame && g_cam_frame == frame && g_pp.done != frame &&
        g_drawn_in == frame && g_drawn >= 4 && !images::peeking() && !partial_scissor()) {
        static int told = -1000;
        if (told != g_level.number) { told = g_level.number; log("rock: level %d: the depth is emptied behind %d draws of the world; it is finished before", told, g_drawn); }
        world_ends(frame);
    }
    g.GameClear(mask);
}

void RK_API hk_draw_elements(GLenum mode, GLsizei count, GLenum type, const void* idx);
void do_draw_elements(GLenum mode, GLsizei count, GLenum type, const void* idx) {
    if (g_level.number == 0 && !house::busy) {
        const int door = house::which(count, type, idx);
        if (door >= 0) { house::draw(door, mode, count, type, idx, hk_draw_elements); return; }
    }
    if (g_level.number == 0 && count < 1000 && !g_level.twigs.empty() && std::find(g_level.twigs.begin(), g_level.twigs.end(),
        static_cast<uint64_t>(reinterpret_cast<uintptr_t>(idx)) << 32 | static_cast<uint32_t>(count)) != g_level.twigs.end()) return;
    CpuSpan span(CP_HOOKS);
    trace_draw(mode, count);
    if (blob_under_layer()) return;
    const unsigned long long frame = frame_id();
    if (g_level.number == 0 && !g_level.sea_draws.empty() && st().blend) {   // the sea (home_ocean.inl)
        if (g_pp.world == frame && !images::peeking()) { card::part(card::Country); countryside::draw(frame); card::part(card::None); ocean::turn(frame); }
        if (ocean::hides(frame, count, idx)) return;
    }
    if (g_fog_on) {
        if (g_cur) {
            if (g_drawn_in != frame) { g_drawn_in = frame; g_drawn = 0; }
            ++g_drawn;
            g_pp.world = frame;
            sky_fog_note();
        } else if (g_pp.world == frame && g_cam_frame == frame && g_pp.done != frame &&
                   st().blend && !partial_scissor()) {
            // Do not trigger post-processing mid-frame while a blended world program is still compiling
            auto it = g_swaps.find(g_game_prog);
            const bool world_pending = it != g_swaps.end() && (it->second.bg_wait || it->second.pending != 0);
            if (!world_pending) {
                world_extras(frame);
                if (!(g_cut & 1024) && g_pp.done != frame) post_pass();
            }
        }
    }
    if (g_cur && g_fog_on && g_cur->m.fog[27] >= 0) { froxel_pass(g_cur->m); if (card::listener) card::part(card::None); }   // (once a frame, before the first)
    if (g_cur && (g_cur->m.water_ip >= 0 || g_cur->m.scene3 >= 0) && g_cur->m.ip_frame != frame) {
        g_cur->m.ip_frame = frame;
        const bool have_ip = g_cam_frame == frame;
        if (have_ip && g_cur->m.water_ip >= 0) g.ProgramUniformMatrix4fv(g_cur->m.q, g_cur->m.water_ip, 1, 0, g_cam_ip);
        const float s3[4] = {have_ip ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f};
        if (g_cur->m.scene3 >= 0) g.ProgramUniform4fv(g_cur->m.q, g_cur->m.scene3, 1, s3);
    }
    if (g_cur && g_cur->skinned && toolRoot.frame==frame) toolLight.see(g_cur->m,frame);
    if (g_cur && g_cur->m.joints >= 0) town_actor::pose(g_cur->m);
    if (g_cur) fog_blend(g_cur->m);
    if (g_cur && g_cur->surface && g_fog_on && mode == GL_TRIANGLES) {
        world_extras(frame);
        gp_mark(GP_WATER);
        surface_draw(g_cur->m, count, type, idx);
        gp_done();
        return;
    }
    if (g_cur && g_cur->tess) {   // (a cold-fog copy draws what the game asks, as it asks)
        if (mode == GL_TRIANGLES) {
            if (((g_level.has_snow && sdepth() > 0.0f) || (g_level.has_sand && g_snow.sand > 0.0f)) &&
                !(g_cut & (8 | 256)))
                g_layer_frame = frame;
            // The manor's window glass is see-through, yet the game lets it write its depth. The finish turns to the hour what
            // has the sky's depth, so behind a pane the photographed day sky stayed day, beside an open door full of night.
            // Glass leaves no depth: behind it lie the sky and the country as they are.
            bool pane = false;
            if (g_level.number == 0 && st().blend && st().depth_write && st().src == 1 && st().dst == 0x0303) {
                if (g_cur->mirrors < 0) g_cur->mirrors = g.GetUniformLocation(g_game_prog, "sTex0_mirror") >= 0 ? 1 : 0;
                pane = g_cur->mirrors > 0;
            }
            gp_mark(GP_ROOM);
            if (pane) st_depth_mask(false);
            g.DrawElements(GL_PATCHES, count, type, idx);
            if (pane) st_depth_mask(true);
            gp_done();
            ++g_stat_patches;
            if (g_level.number == 0) { distance_view::note(frame); country_season::tick(frame); }
            ++g_home_draws.rooms;
            if (g_pp.done == frame) ++g_home_draws.late;
            if (!(g_cut & 32)) extras_pass(*g_cur, count, type, idx);
            return;
        }
        // not a triangle list: the game's own program draws it
        g.UseProgram(g_game_prog);
        gp_mark(GP_GAME);
        g.DrawElements(mode, count, type, idx);
        gp_done();
        g.UseProgram(g_cur->m.q);
        ++g_stat_other;
        return;
    }
    if (!g_cur) sky_capture(mode, count, type, idx);
    gp_mark(g_cur ? GP_AIR : GP_GAME);
    // The lighthouse keeper uses LON_BOSS and has no use for her staff (occasions.inl).
    // The two contiguous staff materials
    // (1226, 1227) occupy [4608,9486) in its opaque range. Keep both hands
    // and the separate transparent face draw. The town rig stays intact.
    if(count==72033 && g_level.number==0 && mode==GL_TRIANGLES &&
       (type==0x1403 || type==GL_UNSIGNED_INT) &&
       stage_set::empty_hands().load(std::memory_order_relaxed)){
        const uintptr_t offset=9486u*(type==GL_UNSIGNED_INT?4u:2u);
        g.DrawElements(mode,4608,type,idx);
        g.DrawElements(mode,count-9486,type,reinterpret_cast<const void*>(uintptr_t(idx)+offset));
        gp_done();
        return;
    }
    const bool homeActor=g_level.number==0 && mode==GL_TRIANGLES && acting::channel().on.load();
    // HGP2 is opt-in. Each draw resolves a pair of wrist-local rows from
    // the same instant as the object matrix. Existing film cues take priority.
    if(g_props.handTexture && grip::handMesh(count) && g_level.number==0 && mode==GL_TRIANGLES &&
       g_cur && g_cur->m.speech>=0 && facePalette.program==g_game_prog && facePalette.frame==frame){
        const int climbs=homeActor?0:contactpose::lent().load(std::memory_order_relaxed);
        const int gear=homeActor || climbs?0:grip::tool().load(std::memory_order_relaxed);
        float hands[8]={-1,-1,count==8436?937.f:1245.f,-5.f,0,0,0,0};
        bool legacy=false;
        if(homeActor){
            const auto set=props::channel().read();
            legacy=set.penGrip>0 || set.phoneGrip>0 || grip::pointing().load()>0 || grip::bookEdge().load()>0;
        }
        for(int side=0;side<2 && !legacy;++side) {
            auto cue=homeActor?contactpose::channel(side).get():contactpose::Cue{};
            if(climbs==1)cue=contactpose::channel(side,contactpose::Climb).get();
            else if(!homeActor && cfg_testing())cue=contactpose::channel(side,contactpose::Trial).get();
            if(!cue.name && !(side && gear))continue;
            const int row=g_props.handAtlas.find(count,side,cue.name,gear);
            if(row<0)continue;
            const auto& record=g_props.handAtlas.list[row];
            if(record.tool && (!cue.name || cue.held))
                g_props.bind_tool(facePalette.pose,g_cur->m.c_view,int(record.tool),side,&record);
            hands[side]=float(row*contactpose::keys); hands[4+side]=cue.name?cue.phase:1.f;
            if(cfg_testing()) {
                static int shown[2]={-1,-1};
                if(shown[side]!=row){
                    log("hand: fit side=%d row=%d count=%d tool=%u",side,row,count,record.tool);
                    shown[side]=row;
                }
            }
        }
        if(hands[0]>=0 || hands[1]>=0){
            GLint active=0,bound=0;
            g.GetIntegerv(GL_ACTIVE_TEXTURE,&active);
            g.ActiveTexture(GL_TEXTURE0+7);
            g.GetIntegerv(GL_TEXTURE_BINDING_2D_,&bound);
            g.BindTexture(GL_TEXTURE_2D,g_props.handTexture);
            g.Uniform4fv(g_cur->m.speech,2,hands);
            g.DrawElements(mode,count,type,idx);
            const float clear[8]{};
            g.Uniform4fv(g_cur->m.speech,2,clear);
            g.BindTexture(GL_TEXTURE_2D,GLuint(bound));
            g.ActiveTexture(GLenum(active));
            gp_done();
            return;
        }
    }
    // Use the skinned hand draw only. Never leave the pose on the next actor.
    if(grip::handMesh(count) && g_level.number==0 && mode==GL_TRIANGLES && !homeActor && !contactpose::lent().load(std::memory_order_relaxed)){
        const int toolId=grip::tool().load(std::memory_order_relaxed);
        const bool heldTool=toolId && g_cur && facePalette.program==g_game_prog && facePalette.frame==frame;
        if(heldTool)g_props.bind_tool(facePalette.pose,g_cur->m.c_view,toolId);
        const float weight=heldTool?1.f:grip::read();
        if(weight>0 && g_cur && g_cur->m.speech>=0){
            const auto curl=heldTool?grip::Curl{1.16f,1.28f,4.f}:grip::curl(weight);
            const float hands[]={curl.index,curl.little,curl.thumb,-2.f}, clear[4]{};
            g.Uniform4fv(g_cur->m.speech,1,hands);
            g.DrawElements(mode,count,type,idx);
            g.Uniform4fv(g_cur->m.speech,1,clear);
            if(cfg_testing() && !heldTool){
                static unsigned long long last=kNever;
                if(last!=frame){
                    log("pair: finger %d weight %.2f",count,weight);
                    last=frame;
                }
            }
            gp_done();
            return;
        }
    }
    if(const float two=homeActor && grip::handMesh(count) ? grip::pointing().load(std::memory_order_relaxed) : 0.f; two>0 && g_cur && g_cur->m.speech>=0){
        const float hands[]={two,0,0,-3.f}, clear[4]{};
        g.Uniform4fv(g_cur->m.speech,1,hands);
        g.DrawElements(mode,count,type,idx);
        g.Uniform4fv(g_cur->m.speech,1,clear);
        gp_done();
        return;
    }
    if(homeActor && count==8436 && g_cur && g_cur->m.speech>=0){
        const float load=grip::bookEdge().load(std::memory_order_relaxed);
        if(load>0){
            const float hands[]={load,0,0,-4.f}, clear[4]{};
            g.Uniform4fv(g_cur->m.speech,1,hands);
            g.DrawElements(mode,count,type,idx);
            g.Uniform4fv(g_cur->m.speech,1,clear);
            gp_done();
            return;
        }
    }
    if(homeActor && g_props.grips && grip::handMesh(count)){
        const auto pose=props::channel().read();
        if(pose.penGrip>0 || pose.phoneGrip>0){
            if(cfg_testing()){
                static int last=-1;
                const int kind=pose.penGrip>0?2:1;
                if(kind!=last){
                    log("cinema: grip %d indices %d shader %d",kind,count,g_cur?g_cur->m.speech:-1);
                    last=kind;
                }
            }
            if(count==8436 && g_cur && g_cur->m.speech>=0){
                if(pose.penGrip>0 && facePalette.program==g_game_prog && facePalette.frame==frame)
                    g_props.bind_pen(facePalette.pose,g_cur->m.c_view);
                const float hands[]={pose.penGrip,pose.phoneGrip,0,-1}, clear[4]{};
                GLint active=0,bound=0;
                g.GetIntegerv(GL_ACTIVE_TEXTURE,&active);
                g.ActiveTexture(GL_TEXTURE0+7);
                g.GetIntegerv(GL_TEXTURE_BINDING_2D_,&bound);
                g.BindTexture(GL_TEXTURE_2D,g_props.grips);
                g.Uniform4fv(g_cur->m.speech,1,hands);
                g.DrawElements(mode,count,type,idx);
                g.Uniform4fv(g_cur->m.speech,1,clear);
                g.BindTexture(GL_TEXTURE_2D,GLuint(bound));
                g.ActiveTexture(GLenum(active));
                gp_done();
                return;
            }
        }
    }
    if(g_cur && g_cur->m.speech>=0 && mode==GL_TRIANGLES &&
        (acting::channel().on.load() || (g_level.number==0 && count==98544))){
        const auto npc=acting::channel().read().npc;
        const auto& v=npc.face;
        const bool host=g_level.number==0 && count==98544;
        bool match=v.indices && count==v.indices;
        if(host || match){
            const float data[]={match?npc.x:1.e8f,npc.y,npc.z,host?3.f:1.f,float(v.joint),v.y,v.z,v.width,
                                npc.shape.jaw,npc.shape.round,npc.shape.wide,npc.shape.bite,
                                // The host (Larson) keeps a still face: speech moves the mouth only.
                                host?0.f:npc.smile,host?0.f:npc.brow,host?0.f:npc.lid,
                                count==10560 && v.joint==14 ? 1.f : count==30036 && v.joint==2 ? 2.f : 0.f};
            const float blank[4]{};
            g.Uniform4fv(g_cur->m.speech,4,data);
            g.DrawElements(mode,count,type,idx);
            g.Uniform4fv(g_cur->m.speech,1,blank);
            if(cfg_testing()){
                static GLsizei prior=0;
                static int lastJoint=-1, lastSmile=-1, lastJaw=-1;
                int smile=int(npc.smile*2.f), jaw=int(npc.shape.jaw>.22f);
                if(count!=prior || lastJoint!=v.joint || (host && match && (smile!=lastSmile || jaw!=lastJaw)))
                    log("Home: speaking rig %d joint %d smile %.2f brow %.2f jaw %.2f",
                        count,v.joint,npc.smile,npc.brow,npc.shape.jaw);
                prior=count; lastJoint=v.joint; lastSmile=smile; lastJaw=jaw;
            }
            gp_done();
            return;
        }
    }
    const bool head=count==22140;
    const bool detail=count==120 && facePalette.head;
    if ((head || detail) && mode==GL_TRIANGLES && g_game_prog &&
        acting::channel().on.load(std::memory_order_acquire) &&
        facePalette.program==g_game_prog && facePalette.frame==frame &&
        facePalette.location>=0 && g.GetUniformLocation(g_game_prog,"uJoints[0]")==facePalette.location) {
        const GLint target=g_cur ? mapped(g_cur->m,facePalette.location):facePalette.location;
        if (target>=0) {
            facePalette.head=true;
            float posed[96*4];
            std::memcpy(posed,facePalette.pose,sizeof(posed));
            const auto p=acting::channel().read();
            acting::deform(posed,p);
            g.Uniform4fv(target,96,posed);
            g.DrawElements(mode,count,type,idx);
            g.Uniform4fv(target,96,facePalette.pose);
            gp_done();
            return;
        }
    }
    if (g_cur && veh_gl::draw_qualified_vehicle(g_cur->m.veh, mode, count, type, idx, st().blend, static_cast<GLint>(st().src) == GL_ONE_)) {
        gp_done();
        return;
    }
    g.DrawElements(mode, count, type, idx);
    gp_done();
}
void RK_API hk_draw_elements(GLenum mode, GLsizei count, GLenum type, const void* idx) {
    if (g_later_waits) later_peek();
    if (!shortage::spare(shortage::Picture, [&] { do_draw_elements(mode, count, type, idx); })) g.DrawElements(mode, count, type, idx);
}

// ------------------------------------------------------------------------------------------------ frames
// The end of each frame (the game's SwapBuffers): the card's time for the frame (GL timestamps at the start and end
// of each frame, read a few frames later, never waited for), the statistics, auto quality: in a level, while the card
// takes longer than the monitor waits (up to 60 a second) for 8 s and the governor has nothing left to give, one tier lower. Also
// the GL state read again (in case anything besides the game changed it).
struct Timer {
    GLuint q[8][2] = {};    // a ring of frames: their start and end timestamps
    bool used[8] = {};
    int slot = 0;
    bool ok = false, tried = false;
    // auto quality's window
    double win_ms = 0, win_gpu = 0;
    int win_frames = 0, win_gpu_n = 0;
    int slow_wins = 0;
    LARGE_INTEGER last = {};
    ULONGLONG changed = 0;   // when the tier last changed
};
Timer g_tm;
void frame_timer_end() {
    if (!g_tm.ok) return;
    if (g_pf.on) g_clock.stop();
    g.QueryCounter(g_tm.q[g_tm.slot][1], GL_TIMESTAMP_);
    g_tm.used[g_tm.slot] = true;
}
// the card's time for the frame 4 back (-1: not there)
double frame_timer_read() {
    if (!g_tm.ok) return -1.0;
    const int s = (g_tm.slot + 4) & 7;
    if (!g_tm.used[s]) return -1.0;
    GLint avail = 0;
    g.GetQueryObjectiv(g_tm.q[s][1], GL_QUERY_RESULT_AVAILABLE_, &avail);
    if (!avail) return -1.0;
    unsigned long long a = 0, b = 0;
    g.GetQueryObjectui64v(g_tm.q[s][0], GL_QUERY_RESULT_, &a);
    g.GetQueryObjectui64v(g_tm.q[s][1], GL_QUERY_RESULT_, &b);
    g_tm.used[s] = false;
    return b > a ? (b - a) / 1e6 : -1.0;
}
void frame_timer_start() {
    if (!g_tm.tried) {
        g_tm.tried = true;
        g_tm.ok = g.GenQueries && g.QueryCounter && g.GetQueryObjectiv && g.GetQueryObjectui64v;
        if (g_tm.ok) g.GenQueries(16, &g_tm.q[0][0]);
        log("rock: the card's time per frame %s", g_tm.ok ? "is measured (timestamps)" : "cannot be measured here");
    }
    if (!g_tm.ok) return;
    g_tm.slot = (g_tm.slot + 1) & 7;
    g.QueryCounter(g_tm.q[g_tm.slot][0], GL_TIMESTAMP_);
}
double monitor_ms();     // the monitor's time for one picture (SwapWait, below)
void auto_quality(double frame_ms, double gpu_ms) {
    Timer& t = g_tm;
    if (g_quality != 0) {
        t.win_ms = t.win_gpu = 0;
        t.win_frames = t.win_gpu_n = t.slow_wins = 0;
        return;
    }
    const bool in_level = in_any_level() && g_fog_on;   // (in a level, not in the inventory ring)
    bool pending = false;
    for (const auto& kv : g_swaps) pending = pending || kv.second.pending || kv.second.bg_wait;
    if (!in_level || frame_ms > 250.0 || pending || !rock_mod.on) {   // loading, menus, a hitch, copies being made
        t.win_ms = t.win_gpu = 0;
        t.win_frames = t.win_gpu_n = 0;
        t.slow_wins = 0;
        return;
    }
    t.win_ms += frame_ms;
    ++t.win_frames;
    if (gpu_ms >= 0) {
        t.win_gpu += gpu_ms;
        ++t.win_gpu_n;
    }
    if (t.win_ms < 4000.0) return;
    const double fps = t.win_frames * 1000.0 / t.win_ms;
    const double gpu = t.win_gpu_n ? t.win_gpu / t.win_gpu_n : -1.0;
    t.win_ms = t.win_gpu = 0;
    t.win_frames = t.win_gpu_n = 0;
    const int tier = tier_now();
    // Against the monitor's own time for a picture, as far as 60 a second: with V-sync a card that takes 18 ms makes 30 or 40, not 55.
    // On faster monitors 60 is still what a quality is chosen for. The governor gives way first, what is finest and least missed;
    // only when it has no step left does a whole quality go.
    const double budget = (std::max)(1000.0 / 60.0, (std::min)(1000.0 / 30.0, monitor_ms()));
    const bool spent = !g_govern || g_governor.step == Governor::kSteps;
    const bool slow = gpu >= 0 ? gpu > 1.02 * budget && spent && Governor::brakes(gpu, 1000.0 / fps) : fps < 0.7 * 1000.0 / budget;
    const bool fast = gpu >= 0 ? gpu < .81 * budget : fps > .93 * 1000.0 / budget;
    if (!g_parallel) {
        // On sync-compile drivers (e.g. Intel Arc), scale tessellation dynamically via uniforms instead of rebuilding
        // shaders mid-game (avoids first-draw ISA compile stalls and visual pop, and recovers detail when load drops).
        if (slow) {
            if (g_dyn_tess < 2.49f) {
                const float next = g_dyn_tess * 1.25f > 2.5f ? 2.5f : g_dyn_tess * 1.25f;
                log("rock: quality auto: %.0f fps, card %.1f ms: dynamic tessellation scale %.2f -> %.2f (no recompile)",
                    fps, gpu, g_dyn_tess, next);
                g_dyn_tess = next;
                ++g_params_gen;
                t.changed = GetTickCount64();
            }
        } else if (fast && g_dyn_tess > 1.01f && GetTickCount64() - t.changed >= 6000) {
            const float next = g_dyn_tess * 0.8f < 1.05f ? 1.0f : g_dyn_tess * 0.8f;
            log("rock: quality auto: %.0f fps, card %.1f ms: dynamic tessellation scale %.2f -> %.2f",
                fps, gpu, g_dyn_tess, next);
            g_dyn_tess = next;
            ++g_params_gen;
            t.changed = GetTickCount64();
        }
        return;
    }
    if (!slow) { t.slow_wins = 0; return; }
    if (++t.slow_wins < 2) return;   // require 2 consecutive slow 4 s windows (8 s sustained) before stepping down
    t.slow_wins = 0;
    if (tier == Q_LOWEST || GetTickCount64() - t.changed < 8000) return;
    log("rock: quality auto: %.0f frames a second, the card %.1f ms a frame: from %s to %s", fps, gpu, kTier[tier].name,
        kTier[tier - 1].name);
    g_auto_tier = tier - 1;
    g_tier = tier - 1;
    t.changed = GetTickCount64();
    g_rebuild = true;
}
// Between that and the quality chosen: the finest details give way while a picture takes the card longer than the monitor waits.
void govern(double frame_ms, double gpu_ms) {
    if (!g_govern || !rock_mod.on || (card::trial & 4)) { if (g_governor.step) ++g_params_gen; g_governor.step = 0; return; }
    if (!in_any_level() || !g_fog_on || frame_ms > 250.0) { g_governor.rest(); return; }
    if (gpu_ms < 0 || !g_governor.frame(gpu_ms, monitor_ms(), frame_ms)) return;
    ++g_params_gen;                                 // (the pieces' length goes to every program: set_view)
    log("rock: the card takes %.1f ms of the monitor's %.1f: step %d of %d gives way", gpu_ms, monitor_ms(), g_governor.step, Governor::kSteps);
}
// The measuring at the end of a frame: the slow-frame line; with profile=1 the draws' timestamps of 4 frames ago,
// the 2 s line, and the cuts ([rock] debug_cut, read every 2 s: a change makes the copies again).
int g_shot_want = 0, g_shot_done = 0;   // the measuring mode's screenshot (debug_shot below)
void prof_frame(double ms, double gpu) {
    Profile& p = g_pf;
    if (ms > 60.0 && in_any_level() && g_fog_on) {
        static ULONGLONG last = 0;
        const ULONGLONG now = GetTickCount64();
        if (now - last > 1000) {
            last = now;
            log("rock: a slow frame, %.0f ms (the card %.1f ms); this mod in it: %.1f ms in the hooks, %.1f compiling, "
                "%.1f level uploads, %.1f waves", ms, gpu, p.cpu_frame[CP_HOOKS], p.cpu_frame[CP_COMPILE],
                p.cpu_frame[CP_LEVEL], p.cpu_frame[CP_WAVES]);
        }
    }
    for (double& c : p.cpu_frame) c = 0.0;
    if (!p.on) return;
    if (!card::listener) {
        g_clock.gen = g.GenQueries; g_clock.count = g.QueryCounter; g_clock.get = g.GetQueryObjectiv; g_clock.time = g.GetQueryObjectui64v;
        card::listener = [](int part) { g_clock.mark(part); };
    }
    g_clock.turn();
    p.slot = (p.slot + 1) & 3;
    const int s = p.slot;   // (its draws are from 4 frames ago; this frame's go into it next)
    if (p.n[s] && gp_ok()) {
        GLint avail = 0;
        g.GetQueryObjectiv(p.q[s][p.n[s] * 2 - 1], GL_QUERY_RESULT_AVAILABLE_, &avail);
        if (avail) {
            for (size_t i = 0; i < p.n[s]; ++i) {
                unsigned long long a = 0, b = 0;
                g.GetQueryObjectui64v(p.q[s][i * 2], GL_QUERY_RESULT_, &a);
                g.GetQueryObjectui64v(p.q[s][i * 2 + 1], GL_QUERY_RESULT_, &b);
                const int c = p.cat[s][i];
                if (b > a) p.gpu[c] += (b - a) / 1e6;
                ++p.draws[c];
            }
            ++p.gpu_frames;
        }
    }
    p.n[s] = 0;
    if (ms > 0.0) {
        ++p.frames;
        p.frame_sum += ms;
        if (ms > p.frame_max) p.frame_max = ms;
        if (ms > 25.0) ++p.slow;
    }
    const ULONGLONG now = GetTickCount64();
    if (!p.t0) p.t0 = now;
    if (now - p.cut_asked >= 2000) {
        p.cut_asked = now;
        if (static float told = 0; std::fabs(g_far_real[0] - told) > .08f * told) {
            told = g_far_real[0];
            log("rock: the air: two thirds gone at %.1f blocks, shape %.1f, the edge %.0f..%.0f; under a roof %.2f; level %d, fog of the day %.3f", g_far_real[0] / 1024.f, g_far_real[3],
                g_far_real[1] / 1024.f, g_far_real[2] / 1024.f, g_far_in, g_level.ok ? g_level.number : -1, city_pass::old_fog());
        }
        const int cut = cfg_int(L"rock", L"debug_cut", 0);
        if (cut != g_cut) {
            g_cut = cut;
            g_rebuild = true;
            log("rock: profile: cuts now %d", cut);
        }
        g_shot_want = cfg_int(L"rock", L"debug_shot", g_shot_want);
        g_trace_want = cfg_int(L"rock", L"debug_trace", g_trace_want);
        const int view = cfg_int(L"rock", L"debug_view", g_view);   // (the panel's View: 0 normal, 1 shapes, 2 classes)
        if (view != g_view && view >= 0 && view <= 2) {
            g_view = view;
            ++g_params_gen;
        }
    }
    if (now - p.t0 < 2000 || !p.frames) return;
    char line[840];
    int pending = 0, copies = 0;
    for (const auto& kv : g_swaps) {
        pending += (kv.second.pending != 0 || kv.second.bg_wait) ? 1 : 0;
        copies += kv.second.m.q != 0;
    }
    int at = sprintf_s(line, "rock: profile %s, cuts %d, copies %d (%d compiling): %.1f frames a second (%u over 25 ms, "
                       "the longest %.0f ms); the card a frame:", kTier[tier_now()].name, g_cut, copies, pending,
                       p.frames * 1000.0 / p.frame_sum, p.slow, p.frame_max);
    double total = 0;
    const double gf = p.gpu_frames ? static_cast<double>(p.gpu_frames) : 1.0;
    for (int c = 0; c < GP_N; ++c) {
        total += p.gpu[c];
        if (p.draws[c])
            at += sprintf_s(line + at, sizeof line - at, " %s %.2f ms (%.0f draws),", kGpName[c], p.gpu[c] / gf,
                            p.draws[c] / gf);
    }
    at += sprintf_s(line + at, sizeof line - at, " in all %.2f ms; this mod on the processor a frame:", total / gf);
    for (int c = 0; c < CP_N; ++c)
        at += sprintf_s(line + at, sizeof line - at, " %s %.2f ms%s", kCpName[c], p.cpu[c] / p.frames, c + 1 < CP_N ? "," : "");
    {
        uint32_t v_hd = 0, v_cl = 0, v_cu = 0, v_wr = 0, v_fr = 0;
        ::trmod::veh_rt::lod_stats().reset_window(&v_hd, &v_cl, &v_cu, &v_wr, &v_fr);
        if (v_fr > 0 && at > 0 && static_cast<size_t>(at) < sizeof(line) - 96) {
            at += sprintf_s(line + at, sizeof line - at, "; veh LOD/f hd=%.1f classic=%.1f culled=%.1f wrecks=%.1f",
                            static_cast<double>(v_hd) / v_fr, static_cast<double>(v_cl) / v_fr,
                            static_cast<double>(v_cu) / v_fr, static_cast<double>(v_wr) / v_fr);
        }
    }
    log("%s", line);
    if (g_clock.pictures) {
        double all = 0;
        for (double t : g_clock.sum) all += t;
        at = sprintf_s(line, "rock: passes (way %d, step %d), %.2f ms of the card:", card::trial.load(), g_governor.step, all / g_clock.pictures);
        for (int c = 0; c < card::Parts; ++c)
            if (g_clock.sum[c] > .005 * g_clock.pictures && at < static_cast<int>(sizeof line) - 60)
                at += sprintf_s(line + at, sizeof line - at, " %s %.2f,", card::kName[c], g_clock.sum[c] / g_clock.pictures);
        log("%s", line);
        const double each = g_clock.rounds ? 1.0 / g_clock.rounds : 0.0;
        double own = 0;
        for (double t : g_clock.busy) own += t;
        at = sprintf_s(line, "rock: processor, %.2f ms a picture and %.2f waiting:", own * each, g_clock.wait * each);
        for (int c = 0; c < card::Parts; ++c)
            if (g_clock.busy[c] * each > .02 && at < static_cast<int>(sizeof line) - 60)
                at += sprintf_s(line + at, sizeof line - at, " %s %.2f,", card::kName[c], g_clock.busy[c] * each);
        log("%s", line);
        later_tell();
        if (ocean::sight.asked) log("rock: the sea was in the picture in %u of %u", ocean::sight.seen, ocean::sight.asked);
        ocean::sight.asked = ocean::sight.seen = 0;
        g_clock.clear();
    }
    for (int c = 0; c < GP_N; ++c) { p.gpu[c] = 0; p.draws[c] = 0; }
    for (double& c : p.cpu) c = 0;
    p.gpu_frames = p.frames = p.slow = 0;
    p.frame_sum = p.frame_max = 0;
    p.t0 = now;
}

// The measuring mode's screenshot: [rock] debug_shot=n (read every 2 s) writes the next frame, as drawn, to
// trr_shot_<n>.bmp beside trr.ini (read from the frame itself: the game window need not be in front).
void debug_shot(HDC dc) {
    HWND w = WindowFromDC(dc);
    RECT rc = {};
    if (!w || !GetClientRect(w, &rc) || rc.right < 16 || rc.bottom < 16) return;
    const int W = rc.right, H = rc.bottom;
    static auto ReadPixels = reinterpret_cast<void(RK_API*)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*)>(
        GetProcAddress(GetModuleHandleW(L"opengl32.dll"), "glReadPixels"));
    if (!ReadPixels || !g.BindFramebuffer || !g.ReadBuffer) return;
    GLint readfb = 0, pack = 0, rb = 0;
    g.GetIntegerv(0x8CAA /*GL_READ_FRAMEBUFFER_BINDING*/, &readfb);
    g.GetIntegerv(0x88ED /*GL_PIXEL_PACK_BUFFER_BINDING*/, &pack);
    g.GetIntegerv(0x0C02 /*GL_READ_BUFFER*/, &rb);
    if (pack) g.BindBuffer(0x88EB /*GL_PIXEL_PACK_BUFFER*/, 0);
    g.BindFramebuffer(0x8CA8 /*GL_READ_FRAMEBUFFER*/, 0);
    g.ReadBuffer(0x0405 /*GL_BACK*/);
    std::vector<uint8_t> px(static_cast<size_t>(W) * H * 4);
    ReadPixels(0, 0, W, H, 0x80E1 /*GL_BGRA*/, GL_UNSIGNED_BYTE, px.data());
    g.ReadBuffer(static_cast<GLenum>(rb));
    g.BindFramebuffer(0x8CA8, static_cast<GLuint>(readfb));
    if (pack) g.BindBuffer(0x88EB, static_cast<GLuint>(pack));
    wchar_t path[MAX_PATH];
    swprintf_s(path, L"%s\\trr_shot_%d.bmp", module_dir(), g_shot_want);
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"wb") || !f) return;
    BITMAPFILEHEADER fh = {};
    BITMAPINFOHEADER ih = {};
    ih.biSize = sizeof ih;
    ih.biWidth = W;
    ih.biHeight = H;   // (bottom-up, as GL reads)
    ih.biPlanes = 1;
    ih.biBitCount = 32;
    ih.biSizeImage = static_cast<DWORD>(px.size());
    fh.bfType = 0x4D42;
    fh.bfOffBits = sizeof fh + sizeof ih;
    fh.bfSize = fh.bfOffBits + ih.biSizeImage;
    fwrite(&fh, sizeof fh, 1, f);
    fwrite(&ih, sizeof ih, 1, f);
    fwrite(px.data(), 1, px.size(), f);
    fclose(f);
    log("rock: profile: frame written to %ls (%d x %d)", path, W, H);
}

// ------------------------------------------------------------------------------------------------ the frame-rate readout
// [rock] fps=1 (the panel's Frame rate row): top left over the picture, twice a second, the frames a second, the time
// of a frame (and the slowest of that half second), the card's time of a frame and the quality in use. Drawn last,
// over the game's HUD; the text is drawn with GDI into a small texture whenever it changes.
struct Hud {
    double sum = 0, worst = 0, gsum = 0;
    int n = 0, gn = 0;
    ULONGLONG t0 = 0;
    wchar_t text[160] = {};
    bool fresh = false;   // the text changed since the texture was made
    GLuint tex = 0;
    int tw = 0, th = 0, font = 0;
};
Hud g_hud;
volatile bool g_hud_on = false;

#include "home_record.inl"

void hud_count(double ms, double gpu) {
    if (home_record::message) return;
    Hud& h = g_hud;
    if (!g_hud_on) {
        h.n = h.gn = 0;
        h.sum = h.gsum = h.worst = 0;
        h.t0 = 0;
        return;
    }
    if (ms > 0.0 && ms < 2000.0) {
        h.sum += ms;
        ++h.n;
        if (ms > h.worst) h.worst = ms;
    }
    if (gpu >= 0.0) {
        h.gsum += gpu;
        ++h.gn;
    }
    const ULONGLONG now = GetTickCount64();
    if (!h.t0) h.t0 = now;
    if (now - h.t0 < 500 || !h.n) return;
    const double avg = h.sum / h.n;
    wchar_t card[48] = L"";
    if (h.gn) swprintf_s(card, L"     card %.1f ms", h.gsum / h.gn);
    swprintf_s(h.text, L"%.0f fps     %.1f ms a frame (slowest %.0f)%ls     %hs%ls", 1000.0 / avg, avg, h.worst, card,
               kTier[tier_now()].name, g_quality == 0 ? L" (auto)" : L"");
    h.fresh = true;
    h.t0 = now;
    h.n = h.gn = 0;
    h.sum = h.gsum = h.worst = 0;
}

// the text into the texture, px high: white on black (its green is the coverage)
void hud_paint(int px) {
    Hud& h = g_hud;
    const int len = static_cast<int>(wcslen(h.text));
    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc) return;
    HFONT f = CreateFontW(-px, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                          CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HGDIOBJ of = SelectObject(dc, f);
    SIZE sz = {};
    GetTextExtentPoint32W(dc, h.text, len, &sz);
    const int pad = px / 2 > 2 ? px / 2 : 2, w = sz.cx + 2 * pad, ht = sz.cy + pad;
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -ht;   // top down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bm = w > 0 && ht > 0 ? CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0) : nullptr;
    if (bm && bits) {
        HGDIOBJ ob = SelectObject(dc, bm);
        memset(bits, 0, static_cast<size_t>(w) * static_cast<size_t>(ht) * 4);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        TextOutW(dc, pad, pad / 2, h.text, len);
        GdiFlush();
        with_texture(kPostUnit, GL_TEXTURE_2D, h.tex, [&] {
            g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(GL_RGBA8), w, ht, 0, GL_RGBA, GL_UNSIGNED_BYTE, bits);
        });
        h.tw = w;
        h.th = ht;
        SelectObject(dc, ob);
    }
    if (bm) DeleteObject(bm);
    SelectObject(dc, of);
    DeleteObject(f);
    DeleteDC(dc);
}

// over the finished frame, at the top left of the window, the GL state left as it was
void hud_draw(HDC dc) {
    Hud& h = g_hud;
    if ((!g_hud_on && !home_record::message) || !h.text[0] || !post_build()) return;
    RECT rc = {};
    const HWND wnd = WindowFromDC(dc);
    if (!wnd || !GetClientRect(wnd, &rc) || rc.right <= 0 || rc.bottom <= 0) return;
    const int H = rc.bottom, px = H / 52 > 12 ? H / 52 : 12;
    if (h.fresh || px != h.font) {
        hud_paint(px);
        h.fresh = false;
        h.font = px;
    }
    if (!h.tex || h.tw <= 0) return;
    const Post& p = g_pp;
    GLint drawfb = 0, vao = 0, active = 0, prog = 0, vp[4] = {};
    g.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING_, &drawfb);
    g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_, &vao);
    g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
    g.GetIntegerv(0x8B8D /*GL_CURRENT_PROGRAM*/, &prog);
    g.GetIntegerv(GL_VIEWPORT_, vp);
    const GLboolean depth_test = g.IsEnabled(GL_DEPTH_TEST_), stencil = g.IsEnabled(GL_STENCIL_TEST_),
                    scissor = g.IsEnabled(GL_SCISSOR_TEST_), srgb = g.IsEnabled(GL_FRAMEBUFFER_SRGB_);
    const GlState& t = st();
    const bool blend = t.blend, cull = t.cull, depth_write = t.depth_write;
    const GLenum src = t.src, dst = t.dst;
    constexpr GLenum GL_ONE_MINUS_SRC_ALPHA_ = 0x0303;
    if (depth_test) g.Disable(GL_DEPTH_TEST_);
    if (stencil) g.Disable(GL_STENCIL_TEST_);
    if (scissor) g.Disable(GL_SCISSOR_TEST_);
    if (srgb) g.Disable(GL_FRAMEBUFFER_SRGB_);
    if (cull) st_enable(GL_CULL_FACE, false);
    if (depth_write) st_depth_mask(false);
    if (!blend) st_enable(GL_BLEND, true);
    st_blend_func(GL_ONE_, GL_ONE_MINUS_SRC_ALPHA_);
    g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, 0);
    const int m = px * 2 / 3;
    g.Viewport(m, H - m - h.th, h.tw, h.th);
    g.BindVertexArray(p.vao);
    g.ActiveTexture(GL_TEXTURE0 + kPostUnit);
    g.BindTexture(GL_TEXTURE_2D, h.tex);
    g.UseProgram(p.p_hud);
    const GLint u = kPostUnit;
    const float r[4] = {1.0f / static_cast<float>(h.tw), 1.0f / static_cast<float>(h.th), 0.0f, 0.0f};
    g.ProgramUniform1iv(p.p_hud, p.hu_tex, 1, &u);
    g.ProgramUniform4fv(p.p_hud, p.hu_res, 1, r);
    g.DrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
    // the game's state back
    g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, static_cast<GLuint>(drawfb));
    g.Viewport(vp[0], vp[1], vp[2], vp[3]);
    g.ActiveTexture(static_cast<GLenum>(active));
    g.BindVertexArray(static_cast<GLuint>(vao));
    g.UseProgram(static_cast<GLuint>(prog));
    st_blend_func(src, dst);
    if (!blend) st_enable(GL_BLEND, false);
    if (depth_write) st_depth_mask(true);
    if (cull) st_enable(GL_CULL_FACE, true);
    if (srgb) g.Enable(GL_FRAMEBUFFER_SRGB_);
    if (scissor) g.Enable(GL_SCISSOR_TEST_);
    if (stencil) g.Enable(GL_STENCIL_TEST_);
    if (depth_test) g.Enable(GL_DEPTH_TEST_);
}

// Issue a tiny 1-triangle / 1-patch off-screen draw so drivers that compile final GPU ISA lazily on first draw
// (e.g. Intel Arc Xe-LPG) finish pipeline compilation during pre-compile instead of stalling mid-gameplay.
void warmup_program(GLuint prog, bool tess, bool bind_ssbo) {
    if (!prog || !g_ssr_ok || !g.GenVertexArrays || !g.DrawArraysInstanced || !g.Viewport) return;
    struct WarmTarget { bool tried = false, ok = false; GLuint fbo = 0, col = 0, dep = 0, vao = 0; };
    static WarmTarget w;
    GLint drawfb = 0, vao = 0, prev_prog = 0, vp[4] = {};
    g.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING_, &drawfb);
    g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_, &vao);
    g.GetIntegerv(GL_CURRENT_PROGRAM_, &prev_prog);
    g.GetIntegerv(GL_VIEWPORT_, vp);
    if (!w.tried) {
        w.tried = true;
        GLint active = 0, bound = 0, unpack = 0;
        g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
        g.GetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpack);
        if (unpack) g.BindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
        g.ActiveTexture(GL_TEXTURE0 + kPostUnit);
        g.GetIntegerv(GL_TEXTURE_BINDING_2D_, &bound);
        g.GenTextures(1, &w.col);
        g.BindTexture(GL_TEXTURE_2D, w.col);
        g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(GL_RGBA8), 4, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_NEAREST));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_NEAREST));
        g.GenTextures(1, &w.dep);
        g.BindTexture(GL_TEXTURE_2D, w.dep);
        g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(GL_DEPTH_COMPONENT24_), 4, 4, 0, GL_DEPTH_COMPONENT_,
                     GL_UNSIGNED_INT, nullptr);
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_NEAREST));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_NEAREST));
        g.BindTexture(GL_TEXTURE_2D, static_cast<GLuint>(bound));
        if (unpack) g.BindBuffer(GL_PIXEL_UNPACK_BUFFER, static_cast<GLuint>(unpack));
        g.ActiveTexture(static_cast<GLenum>(active));
        g.GenFramebuffers(1, &w.fbo);
        g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, w.fbo);
        g.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER_, GL_COLOR_ATTACHMENT0_, GL_TEXTURE_2D, w.col, 0);
        g.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER_, GL_DEPTH_ATTACHMENT_, GL_TEXTURE_2D, w.dep, 0);
        g.DrawBuffer(GL_COLOR_ATTACHMENT0_);
        w.ok = g.CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER_) == GL_FRAMEBUFFER_COMPLETE_;
        g.GenVertexArrays(1, &w.vao);
        g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, static_cast<GLuint>(drawfb));
        for (int e = 0; e < 16 && g.GetError(); ++e) {}
    }
    if (!w.ok || !w.vao) return;
    const GLboolean depth_test = g.IsEnabled(GL_DEPTH_TEST_), stencil = g.IsEnabled(GL_STENCIL_TEST_),
                    scissor = g.IsEnabled(GL_SCISSOR_TEST_), srgb = g.IsEnabled(GL_FRAMEBUFFER_SRGB_),
                    rast_disc = g.IsEnabled(GL_RASTERIZER_DISCARD_);
    const GlState& t = st();
    const bool blend = t.blend, cull = t.cull, depth_write = t.depth_write;
    if (depth_test) g.Disable(GL_DEPTH_TEST_);
    if (stencil) g.Disable(GL_STENCIL_TEST_);
    if (scissor) g.Disable(GL_SCISSOR_TEST_);
    if (srgb) g.Disable(GL_FRAMEBUFFER_SRGB_);
    if (blend) st_enable(GL_BLEND, false);
    if (cull) st_enable(GL_CULL_FACE, false);
    if (depth_write) st_depth_mask(false);
    const bool want_discard = bind_ssbo && tess;
    if (want_discard && !rast_disc) g.Enable(GL_RASTERIZER_DISCARD_);
    else if (!want_discard && rast_disc) g.Disable(GL_RASTERIZER_DISCARD_);
    if (bind_ssbo && grass_gpu_build()) {
        g.BindBufferBase(GL_SHADER_STORAGE_BUFFER_, 6, g_grass_gpu.ctrl_buf);
        g.BindBufferBase(GL_SHADER_STORAGE_BUFFER_, 7, g_grass_gpu.blade_buf);
    }
    g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, w.fbo);
    g.Viewport(0, 0, 4, 4);
    g.BindVertexArray(w.vao);
    if (tess) g.PatchParameteri(GL_PATCH_VERTICES, 3);
    g.UseProgram(prog);
    g.DrawArraysInstanced(tess ? GL_PATCHES : GL_TRIANGLES, 0, 3, 1);
    g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, static_cast<GLuint>(drawfb));
    g.Viewport(vp[0], vp[1], vp[2], vp[3]);
    g.BindVertexArray(static_cast<GLuint>(vao));
    g.UseProgram(static_cast<GLuint>(prev_prog));
    if (want_discard && !rast_disc) g.Disable(GL_RASTERIZER_DISCARD_);
    else if (!want_discard && rast_disc) g.Enable(GL_RASTERIZER_DISCARD_);
    if (depth_write) st_depth_mask(true);
    if (cull) st_enable(GL_CULL_FACE, true);
    if (blend) st_enable(GL_BLEND, true);
    if (srgb) g.Enable(GL_FRAMEBUFFER_SRGB_);
    if (scissor) g.Enable(GL_SCISSOR_TEST_);
    if (stencil) g.Enable(GL_STENCIL_TEST_);
    if (depth_test) g.Enable(GL_DEPTH_TEST_);
    for (int e = 0; e < 16 && g.GetError(); ++e) {}
}

// How long a copy takes to compile on this PC, so the card can say how long is left before the first copy of a batch
// is done: the pace of the last batch compiled here (pace.txt in the cache folder), the first time a pace seen on a
// fast card.
double g_pace_compile = 0.0;          // seconds a copy, compiled
constexpr double kPaceLoad = 0.12;    // seconds a copy loaded from the disk cache (they are taken one each 100 ms)
std::wstring pace_path() {
    if (!g_bin_cache_ok) return {};
    const std::wstring& d = prog_cache_dir();
    return d.empty() ? std::wstring() : d + L"\\pace.txt";
}
double pace_compile() {
    if (g_pace_compile > 0.0) return g_pace_compile;
    g_pace_compile = 0.15;
    const std::wstring path = pace_path();
    FILE* f = nullptr;
    if (!path.empty() && _wfopen_s(&f, path.c_str(), L"rb") == 0 && f) {
        double v = 0.0;
        if (fscanf_s(f, "%lf", &v) == 1 && v > 0.01 && v < 30.0) g_pace_compile = v;
        fclose(f);
    }
    return g_pace_compile;
}
void pace_keep(double each) {
    if (!(each > 0.01 && each < 30.0)) return;
    g_pace_compile = each;
    const std::wstring path = pace_path();
    FILE* f = nullptr;
    if (!path.empty() && _wfopen_s(&f, path.c_str(), L"wb") == 0 && f) {
        fprintf(f, "%.3f\n", each);
        fclose(f);
    }
}

// Seconds still to go in a batch of copies: at first from the usual pace, then more and more from the pace seen in
// it (only that once 8 copies are done).
int card_eta(double elapsed, int done, int total, double each) {
    const int left = total - done;
    if (left <= 0) return 0;
    const double k = done >= 8 ? 1.0 : done / 8.0;
    double usual = each * total - elapsed;
    if (usual < each * left * 0.3) usual = each * left * 0.3;
    const double seen = done > 0 ? elapsed * left / done : usual;
    return static_cast<int>(ceil(usual * (1.0 - k) + seen * k));
}

// The batch of copies pending now, outside the worker contexts' precompile (CompileWatch): once a frame.
void compile_watch_tick(ULONGLONG now) {
    int left = g_ahead_left, fresh = g_ahead_left;
    // Kingsmere's programs, when the game's own are done (g_ahead: they were begun; if there are none, after five seconds). From the driver's
    // cache they come at once: then no word of them.
    static ULONGLONG city_since = 0, first = 0;
    int city = 0;
    if (!first) first = now;
    if (!in_any_level() && (city_since || (!left && !g_cw.on && !g_pc.active && (g_ahead || now - first > 5000)))) {
        if (!city_since) { city_since = now; log("city: its programs are handed to the driver"); }
        city = city_pass::title();
        static bool told = false;
        if (!city && !told) { told = true; log("city: its programs are ready, %.1f s", double(now - city_since) / 1000); }
        left += city;
        if (now - city_since > 1500) fresh += city;
    }
    for (const auto& kv : g_swaps) {
        const Swap& s = kv.second;
        if (!s.pending && !s.bg_wait) continue;
        ++left;
        if (s.bg_wait || !s.cached_q || (s.pending_x && !s.cached_x) || (s.pending_g && !s.cached_g)) ++fresh;
    }
    left += town_actor::ahead(fresh);
    CompileWatch& w = g_cw;
    if (!w.on) {
        if (left <= 0) return;
        w = CompileWatch{};
        w.on = true;
        w.t0 = now;
        w.total = w.left = left;
    }
    if (left < w.left) w.done += w.left - left;
    else w.total += left - w.left;
    w.left = left;
    if (fresh) w.compiled = true;
    w.city = city && left == city;
    const double el = static_cast<double>(now - w.t0) / 1000.0;
    const char* what = w.compiled ? "compiling" : "loading";
    if (!w.shown && left > 0 && (w.compiled || el >= 1.0)) {
        w.shown = true;
        log("rock: %s shaders (%s): %d copies, about %d s", what, kTier[tier_now()].name, w.total,
            card_eta(el, w.done, w.total, w.compiled ? pace_compile() : kPaceLoad));
    }
    if (w.shown && left > 0 && w.done * 4 / w.total > w.logged_q) {
        w.logged_q = w.done * 4 / w.total;
        log("rock: %s shaders %d%% (%d / %d), about %d s left", what, w.done * 100 / w.total, w.done, w.total,
            card_eta(el, w.done, w.total, w.compiled ? pace_compile() : kPaceLoad));
    }
    if (left == 0) {
        w.on = false;
        w.finished_at = now;
        if (w.shown) log("rock: shaders ready: %d copies in %.1f s (%s)", w.total, el,
                         w.compiled ? "compiled" : "from the disk cache");
        if (w.compiled && w.total >= 8) pace_keep(el / w.total);
    }
}

// The card's text for the worker contexts' precompile (g_pc): compiling (85 % of the bar), then warming each copy up
// on the card (the last 15 %).
CardText precompile_text(bool warming, bool finished, int comp_done, int comp_total) {
    const Precompile& pc = g_pc;
    CardText t;
    const int tot = pc.total > 0 ? pc.total : 1;
    const int dn = finished ? tot : (pc.done < tot ? pc.done : tot);
    const int ctot = comp_total > 0 ? comp_total : 1;
    const int cdn = comp_done > ctot ? ctot : (comp_done < 0 ? 0 : comp_done);
    double frac = 1.0;
    if (!finished) {
        if (!warming) frac = 0.85 * (static_cast<double>(cdn) / static_cast<double>(ctot));
        else frac = 0.85 + 0.15 * (static_cast<double>(dn) / static_cast<double>(tot));
    }
    t.pct = finished ? 100 : (static_cast<int>(frac * 100.0) > 99 ? 99 : static_cast<int>(frac * 100.0));
    const ULONGLONG now = GetTickCount64();
    const double elapsed_s = pc.t0 && now > pc.t0 ? static_cast<double>(now - pc.t0) / 1000.0 : 0.0;
    const double warm_s = pc.rooms_total * 0.14 + (tot - dn) * 0.02;
    if (finished) {
        t.state = 2;
        t.took_s = pc.t0 && pc.finished_at > pc.t0 ? static_cast<double>(pc.finished_at - pc.t0) / 1000.0 : elapsed_s;
        swprintf_s(t.count, L"Ready: %d / %d  (Rooms %d, Environment %d)", tot, tot, pc.rooms_total, pc.other_total);
    } else if (warming) {
        t.state = 1;
        const int r_rem = pc.rooms_total > pc.rooms_done ? pc.rooms_total - pc.rooms_done : 0;
        t.eta_s = static_cast<int>(ceil(r_rem * 0.14 + (tot - dn) * 0.02));
        swprintf_s(t.count, L"Warming up: %d / %d  (Rooms %d/%d, Environment %d/%d)", dn, tot, pc.rooms_done,
                   pc.rooms_total, pc.other_done, pc.other_total);
    } else {
        t.state = 0;
        t.eta_s = card_eta(elapsed_s, cdn, ctot, pace_compile()) + static_cast<int>(ceil(warm_s));
        swprintf_s(t.count, L"Compiling: %d / %d  (Rooms %d, Environment %d)", cdn, ctot, pc.rooms_total,
                   pc.other_total);
    }
    return t;
}

// The card's text for any other batch (g_cw).
CardText watch_text(ULONGLONG now) {
    const CompileWatch& w = g_cw;
    CardText t;
    const int tot = w.total > 0 ? w.total : 1;
    const double el = static_cast<double>((w.on ? now : w.finished_at) - w.t0) / 1000.0;
    if (!w.on) {
        t.state = 2;
        t.pct = 100;
        t.took_s = el;
        swprintf_s(t.count, L"Ready: %d / %d shader copies", tot, tot);
        return t;
    }
    t.state = w.city ? 4 : w.compiled ? 0 : 3;
    t.pct = w.done * 100 / tot > 99 ? 99 : w.done * 100 / tot;
    t.eta_s = card_eta(el, w.done, tot, w.compiled ? pace_compile() : kPaceLoad);
    swprintf_s(t.count, L"%ls: %d / %d shader copies", w.compiled ? L"Compiling" : L"Loading", w.done, tot);
    return t;
}

// Paint the card (what, how far, how long, a bar) into g_pc.tex, in the look of everything over the picture (look.h).
void precompile_paint(int W, int H, const CardText& t) {
    if (!look::ready()) return;
    Precompile& pc = g_pc;
    const bool ko = quest_in_korean();
    const float s = (std::min)(float(W) / 1920.f, float(H) / 1080.f);
    const int w = (std::max)(16, int(620 * s)), ht = (std::max)(16, int(92 * s));
    std::vector<uint32_t> bits(static_cast<size_t>(w) * static_cast<size_t>(ht));
    {
        Gdiplus::Bitmap bmp(w, ht, w * 4, PixelFormat32bppPARGB, reinterpret_cast<BYTE*>(bits.data()));
        Gdiplus::Graphics gr(&bmp);
        look::prepare(gr);
        look::Page p = look::page(gr, W, H, 0, ko);
        p.ox = p.oy = 0;
        look::plate(p, 0, 0, 620, 92);
        static const wchar_t* const what[5] = {L"Compiling shaders", L"Warming up shaders", L"Shaders ready", L"Loading shaders", L"Preparing Kingsmere"};
        wchar_t left[64];
        if (t.state == 2) wcscpy_s(left, L"100%");
        else if (t.eta_s <= 1) swprintf_s(left, L"%d%%  \u00B7  almost done", t.pct);
        else if (t.eta_s >= 60) swprintf_s(left, L"%d%%  \u00B7  about %d min %d s left", t.pct, t.eta_s / 60, t.eta_s % 60);
        else swprintf_s(left, L"%d%%  \u00B7  about %d s left", t.pct, t.eta_s);
        look::line(p, menu_word(what[t.state > 4 || t.state < 0 ? 0 : t.state], ko), 26, 34, look::Small, look::Paper);
        look::right(p, menu_word(left, ko), 594, 34, look::Small, look::Soft);
        look::box(p, 26, 64, 568, 5, look::Paper, .26f, 2);
        look::box(p, 26, 64, 568 * float((std::max)(0, (std::min)(100, t.pct))) / 100, 5, t.state == 2 ? look::Mint : look::Gold, 1, 2);
        gr.Flush(Gdiplus::FlushIntentionSync);
    }
    with_texture(kPostUnit, GL_TEXTURE_2D, pc.tex, [&] {
        g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(GL_RGBA8), w, ht, 0, GL_RGBA, GL_UNSIGNED_BYTE, bits.data());
    });
    pc.tw = w;
    pc.th = ht;
    pc.drawn = t;
    pc.drawn_ok = true;
    pc.drawn_at = GetTickCount64();
}

// The card, once a frame (from SwapBuffers): while copies are compiled or loaded, and for 1.8 s once they are ready.
void precompile_draw(HDC dc) {
    Precompile& pc = g_pc;
    const ULONGLONG now = GetTickCount64();
    const bool pc_finished = !pc.active && pc.finished_at != 0 && (now - pc.finished_at < 1800);
    CardText ct;
    if (pc.active || pc_finished) {
        g_cw.on = false;   // (the worker contexts' own count shows)
        const int comp_done = g_bg ? g_bg->batch_done.load(std::memory_order_acquire) : 0;
        const int comp_total = g_bg ? g_bg->batch_total.load(std::memory_order_acquire) : 0;
        const bool warming = pc.active && (!g_bg || g_bg->active_jobs.load(std::memory_order_acquire) <= 0);
        ct = precompile_text(warming, pc_finished, comp_done, comp_total);
    } else {
        compile_watch_tick(now);
        const CompileWatch& w = g_cw;
        if (!w.shown || (!w.on && now - w.finished_at >= 1800)) {
            g_sp_state.store(-1, std::memory_order_release);
            return;
        }
        ct = watch_text(now);
    }
    g_sp_pct.store(ct.pct, std::memory_order_relaxed);
    g_sp_eta.store(ct.eta_s, std::memory_order_relaxed);
    g_sp_done.store(pc.active || pc_finished ? pc.done : g_cw.done, std::memory_order_relaxed);
    g_sp_total.store(pc.active || pc_finished ? pc.total : g_cw.total, std::memory_order_relaxed);
    g_sp_state.store(ct.state, std::memory_order_release);
    if (menu_is_open()) return;   // (a TRR menu over the game shows it at its foot instead)
    if (!post_build()) return;
    RECT rc = {};
    const HWND wnd = WindowFromDC(dc);
    if (!wnd || !GetClientRect(wnd, &rc) || rc.right <= 0 || rc.bottom <= 0) return;
    const int W = rc.right, H = rc.bottom;
    const bool need_paint = !pc.tex || pc.tw <= 0 || !pc.drawn_ok || !ct.same(pc.drawn) ||
                            (ct.state != 2 && now - pc.drawn_at >= 250);
    if (need_paint) precompile_paint(W, H, ct);
    if (!pc.tex || pc.tw <= 0) return;
    const Post& p = g_pp;
    GLint drawfb = 0, vao = 0, active = 0, prog = 0, vp[4] = {};
    g.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING_, &drawfb);
    g.GetIntegerv(GL_VERTEX_ARRAY_BINDING_, &vao);
    g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
    g.GetIntegerv(GL_CURRENT_PROGRAM_, &prog);
    g.GetIntegerv(GL_VIEWPORT_, vp);
    const GLboolean depth_test = g.IsEnabled(GL_DEPTH_TEST_), stencil = g.IsEnabled(GL_STENCIL_TEST_),
                    scissor = g.IsEnabled(GL_SCISSOR_TEST_), srgb = g.IsEnabled(GL_FRAMEBUFFER_SRGB_);
    const GlState& t = st();
    const bool blend = t.blend, cull = t.cull, depth_write = t.depth_write;
    const GLenum src = t.src, dst = t.dst;
    constexpr GLenum GL_ONE_MINUS_SRC_ALPHA_ = 0x0303;
    if (depth_test) g.Disable(GL_DEPTH_TEST_);
    if (stencil) g.Disable(GL_STENCIL_TEST_);
    if (scissor) g.Disable(GL_SCISSOR_TEST_);
    if (srgb) g.Disable(GL_FRAMEBUFFER_SRGB_);
    if (cull) st_enable(GL_CULL_FACE, false);
    if (depth_write) st_depth_mask(false);
    if (!blend) st_enable(GL_BLEND, true);
    st_blend_func(GL_ONE_, GL_ONE_MINUS_SRC_ALPHA_);
    g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, 0);
    const int x0 = W - pc.tw - H * 80 / 1080, y0 = H * 46 / 1080;      // bottom right, clear of speech, keys and lists (docs/SCREEN.md)
    g.Viewport(x0, y0, pc.tw, pc.th);
    g.BindVertexArray(p.vao);
    g.ActiveTexture(GL_TEXTURE0 + kPostUnit);
    g.BindTexture(GL_TEXTURE_2D, pc.tex);
    g.UseProgram(p.p_ui);
    const GLint u = kPostUnit;
    g.ProgramUniform1iv(p.p_ui, p.ui_tex, 1, &u);
    g.DrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
    g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, static_cast<GLuint>(drawfb));
    g.Viewport(vp[0], vp[1], vp[2], vp[3]);
    g.ActiveTexture(static_cast<GLenum>(active));
    g.BindVertexArray(static_cast<GLuint>(vao));
    g.UseProgram(static_cast<GLuint>(prog));
    st_blend_func(src, dst);
    if (!blend) st_enable(GL_BLEND, false);
    if (depth_write) st_depth_mask(true);
    if (cull) st_enable(GL_CULL_FACE, true);
    if (srgb) g.Enable(GL_FRAMEBUFFER_SRGB_);
    if (scissor) g.Enable(GL_SCISSOR_TEST_);
    if (stencil) g.Enable(GL_STENCIL_TEST_);
    if (depth_test) g.Enable(GL_DEPTH_TEST_);
}

}  // namespace

bool rock_shader_progress(ShaderProgress* p) {
    const int state = g_sp_state.load(std::memory_order_acquire);
    if (state < 0 || !g_gl_ready) return false;
    p->state = state;
    p->pct = g_sp_pct.load(std::memory_order_relaxed);
    p->eta_s = g_sp_eta.load(std::memory_order_relaxed);
    p->done = g_sp_done.load(std::memory_order_relaxed);
    p->total = g_sp_total.load(std::memory_order_relaxed);
    return true;
}

namespace {

// How a frame gets to the screen. [rock] swap_mode in a window, swap_full in full screen, while the game's V-sync is on:
//   0 as the game does it   1 glFinish first   2 glFinish, swap at once, wait for Windows' next composition
//   3 as 2 without glFinish   4 wait for the composition, then swap   5 glFinish, the composition, swap
struct SwapWait {
    BOOL(WINAPI* set)(int) = nullptr;
    int(WINAPI* get)() = nullptr;
    HRESULT(WINAPI* flush)() = nullptr;
    bool ready = false, window = false;
    int mode = -1;            // what is being done
    int wanted = -1;          // what would be done if it is fast enough
    ULONGLONG asked = 0;
    HMONITOR screen = nullptr;
    double period = 1000 / 60.0;   // the screen's time per picture, ms
    LARGE_INTEGER last = {};
    SwapPick pick;
    DriverWait driver;
    float last_view[6] = {};
    bool measure = false;
    int interval = 0;
    double deadline = 0;
    LARGE_INTEGER present = {};
} g_sw;
double monitor_ms() { return g_sw.period; }

// Keep one picture per refresh while the driver's blocking wait is
// unreliable. Carry fractional milliseconds forward. Never catch up a
// missed refresh by sending a burst of short frames.
void pace_home(SwapWait& s, LARGE_INTEGER fq) {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    const double now = 1000.0 * t.QuadPart / fq.QuadPart;
    const double step = s.period * (std::max)(1, s.interval);
    if (s.deadline <= now || s.deadline > now + step + 1.0) {
        s.deadline = now + step;
        return;
    }
    Sleep(static_cast<DWORD>(s.deadline - now + 0.5));
    s.deadline += step;
}


void swap_before(HDC dc, bool finished) {
    SwapWait& s = g_sw;
    if (!s.ready) {
        s.ready = true;
        auto wgl = reinterpret_cast<PROC(WINAPI*)(LPCSTR)>(GetProcAddress(GetModuleHandleW(L"opengl32.dll"), "wglGetProcAddress"));
        if (wgl) {
            s.set = reinterpret_cast<decltype(s.set)>(wgl("wglSwapIntervalEXT"));
            s.get = reinterpret_cast<decltype(s.get)>(wgl("wglGetSwapIntervalEXT"));
        }
        if (HMODULE dwm = LoadLibraryW(L"dwmapi.dll")) s.flush = reinterpret_cast<decltype(s.flush)>(GetProcAddress(dwm, "DwmFlush"));
    }
    const ULONGLONG now = GetTickCount64();
    if (now - s.asked >= 250) {
        s.asked = now;
        RECT c = {};
        const HWND w = WindowFromDC(dc);
        MONITORINFOEXW mi = {};
        mi.cbSize = sizeof mi;
        const HMONITOR screen = MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST);
        const bool known = GetMonitorInfoW(screen, &mi) != 0;
        s.window = w && known && GetClientRect(w, &c) &&
                   (c.right < mi.rcMonitor.right - mi.rcMonitor.left || c.bottom < mi.rcMonitor.bottom - mi.rcMonitor.top);
        if (known && screen != s.screen) {
            s.screen = screen;
            DEVMODEW dm = {};
            dm.dmSize = sizeof dm;
            const bool hz = EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 1;
            s.period = 1000.0 / (hz ? dm.dmDisplayFrequency : 60);
            s.pick.reset();
            s.driver = {};
        }
        if (g_level.number == 0) town_actor::on = cfg_int(L"rock", L"city_actor", 1) != 0;
        if (cfg_testing()) {
            g_sight_fade = cfg_int(L"rock", L"sight_fade", 90);
            g_swap_mode = cfg_int(L"rock", L"swap_mode", 2);
            g_swap_full = cfg_int(L"rock", L"swap_full", 1);
            g_overlap = cfg_int(L"rock", L"overlap", 0) != 0;
            g_swap_pick = cfg_int(L"rock", L"swap_pick", 1) != 0;
        }
    }
    const int game = *reinterpret_cast<const int*>(reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr)) + EXE_SWAP_INTERVAL);
    const int request = s.window ? g_swap_mode : g_swap_full;
    const int wanted = game > 0 && s.set && s.flush && request >= 1 && request <= 5 ? request : 0;
    if (wanted != s.wanted || s.interval != game) {
        s.driver = {};
        s.interval = game;
        s.mode = -1;
        s.wanted = wanted;
        s.pick.reset();
    }
    LARGE_INTEGER t, fq;
    QueryPerformanceCounter(&t);
    QueryPerformanceFrequency(&fq);
    const double ms = s.last.QuadPart ? 1000.0 * (t.QuadPart - s.last.QuadPart) / fq.QuadPart : 0.0;
    s.last = t;
    // At Home, keep the completion fence even when the compositor is slow.
    // Never switch full screen to an unfinished back buffer during a heavy scene.
    const bool home = g_level.ok && g_level.number == 0;
    const bool adaptive = wanted && g_swap_pick && !(home && wanted == 1);
    if (!home || !g_swap_pick || !wanted) s.driver = {};
    if (s.driver.timed()) {
        // Use the interpolated view, including scripted cameras and vehicles.
        bool moving = false;
        if (g_cam_frame == frame_id()) {
            for (int i = 0; i < 3; ++i) {
                const float pos = g_fx.view[4*i + 3], dir = g_fx.view[4*i + 2];
                if (std::abs(pos - s.last_view[i]) >= 1.f || std::abs(dir - s.last_view[i+3]) > 0.0005f)
                    moving = true;
                s.last_view[i] = pos;
                s.last_view[i+3] = dir;
            }
        }
        s.driver.elapsed(ms, moving);
    }
    if (!s.driver.timed() && adaptive && s.pick.frame(ms, s.period))
        log("rock: frames to the screen: %.1f ms a frame the even way, %.1f the game's own, %.1f the screen: %s", s.pick.even_ms,
            s.pick.own_ms, s.period, s.pick.state == SwapPick::TRY_OWN ? "trying the game's own" : s.pick.state == SwapPick::TRY_EVEN
            ? "trying the even one again" : s.pick.state == SwapPick::OWN ? "the game's own stays" : "the even one stays");
    // Mode 6 is internal. Keep the GPU completion fence in all Home fallback modes.
    const int mode = s.driver.timed() ? 6 : adaptive && !s.pick.even() ? (home ? 1 : 0) : wanted;
    if (mode != s.mode) {
        log("rock: frames to the screen: mode %d (%s, the game's swap interval %d, the driver's %d)", mode,
            s.window ? "a window" : "full screen", game, s.get ? s.get() : -9);
        if (s.set && game >= 0) s.set(mode >= 2 ? 0 : game);
        s.mode = mode;
        s.deadline = 0;
    }
    if (!finished && (mode == 1 || mode == 2 || mode == 5 || mode == 6) && g.Finish) g.Finish();
    if (mode == 4 || mode == 5) s.flush();
    if (mode == 6) pace_home(s, fq);
    s.measure = home && mode == 1 && g_swap_pick && g.Finish && s.set;
    if (s.measure) QueryPerformanceCounter(&s.present);
}
void swap_after() {
    if (g_sw.measure) {
        LARGE_INTEGER t, fq;
        QueryPerformanceCounter(&t);
        QueryPerformanceFrequency(&fq);
        const double ms = 1000.0 * (t.QuadPart - g_sw.present.QuadPart) / fq.QuadPart;
        if (g_sw.driver.sample(ms, g_sw.period))
            log("rock: repeated blocked Home presents (%.1f ms); pacing by refresh clock", ms);
    }
    if (g_sw.mode != 2 && g_sw.mode != 3) return;
    const ULONGLONG start = GetTickCount64();
    g_sw.flush();
    const double elapsed = double(GetTickCount64() - start);
    if (g_swap_pick && g_sw.pick.composition(elapsed, g_sw.period))
        log("rock: frames to the screen: compositor stalled (%.0f ms); using driver pacing", elapsed);
}

// Rate-limited diagnostics also work when the recorder is not armed.
// A missing interface (-1), a classic flag (0), a missing level volume
// and a late room draw are different events. Only count moving gameplay.
void hd_report(unsigned long long frame, unsigned rooms, bool complete) {
    if (editor_active() || map_is_open() || menu_is_open() || wheel_is_open() ||
        !(raw_input_flags()&15u)) return;
    const auto& h=stable::home_hd();
    const int before=h.before.load(std::memory_order_relaxed);
    const int after=h.after.load(std::memory_order_relaxed);
    const int sim=h.simulation.load(std::memory_order_relaxed);
    const auto& t=g_hd_trace;
    const bool mismatch=t.submitted && (before!=1 || after!=1 || sim!=1 || t.render!=1 || t.swap!=1);
    const bool missing=g_weather_home && (!t.terrain || !complete || !rooms || t.late);
    if (!mismatch && !t.injected && !missing) return;
    static ULONGLONG next=0;
    const auto now=GetTickCount64();
    if (now<next) return;
    next=now+2000;
    log("Home HD frame %llu: poll %d/%d simulation %d render %d present %d test %d terrain %d rooms %u late %u finish %d weather %d",
        frame,before,after,sim,t.render,t.swap,int(t.injected),int(t.terrain),rooms,t.late,int(complete),int(g_weather_home));
}

// Run independently of post and world: a missing world must be visible to
// the diagnostics too. No pixels, driver queries or history texture.
bool home_present_hold(unsigned long long frame) {
    static HomePresent history;
    static float previous[16] = {};
    const auto draws = g_home_draws;
    g_home_draws = {};
    const auto iface = rock_mod.on && g_level.ok && g_level.number == 0 && !eng::three() && g_base
        ? *reinterpret_cast<uint8_t* const*>(g_base + tr1::RVA_IFACE_PTR) : nullptr;
    const bool world = g_fog_on && g_pp.world == frame;
    const bool camera = g_cam_frame == frame;
    const bool complete = world && camera && g_pp.done == frame;
    const bool town = rock_mod.on && g_level.ok && g_level.number==0;
    g_hd_trace.swap = iface ? int(iface[tr1::IFACE_FLAGS] & tr1::IFACE_NEW_GFX) : -1;
    g_hd_trace.submitted = town && complete && draws.rooms!=0;
    g_hd_trace.late = draws.late;
    stable::home_hd().finish(town,g_hd_trace.submitted);
    if (town && game_in_level()) hd_report(frame,draws.rooms,complete);
    const bool active = town && stable::home_hd().resolve(true,g_hd_trace.swap==1) && !(g_cut & (16 | 1024)) &&
        (editor_active() || game_in_level()) && !map_is_open() && !menu_is_open() && !wheel_is_open() &&
        !(game_polling(400) && game_poll_caller() == tr1::RVA_RING_POLL_RET.rva());
    if (!active) {
        history = {};
        return false;
    }
    const bool same = camera && !memcmp(previous, g_fx.view, sizeof previous);
    const bool missing = history.hold(true, complete, draws.rooms, same);
    const bool keep = missing || (camera && !editor_active() && film_home::between_shots(g_fx.view[3], g_fx.view[7], g_fx.view[11]));
    if (camera) memcpy(previous, g_fx.view, sizeof previous);
    if (!keep && testctl::burst_left().load() > 0)
        log("burst: %llu %d %u %u %u %d %d %d %d %.2f %.2f %.2f %.5f %.5f %.5f %.3f %.1f",
            frame, testctl::burst_left().load(), draws.rooms, draws.late, draws.clipped, int(world),
            int(camera), int(g_pp.done==frame), int(g_sky.frame==frame),
            g_fx.view[3], g_fx.view[7], g_fx.view[11], g_fx.view[2], g_fx.view[6], g_fx.view[10],
            g_far_in, g_far_reach);
    if (keep || ((!complete || draws.late) && !cfg_testing())) {
        static ULONGLONG next = 0;
        const ULONGLONG now = GetTickCount64();
        if (now >= next) {
            next = now + 5000;
            log("rock: Home frame %llu, world %d camera %d finish %d rooms %u late %u held %d",
                frame, int(world), int(camera), int(g_pp.done == frame), draws.rooms, draws.late, int(keep));
        }
    }
    if (cfg_testing()) {
        static unsigned frames = 0, absent = 0, no_cam = 0, no_post = 0, sky = 0, late = 0, clips = 0, held = 0;
        ++frames;
        absent += !world;
        no_cam += !camera;
        no_post += g_pp.done != frame;
        sky += g_sky.frame == frame;
        late += draws.late != 0;
        clips += draws.clipped;
        held += keep;
        if (frames >= 120) {
            log("rock: Home frames %u, no camera %u, no finish %u, sky %u, no world %u, late rooms %u, unclipped %u, held %u",
                frames, no_cam, no_post, sky, absent, late, clips, held);
            frames = absent = no_cam = no_post = sky = late = clips = held = 0;
        }
    }
    return keep;
}

#include "editor_gl.inl"

// ---- the sheet the picture is drawn on
// Windows shows the last picture for a while longer than the driver thinks: for a moment, and at times for a second on end, the buffer the
// game had begun to draw its next picture in was still the one on the monitor. What one saw there was that beginning: the game's
// flat day fog (its clear colour) with a few walls in it, or a picture without its grading, sky and weather. "Day flashes up in the night"
// (the owner's film of 23 December: 98 such pictures of 2918). Waiting before SwapBuffers cannot help, for it is the next picture that shows.
// So nothing is drawn in the window's own buffers any more. The game draws on a sheet of ours, and only the finished picture goes over, in
// one copy: whichever buffer Windows looks at, and whenever, there is a whole picture in it.
struct Sheet {
    GLuint fb = 0, colour = 0, depth = 0;
    int w = 0, h = 0;
    bool live = false, off = false, plain = false;     // plain: its bytes can be read as they are, without the sRGB conversion
} g_sheet;
Drawn drawn_on() { return g_sheet.live && g_sheet.plain ? Drawn{g_sheet.fb, g_sheet.colour, g_sheet.depth, g_sheet.w, g_sheet.h} : Drawn{}; }
void(RK_API* g_game_bind_fb)(GLenum, GLuint) = nullptr;
void RK_API hk_bind_framebuffer(GLenum target, GLuint fb) { if (g_later_waits) later_peek(); g_game_bind_fb(target, fb == 0 && g_sheet.live ? g_sheet.fb : fb); }

// After the swap: the next picture begins, on the sheet.
void sheet_begin(HDC dc) {
    Sheet& s = g_sheet;
    if (s.off || !g_game_bind_fb || !g_ssr_ok || !g.GenFramebuffers || !g.BlitFramebuffer) return;
    RECT rc = {};
    if (!GetClientRect(WindowFromDC(dc), &rc) || rc.right < 16 || rc.bottom < 16 || rc.right > 16384 || rc.bottom > 16384) { s.live = false; g.BindFramebuffer(GL_FRAMEBUFFER_, 0); return; }
    if (!s.fb || s.w != rc.right || s.h != rc.bottom) {
        s.live = false;
        g.BindFramebuffer(GL_FRAMEBUFFER_, 0);
        GLint samples = 0, ds = 0, ss = 0;
        g.GetIntegerv(0x80A9 /*GL_SAMPLES*/, &samples);
        for (int e = 0; e < 16 && g.GetError(); ++e) {}
        g.GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER_, GL_DEPTH_, GL_ATT_DEPTH_SIZE, &ds);
        g.GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER_, GL_DEPTH_, GL_ATT_STENCIL_SIZE, &ss);
        if (g.GetError() || samples > 1 || ds != 24) {
            s.off = true;
            log("rock: the sheet: not here (samples %d, depth %d bits, stencil %d): the game draws in the window's own buffer", samples, ds, ss);
            return;
        }
        // Does the window's buffer convert to sRGB when the game asks for it? Drivers answer that question wrongly, so it is tried.
        static const HMODULE ogl = GetModuleHandleW(L"opengl32.dll");
        static const auto Clear = reinterpret_cast<void(RK_API*)(unsigned)>(GetProcAddress(ogl, "glClear"));
        static const auto ClearColor = reinterpret_cast<void(RK_API*)(GLfloat, GLfloat, GLfloat, GLfloat)>(GetProcAddress(ogl, "glClearColor"));
        static const auto Scissor = reinterpret_cast<void(RK_API*)(GLint, GLint, GLsizei, GLsizei)>(GetProcAddress(ogl, "glScissor"));
        static const auto ReadPixels = reinterpret_cast<void(RK_API*)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*)>(GetProcAddress(ogl, "glReadPixels"));
        static const auto GetFloatv = reinterpret_cast<void(RK_API*)(GLenum, GLfloat*)>(GetProcAddress(ogl, "glGetFloatv"));
        if (!Clear || !ClearColor || !Scissor || !ReadPixels || !GetFloatv) { s.off = true; return; }
        GLfloat was[4] = {};
        GLint box[4] = {}, pack = 0;
        GetFloatv(0x0C22 /*GL_COLOR_CLEAR_VALUE*/, was);
        g.GetIntegerv(0x0C10 /*GL_SCISSOR_BOX*/, box);
        g.GetIntegerv(0x88ED /*GL_PIXEL_PACK_BUFFER_BINDING*/, &pack);
        const GLboolean sc = g.IsEnabled(0x0C11), enc = g.IsEnabled(0x8DB9 /*GL_FRAMEBUFFER_SRGB*/);
        if (pack) g.BindBuffer(0x88EB, 0);
        if (!sc) g.Enable(0x0C11);
        if (!enc) g.Enable(0x8DB9);
        Scissor(0, 0, 1, 1);
        ClearColor(.5f, .5f, .5f, 1.f);
        Clear(0x4000);
        uint8_t px[4] = {};
        ReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
        const bool srgb = px[0] > 160;
        ClearColor(was[0], was[1], was[2], was[3]);
        Scissor(box[0], box[1], box[2], box[3]);
        if (!enc) g.Disable(0x8DB9);
        if (!sc) g.Disable(0x0C11);
        if (pack) g.BindBuffer(0x88EB, static_cast<GLuint>(pack));

        GLint bound = 0, unpack = 0;
        g.GetIntegerv(GL_TEXTURE_BINDING_2D_, &bound);
        g.GetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpack);
        if (unpack) g.BindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
        if (!s.colour) g.GenTextures(1, &s.colour);
        if (!s.depth) g.GenTextures(1, &s.depth);
        if (!s.fb) g.GenFramebuffers(1, &s.fb);
        g.BindTexture(GL_TEXTURE_2D, s.colour);
        g.TexImage2D(GL_TEXTURE_2D, 0, srgb ? 0x8C43 /*GL_SRGB8_ALPHA8*/ : static_cast<GLint>(GL_RGBA8), rc.right, rc.bottom, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        for (GLenum f : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) g.TexParameteri(GL_TEXTURE_2D, f, static_cast<GLint>(GL_LINEAR));
        for (GLenum f : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) g.TexParameteri(GL_TEXTURE_2D, f, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        for (int e = 0; e < 16 && g.GetError(); ++e) {}
        if (srgb) g.TexParameteri(GL_TEXTURE_2D, 0x8A48 /*GL_TEXTURE_SRGB_DECODE_EXT*/, 0x8A4A /*GL_SKIP_DECODE_EXT*/);
        s.plain = !g.GetError();                 // (the finish wants the stored values; a card that cannot say so gets its copy)
        g.BindTexture(GL_TEXTURE_2D, s.depth);
        g.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(ss ? GL_DEPTH24_STENCIL8_ : GL_DEPTH_COMPONENT24_), rc.right, rc.bottom, 0,
                     ss ? GL_DEPTH_STENCIL_ : GL_DEPTH_COMPONENT_, ss ? GL_UNSIGNED_INT_24_8_ : GL_UNSIGNED_INT, nullptr);
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_NEAREST));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_NEAREST));
        for (GLenum f : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) g.TexParameteri(GL_TEXTURE_2D, f, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        g.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE_, 0);
        g.BindTexture(GL_TEXTURE_2D, static_cast<GLuint>(bound));
        if (unpack) g.BindBuffer(GL_PIXEL_UNPACK_BUFFER, static_cast<GLuint>(unpack));
        g.BindFramebuffer(GL_FRAMEBUFFER_, s.fb);
        g.FramebufferTexture2D(GL_FRAMEBUFFER_, GL_COLOR_ATTACHMENT0_, GL_TEXTURE_2D, s.colour, 0);
        g.FramebufferTexture2D(GL_FRAMEBUFFER_, ss ? GL_DEPTH_STENCIL_ATTACHMENT_ : GL_DEPTH_ATTACHMENT_, GL_TEXTURE_2D, s.depth, 0);
        const bool ok = g.CheckFramebufferStatus(GL_FRAMEBUFFER_) == GL_FRAMEBUFFER_COMPLETE_ && !g.GetError();
        log("rock: the sheet: %ld x %ld, %s, depth 24 bits, stencil %d: %s", rc.right, rc.bottom, srgb ? "sRGB" : "plain", ss, ok ? "the game draws on it" : "NOT COMPLETE");
        if (!ok) {
            s.off = true;
            g.BindFramebuffer(GL_FRAMEBUFFER_, 0);
            return;
        }
        s.w = rc.right;
        s.h = rc.bottom;
    }
    s.live = true;
    g.BindFramebuffer(GL_FRAMEBUFFER_, s.fb);
}
// A live film must reach the window as one picture. The monitor can see the
// first blit before SwapBuffers, including a frame without focus, bars or words
// if grading is deferred to the window. The film passes use the bound FBO.
bool finish_film(bool held) {
    const Sheet& s = g_sheet;
    if (!s.live || !g_level.ok || g_level.number != 0 || !filmplay::live()) return false;
    if (!held) {
        g.BindFramebuffer(GL_FRAMEBUFFER_, s.fb);
        filmplay::colours(s.w, s.h);
        filmplay::overlay(s.w, s.h);
    }
    return true;
}

// The finished picture goes over once. Debug and menu UI still go on the window.
// Held: nothing is shown this time, and what is on the monitor stays there.
void sheet_show(bool held) {
    Sheet& s = g_sheet;
    if (!s.live) return;
    if (!held) {
        card::part(card::Sheet);
        const GLboolean sc = g.IsEnabled(0x0C11), enc = g.IsEnabled(0x8DB9);
        if (sc) g.Disable(0x0C11);
        if (enc) g.Disable(0x8DB9);              // the bytes as they are
        g.BindFramebuffer(GL_READ_FRAMEBUFFER_, s.fb);
        g.BindFramebuffer(GL_DRAW_FRAMEBUFFER_, 0);
        g.BlitFramebuffer(0, 0, s.w, s.h, 0, 0, s.w, s.h, 0x4000, GL_NEAREST);
        if (enc) g.Enable(0x8DB9);
        if (sc) g.Enable(0x0C11);
    }
    g.BindFramebuffer(GL_FRAMEBUFFER_, 0);
    s.live = false;
    card::part(card::Overlay);
}

// The screens change their shape under the game when somebody takes the PC over from afar, or one is switched off. For a
// moment the driver has nothing to present to, and a picture handed over just then ended the game inside the driver
// (nvoglv64 into d3d11, 3840x2160 to 1680x1050). So nothing is handed over until they have kept their shape for a
// second; if they never do, it goes on after five.
bool screens_settle(HDC dc) {
    static int was[8] = {};
    static ULONGLONG until = 0, since = 0;
    RECT c = {};
    GetClientRect(WindowFromDC(dc), &c);
    const int now[8] = {GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN),
                        GetSystemMetrics(SM_CXVIRTUALSCREEN), GetSystemMetrics(SM_CYVIRTUALSCREEN), static_cast<int>(c.right), static_cast<int>(c.bottom)};
    const ULONGLONG t = GetTickCount64();
    if (memcmp(now, was, sizeof now)) {
        const bool first = !was[0], screens = memcmp(now, was, 6 * sizeof(int)) != 0;
        if (!first) {
            log("rock: the screens change: %dx%d of %dx%d, the game's window %dx%d", now[0], now[1], now[4], now[5], now[6], now[7]);
            if (t >= until) since = t;
            until = (std::max)(until, t + (screens ? 1000 : 250));
            g_sw.screen = nullptr;      // its rhythm is asked for again
        }
        memcpy(was, now, sizeof was);
    }
    if (t >= until || t - since > 5000) return false;
    if (g.Finish) g.Finish();
    Sleep(15);
    return true;
}

#include "overlap.inl"

BOOL swap_buffers(HDC dc, bool& shown) {
    later_show(true);
    g_fr.hooked = true;
    stall::beat(stall::Draws);
    const bool gl = g_gl_ready;
    if (const int t = card::tier.exchange(-1); t >= 0) {
        g_quality = 0;
        g_auto_tier = t;
        if (t != tier_now()) { g_tier = t; g_rebuild = true; }
    }
    if (gl && rock_mod.on) {
        if (g_rebuild.exchange(false)) {
            rebuild_all();
            ahead_start();
        }
        if (g_ahead) {
            // The copies also finish here, between frames: a screen that keeps one program bound (the legal and logo
            // screens) calls no glUseProgram, and the batch would stand still on them. finish_build unbinds; the
            // program bound for the next frame is put back.
            GLint cur = 0, after = 0;
            g.GetIntegerv(GL_CURRENT_PROGRAM_, &cur);
            ahead_finish(g_game_prog);
            g.GetIntegerv(GL_CURRENT_PROGRAM_, &after);
            if (after != cur) g.UseProgram(static_cast<GLuint>(cur));
        }
        if (!g_grave.empty()) grave_tick();
    }
    if (g_tracing) {
        g_tracing = false;
        log("rock: trace: the frame ends (SwapBuffers), %d draws", g_trace_lines);
    } else if (g_trace_want != g_trace_done) {
        g_trace_done = g_trace_want;
        g_tracing = true;
        g_trace_lines = 0;
        log("rock: trace: the next frame");
    }
    if (gl && g_fog_on && g_pp.world == frame_id()) world_ends(frame_id());        // (no HUD this frame, or no blended draw)
    const unsigned room_draws=g_home_draws.rooms;
    const bool hold = gl && (screens_settle(dc) || home_present_hold(frame_id()));
    const bool filmFinished = gl && finish_film(hold);
    const bool sheet = g_sheet.live;
    if (gl) sheet_show(hold);
    if (gl) home_record::tick(dc,room_draws,hold);
    if (gl && ::trmod::veh_rt::active_in_level()) ::trmod::veh_rt::lod_stats().on_render_frame();
    if (gl) ocean::frame_end(frame_id());
    if (gl) mindplay::overlay(dc);
    if (gl) machines::overlay(dc);
    if (gl) city_pass::overlay(dc, filmFinished);
    if (gl) hud_draw(dc);
    if (gl) precompile_draw(dc);
    if (gl) editor_hud_draw(dc);
    if (gl && g_shot_want != g_shot_done) {
        g_shot_done = g_shot_want;
        debug_shot(dc);
    }
    if (gl) frame_timer_end();
    const bool hidden=gl && testctl::offscreen().load() && testctl::background_window()
        && GetForegroundWindow()!=WindowFromDC(dc);
    const bool later = gl && !hold && later_keep(dc, sheet, hidden);
    LARGE_INTEGER over;
    QueryPerformanceCounter(&over);
    if (hidden && !hold && !later) {
        if (g.Finish) g.Finish();
        unseen_pace();
    }
    if (gl && !hold && !hidden && !later) swap_before(dc, false);
    shown = true;
    const BOOL r = hold || later ? TRUE : g.SwapBuffers(dc);
    if (gl && !hold && !hidden && !later) swap_after();
    g_later.waited += ms_since(over);
    ++g_fr.n;
    ++g_fr.stat_frames;
    LARGE_INTEGER now, fq;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&fq);
    const double ms = g_tm.last.QuadPart ? 1000.0 * (now.QuadPart - g_tm.last.QuadPart) / fq.QuadPart : 0.0;
    g_tm.last = now;
    if (gl) {
        const double gpu = frame_timer_read();
        later_count(gpu);
        if (gpu >= 0) {
            g_fr.stat_gpu_ms += gpu;
            ++g_fr.stat_gpu_n;
        }
        const double felt = gpu > 0 ? gpu * card::percent / 100. : gpu;
        auto_quality(ms, felt);
        govern(ms, felt);
        prof_frame(ms, gpu);
        hud_count(ms, gpu);
        frame_timer_start();
        if (g_st.hooked) st_read();   // (the state as GL has it, once a frame)
    }
    if (gl) sheet_begin(dc);
    return r;
}
BOOL WINAPI hk_swap_buffers(HDC dc) {
    bool shown = false;
    BOOL r = TRUE;
    if (shortage::spare(shortage::Picture, [&] { r = swap_buffers(dc, shown); }) || shown) return r;
    return g.SwapBuffers(dc);
}

// The game's samplers (it draws through sampler objects): anisotropic filtering at the tier's level, trilinear between
// the mips, for every sampler with mips (so the floors and walls seen at a slant stay sharp into the distance; the
// game leaves them at its own setting). Raised only, never lowered below what the game set. When a level starts, when
// the tier changes, and a few seconds after the first level.
constexpr GLenum GL_TEXTURE_MAX_ANISOTROPY_ = 0x84FE, GL_MAX_TEXTURE_MAX_ANISOTROPY_ = 0x84FF,
                 GL_LINEAR_MIPMAP_LINEAR_ = 0x2703, GL_LINEAR_MIPMAP_NEAREST_ = 0x2701,
                 GL_NEAREST_MIPMAP_NEAREST_ = 0x2700, GL_NEAREST_MIPMAP_LINEAR_ = 0x2702;
void samplers_tune() {
    if (!g.IsSampler || !g.GetSamplerParameteriv || !g.SamplerParameterf || !g.SamplerParameteri || !g.GetFloatv) return;
    GLfloat maxa = 1.0f;
    g.GetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_, &maxa);
    const float want = kTier[tier_now()].aniso < maxa ? kTier[tier_now()].aniso : maxa;
    int n = 0, raised = 0, tri = 0;
    float was = 0.0f;
    for (GLuint id = 1; id < 256; ++id) {
        if (!g.IsSampler(id)) continue;
        GLint minf = 0;
        g.GetSamplerParameteriv(id, GL_TEXTURE_MIN_FILTER, &minf);
        const bool mips = minf == static_cast<GLint>(GL_LINEAR_MIPMAP_LINEAR_) || minf == static_cast<GLint>(GL_LINEAR_MIPMAP_NEAREST_) ||
                          minf == static_cast<GLint>(GL_NEAREST_MIPMAP_LINEAR_) || minf == static_cast<GLint>(GL_NEAREST_MIPMAP_NEAREST_);
        if (!mips) continue;
        ++n;
        GLfloat a = 1.0f;
        if (g.GetSamplerParameterfv) g.GetSamplerParameterfv(id, GL_TEXTURE_MAX_ANISOTROPY_, &a);
        if (a > was) was = a;
        if (minf == static_cast<GLint>(GL_LINEAR_MIPMAP_NEAREST_)) {
            g.SamplerParameteri(id, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_LINEAR_MIPMAP_LINEAR_));
            ++tri;
        }
        if (a < want) {
            g.SamplerParameterf(id, GL_TEXTURE_MAX_ANISOTROPY_, want);
            ++raised;
        }
    }
    for (int e = 0; e < 16 && g.GetError && g.GetError(); ++e) {}   // (a sampler without the extension's state: nothing to keep)
    log("rock: textures: %d samplers with mips (anisotropic filtering was up to %.0fx; %d now %.0fx, %d made trilinear)", n,
        was, raised, want, tri);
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
    g_quality = cfg_int(L"rock", L"quality", 0);
    g_hud_on = cfg_int(L"rock", L"fps", 0) != 0;
    g_sight_fade = cfg_int(L"rock", L"sight_fade", 90);
    g_swap_mode = cfg_int(L"rock", L"swap_mode", 2);
    g_swap_full = cfg_int(L"rock", L"swap_full", 1);
    g_overlap = cfg_int(L"rock", L"overlap", 0) != 0;
    g_swap_pick = cfg_int(L"rock", L"swap_pick", 1) != 0;
    if (g_quality < 0 || g_quality > Q_TIERS) g_quality = 0;
    g_govern = cfg_int(L"rock", L"governor", 1) != 0;
    if (g_quality) g_tier = g_quality - 1;
    g_sharpen = cfg_f(L"tex_sharpen", 1.0f, 0.0f, 2.0f, 100.0f);
    g_fine = cfg_f(L"tex_detail", 1.0f, 0.0f, 2.0f, 100.0f);
    g_relief = cfg_f(L"tex_relief", 1.0f, 0.0f, 2.0f, 100.0f);
    g_far.view = cfg_f(L"view_dist", kFarMaxBlocks, kFarMinBlocks, kFarMaxBlocks, 1.0f);
    g_far.fog = cfg_f(L"fog_dist", 0.0f, 0.0f, 400.0f, 1.0f);
    tide::enabled = cfg_int(L"weather", L"tide", 1) != 0; // JOY tide
    weather::set_mode(cfg_int(L"weather", L"kind", weather::kAuto));
    weather::set_time_choice(cfg_int(L"weather", L"time", 0));
    weather::set_strength(static_cast<float>(cfg_int(L"weather", L"strength", 100)) / 100.0f);
    weather::set_speed(cfg_int(L"weather", L"changes", 1));
    weather::set_wet_scale(static_cast<float>(cfg_int(L"weather", L"wet", 100)) / 100.0f);
    weather::set_tracks(cfg_int(L"weather", L"tracks", 1) != 0);
    litter::enabled=cfg_int(L"weather",L"leaves",1)!=0; // JOY leaves
    mist::on = cfg_int(L"weather", L"mist", 1) != 0; // JOY mist
    murk::on = cfg_int(L"weather", L"under", 1) != 0;
    airborne::amount = (std::min)(200, (std::max)(0, cfg_int(L"weather", L"airborne", 100))) / 100.f;
    { const int m = cfg_int(L"city", L"minds", 0); mindplay::hooks().show = m < 0 || m >= mindplay::Shows ? 0 : m; }
    mindplay::hooks().killing = cfg_int(L"city", L"killing", 0) != 0;
    feelsound::setting=(std::clamp)(cfg_int(L"sound",L"body",2),0,2); // JOY sound
    hum::setting=(std::max)(0,(std::min)(3,cfg_int(L"sound",L"street_talk",3)));
    outcry::strong_words=cfg_int(L"city",L"strong_words",0)!=0;
    fight::blood = (std::clamp)(cfg_int(L"city", L"blood", 1),0,3); // BODY
    city::climb::enable(cfg_int(L"city", L"climbing", 1) != 0);
    city::climb::enable_body(cfg_int(L"climb", L"body", 1) != 0); // JOY climb
    town_actor::on = cfg_int(L"rock", L"city_actor", 1) != 0;
    g_city_whole = cfg_int(L"city", L"one_program", 0) != 0;
    {
        const int d = cfg_int(L"weather", L"snow_depth", 90);
        g_wsnow_full = static_cast<float>(d < 0 ? 0 : (d > 300 ? 300 : d));
    }
    g_post.aa = cfg_f(L"pic_aa", g_post.aa, 0.0f, 2.0f, 100.0f);
    g_post.ao = cfg_f(L"pic_ao", g_post.ao, 0.0f, 2.0f, 100.0f);
    g_post.bloom = cfg_f(L"pic_bloom", g_post.bloom, 0.0f, 2.0f, 100.0f);
    g_post.grade = cfg_f(L"pic_grade", g_post.grade, 0.0f, 2.0f, 100.0f);
    g_post.vignette = cfg_f(L"pic_vignette", g_post.vignette, 0.0f, 2.0f, 100.0f);
    g_post.sharpen = cfg_f(L"pic_sharpen", g_post.sharpen, 0.0f, 2.0f, 100.0f);
    g_post.grain = cfg_f(L"pic_grain", g_post.grain, 0.0f, 2.0f, 100.0f);
    g_pf.on = cfg_int(L"rock", L"profile", 0) != 0;
    g_cut = g_pf.on ? cfg_int(L"rock", L"debug_cut", 0) : 0;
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
    // the GL state the game sets, and its frames: each only helps (without them GL is asked, frames go by the clock)
    const bool st_ok = hook_slot(exe, EXE_IAT_ENABLE, &hk_enable, &g.GameEnable, "glEnable") &&
                       hook_slot(exe, EXE_IAT_DISABLE, &hk_disable, &g.GameDisable, "glDisable") &&
                       hook_slot(exe, EXE_IAT_BLENDFUNC, &hk_blend_func, &g.GameBlendFunc, "glBlendFunc") &&
                       hook_slot(exe, EXE_IAT_DEPTHMASK, &hk_depth_mask, &g.GameDepthMask, "glDepthMask");
    g_st.hooked = st_ok;   // (until the first frame's read, the state is asked from GL)
    hook_slot(exe, EXE_IAT_CLEAR, &hk_clear, &g.GameClear, "glClear");
    if (!hook_slot(exe, EXE_IAT_VIEWPORT, &hk_viewport, &g.GameViewport, "glViewport")) g_vp_h = 0;
    const bool frames = hook_slot(exe, EXE_IAT_SWAPBUFFERS, &hk_swap_buffers, &g.SwapBuffers, "SwapBuffers");
    if (frames && !hook_slot(exe, EXE_GL_BINDFRAMEBUFFER, &hk_bind_framebuffer, &g_game_bind_fb, "glBindFramebuffer")) g_game_bind_fb = nullptr;
    log("rock: hooks in place (%s, per texture %s; GL state %s, frames %s)", rock_mod.on ? "on" : "off",
        g_per_texture ? "on" : "off", st_ok ? "followed" : "asked", frames ? "seen" : "not seen");
    // Lara's shots for the air (the FireWeapon hook is hitfx.cpp's; it is put in place once, whoever asks first)
    log("rock: gunfire in the air x%.2f (shots %s)", g_fog.gunfire, shot_hooks_install() ? "seen" : "not seen");
    log_preset("starting with");
    return true;
}

// ------------------------------------------------------------------------------------------------ the panels' rows
// Graphics: the switch, quality, the frame rate, the picture's and the textures' values (kValues[0, kPictureValues)),
// then the row that opens World. World: the switch, rough rock's look, per texture, the view, then the other values.
// Lara's Home: the weather and the hour, how hard and how fast, the rain's pools, the snow lying, the AI companion.
enum RowKind { RK_SWITCH, RK_QUALITY, RK_GOVERN, RK_FPS, RK_LOOK, RK_PER_TEXTURE, RK_VIEW, RK_VALUE, RK_WEATHER, RK_TIDE, RK_TIME, RK_DATE, RK_MARKED, RK_DAY, RK_FAME,
               RK_CLIMB_BODY, // JOY climb
               RK_CAM_NEAR, RK_CAM_PLACE, RK_CAM_WEIGHT, RK_CAM_HEAD, RK_W_STRENGTH, RK_W_AIR, RK_W_SPEED, RK_W_WET, RK_W_DEPTH, RK_W_TRACKS, RK_W_CLEAR, RK_MINDS, RK_HUM, RK_BODY, RK_KILLING, RK_BLOOD, RK_STRONG, RK_WALK_ON, RK_HOME_FIRST, RK_GREAT_WALL, RK_SHEET, RK_ROUTE, RK_CLIMB, RK_HOOK, RK_CARRY, RK_SIGNAL, RK_NONE }; // JOY sound
const wchar_t* const kWeatherLabel[weather::kModes] = {L"Clear", L"Rain", L"Snow", L"Auto", L"Fog"};
const wchar_t* const kTimeLabel[5] = {L"Auto", L"Morning", L"Noon", L"Evening", L"Night"};
const wchar_t* const kDayLabel[year::kPaces] = {L"24 minutes", L"72 minutes", L"3 hours", L"A real day"};
const wchar_t* const kFameLabel[fame::Settings] = {L"By my progress", L"Unknown", L"World famous"};
const wchar_t* const kSpeedLabel[weather::kSpeeds] = {L"Slow", L"Natural", L"Fast", L"At once"};
const RowKind kHomeRows[] = {RK_WEATHER, RK_TIDE, RK_TIME, RK_DATE, RK_MARKED, RK_DAY, RK_W_STRENGTH, RK_W_AIR, RK_W_SPEED, RK_W_WET, RK_W_DEPTH, RK_W_TRACKS, RK_W_CLEAR};
const RowKind kTownRows[] = {RK_CAM_NEAR, RK_CAM_PLACE, RK_CAM_WEIGHT, RK_CAM_HEAD, RK_WALK_ON, RK_HOME_FIRST, RK_GREAT_WALL, RK_SHEET, RK_ROUTE, RK_FAME, RK_MINDS, RK_HUM, RK_BODY, RK_KILLING, RK_BLOOD, RK_STRONG, RK_CLIMB,
    RK_CLIMB_BODY, RK_HOOK, RK_CARRY, RK_SIGNAL}; // JOY climb
constexpr int kTownRowsN = static_cast<int>(sizeof(kTownRows) / sizeof(kTownRows[0]));
const wchar_t* const kSheetLabel[3] = {L"By day and night", L"Always light", L"Always dark"};
const wchar_t* const kMindsLabel[mindplay::Shows] = {L"Off", L"A word", L"Gauges"};
constexpr int kHomeRowsN = static_cast<int>(sizeof(kHomeRows) / sizeof(kHomeRows[0]));
constexpr int kPictureValues = 12;
constexpr int kGraphicsHead = 4, kWorldHead = 4;   // the rows before the values
struct ValueRow {
    const wchar_t* name;
    const wchar_t* group;
    const wchar_t* desc;
    float Look::*field;   // a value of the look shown, or
    float max, step;
    bool units;           // game units (else a factor)
    float* global;        // a setting of its own (not part of the looks)
    float lo = 0.0f;      // the least it goes down to
};
const ValueRow kValues[] = {
    // Graphics (kPictureValues of them)
    {L"Anti-aliasing", L"PICTURE",
     L"The stairs along the edges of things smoothed into clean lines. 1 = as modern games do it; 2 also softens the "
     L"smallest specks a little more. 0 = none.", nullptr, 2, 0.1f, false, &g_post.aa},
    {L"Ambient occlusion", nullptr,
     L"Medium and up: the light kept out of creases, corners, under ledges and around Lara's feet, from the depth of "
     L"the picture, as modern games do it. 0 = none.", nullptr, 2, 0.1f, false, &g_post.ao},
    {L"Bloom", nullptr, L"Low and up: bright light (openings, the snow in the sun, fire, flares) glows softly past its "
     L"edges. 0 = none.", nullptr, 2, 0.1f, false, &g_post.bloom},
    {L"Colour grading", nullptr,
     L"The shadows take the colour of each level's air and the highlights its light's (cold in Caves, warm in Egypt), "
     L"with a little more colour and contrast, like a film. 0 = the game's own colours.", nullptr, 2, 0.1f, false,
     &g_post.grade},
    {L"Vignette", nullptr, L"The corners of the picture a little darker. 0 = none.", nullptr, 2, 0.1f, false,
     &g_post.vignette},
    {L"Sharpen picture", nullptr,
     L"The whole picture sharpened where it is soft and left alone where it is sharp already (AMD's CAS). 0 = none.",
     nullptr, 2, 0.1f, false, &g_post.sharpen},
    {L"Film grain", nullptr, L"A fine, moving grain over the picture. 0 = none.", nullptr, 2, 0.1f, false,
     &g_post.grain},
    {L"Sharpen", L"TEXTURES",
     L"Up close the game's textures show each texel over several pixels, softly: this brings their small detail up a "
     L"little, as the sharpening of modern games does. 0 = as the game draws them.", nullptr, 2, 0.1f, false, &g_sharpen},
    {L"Fine detail", nullptr,
     L"High and Ultra: rock and ground get a fine grain of their own texture where you see them up close. 0 = none.",
     nullptr, 2, 0.1f, false, &g_fine},
    {L"Relief", nullptr,
     L"Medium and up: the joints between stones and bricks, the gaps between planks and carved lines sink in and the "
     L"stones stand out, with their shadows, as the view moves (parallax, from the textures themselves). 0 = flat.",
     nullptr, 2, 0.1f, false, &g_relief},
    {L"Render distance (blocks)", L"DISTANCE",
     L"How far the world is drawn (a block is 1024 units; Lara is about 760 tall). Far hills, the country and the "
     L"coast stay in view instead of fading out; what lies at the very end fades into the sky, never cut off. Indoors "
     L"the walls end the view anyway. 128 is as far as the game's engine can reach. Lower it if the frames drop "
     L"outdoors.", nullptr, kFarMaxBlocks, 8, true, &g_far.view, kFarMinBlocks},
    {L"Fog distance (blocks)", nullptr,
     L"How far the air lets you see: at this distance things are about two thirds faded. Far things go pale toward "
     L"the sky's colour, as through real air, but stay solid. 0 = Auto: as made for each level (the game's own fog; "
     L"a light haze over the country in Lara's Home).", nullptr, 400, 5, true, &g_far.fog},
    // World
    {L"Walls", L"ROCK SHAPE", L"How far walls go in and out, in game units (a block is 1024, Lara is about 760 tall).",
     &Look::amp, 200, 4, true},
    {L"Floors and ceilings", nullptr,
     L"Rise and fall in the middle of floors and ceilings (none at their edges). Lara walks on the flat floor, so a "
     L"lot of it can hide her feet or lift them.", &Look::flat_amp, 200, 4, true},
    {L"Up and down", nullptr, L"A small rise and fall everywhere.", &Look::vamp, 60, 2, true},
    {L"Ledges", nullptr, L"Broken horizontal steps, like rock layers.", &Look::strata, 2, 0.1f, false},
    {L"Folds", nullptr, L"Sharp creases instead of round bulges.", &Look::ridge, 2, 0.1f, false},
    {L"Twist", nullptr, L"How much the shapes are bent so they never line up with the blocks.", &Look::warp, 2, 0.1f,
     false},
    {L"Bumps", L"ROCK SURFACE", L"Small bumps that show in the light.", &Look::detail, 3, 0.1f, false},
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
     L"Lara). It comes into a room only through its openings, never through the rock. 0 = none.", nullptr, 3, 0.05f,
     false, &g_fog.shafts},
    {L"Specks in the air", nullptr,
     L"What floats in the air near you: ice crystals in Caves, dust shining where the light falls, pollen in the Lost "
     L"Valley, spores in Atlantis, embers by the lava. Up to 1: how many; above: brighter. 0 = none.", nullptr, 2,
     0.05f, false, &g_fog.ice},
    {L"Breath", nullptr, L"Lara's breath shows in the cold (Caves). 0 = none.", nullptr, 2, 0.05f, false,
     &g_fog.breath},
    {L"Breathing walls", nullptr, L"Atlantis: the flesh walls slowly swell and sink back. 0 = still.", nullptr, 3,
     0.05f, false, &g_fog.flesh},
    {L"Gunfire in the air", nullptr,
     L"What Lara's shots do to the air, worked out from real cartridges: each muzzle's hot gas blows a puff of powder "
     L"smoke forward that rises as it warms and spreads into the mist within a second or two, its heat drying the "
     L"mist it takes in, and each bullet drags the air and the smoke along its path. 1 = a real cartridge (as in "
     L"life it hardly shows), 10 = as if ten times the powder. 0 = none.", nullptr, 30, 0.5f, false, &g_fog.gunfire},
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

Mod rock_mod = {"rock", "Graphics", init, nullptr, rock_post, nullptr, false, false, BOTH_GAMES};

namespace {
// What row i of a panel is (k: the value's index in kValues).
RowKind row_kind(int panel, int i, int* k) {
    *k = -1;
    if (panel == kPanelGraphics) {
        if (i == 0) return RK_SWITCH;
        if (i == 1) return RK_QUALITY;
        if (i == 2) return RK_GOVERN;
        if (i == 3) return RK_FPS;
        if (i >= kGraphicsHead && i < kGraphicsHead + kPictureValues) {
            *k = i - kGraphicsHead;
            return RK_VALUE;
        }
        return RK_NONE;
    }
    if (panel == kPanelHome) return i >= 0 && i < kHomeRowsN ? kHomeRows[i] : RK_NONE;
    if (panel == kPanelTown) return i >= 0 && i < kTownRowsN ? kTownRows[i] : RK_NONE;
    if (panel != kPanelWorld) return RK_NONE;
    if (i == 0) return RK_SWITCH;
    if (i == 1) return RK_LOOK;
    if (i == 2) return RK_PER_TEXTURE;
    if (i == 3) return RK_VIEW;
    const int v = kPictureValues + i - kWorldHead;
    if (i < kWorldHead || v >= kValueRows) return RK_NONE;
    *k = v;
    return RK_VALUE;
}
}  // namespace

int picture_tier() { return tier_now(); }                  // (common.h)
int rock_panel_rows(int panel) {
    if (panel == kPanelAi) return ai_panel_rows();
    if (panel == kPanelFilms) return films::panel_rows();
    if (panel == kPanelGraphics) return kGraphicsHead + kPictureValues;
    if (panel == kPanelTown) return kTownRowsN;
    if (panel == kPanelHome) return kHomeRowsN;
    if (panel == kPanelWorld) return kWorldHead + kValueRows - kPictureValues;
    return 0;
}

void rock_panel_row(int panel, int i, RockRowInfo* r) {
    *r = RockRowInfo{};
    if (panel == kPanelAi) {
        ai_panel_row(i, r);
        return;
    }
    if (panel == kPanelFilms) return film_panel_row(i, r);
    int k;
    switch (row_kind(panel, i, &k)) {
        case RK_SWITCH:
            r->name = L"Graphics";
            r->desc = L"Everything TRR adds to the picture and the places. Switch it off and on to compare: the game waits "
                      L"behind this panel and shows every change at once.";
            r->kind = 0;
            r->on = rock_mod.on;
            return;
        case RK_QUALITY:
            r->name = L"Quality";
            r->group = L"PERFORMANCE";
            r->desc = g_gpu_desc[0] ? g_gpu_desc
                                    : L"How much the graphics card does. Auto picks by the card and steps down while a "
                                      L"level runs slow. Lowest and Low are for built-in graphics; Ultra adds finer shapes.";
            r->kind = 1;
            if (g_quality == 0) swprintf_s(r->value, L"Auto (%hs)", kTier[tier_now()].name);
            else wcscpy_s(r->value, kQualityLabel[g_quality]);
            return;
        case RK_GOVERN:
            r->name = L"Keep it smooth";
            r->desc = L"When the graphics card cannot keep up with the monitor, the finest details give way one step at a time, "
                      L"and come back as soon as there is room.";
            r->kind = 0;
            r->on = g_govern;
            return;
        case RK_FPS:
            r->name = L"Frame rate";
            r->desc = L"Top left on the screen: the frames a second, the time of a frame (and the slowest of the last "
                      L"half second), the graphics card's time of it and the quality in use. To see how a computer keeps up.";
            r->kind = 0;
            r->on = g_hud_on;
            return;
        case RK_WEATHER:
            r->name = L"Weather";
            r->group = L"WEATHER AND TIME";
            r->desc = L"Rain wets the ground and fills pools that mirror the lamps and the sky; they dry again slowly. "
                      L"Snow falls and settles. Fog lies in the streets of the town, and its high places look out over it. Auto has the "
                      L"weather that day of 1997 had: fog then comes of itself, out of a cold damp still night or in from the sea.";
            if (weather::mode() == weather::kAuto && g_level.ok && g_level.number == 0) {      // how it is out there just now
                static wchar_t now_[640];
                const auto& ws = weather::state();
                const float f_ = weather::fog();
                const int c_ = int(std::lround(ws.warm.load())), wet_ = int(std::lround(ws.damp.load() * 100.f)), m_ = int(std::lround(year::sees(f_) / 10.f)) * 10;
                if (quest_in_korean()) {
                    swprintf_s(now_, L"\uc9c0\uae08 %d\u00b0C, \uc2b5\ub3c4 %d%%", c_, wet_);
                    if (f_ > .05f && m_ < 2000) swprintf_s(now_ + wcslen(now_), 640 - wcslen(now_), L", \uc548\uac1c \uc18d \uc2dc\uc57c \uc57d %d m", m_);
                    wcscat_s(now_, L". \uc790\ub3d9\uc740 1997\ub144 \uadf8\ub0a0\uc758 \ub0a0\uc528\uc785\ub2c8\ub2e4. \ucda5\uace0 \uc2b5\ud558\uace0 \ubc14\ub78c \uc5c6\ub294 \ubc24\uc774\ub098 \ubd04\u00b7\uc5ec\ub984 \ubc14\ub2e4\uc5d0\uc11c \uc548\uac1c\uac00 \uc2a4\uc2a4\ub85c \uc0dd\uae41\ub2c8\ub2e4.");
                } else {
                    swprintf_s(now_, L"Now %d C, %d%% damp", c_, wet_);
                    if (f_ > .05f && m_ < 2000) swprintf_s(now_ + wcslen(now_), 640 - wcslen(now_), L", one sees some %d m through the fog", m_);
                    wcscat_s(now_, L". Auto has the weather that day of 1997 had; fog comes of itself, out of a cold damp still night or in from the sea.");
                }
                r->desc = now_;
            }
            r->kind = 1;
            wcscpy_s(r->value, kWeatherLabel[weather::mode()]);
            return;
        case RK_TIDE: { // JOY tide
            const bool ko=quest_in_korean();
            const wchar_t* names[]={L"By the table",L"High",L"Low"};
            const wchar_t* korean[]={L"\uc870\uc11d\ud45c\uc5d0 \ub530\ub77c",L"\ub9cc\uc870",L"\uac04\uc870"};
            r->name=ko ? L"\ubb3c\ub54c" : L"Tide";
            r->desc=ko ? L"\ud574\ubcc0\uc758 \ubb3c\ub192\uc774\ub97c \uc870\uc11d\ud45c\uc5d0 \ub9de\ucd94\uac70\ub098 \ub9cc\uc870\ub098 \uac04\uc870\ub85c \uace0\uc815\ud569\ub2c8\ub2e4." :
                L"Let the sea follow the Kingsmere tables, or hold it at high or low water.";
            r->kind=1;
            wcscpy_s(r->value,!tide::enabled ? (ko ? L"\uaebc\uc9d0" : L"Off") : (ko ? korean : names)[tide::choice()]);
            return;
        }
        case RK_TIME:
            r->name = L"Time of day";
            r->desc = L"Auto lets the town's clock run (a day and a night of its own). The others hold the light at "
                      L"that hour: the sun, the dusk, the street lamps, the lit windows and the coast's sky follow.";
            r->kind = 1;
            wcscpy_s(r->value, kTimeLabel[weather::time_choice()]);
            return;
        case RK_DATE: {
            static const wchar_t* const week[] = {L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat", L"Sun"};
            static const wchar_t* const month[] = {L"Jan", L"Feb", L"Mar", L"Apr", L"May", L"June", L"July", L"Aug", L"Sept", L"Oct", L"Nov", L"Dec"};
            const auto d = almanac::date(year::today());
            r->name = L"Date in 1997";
            r->desc = L"The day it is, in the home and in the city beyond the ridge: the sky, the weather, the trees, the "
                      L"streets and what people are doing in them. The year begins again when it ends.";
            r->kind = 1;
            swprintf_s(r->value, L"%s %d %s", week[d.weekday], d.day, month[d.month - 1]);
            if (quest_in_korean()) swprintf_s(r->value, L"%d\uc6d4 %d\uc77c %c\uc694\uc77c", d.month, d.day, L"\uc6d4\ud654\uc218\ubaa9\uae08\ud1a0\uc77c"[d.weekday]);
            return;
        }
        case RK_MARKED: {
            const year::Marked* list;
            year::marked(&list);
            const int on_ = year::marked_on(year::today());
            r->name = L"A marked day";
            r->desc = L"To the next day somebody has ringed on the calendar, or the one before. There is a calendar to tear "
                      L"and a bed to sleep in at Bankside 31 as well.";
            r->kind = 1;
            swprintf_s(r->value, L"%.40s", on_ < 0 ? L"-" : quest_in_korean() && list[on_].ko ? list[on_].ko : list[on_].name);
            return;
        }
        case RK_DAY:
            r->name = L"A day lasts";
            r->desc = L"How long a day and its night take. 72 minutes is the town's own pace; at a machine the clock goes as a "
                      L"clock does.";
            r->kind = 1;
            wcscpy_s(r->value, kDayLabel[year::pace()]);
            return;
        case RK_FAME:
            r->name = L"Her fame in Kingsmere";
            r->group = L"THE PEOPLE";
            r->desc = L"Who knows Lara there, and for what. By my progress: what you have finished in the three games has been in "
                      L"the papers; nothing you have not finished is ever mentioned.";
            r->kind = 1;
            wcscpy_s(r->value, kFameLabel[fame::setting()]);
            return;
        case RK_CAM_NEAR:
            r->name = L"How close the camera stands";
            r->group = L"CAMERA";
            r->desc = L"Behind her shoulder, in every level: close, or farther off. In the water, on a ledge or a wall it stands back a little by itself.";
            r->kind = 2;
            r->frac = (1400 - gaze::near_.load()) / 950.f;
            swprintf_s(r->value, L"%.1f m", gaze::near_.load() / 434.f);
            return;
        case RK_CAM_PLACE:
            r->name = L"Lara in the picture";
            r->desc = L"Where she stands across the picture: in the middle, or farther to the left, with the way ahead clear beside her.";
            r->kind = 2;
            r->frac = (50 - gaze::place_.load()) / 25.f;
            if (gaze::place_ >= 50) wcscpy_s(r->value, L"Middle"); else swprintf_s(r->value, L"%d%%", (50 - gaze::place_.load()) * 4);
            return;
        case RK_CAM_WEIGHT:
            r->name = L"Weight of the view";
            r->desc = L"0: the view jumps with the mouse. More: it sets off softly, comes after your hand and comes to rest where you have put it, as if you turned her head and not a camera. With a gun in her hand it stays quick.";
            r->kind = 2;
            r->frac = gaze::weight_.load() / 100.f;
            swprintf_s(r->value, L"%d%%", gaze::weight_.load());
            return;
        case RK_CAM_HEAD:
            r->name = L"She looks where you look";
            r->desc = L"Her head turns first, her shoulders after it, and the camera comes after them.";
            r->kind = 0;
            r->on = gaze::head_.load();
            return;
        case RK_W_STRENGTH: {
            const float s = weather::strength();
            r->name = L"How hard it falls";
            r->desc = L"The rain or the snow you chose: a drizzle and a few flakes at 10%, a downpour and a blizzard at "
                      L"100%. Light snow also lies thinner.";
            r->kind = 2;
            r->frac = s;
            swprintf_s(r->value, L"%.0f%%", s * 100.0f);
            return;
        }
        case RK_W_AIR:
            r->name = L"Carried by the wind";
            r->desc = L"Kingsmere: how much flies in the air. Snowflakes and drifting snow, autumn leaves, blossom in spring, "
                      L"down and midges in summer. The harder the wind, the more of it. 0: only rain and snow as they fall.";
            r->kind = 2;
            r->frac = airborne::amount / 2.f;
            swprintf_s(r->value, L"%.0f%%", airborne::amount * 100.f);
            return;
        case RK_W_SPEED:
            r->name = L"Changes";
            r->desc = L"How fast the weather and the hour move to what you chose: the rain setting in, the ground soaking "
                      L"and drying, the snow settling and melting. At once: straight there.";
            r->kind = 1;
            wcscpy_s(r->value, kSpeedLabel[weather::speed()]);
            return;
        case RK_W_WET: {
            const float s = weather::wet_scale();
            r->name = L"Wet ground and pools";
            r->group = L"RAIN";
            r->desc = L"How much the rain shows on the ground: the dark wet film, the shine, and the pools that mirror the "
                      L"lamps and the sky. 0: the ground stays dry to look at.";
            r->kind = 2;
            r->frac = s / 1.5f;
            swprintf_s(r->value, L"%.1f\u00D7", s);
            return;
        }
        case RK_W_DEPTH:
            r->name = L"Snow depth";
            r->group = L"SNOW";
            r->desc = L"How deep the snow lies once it has settled, in game units (Lara is about 760 tall; the deep snow "
                      L"of the caves is 180). It builds up as it falls, Lara wades through it and leaves a trench.";
            r->kind = 2;
            r->frac = g_wsnow_full / 300.0f;
            swprintf_s(r->value, L"%.0f", g_wsnow_full);
            return;
        case RK_W_TRACKS:
            r->name = L"Tracks of cars and people";
            r->desc = L"The town\u2019s cars cut four tyre lanes into the snow and the walkers leave their footprints. "
                      L"Off: only Lara marks it.";
            r->kind = 0;
            r->on = weather::tracks();
            return;
        case RK_W_CLEAR:
            r->name = L"Clear the ground now";
            r->desc = L"Enter: the snow lying and the wet ground gone at once (whatever is falling goes on falling).";
            r->kind = 6;
            wcscpy_s(r->value, L"Clear it");
            return;
        case RK_CLIMB_BODY: { // JOY climb
            const bool ko = quest_in_korean();
            r->name = ko ? L"\ub4f1\ubc18 \ub3d9\uc791" : L"Climbing motion";
            r->desc = ko ? L"\ub6f0\uae30 \uc804\uc5d0 \ubab8\uc744 \ub0ae\ucd94\uace0, \ub9e4\ub2ec\ub9b4 \ub54c \ucda9\uaca9\uc744 \ud761\uc218\ud558\uba70, \ub2e4\uc74c\uc5d0 \uc7a1\uc744 \uacf3\uc73c\ub85c \uc190\uc744 \ubed7\uc2b5\ub2c8\ub2e4." :
                L"Bend before a leap, soften the catch and reach toward the next hold.";
            r->kind = 0;
            r->on = city::climb::body_enabled();
            return;
        }
        case RK_CLIMB:
            r->name = L"Climb the town";
            r->desc = L"Hold Action to catch a ledge, climb a pipe or ride a line. Down and Roll slides down a pipe.";
            r->kind = 0;
            r->on = city::climb::enabled();
            return;
        case RK_STRONG:
            r->name=L"Strong language";
            r->desc=L"Allow stronger words when people are frightened.";
            r->kind=0;
            r->on=outcry::strong_words.load();
            return;
        case RK_BLOOD: {
            static const wchar_t* const levels[] = {L"Off",L"Some",L"Full",L"Full and severing"};
            r->name = L"Blood and wounds";
            r->desc = L"Show a little blood, all wounds and stains, or also torn limbs after the heaviest blows.";
            r->kind = 1;
            wcscpy_s(r->value,levels[fight::blood.load()]);
            return;
        }
        case RK_KILLING:
            r->name = L"Citizens can be killed";
            r->desc = L"Kingsmere: on, a shot or a fast car can kill a grown man or woman, for good, and the town does not forget it. "
                      L"Never a child. Off: they duck, run, or get up again.";
            r->kind = 0;
            r->on = mindplay::hooks().killing.load();
            return;
        case RK_BODY: { // JOY sound
            static const wchar_t* const levels[]={L"Off",L"Quiet",L"Full"};
            r->name=L"Movement sounds";
            r->desc=L"How loudly you hear a step, a landing or a ride.";
            r->kind=1;
            wcscpy_s(r->value,levels[feelsound::setting.load()]);
            return;
        }
        case RK_HUM: {
            static const wchar_t* const levels[]={L"Off",L"Few",L"Normal",L"Full"};
            r->name=L"Street talk";
            r->desc=L"Conversations and passing voices in the street.";
            r->kind=1;
            wcscpy_s(r->value,levels[hum::setting.load()]);
            return;
        }
        case RK_MINDS:
            r->name = L"Show minds";
            r->desc = L"Kingsmere: how the people round you are, over their heads. A word: how they feel, and why for the one "
                      L"you look at. Gauges: what that one needs, feels and thinks of you. Off: it shows in how they walk.";
            r->kind = 1;
            wcscpy_s(r->value, kMindsLabel[mindplay::hooks().show.load() % mindplay::Shows]);
            return;
        case RK_WALK_ON:
            r->name = L"Walk on into the next level";
            r->group = L"THE JOURNEY";
            r->desc = L"Where one level ends in the hall the next one begins in, Lara simply walks on, and can walk back. Taken up when the game "
                      L"is started again.";
            r->kind = 0;
            r->on = cfg_int(L"stages", L"enabled", 1) != 0;
            return;
        case RK_HOME_FIRST:
            r->name = L"Home between the games";
            r->desc = L"After the Tomb of Qualopec she comes home down the hill, after the Tomb of Tihocan by ship, and sails on from Kingsmere's quays. "
                      L"Off: straight on, as in the game.";
            r->kind = 0;
            r->on = cfg_int(L"stages", L"home_first", 1) != 0;
            return;
        case RK_GREAT_WALL:
            r->name = L"The gate to the Great Wall";
            r->desc = L"Once TR1 is finished, the door in the wall behind the house leads into Tomb Raider II's Great Wall, and back; "
                      L"TRR's camera, map and weapon wheel go along. "
                      L"Off: the game changes over to Tomb Raider II.";
            r->kind = 0;
            r->on = cfg_int(L"stages", L"great_wall", 1) != 0;
            return;
        case RK_SHEET:
            r->name = L"The town plan";
            r->group = L"THE MAP";
            r->desc = L"Light like paper by day, dark by night; or always the one or the other.";
            r->kind = 1;
            wcscpy_s(r->value, kSheetLabel[map_sheet() % 3]);
            return;
        case RK_ROUTE:
            r->name = L"The way on the ground";
            r->desc = L"The way to the mark, on the map and the minimap, along the streets.";
            r->kind = 0;
            r->on = map_route();
            return;
        case RK_HOOK:
            r->group = L"LIFEBOAT No. 7";
            r->name = L"Use the line thrower";
            r->desc = L"Once found in the museum, the thrower can travel with Lara into the original levels.";
            r->kind = 1;
            wcscpy_s(r->value, hook_kept::everywhere() ? L"Everywhere" : L"Home and Kingsmere");
            return;
        case RK_SIGNAL: {
            const bool ko=quest_in_korean();
            r->group=ko?L"\ud0a4 \uc124\uc815":L"KEYS";
            r->name=ko?L"\uc2e0\ud638\ud0c4 \ub358\uc9c0\uae30":L"Throw a signal charge";
            r->desc=ko?L"\ud3d0\uc120\uc5d0\uc11c\ub9cc \uc0ac\uc6a9\ud569\ub2c8\ub2e4. \ud328\ub4dc\uc5d0\uc11c\ub294 Back + \u2190":L"On the closed line. Tap to throw or hold to aim. On a pad, hold Back and press left on the cross.";
            r->kind=1;
            wcscpy_s(r->value,keys::cap_of_vk(cfg_vk(L"signal",L"key",L"Y")).text);
            return;
        }
        case RK_CARRY:
            r->name = L"Take it along";
            r->desc = L"Leave it packed away without losing it or any improvements.";
            r->kind = 0;
            r->on = hook_kept::carry();
            return;
        case RK_LOOK:
            r->name = L"Look";
            r->group = L"ROUGH ROCK";
            r->desc = L"My look is the rock values below. The others are ready-made; changing a rock value starts My look "
                      L"from the one shown.";
            r->kind = 1;
            wcscpy_s(r->value, kPresetLabel[g_preset]);
            return;
        case RK_PER_TEXTURE:
            r->name = L"Per texture";
            r->desc = L"Each texture its own way: rock and ground rough, snow and sand soft, buildings and carvings keep "
                      L"their edges, water and lava untouched. Off: everything as rock.";
            r->kind = 0;
            r->on = g_per_texture;
            return;
        case RK_VIEW:
            r->name = L"View";
            r->desc = L"Shapes only: no textures, to see the shapes. Texture classes: rock grey, ground brown, snow and "
                      L"sand white, masonry orange, carvings and wood purple, plants green, flesh pink, none blue.";
            r->kind = 1;
            wcscpy_s(r->value, kViewLabel[g_view]);
            return;
        case RK_VALUE: {
            const ValueRow& v = kValues[k];
            const float x = v.global ? *v.global : g_look[g_preset].*v.field;
            r->name = v.name;
            r->group = v.group;
            r->desc = v.desc;
            r->kind = 2;
            r->frac = x / v.max;
            if (v.global == &g_far.fog && x <= 0.0f) wcscpy_s(r->value, L"Auto");
            else if (v.units) swprintf_s(r->value, L"%.0f", x);
            else swprintf_s(r->value, L"%.2f\u00D7", x);
            return;
        }
        default: return;
    }
}

void rock_panel_step(int panel, int i, int dir) {
    if (panel == kPanelAi) {
        ai_panel_step(i, dir);
        return;
    }
    if (panel == kPanelFilms) return film_panel_step(i, dir);
    int k;
    switch (row_kind(panel, i, &k)) {
        case RK_SWITCH:
            rock_mod.on = !rock_mod.on;
            log("mod 'rock' %s (Graphics panel)", rock_mod.on ? "ON" : "OFF");
            return;
        case RK_QUALITY: {
            g_quality = (g_quality + (dir < 0 ? Q_TIERS : 1)) % (Q_TIERS + 1);
            const int t = g_quality ? g_quality - 1 : g_auto_tier;
            if (t != tier_now()) {
                g_tier = t;
                g_rebuild = true;   // (the render thread makes the copies again)
            }
            log("rock: quality %ls (%s)", kQualityLabel[g_quality], kTier[t].name);
            return;
        }
        case RK_TIDE: { // JOY tide
            constexpr float heights[]={tide::byTable,.5f,-1.95f};
            tide::manual=heights[(tide::choice()+(dir<0 ? 2 : 1))%3];
            return;
        }
        case RK_WEATHER:
            {
                static const int order[] = {weather::Clear, weather::Rain, weather::Snow, weather::Fog, weather::kAuto};
                int i = 0;
                while (i < 4 && order[i] != weather::mode()) ++i;
                weather::set_mode(order[(i + (dir < 0 ? 4 : 1)) % 5]);
            }
            log("weather: %ls", kWeatherLabel[weather::mode()]);
            return;
        case RK_TIME:
            weather::set_time_choice((weather::time_choice() + (dir < 0 ? 4 : 1)) % 5);
            log("weather: time of day %ls", kTimeLabel[weather::time_choice()]);
            return;
        case RK_DATE:
            if (dir) year::go(year::today() + dir);
            return;
        case RK_MARKED: {
            const year::Marked* list;
            const int n = year::marked(&list), now = year::today();
            int to = dir < 0 ? n - 1 : year::next_marked(now);
            if (dir < 0) for (int m = 0; m < n && list[m].first < now; ++m) to = m;
            year::go(list[to].first);
            return;
        }
        case RK_DAY:
            year::set_pace(year::pace() + (dir < 0 ? -1 : 1));
            return;
        case RK_FAME:
            fame::set_setting(fame::setting() + (dir < 0 ? -1 : 1));
            return;
        case RK_W_AIR:
            if (dir) airborne::amount = (std::min)(2.f, (std::max)(0.f, static_cast<float>(static_cast<int>(airborne::amount * 10.f + .5f) + dir) / 10.f));
            return;
        case RK_W_STRENGTH:
            if (dir) weather::set_strength(static_cast<float>(static_cast<int>(weather::strength() * 10.0f + 0.5f) + dir) / 10.0f);
            return;
        case RK_W_SPEED:
            weather::set_speed((weather::speed() + (dir < 0 ? weather::kSpeeds - 1 : 1)) % weather::kSpeeds);
            log("weather: changes %ls", kSpeedLabel[weather::speed()]);
            return;
        case RK_W_WET:
            if (dir) weather::set_wet_scale(static_cast<float>(static_cast<int>(weather::wet_scale() * 10.0f + 0.5f) + dir) / 10.0f);
            return;
        case RK_W_DEPTH:
            if (dir) {
                const float d = g_wsnow_full + 10.0f * dir;
                g_wsnow_full = d < 0.0f ? 0.0f : (d > 300.0f ? 300.0f : d);
            }
            return;
        case RK_W_TRACKS:
            weather::set_tracks(!weather::tracks());
            log("weather: tracks %s", weather::tracks() ? "on" : "off");
            return;
        case RK_W_CLEAR:
            if (dir == 0) {
                weather::clear_ground();
                log("weather: the ground cleared");
            }
            return;
        case RK_WALK_ON: cfg_set_int(L"stages", L"enabled", cfg_int(L"stages", L"enabled", 1) ? 0 : 1); return;
        case RK_HOME_FIRST: cfg_set_int(L"stages", L"home_first", cfg_int(L"stages", L"home_first", 1) ? 0 : 1); return;
        case RK_GREAT_WALL: cfg_set_int(L"stages", L"great_wall", cfg_int(L"stages", L"great_wall", 1) ? 0 : 1); return;
        case RK_SHEET: map_sheet_set((map_sheet() + (dir < 0 ? 2 : 1)) % 3); return;
        case RK_HOOK: hook_kept::everywhere(!hook_kept::everywhere()); return;
        case RK_SIGNAL: {
            const wchar_t letters[]=L"YUIBPVZX";
            const wchar_t current=wchar_t(cfg_vk(L"signal",L"key",L"Y"));
            const auto* p=wcschr(letters,current);
            const int index=p?int(p-letters):0;
            const wchar_t chosen[]={letters[(index+(dir<0?7:1))%8],0};
            keys::bind(keys::Signal,unsigned(chosen[0]));
            cfg_set_str(L"signal",L"key",chosen);
            return;
        }
        case RK_CARRY: hook_kept::carry(!hook_kept::carry()); return;
        case RK_ROUTE: map_route_set(!map_route()); return;
        case RK_CLIMB: city::climb::enable(!city::climb::enabled()); return;
        case RK_CLIMB_BODY: city::climb::enable_body(!city::climb::body_enabled()); return; // JOY climb
        case RK_BODY: feelsound::setting=(feelsound::setting.load()+(dir<0?2:1))%3; return; // JOY sound
        case RK_HUM: hum::setting=(hum::setting.load()+(dir<0?3:1))%4; return;
        case RK_STRONG: outcry::strong_words=!outcry::strong_words.load(); return;
        case RK_CAM_NEAR: gaze::near_ = (std::clamp)(gaze::near_.load() - (dir < 0 ? -25 : 25), 450, 1400); return;
        case RK_CAM_PLACE: gaze::place_ = (std::clamp)(gaze::place_.load() - (dir < 0 ? -1 : 1), 25, 50); return;
        case RK_CAM_WEIGHT: gaze::weight_ = (std::clamp)(gaze::weight_.load() + (dir < 0 ? -5 : 5), 0, 100); return;
        case RK_CAM_HEAD: gaze::head_ = !gaze::head_.load(); return;
        case RK_BLOOD: fight::blood = (fight::blood.load()+(dir<0 ? 3 : 1))%4; return;
        case RK_KILLING:
            mindplay::hooks().killing = !mindplay::hooks().killing.load();
            log("minds: citizens can be killed: %s", mindplay::hooks().killing.load() ? "on" : "off");
            return;
        case RK_MINDS:
            mindplay::hooks().show = (mindplay::hooks().show.load() + (dir < 0 ? mindplay::Shows - 1 : 1)) % mindplay::Shows;
            log("minds: shown %ls", kMindsLabel[mindplay::hooks().show.load()]);
            return;

        case RK_GOVERN:
            g_govern = !g_govern;
            cfg_set_int(L"rock", L"governor", g_govern ? 1 : 0);
            return;
        case RK_FPS:
            g_hud_on = !g_hud_on;
            log("rock: frame rate on the screen %s", g_hud_on ? "on" : "off");
            return;
        case RK_LOOK:
            g_preset = (g_preset + (dir < 0 ? PRESETS - 1 : 1)) % PRESETS;
            ++g_params_gen;
            log_preset("now");
            return;
        case RK_PER_TEXTURE:
            g_per_texture = !g_per_texture;
            g_weights_dirty = true;
            ++g_params_gen;
            log("rock: per texture %s", g_per_texture ? "on" : "off");
            return;
        case RK_VIEW:
            g_view = (g_view + (dir < 0 ? 2 : 1)) % 3;
            ++g_params_gen;
            log("rock: view %ls", kViewLabel[g_view]);
            return;
        case RK_VALUE: {
            if (dir == 0) return;
            const ValueRow& v = kValues[k];
            if (!v.global && g_preset != 0) {   // a ready-made look becomes My look, then changes
                g_look[0] = g_look[g_preset];
                g_preset = 0;
            }
            float& x = v.global ? *v.global : g_look[0].*v.field;
            x += dir * v.step;
            x = x < v.lo ? v.lo : (x > v.max ? v.max : x);
            x = static_cast<float>(static_cast<int>(x / v.step + 0.5f)) * v.step;   // no drift from repeated steps
            ++g_params_gen;
            return;
        }
        default: return;   // (World: menu.cpp opens it)
    }
}

void rock_panel_set(int panel, int i, float frac) {
    if (panel == kPanelAi) {
        ai_panel_set(i, frac);
        return;
    }
    frac = frac < 0.0f ? 0.0f : (frac > 1.0f ? 1.0f : frac);
    int k;
    switch (row_kind(panel, i, &k)) {
        case RK_CAM_NEAR: gaze::near_ = 1400 - int(frac * 38.f + .5f) * 25; return;
        case RK_CAM_PLACE: gaze::place_ = 50 - int(frac * 25.f + .5f); return;
        case RK_CAM_WEIGHT: gaze::weight_ = int(frac * 20.f + .5f) * 5; return;
        case RK_W_AIR: airborne::amount = static_cast<float>(static_cast<int>(frac * 20.0f + 0.5f)) / 10.0f; return;
        case RK_W_STRENGTH: weather::set_strength(static_cast<float>(static_cast<int>(frac * 10.0f + 0.5f)) / 10.0f); return;
        case RK_W_WET: weather::set_wet_scale(static_cast<float>(static_cast<int>(frac * 15.0f + 0.5f)) / 10.0f); return;
        case RK_W_DEPTH: g_wsnow_full = static_cast<float>(static_cast<int>(frac * 30.0f + 0.5f)) * 10.0f; return;
        case RK_VALUE: {
            const ValueRow& v = kValues[k];
            if (!v.global && g_preset != 0) {   // (as a step: a ready-made look becomes My look first)
                g_look[0] = g_look[g_preset];
                g_preset = 0;
            }
            float& x = v.global ? *v.global : g_look[0].*v.field;
            float y = frac * v.max;
            y = y < v.lo ? v.lo : y;
            y = static_cast<float>(static_cast<int>(y / v.step + 0.5f)) * v.step;
            if (y > v.max) y = v.max;
            if (y != x) {
                x = y;
                ++g_params_gen;
            }
            return;
        }
        default: return;
    }
}

void rock_panel_text_get(int panel, int i, wchar_t* out, int n) {
    if (n > 0) out[0] = 0;
    if (panel == kPanelAi) ai_panel_text_get(i, out, n);
}

void rock_panel_text(int panel, int i, const wchar_t* text) {
    if (panel == kPanelAi) ai_panel_text(i, text);
}

void rock_panel_closed() {
    ai_panel_closed();
    const Look& c = g_look[0];
    cfg_set_int(L"rock", L"preset", g_preset);
    cfg_set_int(L"rock", L"quality", g_quality);
    cfg_set_int(L"weather", L"kind", weather::mode());
    cfg_set_int(L"weather", L"time", weather::time_choice());
    cfg_set_int(L"weather", L"strength", static_cast<int>(weather::strength() * 100 + 0.5f));
    cfg_set_int(L"weather", L"changes", weather::speed());
    cfg_set_int(L"weather", L"wet", static_cast<int>(weather::wet_scale() * 100 + 0.5f));
    cfg_set_int(L"weather", L"snow_depth", static_cast<int>(g_wsnow_full + 0.5f));
    cfg_set_int(L"weather", L"tracks", weather::tracks() ? 1 : 0);
    cfg_set_int(L"weather", L"airborne", static_cast<int>(airborne::amount * 100 + .5f));
    cfg_set_int(L"city", L"minds", mindplay::hooks().show.load());
    cfg_set_int(L"city", L"killing", mindplay::hooks().killing.load() ? 1 : 0);
    cfg_set_int(L"sound", L"body",feelsound::setting.load()); // JOY sound
    cfg_set_int(L"sound", L"street_talk",hum::setting.load());
    cfg_set_int(L"city", L"strong_words", outcry::strong_words.load()?1:0);
    gaze::save();
    cfg_set_int(L"city", L"blood", fight::blood.load()); // BODY
    cfg_set_int(L"city", L"climbing", city::climb::enabled() ? 1 : 0);
    cfg_set_int(L"climb", L"body", city::climb::body_enabled() ? 1 : 0); // JOY climb
    cfg_set_int(L"rock", L"fps", g_hud_on ? 1 : 0);
    cfg_set_int(L"rock", L"tex_sharpen", static_cast<int>(g_sharpen * 100 + 0.5f));
    cfg_set_int(L"rock", L"tex_detail", static_cast<int>(g_fine * 100 + 0.5f));
    cfg_set_int(L"rock", L"tex_relief", static_cast<int>(g_relief * 100 + 0.5f));
    cfg_set_int(L"rock", L"view_dist", static_cast<int>(g_far.view + 0.5f));
    cfg_set_int(L"rock", L"fog_dist", static_cast<int>(g_far.fog + 0.5f));
    cfg_set_int(L"rock", L"pic_aa", static_cast<int>(g_post.aa * 100 + 0.5f));
    cfg_set_int(L"rock", L"pic_ao", static_cast<int>(g_post.ao * 100 + 0.5f));
    cfg_set_int(L"rock", L"pic_bloom", static_cast<int>(g_post.bloom * 100 + 0.5f));
    cfg_set_int(L"rock", L"pic_grade", static_cast<int>(g_post.grade * 100 + 0.5f));
    cfg_set_int(L"rock", L"pic_vignette", static_cast<int>(g_post.vignette * 100 + 0.5f));
    cfg_set_int(L"rock", L"pic_sharpen", static_cast<int>(g_post.sharpen * 100 + 0.5f));
    cfg_set_int(L"rock", L"pic_grain", static_cast<int>(g_post.grain * 100 + 0.5f));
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
int today_1997() { return home_sky::today(); }              // for city_ears.cpp

void rock_prepare_stage(int level) {
    if (rock_mod.available && gl_ready()) look_prepare(level);
}
void rock_want_stages(const int* levels, int n) {
    if (rock_mod.available && gl_ready()) looks_want(levels, n);
}
double rock_await_stages(const int* levels, int n, double most_ms) {
    return rock_mod.available && gl_ready() ? looks_await(levels, n, most_ms) : 0;
}
bool rock_stage_ready(int level, bool to_go) { return !rock_mod.available || !gl_ready() || look_ready(level) || (to_go && look_given_up(level)); }
// The program that is current stays so when the stage changes under it (the game does not choose it again), so it is
// given the other stage's values here.
void refresh_current() {
    if (g_cur && g_cur->m.q) prog_ready(g_game_prog, g_cur->m, g_cur->tess);
}
void rock_stage_walk(int from, int to) {
    const stages::Way w = stages::then(stages::to_base(from), stages::inverse(stages::to_base(to)));
    if (cfg_testing() && (!from || !to))
        log("rock: at the gate: night %.2f amber %.2f lamps %.2f hour %.1f; Home's haze %.2f %.2f %.2f %.0f; the air's colour %.3f %.3f %.3f",
            home_night::light.night, home_night::light.amber, home_night::light.lamps, home_night::light.hour, home_night::frame.atm[0],
            home_night::frame.atm[1], home_night::frame.atm[2], home_night::frame.atm[3], g_fog_rgb[0], g_fog_rgb[1], g_fog_rgb[2]);
    // the camera of the last picture, by which the next one is judged before it has its own (indoors or not, how far)
    by_way(w, g_fx.view[3], g_fx.view[11]);
    g_fx.view[7] += w.y;
    for (int r = 0; r < 3; ++r)
        for (int i = 0; i < w.k; ++i) {
            const float x0 = g_fx.view[4 * r];
            g_fx.view[4 * r] = g_fx.view[4 * r + 2];
            g_fx.view[4 * r + 2] = -x0;
        }
    {
        std::lock_guard<std::mutex> lock(g_def_mx);
        if (g_def_ox != INT_MIN && g_def_level == from) {
            for (auto& s : g_steps) {
                by_way(w, s.x, s.z);
                s.yaw = static_cast<uint16_t>(w.heading(static_cast<int16_t>(s.yaw)));
            }
            g_def_level = to;                                              // (the map itself lies in the chain's places)
        }
    }
    // the things of the level at once: a figure may be drawn before the first room, and the air is made with it
    if (rock_mod.available && gl_ready() && level_number_now() == to && g_level.number == from) {
        level_tick();
        refresh_current();
    }
}
void rock_stage_look(int level, bool on) {
    if (rock_mod.available && gl_ready()) {
        look_peek(level, on);
        refresh_current();
    }
}

}  // namespace trmod

#ifdef TRR_SHORT                                          // test/shortage_rig.cpp: Kingsmere without the game and without a card
namespace trmod {
void rig_home(bool there) {
    if (!gl_ready()) log("rig: no GL");
    g_level.number = there ? 0 : 5;
    g_level.ok = there;
    g_level.fog_rooms.resize(there ? ::tr1::HOME_ROOMS : 0);
    ++g_land_level;
    shortage::anew();
    shortage::spare(shortage::Picture, [] { city_pass::open(); });        // (as under use_program_hook and the others)
}
void rig_frame(float x, float y, float z, float yaw) {
    g_fr.hooked = true;
    ++g_fr.n;
    g_far_in = 0.f;
    const float s = std::sin(yaw), c = std::cos(yaw);
    const float rows[12] = {c, 0, -s, x, 0, 1, 0, y, s, 0, c, z}, proj[16] = {1.f, 0, 0, 0, 0, 1.78f, 0, 0, 0, 0, 1.f, 1.f, 0, 0, -20.f, 0};
    memcpy(g_fx.view, rows, sizeof rows);
    memcpy(g_cam_proj, proj, sizeof proj);
    g_cam_frame = frame_id();
    shortage::spare(shortage::Picture, [] { city_pass::draw(); });
    shortage::spare(shortage::Picture, [] { city::rooms_overlay(1920, 1080); });
}
int rig_trg(const wchar_t* path, bool home) {              // home: with all that Lara's Home is looked through for
    std::vector<uint16_t> ids;
    std::vector<OwnGrass> own;
    SeaFound sea;
    std::vector<int> flats;
    auto map = std::make_unique<home_night::Map>();
    auto distant = std::make_unique<DistantScene>();
    return trg_textures(path, ids, own, home ? map.get() : nullptr, home ? &sea : nullptr, home ? &flats : nullptr, home ? distant.get() : nullptr) ? int(ids.size()) : -1;
}
}
#endif
