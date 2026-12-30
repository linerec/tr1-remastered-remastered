// See city_rooms_gl.h.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "city_rooms_gl.h"
#include "city_deep_picture.h"
#ifdef WITH_BEASTS
#include "beasts_pose.h"
#endif
#include "made.h"
#include "haul.h"
#include "shed.h"
#include "city_data.h"
#include "city_shaders.h"
#include <windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <future>
#include <memory>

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
layout(location=1) uniform vec4 uScreen;       // glow, polish, tube; 1: what stands fast in a room below, also where it goes on into the tunnel; 2, 3: a train's car, a leaf of its doors
)GLSL"
#include "city_shore_drop.inl"
;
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
)GLSL"
#include "city_shore_vertex.inl"
R"GLSL(
    if (r.cut.w==0. && r.cut.x>0. && r.cut.y!=0.) {
        // The long pendant rods are part of the vault mesh. Only the
        // lower ferrules move, by the same amount as their lanterns.
        bool street=abs(r.hi.x-32.)<1. && abs(r.lo.z+15.)<1.;
        bool square=abs(r.lo.z+34.)<1. && abs(r.hi.y-16.)<1.;
        bool shortRow=abs(p.z+10.366)<.05 || abs(p.z+6.736)<.05;
        bool longRow=abs(abs(p.z+17.35)-7.515)<.06;
        float end=street ? (p.z< -9. ? 3.997 : 4.063) : 4.756;
        bool joint=abs(p.y-end)<.036 && ((street && shortRow) || (square && longRow));
        bool lantern=uScreen.w>1.05 && uScreen.w<1.45;
        if (lantern || (joint && bW.y==0xFFFFFFFFu)) {
            float root=lantern ? bP.x : p.x;
            float drop=lantern ? max(0.,(uScreen.w<1.15 ? .36 : .49)*bP.w+bP.y-p.y) : 0.;
            float extra=street && (lantern || shortRow) ? 1.4 : square && abs(abs((lantern ? bP.z : p.z)+17.35)-7.515)<.06 ? 2.2 : 0.;
            p.x+=(drop+extra)*r.cut.y*(.019+.012*sin(3.5*F.cam.w+.54*root));
        }
    }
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
layout(location=80) uniform vec4 uWater[6];
)GLSL"
#include "city_rooms_service.inl"
#include "city_rooms_flood.inl"
R"GLSL(
// Light a moving surface gathers into a net of bright threads.
float bath_net(vec2 p, float t) {
    p += .35*vec2(noise(p*.9+t*.21),noise(p.yx*.8-t*.17));
    float a = abs(noise(p*1.9+vec2(t*.23,-t*.11))-.5), b = abs(noise(p*2.3+vec2(-t*.17,t*.19)+7.)-.5);
    return pow(1.-min(1.,2.6*min(a,b)+.55*max(a,b)),6.);
}
// The old bath is lit from under its water: its floor glows, and the net of threads trembles on all that stands over it.
vec3 bathed(int i, vec3 q, vec3 n) {
    q.z += 20.35; // the basin and the stair are measured from the hall's centre
    float level = q.z > -.18 ? rooms[i].cut.x : rooms[i].cut.y, over = q.y-level;
    vec2 off = max(max(vec2(-1.1,-10.1)-q.xz,q.xz-vec2(9.1,11.6)),0.);
    float away = length(off);
    if (level < 1.) return vec3(0.);
    if (over < 0.) return away > 2.1 ? vec3(0.) : vec3(.42,2.05,1.88)*(.55+1.9*bath_net(q.xz,F.cam.w))*exp(over*.30);
    vec2 p = abs(n.y) > .5 ? q.xz : vec2(abs(n.x) > abs(n.z) ? q.z : q.x,q.y);
    float to = max(0.,dot(n,normalize(vec3(4.-q.x,(level-q.y)*1.4,-2.-q.z))));
    return vec3(.15,.80,.74)*(.16+3.4*bath_net(p*.62,F.cam.w*.8))*(.15+.85*to)*exp(-away*.13-over*.045)*1.15;
}
void main() {
    int i = uRoom;
    vec3 rel = v_rel, n = normalize(v_n), tint = rgb8(v_tint);
    uint m = v_mat & 0xFFu, how = v_mat;
    bool copy = v_lm.x > .99999 && v_lm.y > .99999;                  // no light of its own: the air's
    Surf s = Surf(vec3(.5),n,.8,0.,v_ao,0.,vec3(0.),0.);
    bool lit_ = (how & 0xC000u) != 0u;
    uint service = rooms[i].more.w<0. ? how & 0x3000u : 0u;
)GLSL"
#include "city_shore_pool.inl"
R"GLSL(
    if (service == 0x1000u) {
        // Whoever stands or swims under it looks out through it.
        float near_ = length(rel)/780.;
        if (near_<1. && fract(52.9829*fract(dot(floor(gl_FragCoord.xy),vec2(.06711,.00584))))>near_*near_*.94+.06) discard;
        // The sheet of falling water ends at the moving surface. Leave
        // only a short, broken plume of bubbles below the impact.
        float below = 0.;
        for (int k=0;k<int(-rooms[i].cut.w);++k) {
            Opening w = opening[int(rooms[i].cut.z)+k];
            vec2 p = v_q.xz-w.o.xz;
            vec2 uv = vec2(dot(p,w.u.xz)/dot(w.u.xz,w.u.xz),dot(p,w.v.xz)/dot(w.v.xz,w.v.xz));
            if (all(greaterThanEqual(uv,vec2(0.))) && all(lessThanEqual(uv,vec2(1.))))
                below = max(below,w.o.y-v_q.y);
        }
        if (below>.04+.72*noise(v_uv*vec2(31.,105.)-F.cam.w*1.7)) discard;
        vec3 drops = service_fall(v_uv,F.cam.w)*exp(-below*3.);
        oColour = finish(immersed(i,v_q,service_air(i,drops,v_q,rel)),rel);
        return;
    }
    if (how == 0xFEu) {
        vec2 p = v_q.xz;
        float t = F.cam.w, foam = 0.;
        vec2 wave = vec2(noise(p*3.1+vec2(.35,-.24)*t),noise(p.yx*4.7+vec2(-.3,.2)*t))-.5;
        wave += .45*(vec2(noise(p*15.+t*.44),noise(p.yx*13.-t*.57))-.5);
        for (int j=0;j<6;++j) {
            vec4 a = uWater[j];
            if (a.w == 0.) continue;
            vec2 off = p-a.xy;
            float d = length(off);
            if (j<2) {
                float r = d-1.15*a.z+dot(wave,vec2(.045,.027));
                float ring = a.w*exp(-r*r*28.)*max(0.,1.-a.z);
                wave += 1.6*off/max(.01,d)*sin(46.*r)*ring;
                if (uFlood==0) foam += .25*ring*smoothstep(.5,1.,cos(46.*r));
            } else {
                float spray = noise(p*8.-wave-t*.53);
                foam += smoothstep(.05,.65,1.-d*.62+.42*(spray-.5))*(.2+spray);
                wave += off*sin(19.*d-7.*t)*exp(-1.1*d);
                if (rooms[i].more.w==-2.) {
                    float ring = d-.43*spray+.22*wave.x;
                    foam += (.27+.38*spray)*exp(-3.7*(ring-1.28)*(ring-1.28))*(.68+.32*sin(ring*22.-t*5.));
                }
            }
        }
        if (foam>.01) wave+=rainRings(p,t,min(1.,foam))*11.;
        if (uFlood!=0) { oColour=flood(i,v_q,rel,wave,foam,t); return; }
        vec3 up = normalize(vec3(.18*wave.x,1.,.18*wave.y));
        vec3 eye = room_way(i,normalize(-rel));
        if (eye.y<0.) {
            // Look up through the waves. At grazing incidence the roof of
            // the water reflects the room below it.
            float mirror = 1.-smoothstep(.58,.76,dot(-eye,up));
            vec3 glint = room_knee(room_shine(i,v_q,reflect(-eye,up),.14));
            vec3 c = mix(vec3(.044,.20,.21),glint,mirror*.67);
            float alpha = .18+.60*mirror;
            oColour = finish(immersed(i,v_q,c),rel);
            oColour = vec4(oColour.rgb*alpha,alpha);
            return;
        }
        vec3 reflected = room_knee(room_shine(i,v_q,reflect(-eye,up),.065));
        float f = .05+.62*pow(1.-clamp(dot(up,eye),0.,1.),4.);
        vec4 seen = glimpsed(rel,vec3(0.,1.,0.),room_out(i,reflect(-eye,up)),.09);          // the lamps and arches over it, broken by the waves
        reflected = mix(reflected,seen.rgb,seen.a);
        vec3 light_ = room_air(i,v_q,up);
        bool bath = rooms_n.w == i+1;
        float thick = 1.-exp(-(bath ? .30 : 2.2)/max(.22,eye.y));       // of what lies under it so much is hidden
        vec3 body = bath ? vec3(.030,.270,.255)*(.60+.9*bath_net(p,t)) : (.025+room_knee(light_))*vec3(.013,.036,.038);
        vec3 water = body*thick*(1.-f)+reflected*f;
        vec3 sprayLight = (room_knee(light_)+.065)*vec3(.44,.65,.68);
        float whole = max(1.-(1.-f)*(1.-thick),min(.94,foam));
        vec3 foamy = mix(water/max(.05,1.-(1.-f)*(1.-thick)),sprayLight,min(.94,foam));
        oColour = finish(service_air(i,foamy,v_q,rel),rel);
        oColour = vec4(oColour.rgb*whole,whole);
        return;
    }
    if (m == 0xFFu && (how & 0x300u) == 0u) {                        // a screen, a reel, a page
        vec2 q = v_uv;
        if (uScreen.z > .5) {
            vec2 c = q*2.-1.;
            q = (c+c*dot(c,c)*.02)*.5+.5;
        }
        vec4 pixel = texture(tScreen,q);
        if (uScreen.z < -.5 && pixel.a < .26) discard;
        vec3 t = pixel.rgb;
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
    if (rooms[i].more.w==-1. && s.c.r>s.c.g*2. && !lit_) {
        s.c = mix(s.c,vec3(dot(s.c,vec3(.26,.57,.17))),.37)*.66;
        s.rough = max(.71,s.rough);
    }
    if (service==0x2000u) {
        float damp = 1.-smoothstep(.1,3.8,v_q.y-rooms[i].lo.y-1.6*noise(v_q.xz*.6));
        float soot = smoothstep(rooms[i].hi.y-7.,rooms[i].hi.y+1.,v_q.y+1.8*noise(v_q.xz));
        float runs = smoothstep(.7,.95,noise(v_q.xz*6.+v_q.y*.042));
        s.c *= (1.-.34*soot)*mix(vec3(1.),vec3(.54,.71,.63),damp);
        s.c += vec3(.024,.022,.019)*runs;
        s.rough = .88-.34*damp;
    }
    if (service == 0x3000u) {
        float wet = noise(v_q.xz*.63)+.21*noise(v_q.xz*3.)+.034*noise(v_q.xz*12.);
        float pool = smoothstep(.94,1.,wet);
        s.rough = mix(.82,.043,pool);
        s.c *= 1.-pool*.63;
        if (rooms[i].more.w==-1. && pool>0. && n.y>.99) {
            vec3 eye = room_way(i,rel);
            vec3 ray = v_q+eye*vec3(1.,-1.,1.)*3.16/max(.01,-eye.y);
            float z = ray.z+24.35;
            float x = clamp(round((ray.x*sign(z)-4.)/16.)*16.+4.,-28.,20.);
            vec2 off = vec2(ray.x-x*sign(z),abs(z)-10.21);
            off = off*vec2(1.3,.57)+noise(v_q.xz*17.)*.21-.105;
            s.emit += pool*vec3(1.9,.91,.27)*exp(-dot(off,off)*1.8);
        }
    }
    if (lit_) {
        float up = (how & 0x8000u) != 0u ? (.18+.82*rooms[i].o.w) : rooms[i].o.w;
        vec3 e = s.c*v_ao*8.*up;
        if (m == uint(uCoals)) {
            float q = noise(v_tex.xy*.06+v_tex.zz*.05+F.cam.w*vec2(.05,.16)), w = .72+.4*noise(vec2(F.cam.w*3.1,v_tex.x*.01));
            e = mix(vec3(.55,.045,.004),vec3(2.1,.95,.26),q*q)*w*up;
        }
        s.emit = e; s.c *= .35; s.ao = 1.; s.rough = .5;
    }
    vec3 flat_n = to_world(n), wn = normalize(to_world(s.n));
    s.n = wn;
    float much = shut(i)*(rooms[i].more.w < 0. ? .4 : 1.);           // their brick is painted old already
    if (much > 0.) {
        if (!lit_) unswept(i,v_q,n,(how & 0x100u) != 0u ? much*.55 : much,s);
        else {                                                    // old glass, weak bulbs: white light down here is the light of a lamp
            float pale = min(s.emit.r,min(s.emit.g,s.emit.b))/max(max(s.emit.r,max(s.emit.g,s.emit.b)),.001);
            s.emit *= mix(vec3(1.),vec3(.62,.43,.23),much*pale*pale);
        }
    }
    if (rooms_n.y > 0 && !copy && !lit_ && n.y > .9 && rooms[i].more.w >= 0.) {
        if (much > 0.) {                                          // water has come through for thirty years: it stands in the hollows of the floor
            float hollow = .64*noise(v_q.xz*.43+7.)+.36*noise(v_q.xz*1.37), film = much*smoothstep(.40,.56,hollow), pool = much*smoothstep(.56,.62,hollow);
            s.c *= 1.-.20*film-.24*pool;
            s.rough = mix(mix(s.rough,.30,film),.05,pool);
            s.n = normalize(mix(s.n,flat_n,.92*pool));
        } else if ((how & 0x200u) != 0u) s.rough = min(s.rough,.36+.10*noise(v_q.xz*.7));       // swept and polished by soles
    }
    if (rooms_n.w == i+1 && !lit_) s.emit += s.c*bathed(i,v_q,room_way(i,s.n));
)GLSL"
R"GLSL(
    if (station(i) > 0. && (how & 0x2000u) != 0u) {
        // Worn bronze picks up the lanterns and a narrow strip of sky.
        vec3 r = reflect(normalize(room_way(i,rel)),n);
        float rub = smoothstep(.18,.35,tint.r);
        s.rough = mix(.32,.14,rub);
        s.metal = .54;
        vec3 sky = station(i) == 1. ? vec3(0.,29.,-26.35)-v_q : vec3(0.,.48,.82);
        float glint = pow(max(0.,dot(r,normalize(sky))),8.);
        s.emit += tint*(vec3(.19,.165,.13)+room_sky(i)*(.31+.98*rub+glint*(2.1+5.*rub)));
    }
    if (station(i) > 0. && (how & 0x200u) != 0u) {
        bool sea = station(i) == 2.;
        if (n.y > .98 && v_q.y < 25.) {
            float edge = sea ? min(abs(v_q.z+10.),abs(v_q.z+22.)) : abs(length(v_q.xz+vec2(0.,26.35))-11.);
            float path = smoothstep(.35,2.6,edge);
            s.c *= .92+.21*path;
            if (!sea && v_q.y>.02) {
                float rim = 1.-smoothstep(6.2,6.36,length(v_q.xz+vec2(0.,26.35)));
                s.emit += s.c*room_sky(i)*(.64+1.9*rim);
            }
            s.rough = .5-.25*path;
            vec2 tilt = vec2(noise(v_q.xz*8.),noise(v_q.zx*12.))-.5;
            s.n = to_world(normalize(n+vec3(tilt.x,0.,tilt.y)*.017));
            // The tiny pendants are easily lost between screen reflection samples.
            // Project their virtual images on the paving with a longer lobe along the view.
            if (v_q.y < .02 && (sea || abs(v_q.z+26.35)>11.8)) {
                vec3 ray = room_way(i,normalize(rel));
                float run = (sea ? 3.73 : 3.62)/max(.06,-ray.y);
                vec2 p = v_q.xz+ray.xz*run;
                vec2 spacing = sea ? vec2(8.,4.) : vec2(6.,1.);
                float lampZ = sea ? (v_q.z > -21. ? -15.81 : -26.) : -26.35+sign(v_q.z+26.35)*16.;
                vec2 off = vec2(mod(p.x-spacing.y+.5*spacing.x,spacing.x)-spacing.x*.5,p.y-lampZ);
                vec2 axis = normalize(ray.xz+vec2(.00001));
                vec2 d = vec2(dot(off,axis)*.28,dot(off,vec2(-axis.y,axis.x)))/(.19+.029*run);
                float lit = exp(-dot(d,d))*(1.-smoothstep(28.,35.,abs(p.x)));
                s.emit += vec3(.92,.59,.3)*lit*(.53+tilt.x*.7)*rooms[i].o.w;
            }
        } else {
            vec2 cell = v_uv*vec2(6.,12.);
            cell.x += mod(floor(cell.y),2.)*.5;
            vec2 tilt = vec2(noise(floor(cell)*3.4),noise(floor(cell.yx)*2.3))-.5;
            vec2 lip = fract(cell)-.5;
            tilt += lip*smoothstep(vec2(.44),vec2(.49),abs(lip))*2.;
            vec3 bump = abs(n.y)>.6 ? vec3(tilt.x,0.,tilt.y) : vec3(n.z*tilt.x,tilt.y,-n.x*tilt.x);
            s.n = to_world(normalize(n+.097*bump));
            float course = sea ? v_q.y-4.5 : mod(v_q.y,8.)-7.8;
            s.c *= 1.-.44*exp(-abs(course)*2.6);
            // Where smoke collects over the pendants and at the spring of the vault.
            float x = mod(v_q.x,8.)-4., z = v_q.z+14.19;
            float soot = sea ? exp(-.44*(x*x+z*z))*smoothstep(7.,9.,v_q.y) :
                exp(-.67*pow(abs(mod(v_q.y,8.)-4.35),2.))*smoothstep(9.5,11.,length(v_q.xz+vec2(0.,26.35)));
            s.c *= 1.-.31*soot;
            s.rough = .18+.085*noise(floor(cell)*4.);
        }
    }
    if (station(i) == 1. && (how & 0x1000u) != 0u) {
        // Light transmitted through the dirty panes of the lantern.
        float sky = smoothstep(0.,.45,room_sky(i).r);
        s.emit += s.c*sky*vec3(1.65,1.5,1.32);
    }
    // Seafront: the moving image of the sea surface reaches both the paving and the vault.
    if ((how & 0x1000u) != 0u && station(i) == 2.)
        s.emit += s.c*room_sky(i)*vec3(4.68,4.24,2.75)*bath_net(v_q.xz*1.36+v_q.y*vec2(.47,.78),F.cam.w*.78)
                *exp(-.22*max(0.,-v_q.z-10.))*(.44+.56*smoothstep(.12,1.3,abs(mod(v_q.x+4.,8.)-4.)));
