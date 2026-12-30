// See year_gl.h.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "year_gl.h"
#include "swash_contacts.h" // JOY swash
#include "made.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>

#include "city_shaders.h"

namespace trmod {
void log(const char* fmt, ...);
namespace yeargl {
namespace {
using GLuint = unsigned; using GLint = int; using GLenum = unsigned; using GLsizei = int; using GLfloat = float;
using GLboolean = unsigned char; using GLintptr = ptrdiff_t; using GLuint64 = unsigned long long;
#define YEAR_GL(X) \
    X(void, CreateBuffers, (GLsizei, GLuint*)) X(void, NamedBufferData, (GLuint, GLintptr, const void*, GLenum)) X(void, DeleteBuffers, (GLsizei, const GLuint*)) \
    X(void, BindBufferBase, (GLenum, GLuint, GLuint)) X(void, CreateVertexArrays, (GLsizei, GLuint*)) X(void, BindVertexArray, (GLuint)) \
    X(void, DeleteVertexArrays, (GLsizei, const GLuint*)) X(void, VertexArrayVertexBuffer, (GLuint, GLuint, GLuint, GLintptr, GLsizei)) \
    X(void, VertexArrayElementBuffer, (GLuint, GLuint)) X(void, EnableVertexArrayAttrib, (GLuint, GLuint)) X(void, VertexArrayAttribBinding, (GLuint, GLuint, GLuint)) \
    X(void, VertexArrayAttribFormat, (GLuint, GLuint, GLint, GLenum, GLboolean, GLuint)) X(GLuint, CreateShader, (GLenum)) \
    X(void, ShaderSource, (GLuint, GLsizei, const char* const*, const GLint*)) X(void, CompileShader, (GLuint)) X(void, GetShaderiv, (GLuint, GLenum, GLint*)) \
    X(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei*, char*)) X(void, DeleteShader, (GLuint)) X(GLuint, CreateProgram, ()) X(void, AttachShader, (GLuint, GLuint)) \
    X(void, LinkProgram, (GLuint)) X(void, GetProgramiv, (GLuint, GLenum, GLint*)) X(void, GetProgramInfoLog, (GLuint, GLsizei, GLsizei*, char*)) \
    X(void, DeleteProgram, (GLuint)) X(void, UseProgram, (GLuint)) X(void, ProgramUniform1i, (GLuint, GLint, GLint)) X(void, ProgramUniform4fv, (GLuint, GLint, GLsizei, const GLfloat*)) \
    X(void, CreateTextures, (GLenum, GLsizei, GLuint*)) X(void, DeleteTextures, (GLsizei, const GLuint*)) X(void, TextureStorage3D, (GLuint, GLsizei, GLenum, GLsizei, GLsizei, GLsizei)) \
    X(void, TextureSubImage3D, (GLuint, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLenum, const void*)) X(void, TextureParameteri, (GLuint, GLenum, GLint)) \
    X(void, TextureParameterf, (GLuint, GLenum, GLfloat)) X(void, BindTextureUnit, (GLuint, GLuint)) X(void, BindSampler, (GLuint, GLuint)) \
    X(void, BlendFuncSeparate, (GLenum, GLenum, GLenum, GLenum)) X(void, GenQueries, (GLsizei, GLuint*)) X(void, DeleteQueries, (GLsizei, const GLuint*)) X(void, QueryCounter, (GLuint, GLenum)) \
    X(void, GetQueryObjectiv, (GLuint, GLenum, GLint*)) X(void, GetQueryObjectui64v, (GLuint, GLenum, GLuint64*)) \
    X(void, DrawElementsInstanced, (GLenum, GLsizei, GLenum, const void*, GLsizei)) X(void, DrawArraysInstanced, (GLenum, GLint, GLsizei, GLsizei))
#define YEAR_GL1(X) \
    X(void, Enable, (GLenum)) X(void, Disable, (GLenum)) X(GLboolean, IsEnabled, (GLenum)) X(void, GetIntegerv, (GLenum, GLint*)) X(void, DepthMask, (GLboolean)) \
    X(void, DepthFunc, (GLenum)) X(GLenum, GetError, ()) X(void, PixelStorei, (GLenum, GLint)) X(void, BindBuffer, (GLenum, GLuint))
struct Gl {
#define X(R, N, A) R(__stdcall* N) A = nullptr;
    YEAR_GL(X) YEAR_GL1(X)
#undef X
} gl;
constexpr GLenum ARRAY2D = 0x8C1A, DEPTH = 0x0B71, CULL = 0x0B44, BLEND = 0x0BE2, SCISSOR = 0x0C11, STENCIL = 0x0B90, OFFSET = 0x8037, SSBO = 0x90D2;
constexpr GLuint kUnit = 57, kBind = 29;
constexpr int kSide = 512, kLevels = 8;

const char* const kItems = R"GLSL(
struct Item { vec4 m[3]; vec4 tint; vec4 more; vec4 pic; uvec4 sole; };     // more: glow, move, loose, seed; pic: layer or -1, how much of it is used, reach
layout(std430, binding=29) readonly buffer Items { Item item[]; };
layout(location=0) uniform vec4 uWhich;          // first item, blended pass
layout(location=1) uniform vec4 uCast;           // the shadow view: centre, radius
const float METRE = 434.;
)GLSL";
const char* const kVs = R"GLSL(
layout(location=0) in vec3 aPos;
layout(location=1) in vec4 aNor;
layout(location=2) in vec2 aUV;
layout(location=3) in vec4 aCol;
layout(location=4) in vec4 aProp;
layout(location=11) out vec4 v_col;
layout(location=12) out vec4 v_prop;
layout(location=13) flat out int v_item;
void main() {
    int id = int(uWhich.x+.5)+gl_InstanceID;
    Item t = item[id];
    vec4 p = vec4(aPos,1.);
    vec3 w = vec3(dot(t.m[0],p),dot(t.m[1],p),dot(t.m[2],p));
    vec3 n = vec3(dot(t.m[0].xyz,aNor.xyz),dot(t.m[1].xyz,aNor.xyz),dot(t.m[2].xyz,aNor.xyz));
    vec3 o = vec3(t.m[0].w,t.m[1].w,t.m[2].w);
    int how = int(t.more.y+.5);
    float wind = F.breeze.w, time = F.cam.w, s = t.more.w;
    float gust = .62+.38*sin(time*1.1+s*3.+dot(o.xz,vec2(.0007,.0005)))+.2*sin(time*2.7+s*7.);
    vec3 to = vec3(F.breeze.x,0.,F.breeze.z);
    float size = length(t.m[0].xyz);
    if (how == 6) {
        // World foot offsets are shared by the visible and shadow passes.
        // Bend the fore knee forward and the hock back under a lifted foot.
        bool fore=aPos.z>0.;
        int leg=(fore ? 0 : 2)+(aPos.x>0. ? 1 : 0);
        int packedFoot=int(t.sole[leg]);
        vec3 foot=vec3(bitfieldExtract(packedFoot,0,10),bitfieldExtract(packedFoot,10,10),bitfieldExtract(packedFoot,20,10));
        float y=aPos.y;
        float anchor=1.-smoothstep(56.,320.,y);
        float limb=smoothstep(35.,103.,abs(aPos.z))*(1.-smoothstep(203.,258.,y));
        float ankle=1.-smoothstep(34.,93.,y);
        float knee=sin(3.141593*clamp((y-38.)/260.,0.,1.));
        vec3 forward=normalize(vec3(t.m[0].z,t.m[1].z,t.m[2].z));
        float lift=max(0.,foot.y*.62);
        vec3 legMove=foot*mix(1.,anchor,1.-ankle)+forward*(fore ? 1. : -1.)*knee*lift;
        // The tail is part of the tack. It must not follow a hind leg.
        bool tack=t.more.z<0.;
        if (!tack) w+=legMove*limb;
        float phase=abs(t.more.z)-1.;
        float idle=sin(1.9*s);
        float sway=phase<0. ? 5.*idle : 7.*sin(phase);
        float nod=phase<0. ? .026*idle : .073*sin(phase*2.+.83);
        float neck=smoothstep(90.,284.,aPos.z)*smoothstep(375.,493.,y);
        vec3 shift=vec3(sway,phase<0. ? idle*1.7 : -5.*cos(2.*phase),0.)*smoothstep(53.,330.,y);
        float a=nod*neck;
        vec2 d=aPos.yz-vec2(443.,132.);
        shift.yz+=mat2(cos(a)-1.,sin(a),-sin(a),cos(a)-1.)*d;
        float flick=pow(max(0.,sin(s*3.9+sign(aPos.x)*1.7)),14.);
        shift.x+=sign(aPos.x)*flick*max(0.,y-634.)*.32;
        if (tack && aPos.z< -266.) shift.x+=smoothstep(266.,344.,-aPos.z)*(41.*sin(s*2.7)+22.*idle);
        w+=vec3(dot(t.m[0].xyz,shift),dot(t.m[1].xyz,shift),dot(t.m[2].xyz,shift));
        if(!tack) n=normalize(n+vec3(0.,dot(foot,n)*.0035*knee*limb,0.));
    }
    if (how == 5) {
        // Seconds since the pulley started. The shoulder follows first, the hem last.
        float h = max(0.,-aPos.y), depth = min(h/400.,1.);
        float phase = max(0.,s-.31*depth);
        float pull = 1.08*sin(5.2*phase)*exp(-1.48*phase);
        vec3 along = normalize(vec3(t.m[0].x,t.m[1].x,t.m[2].x));
        float angle = pull*(.62+.38*depth);
        w += size*h*(along*sin(angle)+vec3(0.,1.-cos(angle),0.));
        n += along*(n.y*sin(angle));
        // same breeze as the awning fringe
        s = dot(o.xz,vec2(.003,.002));
        gust = .62+.38*sin(time*1.1+s*3.+dot(o.xz,vec2(.0007,.0005)))+.2*sin(time*2.7+s*7.);
    }
    if (how == 1) {                                              // a flag: x along the cloth, y down the pole
        float l = aPos.x*size, up = aPos.y*length(t.m[1].xyz), k = clamp(wind*2.4*t.more.z*(.7+.5*gust),0.,1.), a = (1.-k)*1.32;
        float beat = 5.+14.*wind, wave = sin(aUV.x*7.5-time*beat+s*5.+up*.004)*l*.12*(.25+k)+sin(aUV.x*13.-time*beat*1.6)*l*.035*k;
        vec3 side = vec3(-to.z,0.,to.x);
        // In a calm it hangs in folds.
        w = o+vec3(0.,up,0.)+to*l*cos(a)*mix(.55,1.,k)-vec3(0.,1.,0.)*l*sin(a)*.92+side*(wave+(1.-k)*sin(aUV.x*9.+s)*l*.10);
        float slope = cos(aUV.x*7.5-time*beat+s*5.+up*.004)*.75*(.25+k);
        n = normalize(side-to*slope)*(aNor.z >= 0. ? 1. : -1.);
    } else if (how == 2 || how == 5) {                                       // washing, a pennant, a paper: it hangs by its upper edge
        float depth = how==5 ? clamp(-aPos.y/350.,0.,1.) : aUV.y;
        float k = depth*depth*t.more.z*wind*gust, hang = aPos.y*length(t.m[1].xyz);
        float out_ = clamp(k*1.5,0.,1.25);
        float wave = sin(time*(4.+9.*wind)+depth*4.+(how==5 ? aPos.x*.014 : aUV.x*5.)+s*9.);
        w += to*sin(out_)*abs(hang)+vec3(0.,(1.-cos(out_))*abs(hang),0.);
        w += to*wave*depth*abs(hang)*.07*(.3+2.*wind)*t.more.z;
        n = normalize(n+to*wave*.5*wind*(how==5 ? depth : 1.));
    } else if (how == 3) {                                       // on hooks: the whole of it swings about its own middle line
        float a = (wind*wind*.9*gust+.05*wind*sin(time*2.3+s*6.))*t.more.z, hang = w.y-o.y;
        w += to*-hang*sin(a)+vec3(0.,-hang*(1.-cos(a)),0.)*-1.;
    } else if (how == 4) {
        float a = time*(1.+26.*wind)+s*6.;
        vec4 q = vec4(cos(a)*aPos.x-sin(a)*aPos.y,sin(a)*aPos.x+cos(a)*aPos.y,aPos.z,1.);
        w = vec3(dot(t.m[0],q),dot(t.m[1],q),dot(t.m[2],q));
    }
    v_rel = w-F.cam.xyz;
    v_n = n; v_tex = aPos; v_uv = aUV; v_ao = aProp.w;
    v_axis = vec4(1.,0.,0.,1.);
    v_mat = 0u; v_tint = 0xFFFFFFFFu; v_seed = uint(id); v_kind = 1u; v_room = vec4(0.);
    v_col = aCol; v_prop = aProp; v_item = id;
#ifdef SHADOW
    vec3 q = v_rel-uCast.xyz;
    gl_Position = vec4(dot(q,F.light[0].xyz)/uCast.w,dot(q,F.light[1].xyz)/uCast.w,max(-1.,-dot(q,F.light[2].xyz)/F.light[0].w),1.);
#else
    gl_Position = clip_pos(v_rel);
    if (length(o-F.cam.xyz) > t.pic.w) gl_Position = vec4(2.,2.,2.,1.);
#endif
}
)GLSL";
const char* const kFs = R"GLSL(
layout(binding=57) uniform sampler2DArray tPicture;
layout(location=11) in vec4 v_col;
layout(location=12) in vec4 v_prop;
layout(location=13) flat in int v_item;
layout(binding=67) uniform sampler2DArray hallPrint;
layout(binding=68) uniform sampler2DArray hallTile;
vec3 plain(vec3 c) { return c*(c*(c*.305306011+.682171111)+.012522878); }
void main() {
    Item t = item[v_item];
    if (t.more.y > 5.5) {
        // An animal that walks into the lens makes way as people do (city_people.cpp, make_way): in grains, from 1.3 m off its body.
        vec3 there = vec3(t.m[0].w,t.m[1].w+430.,t.m[2].w)-F.cam.xyz, back = normalize(vec3(t.m[0].z,t.m[1].z,t.m[2].z));
        float off = length(there-back*clamp(dot(there,back),-230.,330.));
        if (1.-smoothstep(330.,564.,off) > .02+.96*fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))))) discard;
    }
    vec3 rel = v_rel, n = normalize(v_n);
    if (dot(n,rel) > 0.) n = -n;
    if (t.more.z == -2. && looseWater(t.tint.rgb,n,rel,oColour)) return;
    if (t.more.z == -2.) { oColour = vec4(t.tint.rgb*(t.more.x+(.12+.47*(1.-F.hour.x))*(.61+.28*n.y+.32*max(0.,dot(n,F.sun.xyz)))),1.); return; } // small solids
    if (t.more.z == -1.) { oColour = vec4(t.tint.rgb*(.29+t.more.x)*(.5+.5*abs(dot(n,normalize(rel))))*vec3(1.,.84,.69),1.); return; } // miniature interiors
    if (t.more.z == -3.) {                                                                          // volumetric lighthouse beam
        float u = v_uv.x, r = abs(v_uv.y*2.-1.);
        float cone_r = mix(.065,1.,pow(u,.82));
        float prof = exp(-pow(r/max(cone_r,.02),2.)*3.0)*smoothstep(cone_r,cone_r*.35,r);
        float axial = smoothstep(0.,.025,u)*pow(max(0.,1.-u),1.6);
        float d = length(rel), att = mix(exp(-d/max(F.air.x,1.)),1.,.25*F.year.y);
        vec3 beam = t.tint.rgb*t.more.x*prof*axial*att*t.tint.a;
        if (max(beam.r,max(beam.g,beam.b)) < .001) discard;
        oColour = vec4(beam/(1.+dot(beam,vec3(.25))),0.);
        return;
    }
    int kind = int(v_prop.z*255.+.5);
    vec4 p = vec4(1.);
    bool pic = t.pic.x > -.5;
    if (pic) p = texture(tPicture,vec3(clamp(v_uv,vec2(.002),vec2(.998))*t.pic.yz,t.pic.x));
    vec3 tc = plain(p.rgb), own = plain(v_col.rgb)*t.tint.rgb;
    Surf s = Surf(own,n,v_prop.x,v_prop.y,v_ao,0.,vec3(0.),0.);
    float a = t.tint.a, day = 1.-F.hour.x;
    if (kind == 1) { if (p.a < .4) discard; s.c = tc*own; }                                          // paper: the picture is all of it
    if (kind == 9) { s.c = mix(own,tc,p.a); s.metal *= 1.-p.a; s.rough = mix(s.rough,.55,p.a); }     // printed on
    if (kind==23) {
        s.c*=.45+texture(tColour,vec3(v_tex.xy/87.+v_tex.zz*.003,material[46].a.x)).rgb*2.;
    }
    if (kind >= 20 && kind!=23) {
        // Rooms' sheets and repeating tiles remain bound after the street.
        vec3 base=own;
        if (kind>=32 && textureSize(hallTile,0).z==98)
            base*=texture(hallTile,vec3(v_uv,float(kind-32))).rgb;
        if (kind==21 && textureSize(hallPrint,0).z==42)
            base*=texture(hallPrint,vec3(v_uv,27.)).rgb;
        vec3 at=v_tex, ray=vec3(t.more.w>0. ? 76. : -76.,21.,51.)-at;
        float bulb=1./(1.+dot(ray,ray)*.00048);
        float floorShade=.56+.44*smoothstep(-39.,-26.,at.y);
        float occlusion=.74+.26*smoothstep(22.,39.,at.z);
        float edge=smoothstep(.0,12.,128.-abs(at.x));
        vec3 lit=base*(vec3(.26,.23,.19)+vec3(1.,.67,.39)*bulb*(.82+1.47*max(dot(n,normalize(ray)),0.)));
        lit*=occlusion*(.62+.38*edge)*floorShade;
        if (kind==22) lit=base*vec3(1.12,.94,.70);
        if (length(t.m[1].xyz)>2.) lit*=.31+.57*t.more.x;
        oColour=vec4(lit,1.); return;
    }
    if (kind==16 && F.count.w!=0u) {
        vec3 uv=vec3(v_tex.xz/206.,material[21].a.x);
        vec4 shape=texture(tShape,uv);
        s.c*=.54+texture(tColour,uv).rgb*1.35;
        s.n=normalize(n+vec3(shape.x-.5,0.,shape.y-.5)*.85);
        s.rough=clamp(s.rough*(.6+shape.z),.24,.81);
        s.ao*=shape.w;
    }
    if (kind==17) {
        vec2 xy=v_tex.xz;
        vec3 pos=F.cam.xyz+rel;
        float roughEdge=noise(pos.xz*.016)*.21+noise(pos.xz*.044)*.054;
        float edge=1.-length(xy)-roughEdge;
        if (edge<0.) discard;
        vec2 d=xy*vec2(length(vec3(t.m[0].x,0.,t.m[2].x)),length(vec3(t.m[0].z,0.,t.m[2].z)))-t.tint.xy;
        float ring=length(d)-t.more.w*276.;
        float pulse=sin(.156*ring)*exp(-abs(ring)*.033)*(1.-smoothstep(.18,1.4,t.more.w));
        vec2 wave=normalize(d+.001)*pulse*.15+.014*sin(pos.zx*.06+F.cam.w*3.);
        wave+=rainRings(pos.xz/434.,F.cam.w,F.wet.x);
        s.n=normalize(vec3(wave.x,1.,wave.y));
        s.rough=.035; s.c=vec3(.058,.047,.037)*(.56+noise(pos.xz*.021));
        s.mirror=-1.; s.metal=.09;
        s.emit=street(reflect(normalize(rel),s.n),openness(pos+vec3(0.,900.,0.)))*(.07+.12*abs(pulse));
        s.emit+=vec3(.035,.043,.05)*max(pulse,0.)*(1.-F.hour.x*.85);
        s.c*=.62+.38*smoothstep(.0,.07,edge);
    }
    if (kind==18 || kind==19) {
        vec4 leaf=texture(tColour,vec3(v_uv,material[kind==18 ? 38 : 51].a.x));
        if (leaf.a<.44) discard;
        s.c*=leaf.rgb*(kind==18 ? 1.55 : 1.22);
        // A spray consists of many overlapping cutouts. One shadow and
        // translucent foliage light, without tracing glossy reflections.
        vec3 sky=mix(vec3(.31,.39,.46),vec3(.033,.041,.072),F.hour.x);
        float sun=F.sun.w*(1.-grey())*(.25+.73*abs(dot(n,F.sun.xyz)));
        vec3 shine;
        vec3 fill=lamps_at(F.cam.xyz+rel,n,normalize(-rel),.93,shine);
        oColour=finish(s.c*(sky+fill+sun*sunlight_(rel,n)*vec3(1.24,1.09,.93)),rel);
        return;
    }
    if (kind == 15 && F.count.w!=0u && material[40].a.x>=0.) {
        vec2 uv = vec2(v_tex.x+.37*v_tex.z,-v_tex.y+.21*v_tex.z)/175.;
        s.c *= texture(tColour,vec3(uv,material[40].a.x)).rgb*1.29;
        float rib = 1.-smoothstep(1.,4.,fwidth(v_tex.x));
        s.c *= 1.+rib*.085*cos(v_tex.x*1.2+abs(fract(v_tex.y*.16)-.5)*3.);
    }
    if (kind == 13 || kind == 15) {                                                                                // cloth: the sun comes through
        if (pic) { if (p.a < .4) discard; s.c = tc*own; }
        float back = max(0.,-dot(n,F.sun.xyz));
        s.emit = s.c*back*.55*F.sun.w*(1.-grey())+s.c*t.more.x;
    }
    if (kind == 4) { s.c = vec3(.016); s.rough = .07; s.emit = tc*t.more.x*1.35; }                   // a screen
    if (kind == 5) { s.emit = (pic ? tc : own)*t.more.x; s.c *= .5; }                                // letters with light behind
    if (kind == 6) {                                                                                 // a bulb: small hot filament core inside stained coloured glass (or dead dark glass)
        if (t.more.x < .05) { s.c = own * .12 + .02; s.rough = .12; s.emit = vec3(0.); }
        else {
            float core = pow(max(0., abs(dot(n, normalize(-rel)))), 3.4);
            vec3 glass_c = own * 1.15, fil = mix(own, vec3(1., .95, .80), .82) * 3.4;
            s.emit = mix(glass_c * 1.35, fil, core) * (t.more.x * .30);
            s.c = own * .42 + .04; s.rough = .12;
        }
    }
    if (kind == 11) { float d = length(v_uv*2.-1.); oColour = vec4(vec3(0.),a*(1.-smoothstep(.35,1.,d))*(.35+.65*day)); return; }
    if (kind == 2) {                                                                                 // glass
        vec3 v = normalize(rel), r = reflect(v,n);
        float f = .05+.95*pow(1.-clamp(dot(-v,n),0.,1.),5.);
        oColour = vec4(finish(street(r,openness(F.cam.xyz+rel+n*900.))*f,rel).rgb,clamp(f*.7+.05,0.,1.));
        return;
    }
    if (kind == 8) {                                                                                 // fire: tongues, eaten away from above
        float h = v_uv.y, x = v_uv.x*2.-1.;
        float q = noise(vec2(v_uv.x*5.+t.more.w*17.,h*3.2+F.cam.w*2.6))*.65+noise(vec2(v_uv.x*13.+t.more.w*31.,h*7.+F.cam.w*5.1))*.35;
        float body = (1.-abs(x)*(.55+.55*(1.-h)))*(.35+h)-(1.-h)*.42+(q-.5)*1.15;
        if (body < .18) discard;
        vec3 c = mix(vec3(1.1,.13,.01),vec3(1.9,.78,.14),smoothstep(.18,.62,body));
        c = mix(c,vec3(2.2,1.6,.62),smoothstep(.6,1.05,body));
        oColour = finish(c*t.more.x,rel);
        return;
    }
    if (kind == 14) {                                                                                // smoke, breath, steam: soft, lit by whatever there is
        vec2 q = v_uv*2.-1.;
        float d = length(q), m = noise(v_uv*3.+vec2(t.more.w*7.,-F.cam.w*.25))*.6+noise(v_uv*7.-vec2(F.cam.w*.2,t.more.w*3.))*.4;
        float k = a*smoothstep(1.,.15,d+(.5-m)*.75);
        vec3 lamps, shine;
        lamps = lamps_at(F.cam.xyz+rel,vec3(0.,1.,0.),vec3(0.,1.,0.),1.,shine);
        vec3 c = own*(mix(vec3(.55,.60,.66),vec3(.02,.024,.035),F.hour.x)+lamps*.5)+own*t.more.x*vec3(1.,.45,.14);
        oColour = vec4(finish(c,rel).rgb*k,k);
        return;
    }
    if ((kind == 0 || kind == 9 || kind == 1) && t.more.x < .95) s.emit = s.c*t.more.x;          // in a lit room
    vec3 c = light(s,rel,n);
    oColour = finish(c,rel);
    if (uWhich.y > .5) oColour = vec4(oColour.rgb*a,a);
}
)GLSL";
const char* const kCastFs = R"GLSL(
layout(binding=48) uniform sampler2DArray tColour;
layout(std140, binding=10) uniform Mats { Mat material[256]; };
layout(binding=57) uniform sampler2DArray tPicture;
layout(location=11) in vec4 v_col;
layout(location=12) in vec4 v_prop;
layout(location=13) flat in int v_item;
void main() {
    int kind = int(v_prop.z*255.+.5);
    if (kind==17 || (kind>=20 && kind!=23)) discard;
    if ((kind==18 || kind==19) && texture(tColour,vec3(v_uv,material[kind==18 ? 38 : 51].a.x)).a<.44) discard;
    if (kind == 2 || kind == 11 || kind == 8 || kind == 14) discard;
    Item t = item[v_item];
    if ((kind == 1 || kind == 13) && t.pic.x > -.5 && texture(tPicture,vec3(clamp(v_uv,vec2(.002),vec2(.998))*t.pic.yz,t.pic.x)).a < .4) discard;
}
)GLSL";
const char* const kGlowVs = R"GLSL(
struct Glow { vec4 p; vec4 c; };          // place, size; colour, reach
layout(std430, binding=29) readonly buffer Glows { Glow glow[]; };
layout(location=0) out vec2 v_q;
layout(location=1) flat out vec3 v_c;
void main() {
    Glow g = glow[gl_InstanceID];
    int i = int[6](0,1,2,2,1,3)[gl_VertexID];
    v_q = vec2(i&1,i>>1)*2.-1.;
    vec3 r = g.p.xyz-F.cam.xyz;
    float d = length(r);
    // Never smaller than a pixel or two: far lights stay lights.
    float s = max(g.p.w,d*F.port.w*1.6);
    v_c = g.c.rgb*(g.p.w*g.p.w)/(s*s)*(s > g.p.w ? 1.6 : 1.);
    v_c *= mix(exp(-d/max(F.air.x,1.)),1.,.25*F.year.y);
    vec3 l = vec3(r.x,-r.y,r.z), v = vec3(dot(F.row[0].xyz,l),dot(F.row[1].xyz,l),dot(F.row[2].xyz,l));
    v.xy += v_q*s;
    v.z += min(g.p.w*.25,d*.18);
    gl_Position = F.proj*vec4(v,1.);
    if (d > g.c.w) gl_Position = vec4(2.,2.,2.,1.);
}
)GLSL";
const char* const kGlowFs = R"GLSL(
layout(location=0) in vec2 v_q;
layout(location=1) flat in vec3 v_c;
layout(location=0) out vec4 oColour;
void main() {
    float r = length(v_q);
    if (r > 1.) discard;
    float a = exp(-r*r*7.)*.8+exp(-r*r*60.)*1.6;
    oColour = vec4(v_c*a*(1.-r),0.);
}
)GLSL";

