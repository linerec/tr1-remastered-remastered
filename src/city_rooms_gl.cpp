// See city_rooms_gl.h.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "city_rooms_gl.h"
#include "made.h"
#include "shed.h"
#include "city_data.h"
#include "city_shaders.h"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>

namespace trmod {
void log(const char* fmt, ...);
namespace roomgl {
namespace {
using GLuint = unsigned; using GLint = int; using GLenum = unsigned; using GLsizei = int; using GLfloat = float;
using GLboolean = unsigned char; using GLintptr = ptrdiff_t; using GLuint64 = unsigned long long;
#define ROOM_GL(X) \
    X(void, CreateBuffers, (GLsizei, GLuint*)) X(void, NamedBufferData, (GLuint, GLintptr, const void*, GLenum)) \
    X(void, NamedBufferSubData, (GLuint, GLintptr, GLintptr, const void*)) X(void, DeleteBuffers, (GLsizei, const GLuint*)) \
    X(void, CreateVertexArrays, (GLsizei, GLuint*)) X(void, BindVertexArray, (GLuint)) X(void, DeleteVertexArrays, (GLsizei, const GLuint*)) \
    X(void, VertexArrayVertexBuffer, (GLuint, GLuint, GLuint, GLintptr, GLsizei)) X(void, VertexArrayElementBuffer, (GLuint, GLuint)) \
    X(void, EnableVertexArrayAttrib, (GLuint, GLuint)) X(void, VertexArrayAttribBinding, (GLuint, GLuint, GLuint)) \
    X(void, VertexArrayAttribFormat, (GLuint, GLuint, GLint, GLenum, GLboolean, GLuint)) \
    X(void, VertexArrayAttribIFormat, (GLuint, GLuint, GLint, GLenum, GLuint)) X(void, VertexArrayBindingDivisor, (GLuint, GLuint, GLuint)) \
    X(GLuint, CreateShader, (GLenum)) X(void, ShaderSource, (GLuint, GLsizei, const char* const*, const GLint*)) X(void, CompileShader, (GLuint)) \
    X(void, GetShaderiv, (GLuint, GLenum, GLint*)) X(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei*, char*)) X(void, DeleteShader, (GLuint)) \
    X(GLuint, CreateProgram, ()) X(void, AttachShader, (GLuint, GLuint)) X(void, LinkProgram, (GLuint)) X(void, GetProgramiv, (GLuint, GLenum, GLint*)) \
    X(void, GetProgramInfoLog, (GLuint, GLsizei, GLsizei*, char*)) X(void, DeleteProgram, (GLuint)) X(void, UseProgram, (GLuint)) \
    X(void, ProgramUniform4fv, (GLuint, GLint, GLsizei, const GLfloat*)) X(void, ProgramUniform1i, (GLuint, GLint, GLint)) \
    X(void, CreateTextures, (GLenum, GLsizei, GLuint*)) X(void, DeleteTextures, (GLsizei, const GLuint*)) \
    X(void, TextureStorage2D, (GLuint, GLsizei, GLenum, GLsizei, GLsizei)) X(void, TextureStorage3D, (GLuint, GLsizei, GLenum, GLsizei, GLsizei, GLsizei)) \
    X(void, TextureSubImage2D, (GLuint, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*)) \
    X(void, TextureSubImage3D, (GLuint, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLenum, const void*)) \
    X(void, CompressedTextureSubImage3D, (GLuint, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLsizei, const void*)) \
    X(void, TextureParameteri, (GLuint, GLenum, GLint)) X(void, TextureParameterf, (GLuint, GLenum, GLfloat)) X(void, GenerateTextureMipmap, (GLuint)) \
    X(void, BindTextureUnit, (GLuint, GLuint)) X(void, BindSampler, (GLuint, GLuint)) X(void, BlendFuncSeparate, (GLenum, GLenum, GLenum, GLenum)) \
    X(void, DrawElementsInstancedBaseVertexBaseInstance, (GLenum, GLsizei, GLenum, const void*, GLsizei, GLint, GLuint)) \
    X(void, DrawArraysInstancedBaseInstance, (GLenum, GLint, GLsizei, GLsizei, GLuint)) \
    X(void, GenQueries, (GLsizei, GLuint*)) X(void, DeleteQueries, (GLsizei, const GLuint*)) X(void, QueryCounter, (GLuint, GLenum)) \
    X(void, GetQueryObjectiv, (GLuint, GLenum, GLint*)) X(void, GetQueryObjectui64v, (GLuint, GLenum, GLuint64*))
#define ROOM_GL1(X) \
    X(void, Enable, (GLenum)) X(void, Disable, (GLenum)) X(GLboolean, IsEnabled, (GLenum)) X(void, GetIntegerv, (GLenum, GLint*)) \
    X(void, DepthMask, (GLboolean)) X(void, DepthFunc, (GLenum)) X(void, PixelStorei, (GLenum, GLint)) X(GLenum, GetError, ())
struct Gl {
#define X(R, N, A) R(__stdcall* N) A = nullptr;
    ROOM_GL(X) ROOM_GL1(X)
#undef X
} gl;
constexpr GLenum TRIS = 4, U32 = 0x1405, STATIC = 0x88E4, DYNAMIC = 0x88E8, CULL = 0x0B44, BLEND = 0x0BE2, DEPTH = 0x0B71, SRGB_BC7 = 0x8E8D, SRGB_BC1 = 0x8C4C, BC6 = 0x8E8F;
constexpr int kNear = 8;                                     // rooms that can be there at once (city_rooms_light.inl)
constexpr unsigned kLoose = 1024;                            // records for whatever is put there for the moment
constexpr GLuint kUnits = 64;                                // air, round picture, light, sheets, tiles; 69 is the town's (tOver)
constexpr GLuint kScreen = 70;                               // a screen

const char* const kVary = R"GLSL(
layout(location=11) VARY vec3 v_q;             // in the room, metres
layout(location=12) VARY vec2 v_lm;
layout(location=13) flat VARY vec4 v_turn;     // of a copy
layout(location=14) VARY vec3 v_own;           // its own corner, city units
layout(location=15) VARY vec3 v_on;            // and normal
layout(location=0) uniform int uRoom;          // among those near
layout(location=1) uniform vec4 uScreen;       // glow, polish, tube
)GLSL";
const char* const kVs = R"GLSL(
layout(location=0) in ivec3 aPos;
layout(location=1) in uint aMat;
layout(location=2) in vec3 aNor;
layout(location=3) in vec4 aCol;
layout(location=4) in vec2 aUV;
layout(location=5) in vec2 aLm;
layout(location=6) in vec4 bP;
layout(location=7) in vec4 bQ;
layout(location=8) in uvec4 bW;                // paint, seed, model, room
layout(location=9) in float aAo;
struct Place { vec4 o, a, lo, hi, dims, more, cut; };        // Room of city_rooms_light.inl
layout(std430, binding=31) readonly buffer Places { ivec4 places_n; Place place_[8]; };
void main() {
    vec3 p = vec3(aPos)*.001, n = normalize(aNor);
    v_own = p*434.; v_on = n;
    p = turned(p*bP.w,bQ)+bP.xyz;
    n = turned(n,bQ);
    Place r = place_[uRoom];
    vec3 o = r.o.xyz-F.cam.xyz;
    v_rel = o+vec3(r.a.x*p.x+r.a.y*p.z,p.y,r.a.y*p.x-r.a.x*p.z)*434.;
    v_q = p; v_n = n; v_tex = p*434.; v_uv = aUV; v_lm = aLm; v_turn = bQ;
    v_ao = aAo; v_axis = vec4(r.a.x,r.a.y,r.a.y,-r.a.x);
    v_mat = aMat; v_seed = bW.y; v_kind = 6u; v_room = vec4(0.);
    uint c = uint(aCol.x*255.+.5) | uint(aCol.y*255.+.5)<<8 | uint(aCol.z*255.+.5)<<16 | 0xFF000000u;
    if ((aMat & 0x800u) != 0u) c = bW.x;
    v_tint = c;
    gl_Position = clip_pos(v_rel);
}
)GLSL";
const char* const kFs = R"GLSL(
layout(binding=66) uniform sampler2DArray tLight;     // light on walls and tables: by lamps, by day
layout(binding=67) uniform sampler2DArray tSheet;     // pictures
layout(binding=68) uniform sampler2DArray tTile;      // papers, carpets, boards
layout(binding=70) uniform sampler2D tScreen;
void main() {
    int i = uRoom;
    vec3 rel = v_rel, n = normalize(v_n), tint = rgb8(v_tint);
    uint m = v_mat & 0xFFu, how = v_mat;
    bool copy = v_lm.x > .99999 && v_lm.y > .99999;                  // no light of its own: the air's
    Surf s = Surf(vec3(.5),n,.8,0.,v_ao,0.,vec3(0.),0.);
    bool lit_ = (how & 0xC000u) != 0u;
    if (m == 0xFFu && (how & 0x300u) == 0u) {                        // a screen, a reel, a page
        vec2 q = v_uv;
        if (uScreen.z > .5) {
            vec2 c = q*2.-1.;
            q = (c+c*dot(c,c)*.02)*.5+.5;
        }
        vec3 t = texture(tScreen,q).rgb;
        t *= step(0.,q.x)*step(q.x,1.)*step(0.,q.y)*step(q.y,1.);
        if (uScreen.z > .5) {
            vec2 px = fwidth(q)*vec2(textureSize(tScreen,0));
            float line_ = .75+.35*cos(q.y*float(textureSize(tScreen,0).y)*6.2831853);
            t *= mix(1.,line_,clamp(1.3-px.y*1.4,0.,1.));
            vec3 mask = clamp(1.4*cos(6.2831853*(q.x*float(textureSize(tScreen,0).x)*1.5+vec3(0.,.333,.667)))+.8,0.,1.7);
            t *= mix(vec3(1.),mask,clamp(1.-px.x*2.2,0.,1.));
        }
        s.c = uScreen.x > 0. ? vec3(.02) : t*tint; s.rough = uScreen.y; s.emit = t*uScreen.x;
    } else if ((how & 0x100u) != 0u) {
        s.c = texture(tSheet,vec3(v_uv,float(m))).rgb*tint;
        s.rough = (how & 0x400u) != 0u ? .16 : .55;
    } else if ((how & 0x200u) != 0u) {
        s.c = texture(tTile,vec3(v_uv,float(m))).rgb*tint;
        s.rough = (how & 0x400u) != 0u ? .28 : .74;
        float g = noise(v_q.xz*1.3+v_q.yy*1.7);                     // a floor is worn where one walks
        s.c *= .90+.20*g; s.rough = clamp(s.rough+.18*(g-.5),.08,1.);
    } else if (!lit_) {
        vec3 on = normalize(v_on);
        pick(m,copy ? v_own : v_tex,copy ? on : n,tint,s);
        if (copy) s.n = turned(s.n,v_turn);
        if ((how & 0x400u) != 0u) s.rough = clamp(s.rough*.42,.08,1.);
        uint f = uint(material[m].b.a);
        if ((f & 1u) != 0u) {
            vec4 c = texture(tColour,vec3(v_uv.x,1.-v_uv.y,material[m].a.x));
            if (c.a < .5) discard;
            s.c = c.rgb*material[m].b.rgb*tint;
        }
    } else s.c = tint;
    if (lit_) {
        float up = (how & 0x8000u) != 0u ? 1. : rooms[i].o.w;
        vec3 e = s.c*v_ao*8.*up;
        if (m == uint(uCoals)) {
            float q = noise(v_tex.xy*.06+v_tex.zz*.05+F.cam.w*vec2(.05,.16)), w = .72+.4*noise(vec2(F.cam.w*3.1,v_tex.x*.01));
            e = mix(vec3(.55,.045,.004),vec3(2.1,.95,.26),q*q)*w*up;
        }
        s.emit = e; s.c *= .35; s.ao = 1.; s.rough = .5;
    }
    vec3 flat_n = to_world(n), wn = normalize(to_world(s.n));
    s.n = wn;
#ifdef FRONTS
    bool past = abs(v_q.x) > rooms[i].hi.x+.15 || v_q.z < rooms[i].lo.z-.15 || v_q.y > rooms[i].hi.y+.35
        || rooms[i].more.w > 0. && (abs(v_q.x)+abs(v_q.z-.5*(rooms[i].lo.z+rooms[i].hi.z)))*.70711 > rooms[i].more.w+.15;     // sides, back and roof of a house that is all ours
    if (past || past_cut(i,v_q,-.22) || v_q.z > -.22 && !(LEAF > 0 && n.z < .2)) {
        // Its own lamps over the board, by night.
        if (!copy) s.emit += s.c*texture(tLight,vec3(v_lm,rooms[i].a.z*2.)).rgb*rooms[i].o.w*max(F.hour.z,.12);
        oColour = finish(light(s,rel,flat_n),rel);
        return;
    }
#endif
    vec3 given = vec3(-1.);
    if (!copy) {
        given = texture(tLight,vec3(v_lm,rooms[i].a.z*2.)).rgb*rooms[i].o.w+texture(tLight,vec3(v_lm,rooms[i].a.z*2.+1.)).rgb*room_sky(i);
        // Where the picture's grain turns away from the wall, the air knows from where the light comes.
        vec3 a = room_way(i,wn);
        if (dot(a,n) < .9995) {
            float l0 = dot(room_air(i,v_q,n),vec3(.33)), l1 = dot(room_air(i,v_q,a),vec3(.33));
            given *= clamp((l1+.002)/(l0+.002),.4,1.9);
        }
    }
    oColour = finish(indoors(i,v_q,s,rel,given),rel);
}
)GLSL";
// Glass: what it mirrors is laid over what is behind it. v_uv in metres on a pane; bottles have none.
const char* const kClear = R"GLSL(
void main() {
    int i = uRoom;
    vec3 rel = v_rel, n = normalize(v_n), v = normalize(rel);
    if (dot(n,room_way(i,v)) > 0.) n = -n;
    bool pane = v_kind == 6u && v_lm.x > .99999 && v_seed == 0xFFFFFFFFu;
    vec3 wn = to_world(n);
    vec3 add = vec3(0.);
    float a = 0.;
    if (pane) {
        // A pane that stands free in the room, a counter's or a fish tank's, has no street on either side: it mirrors the room, stays dry and hangs straight.
        vec3 lo_ = v_q-rooms[i].lo.xyz, hi_ = rooms[i].hi.xyz-v_q;
        bool free_ = rooms[i].more.w <= 0. && !past_cut(i,v_q,-.4) && min(min(lo_.x,hi_.x),min(min(lo_.z,hi_.z),hi_.y)) > .45;
        // Old panes hang each a little askew; dust in their corners.
        vec2 cell_ = floor(v_uv/vec2(.155,.20));
        vec2 w = vec2(rnd(uint(cell_.x+7.)*31u+uint(cell_.y+9.)*77u),rnd(uint(cell_.x+3.)*91u+uint(cell_.y+5.)*13u))-.5;
        wn = free_ ? to_world(n) : normalize(to_world(n+vec3(w*.05,0.)));
        vec3 r = reflect(v,wn);
        float f = .045+.955*pow(1.-clamp(dot(-v,wn),0.,1.),5.);
        bool outside_ = free_ ? false : rooms[i].more.w > 0. ? dot(n.xz,v_q.xz-vec2(0.,.5*(rooms[i].lo.z+rooms[i].hi.z))) > 0. : past_cut(i,v_q,-.4) ? dot(n.xz,rooms[i].cut.xy) > 0. : n.z > 0.;
        if (outside_) {
            float open_ = openness(F.cam.xyz+rel+to_world(vec3(0.,0.,1.))*1700.);
            add = street(r,open_)*f;
            float sun = pow(max(dot(r,F.sun.xyz),0.),1500.)*F.sun.w*(1.-grey());
            if (sun > .01) add += vec3(1.,.9,.72)*sun*2.*sunlight(rel,wn);
        } else add = room_shine(i,v_q,room_way(i,r),.05)*f;
        a = f*.85;
        float dust = noise(v_uv*9.)*noise(v_uv*2.3+4.);
        vec3 on = outside_ ? vec3(.10,.10,.095)*(1.-.93*F.hour.x)+vec3(.05,.03,.012)*F.hour.z : room_air(i,v_q,vec3(0.,0.,-1.))*.35;
        // Breath and frying fog the panes from inside, thickest below; drops run down through it.
        float mist = rooms[i].a.w;
        float cloud = mist*smoothstep(1.5,.1,v_uv.y+.5*noise(v_uv*3.))*(.65+.35*noise(v_uv*7.));
        if (mist > .02) {
            float x = v_uv.x*19., k = floor(x), run = fract(rnd(uint(k)*733u+5u)+F.cam.w*.012*(.4+rnd(uint(k)*97u)));
            float track = smoothstep(.16,.05,abs(fract(x)-.5+.2*sin(v_uv.y*23.+k)))*step(.62,rnd(uint(k)*41u+3u))*step(1.-run*1.3,1.4-v_uv.y);
            cloud *= 1.-.85*track;
        }
        float veil = clamp(.02+.10*dust+cloud*.86,0.,.95);
        add += on*veil; a = a+(1.-a)*veil;
        // Rain on the outside: beads, and beads that have had enough.
        float wet = free_ ? 0. : F.wet.x;
        if (wet > .02 && fwidth(v_uv.x) < .02) {
            for (int k=0;k<2;++k) {
                float size_ = k == 0 ? .0095 : .021, t = F.cam.w*(k == 0 ? .0 : .045);
                vec2 g = v_uv/size_; float col = floor(g.x);
                if (k == 1) g.y += t/size_*(.5+rnd(uint(col+500.)*331u))*1.3;
                vec2 id = floor(g), q = fract(g)-.5-.5*(vec2(rnd(uint(id.x+900.)*7919u^uint(id.y+90000.)*31u),rnd(uint(id.x+900.)*104729u^uint(id.y+90000.)*7u))-.5);
                float there = step(1.-(k == 0 ? .34 : .26)*wet,rnd(uint(id.x+900.)*613u^uint(id.y+90000.)*1201u+uint(k)));
                float d = length(q*vec2(1.,k == 1 ? .6 : .85));
                if (there > 0. && d < .26) {
                    float rim = smoothstep(.10,.26,d);
                    vec3 e = outside_ ? street(vec3(0.,-.4,0.)+wn*.3,.6) : mix(room_sky(i)*.55,vec3(.9,.45,.16)*F.hour.z*.25,F.hour.x);
                    // A bead shows the street upside down: dark above, the sky in its foot, a bright point.
                    float foot = smoothstep(.16,-.18,q.y), spark = smoothstep(.09,.03,length(q-vec2(-.07,.09)));
                    vec3 c = e*(.10+.62*foot)+e*spark*1.1;
                    add = mix(add,c,.62*(1.-.6*rim)); a = max(a,.50*(1.-.5*rim));
                }
            }
        }
    } else {
        vec3 r = reflect(v,wn), e = room_shine(i,v_q,room_way(i,r),.04);
        float f = .05+.95*pow(1.-clamp(dot(-v,wn),0.,1.),4.);
        add = e*f*1.5+room_air(i,v_q,n)*.012; a = f*.55+.05;
    }
    float d = length(rel), fade = exp(-d/max(F.air.x,1.));
    oColour = vec4(add*fade,a);
}
)GLSL";

