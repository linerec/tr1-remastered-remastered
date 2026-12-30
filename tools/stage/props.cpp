// The things of the study as the game draws them (src/home_props_gl.inl, the very same file): the desk, the telephone with its receiver at her
// ear, the lamp; the small table in the hall; the clock on the tower. Here only what that file asks the game for.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>
#include "../../src/hand_contact.h"
#include "../../src/home_objectives.h"
#include "../../src/home_props.h"
#include "../../src/house_doors.h"
#include "home.h"

namespace trmod {
void log(const char* fmt, ...);
namespace {
using GLuint = unsigned; using GLint = int; using GLenum = unsigned; using GLsizei = int; using GLboolean = unsigned char;
constexpr GLenum GL_TEXTURE_2D = 0xDE1, GL_TRIANGLES = 4, GL_BLEND = 0xBE2, GL_FLOAT = 0x1406, GL_RGBA = 0x1908, GL_CULL_FACE = 0xB44, GL_UNSIGNED_BYTE = 0x1401, GL_VERTEX_SHADER = 0x8B31,
                 GL_FRAGMENT_SHADER = 0x8B30, GL_VERTEX_ARRAY_BINDING_ = 0x85B5, GL_TEXTURE_BINDING_2D_ = 0x8069, GL_TEXTURE0 = 0x84C0, GL_LINK_STATUS = 0x8B82, GL_ACTIVE_TEXTURE = 0x84E0;
constexpr GLint GL_RGBA8 = 0x8058;
constexpr unsigned long long kNever = ~0ull;
#define G(R, N, A) R(__stdcall* N) A = nullptr;
#define FUNCTIONS(X) X(void, ActiveTexture, (GLenum)) X(void, AttachShader, (GLuint, GLuint)) X(void, BindBuffer, (GLenum, GLuint)) X(void, BindTexture, (GLenum, GLuint)) X(void, BindVertexArray, (GLuint)) \
    X(void, BufferData, (GLenum, ptrdiff_t, const void*, GLenum)) X(GLuint, CreateProgram, ()) X(void, DeleteProgram, (GLuint)) X(void, DeleteShader, (GLuint)) X(void, DetachShader, (GLuint, GLuint)) \
    X(void, Disable, (GLenum)) X(void, DrawArraysInstanced, (GLenum, GLint, GLsizei, GLsizei)) X(void, Enable, (GLenum)) X(void, EnableVertexAttribArray, (GLuint)) X(void, GenBuffers, (GLsizei, GLuint*)) \
    X(void, GenVertexArrays, (GLsizei, GLuint*)) X(void, GetIntegerv, (GLenum, GLint*)) X(void, GetProgramiv, (GLuint, GLenum, GLint*)) X(GLint, GetUniformLocation, (GLuint, const char*)) \
    X(GLboolean, IsEnabled, (GLenum)) X(void, LinkProgram, (GLuint)) X(void, ProgramUniform1iv, (GLuint, GLint, GLsizei, const GLint*)) X(void, ProgramUniform4fv, (GLuint, GLint, GLsizei, const float*)) \
    X(void, ProgramUniformMatrix4fv, (GLuint, GLint, GLsizei, GLboolean, const float*)) X(void, TexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*)) \
    X(void, TexParameteri, (GLenum, GLenum, GLint)) X(void, TexSubImage2D, (GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*)) X(void, UseProgram, (GLuint)) \
    X(void, VertexAttribPointer, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void*)) X(void, GenTextures, (GLsizei, GLuint*)) X(void, PixelStorei, (GLenum, GLint)) X(GLuint, CreateShader, (GLenum)) \
    X(void, ShaderSource, (GLuint, GLsizei, const char* const*, const GLint*)) X(void, CompileShader, (GLuint)) X(void, GetShaderiv, (GLuint, GLenum, GLint*)) X(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei*, char*)) \
    X(void, DepthMask, (GLboolean)) X(void, DepthFunc, (GLenum)) X(void, BlendFunc, (GLenum, GLenum))
struct { FUNCTIONS(G) } g;
std::wstring where;                                        // the game's folder "1": DATA with the set is in it
const wchar_t* module_dir() { return where.c_str(); }
bool cfg_testing() { return false; }
unsigned long long now_ = 0, g_cam_frame = 0;
unsigned long long frame_id() { return now_; }
struct { int number = 0; bool ok = true; } g_level;
struct { float view[16]; } g_fx;
float g_cam_proj[16];
int g_vp_h = 720;
bool no() { return false; }
#define menu_is_open no
#define map_is_open no
#define wheel_is_open no
#define capture_mode no
#define game_in_level no
namespace filmplay { bool live() { return true; } }
struct State { bool blend, cull, depth_write; GLenum src, dst; };
State state_ = {false, false, true, 1, 0};
const State& st() { return state_; }
void st_enable(GLenum what, bool on) { on ? g.Enable(what) : g.Disable(what); }
void st_depth_mask(bool on) { g.DepthMask(on); }
void st_blend_func(GLenum a, GLenum b) { g.BlendFunc(a, b); }
GLuint compile(GLenum type, const char* src, const char* what, GLuint) {
    const GLuint s = g.CreateShader(type);
    g.ShaderSource(s, 1, &src, nullptr); g.CompileShader(s);
    GLint ok = 0;
    g.GetShaderiv(s, 0x8B81, &ok);
    if (ok) return s;
    char msg[600] = {};
    g.GetShaderInfoLog(s, 599, nullptr, msg); log("props: %s: %s", what, msg);
    return 0;
}
template<class F> void with_texture(int unit, GLenum target, GLuint& tex, F put) {
    GLint active = 0;
    g.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
    g.ActiveTexture(GL_TEXTURE0 + unit);
    if (!tex) g.GenTextures(1, &tex);
    g.BindTexture(target, tex); g.PixelStorei(0xCF5, 1);
    put();
    for (GLenum k : {0x2800, 0x2801}) g.TexParameteri(target, k, 0x2601);
    for (GLenum k : {0x2802, 0x2803}) g.TexParameteri(target, k, 0x812F);
    g.PixelStorei(0xCF5, 4); g.BindTexture(target, 0); g.ActiveTexture(GLenum(active));
}
#include "../../src/home_props_gl.inl"
} }

namespace stage {
void props_open(const std::wstring& data, trmod::city::Loader gl) {
    using namespace trmod;
    where = data.substr(0, data.find_last_of(L"/\\"));
#define L(R, N, A) *reinterpret_cast<void**>(&g.N) = gl("gl" #N);
    FUNCTIONS(L)
    if (!g_props.init()) log("props: the study stays without its things");
}
void props_draw(const trmod::city::View& v) {
    using namespace trmod;
    if (!props::modelsReady()) return;
    memcpy(g_fx.view, v.rows, 12 * sizeof(float));
    g_fx.view[12] = g_fx.view[13] = g_fx.view[14] = 0; g_fx.view[15] = 1;
    memcpy(g_cam_proj, v.proj, sizeof g_cam_proj);
    g_cam_frame = ++now_;
    g.Enable(0xB71); g.DepthMask(1); g.DepthFunc(0x203); g.Disable(GL_BLEND); g.Disable(GL_CULL_FACE);
    g_props.draw();
}
}