struct Row { float m[3][4], tint[4], more[4], pic[4]; uint32_t sole[4]; };
static_assert(sizeof(Row) == 112, "Item in kItems");
struct Shape { GLuint vb = 0, ib = 0, vao = 0; GLsizei n = 0; bool soft = false; };
struct Run { int mesh; unsigned first, count; bool blend; };
struct Batch { GLuint rows = 0; std::vector<Run> run; unsigned items = 0; };
struct State {
    bool ok = false;
    GLuint program = 0, shadow = 0, glow = 0, empty = 0, sheet = 0, glows = 0, query[6] = {};
    std::vector<Shape> shape;
    std::vector<std::pair<int, int>> size;                 // of the pictures
    Batch still, moving;
    unsigned serial = ~0u, frames = 0;
    double ms = 0;
    Count count;
} st;

Maker<Gl> made(gl, "year");                                  // made.h: handed over first, asked for at the end, and kept
GLuint compile(GLenum kind, std::initializer_list<const char*> parts, const char* name) { return made.shader(kind, parts, name); }
GLuint link(GLuint a, GLuint b, const char* name) { return made.program({a, b}, name); }
struct Keep {
    GLint program, vao, func, mix[4], mask;
    GLboolean depth, cull, blend, scissor, stencil, offset;
    Keep() {
        gl.GetIntegerv(0x8B8D, &program); gl.GetIntegerv(0x85B5, &vao); gl.GetIntegerv(0x0B74, &func); gl.GetIntegerv(0x0B72, &mask);
        for (int i = 0; i < 4; ++i) gl.GetIntegerv(GLenum(i < 2 ? 0x80C9 - i : 0x80CD - i), &mix[i]);
        depth = gl.IsEnabled(DEPTH); cull = gl.IsEnabled(CULL); blend = gl.IsEnabled(BLEND);
        scissor = gl.IsEnabled(SCISSOR); stencil = gl.IsEnabled(STENCIL); offset = gl.IsEnabled(OFFSET);
    }
    static void set(GLenum what, GLboolean on) { on ? gl.Enable(what) : gl.Disable(what); }
    ~Keep() {
        gl.UseProgram(GLuint(program)); gl.BindVertexArray(GLuint(vao)); gl.DepthFunc(GLenum(func)); gl.DepthMask(GLboolean(mask));
        gl.BlendFuncSeparate(GLenum(mix[0]), GLenum(mix[1]), GLenum(mix[2]), GLenum(mix[3]));
        set(DEPTH, depth); set(CULL, cull); set(BLEND, blend); set(SCISSOR, scissor); set(STENCIL, stencil); set(OFFSET, offset);
    }
};
void pack(Batch& b, const std::vector<Item>& list) {
    static std::vector<std::pair<uint32_t, uint32_t>> order;            // model and pass, place in the list
    static std::vector<Row> rows;
    order.clear(); rows.clear(); b.run.clear();
    for (size_t i = 0; i < list.size(); ++i) {
        const Item& q = list[i];
        if (q.mesh < 0 || q.mesh >= int(st.shape.size())) continue;
        const bool blend = q.tint[3] < .999f || st.shape[size_t(q.mesh)].soft;
        order.push_back({uint32_t(q.mesh) | (blend ? 1u << 20 : 0u), uint32_t(i)});
    }
    std::sort(order.begin(), order.end());                 // original index breaks ties, no sort scratch allocation
    for (const auto& o : order) {
        const Item& q = list[o.second];
        Row r;
        memcpy(r.m, q.m, sizeof r.m);
        memcpy(r.tint, q.tint, sizeof r.tint);
        r.more[0] = q.glow; r.more[1] = float(q.move); r.more[2] = q.loose; r.more[3] = q.seed;
        const bool pic = q.picture >= 0 && q.picture < int(st.size.size());
        r.pic[0] = pic ? float(q.picture) : -1.f;
        r.pic[1] = pic ? float(st.size[size_t(q.picture)].first) / kSide : 1; r.pic[2] = pic ? float(st.size[size_t(q.picture)].second) / kSide : 1;
        r.pic[3] = q.reach;
        memcpy(r.sole,q.sole,sizeof r.sole);
        if (q.move==HOOF && q.loose>=1) swash::hoof(q.m,q.sole,q.loose); // JOY swash
        if (b.run.empty() || b.run.back().mesh != int(o.first & 0xFFFFF) || b.run.back().blend != (o.first >> 20 != 0))
            b.run.push_back({int(o.first & 0xFFFFF), unsigned(rows.size()), 0, o.first >> 20 != 0});
        ++b.run.back().count;
        rows.push_back(r);
    }
    b.items = unsigned(rows.size());
    if (b.items) gl.NamedBufferData(b.rows, GLintptr(rows.size() * sizeof(Row)), rows.data(), 0x88E8);
}
void run(const Batch& b, GLuint program, int pass) {
    if (!b.items) return;
    gl.BindBufferBase(SSBO, kBind, b.rows);
    for (const Run& r : b.run) {
        if (pass >= 0 && r.blend != (pass == 1)) continue;
        const Shape& s = st.shape[size_t(r.mesh)];
        const float which[4] = {float(r.first), float(pass), 0, 0};
        gl.ProgramUniform4fv(program, 0, 1, which);
        gl.BindVertexArray(s.vao);
        gl.DrawElementsInstanced(4, s.n, 0x1405, nullptr, GLsizei(r.count));
        ++st.count.draws;
        st.count.triangles += unsigned(s.n) / 3 * r.count;
    }
}
}