struct Rec { float p[3], scale, q[4]; uint32_t tint, seed, model, room; };
static_assert(sizeof(Rec) == sizeof(rooms::Copy), "one record for both");
struct GpuRoom { float o[4], a[4], lo[4], hi[4], dims[4], more[4], cut[4]; };
struct GpuPane { float o[4], u[4], v[4]; };
struct Block { int32_t n[4]; GpuRoom room[kNear]; GpuPane pane[150]; };
static_assert(sizeof(GpuRoom) == 112 && sizeof(Block) <= 8192, "Rooms in city_rooms_light.inl");
struct Sheet { GLuint t = 0; int w = 0, h = 0; };
struct Live { int room, slot; bool inside; float far_; };

struct Stage {
    bool ok = false;
    rooms::File file;
    std::vector<rooms::House> houses;                        // by room of the file; count of cells 0: not in this city
    std::vector<int> slice;                                  // where its air lies in the volume
    GLuint vb = 0, ib = 0, records = 0, quads = 0, vao = 0, vao2 = 0, prog[3] = {}, clear_ = 0, light = 0, sheets = 0, tiles = 0, air = 0, round_ = 0, query[8] = {};
    unsigned copies = 0, frames = 0;
    std::vector<Sheet> sheet;
    std::vector<State> state;
    std::vector<Extra> extras;
    std::vector<Screen> screens;
    std::vector<Live> live;
    float dry[kNear][4][4] = {};                                       // rooms_dry()
    int drys = 0;
    bool eye_dry = false;
    std::vector<Rec> recs;
    std::vector<rooms::Vertex> corner;
    std::vector<uint8_t> open_;                              // which fronts are ours at the moment
    std::vector<float> eight;
    std::vector<std::array<float, 4>> cut;                  // a house on a corner: the way out to its other street (x z), how far that lies, 1
    double ms = 0, part[2] = {};
} st;