#ifdef FRONTS
    bool past = abs(v_q.x) > rooms[i].hi.x+.15 || v_q.z < rooms[i].lo.z-.15 || v_q.y > rooms[i].hi.y+.35
        || rooms[i].more.w > 0. && (abs(v_q.x)+abs(v_q.z-.5*(rooms[i].lo.z+rooms[i].hi.z)))*.70711 > rooms[i].more.w+.15;     // sides, back and roof of a house that is all ours
    if (past || past_cut(i,v_q,-.22) || v_q.z > -.22 && !(LEAF > 0 && n.z < .2)) {
        if (lit_) {
            // Exterior signs, lightboxes and lanterns: off in daylight, off when closed, soft-kneed so lightboxes stay sharp.
            float open_s = smoothstep(.08,.35,rooms[i].o.w);
            float night_s = smoothstep(.05,.40,max(display_light(),F.bank.w));
            vec3 e = s.c*v_ao*2.8*open_s*night_s;
            s.emit = e/(1.+e*.35)*1.45;
        }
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
    if (copy && uScreen.w > 1.5 && rooms_n.z > 0) {
        // A car carries its own lamps with it, in the station and in the tunnel: inside it is lit as kd_ride is.
        int c = rooms_n.z-1;
        vec3 o = v_own/RM, m = normalize(v_on), p = vec3(o.x,o.y-.06,o.z-1.73), look = room_way(i,wn);
        float side = o.z < 0. ? -1. : 1.;
        bool in_ = abs(o.x) < 7.68 && o.y > .03 && !(o.y > 2. && m.y > .5) && !(abs(o.z) > 1.17 && m.z*side > .4) && abs(o.z) < 1.4;
        if (uScreen.w > 2.5) { in_ = m.z < -.3; p = vec3(4.1,o.y-.06,-1.73-1.24*sign(look.z)); }
        if (in_) {
            oColour = finish(indoors(c,p,s,rel,vec3(-1.)),rel);
            return;
        }
    }
    if (copy && uScreen.w > .5 && uScreen.w < 1.5) {
        // The running tunnel past the end of a platform: the station's light dies away, then one lamp a piece on its wall (kd_t_tunnel).
        float d = distance(v_q,clamp(v_q,rooms[i].lo.xyz,rooms[i].hi.xyz));
        if (d > .3) {
            vec3 to = vec3(0.,1.97,-1.6)-v_own/RM;
            float far2 = dot(to,to), face = max(0.,dot(normalize(v_on),to)/sqrt(far2+.01));
            given = room_air(i,v_q,room_way(i,wn))*exp(-(d-.3)/6.5)+vec3(.95,.78,.52)*(.12+.88*face)/(1.+1.5*far2)*rooms[i].o.w;
            s.rough = max(s.rough,.85);
        }
    }
    vec3 colour = indoors(i,v_q,s,rel,given);
)GLSL"
#include "city_shore_finish.inl"
R"GLSL(
    if (rooms[i].a.w<0.) {
        // A low reflection of the whitewashed recesses on the coach side.
        if (copy && uScreen.w>1.5)
            colour += (.36+.64*rooms[i].o.w)*(.14*s.c+vec3(.006,.008,.011));
        if (rooms[i].a.w==-5. && v_q.z > -7.1 && v_q.z < -1.1 && abs(v_q.x)<3.85) {
            vec2 shaft = v_q.xz-vec2(.35,-4.2)-vec2(.052,.018)*v_q.y;
            float beam = exp(-dot(shaft,shaft)*.32);
            float bars = smoothstep(.12,.31,abs(sin(shaft.x*8.06)));
            colour += room_sky(i)*beam*(vec3(.052,.068,.082)+s.c*max(n.y,0.)*bars*1.7);
        }
    }
    if (station(i) == 2. && v_q.z > -9.95) {
        // Under the pier the columns and the animals catch light across their backs.
        float crest = bath_net(v_q.xz*.88+v_q.y*vec2(.28,.17),F.cam.w*.56);
        float top = smoothstep(-.37,.91,n.y);
        float sun = noise(vec2(v_q.x-.38*v_q.y,v_q.z+.19*v_q.y)*.82);
        float rays = smoothstep(.54,.88,sun);
        colour += room_sky(i)*vec3(.88,1.06,.8)*(.025+.21*rays+s.c*top*(1.38+2.83*crest));
    }
    if (station(i) == 1.) {
        // Intersect the eye-to-surface segment with a slanting cylinder of dust.
        // The projected spot in deep_ab uses the same centre and inclination.
        vec3 ray = room_way(i,rel)/RM;
        vec2 slope = vec2(.177,-.167);
        vec2 off = v_q.xz-vec2(2.56,-25.)-slope*v_q.y;
        vec2 dir = ray.xz-slope*ray.y;
        float d2 = dot(dir,dir)+.00001, t = dot(off,dir)/d2;
        vec2 mid = off-dir*t;
        float r2 = dot(mid,mid);
        if (v_q.y < .025) {
            float ribs = smoothstep(.06,.17,abs(sin(3.4*off.x)*sin(2.1*off.y)));
            colour += room_sky(i)*vec3(4.8,3.3,1.84)*s.c*exp(-dot(off,off)*.41)*ribs;
        }
        if (r2 < 4.) {
            float h = sqrt((4.-r2)/d2);
            float chord = max(0.,min(1.,t+h)-max(0.,t-h))*length(ray);
            float dust = exp(-1.03*r2)*(.57+.43*noise(mid*4.));
            colour += vec3(1.,.71,.41)*min(1.4,.124*chord)*dust*room_sky(i).r;
        }
    }
    oColour = finish(service_air(i,colour+service_glow(i,v_q,s.c,n),v_q,rel),rel);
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
        float ndv_ = clamp(dot(-v,wn),0.,1.);
        float f = .042+.88*pow(1.-ndv_,3.8);
        bool outside_ = free_ ? false : rooms[i].more.w > 0. ? dot(n.xz,v_q.xz-vec2(0.,.5*(rooms[i].lo.z+rooms[i].hi.z))) > 0. : past_cut(i,v_q,-.4) ? dot(n.xz,rooms[i].cut.xy) > 0. : n.z > 0.;
        if (outside_) {
            vec3 wp_ = F.cam.xyz+rel;
            float open_ = openness(wp_+to_world(vec3(0.,0.,1.))*1700.);
            vec3 refl_ = street(r,open_);
            if (F.field.w > 0. && !abroad(wp_) && length(rel) < 60000.) {
                vec4 ssr_ = glimpsed(rel,wn,r,.035);
                vec3 far_ = mirrored(wp_,wn,r)*mix(1.06,.85,F.hour.x);
                refl_ = mix(far_,ssr_.rgb,ssr_.a*.88);
            }
            add = refl_*f;
            float sun = pow(max(dot(r,F.sun.xyz),0.),1500.)*F.sun.w*(1.-grey());
            if (sun > .01) add += vec3(1.,.9,.72)*sun*2.*sunlight(rel,wn);
            if (burning > .05) {
                vec3 lsh_;
                lamps_at(wp_,wn,-v,.08,lsh_);
                add += lsh_*f*.38;
            }
        } else add = room_shine(i,v_q,room_way(i,r),.05)*f;
        a = f*.86;
        float dust = noise(v_uv*9.)*noise(v_uv*2.3+4.);
        // Subtle hand-height fingerprints near the glass (0.25..1.05 m above pane sill)
        float fp_near = 1.-smoothstep(1400.,3800.,length(rel));
        float fp_band = smoothstep(.18,.40,v_uv.y)*(1.-smoothstep(.88,1.15,v_uv.y));
        float fp_sm = smoothstep(.62,.88,noise(v_uv*11.+vec2(3.7,1.9))*.6+noise(v_uv*29.+5.1)*.4)*fp_band*fp_near;
        vec3 on = outside_ ? vec3(.10,.10,.095)*(1.-.93*F.hour.x)+vec3(.05,.03,.012)*F.hour.z : room_air(i,v_q,vec3(0.,0.,-1.))*.35;
        // Breath and frying fog the panes from inside, thickest below; drops run down through it.
        float mist = rooms[i].a.w;
        float cloud = mist*smoothstep(1.5,.1,v_uv.y+.5*noise(v_uv*3.))*(.65+.35*noise(v_uv*7.));
        if (mist > .02) {
            float x = v_uv.x*19., k = floor(x), run = fract(rnd(uint(k)*733u+5u)+F.cam.w*.012*(.4+rnd(uint(k)*97u)));
            float track = smoothstep(.16,.05,abs(fract(x)-.5+.2*sin(v_uv.y*23.+k)))*step(.62,rnd(uint(k)*41u+3u))*step(1.-run*1.3,1.4-v_uv.y);
            cloud *= 1.-.85*track;
        }
        float veil = clamp(.02+.10*dust+.11*fp_sm+cloud*.86,0.,.95);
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
    if (station(i) > 0.) { add *= .12; a *= .37; }
    float d = length(rel), fade = exp(-d/max(F.air.x,1.));
    oColour = vec4(add*fade,a);
}
)GLSL";

