// See country_join.h.
#define NOMINMAX
#include "country_join.h"
#include "made.h"

#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

#include "city_shaders.h"
#include "country_floor.h"

namespace trmod {
void log(const char* fmt, ...);
namespace country {
namespace {
using GLenum = unsigned; using GLuint = unsigned; using GLint = int; using GLsizei = int; using GLboolean = unsigned char; using GLintptr = ptrdiff_t;
#define JOIN_GL(X) \
    X(void, CreateBuffers, (GLsizei, GLuint*)) X(void, NamedBufferData, (GLuint, GLintptr, const void*, GLenum)) X(void, DeleteBuffers, (GLsizei, const GLuint*)) \
    X(void, CreateVertexArrays, (GLsizei, GLuint*)) X(void, DeleteVertexArrays, (GLsizei, const GLuint*)) X(void, BindVertexArray, (GLuint)) \
    X(void, VertexArrayVertexBuffer, (GLuint, GLuint, GLuint, GLintptr, GLsizei)) X(void, VertexArrayElementBuffer, (GLuint, GLuint)) \
    X(void, VertexArrayAttribFormat, (GLuint, GLuint, GLint, GLenum, GLboolean, GLuint)) X(void, VertexArrayAttribIFormat, (GLuint, GLuint, GLint, GLenum, GLuint)) \
    X(void, VertexArrayAttribBinding, (GLuint, GLuint, GLuint)) X(void, EnableVertexArrayAttrib, (GLuint, GLuint)) \
    X(GLuint, CreateShader, (GLenum)) X(void, ShaderSource, (GLuint, GLsizei, const char* const*, const GLint*)) X(void, CompileShader, (GLuint)) \
    X(void, GetShaderiv, (GLuint, GLenum, GLint*)) X(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei*, char*)) X(void, DeleteShader, (GLuint)) \
    X(GLuint, CreateProgram, ()) X(void, AttachShader, (GLuint, GLuint)) X(void, LinkProgram, (GLuint)) X(void, GetProgramiv, (GLuint, GLenum, GLint*)) \
    X(void, GetProgramInfoLog, (GLuint, GLsizei, GLsizei*, char*)) X(void, DeleteProgram, (GLuint)) X(void, UseProgram, (GLuint)) \
    X(void, BlendFuncSeparate, (GLenum, GLenum, GLenum, GLenum)) X(void, DrawElements, (GLenum, GLsizei, GLenum, const void*)) \
    X(void, Enable, (GLenum)) X(void, Disable, (GLenum)) X(GLboolean, IsEnabled, (GLenum)) X(void, GetIntegerv, (GLenum, GLint*)) X(void, GetFloatv, (GLenum, float*)) \
    X(void, DepthMask, (GLboolean)) X(void, DepthFunc, (GLenum)) X(void, PolygonOffset, (float, float))
struct Gl {
#define X(R, N, A) R(__stdcall* N) A = nullptr;
    JOIN_GL(X)
#undef X
} gl;
constexpr GLenum DEPTH = 0x0B71, CULL = 0x0B44, BLEND = 0x0BE2, SCISSOR = 0x0C11, STENCIL = 0x0B90, OFFSET = 0x8037;

const char* const kVs = R"GLSL(
layout(location=0) in vec3 aPos;
layout(location=1) in vec4 aNor;
layout(location=2) in float aFade;
layout(location=3) in uint aMat;
layout(location=11) out float v_fade;
void main() {
    v_rel = aPos-F.cam.xyz;
    v_tex = aPos;                                           // as the town's own ground measures its pictures
    v_n = aNor.xyz; v_uv = vec2(8.); v_ao = 1.;
    v_axis = vec4(1.,0.,0.,1.);
    v_mat = aMat; v_tint = 0xFFFFFFu; v_seed = 0u; v_kind = 0u; v_room = vec4(0.);
    v_fade = aFade;
    gl_Position = clip_pos(v_rel);
}
)GLSL";
const char* const kFs = R"GLSL(
layout(location=11) in float v_fade;
void main() {
    if (v_fade <= .003) discard;
    vec3 rel = v_rel, n = normalize(v_n);
    Surf s = Surf(vec3(.5),n,.8,0.,v_ao,0.,vec3(0.),0.);
    pick(v_mat,v_tex,n,rgb8(v_tint),s);
    // Worn away in patches where it begins, not in a line: tar by the hand, turf by the yard.
    vec2 q = v_tex.xz;
    float worn = noise(q*.0011)*.5+noise(q*.0061+7.)*.3+noise(q*.031+3.)*.2, a = clamp(v_fade+(worn-.5)*1.5*v_fade*(1.-v_fade)*2.,0.,1.);
    oColour = finish(light(s,rel,n),rel);
    oColour = vec4(oColour.rgb*a,a);
}
)GLSL";

struct State {
    unsigned serial = ~0u;
    bool there = false, tried = false;
    GLuint program = 0, vb = 0, ib = 0, vao = 0;
    GLsizei n = 0;
} st;