Maker<Gl> made(gl, "rooms");                                  // made.h: handed over first, asked for at the end, and kept
GLuint compile(GLenum kind, std::initializer_list<const char*> parts, const char* name) { return made.shader(kind, parts, name); }
GLuint link(GLuint a, GLuint b, const char* name) { return made.program({a, b}, name); }
bool functions(city::Loader load) {
    bool all = true;
#define X(R, N, A) gl.N = reinterpret_cast<decltype(gl.N)>(load("gl" #N)); all = all && gl.N;
    ROOM_GL(X) ROOM_GL1(X)
#undef X
    return all;
}
void programs() {
    using namespace city::glsl;
    const std::string out = std::string("#define VARY out\n") + vary + kVary;
    const auto in = [&](const char* more) { return std::string("#define VARY in\nlayout(location=90) uniform int uCoals;      // which paint the coals are: the city's file says\n") + more + vary + kVary; };
    // Rooms' own corners are read in the corner shader too, before surface declares them.
    const std::string a = in(""), b = in("#define FRONTS\n#define LEAF 0\n"), c = in("#define FRONTS\n#define LEAF 1\n");
    const std::string* const kinds[3] = {&a, &b, &c};
    for (int i = 0; i < 3; ++i)
        st.prog[i] = link(compile(0x8B31, {head, out.c_str(), kVs}, "corners"), compile(0x8B30, {head, kinds[i]->c_str(), surface, kFs}, "surfaces"), "surfaces");
    st.clear_ = link(compile(0x8B31, {head, out.c_str(), kVs}, "corners"), compile(0x8B30, {head, a.c_str(), surface, kClear}, "glass"), "glass");
    made.handed();
}
bool programs_there() {
    if (!made.settle({&st.prog[0], &st.prog[1], &st.prog[2], &st.clear_})) return false;
    int coals = 0;
    size_t n = 0;
    const char* names = static_cast<const char*>(city::section("MATS", n));
    for (size_t at = 0, k = 0; names && at < n; ++k) {
        if (!strcmp(names + at, "coals")) coals = int(k);
        at += strlen(names + at) + 1;
    }
    for (GLuint p : st.prog) gl.ProgramUniform1i(p, 90, coals);
    return true;
}
GLuint buffer(const void* p, size_t bytes, GLenum use) {
    GLuint b = 0;
    gl.CreateBuffers(1, &b);
    gl.NamedBufferData(b, GLintptr((std::max)(bytes, size_t(16))), nullptr, use);
    if (p && bytes) gl.NamedBufferSubData(b, 0, GLintptr(bytes), p);
    return b;
}
GLuint corners(GLuint vb, GLuint ib) {
    using rooms::Vertex;
    GLuint a = 0;
    gl.CreateVertexArrays(1, &a);
    gl.VertexArrayVertexBuffer(a, 0, vb, 0, sizeof(Vertex));
    gl.VertexArrayVertexBuffer(a, 1, st.records, 0, sizeof(Rec));
    gl.VertexArrayBindingDivisor(a, 1, 1);
    if (ib) gl.VertexArrayElementBuffer(a, ib);
    gl.VertexArrayAttribIFormat(a, 0, 3, 0x1402, offsetof(Vertex, p));
    gl.VertexArrayAttribIFormat(a, 1, 1, 0x1403, offsetof(Vertex, m));
    gl.VertexArrayAttribFormat(a, 2, 3, 0x1400, 1, offsetof(Vertex, n));
    gl.VertexArrayAttribFormat(a, 9, 1, 0x1401, 1, offsetof(Vertex, ao));
    gl.VertexArrayAttribFormat(a, 3, 4, 0x1401, 1, offsetof(Vertex, c));
    gl.VertexArrayAttribFormat(a, 4, 2, 0x140B, 0, offsetof(Vertex, uv));
    gl.VertexArrayAttribFormat(a, 5, 2, 0x1403, 1, offsetof(Vertex, lm));
    gl.VertexArrayAttribFormat(a, 6, 4, 0x1406, 0, 0);
    gl.VertexArrayAttribFormat(a, 7, 4, 0x1406, 0, 16);
    gl.VertexArrayAttribIFormat(a, 8, 4, 0x1405, 32);
    for (GLuint i = 0; i < 10; ++i) { gl.EnableVertexArrayAttrib(a, i); gl.VertexArrayAttribBinding(a, i, i > 5 && i < 9 ? 1u : 0u); }
    return a;
}
GLuint blocks(GLenum format, int side, int layers, int mips, const uint8_t* raw, size_t bytes, GLenum kind = 0x8C1A) {
    GLuint t = 0;
    gl.CreateTextures(kind, 1, &t);
    gl.TextureStorage3D(t, mips, format, side, side, (std::max)(layers, 1));
    gl.TextureParameteri(t, 0x2801, mips > 1 ? 0x2703 : 0x2601);
    gl.TextureParameteri(t, 0x2800, 0x2601);
    size_t at = 0;
    for (int m = 0; m < mips && raw; ++m) {
        const int s = (std::max)(1, side >> m), b = (s + 3) / 4;
        const size_t n = size_t(b) * b * (format == SRGB_BC1 ? 8 : 16) * size_t(layers);
        if (at + n > bytes) break;
        gl.CompressedTextureSubImage3D(t, m, 0, 0, 0, s, s, layers, format, GLsizei(n), raw + at);
        at += n;
    }
    return t;
}

