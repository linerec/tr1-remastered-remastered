// See machine_gl.h.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "machine_gl.h"
#include "made.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>

#include "city_shaders.h"

namespace trmod {
void log(const char* fmt, ...);
namespace machgl {
namespace {
using GLuint = unsigned; using GLint = int; using GLenum = unsigned; using GLsizei = int; using GLfloat = float;
using GLboolean = unsigned char; using GLintptr = ptrdiff_t; using GLuint64 = unsigned long long;
#define MACHINE_GL(X)                                                                                                  \
    X(void, CreateBuffers, (GLsizei, GLuint*))                                                                         \
    X(void, NamedBufferData, (GLuint, GLintptr, const void*, GLenum)) X(void, DeleteBuffers,                           \
        (GLsizei, const GLuint*)) X(void, CreateVertexArrays, (GLsizei, GLuint*)) X(void, BindVertexArray,             \
        (GLuint)) X(void, DeleteVertexArrays, (GLsizei, const GLuint*)) X(void, VertexArrayVertexBuffer,               \
        (GLuint, GLuint, GLuint, GLintptr, GLsizei)) X(void, VertexArrayElementBuffer, (GLuint, GLuint)) X(void,       \
        EnableVertexArrayAttrib, (GLuint, GLuint)) X(void, VertexArrayAttribBinding, (GLuint, GLuint, GLuint)) X(void, \
        VertexArrayAttribFormat, (GLuint, GLuint, GLint, GLenum, GLboolean, GLuint)) X(GLuint, CreateShader, (GLenum)) \
        X(void, ShaderSource, (GLuint, GLsizei, const char* const*, const GLint*)) X(void, CompileShader, (GLuint)) X( \
            void, GetShaderiv, (GLuint, GLenum, GLint*)) X(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei*, char*)) \
            X(void, DeleteShader, (GLuint)) X(GLuint, CreateProgram, ()) X(void, AttachShader, (GLuint, GLuint))       \
                X(void, LinkProgram, (GLuint)) X(void, GetProgramiv, (GLuint, GLenum, GLint*))                         \
                    X(void, GetProgramInfoLog, (GLuint, GLsizei, GLsizei*, char*)) X(void, DeleteProgram, (GLuint))    \
                        X(void, UseProgram, (GLuint)) X(void, ProgramUniform1i, (GLuint, GLint, GLint)) X(             \
                            void, ProgramUniform4fv, (GLuint, GLint, GLsizei, const GLfloat*)) X(void, CreateTextures, \
                            (GLenum, GLsizei, GLuint*)) X(void, DeleteTextures, (GLsizei, const GLuint*))              \
                            X(void, TextureStorage2D, (GLuint, GLsizei, GLenum, GLsizei, GLsizei)) X(void,             \
                                TextureSubImage2D,                                                                     \
                                (GLuint, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*))          \
                                X(void, TextureParameteri, (GLuint, GLenum, GLint)) X(void, TextureParameterf,         \
                                    (GLuint, GLenum, GLfloat)) X(void, GenerateTextureMipmap, (GLuint))                \
                                    X(void, BindTextureUnit, (GLuint, GLuint)) X(void, BindSampler, (GLuint, GLuint))  \
                                        X(void, BlendFuncSeparate, (GLenum, GLenum, GLenum, GLenum))                   \
                                            X(void, GenQueries, (GLsizei, GLuint*)) X(void, DeleteQueries, (GLsizei, const GLuint*))                                    \
                                                X(void, QueryCounter, (GLuint, GLenum))                                \
                                                    X(void, GetQueryObjectiv, (GLuint, GLenum, GLint*))                \
                                                        X(void, GetQueryObjectui64v, (GLuint, GLenum, GLuint64*))  \
                                                            X(void, BeginQuery, (GLenum, GLuint)) X(void, EndQuery, (GLenum))
#define MACHINE_GL1(X)                                                                                            \
    X(void, Enable, (GLenum))                                                                                     \
    X(void, Disable, (GLenum)) X(GLboolean, IsEnabled, (GLenum)) X(void, GetIntegerv, (GLenum, GLint*))           \
        X(void, DepthMask, (GLboolean)) X(void, DepthFunc, (GLenum))                                              \
            X(void, DrawElements, (GLenum, GLsizei, GLenum, const void*))                                         \
                X(void, DrawArrays, (GLenum, GLint, GLsizei)) X(void, Viewport, (GLint, GLint, GLsizei, GLsizei)) \
                    X(GLenum, GetError, ()) X(void, PolygonOffset, (GLfloat, GLfloat))                         \
                        X(void, ColorMask, (GLboolean, GLboolean, GLboolean, GLboolean))
struct Gl {
#define X(R, N, A) R(__stdcall* N) A = nullptr;
    MACHINE_GL(X) MACHINE_GL1(X)
#undef X
} gl;
constexpr GLenum TEX2D = 0x0DE1, DEPTH = 0x0B71, CULL = 0x0B44, BLEND = 0x0BE2, SCISSOR = 0x0C11, STENCIL = 0x0B90,
                 OFFSET = 0x8037;
constexpr GLuint kUnit = 57;                                 // the first the city leaves free
constexpr int kLights = 8;

const char* const kBetween = R"GLSL(
layout(location=11) VARY vec4 v_col;
layout(location=12) VARY vec4 v_prop;
layout(location=13) VARY vec3 v_obj;
)GLSL";
const char* const kVs = R"GLSL(
layout(location=0) in vec3 aPos;
layout(location=1) in vec4 aNor;
layout(location=2) in vec2 aUV;
layout(location=3) in vec4 aCol;
layout(location=4) in vec4 aProp;
layout(location=0) uniform vec4 uM[3];       // to the city's axes, round the camera
void main() {
    vec4 p = vec4(aPos,1.);
    v_rel = vec3(dot(uM[0],p),dot(uM[1],p),dot(uM[2],p));
    v_n = vec3(dot(uM[0].xyz,aNor.xyz),dot(uM[1].xyz,aNor.xyz),dot(uM[2].xyz,aNor.xyz));
    v_tex = aPos; v_obj = aPos; v_uv = aUV; v_ao = aProp.w;
    v_axis = vec4(1.,0.,0.,1.);
    v_mat = 0u; v_tint = 0u; v_seed = 0u; v_kind = 1u; v_room = vec4(0.);
    v_col = aCol; v_prop = aProp;
    gl_Position = clip_pos(v_rel);
}
)GLSL";
const char* const kFs = R"GLSL(
layout(binding=57) uniform sampler2D tPicture;
layout(location=3) uniform vec4 uTint;
layout(location=4) uniform vec4 uShare;       // glow, sun, sky, there is a picture
layout(location=5) uniform vec4 uAir;
layout(location=6) uniform vec4 uCount;       // lights; blended pass
layout(location=7) uniform vec4 uLight[16];   // place round the camera, reach; colour, size
vec3 plain(vec3 c) { return c*(c*(c*.305306011+.682171111)+.012522878); }
vec3 shade(Surf s, vec3 rel, vec3 n) {
    vec3 p = F.cam.xyz+rel, v = normalize(-rel);
    float sky_ = uShare.z*s.ao, open_ = openness(p+vec3(0.,700.,0.)+n*500.)*sky_;
    float ndl = dot(s.n,F.sun.xyz), rough = clamp(s.rough,.04,1.);
    float sh = ndl > 0. && F.sun.w > .01 && uShare.y > .01 ? sunlight(rel,n)*F.sun.w*uShare.y : 0.;
    vec3 warm = mix(vec3(1.34,1.20,.98),vec3(1.5,.72,.32),F.hour.y)*(1.-.85*grey());
    vec3 sky = mix(vec3(.33,.40,.50),vec3(.030,.040,.068),F.hour.x);
    sky = mix(sky,vec3(.30,.32,.35)*(1.-F.hour.x)+vec3(.03,.04,.06)*F.hour.x,grey());
    vec3 ground = mix(vec3(.15,.14,.125),vec3(.010,.011,.015),F.hour.x);
    vec3 amb = mix(ground,sky,.5+.5*s.n.y)*(.16*uShare.z+.9*open_)+uAir.rgb*(.75+.25*s.n.y)*s.ao;
    vec3 base = s.c, f0 = mix(vec3(.045),base,s.metal), shine;
    vec3 lamps = lamps_at(p,s.n,v,rough,shine)*uShare.z; shine *= uShare.z;
    float ex = exp2(10.*(1.-rough)+1.);
    vec3 own = vec3(0.), glint = vec3(0.);
    for (int i=0;i<int(uCount.x);++i) {
        vec4 a = uLight[2*i], c = uLight[2*i+1];
        vec3 d = a.xyz-rel;
        float l2 = dot(d,d), k = max(0.,1.-l2/(a.w*a.w));
        if (k <= 0.) continue;
        vec3 l = d*inversesqrt(l2+1.);
        float e = k*k/(1.+l2/(c.w*c.w*9.)), hard = step(0.,c.w);      // a negative size: light without a spot in what shines
        float wrap = clamp((dot(s.n,l)+.12)/1.12,0.,1.);
        own += c.rgb*e*wrap;
        glint += c.rgb*e*pow(max(dot(s.n,normalize(l+v)),0.),ex)*(ex*.05+.06)*step(0.,dot(n,l)+.1)*hard;
    }
    vec3 c = base*(1.-s.metal)*(amb+warm*max(ndl,0.)*sh+lamps+own);
    float fr = pow(1.-clamp(dot(v,s.n),0.,1.),5.);
    vec3 spec = f0+(1.-f0)*fr*(1.-rough)*.8;
    vec3 h = normalize(v+F.sun.xyz);
    c += spec*(warm*sh*max(ndl,0.)*pow(max(dot(s.n,h),0.),ex)*(ex*.125+.1)+shine*3.+glint*2.2);
    // What polish mirrors: the street outside, or the room it stands in.
    vec3 r = reflect(-v,s.n);
    vec3 room_ = uAir.rgb*(1.1+.7*r.y)+ownmirror(r);
    vec3 env = mix(room_,street(r,open_),clamp(uShare.z,0.,1.));
    c += env*spec*mix(1.05,.16,rough)*(.35+.65*s.ao);
    return c+s.emit;
}
void main() {
    vec3 rel = v_rel, n = normalize(v_n);
    if (dot(n,rel) > 0.) n = -n;
    int kind = int(v_prop.z*255.+.5);
    vec4 col = vec4(plain(v_col.rgb)*uTint.rgb,uTint.a);
    Surf s = Surf(col.rgb,n,v_prop.x,v_prop.y,v_ao,0.,vec3(0.),0.);
    if (kind == 11) { float d = length(v_uv*2.-1.); oColour = vec4(vec3(0.),uTint.a*(1.-smoothstep(.35,1.,d))); return; }      // what lies in the shade of a thing
    bool pic = uShare.w > .5;
    vec4 t = pic ? texture(tPicture,v_uv) : vec4(1.);
    vec3 tc = plain(t.rgb);
    if (kind == 2) {                                             // glass: what it mirrors, laid over what is behind
        vec3 v = normalize(rel), r = reflect(v,n);
        float f = .045+.955*pow(1.-clamp(dot(-v,n),0.,1.),5.);
        vec3 m = mix(uAir.rgb*1.2+ownmirror(r),street(r,openness(F.cam.xyz+rel+n*900.)),clamp(uShare.z,0.,1.))*f*.85;
        float grime = .05+.07*noise(v_uv*37.)*noise(v_uv*7.+3.);
        vec3 g = shade(Surf(vec3(.32,.36,.33),n,.8,0.,v_ao,0.,vec3(0.),0.),rel,n)*grime*uTint.a;
        oColour = vec4(finish(m+g+col.rgb*.02*uAir.rgb,rel).rgb,clamp(f*.6+grime+.03,0.,1.));
        return;
    }
    if (kind == 1) { if (t.a < .4) discard; s.c = tc*col.rgb; s.c *= .93+.10*noise(v_uv*90.); }
    if (kind == 9) { float a = t.a; s.c = mix(col.rgb,tc,a); s.metal *= 1.-a; s.rough = mix(s.rough,.55,a); }
    if (kind == 3) {                                             // skin and what it wears: a picture, and light that goes a little way in
        s.c = tc*col.rgb; s.rough = mix(.42,.8,step(dot(t.rgb,vec3(1.)),.75));
        s.emit = s.c*vec3(.20,.06,.03)*(uAir.rgb+.10*uShare.z*(1.-F.hour.x));
    }
    if (kind == 4) {                                             // a tube: the picture, its lines, its dots, the dark glass
        vec2 q = v_uv*2.-1.;
        q += q*dot(q,q)*.018; q = q*.5+.5;
        vec3 e = vec3(0.);
        if (pic && q.x > 0. && q.x < 1. && q.y > 0. && q.y < 1.) {
            e = plain(texture(tPicture,q).rgb);
            float px = max(fwidth(q.y)*312.,.0001), lines = .5+.5*cos(q.y*312.*6.2831853);
            e *= mix(1.,.62+.76*lines,clamp(1.2-px*1.6,0.,1.));
            float dx = fwidth(q.x)*640.;
            vec3 mask = clamp(1.5*cos(6.2831853*(q.x*640./3.*vec3(1.)+vec3(0.,.333,.667)))+.7,0.,1.6);
            e *= mix(vec3(1.),mask*1.25,clamp(.9-dx*1.7,0.,1.));
            e *= smoothstep(0.,.02,q.x)*smoothstep(1.,.98,q.x)*smoothstep(0.,.025,q.y)*smoothstep(1.,.975,q.y);
        }
        s.c = vec3(.018,.020,.019); s.rough = .06; s.metal = 0.;
        s.emit = e*uShare.x*1.35;
    }
    if (kind == 5) { s.c = vec3(.012,.014,.012)+tc*.02; s.rough = .12; s.emit = tc*t.a*uShare.x; }                    // lit figures under dark glass
    if (kind == 6) { s.emit = s.c*uShare.x; s.c = s.c*.6; }
    if (kind == 7) {                                             // brushed steel
        float g = noise(vec2(v_obj.x*.05+v_obj.z*.05,v_obj.y*2.3))-.5;
        s.rough = clamp(s.rough+g*.22,.08,1.); s.c *= 1.+g*.16; s.n = normalize(n+vec3(0.,g*.10,0.));
    }
    if (kind == 8) {                                             // a perforated front
        vec2 q = v_obj.xy*.36; q.x += step(1.,mod(floor(q.y),2.))*.5;
        float h = length(fract(q)-.5), px = fwidth(h)+.02;
        float hole = 1.-smoothstep(.30-px,.30+px,h);
        s.c *= 1.-.93*hole; s.ao *= 1.-.7*hole; s.rough = mix(s.rough,1.,hole);
    }
    if (kind == 10) {                                            // hammered enamel
        vec2 q = v_obj.xy*.22+v_obj.zz*.17;
        float a = noise(q), b = noise(q+vec2(.35,0.)), c = noise(q+vec2(0.,.35));
        s.n = normalize(n+vec3(a-b,a-c,0.)*.16);
    }
    if (kind == 12) { s.c = tc*col.rgb*(.9+.14*noise(v_obj.xy*.012+v_obj.zz*.017)); }                               // papered or plastered
    if (kind == 13) {                                            // cloth with a lamp or a window behind it
        vec2 q = v_uv*vec2(420.,420.);
        s.c *= (pic ? tc : vec3(1.))*(.86+.14*sin(q.x)*sin(q.y)*clamp(1.-fwidth(q.x),0.,1.));
        s.emit = s.c*uShare.x;
    }
    // Hands have been here: a little dirt where nobody wipes.
    if (kind == 0 || kind == 7 || kind == 10) { float g = noise(v_obj.xy*.021+v_obj.z*.013+3.)*noise(v_obj.yx*.09+v_obj.z*.05); s.c *= 1.-.16*g; s.rough = clamp(s.rough+.22*g,.05,1.); }
    oColour = finish(shade(s,rel,n),rel);
    if (uCount.y > .5) { float a = uTint.a*(kind == 1 || kind == 9 ? t.a : 1.); oColour = vec4(oColour.rgb*a,a); }
}
)GLSL";
// The lamps of a room as a mirror sees them: soft spots.
const char* const kMirror = R"GLSL(
layout(location=23) uniform vec4 uSpot[2];
vec3 ownmirror(vec3 r) {
    vec3 c = vec3(0.);
    for (int i=0;i<1;++i) c += uSpot[1].rgb*smoothstep(.90,.985,dot(r,uSpot[0].xyz));
    return c;
}
)GLSL";
const char* const kFlatVs = R"GLSL(#version 450 core
layout(location=0) uniform vec4 uBox;       // in clip space: left, top, right, bottom
out vec2 uv;
void main() { int i = int[6](0,1,2,2,1,3)[gl_VertexID]; uv = vec2(i&1,i>>1); gl_Position = vec4(mix(uBox.x,uBox.z,uv.x),mix(uBox.y,uBox.w,uv.y),0.,1.); }
)GLSL";
const char* const kFlatFs = R"GLSL(#version 450 core
layout(binding=57) uniform sampler2D tPicture;
layout(location=1) uniform vec4 uAlpha;
in vec2 uv;
layout(location=0) out vec4 o;
void main() { vec4 t = texture(tPicture,uv); o = vec4(t.rgb*t.a,t.a)*uAlpha.x; }
)GLSL";