namespace {
bool functions(city::Loader load) {
    bool all = true;
#define X(R, N, A) gl.N = reinterpret_cast<decltype(gl.N)>(load("gl" #N)); all = all && gl.N;
    YEAR_GL(X) YEAR_GL1(X)
#undef X
    return all;
}
void programs() {
    using namespace city::glsl;
    const std::string out = std::string("#define VARY out\n") + vary, in = std::string("#define VARY in\n") + vary;
    st.program = link(compile(0x8B31, {head, out.c_str(), kItems, kVs}, "corners"), compile(0x8B30, {head, in.c_str(), kItems, surface, kFs}, "surfaces"), "surfaces");
    st.shadow = link(compile(0x8B31, {head, "#define SHADOW\n", out.c_str(), kItems, kVs}, "shadow corners"), compile(0x8B30, {head, in.c_str(), kItems, kCastFs}, "shadows"), "shadows");
    st.glow = link(compile(0x8B31, {head, kGlowVs}, "glow corners"), compile(0x8B30, {"#version 450 core\n", kGlowFs}, "glows"), "glows");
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
    if (!made.settle({&st.program, &st.shadow, &st.glow})) { why = "shaders"; close(); return false; }
    gl.CreateVertexArrays(1, &st.empty);
    gl.CreateBuffers(1, &st.still.rows); gl.CreateBuffers(1, &st.moving.rows); gl.CreateBuffers(1, &st.glows);
    gl.GenQueries(6, st.query);
    gl.CreateTextures(ARRAY2D, 1, &st.sheet);
    gl.TextureStorage3D(st.sheet, kLevels, 0x8058, kSide, kSide, kPictures);
    gl.TextureParameteri(st.sheet, 0x2801, 0x2703);
    gl.TextureParameteri(st.sheet, 0x2800, 0x2601);
    for (GLenum e : {0x2802u, 0x2803u}) gl.TextureParameteri(st.sheet, e, 0x812F);
    gl.TextureParameterf(st.sheet, 0x84FE, 8.f);
    st.ok = true;
    return true;
}
bool ready() { return st.ok; }
void close() {
    if (gl.DeleteBuffers && st.program) {
        for (Shape& s : st.shape) { const GLuint b[2] = {s.vb, s.ib}; gl.DeleteBuffers(2, b); gl.DeleteVertexArrays(1, &s.vao); }
        const GLuint b[3] = {st.still.rows, st.moving.rows, st.glows};
        gl.DeleteBuffers(3, b);
        gl.DeleteTextures(1, &st.sheet);
        gl.DeleteVertexArrays(1, &st.empty);
        gl.DeleteQueries(6, st.query);
    }
    made.handed();
    st = State();
}
int add(const kit::Mesh& m) {
    if (!st.ok) return -1;
    st.shape.emplace_back();                 // (its place first: what is on the card must be in the list, or nobody takes it down)
    Shape& s = st.shape.back();
    GLuint q[2];
    gl.CreateBuffers(2, q);
    s.vb = q[0]; s.ib = q[1];
    s.n = GLsizei(m.i.size());
    s.soft = !m.v.empty() && (m.v[0].k[2] == kit::GLASS || m.v[0].k[2] == kit::SHADE || m.v[0].k[2] == 14);       // glass, a shadow, smoke
    gl.CreateVertexArrays(1, &s.vao);
    gl.VertexArrayVertexBuffer(s.vao, 0, s.vb, 0, sizeof(kit::Vertex));
    gl.VertexArrayElementBuffer(s.vao, s.ib);
    gl.VertexArrayAttribFormat(s.vao, 0, 3, 0x1406, 0, offsetof(kit::Vertex, p));
    gl.VertexArrayAttribFormat(s.vao, 1, 4, 0x1400, 1, offsetof(kit::Vertex, n));
    gl.VertexArrayAttribFormat(s.vao, 2, 2, 0x1406, 0, offsetof(kit::Vertex, uv));
    gl.VertexArrayAttribFormat(s.vao, 3, 4, 0x1401, 1, offsetof(kit::Vertex, c));
    gl.VertexArrayAttribFormat(s.vao, 4, 4, 0x1401, 1, offsetof(kit::Vertex, k));
    for (GLuint i = 0; i < 5; ++i) { gl.EnableVertexArrayAttrib(s.vao, i); gl.VertexArrayAttribBinding(s.vao, i, 0); }
    gl.NamedBufferData(s.vb, GLintptr(m.v.size() * sizeof(kit::Vertex)), m.v.data(), 0x88E4);
    gl.NamedBufferData(s.ib, GLintptr(m.i.size() * 4), m.i.data(), 0x88E4);
    return int(st.shape.size()) - 1;
}
int pictures() { return int(st.size.size()); }
void repaint(int id, int w, int h, const uint32_t* rgba) {
    if (!st.ok || id < 0 || id >= int(st.size.size()) || w < 1 || h < 1 || w > kSide || h > kSide) return;
    st.size[size_t(id)] = {w, h};
    static std::vector<uint32_t> a, b;
    // Past its edge the picture goes on as its edge, so that its smaller copies do not bleed. Halved here: the card would
    // have to make the smaller copies of the whole stack.
    GLint store[4], from = 0;                              // the game leaves its own way of sending pictures behind
    constexpr GLenum way[4] = {0x0CF2, 0x0CF3, 0x0CF4, 0x0CF5};
    for (int i = 0; i < 4; ++i) { gl.GetIntegerv(way[i], &store[i]); gl.PixelStorei(way[i], i == 3 ? 4 : 0); }
    gl.GetIntegerv(0x88EF, &from);
    if (from) gl.BindBuffer(0x88EC, 0);
    a.resize(size_t(kSide) * kSide);
    for (int y = 0; y < kSide; ++y) for (int x = 0; x < kSide; ++x) a[size_t(y) * kSide + x] = rgba[size_t((std::min)(y, h - 1)) * w + (std::min)(x, w - 1)];
    for (int l = 0, n = kSide; l < kLevels; ++l, n /= 2) {
        gl.TextureSubImage3D(st.sheet, l, 0, 0, id, n, n, 1, 0x1908, 0x1401, a.data());
        if (n == 1) break;
        b.resize(size_t(n / 2) * (n / 2));
        for (int y = 0; y < n / 2; ++y) for (int x = 0; x < n / 2; ++x) {
            uint32_t s[4] = {}, k = 0;
            const uint32_t q[4] = {a[size_t(2 * y) * n + 2 * x], a[size_t(2 * y) * n + 2 * x + 1], a[size_t(2 * y + 1) * n + 2 * x], a[size_t(2 * y + 1) * n + 2 * x + 1]};
            for (uint32_t c : q) { const uint32_t t = (c >> 24) + 1; for (int i = 0; i < 3; ++i) s[i] += (c >> (8 * i) & 255) * t; s[3] += c >> 24; k += t; }
            b[size_t(y) * (n / 2) + x] = s[0] / k | (s[1] / k) << 8 | (s[2] / k) << 16 | (s[3] / 4) << 24;
        }
        a.swap(b);
    }
    for (int i = 0; i < 4; ++i) gl.PixelStorei(way[i], store[i]);
    if (from) gl.BindBuffer(0x88EC, GLuint(from));
}
int picture(int w, int h, const uint32_t* rgba) {
    if (!st.ok || int(st.size.size()) >= kPictures) return -1;
    st.size.push_back({1, 1});
    repaint(int(st.size.size()) - 1, w, h, rgba);
    return int(st.size.size()) - 1;
}
void place(Item& o, const double at[3], const kit::Mat& m) {
    const float t[3] = {m.t.x, m.t.y, m.t.z};
    for (int i = 0; i < 3; ++i) { for (int k = 0; k < 3; ++k) o.m[i][k] = m.m[i][k]; o.m[i][3] = float(at[i] + double(t[i])); }
}
void show(const std::vector<Item>& still, unsigned serial) {
    if (!st.ok || serial == st.serial) return;
    st.serial = serial;
    pack(st.still, still);
}
void draw(const city::View& v, const std::vector<Item>& moving, const std::vector<Glow>& glows) {
    if (!st.ok) return;
    (void)v;
    pack(st.moving, moving);
    st.count = {st.still.items + st.moving.items, 0, 0, unsigned(glows.size())};
    if (!st.count.items && glows.empty()) return;
    Keep keep;
    double origin[3];
    city::lend(origin);
    const unsigned slot = st.frames % 3 * 2;
    if (st.frames >= 3) {
        GLint there = 0;
        gl.GetQueryObjectiv(st.query[slot + 1], 0x8867, &there);
        if (there) {
            GLuint64 a = 0, b = 0;
            gl.GetQueryObjectui64v(st.query[slot], 0x8866, &a); gl.GetQueryObjectui64v(st.query[slot + 1], 0x8866, &b);
            st.ms = double(b - a) * 1e-6;
        }
    }
    gl.QueryCounter(st.query[slot], 0x8E28);
    ++st.frames;
    gl.Enable(DEPTH); gl.DepthFunc(0x0203); gl.DepthMask(1);
    for (GLenum e : {CULL, BLEND, SCISSOR, STENCIL, OFFSET}) gl.Disable(e);
    gl.BindSampler(kUnit, 0);
    gl.BindTextureUnit(kUnit, st.sheet);
    gl.UseProgram(st.program);
    run(st.still, st.program, 0); run(st.moving, st.program, 0);
    gl.Enable(BLEND);
    gl.BlendFuncSeparate(1, 0x0303, 0, 1);
    gl.DepthMask(0);
    run(st.still, st.program, 1); run(st.moving, st.program, 1);
    if (!glows.empty()) {
        static std::vector<float> g;
        g.clear();
        for (const Glow& q : glows) g.insert(g.end(), {q.p[0], q.p[1], q.p[2], q.size, q.rgb[0], q.rgb[1], q.rgb[2], q.reach});
        gl.NamedBufferData(st.glows, GLintptr(g.size() * 4), g.data(), 0x88E8);
        gl.BindBufferBase(SSBO, kBind, st.glows);
        gl.BlendFuncSeparate(1, 1, 0, 1);
        gl.UseProgram(st.glow);
        gl.BindVertexArray(st.empty);
        gl.DrawArraysInstanced(4, 0, 6, GLsizei(glows.size()));
    }
    gl.QueryCounter(st.query[slot + 1], 0x8E28);
}
void cast(const float* centre) {
    if (!st.ok || !(st.still.items + st.moving.items)) return;
    // The city has bound its frame and its map; what is on the move is a picture old, which nobody sees.
    gl.UseProgram(st.shadow);
    gl.ProgramUniform4fv(st.shadow, 1, 1, centre);
    gl.BindSampler(kUnit, 0);
    gl.BindTextureUnit(kUnit, st.sheet);
    const Count was = st.count;
    run(st.still, st.shadow, 0); run(st.moving, st.shadow, 0);
    st.count = was;
}
double milliseconds() { return st.ms; }
Count count() { return st.count; }
} }