bool there(const rooms::House& h) { return h.name[0] != 0; }
// What the city draws there itself stands back, or comes back.
void give_way(const rooms::House& h, bool on) {
    for (uint32_t c = 0; c < h.cells; ++c) city::open_cell(h.cell + c, on);
    for (uint32_t c = 0; c < h.cells2; ++c) city::open_cell(h.cell2 + c, on);
    if (h.thing >= 0) city::hide(unsigned(h.thing), on);
}
float ease(float x) { x = (std::min)(1.f, (std::max)(0.f, x)); return x * x * (3 - 2 * x); }
bool local(const rooms::House& h, const double* cam, float* q) {
    const float d[3] = {float(cam[0] - h.o[0]) / rooms::kMetre, float(cam[1] - h.o[1]) / rooms::kMetre, float(cam[2] - h.o[2]) / rooms::kMetre};
    q[0] = d[0] * h.along[0] + d[2] * h.along[1];
    q[1] = d[1];
    q[2] = d[0] * h.along[1] - d[2] * h.along[0];
    return true;
}
void quad(const Screen& c) {
    const float n[3] = {c.u[1] * c.v[2] - c.u[2] * c.v[1], c.u[2] * c.v[0] - c.u[0] * c.v[2], c.u[0] * c.v[1] - c.u[1] * c.v[0]};
    const float l = 127.f / (std::max)(1e-9f, std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]));
    static const float at[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
    for (const auto& a : at) {
        rooms::Vertex v = {};
        for (int k = 0; k < 3; ++k) { v.p[k] = int16_t((std::min)(32767L, (std::max)(-32767L, std::lround((c.o[k] + c.u[k] * a[0] + c.v[k] * a[1]) * 1000)))); v.n[k] = int8_t(std::lround(n[k] * l)); }
        v.m = 0xFF; v.ao = 255;
        v.c[0] = v.c[1] = v.c[2] = v.c[3] = 255;
        const float t[2] = {c.s0 + (c.s1 - c.s0) * a[0], c.t1 + (c.t0 - c.t1) * a[1]};
        for (int k = 0; k < 2; ++k) {                       // to half floats
            const float f = t[k];
            uint32_t bits; memcpy(&bits, &f, 4);
            const int e = int(bits >> 23 & 255) - 112;
            v.uv[k] = uint16_t((bits >> 16 & 0x8000) | (e <= 0 ? 0 : (uint32_t(e) << 10 | (bits >> 13 & 1023))));
        }
        v.lm[0] = v.lm[1] = 0xFFFF;
        st.corner.push_back(v);
    }
}