struct Shape { GLuint vb = 0, ib = 0, vao = 0; GLsizei n = 0, clear_from = 0; bool blended = false; };
struct Sheet { GLuint t = 0; int w = 0, h = 0; bool mips = false; };
struct State {
    bool ok = false;
    GLuint program = 0, flat = 0, empty = 0, query[6] = {};
    std::vector<Shape> shape;
    std::vector<Sheet> sheet;
    unsigned frames = 0;
    double ms = 0;
} st;

Maker<Gl> made(gl, "machines");                                  // made.h: handed over first, asked for at the end, and kept
GLuint compile(GLenum kind, std::initializer_list<const char*> parts, const char* name) { return made.shader(kind, parts, name); }
GLuint link(GLuint a, GLuint b, const char* name) { return made.program({a, b}, name); }
void fill(Shape& s, const kit::Mesh& m, GLenum use) {
    // Glass and shadows go last, over the rest.
    std::vector<uint32_t> a, b;
    a.reserve(m.i.size());
    for (size_t k = 0; k + 2 < m.i.size(); k += 3) {
        const int kind = m.v[m.i[k]].k[2];
        auto& to = kind == kit::GLASS || kind == kit::SHADE ? b : a;
        to.insert(to.end(), {m.i[k], m.i[k + 1], m.i[k + 2]});
    }
    s.clear_from = GLsizei(a.size());
    a.insert(a.end(), b.begin(), b.end());
    s.n = GLsizei(a.size());
    if (!s.vao) {
        GLuint q[2];
        gl.CreateBuffers(2, q);
        s.vb = q[0]; s.ib = q[1];
        gl.CreateVertexArrays(1, &s.vao);
        gl.VertexArrayVertexBuffer(s.vao, 0, s.vb, 0, sizeof(kit::Vertex));
        gl.VertexArrayElementBuffer(s.vao, s.ib);
        gl.VertexArrayAttribFormat(s.vao, 0, 3, 0x1406, 0, offsetof(kit::Vertex, p));
        gl.VertexArrayAttribFormat(s.vao, 1, 4, 0x1400, 1, offsetof(kit::Vertex, n));
        gl.VertexArrayAttribFormat(s.vao, 2, 2, 0x1406, 0, offsetof(kit::Vertex, uv));
        gl.VertexArrayAttribFormat(s.vao, 3, 4, 0x1401, 1, offsetof(kit::Vertex, c));
        gl.VertexArrayAttribFormat(s.vao, 4, 4, 0x1401, 1, offsetof(kit::Vertex, k));
        for (GLuint i = 0; i < 5; ++i) {
            gl.EnableVertexArrayAttrib(s.vao, i);
            gl.VertexArrayAttribBinding(s.vao, i, 0);
        }
    }
    gl.NamedBufferData(s.vb, GLintptr(m.v.size() * sizeof(kit::Vertex)), m.v.data(), use);
    gl.NamedBufferData(s.ib, GLintptr(a.size() * 4), a.data(), use);
}
struct Keep {
    GLint program, vao, view[4], func, mix[4];
    GLint mask;
    GLboolean depth, cull, blend, scissor, stencil, offset;
    Keep() {
        gl.GetIntegerv(0x8B8D, &program);
        gl.GetIntegerv(0x85B5, &vao);
        gl.GetIntegerv(0x0BA2, view);
        gl.GetIntegerv(0x0B74, &func);
        gl.GetIntegerv(0x0B72, &mask);
        for (int i = 0; i < 4; ++i) gl.GetIntegerv(GLenum(i < 2 ? 0x80C9 - i : 0x80CD - i), &mix[i]);
        depth = gl.IsEnabled(DEPTH);
        cull = gl.IsEnabled(CULL);
        blend = gl.IsEnabled(BLEND);
        scissor = gl.IsEnabled(SCISSOR);
        stencil = gl.IsEnabled(STENCIL);
        offset = gl.IsEnabled(OFFSET);
    }
    static void set(GLenum what, GLboolean on) { on ? gl.Enable(what) : gl.Disable(what); }
    ~Keep() {
        gl.UseProgram(GLuint(program));
        gl.BindVertexArray(GLuint(vao));
        gl.Viewport(view[0], view[1], view[2], view[3]);
        gl.DepthFunc(GLenum(func));
        gl.DepthMask(GLboolean(mask));
        gl.BlendFuncSeparate(GLenum(mix[0]), GLenum(mix[1]), GLenum(mix[2]), GLenum(mix[3]));
        set(DEPTH, depth);
        set(CULL, cull);
        set(BLEND, blend);
        set(SCISSOR, scissor);
        set(STENCIL, stencil);
        set(OFFSET, offset);
    }
};
}