Maker<Gl> made(gl, "country");                                  // made.h: handed over first, asked for at the end, and kept
bool functions(city::Loader load) {
    bool all = true;
#define X(R, N, A) gl.N = reinterpret_cast<decltype(gl.N)>(load("gl" #N)); all = all && gl.N;
    JOIN_GL(X)
#undef X
    return all;
}
GLuint program() {
    using namespace city::glsl;
    const std::string out = std::string("#define VARY out\n") + vary, in = std::string("#define VARY in\n") + vary;
    return made.program({made.shader(0x8B31, {head, out.c_str(), kVs}, "the seam's corners"), made.shader(0x8B30, {head, in.c_str(), surface, kFs}, "the seam")}, "the seam");
}
// The sheet comes in level units over the street, y up; the town counts from its own corner.
bool load(const double* o) {
    struct Corner { float p[3]; int8_t n[4]; float fade; uint32_t mat; };
    static_assert(sizeof(Corner) == 24, "VERTEX in join.py");
    for (const Field::Part& part : field().more) {
        uint32_t n[2];
        if (strcmp(part.tag, "JOIN") != 0 || part.data.size() < sizeof n) continue;
        memcpy(n, part.data.data(), sizeof n);
        if (part.data.size() != sizeof n + size_t(n[0]) * sizeof(Corner) + size_t(n[1]) * 4 || !n[0] || !n[1]) return false;
        std::vector<Corner> v(n[0]);
        std::vector<uint32_t> i(n[1]);
        memcpy(v.data(), part.data.data() + sizeof n, v.size() * sizeof(Corner));
        memcpy(i.data(), part.data.data() + sizeof n + v.size() * sizeof(Corner), i.size() * 4);
        for (uint32_t k : i) if (k >= n[0]) return false;
        for (Corner& c : v) { c.p[0] -= float(o[0]); c.p[2] -= float(o[2]); if (c.mat > 255) return false; }
        GLuint b[2];
        gl.CreateBuffers(2, b);
        st.vb = b[0]; st.ib = b[1];
        gl.NamedBufferData(st.vb, GLintptr(v.size() * sizeof(Corner)), v.data(), 0x88E4);
        gl.NamedBufferData(st.ib, GLintptr(i.size() * 4), i.data(), 0x88E4);
        gl.CreateVertexArrays(1, &st.vao);
        gl.VertexArrayVertexBuffer(st.vao, 0, st.vb, 0, sizeof(Corner));
        gl.VertexArrayElementBuffer(st.vao, st.ib);
        gl.VertexArrayAttribFormat(st.vao, 0, 3, 0x1406, 0, offsetof(Corner, p));
        gl.VertexArrayAttribFormat(st.vao, 1, 4, 0x1400, 1, offsetof(Corner, n));
        gl.VertexArrayAttribFormat(st.vao, 2, 1, 0x1406, 0, offsetof(Corner, fade));
        gl.VertexArrayAttribIFormat(st.vao, 3, 1, 0x1405, offsetof(Corner, mat));
        for (GLuint k = 0; k < 4; ++k) { gl.EnableVertexArrayAttrib(st.vao, k); gl.VertexArrayAttribBinding(st.vao, k, 0); }
        st.n = GLsizei(i.size());
        return true;
    }
    return false;
}
void let_go() {
    if (st.vao) { const GLuint b[2] = {st.vb, st.ib}; gl.DeleteVertexArrays(1, &st.vao); gl.DeleteBuffers(2, b); }
    st.vao = st.vb = st.ib = 0; st.n = 0; st.there = false;
}
}

int join_ahead(city::Loader load) {
    static bool there = false;
    if (!there) {
        if (!functions(load)) return 0;
        there = true;
        made.later = true;
        program();
        made.later = false;
    }
    return made.next();
}
void join_draw(const city::View& v, city::Loader load_gl) {
    if (!city::ready() || v.under || v.rows[11] > 700.f * 1024.f || v.rows[11] < 180.f * 1024.f) return;
    double o[3];
    if (!st.tried) { st.tried = true; if (functions(load_gl)) { st.program = program(); made.settle({&st.program}); } }
    if (!st.program) return;
    city::lend(o);
    if (field_serial() != st.serial) { let_go(); st.serial = field_serial(); st.there = load(o); }
    if (!st.there) return;
    GLint was = 0, vao = 0, func = 0, mask = 0, mix[4];
    float slope = 0, units = 0;
    gl.GetIntegerv(0x8B8D, &was); gl.GetIntegerv(0x85B5, &vao); gl.GetIntegerv(0x0B74, &func); gl.GetIntegerv(0x0B72, &mask);
    constexpr GLenum way[4] = {0x80C9, 0x80C8, 0x80CB, 0x80CA}, what[6] = {DEPTH, CULL, BLEND, SCISSOR, STENCIL, OFFSET};
    for (int i = 0; i < 4; ++i) gl.GetIntegerv(way[i], &mix[i]);
    gl.GetFloatv(0x8038, &slope); gl.GetFloatv(0x2A00, &units);
    GLboolean on[6];
    for (int i = 0; i < 6; ++i) on[i] = gl.IsEnabled(what[i]);
    gl.Enable(DEPTH); gl.DepthFunc(0x0203); gl.DepthMask(0);
    for (GLenum e : {CULL, SCISSOR, STENCIL}) gl.Disable(e);
    gl.Enable(BLEND); gl.BlendFuncSeparate(1, 0x0303, 0, 1);
    gl.Enable(OFFSET); gl.PolygonOffset(-2.f, -24.f);       // far off the two lie closer together than the depth can tell
    gl.UseProgram(st.program);
    gl.BindVertexArray(st.vao);
    gl.DrawElements(4, st.n, 0x1405, nullptr);
    gl.PolygonOffset(slope, units);
    for (int i = 0; i < 6; ++i) if (on[i]) gl.Enable(what[i]); else gl.Disable(what[i]);
    gl.BlendFuncSeparate(GLenum(mix[0]), GLenum(mix[1]), GLenum(mix[2]), GLenum(mix[3]));
    gl.DepthFunc(GLenum(func)); gl.DepthMask(GLboolean(mask));
    gl.BindVertexArray(GLuint(vao)); gl.UseProgram(GLuint(was));
}
void join_close() {
    if (gl.DeleteBuffers) let_go();
    st = State();
}
} }  // namespace trmod::country