bool past_cut(int room, const float* q, float by) { const auto& c = st.cut[size_t(room)]; return c[3] > 0 && q[0] * c[0] + q[2] * c[1] > c[2] + by; }
// Which rooms count now, and what everybody's light has to know of them.
void survey(const city::View& v) {
    double cam[3];
    double origin[3];
    city::lend(origin);
    cam[0] = v.rows[3] - origin[0]; cam[1] = origin[1] - v.rows[7]; cam[2] = v.rows[11] - origin[2];
    const float quality = v.quality >= 3 ? 1.f : v.quality == 2 ? .8f : v.quality == 1 ? .62f : .45f;
    st.live.clear();
    for (int i = 0; i < int(st.houses.size()); ++i) {
        const rooms::House& h = st.houses[size_t(i)];
        if (!there(h)) continue;
        const float dx = float(cam[0] - h.o[0]), dy = float(cam[1] - h.o[1]), dz = float(cam[2] - h.o[2]), d = std::sqrt(dx * dx + dy * dy + dz * dz);
        const bool mine = d < (52.f * quality - 3.f) * 1024.f;
        if (mine != (st.open_[size_t(i)] != 0)) {
            st.open_[size_t(i)] = mine;
            give_way(h, mine);
        }
        if (mine) st.live.push_back({i, 0, false, d});
    }
    std::sort(st.live.begin(), st.live.end(), [](const Live& a, const Live& b) { return a.far_ < b.far_; });
    if (st.live.size() > kNear) st.live.resize(kNear);
    static Block b;
    memset(&b, 0, sizeof b);
    size_t np, nw;
    const auto* plan = st.file.get<rooms::Plan>("PLAN", np);
    const auto* wind = st.file.get<rooms::Window>("WIND", nw);
    int panes = 0;
    st.drys = int(st.live.size());
    st.eye_dry = false;
    for (size_t k = 0; k < st.live.size(); ++k) {
        Live& e = st.live[k];
        e.slot = int(k);
        const auto& p = plan[e.room];
        const auto& h = st.houses[size_t(e.room)];
        const State s = size_t(e.room) < st.state.size() ? st.state[size_t(e.room)] : State();
        float q[3];
        local(h, cam, q);
        const float eight = st.eight[size_t(e.room)];       // a lodge with eight sides fills its box but for the corners
        const bool corner = eight > 0 && (std::fabs(q[0]) + std::fabs(q[2] - (p.lo[2] + p.hi[2]) * .5f)) * .70711f > eight + .3f;
        const auto& cut = st.cut[size_t(e.room)];
        e.inside = !corner && !past_cut(e.room, q, .3f) && q[2] < 0 && q[2] > p.lo[2] - .3f && std::fabs(q[0]) < p.hi[0] + .3f && q[1] > -.5f && q[1] < p.hi[1] + .5f;
        GpuRoom& g = b.room[k];
        for (int j = 0; j < 3; ++j) { g.o[j] = h.o[j]; g.lo[j] = p.lo[j]; g.hi[j] = p.hi[j]; g.dims[j] = float(p.dims[j]); }
        g.o[3] = s.lamps; g.a[0] = h.along[0]; g.a[1] = h.along[1]; g.a[2] = float(p.light); g.a[3] = s.steam;
        g.lo[3] = float(st.slice[size_t(e.room)]); g.hi[3] = .55f;
        g.dims[3] = float(panes); g.more[1] = s.day; g.more[2] = p.eye[1];
        int n = 0;
        for (uint32_t j = 0; j < p.windows[1] && panes < 150; ++j, ++panes, ++n) {
            const auto& w = wind[p.windows[0] + j];
            GpuPane& o = b.pane[panes];
            for (int c = 0; c < 3; ++c) { o.o[c] = w.o[c]; o.u[c] = w.u[c]; o.v[c] = w.v[c]; }
            o.o[3] = w.clear * (w.door >= 0 && w.door < 4 ? ease(s.leaf[w.door]) : 1.f);
            o.v[3] = w.pad;
        }
        g.more[0] = float(n);
        g.more[3] = eight;
        for (int j = 0; j < 4; ++j) g.cut[j] = cut[size_t(j)];
        const float row[4][4] = {{float(h.o[0] + origin[0]), float(origin[1] - h.o[1]), float(h.o[2] + origin[2]), h.along[0]}, {p.lo[0], p.lo[1], p.lo[2], h.along[1]},
            {p.hi[0], p.hi[1], p.hi[2], eight}, {cut[0], cut[1], cut[2], cut[3]}};
        memcpy(st.dry[k], row, sizeof row);
        st.eye_dry |= e.inside;
    }
    // Farther rooms only throw their light out when somebody can see it.
    b.n[0] = int32_t(st.live.size());
    city::air(&b, sizeof b);
}

void records() {
    st.recs.clear();
    st.corner.clear();
    size_t nl, np;
    const auto* leaf = st.file.get<rooms::Leaf>("LEAF", nl);
    const auto* plan = st.file.get<rooms::Plan>("PLAN", np);
    st.recs.push_back({{0, 0, 0}, 1, {0, 0, 0, 1}, 0xFFFFFFFF, 0xFFFFFFFF, 0, 0});            // where it was made
    for (const Live& e : st.live)
        for (uint32_t i = 0; i < 4; ++i) {
            Rec r = {{0, 0, 0}, 1, {0, 0, 0, 1}, 0xFFFFFFFF, 0xFFFFFFFF, 0, 0};
            if (i < plan[e.room].leaves[1]) {
                const auto& f = leaf[plan[e.room].leaves[0] + i];
                const float t = size_t(e.room) < st.state.size() ? st.state[size_t(e.room)].leaf[i] : 0.f;
                if (f.slide) for (int k = 0; k < 3; ++k) r.p[k] = f.axis[k] * f.swing * t;
                else {
                    const float a = f.swing * t * .5f, sn = std::sin(a), cs = std::cos(a);
                    const float q[4] = {f.axis[0] * sn, f.axis[1] * sn, f.axis[2] * sn, cs}, *o = f.pivot;
                    const float c[3] = {q[1] * o[2] - q[2] * o[1] + q[3] * o[0], q[2] * o[0] - q[0] * o[2] + q[3] * o[1], q[0] * o[1] - q[1] * o[0] + q[3] * o[2]};
                    const float w[3] = {o[0] + 2 * (q[1] * c[2] - q[2] * c[1]), o[1] + 2 * (q[2] * c[0] - q[0] * c[2]), o[2] + 2 * (q[0] * c[1] - q[1] * c[0])};
                    for (int k = 0; k < 3; ++k) r.p[k] = o[k] - w[k];
                    memcpy(r.q, q, sizeof q);
                }
            }
            st.recs.push_back(r);
        }
    for (const Extra& x : st.extras) {
        Rec r = {{x.p[0], x.p[1], x.p[2]}, x.scale, {x.q[0], x.q[1], x.q[2], x.q[3]}, x.tint, x.seed, uint32_t(x.model), uint32_t(x.room)};
        if (st.recs.size() < kLoose) st.recs.push_back(r);
    }
    gl.NamedBufferSubData(st.records, GLintptr(size_t(st.copies) * sizeof(Rec)), GLintptr(st.recs.size() * sizeof(Rec)), st.recs.data());
    for (const Screen& c : st.screens) quad(c);
    if (!st.corner.empty()) gl.NamedBufferData(st.quads, GLintptr(st.corner.size() * sizeof(rooms::Vertex)), st.corner.data(), DYNAMIC);
}
void lend_ours() {
    const GLuint t[] = {st.air, st.round_, st.light, st.sheets, st.tiles};
    for (GLuint i = 0; i < 5; ++i) { gl.BindTextureUnit(kUnits + i, t[i]); gl.BindSampler(kUnits + i, 0); }
}
struct Seen { float p[4][4]; };
bool hidden(const city::View& v, const rooms::House& h, const rooms::Plan& p, const double* cam) {
    // Corners of the room against the picture's four sides and the eye's own plane.
    int out[5] = {};
    const float up = 5.f, z1 = 2.f;
    for (int i = 0; i < 8; ++i) {
        const float x = i & 1 ? h.w * .5f + 2 : -h.w * .5f - 2, y = i & 2 ? (std::max)(up, p.h) : -1.f, z = i & 4 ? z1 : p.lo[2];
        const float l[3] = {float(h.o[0] - cam[0]) + (h.along[0] * x + h.along[1] * z) * 434.f, -(float(h.o[1] - cam[1]) + y * 434.f),
                            float(h.o[2] - cam[2]) + (h.along[1] * x - h.along[0] * z) * 434.f};
        float e[3];
        for (int k = 0; k < 3; ++k) e[k] = v.rows[4 * k] * l[0] + v.rows[4 * k + 1] * l[1] + v.rows[4 * k + 2] * l[2];
        const float a = e[0] * std::fabs(v.proj[0]), b = e[1] * std::fabs(v.proj[5]), w = -e[2];
        out[0] += a > w; out[1] += -a > w; out[2] += b > w; out[3] += -b > w; out[4] += w < 0;
    }
    for (int n : out) if (n == 8) return true;
    return false;
}
void use(GLuint p, int slot) { gl.ProgramUniform1i(p, 0, slot); gl.UseProgram(p); }