namespace {
bool functions(city::Loader load) {
    bool all = true;
#define X(R, N, A) gl.N = reinterpret_cast<decltype(gl.N)>(load("gl" #N)); all = all && gl.N;
    MACHINE_GL(X) MACHINE_GL1(X)
#undef X
    return all;
}
void programs() {
    const std::string out = std::string("#define VARY out\n") + city::glsl::vary + kBetween,
                      in = std::string("#define VARY in\n") + city::glsl::vary + kBetween;
    st.program = link(compile(0x8B31, {city::glsl::head, out.c_str(), kVs}, "corners"),
        compile(0x8B30, {city::glsl::head, in.c_str(), city::glsl::surface, kMirror, kFs}, "surfaces"), "surfaces");
    st.flat = link(
        compile(0x8B31, {kFlatVs}, "flat corners"), compile(0x8B30, {kFlatFs}, "flat pictures"), "flat pictures");
    made.handed();
}
}
int ahead(city::Loader load) {
    if (!st.program) {
        if (!functions(load)) return 0;
        made.later = true;
        programs();
        made.later = false;
    }
    return made.next();
}

bool open(city::Loader load, std::string& why) {
    close();
    if (!functions(load)) { why = "needs OpenGL 4.5"; return false; }
    programs();
    if (!made.settle({&st.program, &st.flat})) { why = "shaders"; close(); return false; }
    gl.CreateVertexArrays(1, &st.empty);
    gl.GenQueries(6, st.query);
    st.ok = true;
    return true;
}
bool ready() { return st.ok; }
void close() {
    if (gl.DeleteBuffers && st.program) {
        for (Shape& s : st.shape) {
            const GLuint b[2] = {s.vb, s.ib};
            gl.DeleteBuffers(2, b);
            gl.DeleteVertexArrays(1, &s.vao);
        }
        for (Sheet& s : st.sheet) gl.DeleteTextures(1, &s.t);
        if (st.empty) gl.DeleteVertexArrays(1, &st.empty);
        gl.DeleteQueries(6, st.query);
    }
    made.handed();
    st = State();
}
int add(const kit::Mesh& m) {
    if (!st.ok) return -1;
    st.shape.emplace_back();
    fill(st.shape.back(), m, 0x88E4);
    return int(st.shape.size()) - 1;
}
void change(int& id, const kit::Mesh& m) {
    if (!st.ok) return;
    if (id < 0) { st.shape.emplace_back(); id = int(st.shape.size()) - 1; }
    fill(st.shape[size_t(id)], m, 0x88E8);
}
int picture(int w, int h, const uint32_t* rgba, bool mips) {
    if (!st.ok) return -1;
    st.sheet.emplace_back();                 // (its place first: what is on the card must be in the list, or nobody takes it down)
    Sheet& s = st.sheet.back();
    s.w = w; s.h = h; s.mips = mips;
    int levels = 1;
    if (mips) while ((std::max)(w, h) >> levels) ++levels;
    gl.CreateTextures(TEX2D, 1, &s.t);
    gl.TextureStorage2D(s.t, levels, 0x8058, w, h);
    gl.TextureParameteri(s.t, 0x2801, mips ? 0x2703 : 0x2601);
    gl.TextureParameteri(s.t, 0x2800, 0x2601);
    if (mips) gl.TextureParameterf(s.t, 0x84FE, 8.f);
    const int id = int(st.sheet.size()) - 1;
    if (rgba) repaint(id, rgba);
    return id;
}
void repaint(int id, const uint32_t* rgba) {
    if (!st.ok || id < 0 || id >= int(st.sheet.size())) return;
    const Sheet& s = st.sheet[size_t(id)];
    gl.TextureSubImage2D(s.t, 0, 0, 0, s.w, s.h, 0x1908, 0x1401, rgba);
    if (s.mips) gl.GenerateTextureMipmap(s.t);
}
void draw(const city::View& v, const std::vector<Part>& list, const std::vector<Light>& lights) {
    if (!st.ok || list.empty()) return;
    Keep keep;
    double origin[3];
    city::lend(origin);
    const double cam[3] = {v.rows[3] - origin[0], origin[1] - v.rows[7], v.rows[11] - origin[2]};
    const unsigned slot = st.frames % 3 * 2;
    if (st.frames >= 3) {
        GLint there = 0;
        gl.GetQueryObjectiv(st.query[slot + 1], 0x8867, &there);
        if (there) {
            GLuint64 a = 0, b = 0;
            gl.GetQueryObjectui64v(st.query[slot], 0x8866, &a);
            gl.GetQueryObjectui64v(st.query[slot + 1], 0x8866, &b);
            st.ms = double(b - a) * 1e-6;
        }
    }
    gl.QueryCounter(st.query[slot], 0x8E28);
    ++st.frames;
    gl.Enable(DEPTH);
    gl.DepthFunc(0x0203);
    gl.DepthMask(1);
    gl.Disable(CULL);
    gl.Disable(BLEND);
    gl.Disable(SCISSOR);
    gl.Disable(STENCIL);
    gl.Disable(OFFSET);
    gl.UseProgram(st.program);
    float light[kLights * 2][4] = {}, spot[2][4] = {};
    int n = 0;
    for (const Light& l : lights) {
        if (n >= kLights) break;
        for (int k = 0; k < 3; ++k) { light[2 * n][k] = float(l.p[k] - cam[k]); light[2 * n + 1][k] = l.rgb[k]; }
        light[2 * n][3] = l.reach; light[2 * n + 1][3] = l.size;
        ++n;
    }
    if (n) {
        const float* a = light[0];
        const float l = 1.f / std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2] + 1.f);
        for (int k = 0; k < 3; ++k) {
            spot[0][k] = a[k] * l;
            spot[1][k] = light[1][k] * .8f;
        }
    }
    gl.ProgramUniform4fv(st.program, 7, kLights * 2, light[0]);
    gl.ProgramUniform4fv(st.program, 23, 2, spot[0]);
    gl.BindSampler(kUnit, 0);
    for (int pass = 0; pass < 2; ++pass) {
        if (pass) { gl.Enable(BLEND); gl.BlendFuncSeparate(1, 0x0303, 0, 1); gl.DepthMask(0); }
        const float count[4] = {float(n), float(pass), 0, 0};
        gl.ProgramUniform4fv(st.program, 6, 1, count);
        for (const Part& p : list) {
            if (p.mesh < 0 || p.mesh >= int(st.shape.size())) continue;
            const Shape& s = st.shape[size_t(p.mesh)];
            const bool faded = p.tint[3] < .999f;
            GLsizei from = 0, to = s.clear_from;
            if (pass) { if (!faded) from = s.clear_from; to = s.n; } else if (faded) continue;
            if (from >= to) continue;
            float m[3][4];
            const float t[3] = {p.m.t.x, p.m.t.y, p.m.t.z};
            for (int i = 0; i < 3; ++i) {
                for (int k = 0; k < 3; ++k) m[i][k] = p.m.m[i][k];
                m[i][3] = float(p.base[i] - cam[i] + double(t[i]));
            }
            gl.ProgramUniform4fv(st.program, 0, 3, m[0]);
            gl.ProgramUniform4fv(st.program, 3, 1, p.tint);
            const bool pic = p.picture >= 0 && p.picture < int(st.sheet.size());
            const float share[4] = {p.glow, p.sun, p.sky, pic ? 1.f : 0.f}, air[4] = {p.air[0], p.air[1], p.air[2], 0};
            gl.ProgramUniform4fv(st.program, 4, 1, share);
            gl.ProgramUniform4fv(st.program, 5, 1, air);
            if (pic) gl.BindTextureUnit(kUnit, st.sheet[size_t(p.picture)].t);
            gl.BindVertexArray(s.vao);
            gl.DrawElements(4, to - from, 0x1405, reinterpret_cast<const void*>(size_t(from) * 4));
        }
    }
    gl.QueryCounter(st.query[slot + 1], 0x8E28);
}
void overlay(const std::vector<Sprite>& list, int width, int height) {
    if (!st.ok || list.empty() || width <= 0 || height <= 0) return;
    Keep keep;
    const GLboolean srgb = gl.IsEnabled(0x8DB9);
    if (srgb) gl.Disable(0x8DB9);
    gl.Disable(DEPTH); gl.DepthMask(0); gl.Disable(CULL); gl.Disable(SCISSOR); gl.Disable(STENCIL); gl.Enable(BLEND);
    gl.BlendFuncSeparate(1, 0x0303, 1, 0x0303);
    gl.Viewport(0, 0, width, height);
    gl.UseProgram(st.flat);
    gl.BindVertexArray(st.empty);
    gl.BindSampler(kUnit, 0);
    for (const Sprite& q : list) {
        if (q.picture < 0 || q.picture >= int(st.sheet.size()) || q.alpha <= 0) continue;
        const float box[4] = {q.x / width * 2 - 1, 1 - q.y / height * 2, (q.x + q.w) / width * 2 - 1,
            1 - (q.y + q.h) / height * 2},
                    a[4] = {q.alpha, 0, 0, 0};
        gl.ProgramUniform4fv(st.flat, 0, 1, box);
        gl.ProgramUniform4fv(st.flat, 1, 1, a);
        gl.BindTextureUnit(kUnit, st.sheet[size_t(q.picture)].t);
        gl.DrawArrays(4, 0, 6);
    }
    if (srgb) gl.Enable(0x8DB9);
}
// One question a point at a time; whoever is asked for no longer makes room for the next.
void probe(const uint32_t* key, const float (*clip)[4], int n, float w, float h, int8_t* seen) {
    static struct Asked { uint32_t key = ~0u; GLuint query = 0; bool out = false; int8_t seen = -1; unsigned used = 0; } asked[32];
    static GLuint program = 0, of = 0;
    static unsigned tick = 0;
    for (int i = 0; i < n; ++i) seen[i] = -1;
    if (!st.ok || n <= 0) return;
    if (of != st.flat) {                                   // another context: everything anew
        const char* const vs = R"GLSL(#version 450 core
layout(location=0) uniform vec4 uAt;
layout(location=1) uniform vec4 uSize;
void main() { vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2. - 1.; gl_Position = vec4(uAt.xy + q * uSize.xy * uAt.w, uAt.z, uAt.w); }
)GLSL";
        const char* const fs = "#version 450 core\nvoid main() {}\n";
        program = link(compile(0x8B31, {vs}, "probe corners"), compile(0x8B30, {fs}, "probe"), "probe");
        for (Asked& a : asked) { a = Asked(); gl.GenQueries(1, &a.query); }
        of = st.flat;
    }
    if (!program) return;
    ++tick;
    Keep keep;
    gl.Enable(DEPTH); gl.DepthMask(0); gl.Disable(CULL); gl.Disable(SCISSOR); gl.Disable(STENCIL); gl.Disable(BLEND);
    gl.ColorMask(0, 0, 0, 0);
    gl.UseProgram(program);
    gl.BindVertexArray(st.empty);
    const float size[4] = {w, h, 0, 0};
    gl.ProgramUniform4fv(program, 1, 1, size);
    for (int i = 0; i < n; ++i) {
        Asked* a = nullptr;
        for (Asked& q : asked) if (q.key == key[i]) a = &q;
        if (!a) {
            for (Asked& q : asked) if (!q.out && tick - q.used > 1 && (!a || q.used < a->used)) a = &q;
            if (!a) continue;
            a->key = key[i];
            a->seen = -1;
        }
        a->used = tick;
        GLint there = 0, any = 0;
        if (a->out) gl.GetQueryObjectiv(a->query, 0x8867, &there);
        if (there) { gl.GetQueryObjectiv(a->query, 0x8866, &any); a->seen = any != 0; a->out = false; }
        if (!a->out) {
            gl.ProgramUniform4fv(program, 0, 1, clip[i]);
            gl.BeginQuery(0x8C2F, a->query);               // any sample at all
            gl.DrawArrays(5, 0, 4);
            gl.EndQuery(0x8C2F);
            a->out = true;
        }
        seen[i] = a->seen;
    }
    for (Asked& q : asked) if (q.out && q.used != tick) { GLint there = 0; gl.GetQueryObjectiv(q.query, 0x8867, &there); if (there) q.out = false; }
    gl.ColorMask(1, 1, 1, 1);
}
double milliseconds() { return st.ms; }
} }