struct Rec { float p[3], scale, q[4]; uint32_t tint, seed, model, room; };
static_assert(sizeof(Rec) == sizeof(rooms::Copy), "one record for both");
struct GpuRoom { float o[4], a[4], lo[4], hi[4], dims[4], more[4], cut[4]; };
struct GpuPane { float o[4], u[4], v[4]; };
struct Block { int32_t n[4]; GpuRoom room[kNear]; GpuPane pane[150]; float lamp[2][4], arc[2][4], air[4]; };
static_assert(sizeof(GpuRoom) == 112 && sizeof(Block) <= 8192, "Rooms in city_rooms_light.inl");
struct Sheet { GLuint t = 0; int w = 0, h = 0; };
struct Live { int room, slot; bool inside; float far_; };

struct Stage {
    bool ok = false;
    rooms::File file;
    std::vector<rooms::House> houses;                        // by room of the file; count of cells 0: not in this city
    std::vector<int> slice;                                  // where its air lies in the volume
    city::deep::Platform platform;
    std::vector<float> foot;                 // half-width of a prop's contact on the deck
    GLuint draft = 0;
    GLuint records = 0, quads = 0, vao2 = 0, prog[3] = {}, clear_ = 0, dark = 0, air = 0, query[8] = {};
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
#include "city_rooms_draft.inl"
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
    // Under the town there is nothing behind the last wall: no sky, only the dark.
    st.dark = link(compile(0x8B31, {"#version 450 core\nvoid main() { gl_Position = vec4(gl_VertexID==1 ? 3. : -1.,gl_VertexID==2 ? 3. : -1.,1.,1.); }\n"}, "corners"),
                   compile(0x8B30, {"#version 450 core\nout vec4 c;\nvoid main() { c = vec4(.024,.027,.031,1.); }\n"}, "dark"), "dark");
    st.draft=link(compile(0x8B31,{head,kDraftVs},"draft"),compile(0x8B30,{kDraftFs},"draft"),"platform");
    made.handed();
}
bool programs_there() {
    if (!made.settle({&st.prog[0], &st.prog[1], &st.prog[2], &st.clear_, &st.dark, &st.draft})) return false;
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

#include "city_rooms_sets.inl"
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
        v.m = c.picture == -2 ? 0xFE : 0xFF; v.ao = 255;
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
#include "city_shore_models.h"
float car_part(const char* name) { return !strncmp(name, "kd_car", 16) ? 2.f : !strncmp(name, "kd_leaf_", 8) ? 3.f : 0.f; }
// The inside of the car nearest to the lens as a room of its own, after those that are there: its number and 1 more, or 0. The lamps are
// those of kd_ride, so nothing changes when a train comes out of the tunnel into a station.
int car_near(const double* cam, Block& b) {
    static const char* const name = "kd_ride";
    int ride = -1;
    for (size_t i = 0; i < st.houses.size() && ride < 0; ++i) if (there(st.houses[i]) && !strncmp(st.houses[i].name, name, 16)) ride = int(i);
    if (ride < 0 || st.live.size() >= kNear || size_t(ride) >= st.state.size()) return 0;
    size_t nm, np;
    const auto* m = st.file.get<rooms::Model>("MODL", nm);
    const auto& p = st.file.get<rooms::Plan>("PLAN", np)[ride];
    double least = 1e18;
    GpuRoom& g = b.room[st.live.size()];
    for (const Extra& x : st.extras) {
        if (x.model < 0 || size_t(x.model) >= nm || car_part(m[x.model].name) != 2.f) continue;
        const auto& h = st.houses[size_t(x.room)];
        const float q[3] = {x.p[0], x.p[1] + .06f, x.p[2] - p.lo[2] * .5f - p.hi[2] * .5f};             // its floor is that of the room, its middle the room's
        const double o[3] = {h.o[0] + (h.along[0] * q[0] + h.along[1] * q[2]) * 434., h.o[1] + q[1] * 434., h.o[2] + (h.along[1] * q[0] - h.along[0] * q[2]) * 434.};
        const double d = (cam[0] - o[0]) * (cam[0] - o[0]) + (cam[1] - o[1]) * (cam[1] - o[1]) + (cam[2] - o[2]) * (cam[2] - o[2]);
        if (d >= least) continue;
        least = d;
        for (int j = 0; j < 3; ++j) g.o[j] = float(o[j]);
        g.a[0] = h.along[0]; g.a[1] = h.along[1];
    }
    if (least > 1e17) return 0;
    const State& s = st.state[size_t(ride)];
    for (int j = 0; j < 3; ++j) { g.lo[j] = p.lo[j]; g.hi[j] = p.hi[j]; g.dims[j] = float(p.dims[j]); }
    g.o[3] = s.lamps; g.a[2] = float(p.light); g.lo[3] = float(st.slice[size_t(ride)]); g.hi[3] = .55f; g.more[1] = s.day; g.more[2] = p.eye[1];
    return int(st.live.size()) + 1;
}
// Which rooms count now, and what everybody's light has to know of them.
void survey(const city::View& v) {
    double cam[3];
    double origin[3];
    city::lend(origin);
    cam[0] = v.rows[3] - origin[0]; cam[1] = origin[1] - v.rows[7]; cam[2] = v.rows[11] - origin[2];
    const float quality = v.quality >= 3 ? 1.f : v.quality == 2 ? .8f : v.quality == 1 ? .62f : .45f;
    st.live.clear();
    // Under the town: a sealed room is there only from within; the great hall and its platforms are open to each other, and their
    // passages and tunnels go on beyond them.
    bool square = false;
    const auto within = [&](const rooms::House& h, float side, float back) {
        float p[3];
        local(h, cam, p);
        const float bottom = !strncmp(h.name,"kt_",3) ? -5.4f : !strncmp(h.name,"kd_",3) ? -1.4f : -.5f;
        return p[1] > bottom && p[1] < h.h + .5f && p[2] < side && p[2] > -h.d - back && std::fabs(p[0]) < h.w * .5f + side;
    };
    const auto linked = [](const rooms::House& h) { return !strncmp(h.name, "kd_hall", 16) || !strncmp(h.name, "kd_deep", 16); };
    for (int i = 0; now_ && i < int(st.houses.size()); ++i) square |= deep_at(i) && linked(st.houses[size_t(i)]) && within(st.houses[size_t(i)], 24.f, 24.f);
    for (int i = 0; i < int(st.houses.size()); ++i) {
        const rooms::House& h = st.houses[size_t(i)];
        if (!there(h)) continue;
        const bool below = deep_at(i), closed = !strncmp(h.name, "kc_", 3);
        if (now_ && below && size_t(i)<st.state.size() && st.state[size_t(i)].beside>=0) {
            st.live.push_back({i,0,true,0});
            continue;
        }
        const bool sealed = !strncmp(h.name, "ku_", 3) && h.o[1] < -3000;
        if (closed) {
            size_t count;
            const auto& p = st.file.get<rooms::Plan>("PLAN", count)[i];
            float q[3]; local(h, cam, q);
            if (q[0]<p.lo[0]-.4f || q[0]>p.hi[0]+.4f || q[1]<p.lo[1]-.4f || q[1]>p.hi[1]+.4f || q[2]<p.lo[2]-.4f || q[2]>p.hi[2]+.4f) continue;
        }
        if (below != (now_ == 1) || (sealed && !within(h, .3f, .7f)) || (below && !closed && !sealed && !(linked(h) ? square : within(h, 24.f, 24.f)))) {
            if (st.open_[size_t(i)] && !sealed) { st.open_[size_t(i)] = 0; give_way(h, false); }
            continue;
        }
        const float dx = float(cam[0] - h.o[0]), dy = float(cam[1] - h.o[1]), dz = float(cam[2] - h.o[2]), d = std::sqrt(dx * dx + dy * dy + dz * dz);
        const bool mine = now_ == 1 || d < (52.f * quality - 3.f) * 1024.f;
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
    const int car_ = now_ ? car_near(cam, b) : 0;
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
        e.inside = !strncmp(h.name,"kc_",3) || (!corner && !past_cut(e.room, q, .3f) && q[2] < 0 && q[2] > p.lo[2] - .3f && std::fabs(q[0]) < p.hi[0] + .3f && q[1] > -.5f && q[1] < p.hi[1] + .5f);
        GpuRoom& g = b.room[k];
        for (int j = 0; j < 3; ++j) { g.o[j] = h.o[j]; g.lo[j] = p.lo[j]; g.hi[j] = p.hi[j]; g.dims[j] = float(p.dims[j]); }
        g.o[3] = s.lamps; g.a[0] = h.along[0]; g.a[1] = h.along[1]; g.a[2] = float(p.light); g.a[3] = s.steam;
        if (s.beside>=0) {
            const auto& a=st.houses[size_t(s.beside)];
            g.a[0]=a.along[0]; g.a[1]=a.along[1];
            g.o[0]=a.o[0]+434*(g.a[0]*s.delta[0]+g.a[1]*s.delta[2]);
            g.o[1]=a.o[1]+434*s.delta[1];
            g.o[2]=a.o[2]+434*(g.a[1]*s.delta[0]-g.a[0]*s.delta[2]);
        }
        g.lo[3] = float(st.slice[size_t(e.room)]); g.hi[3] = strncmp(h.name,"kc_",3) ? .55f : !strcmp(h.name,"kc_home") ? -.8f : !strcmp(h.name,"kc_halt") ? -.9f : -1.f;
        g.dims[3] = float(panes); g.more[1] = s.day; g.more[2] = p.eye[1];
        if (!strncmp(h.name, "kc_", 3)) g.more[1] = -std::max(0.f, 1.f - s.lamps);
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
        if (!strncmp(h.name,"kc_shed",16)) g.more[3] = -1;
        if (!strncmp(h.name,"kc_storm",16)) g.more[3] = -2;
        if (!strncmp(h.name,"kc_shaft",16)) g.more[3] = -3;
        if (!strncmp(h.name,"kt_",3)) g.a[3] = -float(h.name[3]-'0');  // no steam on panes in the bores
        for (int j = 0; j < 4; ++j) g.cut[j] = cut[size_t(j)];
        // Neither has a street cut (cut.w above 0) nor water boxes (below 0): then cut.z names the station, see station() in the shader.
        if (!strncmp(h.name,"kd_south",16)) g.cut[2] = 1;
        if (!strncmp(h.name,"kd_sea",16)) g.cut[2] = 2;
        if (e.room==st.platform.room && now_) {
            const auto& flow=st.platform.wind;
            const float gust=std::fabs(flow[0])>=std::fabs(flow[1]) ? flow[0] : flow[1];
            g.cut[0]=st.platform.polish ? 1.f : 2.f;
            g.cut[1]=gust;
            memcpy(b.lamp,st.platform.lamps,sizeof b.lamp);
            memcpy(b.arc,st.platform.arcs,sizeof b.arc);
            b.air[0]=h.along[0]*gust; b.air[1]=h.along[1]*gust;
            b.air[2]=h.o[1]; b.air[3]=1;
        }
        const float row[4][4] = {{float(h.o[0] + origin[0]), float(origin[1] - h.o[1]), float(h.o[2] + origin[2]), h.along[0]}, {p.lo[0], p.lo[1], p.lo[2], h.along[1]},
            {p.hi[0], p.hi[1], p.hi[2], eight}, {cut[0], cut[1], cut[2], cut[3]}};
        memcpy(st.dry[k], row, sizeof row);
        st.eye_dry |= e.inside;
    }
    // Farther rooms only throw their light out when somebody can see it.
    b.n[0] = int32_t(st.live.size());
    b.n[2] = car_;
    for (const Live& e : st.live) {
        if (strncmp(st.houses[size_t(e.room)].name, "kc_", 3)) continue;
        GpuRoom& g = b.room[e.slot];
        const bool bath = !strncmp(st.houses[size_t(e.room)].name,"kc_bath",16);
        if (bath) b.n[3] = e.slot + 1;
        // No corner houses below. A negative cut.w counts water boxes,
        // stored after the last window, without enlarging the light block.
        const int start = panes;
        for (const Screen& c : st.screens) if (c.room == e.room && c.picture == -2) {
            if (bath) g.cut[c.o[2] > -20.53f ? 0 : 1] = c.o[1];
            if (panes>=150 || c.bed>=c.o[1]) continue;
            auto& a=b.pane[panes++];
            for (int j=0;j<3;++j) {
                a.o[j]=c.o[j];
                a.u[j]=c.u[j]; a.v[j]=c.v[j];
            }
            a.o[3]=c.bed;
        }
        if (panes>start) { g.cut[2]=float(start); g.cut[3]=float(start-panes); }
    }
    b.n[1] = now_;                                           // nothing out of doors: whoever is in no room is in the way to the nearest one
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
    const Heavy& h = heavy[now_];
    const GLuint t[] = {st.air, h.round, h.light, h.sheets, h.tiles};
    for (GLuint i = 0; i < 5; ++i) { gl.BindTextureUnit(kUnits + i, t[i]); gl.BindSampler(kUnits + i, 0); }
}
struct Seen { float p[4][4]; };
bool hidden(const city::View& v, const rooms::House& h, const rooms::Plan& p, const double* cam) {
    if (!strncmp(h.name,"kc_",3)) return false;       // already culled by the actual volume, including negative floors
    if (now_ && !strncmp(h.name,"kd_",3)) {            // the tunnels of a station go on beyond its box: whoever stands in the mouth of one sees them
        float q[3];
        local(h, cam, q);
        if (std::fabs(q[0]) > h.w * .5f - 3) return false;
    }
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
    city::under_town = false;
    if (!st.ok || !heavy[now_].there) return;
    city::under_town = now_ == 1;
    double origin[3];
    for (Extra& x : st.extras) if (now_ && x.model >= 0 && size_t(x.model) < twin.size()) x.model = twin[size_t(x.model)];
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
#ifdef BEAST_VIEW
    printf("room_pass %.6f %.6f\n",st.part[0],st.part[1]);
#endif
    st.ms = st.part[0] + st.part[1];
    gl.QueryCounter(st.query[slot], 0x8E28);
    const double cam[3] = {v.rows[3] - origin[0], origin[1] - v.rows[7], v.rows[11] - origin[2]};
    size_t nd, np, nm;
    const auto* draw = st.file.get<rooms::Draw>("DRAW", nd);
    const auto* plan = st.file.get<rooms::Plan>("PLAN", np);
    const auto* model_ = st.file.get<rooms::Model>("MODL", nm);
    const auto* copy = st.file.get<rooms::Copy>("COPY", np);
    if (now_ == 1 && !st.live.empty()) {
        gl.Disable(CULL); gl.DepthMask(0);
        gl.UseProgram(st.dark); gl.BindVertexArray(heavy[now_].vao);
        gl.DrawArraysInstancedBaseInstance(TRIS, 0, 3, 1, 0);
        gl.DepthMask(1);
    }
    gl.Enable(CULL);
    for (const Live& e : st.live) {
        const auto& p = plan[e.room];
        const auto& h = st.houses[size_t(e.room)];
        const State* link = size_t(e.room)<st.state.size() ? &st.state[size_t(e.room)] : nullptr;
        if ((!link || (link->beside<0 && !link->mouth)) && strncmp(h.name,"kt_",3) && hidden(v, h, p, cam)) continue;
        float q[3];
        local(h, cam, q);
        const bool see = now_ || e.inside || q[2] > -.36f || st.eight[size_t(e.room)] > 0 || past_cut(e.room, q, -.36f);      // a lodge has windows all round              // through its windows, or from within
        gl.BindVertexArray(heavy[now_].vao);
        const bool bore=!strncmp(h.name,"kt_",3), projected=link && link->beside>=0;
        const float loose[4] = {};
        const auto extras=[&]() {
            float part = 0;
            for (size_t i = 0; i < st.extras.size(); ++i) {
                const Extra& x = st.extras[i];
                if (x.room != e.room || x.model < 0 || size_t(x.model) >= nm) continue;
                const auto& m = model_[x.model];
                // The other bore is hidden except near the cross passage.
                if (bore && !projected && !strncmp(m.name,"kd_",3) && std::fabs(q[0])>16 &&
                    ((q[2]>-11 && x.p[2]<-16) || (q[2]<-17 && x.p[2]>-12))) continue;
                const GLuint rec = st.copies + 1 + unsigned(st.live.size()) * 4 + unsigned(i);
                const float own = now_ ? car_part(m.name) : liquid_part(m.name);
                if (own != part) { const float u[4] = {0, 0, 0, part = own}; gl.ProgramUniform4fv(st.prog[0], 1, 1, u); }
                if (m.count && rec < st.copies + kLoose)
                    gl.DrawElementsInstancedBaseVertexBaseInstance(TRIS, GLsizei(m.count), U32, reinterpret_cast<const void*>(size_t(m.first) * 4), 1, GLint(m.base), rec);
            }
            if (part > 0) gl.ProgramUniform4fv(st.prog[0], 1, 1, loose);
        };
        // A passing car fills the frame from a refuge. Put its opaque
        // surfaces in depth before shading the brick and the opposite wall.
        if (bore) { use(st.prog[0], e.slot); extras(); }
        for (size_t i = 0; i < nd; ++i) {
            const auto& d = draw[i];
            if (d.room != e.room || d.what == rooms::GLASS || d.what == rooms::PANE || (d.what == rooms::ROOM && !see)) continue;
            use(st.prog[d.what == rooms::FRONT ? 1 : d.what == rooms::LEAF ? 2 : 0], e.slot);
            const GLuint rec = st.copies + (d.leaf >= 0 ? 1u + unsigned(e.slot) * 4u + unsigned(d.leaf) : 0u);
            gl.DrawElementsInstancedBaseVertexBaseInstance(TRIS, GLsizei(d.count), U32, reinterpret_cast<const void*>(size_t(d.first) * 4), 1, GLint(d.base), rec);
        }
        if (!see) continue;
        use(st.prog[0], e.slot);
        const float fast[4] = {0, 0, 0, now_ ? 1.f : 0.f};
        gl.ProgramUniform4fv(st.prog[0], 1, 1, fast);
        for (uint32_t a = p.copies[0], end = a + p.copies[1]; a < end;) {
            uint32_t b = a;
            while (b < end && copy[b].model == copy[a].model) ++b;
            const auto& m = model_[copy[a].model];
            if (link && link->mouth && (!strncmp(m.name,"tr_stop",7) || !strncmp(m.name,"tr_tail",7) || !strncmp(m.name,"tr_throat",9))) {
                // The two sets meet at the platform end. The stretch supplies
                // the shared twelve metres of approach, with its own lighting.
                b=a+1;
                if (copy[a].p[0]*link->mouth>0 &&
                    (bore ? !strncmp(m.name,"tr_stop",7) : std::fabs(copy[a].p[2]-link->track)<.05f)) { a=b; continue; }
            }
            const bool lamp=e.room==st.platform.room && (!strncmp(m.name,"kd_t_lantern",16) || !strncmp(m.name,"kd_light",16) || !strncmp(m.name,"kd_ab_light",16) || !strncmp(m.name,"cd_lamp",16));
            if (lamp) {
                const float sway[4]={0,0,0,!strncmp(m.name,"kd_t_",5) ? 1.1f : 1.2f};
                gl.ProgramUniform4fv(st.prog[0],1,1,sway);
            }
            if (m.count && m.r * 434.f > e.far_ * (m.near_ & 1 ? .004f : .0011f))
                gl.DrawElementsInstancedBaseVertexBaseInstance(TRIS, GLsizei(m.count), U32, reinterpret_cast<const void*>(size_t(m.first) * 4), GLsizei(b - a), GLint(m.base), a);
            if (lamp) gl.ProgramUniform4fv(st.prog[0],1,1,fast);
            a = b;
        }
        gl.ProgramUniform4fv(st.prog[0], 1, 1, loose);
        if (!bore) extras();
        if (st.corner.empty()) continue;
        gl.BindVertexArray(st.vao2);
        for (size_t i = 0; i < st.screens.size(); ++i) {
            const Screen& c = st.screens[i];
            if (c.room != e.room || c.picture < 0 || size_t(c.picture) >= st.sheet.size()) continue;
            const float u[4] = {c.glow, c.rough, c.tube ? 1.f : c.mask ? -1.f : 0.f, 0};
            gl.ProgramUniform4fv(st.prog[0], 1, 1, u);
            gl.BindTextureUnit(kScreen, st.sheet[size_t(c.picture)].t);
            gl.BindSampler(kScreen, 0);
            gl.DrawArraysInstancedBaseInstance(TRIS, GLint(i * 6), 6, 1, st.copies);
        }
    }
    if (now_ && st.platform.room>=0) for (const auto& e:st.live) if (e.room==st.platform.room) {
        const size_t n=st.platform.cards.size();
        if (st.platform.contacts) {
            const auto& p=plan[e.room];
            for (unsigned i=p.copies[0];i<p.copies[0]+p.copies[1];++i) {
                const auto& a=copy[i];
                if (std::fabs(a.p[1])>.14f) continue;
                const float half=st.foot[a.model]*a.scale;
                if (half>0) st.platform.shadow({a.p[0],0,a.p[2]},half,(std::min)(.64f,half),.55f,2*std::atan2(a.q[1],a.q[3]));
            }
            if (!strncmp(p.name,"kd_ocean",16)) for (int x:{-16,0,16}) for (int s:{-1,1})
                st.platform.shadow({float(x),0,-22+8.1f*s},1.15f,1.15f,.55f);
        }
        draw_draft(st.houses[size_t(e.room)]);
        st.platform.cards.resize(n);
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
    const auto* below = st.file.get<uint32_t>("DEEP", n);
    if (n >= 3) {
        const std::wstring path = std::wstring(folder) + L"\\deep.trr";
        memcpy(heavy_size, below, sizeof heavy_size);
        FILE* f = nullptr;
        if (!_wfopen_s(&f, path.c_str(), L"rb") && f) { fclose(f); heavy_path[1] = path; }
        else {                                               // the ways down stay shut
            log("rooms: no deep.trr beside rooms.trr");
            for (size_t i = 0; i < np; ++i) if (plan[i].deep) st.houses[i] = rooms::House();
        }
        size_t nm = 0;
        const auto* m = st.file.get<rooms::Model>("MODL", nm);
        twin.assign(nm, -1);
        for (size_t i = 0; i < nm; ++i)
            for (size_t k = 0; k < nm && twin[i] < 0; ++k) if ((m[k].near_ & 2) && !strncmp(m[k].name, m[i].name, 16)) twin[i] = int(k);
    }
    const auto* c = st.file.get<rooms::Copy>("COPY", n);
    st.copies = unsigned(n);
    {
        size_t count;
        const auto* models=st.file.get<rooms::Model>("MODL",count);
        st.foot.assign(count,0.f);
        for (size_t i=0;i<count;++i) {
            char name[17]={};
            memcpy(name,models[i].name,16);
            if (std::strstr(name,"bench")) st.foot[i]=1.78f;
            else if (models[i].r>0 && models[i].r<4.5f)
                st.foot[i]=city::deep::clamp(.53f*models[i].r,.12f,.83f);
        }
    }
    st.records = buffer(nullptr, (n + kLoose + 2048) * sizeof(Rec), DYNAMIC);
    if (n) gl.NamedBufferSubData(st.records, 0, GLintptr(n * sizeof(Rec)), c);
    st.quads = buffer(nullptr, 1 << 14, DYNAMIC);
    st.vao2 = corners(st.quads, 0);
    heavy_path[0] = std::wstring(folder) + L"\\rooms.trr";
    lay_out(heavy[0], st.file);
    while (!heavy[0].haul.step(gl, size_t(1) << 40)) {}
    heavy[0].haul.clear();
    heavy_there[0] = heavy[0].there = true;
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
    for (int k = 0; k < 2; ++k) { let_go(k); heavy_path[k].clear(); }
    now_ = 0;
    twin.clear();
    if (gl.DeleteBuffers) {
        const uint8_t none[16] = {};
        if (st.ok) city::air(none, sizeof none);
        const GLuint b[] = {st.records, st.quads};
        gl.DeleteBuffers(2, b);
        gl.DeleteTextures(1, &st.air);
        gl.DeleteVertexArrays(1, &st.vao2);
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
bool below(const city::View& v) {
    static bool was = false;                                 // the lens may stick its head through a wall for a moment: that is not the way up
    double o[3];
    city::lend(o);
    const double cam[3] = {v.rows[3] - o[0], o[1] - v.rows[7], v.rows[11] - o[2]};
    bool is = false;
    for (int i = 0; st.ok && !is && i < int(st.houses.size()); ++i) {
        const rooms::House& h = st.houses[size_t(i)];
        if (!there(h) || !deep_at(i)) continue;
        const bool sealed = !strncmp(h.name, "ku_", 3);
        const float side = was ? 40.f : sealed ? 1.f : 26.f;
        float p[3];
        local(h, cam, p);
        if (!strncmp(h.name,"kc_",3)) {
            size_t count;
            const auto& plan = st.file.get<rooms::Plan>("PLAN",count)[i];
            is = true;
            for (int k=0;k<3;++k) is &= p[k]>plan.lo[k]-.6f && p[k]<plan.hi[k]+.6f;
            continue;
        }
        is = p[1] > (was ? -12.f : !strncmp(h.name,"kt_",3) ? -5.4f : -1.f) && p[1] < h.h + (sealed ? 1.5f : .2f) && p[2] < side && p[2] > -h.d - side && std::fabs(p[0]) < h.w * .5f + side;
    }
    return was = is;
}
void sets(bool below, bool both, size_t most) {
    if (!st.ok) return;
    two_sets = !heavy_path[1].empty();
    if (!two_sets) below = both = false;
    for (int k = 0; k < 2; ++k) {
        Heavy& h = heavy[k];
        if (both || below == (k == 1)) { h.idle = 0; fetch(k, below == (k == 1) ? ~size_t(0) : most); }
        else if ((h.there || h.file) && ++h.idle > 60) let_go(k);
    }
    now_ = below && heavy[1].there;
}
bool parted() { return two_sets; }
bool there(bool below) { return !two_sets || heavy_there[below]; }
void set(const std::vector<State>& r, const std::vector<Extra>& x, const std::vector<Screen>& c, const city::deep::Platform* platform) {
    st.state = r; st.extras = x; st.screens = c;
    if (platform && platform->room>=0) {
        if (st.platform.cards.capacity()<2048) st.platform.cards.reserve(2048);
        st.platform=*platform;
    }
    else st.platform.room=-1;
}

void glass(const city::View& v) {
    if (!st.ok || st.live.empty() || !heavy[now_].there) return;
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
    gl.BindVertexArray(heavy[now_].vao);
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
        if (!now_ && !e.inside && q[2] < -.36f && st.eight[size_t(e.room)] <= 0 && !past_cut(e.room, q, -.36f)) continue;
        use(st.clear_, e.slot);
        const auto panes = [&] {
            for (size_t i = 0; i < nd; ++i) {
                const auto& d = draw[i];
                if (d.room != e.room || (d.what != rooms::GLASS && d.what != rooms::PANE)) continue;
                const GLuint rec = st.copies + (d.leaf >= 0 ? 1u + unsigned(e.slot) * 4u + unsigned(d.leaf) : 0u);
                gl.DrawElementsInstancedBaseVertexBaseInstance(TRIS, GLsizei(d.count), U32, reinterpret_cast<const void*>(size_t(d.first) * 4), 1, GLint(d.base), rec);
            }
        };
        for (size_t i = 0, set_ = 0; i < st.screens.size(); ++i) {              // water: one sees who wades in it
            const Screen& c = st.screens[i];
            if (c.room != e.room || c.picture != -2 || c.bed >= c.o[1]) continue;
            if (!set_++) { use(st.prog[0], e.slot); gl.BindVertexArray(st.vao2); }
            gl.ProgramUniform4fv(st.prog[0], 80, 6, c.water[0]);
            const int flood = !strncmp(h.name,"kc_storm",16) ? 2 :
                (!strncmp(h.name,"kc_river",16) || !strncmp(h.name,"kc_drain",16) || !strncmp(h.name,"kc_lock",16)) ? 1 : 0;
            gl.ProgramUniform1i(st.prog[0], 86, flood);
#ifdef WITH_BEASTS
            if (flood) {
                const float empty[28]{};
                const float* wave=city::beasts::bowWave(e.room);
                gl.ProgramUniform4fv(st.prog[0],96,7,wave?wave:empty);
            }
#endif
            gl.DrawArraysInstancedBaseInstance(TRIS, GLint(i * 6), 6, 1, st.copies);
            if (i + 1 == st.screens.size() || st.screens[i + 1].room != e.room || st.screens[i + 1].picture != -2 ||
                st.screens[i + 1].bed >= st.screens[i + 1].o[1]) {
                use(st.clear_, e.slot); gl.BindVertexArray(heavy[now_].vao); set_ = 0;
            }
        }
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