void solid(const city::View& v) {
    if (!st.ok) return;
    double origin[3];
    survey(v);
    records();
    city::lend(origin);
    lend_ours();
    const int slot = int(st.frames % 2) * 4;
    if (st.frames >= 2)
        for (int k = 0; k < 2; ++k) {
            GLint there = 0;
            gl.GetQueryObjectiv(st.query[slot + 2 * k + 1], 0x8867, &there);
            if (!there) continue;
            GLuint64 a = 0, b = 0;
            gl.GetQueryObjectui64v(st.query[slot + 2 * k], 0x8866, &a);
            gl.GetQueryObjectui64v(st.query[slot + 2 * k + 1], 0x8866, &b);
            st.part[k] = double(b - a) * 1e-6;
        }
    st.ms = st.part[0] + st.part[1];
    gl.QueryCounter(st.query[slot], 0x8E28);
    const double cam[3] = {v.rows[3] - origin[0], origin[1] - v.rows[7], v.rows[11] - origin[2]};
    size_t nd, np, nm;
    const auto* draw = st.file.get<rooms::Draw>("DRAW", nd);
    const auto* plan = st.file.get<rooms::Plan>("PLAN", np);
    const auto* model_ = st.file.get<rooms::Model>("MODL", nm);
    const auto* copy = st.file.get<rooms::Copy>("COPY", np);
    gl.Enable(CULL);
    for (const Live& e : st.live) {
        const auto& p = plan[e.room];
        const auto& h = st.houses[size_t(e.room)];
        if (hidden(v, h, p, cam)) continue;
        float q[3];
        local(h, cam, q);
        const bool see = e.inside || q[2] > -.36f || st.eight[size_t(e.room)] > 0 || past_cut(e.room, q, -.36f);      // a lodge has windows all round              // through its windows, or from within
        gl.BindVertexArray(st.vao);
        for (size_t i = 0; i < nd; ++i) {
            const auto& d = draw[i];
            if (d.room != e.room || d.what == rooms::GLASS || d.what == rooms::PANE || (d.what == rooms::ROOM && !see)) continue;
            use(st.prog[d.what == rooms::FRONT ? 1 : d.what == rooms::LEAF ? 2 : 0], e.slot);
            const GLuint rec = st.copies + (d.leaf >= 0 ? 1u + unsigned(e.slot) * 4u + unsigned(d.leaf) : 0u);
            gl.DrawElementsInstancedBaseVertexBaseInstance(TRIS, GLsizei(d.count), U32, reinterpret_cast<const void*>(size_t(d.first) * 4), 1, GLint(d.base), rec);
        }
        if (!see) continue;
        use(st.prog[0], e.slot);
        for (uint32_t a = p.copies[0], end = a + p.copies[1]; a < end;) {
            uint32_t b = a;
            while (b < end && copy[b].model == copy[a].model) ++b;
            const auto& m = model_[copy[a].model];
            if (m.count && m.r * 434.f > e.far_ * (m.near_ ? .004f : .0011f))
                gl.DrawElementsInstancedBaseVertexBaseInstance(TRIS, GLsizei(m.count), U32, reinterpret_cast<const void*>(size_t(m.first) * 4), GLsizei(b - a), GLint(m.base), a);
            a = b;
        }
        for (size_t i = 0; i < st.extras.size(); ++i) {
            const Extra& x = st.extras[i];
            if (x.room != e.room || x.model < 0 || size_t(x.model) >= nm) continue;
            const auto& m = model_[x.model];
            const GLuint rec = st.copies + 1 + unsigned(st.live.size()) * 4 + unsigned(i);
            if (m.count && rec < st.copies + kLoose)
                gl.DrawElementsInstancedBaseVertexBaseInstance(TRIS, GLsizei(m.count), U32, reinterpret_cast<const void*>(size_t(m.first) * 4), 1, GLint(m.base), rec);
        }
        if (st.corner.empty()) continue;
        gl.BindVertexArray(st.vao2);
        for (size_t i = 0; i < st.screens.size(); ++i) {
            const Screen& c = st.screens[i];
            if (c.room != e.room || c.picture < 0 || size_t(c.picture) >= st.sheet.size()) continue;
            const float u[4] = {c.glow, c.rough, c.tube ? 1.f : 0.f, 0};
            gl.ProgramUniform4fv(st.prog[0], 1, 1, u);
            gl.BindTextureUnit(kScreen, st.sheet[size_t(c.picture)].t);
            gl.BindSampler(kScreen, 0);
            gl.DrawArraysInstancedBaseInstance(TRIS, GLint(i * 6), 6, 1, st.copies);
        }
    }
    gl.QueryCounter(st.query[slot + 1], 0x8E28);
}
}

int ahead(city::Loader load) {
    if (!st.clear_) {
        if (!functions(load)) return 0;
        made.later = true;
        programs();
        made.later = false;
    }
    return made.next();
}

bool open(const wchar_t* folder, city::Loader load, std::string& why) {
    close();
    if (!functions(load)) { why = "needs OpenGL 4.5"; return false; }
    programs();                                              // the driver works on them while the rest is read
    const auto* city_ = city::file();
    if (!city_) { why = "no city"; return false; }
    if (!st.file.load((std::wstring(folder) + L"\\rooms.trr").c_str(), why)) return false;
    size_t nh = 0, np = 0, n = 0;
    const auto* h = city_->get<rooms::House>("ROOM", nh);
    const auto* plan = st.file.get<rooms::Plan>("PLAN", np);
    st.houses.assign(np, rooms::House());
    int found = 0;
    for (size_t i = 0; i < np; ++i)
        for (size_t k = 0; h && k < nh; ++k) {
            // The room was built for this house: a file from another run has other measures.
            if (strncmp(h[k].name, plan[i].name, 16) || std::fabs(h[k].w - plan[i].w) > .01f || std::fabs(h[k].d - plan[i].d) > .01f) continue;
            st.houses[i] = h[k];
            ++found;
        }
    if (!found) { why = "the city has no such rooms"; close(); return false; }
    for (size_t i = 0; i < np && size_t(found) < np; ++i) if (!st.houses[i].name[0]) log("rooms: %.16s has no house in this city.trc (rooms.trr is of another run)", plan[i].name);
    st.open_.assign(np, 0);
    st.eight.assign(np, 0.f);
    st.cut.assign(np, {});
    {
        size_t nu;
        const auto* use = st.file.get<rooms::Use>("USES", nu);
        for (size_t i = 0; use && i < np; ++i)
            for (uint32_t k = 0; k < plan[i].uses[1]; ++k) {
                const rooms::Use& u = use[plan[i].uses[0] + k];
                if (!strncmp(u.name, "eight", 16)) st.eight[i] = u.p[0];
                if (!strncmp(u.name, "cut", 16)) st.cut[i] = {u.p[0], u.p[2], u.p[1], 1.f};
            }
    }
    const auto* v = st.file.get<rooms::Vertex>("VERT", n);
    st.vb = buffer(v, n * sizeof *v, STATIC);
    const auto* ix = st.file.get<uint32_t>("INDX", n);
    st.ib = buffer(ix, n * 4, STATIC);
    const auto* c = st.file.get<rooms::Copy>("COPY", n);
    st.copies = unsigned(n);
    st.records = buffer(nullptr, (n + kLoose) * sizeof(Rec), DYNAMIC);
    if (n) gl.NamedBufferSubData(st.records, 0, GLintptr(n * sizeof(Rec)), c);
    st.quads = buffer(nullptr, 1 << 14, DYNAMIC);
    st.vao = corners(st.vb, st.ib);
    st.vao2 = corners(st.quads, 0);
    size_t bytes = 0;
    const auto* raw = st.file.get<uint8_t>("LGHT", bytes);
    st.light = blocks(BC6, int(st.file.side), int(st.file.rooms) * 2, 1, raw, bytes);
    for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(st.light, e, 0x812F);
    raw = st.file.get<uint8_t>("SHEE", bytes);
    st.sheets = blocks(SRGB_BC7, 1024, int(st.file.sheets), 8, raw, bytes);
    gl.TextureParameterf(st.sheets, 0x84FE, 8.f);
    raw = st.file.get<uint8_t>("TILE", bytes);
    st.tiles = blocks(bytes > size_t(st.file.tiles) * 300000 ? SRGB_BC7 : SRGB_BC1, 512, int(st.file.tiles), 10, raw, bytes);
    gl.TextureParameterf(st.tiles, 0x84FE, 8.f);
    // The round pictures: room by room, by lamps and by day, mip by mip, six faces each.
    raw = st.file.get<uint8_t>("CUBE", bytes);
    {
        const int side = int(st.file.cube), layers = int(st.file.rooms) * 2;
        int mips = 1;
        while (side >> mips >= 4) ++mips;
        gl.CreateTextures(0x9009, 1, &st.round_);
        gl.TextureStorage3D(st.round_, mips, BC6, side, side, layers * 6);
        gl.TextureParameteri(st.round_, 0x2801, 0x2703);
        gl.TextureParameteri(st.round_, 0x2800, 0x2601);
        gl.TextureParameteri(st.round_, 0x884F, 1);         // across the edges of the faces, whoever samples it
        gl.Enable(0x884F);
        gl.GetError();
        size_t at = 0;
        for (int l = 0; l < layers && raw; ++l)
            for (int m = 0; m < mips; ++m) {
                const int s = side >> m, b = (s + 3) / 4;
                const size_t k = size_t(b) * b * 16 * 6;
                if (at + k > bytes) break;
                gl.CompressedTextureSubImage3D(st.round_, m, 0, 0, l * 6, s, s, 6, BC6, GLsizei(k), raw + at);
                at += k;
            }
    }
    // The air: three slabs of 24 x 9 side by side, room over room.
    int deep = 0;
    st.slice.clear();
    for (size_t i = 0; i < np; ++i) { st.slice.push_back(deep); deep += int(plan[i].dims[2]); }
    const auto* a = st.file.get<float>("AIR0", n);
    std::vector<float> vol(size_t(72) * 9 * size_t((std::max)(deep, 1)) * 4, 0.f);
    for (size_t i = 0; i < np && a; ++i) {
        const auto& p = plan[i];
        for (uint32_t z = 0; z < p.dims[2]; ++z) for (uint32_t y = 0; y < p.dims[1]; ++y) for (uint32_t x = 0; x < p.dims[0]; ++x) {
            const float* const s = a + (size_t(p.air) + (size_t(z) * p.dims[1] + y) * p.dims[0] + x) * 12;
            for (int k = 0; k < 3; ++k)
                memcpy(&vol[(((size_t(st.slice[i]) + z) * 9 + y) * 72 + x + size_t(24) * k) * 4], s + 4 * k, 16);
        }
    }
    gl.CreateTextures(0x806F, 1, &st.air);
    gl.TextureStorage3D(st.air, 1, 0x881A, 72, 9, (std::max)(deep, 1));
    gl.PixelStorei(0x0CF5, 4);
    gl.TextureSubImage3D(st.air, 0, 0, 0, 0, 72, 9, (std::max)(deep, 1), 0x1908, 0x1406, vol.data());
    gl.TextureParameteri(st.air, 0x2801, 0x2601);
    for (GLenum e : {0x2802u, 0x2803u, 0x8072u}) gl.TextureParameteri(st.air, e, 0x812F);
    if (!programs_there()) { why = "shaders"; close(); return false; }
    gl.GenQueries(8, st.query);
    lend_ours();                                             // the city's own shaders ask for the air, too
    city::among = &solid;
    shed(st.file.raw, 32, st.file.count, {"VERT", "INDX", "LGHT", "SHEE", "TILE", "CUBE"});        // the card has them
    st.ok = true;
    log("rooms: %d of %zu open, %u things", found, np, st.copies);
    return true;
}
int dry(float (*rows)[4], int most, bool* eye) {
    const int n = st.ok ? (std::min)(most, st.drys) : 0;
    memcpy(rows, st.dry, size_t(n) * sizeof st.dry[0]);
    if (eye) *eye = n > 0 && st.eye_dry;
    return n;
}
void close() {
    if (city::among == &solid) city::among = nullptr;
    if (st.ok) for (size_t i = 0; i < st.open_.size(); ++i) if (st.open_[i]) give_way(st.houses[i], false);
    if (gl.DeleteBuffers) {
        const uint8_t none[16] = {};
        if (st.ok) city::air(none, sizeof none);
        const GLuint b[] = {st.vb, st.ib, st.records, st.quads}, t[] = {st.light, st.sheets, st.tiles, st.air, st.round_}, a[] = {st.vao, st.vao2};
        gl.DeleteBuffers(4, b);
        gl.DeleteTextures(5, t);
        gl.DeleteVertexArrays(2, a);
        for (Sheet& s : st.sheet) gl.DeleteTextures(1, &s.t);
        if (st.query[0]) gl.DeleteQueries(8, st.query);
    }
    made.handed();
    st = Stage();
}
const rooms::File* file() { return st.ok ? &st.file : nullptr; }
bool drawn(int room) { return st.ok && room >= 0 && size_t(room) < st.open_.size() && st.open_[size_t(room)]; }
const rooms::House* house(int room) { return st.ok && room >= 0 && size_t(room) < st.houses.size() && there(st.houses[size_t(room)]) ? &st.houses[size_t(room)] : nullptr; }
int model(const char* name) {
    size_t n = 0;
    const auto* m = st.ok ? st.file.get<rooms::Model>("MODL", n) : nullptr;
    for (size_t i = 0; i < n; ++i) if (!strncmp(m[i].name, name, 16)) return int(i);
    return -1;
}
int picture(int w, int h) {
    if (!st.ok) return -1;
    st.sheet.emplace_back();                 // (its place first: what is on the card must be in the list, or nobody takes it down)
    Sheet& s = st.sheet.back();
    s.w = w; s.h = h;
    int levels = 1;
    while ((std::max)(w, h) >> levels) ++levels;
    gl.CreateTextures(0x0DE1, 1, &s.t);
    gl.TextureStorage2D(s.t, levels, 0x8C43 /* sRGB */, w, h);
    gl.TextureParameteri(s.t, 0x2801, 0x2703);
    gl.TextureParameteri(s.t, 0x2800, 0x2601);
    gl.TextureParameterf(s.t, 0x84FE, 8.f);
    return int(st.sheet.size()) - 1;
}
void repaint(int id, const uint32_t* rgba) {
    if (!st.ok || id < 0 || size_t(id) >= st.sheet.size() || !rgba) return;
    const Sheet& s = st.sheet[size_t(id)];
    gl.PixelStorei(0x0CF5, 4);
    gl.TextureSubImage2D(s.t, 0, 0, 0, s.w, s.h, 0x1908, 0x1401, rgba);
    gl.GenerateTextureMipmap(s.t);
}
void set(const std::vector<State>& r, const std::vector<Extra>& x, const std::vector<Screen>& c) { st.state = r; st.extras = x; st.screens = c; }

void glass(const city::View& v) {
    if (!st.ok || st.live.empty()) return;
    GLint program, vao, func, mask, mix[4];
    gl.GetIntegerv(0x8B8D, &program); gl.GetIntegerv(0x85B5, &vao); gl.GetIntegerv(0x0B74, &func); gl.GetIntegerv(0x0B72, &mask);
    for (int i = 0; i < 4; ++i) gl.GetIntegerv(GLenum(i < 2 ? 0x80C9 - i : 0x80CD - i), &mix[i]);
    const GLboolean blend = gl.IsEnabled(BLEND), cull = gl.IsEnabled(CULL), depth = gl.IsEnabled(DEPTH), scissor = gl.IsEnabled(0x0C11);
    double origin[3];
    city::lend(origin);
    lend_ours();
    const int slot = int(st.frames % 2) * 4;
    gl.QueryCounter(st.query[slot + 2], 0x8E28);
    ++st.frames;
    gl.Enable(DEPTH); gl.DepthFunc(0x0203); gl.DepthMask(0); gl.Enable(BLEND); gl.Disable(CULL); gl.Disable(0x0C11);
    gl.BlendFuncSeparate(1, 0x0303, 0, 1);
    gl.BindVertexArray(st.vao);
    const double cam[3] = {v.rows[3] - origin[0], origin[1] - v.rows[7], v.rows[11] - origin[2]};
    size_t nd, np, nm, nc;
    const auto* draw = st.file.get<rooms::Draw>("DRAW", nd);
    const auto* plan = st.file.get<rooms::Plan>("PLAN", np);
    const auto* model_ = st.file.get<rooms::Model>("MODL", nm);
    const auto* copy = st.file.get<rooms::Copy>("COPY", nc);
    for (size_t k = st.live.size(); k-- > 0;) {              // the far ones first
        const Live& e = st.live[k];
        const auto& p = plan[e.room];
        const auto& h = st.houses[size_t(e.room)];
        if (hidden(v, h, p, cam)) continue;
        float q[3];
        local(h, cam, q);
        if (!e.inside && q[2] < -.36f && st.eight[size_t(e.room)] <= 0 && !past_cut(e.room, q, -.36f)) continue;
        use(st.clear_, e.slot);
        const auto panes = [&] {
            for (size_t i = 0; i < nd; ++i) {
                const auto& d = draw[i];
                if (d.room != e.room || (d.what != rooms::GLASS && d.what != rooms::PANE)) continue;
                const GLuint rec = st.copies + (d.leaf >= 0 ? 1u + unsigned(e.slot) * 4u + unsigned(d.leaf) : 0u);
                gl.DrawElementsInstancedBaseVertexBaseInstance(TRIS, GLsizei(d.count), U32, reinterpret_cast<const void*>(size_t(d.first) * 4), 1, GLint(d.base), rec);
            }
        };
        if (e.inside) panes();                               // the windows lie behind what stands on the tables
        if (e.far_ < 16 * 1024.f) {
            gl.Enable(CULL);
            for (uint32_t a = p.copies[0], end = a + p.copies[1]; a < end;) {
                uint32_t b = a;
                while (b < end && copy[b].model == copy[a].model) ++b;
                const auto& m = model_[copy[a].model];
                if (m.nclear)
                    gl.DrawElementsInstancedBaseVertexBaseInstance(TRIS, GLsizei(m.nclear), U32, reinterpret_cast<const void*>(size_t(m.clear) * 4), GLsizei(b - a), GLint(m.clear_base), a);
                a = b;
            }
            for (size_t i = 0; i < st.extras.size(); ++i) {
                const Extra& x = st.extras[i];
                if (x.room != e.room || x.model < 0 || size_t(x.model) >= nm || !model_[x.model].nclear) continue;
                const auto& m = model_[x.model];
                const GLuint rec = st.copies + 1 + unsigned(st.live.size()) * 4 + unsigned(i);
                if (rec < st.copies + kLoose)
                    gl.DrawElementsInstancedBaseVertexBaseInstance(TRIS, GLsizei(m.nclear), U32, reinterpret_cast<const void*>(size_t(m.clear) * 4), 1, GLint(m.clear_base), rec);
            }
            gl.Disable(CULL);
        }
        if (!e.inside) panes();
    }
    gl.QueryCounter(st.query[slot + 3], 0x8E28);
    gl.UseProgram(GLuint(program)); gl.BindVertexArray(GLuint(vao)); gl.DepthFunc(GLenum(func)); gl.DepthMask(GLboolean(mask));
    gl.BlendFuncSeparate(GLenum(mix[0]), GLenum(mix[1]), GLenum(mix[2]), GLenum(mix[3]));
    if (!blend) gl.Disable(BLEND);
    if (cull) gl.Enable(CULL);
    if (!depth) gl.Disable(DEPTH);
    if (scissor) gl.Enable(0x0C11);
}
double milliseconds() { return st.ms; }
} }
