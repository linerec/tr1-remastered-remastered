// GLSL of the city renderer (city_gl.cpp). All positions are city units with y up; the last step turns y over.
#pragma once
#include "city_bounce_shaders.h"
#include "city_shops2.inl"
#include "city_goods3.inl"
#include "city_big2.inl"
#include "air_law.h"
#include "wind_law.h"
namespace trmod { namespace city { namespace glsl {

const char* const head = R"GLSL(#version 450 core
#extension GL_ARB_gpu_shader5 : enable
// What every point of the picture asks for again and again lies in uniform blocks: the card keeps those beside the program. Read
// from a storage buffer each number was a trip to the memory.
layout(std140, binding=8) uniform Frame {
    vec4 row[3];        // the level's view axes
    mat4 proj;
    vec4 cam;           // xyz, seconds
    vec4 sun;           // towards it, daylight
    vec4 hour;          // night, amber, lamps, hour
    vec4 mist;          // colour, strength
    vec4 air;           // clear, reach, reach of the modules, scale of the props' reach
    vec4 wet;           // rain, wet, snow, quality
    vec4 plane[6];      // round the camera
    vec4 light[3];      // the shadow maps' axes; w of the first: how deep they are, from the middle either way; of the second: what is missing of the sky's light (a film); of the third: the toe of developed()
    vec4 casc[3];       // centre round the camera, radius
    vec4 port;          // size, one over it
    vec4 level[2];      // heights of the openness layers
    uvec4 count;        // first prop, first chunk, module layers, textures there
    vec4 ship;          // the liner's lights: 1 on; lamps turned down for the television
    vec4 body_at, body[30];     // Lara, for her shadow: middle and reach; ends and radii of 15 capsules
    vec4 year;          // a dull sky, fog, new number plates (from August), the day
    vec4 breeze;        // xz whither the wind blows, y falling snow 0..1, w how hard
    vec4 leaf;          // the trees': how many, their colour over the summer's
    vec4 telly[5];      // the five channels: the light of their picture now, and which share of the sets is on up to this one
    vec4 fog;           // what one sees of it, how much mist lies on the water
    vec4 bank;          // its thickness out at sea over that here, the edge of the sea's fog, how much of the light it scatters, lamps on in it by day
    uvec4 beams;        // vehicles that burn a light: how many
    vec4 beam[20];      // the middle between its lamps, which of them burn (Thing.flags); the way it looks, its length
    vec4 over;          // the view from above (overhead() in city_gl.h): its middle x z, one over its width, 1 if it is there
    vec4 shed[2];       // the coach house at the manor (Shed in city_gl.h): its corners
    vec4 field;         // bounced light: one over the town's side, how strong sun and sky are for it, how bright the picture is developed (0: as it is)
    vec4 probe[2];      // its two boxes of points: the middle, how far the points are apart (0: there are none)
    vec4 art;           // 1 when there are: photographed rooms, goods for the windows, dirt
    vec4 was_row[3];    // the picture before this one: how the lens stood, how far it has gone since (w: 1 if it was kept)
    mat4 was_proj;
    vec4 was_by;
    vec4 guardAt, guardGlow;
    vec4 signals[12]; ivec4 signalCount; // railway signals
    vec4 coast[3];       // seconds, hour, field present; legs
    vec4 vapour;         // fog as a body of air: how much of the light is lost by the way, how high it reaches over the water, 1 if it is that, to the knees
    vec4 disc;          // direct sun colour, weight of the sky model at the two ends of the day
    vec4 fill;          // diffuse upper sky, signed elevation in degrees
    vec4 side;          // excess from the low sky towards the sun, degrees traversed in four minutes
    vec4 shipRange;      // first interior ship lamp, street power before photocells, end of ship lamps
    vec4 cells;         // homes, floodlights, displays, first lamp of the ship
    vec4 runoff[3];     // fishmongers' buckets on their days in the square
    vec4 front, strand, salt, flash, flare[4];
    vec4 shot, panes[8]; // GUNS
    vec4 thin;          // the law of the air (air_law.h)
    vec4 ebb;           // how high the sand is still dark from the tide, the corner of the swash's field (metres)
    vec4 shattered[64];
} F;
)GLSL" AIR_LAW WIND_LAW R"GLSL(
vec3 shot_light(vec3 p,vec3 n) {
    if(F.shot.w<=0.) return vec3(0.);
    vec3 d=F.shot.xyz-p;
    float r=dot(d,d), k=max(0.,1.-r/6200000.);
    return vec3(1.,.55,.21)*F.shot.w*k*k*(.13+max(0.,dot(n,d)*inversesqrt(1.+r)))/(1.+r/740000.);
}
)GLSL"
#include "city_front_lights.h"
#include "lamp_light.inl"
R"GLSL(
float grey() { return max(F.wet.x,F.year.x); }
// South of the town lies the open country, where only cars of hers are drawn; and there her coach house, whose roof lets no sun by.
bool abroad(vec3 p) { return p.z < -8192.; }
bool housed(vec3 p) { return all(greaterThan(p,F.shed[0].xyz)) && all(lessThan(p,F.shed[1].xyz)); }
bool roofed(vec3 p) {
    vec3 a = (F.shed[0].xyz-p)/F.sun.xyz, b = (F.shed[1].xyz-p)/F.sun.xyz, n = min(a,b), f = max(a,b);
    return min(f.x,min(f.y,f.z)) > max(max(n.x,max(n.y,n.z)),0.);
}
float lit_up() { return max(F.hour.z,F.bank.w); }          // the lamps are on
// Fog lies over the town as water in a dish: whether a place is under its face, and what what is over it leaves of the sun.
float sunk(vec3 p) { return F.vapour.z < .5 ? 1. : 1.-smoothstep(F.vapour.y*.62,F.vapour.y*1.15,p.y+2560.); }
float fog_edge(float x) { return F.bank.y < -1e8 ? 1. : pow(.10+.90*smoothstep(-30720.,30720.,x-F.bank.y),2.2); }
float fog_sun(vec3 p) { return F.vapour.z < .5 ? 1. : exp(-F.vapour.x*fog_edge(p.x)*max(F.vapour.y-(p.y+2560.),0.)/max(.12,F.sun.y)); }
struct Facade { vec3 o; float ax; float az; float cw, ch; uint dim; uint grid, mats, wall, trim, paint, frame, seed, chunk; };
struct Thing { vec3 p; uint pose; uint mesh; uint tint, seed; float reach; };
struct Mesh { vec3 c; float r; float scale; uint base; uint first0, first1, first2, count0, count1, count2; float edge0, edge1, edge2; uint flags; };
struct Mat { vec4 a; vec4 b; };     // layer, tiles per unit, roughness, metal; colour, flags
layout(std430, binding=9) readonly buffer Facades { Facade facade[]; };
layout(std430, binding=10) readonly buffer Things { Thing thing[]; };
layout(std430, binding=11) readonly buffer Meshes { Mesh mesh[]; };
layout(std430, binding=12) readonly buffer Cells { uint cell[]; };        // module or 0xFFFF in 16 bits, owner above
struct Moving { vec4 p; vec4 q; uint mesh, tint, seed, flags; };
layout(std430, binding=20) readonly buffer Movers { Moving moving[]; };
vec3 turned(vec3 v, vec4 q) { return v+2.*cross(q.xyz,cross(q.xyz,v)+q.w*v); }
// Damage (city_hurt.h). The top byte of a mover's flags says which row, from 1.
struct Hurt { vec4 at; uvec4 broken; vec4 dent[8]; vec4 way[8]; };
layout(std430, binding=29) readonly buffer Hurts { Hurt hurts[]; };
// How far the blows have pushed a point of the bodywork, and (w) how crumpled it is there. c: in the car's own axes.
vec4 crumple(uint row, vec3 c) {
    vec4 o = vec4(0.);
    uint n = min(hurts[row].broken.y,8u);
    for (uint i=0u;i<n;++i) {
        vec4 d = hurts[row].dent[i], w = hurts[row].way[i];
        float k = 1.-min(length(c-d.xyz)/d.w,1.);
        if (k <= 0. || d.w < 40.) continue;                     // the small ones are bullet holes
        k = k*k*(3.-2.*k);
        vec3 folds = sin(c.yzx*.055+c.zxy*.031+float(i)*2.1)+.6*sin(c.zxy*.13+c.xyz*.07);
        o.xyz += (w.xyz+folds*.17)*w.w*k;
        o.w = max(o.w,k*min(1.,w.w*.03));
    }
    float l = length(o.xyz);
    if (l > 130.) o.xyz *= 130./l;
    return o;
}
// A thing's own axes are right-handed, the city's (x east, y up, z north) are not: its front looks south.
vec3 laid(vec3 v) { return vec3(v.x,v.y,-v.z); }
const uint M_ALU=19u;       // walls of glass stand in this
const uint MILL_WINDOW=25u; // facade.MODULES, mill
bool is_lobby(uint m) { return m == 46u || m == 47u; } // lobby and lobby_door
layout(std140, binding=9) uniform Tables { vec4 origin; vec4 size[255]; };  // modules' nominal sizes, then materials
const float S = 1024.;
uint cell_module(uint c) { return cell[2u*c]; }
uint cell_owner(uint c) { return cell[2u*c+1u]; }
vec3 along(Facade f) { return vec3(f.ax,0.,f.az); }
vec3 outward(Facade f) { return vec3(f.az,0.,-f.ax); }
uvec2 dims(Facade f) { return uvec2(f.dim & 0xFFFFu, f.dim >> 16); }
vec4 clip_pos(vec3 rel) {
    vec3 l = vec3(rel.x,-rel.y,rel.z);
    return F.proj*vec4(dot(F.row[0].xyz,l),dot(F.row[1].xyz,l),dot(F.row[2].xyz,l),1.);
}
uint hash(uint x);
float rnd(uint x);
// The wind in a street tree: it bends as a whole and its boughs sway, wood and leaves by the same rule, so that a leaf
// stays on its twig.
vec3 swayed(vec3 q, vec3 root) {
    float k = F.breeze.w, w = F.cam.w*1.1+root.x*.0007+root.z*.0005, reach = min(length(q.xz)*.0009,1.6);
    float blow = gust(root.xz/434.,normalize(F.breeze.xz+1e-5),k,F.cam.w);       // the front that carries the leaves bends the tree
    vec3 g = vec3(sin(w+q.x*.0011+q.y*.0006),.5*sin(w*1.3+q.x*.0013+q.z*.0009),cos(w*.83+q.z*.0011+q.y*.0005))*(3.+34.*k*(.45+1.1*blow))*reach;
    g.xz += F.breeze.xz*min(q.y*q.y*8.5e-6,q.y*.036)*k*(.35+.65*k)*(.35+1.5*blow+.16*sin(F.cam.w*1.6+root.x*.0011+root.z*.0013));
    return g;
}
uint hash(uint x) { x ^= x>>16; x *= 0x7feb352du; x ^= x>>15; x *= 0x846ca68bu; return x ^ (x>>16); }
float rnd(uint x) { return float(hash(x) & 0xFFFFFFu)/16777216.; }
// One photocell per lantern. The same stable position drives its glass, pool, halo,
// reflections and scattering in fog. Negative powers are architectural floods.
vec3 lantern(vec3 c, vec3 p, bool flood) {
    float relay=frontDelay(p);
    if (F.strand.w>0. && relay>=0.) return c*frontLamp(relay);
    if (F.disc.w == 0.) return c;
    if (flood) return c*F.cells.y*(1.+F.disc.w);
    if (F.fill.w <= -3.5) return c;
    float start = 4.*fract(dot(p.xz,vec2(.000173,.000239)))-2.;
    float age = (start-F.fill.w)/max(.1,F.side.w);
    float heat = smoothstep(0.,1.,age);
    vec3 cold = vec3(.28,.045,.085)*c.r;
    vec3 glow = mix(cold,c,heat)*smoothstep(0.,.045,age);
    return mix(glow,c,F.bank.w);
}
vec3 lamp_colour(vec3 c, vec3 p, float power, uint id) {
    if (F.disc.w == 0. && F.strand.w==0.) return c;
    bool ship = F.cells.w >= 0. && float(id) >= F.cells.w && float(id) < F.shipRange.z;
    if (ship && float(id) >= F.shipRange.x) return c;
    return lantern(c,p,power < 0. || ship);
}
float street_power() { return F.disc.w > 0. ? F.shipRange.y : F.hour.z; }
float house_light() { return F.disc.w > 0. ? F.cells.x : F.hour.z; }
float display_light() { return max(F.cells.z,F.hour.z); }
uint paint565(uint t) { return ((t>>11)*255u/31u) | (((t>>5)&63u)*255u/63u)<<8 | ((t&31u)*255u/31u)<<16; }
vec3 rgb8(uint c) { vec3 v = vec3(c & 255u,(c>>8)&255u,(c>>16)&255u)/255.; return v*v*(v*.305306011+.682171111)+v*.012522878; }
)GLSL" CITY_SHOPS2_COMMON;

// ------------------------------------------------------------------------------------------------- what to draw
const char* const cull = R"GLSL(
layout(local_size_x=64) in;
struct Cmd { uint count, instances, first; int base; uint instance; };
layout(std430, binding=14) buffer Commands { Cmd cmd[]; };
layout(std430, binding=15) writeonly buffer Visible { uint visible[]; };
layout(std430, binding=21) readonly buffer Slots { uint slots[]; };       // a mesh's place among the commands, from 1
layout(std430, binding=16) readonly buffer Work { uvec2 work[]; };        // first item, how many | kind << 31
layout(location=0) uniform int uWrite;
layout(location=1) uniform vec4 uView[6];     // planes of this view, round the camera
layout(location=7) uniform vec4 uRule;        // modules within, props within (scale), least size, coarser by
layout(location=8) uniform vec4 uEye;         // where distances are measured from
// So much fog lies before it that nothing of it would be seen.
bool drowned(vec3 c, float r) {
    if (F.vapour.z < .5 || uEye.w > 2.) return false;
    float d = length(c)-r, face = F.vapour.y*.62, a = F.cam.y+2560., b = a+c.y+r;
    if (d < 9000. || F.vapour.x*d < 5.) return false;
    float under = max(a,b) <= face ? 1. : min(a,b) >= face ? 0. : (face-min(a,b))/abs(b-a);
    return d*under*F.vapour.x*.60*min(fog_edge(F.cam.x),fog_edge(F.cam.x+c.x)) > 5.4;
}
bool outside(vec3 c, float r) {
    for (int i=0;i<6;++i) if (dot(uView[i].xyz,c)+uView[i].w < -r) return true;
    return drowned(c,r);
}
void main() {
    uvec2 w = work[gl_WorkGroupID.x];
    uint n = w.y & 0x3FFFFFFFu, i = gl_LocalInvocationID.x;
    if (i >= n) return;
    uint id = w.x+i, slot;
    if ((w.y>>31) != 0u) {
        uint module = cell_module(id);
        if (module > 0xFFFEu) return;                            // above: its house stands open (city_rooms_gl.cpp)
        Facade f = facade[cell_owner(id)];
        uvec2 d = dims(f);
        uint k = id-f.grid;
        vec3 c = f.o + along(f)*((float(k%d.x)+.5)*f.cw) + vec3(0.,(float(k/d.x)+.5)*f.ch,0.) - F.cam.xyz;
        float far = length(c-uEye.xyz);
        if (far > uRule.x || dot(outward(f),uEye.xyz-c) < -900.*uEye.w || outside(c,.5*length(vec2(f.cw,f.ch))+320.)) return;
        slot = slots[module]*2u-2u + (far*uRule.w > mesh[module].edge0 ? 1u : 0u);
        id |= 0x80000000u;
    } else if ((w.y & 0x40000000u) != 0u) {
        Moving t = moving[id];
        Mesh m = mesh[t.mesh];
        vec3 c = t.p.xyz+turned(laid(m.c*t.p.w),t.q)-F.cam.xyz;
        float r = m.r*t.p.w, far = length(c-uEye.xyz);
        if (r < far*uRule.z || outside(c,r)) return;
        slot = slots[t.mesh]*2u-2u + (far*uRule.w > m.edge0*t.p.w ? 1u : 0u);
        id |= 0x20000000u;
    } else {
        Thing t = thing[id];
        Mesh m = mesh[t.mesh & 0xFFFFu];
        float s = float(t.pose>>16)/4096., a = float(t.pose & 0xFFFFu)*(6.28318531/65536.);
        vec3 q = m.c*s;
        vec3 c = t.p + vec3(cos(a)*q.x+sin(a)*q.z, q.y, sin(a)*q.x-cos(a)*q.z) - F.cam.xyz;
        float r = m.r*s, far = length(c-uEye.xyz);
        if ((t.mesh>>27 & 1u) != 0u && uEye.w > 500.) return;       // the inside of a ship throws no shadow
        float reach = t.reach*uRule.y*((m.flags & 0x10000u) != 0u ? 2. : 1.);      // a street tree is a landmark
        if (t.reach <= 0. || far-r > reach || r < far*uRule.z || outside(c,r)) return;
        slot = slots[t.mesh & 0xFFFFu]*2u-2u + (far*uRule.w > m.edge0*s ? 1u : 0u);
    }
    uint at = atomicAdd(cmd[slot].instances,1u);
    if (uWrite != 0) visible[cmd[slot].instance+at] = id;
}
)GLSL";
const char* const prefix = R"GLSL(
layout(local_size_x=1) in;
struct Cmd { uint count, instances, first; int base; uint instance; };
layout(std430, binding=14) buffer Commands { Cmd cmd[]; };
layout(location=0) uniform uvec2 uSpan;       // commands, room
layout(location=1) uniform uint uFrom;        // the first free place
void main() {
    uint at = uFrom;
    for (uint i=0u;i<uSpan.x;++i) {
        uint n = cmd[i].instances;
        cmd[i].instance = at;
        if (at+n > uSpan.y) { n = 0u; cmd[i].count = 0u; }
        at += n;
        cmd[i].instances = 0u;
    }
}
)GLSL";

// How often each mesh is drawn, handed on to the commands of its parts (city_gl.cpp, Lists).
const char* const spread = R"GLSL(
layout(local_size_x=64) in;
struct Cmd { uint count, instances, first; int base; uint instance; };
layout(std430, binding=14) readonly buffer Commands { Cmd cmd[]; };
layout(std430, binding=15) buffer Parts { Cmd part[]; };
layout(location=0) uniform uvec2 uSpan;       // commands, lists of parts
void main() {
    uint i = gl_GlobalInvocationID.x;
    if (i >= uSpan.x*uSpan.y) return;
    uint k = i%uSpan.x;
    part[i].instances = part[i].count != 0u ? cmd[k].instances : 0u;
    part[i].instance = cmd[k].instance;
}
)GLSL";

// ------------------------------------------------------------------------------------------------- corners
const char* const vary = R"GLSL(
layout(location=0) VARY vec3 v_rel;         // from the camera
layout(location=1) VARY vec3 v_tex;         // where the material's picture is measured
layout(location=2) VARY vec3 v_n;           // in the frame of tex
layout(location=3) VARY vec2 v_uv;
layout(location=4) VARY float v_ao;
layout(location=5) flat VARY vec4 v_axis;   // x and z of that frame
layout(location=6) flat VARY uint v_mat;
layout(location=7) flat VARY uint v_tint;
layout(location=8) flat VARY uint v_seed;
layout(location=9) flat VARY uint v_kind;   // 0 chunk, 1 thing, 2 module, 3 far front, 4 moving
layout(location=10) flat VARY vec4 v_room;  // cell size, column, row
)GLSL";
const char* const mesh_vs = R"GLSL(
layout(location=0) in ivec4 aPos;
layout(location=1) in uvec4 aNor;
layout(location=2) in uvec2 aUV;
layout(location=3) in uint aId;
struct Sheet { vec4 a; vec4 b; };
layout(std140, binding=10) uniform Sheets { Sheet sheets[256]; };            // Mats, for its flags
#ifdef SHADOW
uniform vec4 uCast;     // the shadow view: centre, radius
#endif
invariant gl_Position;  // depth goes first with a program of its own: the others have to come to the very same number
void main() {
    vec3 n = vec3(ivec3(aNor.xyz<<24)>>24)/127.;
    uint mat = uint(aPos.w);
    v_ao = float(aNor.w)/255.;
    v_uv = vec2(aUV)*(16./65535.)-8.;
    v_room = vec4(0.);
    float lift = 0.;
    vec3 p;
    if ((aId>>31) != 0u) {
        uint c = aId & 0x7FFFFFFFu, module = cell_module(c);
        Facade f = facade[cell_owner(c)];
        uvec2 d = dims(f);
        uint k = c-f.grid;
        vec2 at = vec2(k%d.x,k/d.x);
        vec3 q = vec3(aPos.xyz)*mesh[module].scale;
        vec2 fit = vec2(f.cw,f.ch)/size[module].xy;
        q.xy *= fit;
        n = normalize(vec3(n.xy/fit,n.z));
        vec3 l = vec3((at.x+.5)*f.cw+q.x, at.y*f.ch+q.y, q.z);
        p = f.o+along(f)*l.x+vec3(0.,l.y,0.)+outward(f)*l.z;
        v_axis = vec4(f.ax,f.az,f.az,-f.ax);
        v_tex = vec3(l.x,p.y,l.z);
        v_kind = 2u;
        v_seed = f.seed ^ (k*2654435u);
        v_room = vec4(f.cw,f.ch,at);
        if (mat==0u && module==27u && (f.frame>>16)==0xfac0u && (f.frame&8192u)!=0u) {
            v_room = vec4(vec2(d)*vec2(f.cw,f.ch),float(f.frame&8191u),-.5);
            v_uv = l.xy;
        }
        // The spare trim alpha of a serviced yard holds its boiler sockets.
        if (module == 14u && mat == 0u && (f.trim>>24) != 255u &&
            at.x < 7. && (f.trim & (1u<<(24u+uint(at.x)))) != 0u)
            v_room.w = -f.o.y-32768.;
        v_tint = 0xFFFFFFFFu;
        if (mat < 4u) {
            bool is_sh = shops2_is_shop(module);
            uint sp = (mat == 2u && is_sh) ? shops2_pick_paint(f.seed, k, f.paint, module) : f.paint;
            if (mat == 2u && is_sh) v_uv = vec2(q.x / f.cw + .5, max(l.y, 0.0) + 100.0);
            v_tint = mat==0u ? f.wall : (mat==1u ? f.trim : (mat==2u ? sp : f.frame));
            mat = mat==0u ? f.mats & 255u : (mat==1u ? (f.mats>>8) & 255u : (f.mats>>16) & 255u);
        } else if (mat == uint(origin.x) || mat == 6u) v_tint = shops2_is_shop(module) ? shops2_pick_paint(f.seed, k, f.paint, module) : f.paint;      // awnings, signs
        else if (mat == 4u && (f.mats & 255u) == M_ALU) v_tint = f.paint & 0xFFFFFFu;     // coated glass: no alpha
        else if (mat == 4u && module == MILL_WINDOW) v_tint = 0x00484234u;
        else if (mat == 5u && is_lobby(module)) v_tint = 0x01000000u;
        else if ((mat == 21u || mat == 45u) && (module == 12u || module == 13u || module == 27u || module == 45u))
            v_tint = 0xFF414142u;
    } else if ((aId>>30) != 0u) {
        uint c = aId & 0x3FFFFFFFu, side = uint(origin.y);
        p = vec3((float(c/side)+.5)*origin.z, origin.w, (float(c%side)+.5)*origin.z)+vec3(aPos.xyz)*2.;
        v_axis = vec4(1.,0.,0.,1.);
        v_tex = p;
        v_kind = 0u;
        v_tint = paint565(aUV.x);
        v_seed = 0u;
        if (sheets[mat].b.a == 32769.) v_room.w = 3.;          // printed on the surface itself
        // Only the marked gables2 window quads use these atlas wraps.
        if (v_room.w == 3. && v_uv.x > 3.99) {
            v_room.z = v_uv.x > 5.99 ? 2. : 1.;
            v_uv.x -= (v_room.z+1.)*(8192.*16./65535.);
        }
    } else if ((aId>>29) != 0u) {
        Moving t = moving[aId & 0x1FFFFFFFu];
        vec3 q = vec3(aPos.xyz)*mesh[t.mesh].scale;
        // Shading works in a frame of x and z only: a leaning body turns its corners and normals instead.
        v_axis = vec4(1.,0.,0.,1.);
        // A door or a bonnet knows how high it hangs: dirt gathers below. A damaged part knows all of its place.
        v_tex = q+vec3(0.,float(t.flags>>16&255u)*8.,0.);
        uint row = t.flags>>24;
        if (row != 0u) {
            vec3 c = v_tex = q+hurts[row-1u].at.xyz;
            vec4 bent = crumple(row-1u,c);
            q += bent.xyz;
            // Lamps, plates and shut lines lie on sheets of far fewer corners, which bend otherwise: they come forward.
            if ((uint(sheets[mat].b.a) & (128u|512u|1024u)) != 0u) lift = 13.+20.*bent.w;
            // which pane this is, and which lamp
            uint pane = abs(n.x) > .7 ? (c.x > 0. ? 2u : 4u)+(c.z > hurts[row-1u].at.w ? 0u : 1u) : (n.z > 0. ? 0u : 1u);
            v_room.z = float(row);
            v_room.w = float(pane+8u*((c.z > 0. ? 0u : 2u)+(c.x > 0. ? 0u : 1u)));
        }
        p = t.p.xyz+turned(laid(q*t.p.w),t.q);
        if ((mesh[t.mesh].flags & 0x10000000u)!=0u) { // JOY toys
            float hem=smoothstep(0.,300.,mesh[t.mesh].c.y+160.-q.y);
            float gust=float(t.seed&65535u)*.000095875;
            p.xy+=vec2(-87.,54.)*hem*(.68+.23*sin(gust+q.z*.009)+.09*sin(3.*gust+q.y*.02));
        }
        if ((mesh[t.mesh].flags & 0x20000000u)!=0u) { // JOY toys
            float span=max(1.,mesh[t.mesh].r*.86);
            p.y-=float(t.seed&65535u)*(1.-smoothstep(0.,span,length(q.xz-mesh[t.mesh].c.xz)));
        }
        if ((mesh[t.mesh].flags & 0x40000000u)!=0u) { float h=float(t.seed&255u), press=float(t.seed>>8&255u)/255., bend=float(t.seed>>16&255u)-128.; vec3 c=t.p.xyz+turned(vec3(0,h*t.p.w,0),t.q); p.xz+=(p.xz-c.xz)*press*.52+vec2(.55,.23)*bend*smoothstep(h*1.28,h*2.47,q.y)*t.p.w; p.y=max(c.y-h*t.p.w,p.y-press*(p.y-c.y+h*t.p.w)); }
        p += normalize(F.cam.xyz-p)*lift;
        n = turned(laid(n),t.q);
        v_kind = 4u;
        v_seed = (mesh[t.mesh].flags & 4u) != 0u ? t.seed & 0xFFFFu : t.seed;
        v_tint = t.tint;
        v_room.y = -float(mesh[t.mesh].flags >> 24 & 7u);
        v_room.x = float(t.flags & 0xFFFFu);
        if (mat == 0u || mat == 1u || mat == 3u) v_tint = 0xFFE4ECF0u;
        if (mat < 4u) mat = uint(size[1].z);
        if (aUV.y == 0u || (mat==62u && aUV.y>=38300u && aUV.y<=38307u)) { v_tint = paint565(aUV.x); v_room.y = 1.; }       // a face with paint of its own (kit.py)
    } else {
        Thing t = thing[aId];
        float s = float(t.pose>>16)/4096., a = float(t.pose & 0xFFFFu)*(6.28318531/65536.);
        vec3 q = vec3(aPos.xyz)*mesh[t.mesh & 0xFFFFu].scale;
        v_axis = vec4(cos(a),sin(a),sin(a),-cos(a));
        v_tex = q;
        if ((mesh[t.mesh & 0xFFFFu].flags & 4u) != 0u) {         // stands on a slope: its rise ahead and to the side
            vec2 k = vec2(ivec2(uvec2(t.seed<<8,t.seed))>>24)/256.;
            vec3 z = normalize(vec3(0.,k.x,1.)), y = normalize(cross(z,vec3(1.,k.y,0.)));
            mat3 lean = mat3(cross(y,z),y,z);
            q = lean*q; n = lean*n;
        }
        uint mflags = mesh[t.mesh & 0xFFFFu].flags;
        if ((mflags & 0x210000u) == 0x200000u) {  // slight angle on pasted posters
            uint ph = hash(uint(int(t.p.x*4.)) ^ uint(int(t.p.y*4.))*7919u ^ uint(int(t.p.z*4.))*104729u);
            float ang = (rnd(ph)-.5)*.105;
            float cr = cos(ang), sr = sin(ang);
            q.xy = vec2(cr*q.x-sr*q.y, sr*q.x+cr*q.y);
            n.xy = vec2(cr*n.x-sr*n.y, sr*n.x+cr*n.y);
        }
        uint tsp = (mflags & 0x10000u) != 0u ? ((mflags >> 20) & 15u) : 0u;
        if (tsp >= 1u && tsp <= 7u) {                            // per-tree crown individuality above the collision trunk
            float hw = smoothstep(950.,2100.,q.y);
            float sx = .90+.20*rnd(t.seed+71u), sz = .90+.20*rnd(t.seed+73u), sy = .94+.12*rnd(t.seed+79u);
            vec2 lean = vec2(rnd(t.seed+83u)-.5,rnd(t.seed+89u)-.5)*210.;
            q.x = mix(q.x,q.x*sx+lean.x,hw);
            q.z = mix(q.z,q.z*sz+lean.y,hw);
            q.y = q.y+max(0.,q.y-950.)*(sy-1.);
            v_tex = q;
        }
        vec3 g = q*s;
        uint cat = mflags & 0xC0000u;
        if (cat!=0u) {                                         // holds_tabby.py, lying or sitting
            float phase = F.cam.w+float(t.seed%31u), neck = cat==0x40000u ? 78. : 138.;
            float ear = smoothstep(neck+16.,neck+39.,q.y)*smoothstep(8.,17.,q.x);
            float turn = smoothstep(.87,.995,sin(phase*1.19)) * ear;
            g.xz += vec2(4.,-9.)*turn;
            float breath = sin(phase*2.1)*smoothstep(12.,neck*.7,q.y)*(1.-smoothstep(neck*.76,neck,q.y));
            g.xy += vec2(q.x*.034,1.5)*breath;
            v_room.w = -1.;
        }
        if ((mflags & 0x10000u) != 0u) g += swayed(q,t.p);
        if (mat == uint(size[0].z)) {                            // and a spray of leaves trembles from its stalk on
            float k = F.breeze.w, w = F.cam.w*(4.+3.*k)+t.p.x*.003, far = fract(v_uv.y*2.-.001);
            g += vec3(sin(w+q.x*.021),sin(w*1.21+q.z*.017),cos(w*.87+q.y*.019))*(1.2+11.*k*(.5+gust(t.p.xz/434.,normalize(F.breeze.xz+1e-5),k,F.cam.w)))*far;
        }
        p = t.p+vec3(v_axis.x*g.x+v_axis.z*g.z, g.y, v_axis.y*g.x+v_axis.w*g.z);
        v_kind = 1u;
        v_seed = (mflags & 4u) != 0u ? t.seed & 0xFFFFu : t.seed;
        v_tint = t.tint;
        if (mat == 0u || mat == 1u || mat == 3u) v_tint = 0xFFE4ECF0u;
        if (mat < 4u) mat = uint(size[1].z);
        v_room.y = -float(mflags >> 24 & 7u);
        v_room.x = float((t.mesh>>16) & 0x3FFFu);
        if (F.coast[0].w>0. && (t.mesh & 0xFFFFu)==uint(F.coast[0].w)) v_room.w=2.;
        v_room.z = (mflags & 0x10000u) != 0u ? (tsp > 0u ? float(tsp) : 15.) : 0.;       // species id (15: legacy seasonal tree)
        if (aUV.y == 0u || (mat==62u && aUV.y>=38300u && aUV.y<=38307u)) { v_tint = paint565(aUV.x); v_room.y = 1.; }
        // Surveyed masonry on a placed building. Keep its own local UV frame.
        if ((aUV.y>>12)==13u && ((mat>=7u && mat<=20u) || (mat>=79u && mat<=82u))) {
            v_tint = paint565(aUV.x);
            v_room.yz = vec2(2.,float(aUV.y&255u));
            if (mat==9u && (aUV.y&255u)==136u) {
                // Shared lock-up backs. Vary the stock by court, without
                // changing the brickwork on the piers and garage doors.
                uint firing = uint(t.p.z/1024.)&3u;
                v_tint = min(255u,(v_tint&255u)+4u*firing) | (v_tint&65280u) |
                         ((max(v_tint>>16,3u*firing)-3u*firing)<<16);
            }
            v_uv = vec2((aUV.y>>8)&3u,(aUV.y>>10)&3u)/3.;
        }
    }
)GLSL"
#include "city_bloom.inl" // JOY bloom
R"GLSL(
    v_mat = mat;
    v_n = n;
    v_rel = p-F.cam.xyz;
    bool pane = mat == uint(size[6].z) && (v_kind == 1u || v_kind == 4u);          // car windows let light and looks through
    if (pane && v_uv.y > 3.) v_rel *= 1.-14./length(v_rel);      // the dark under a car lies on the road
#ifdef SHADOW
    vec3 q = v_rel-uCast.xyz;
    gl_Position = vec4(dot(q,F.light[0].xyz)/uCast.w,dot(q,F.light[1].xyz)/uCast.w,max(-1.,-dot(q,F.light[2].xyz)/F.light[0].w),1.);
    if (pane || (v_kind == 0u && v_room.w == 3.)) gl_Position = vec4(2.,2.,2.,1.);
#else
    gl_Position = clip_pos(v_rel);
#ifdef CLEAR
    if (!pane || v_uv.x < -6.) gl_Position = vec4(2.,2.,2.,1.);
#else
    if (pane && v_uv.x > -6.) gl_Position = vec4(2.,2.,2.,1.);
#endif
    if (v_kind == 0u && v_room.w == 3.) gl_Position.z -= .65e-6*gl_Position.w;
    if (v_kind == 0u && mat == uint(size[5].z)) gl_Position.z -= 1.2e-6*gl_Position.w;     // paint lies on the road
    if (v_kind == 1u && size[13].z >= 0. && mat == uint(size[13].z+.5)) gl_Position.z -= 1.0e-6*gl_Position.w;
#endif
}
)GLSL";
// Fronts as flat pictures: every wall beyond the modules' reach, and all bare walls.
const char* const front_vs = R"GLSL(
#ifdef SHADOW
uniform vec4 uCast;     // the shadow view: centre, radius
#endif
layout(location=3) in uint aId;
invariant gl_Position;
void main() {
    Facade f = facade[gl_InstanceID];
    uvec2 d = dims(f);
    vec2 e = vec2(float(d.x)*f.cw,float(d.y)*f.ch);
    int i = int[6](0,1,2,2,1,3)[gl_VertexID];
    vec2 q = vec2(i&1,i>>1)*e;
    vec3 p = f.o+along(f)*q.x+vec3(0.,q.y,0.);
    v_rel = p-F.cam.xyz;
    v_axis = vec4(f.ax,f.az,f.az,-f.ax);
    v_tex = vec3(q.x,p.y,0.);
    v_n = vec3(0.,0.,1.);
    v_uv = q/vec2(f.cw,f.ch);
    v_ao = 1.;
    v_kind = 3u;
    v_mat = f.mats & 255u;
    v_tint = f.wall;
    v_seed = uint(gl_InstanceID);
    v_room = vec4(f.cw,f.ch,vec2(d));
#ifdef SHADOW
    vec3 c = v_rel-uCast.xyz;
    gl_Position = vec4(dot(c,F.light[0].xyz)/uCast.w,dot(c,F.light[1].xyz)/uCast.w,max(-1.,-dot(c,F.light[2].xyz)/F.light[0].w),1.);
#else
    gl_Position = clip_pos(v_rel);
    if (dot(outward(f),F.cam.xyz-f.o) < 0.) gl_Position = vec4(2.,2.,2.,1.);
#endif
}
)GLSL";
// The leaves' picture (trees.py): how much leaf there is in the first half's opacity; in the second, leaf by leaf, when it
// falls and when it turns, and the bare twigs. Read without a filter: a number between two leaves is nobody's.
#define CITY_FOLIAGE R"GLSL(
// JOY bloom. The vertex carries fullness, turn, species and flower in v_room.
int foliage(float leaf, sampler2DArray numbers, float sp, out float turns) {
    vec2 uv = vec2(v_uv.x,1.-v_uv.y);
    int lod = clamp(int(textureQueryLod(numbers,uv).x+.5),0,9), n = 1024>>lod;
    vec4 c = texelFetch(numbers,ivec3(clamp(ivec2(uv*float(n)),ivec2(0),ivec2(n-1)),int(size[0].w)),lod);
    turns = c.y;
    if (c.z > .67) return 2;
    if (leaf < .5) return 0;
    if (sp < .5) return c.w > .5 ? 0 : 1;
    float rank = .76*c.x+.24*fract(dot(floor(v_tex*.002),vec3(.39,.57,.23)));
    if (rank < v_room.w && (sp == 5. || c.w > .5)) return 3;
    if (rank > v_room.x) return 0;
    if (c.w > .5) return sp==5. || sp==6. ? 4 : 0;
    return 1;
}
// Seasonal visibility of tree_ground sheet: TL fallen autumn leaves, TR May blossom petals, BL iron grate, BR soil pit.
bool tree_ground_keep(float a) {
    if (v_uv.y > .5) {
        if (v_uv.x < .5) {
            float aut = smoothstep(256.,284.,F.year.w)*(1.-smoothstep(326.,350.,F.year.w));
            return aut > .04 && a >= mix(.96,.38,aut);
        } else {
            float pet = smoothstep(80.,94.,F.year.w)*(1.-smoothstep(130.,150.,F.year.w));
            return pet > .04 && a >= mix(.86,.26,pet);
        }
    }
    return a >= .48;
}
)GLSL"
// Under a car that stands on the level's ground (Shade in city_gl.h): its shadow, and the sky it keeps off.
const char* const under_vs = R"GLSL(
layout(location=0) uniform vec4 uAt[4];       // its middle on the ground, half its width; its right, how far ahead; its way, how far behind; up
layout(location=0) out vec3 v_rel;
layout(location=1) out vec2 v_at;
void main() {
    vec2 k = vec2(gl_VertexID==1||gl_VertexID==3||gl_VertexID==4 ? 1. : 0.,gl_VertexID==2||gl_VertexID==4||gl_VertexID==5 ? 1. : 0.);
    v_at = mix(vec2(-uAt[0].w,-uAt[2].w)-640.,vec2(uAt[0].w,uAt[1].w)+640.,k);
    v_rel = uAt[0].xyz+uAt[1].xyz*v_at.x+uAt[2].xyz*v_at.y+uAt[3].xyz*4.;
    gl_Position = clip_pos(v_rel);
}
)GLSL";
const char* const under_fs = R"GLSL(
layout(location=0) uniform vec4 uAt[4];
layout(location=0) in vec3 v_rel;
layout(location=1) in vec2 v_at;
layout(binding=51) uniform sampler2DArrayShadow tShadow;
out vec4 oColour;
void main() {
    vec2 out_ = vec2(abs(v_at.x)-uAt[0].w,max(v_at.y-uAt[1].w,-uAt[2].w-v_at.y));
    float d = length(max(out_+60.,0.)), deep = smoothstep(-60.,60.,-out_.x)*smoothstep(0.,380.,-out_.y);       // from the tyres inwards it is all but black
    float k = mix(.60,.94,deep)*exp(-d*d/(150.*150.)), sun = F.sun.w*(1.-.85*grey());
    if (sun > .01 && F.casc[0].w > 0. && !roofed(F.cam.xyz+v_rel)) {
        vec3 q = v_rel+uAt[3].xyz*20.-F.casc[0].xyz;
        vec2 u = vec2(dot(q,F.light[0].xyz),dot(q,F.light[1].xyz))/F.casc[0].w;
        float z = -dot(q,F.light[2].xyz)/F.light[0].w*.5+.5, t = 1./float(textureSize(tShadow,0).x), lit = 0.;
        for (int i=0;i<9;++i) lit += texture(tShadow,vec4(u*.5+.5+vec2(i%3-1,i/3-1)*t*1.6,0.,z-4.8/F.light[0].w));
        float edge = max(out_.x,out_.y);
        k = 1.-(1.-k)*(1.-.52*sun*(1.-lit/9.)*(1.-smoothstep(480.,630.,edge)));
    }
    oColour = vec4(vec3(1.-k)+vec3(0.,.01,.025)*k,1.);
}
)GLSL";
const char* const shadow_fs = CITY_FOLIAGE R"GLSL(
layout(binding=48) uniform sampler2DArray tColour;
layout(binding=49) uniform sampler2DArray tShape;
struct Mat_ { vec4 a; vec4 b; };
layout(std140, binding=10) uniform Mats { Mat_ material[256]; };
void main() {
    if (size[13].z >= 0. && v_mat == uint(size[13].z+.5)) discard;
    if (v_mat == uint(size[0].z) && (v_kind == 1u || v_kind == 4u)) {
        vec2 q = v_uv-.5;
        float t;
        if (F.count.w != 0u ? foliage(texture(tColour,vec3(v_uv.x,1.-v_uv.y,size[0].w)).a,tShape,v_kind == 1u ? v_room.z : 0.,t) == 0 : dot(q,q) > .2) discard;
    } else if (v_kind == 1u && (uint(material[v_mat].b.a) & 1u) != 0u && F.count.w != 0u) {
        if (texture(tColour,vec3(v_uv.x,1.-v_uv.y,material[v_mat].a.x)).a < .5) discard;
    }
    // Nets, church windows and glass roofs let the sun in.
    uint net = uint(size[7].z);
    if ((v_kind == 1u || v_kind == 4u) && ((v_mat >= net && v_mat <= net+2u) || (v_mat == 4u && v_uv.x < -6.))) discard;
}
)GLSL";

// Depth alone. What is cut out of a picture (leaves, letters of a shop sign) says here where it is not.
const char* const solid_fs = R"GLSL(
void main() {}
)GLSL";
const char* const cut_fs = CITY_FOLIAGE R"GLSL(
layout(binding=48) uniform sampler2DArray tColour;
layout(binding=49) uniform sampler2DArray tShape;
layout(binding=55) uniform sampler2D tSigns;
struct Mat_ { vec4 a; vec4 b; };
layout(std140, binding=10) uniform Mats { Mat_ material[256]; };
void main() {
    uint m = v_mat;
    if (m == 6u) {
        uint k = hash(v_seed)%64u;
        if (F.count.w == 0u || texture(tSigns,(vec2(k%4u,k/4u)+clamp(vec2(v_uv.x,1.-v_uv.y),0.01,.99))/vec2(4.,16.),-.55).a < .26) { if (v_kind == 2u) discard; }
        return;
    }
    if (v_kind == 0u && dot(v_rel,v_rel) > (abs(v_n.y) < .5 ? 64500.*64500. : 17000.*17000.)) discard;
    vec4 c = F.count.w != 0u ? texture(tColour,vec3(v_uv.x,1.-v_uv.y,material[m].a.x)) : vec4(material[m].b.rgb,step(dot(v_uv-.5,v_uv-.5),.2));
    float turns;
    if (size[13].z >= 0. && m == uint(size[13].z+.5) && F.count.w != 0u) { if (!tree_ground_keep(c.a)) discard; }
    else if (m == uint(size[0].z) && F.count.w != 0u) { if (foliage(c.a,tShape,v_kind == 1u ? v_room.z : 0.,turns) == 0) discard; }
    else if (v_kind == 0u) {
        float f0 = abs(v_n.y) < .5 ? 42000. : 10500., f1 = abs(v_n.y) < .5 ? 64000. : 16800.;
        float fade = smoothstep(f0,f1,length(v_rel));
        if (F.count.w == 0u || c.a < .33 || fade > fract(dot(floor(gl_FragCoord.xy),vec2(.754878,.56984)))) discard;
    } else if (c.a < .5) discard;
}
)GLSL";
// The far fronts' depth: where the modules themselves stand there is no picture of them.
const char* const wall_fs = R"GLSL(
void main() {
    Facade f = facade[v_seed];
    uvec2 d = dims(f), c = min(uvec2(max(v_uv,vec2(0.))),d-1u);
    if ((cell_module(f.grid+c.y*d.x+c.x) & 0xFFFFu) == 0xFFFFu) return;
    vec3 mid = f.o+along(f)*((float(c.x)+.5)*f.cw)+vec3(0.,(float(c.y)+.5)*f.ch,0.)-F.cam.xyz;
    if (length(mid) < F.air.z) discard;
}
)GLSL";

// ------------------------------------------------------------------------------------------------- materials and light
const char* const surface = R"GLSL(
layout(binding=48) uniform sampler2DArray tColour;      // rgb, opacity
layout(binding=49) uniform sampler2DArray tShape;       // normal, roughness, height
layout(binding=50) uniform sampler3D tSky;              // openness
layout(binding=51) uniform sampler2DArrayShadow tShadow;
layout(binding=52) uniform sampler2DArray tModule;      // photographed modules: colour, glass
layout(binding=53) uniform sampler2DArray tModuleN;     // normal, occlusion, painted
layout(binding=54) uniform sampler2DArray tModuleW;     // wall, trim, paint, frame
layout(binding=55) uniform sampler2D tSigns;
layout(binding=56) uniform sampler2D tPosters;
layout(binding=69) uniform sampler2D tOver;
layout(binding=79) uniform sampler2DArray tArt;         // rooms behind shop windows, then what stands in the windows (streetart.py)
layout(binding=81) uniform sampler2D tWas;              // the picture before this one, half as large, and its depth
layout(binding=82) uniform sampler2D tWasDepth;
layout(binding=80) uniform sampler2DArray tDirt;        // streaks, soot, damp, flaked; stains of the road, its hollows
layout(std140, binding=10) uniform Mats { Mat material[256]; };
layout(std430, binding=18) readonly buffer Lamps { vec4 lamp[]; };        // place and reach, colour
layout(std430, binding=19) readonly buffer Lit { uint lit[]; };           // 128 x 128 squares of up to 23 lamps
layout(location=0) out vec4 oColour;
#ifdef SETTLED
layout(early_fragment_tests) in;        // who is in front is known: nothing else is worth a thought
#endif

const uint M_GLASS=4u, M_SHOP=5u, M_SIGN=6u;
struct Surf { vec3 c; vec3 n; float rough, metal, ao, glow; vec3 emit; float mirror; };

vec3 to_world(vec3 n) { return vec3(v_axis.x*n.x+v_axis.z*n.z, n.y, v_axis.y*n.x+v_axis.w*n.z); }
vec3 to_local(vec3 d) { return vec3(v_axis.x*d.x+v_axis.y*d.z, d.y, v_axis.z*d.x+v_axis.w*d.z); }

float noise(vec2 p) {
    vec2 i=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    uvec2 q=uvec2(ivec2(i)+32768);
    float a=rnd(q.x*7919u^q.y*104729u), b=rnd((q.x+1u)*7919u^q.y*104729u), c=rnd(q.x*7919u^(q.y+1u)*104729u),
          d=rnd((q.x+1u)*7919u^(q.y+1u)*104729u);
    return mix(mix(a,b,f.x),mix(c,d,f.x),f.y);
}

)GLSL" CITY_HEAVENS R"GLSL(
// Does something lie over this place that keeps the weather off?
float covered(vec3 p) {                                            // 0 open sky .. 1; four points of the map, or its squares show at the edge
    vec2 uv = (p.xz-F.over.xy)*F.over.z+.5;
    if (any(greaterThan(abs(uv-.5),vec2(.49)))) return 0.;
    vec2 q = uv*vec2(textureSize(tOver,0))-.5, f = fract(q);
    ivec2 i = ivec2(floor(q));
    vec4 h = (.5-vec4(texelFetch(tOver,i,0).r,texelFetch(tOver,i+ivec2(1,0),0).r,texelFetch(tOver,i+ivec2(0,1),0).r,texelFetch(tOver,i+1,0).r))*80000.;
    vec4 k = step(vec4(p.y+70.),h);
    return smoothstep(.15,.85,mix(mix(k.x,k.y,f.x),mix(k.z,k.w,f.x),f.y)+.25*(noise(p.xz*.021)-.5));      // no drip line is straight
}
float openness(vec3 p) {
    float y = max(p.y,0.);
    vec4 a = F.level[0], b = vec4(a.yzw,F.level[1].x);          // which of the eight layers, and how far to the next
    vec3 c = F.level[1].xyz, d = F.level[1].yzw;
    float k = dot(clamp((y-a)/(b-a),0.,1.),vec4(1.))+dot(clamp((y-c)/(d-c),0.,1.),vec3(1.));
    vec3 s = vec3(textureSize(tSky,0));
    return texture(tSky,vec3(p.xz/(2.*S)/s.xy,(k+.5)/s.z)).r*(1.-F.light[1].w);
}
// How much of the sun Lara lets by: from the ground towards it, how near one comes to her limbs.
float past_her(vec3 rel, vec3 n) {
    if (F.body_at.w <= 0.) return 1.;
    vec3 s = F.sun.xyz, o = rel+n*5.-F.body_at.xyz;
    float t0 = -dot(o,s);
    if (t0 < -F.body_at.w || dot(o,o)-t0*t0 > F.body_at.w*F.body_at.w) return 1.;
    o = rel+n*5.;
    float dark = 0.;
    for (int i=0;i<15;++i) {
        vec4 a = F.body[2*i], b = F.body[2*i+1];
        vec3 u = b.xyz-a.xyz, w = o-a.xyz;
        float uu = max(dot(u,u),1.), us = dot(u,s), wu = dot(w,u), ws = dot(w,s);
        float k = clamp((wu-us*ws)/max(uu-us*us,.01*uu),0.,1.);       // along the limb where the ray comes nearest
        vec3 q = a.xyz+u*k-o;
        float t = dot(q,s);
        if (t < 2.) continue;
        float soft = 5.+.022*t, r = mix(a.w,b.w,k);
        dark = max(dark,1.-smoothstep(r-soft,r+soft,length(q-s*t)));
    }
    return 1.-dark;
}
float sunlight_(vec3 rel, vec3 n) {
    float d = length(rel);
    for (int i=0;i<3;++i) {
        vec3 q = rel+n*(i==0?F.casc[0].w*.00125:(i==1?F.casc[1].w*.00110:250.))-F.casc[i].xyz;
        vec2 u = vec2(dot(q,F.light[0].xyz),dot(q,F.light[1].xyz))/F.casc[i].w;
        if (max(abs(u.x),abs(u.y)) > .97 || F.casc[i].w <= 0.) continue;
        float z = -dot(q,F.light[2].xyz)/F.light[0].w*.5+.5;
        float t = 1./float(textureSize(tShadow,0).x), r = 0.;
        float a = 6.2831853*fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))));
        mat2 m = mat2(cos(a),sin(a),-sin(a),cos(a));
        const vec2 P[8] = vec2[8](vec2(-.33,-.94),vec2(.94,.33),vec2(-.77,.42),vec2(.35,-.35),vec2(-.12,.2),vec2(.52,.82),vec2(-.88,-.3),vec2(.1,-.55));
        int taps = F.wet.w > 1.5 ? 8 : 4;
        for (int k=0;k<taps;++k) r += texture(tShadow,vec4(u*.5+.5+m*P[k]*t*(i==0?2.1:1.4),float(i),z-3.2*(i==0?F.casc[0].w/13312.:1.)/F.light[0].w*(1.+float(i)*2.5)));
        return r/float(taps);
    }
    return 1.;
}
// Of the sky what its open front leaves.
float open_to(vec3 p, vec3 n, float off) {
    if (!abroad(p)) return openness(p+n*off);
    if (!housed(p)) return 1.;
    float d = p.z-F.shed[0].z, h = F.shed[1].y-p.y;
    return clamp((.52-.5*d*inversesqrt(d*d+h*h))*(1.+1.1*dot(n,vec3(0.,.35,-.94))),.05,1.);
}
)GLSL"
#include "city_daylight.inl"
R"GLSL(
float sunlight(vec3 rel, vec3 n) { if (abroad(F.cam.xyz+rel) && roofed(F.cam.xyz+rel)) return 0.; float k = fog_sun(F.cam.xyz+rel); if (k < .004) return 0.; k *= past_her(rel,n); return k <= 0. ? 0. : k*day_sunlight(rel,n); }
float sunlight_contact(vec3 rel, vec3 n, float open_, out float micro_ao) {
    micro_ao = 1.;
    if (abroad(F.cam.xyz+rel) && roofed(F.cam.xyz+rel)) return 0.;
    float k = fog_sun(F.cam.xyz+rel);
    if (k < .004) return 0.;
    k *= past_her(rel,n);
    return k <= 0. ? 0. : k*day_sunlight_ex(rel,n,open_,micro_ao);
}
)GLSL"
#include "city_contact.inl"
R"GLSL(
// The sky she keeps off the ground she stands on.
float under_her(vec3 rel, vec3 n) {
    if (uSoles[0].w > 0. && F.cam.z+rel.z > 0.) return under_feet(rel,n);
    if (F.body_at.w <= 0. || n.y < .4) return 1.;
    float k = 0.;
    for (int i=5;i<=8;i+=3) {               // the feet
        vec3 q = .5*(F.body[2*i].xyz+F.body[2*i+1].xyz)-rel;
        k = max(k,exp(-dot(q.xz,q.xz)/(130.*130.))*(1.-smoothstep(20.,420.,q.y)));
    }
    return 1.-.55*k;
}
)GLSL" CITY_FIELD R"GLSL(
// What a wet street or a pane throws back, looked up in the picture before this one: whoever walks there and every lamp is in it.
// a: how sure that is; nothing off the picture, behind something or behind the eye can be found.
float was_far(vec2 uv) {
    float d = textureLod(tWasDepth,uv,0.).r;
    if (d >= .9999995) return 1e9;
    d = d*2.-1.;
    return F.was_proj[2][3]*F.was_proj[3][2]/(d*F.was_proj[2][3]-F.was_proj[2][2]);
}
vec4 glimpsed(vec3 rel, vec3 n, vec3 r, float rough) {
    if (F.was_by.w < .5) return vec4(0.);
    vec3 o = rel+F.was_by.xyz+n*(4.+.0022*length(rel));
    vec3 l0 = vec3(o.x,-o.y,o.z), l1 = vec3(r.x,-r.y,r.z);
    vec4 c0 = F.was_proj*vec4(dot(F.was_row[0].xyz,l0),dot(F.was_row[1].xyz,l0),dot(F.was_row[2].xyz,l0),1.);
    vec4 c1 = F.was_proj*vec4(dot(F.was_row[0].xyz,l1),dot(F.was_row[1].xyz,l1),dot(F.was_row[2].xyz,l1),0.);
    float dither = fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))));
    float t = 10.+(26.+.012*length(rel))*dither, was = 0., first = 26.+.012*length(rel);
    for (int i=0;i<19;++i) {
        vec4 c = c0+c1*t;
        if (c.w < 40.) return vec4(0.);
        vec2 uv = c.xy/c.w*.5+.5;
        if (any(greaterThan(abs(uv-.5),vec2(.5)))) return vec4(0.);
        float there = was_far(uv), behind = c.w-there;
        if (behind > 0.) {
            if (behind < 1.35*(t-was)+90.) {
                float a = was, b = t;
                for (int k=0;k<6;++k) {
                    float m = .5*(a+b);
                    vec4 e = c0+c1*m;
                    if (e.w > was_far(e.xy/e.w*.5+.5)) b = m; else a = m;
                }
                c = c0+c1*b;
                uv = c.xy/c.w*.5+.5;
                float off = abs(c.w-was_far(uv));
                vec2 edge = smoothstep(vec2(.5),vec2(.42),abs(uv-.5));
                float sure = edge.x*edge.y*(1.-smoothstep(60.+.03*b,160.+.08*b,off));
                float lod = log2(max(1.,rough*rough*1.7*b/c.w*float(textureSize(tWas,0).y)));
                vec3 seen = min(textureLod(tWas,uv,lod).rgb,vec3(.985));
                vec3 x = mix(seen,.532-log(max(1.-seen,.001)/.468)/2.137,step(vec3(.532),seen));      // as it was before it was developed
                return vec4(x/F.field.w,sure);
            }
        }
        was = t; t += first+.27*t;
    }
    return vec4(0.);
}
float snow_here = 1.;           // 0: nothing lies on what is drawn now (a film's people and animals from a game: too coarse for it)
float burning = street_power();       // how far the lamps are up; aboard the liner they burn by day too
float h_damp = 0., h_pool = 0.; vec3 h_flat_n = vec3(0., 1., 0.);
vec3 harbour_lamp_rgb(vec4 c);
float harbour_lamp_falloff(float l2, vec4 a, vec4 c, vec3 l);
float harbour_wet_spec(vec3 n, vec3 flat_n, vec3 v, vec3 l, float rough, float damp, float pool);
vec3 harbour_window_look(uint seed, bool shop, bool office, bool shut, bool late, float lit_, vec3 tv, vec2 at, vec2 size, vec2 p, vec2 ray, vec3 roomColour);
vec3 lamps_at(vec3 p, vec3 n, vec3 v, float rough, out vec3 shine) {
    shine = vec3(0.);
    vec3 sum = vec3(0.);
    vec3 guard = guard_light(p,n,F.guardAt,F.guardGlow)+shot_light(p,n); // GUNS
    if (burning <= 0.) return guard;
    ivec2 g = clamp(ivec2(p.xz/(8.*S)),ivec2(0),ivec2(127)); // JOY grid
    int at = (g.x*128+g.y)*24;
    int cnt = int(lit[at]);
    for (int i=1;i<=cnt;++i) {
        uint id = lit[at+i];
        vec4 a = lamp[2u*id], c = lamp[2u*id+1u];
        vec3 d = a.xyz-p;
        float l2 = dot(d,d);
        if (l2 >= a.w*a.w) continue;
        vec3 l = d*inversesqrt(l2+1.);
        float e = harbour_lamp_falloff(l2,a,c,l);
        if (e <= 0.) continue;
        if (F.field.w > 0. && l2 > 2200.*2200. && !abroad(p)) {
            vec3 mid = .5*(p+a.xyz);
            float blk = plan_at(mid.xz)-mid.y;
            if (blk > 280.) e *= 1.-smoothstep(280.,780.,blk);
        }
        vec3 lcol = harbour_lamp_rgb(c);
        lcol = lamp_colour(lcol,a.xyz,c.a,id);
        sum += lcol*e*max(dot(n,l),0.);
        if (c.a > 0.) shine += lcol*e*harbour_wet_spec(n,h_flat_n,v,l,rough,h_damp,h_pool);
    }
    return guard+sum*burning*2.75;
}

#ifdef FILM
// The grounds of a film's set (laras_home/films/setkit.py). One picture, or three laid into each other by the corner's own shares: whichever
// stands higher there wins. The picture's height is where the colour's opacity is elsewhere; a.a.z: the relief in units. Near the lens the
// eye goes down into it, far off a second, larger laying of the same picture hides the first one's repeat.
float film_high(uint l, vec2 uv, vec2 dx, vec2 dy) { return textureGrad(tColour,vec3(uv,float(l)),dx,dy).a; }
void film_ground(Mat a, vec3 tex, vec2 uv, vec3 n, vec3 T, vec3 B, vec3 w, inout Surf s) {
    uint flags = uint(a.b.a), l = uint(a.a.x);
    vec2 dx = dFdx(uv), dy = dFdy(uv);
    float d = length(v_rel);
    bool three = (flags&65536u) != 0u, beds = (flags&1048576u) != 0u && w.y <= max(w.x,w.z);      // beds: rock in layers, which stay level on a wall
    vec2 of = three ? clamp(v_uv,vec2(0.),vec2(1.)) : vec2(0.);
    vec3 v = to_local(normalize(-v_rel));
    float up = dot(v,n);
    if ((flags&131072u) != 0u && d < 9000. && up > .02 && a.a.z > 0.) {
        float deep = a.a.z*a.a.y*(1.-smoothstep(5000.,9000.,d))*(1.-max(of.x,of.y)*.6);
        vec2 way = -vec2(dot(v,T),dot(v,B))/max(up,.30)*deep*smoothstep(.02,.22,up);      // along the ground the eye would only smear it
        int N = d < 1700. ? 44 : 20;
        float h = 1., was = 1., at = 1.; vec2 q = uv;
        for (int i=0;i<N;++i) {
            h = film_high(l,q,dx,dy);
            if (h >= at) break;
            was = h-at; at -= 1./float(N); q += way/float(N);
        }
        float k = clamp((h-at)/max(h-at-was,1e-4),0.,1.);
        uv = mix(q,q-way/float(N),h >= at ? k : 0.);
    }
    vec4 c0 = textureGrad(tColour,vec3(uv,float(l)),dx,dy), s0 = textureGrad(tShape,vec3(uv,float(l)),dx,dy);
    if (three && max(of.x,of.y) > .004) {
        vec4 c1 = textureGrad(tColour,vec3(uv,float(l+1u)),dx,dy), s1 = textureGrad(tShape,vec3(uv,float(l+1u)),dx,dy);
        vec4 c2 = textureGrad(tColour,vec3(uv,float(l+2u)),dx,dy), s2 = textureGrad(tShape,vec3(uv,float(l+2u)),dx,dy);
        vec3 k = vec3(c0.a*.8+1.6*(1.-min(1.,of.x+of.y)),c1.a*.8+1.6*of.x,c2.a*.8+1.6*of.y)-vec3(of.x+of.y >= 1. ? 9. : 0.,of.x <= .004 ? 9. : 0.,of.y <= .004 ? 9. : 0.);
        k = max(k-max(k.x,max(k.y,k.z))+.22,0.);
        k /= k.x+k.y+k.z;
        c0 = c0*k.x+c1*k.y+c2*k.z; s0 = s0*k.x+s1*k.y+s2*k.z;
    }
    // The same picture laid a second way round, in patches: from a few metres on nobody counts its repeats.
    float other = smoothstep(1800.,6000.,d)*smoothstep(.40,.60,noise(tex.xz*.0011+tex.yy*.0007+5.))*(1.-max(of.x,of.y));
    if (other > .004) {
        mat2 R = beds ? mat2(-1.,0.,0.,1.) : mat2(-.6,.8,-.8,-.6);
        float z = beds ? 1. : .83;
        vec2 q = R*uv*z+vec2(.29,beds ? 0. : .29);
        vec4 c = textureGrad(tColour,vec3(q,float(l)),R*dx*z,R*dy*z), e = textureGrad(tShape,vec3(q,float(l)),R*dx*z,R*dy*z);
        e.xy = transpose(R)*(e.xy-.5)+.5;
        c0 = mix(c0,c,other); s0 = mix(s0,e,other);
    }
    float lay = smoothstep(4000.,30000.,d)*.6;
    if (lay > 0.) {
        vec2 q = (beds ? mat2(.7,0.,0.,2.6) : mat2(.83,.55,-.55,.83))*uv*.19+.37;
        vec3 wide = textureGrad(tColour,vec3(q,float(l)),dx*.19,dy*.19).rgb/max(textureLod(tColour,vec3(q,float(l)),9.).rgb,vec3(.004));
        c0.rgb *= mix(vec3(1.),clamp(wide,vec3(.5),vec3(1.7)),lay*(1.-max(of.x,of.y)));
    }
    s.c = c0.rgb*a.b.rgb*(.80+.26*noise(tex.xz*.00021+tex.yy*.0003+3.)+.14*noise(tex.xz*.0019+tex.yx*.0014));
    vec2 q = s0.xy*2.-1.;
    s.n = normalize(n*sqrt(max(.04,1.-dot(q,q)))+T*q.x+B*q.y);
    s.rough = clamp(s0.z,.04,1.);
    s.metal = a.a.w;
    s.ao *= s0.w;
    if ((flags&524288u) != 0u) {                 // the picture shines, as strongly as the lamp of its row
        float row = floor(a.a.w/16.), k = a.a.w-row*16.;
        if (row > .5) k *= abs(lamp[2u*uint(row-.5)+1u].w);
        s.metal = 0.; s.emit += s.c*k; s.c *= .4;
    }
    if ((flags&262144u) != 0u) {                 // snow, sand, cloth: light goes a little way in and comes out beside, and single grains glint
        vec3 g = to_world(s.n);
        float back = clamp(.35-dot(g,F.sun.xyz),0.,1.)*F.sun.w*(1.-grey());
        s.emit += s.c*vec3(.16,.22,.34)*back*.5;
        if (d < 14000.) {
            vec3 e = floor(tex*.11);
            uint id = hash(uint(int(e.x))*7919u^uint(int(e.y))*104729u^uint(int(e.z))*1299709u);
            vec3 m = normalize(vec3(rnd(id),rnd(id+1u),rnd(id+2u))-.5);
            float f = pow(max(dot(reflect(normalize(v_rel),m),F.sun.xyz),0.),90.);
            s.emit += vec3(1.,.95,.86)*f*F.sun.w*(1.-grey())*1.6*(1.-smoothstep(5000.,14000.,d))*step(.6,rnd(id+5u));
        }
    }
}
#endif
// Lawns, parks and verges go pale with the country's turf (country_year.h, pale), or it would stop at the town's sign.
vec3 turf_of_the_day(vec3 c) {
    if (v_kind != 0u) return c; // JOY bloom
    float stripe = step(.5,fract(v_tex.z*(1./1614.)));
    return mix(c,dot(c,vec3(.34,.50,.16))*v_room.xyz,v_uv.x)*(1.+stripe*v_room.w);
}
// The town's photographed walls and grounds (laras_home/city/art.py): shape.w is their height, .5 to 1, and darkens the joints as well.
// Two stretches of unstructured material may mingle. Never mirror across a joint.
// Negative roughness scale stores the aspect of a rectangular repeat. For a pair,
// negative metal stores the scale of the second picture (fit_s_art.py).
// Setts and cobbles in courses (rows of them a picture; fit_s_ground2.py turns each picture so that a course joint runs along
// its top edge): every course is set along its length on its own, and the courses wander a few centimetres over some metres.
vec2 coursed(vec2 uv, float rows) {
    uv.y += (noise(uv*vec2(.23,.05)+vec2(3.,7.))-.5)*.065;
    uv.x += rnd(uint(int(floor(uv.y*rows))+65536)*2654435761u);
    return uv;
}
void laid(Mat a, uint flags, float rows, vec3 n, vec3 T, vec3 B, vec2 uv, out vec4 c, out vec4 h) {
    float l = a.a.x;
    vec2 pitch = vec2(1.,abs(a.a.z))*a.a.y;
    uv.y *= abs(a.a.z);
    vec2 dx = dFdx(uv), dy = dFdy(uv);
    vec2 at = rows > 0. ? coursed(uv,rows) : uv;
    float d = dot(v_rel,v_rel);
    if ((flags&4194304u) != 0u && d < 2300.*2300. && (v_kind == 0u || v_kind == 2u || v_kind == 3u)) {
        vec3 v = to_local(normalize(-v_rel));
        float up = dot(v,n);
        // One continuous correction. Vanishes edge on and on thin returns.
        float deep = max(a.a.w,0.)*smoothstep(.14,.48,up)*(1.-smoothstep(900.*900.,2300.*2300.,d));
        if (v_kind == 2u && (abs(n.z)<.98 || abs(v_tex.z)>12.)) deep = 0.;
        float fall = 2.*(1.-textureGrad(tShape,vec3(at,l),dx,dy).a);
        uv -= pitch*vec2(dot(v,T),dot(v,B))*(deep*fall/max(up,.38));
        at = rows > 0. ? coursed(uv,rows) : uv;
    }
    c = textureGrad(tColour,vec3(at,l),dx,dy);
    h = textureGrad(tShape,vec3(at,l),dx,dy);
    if ((flags&2097152u) != 0u) {
        float k = a.a.w < 0. ? -a.a.w : 1.;
        vec3 q = vec3(at*k+.37,l+1.);
        float share = smoothstep(.28,.72,noise(uv*.57+vec2(5.,9.)));
        c = mix(c,textureGrad(tColour,q,dx*k,dy*k),share);
        h = mix(h,textureGrad(tShape,q,dx*k,dy*k),share);
    }
}
)GLSL"
#include "city_paving.inl"
R"GLSL(
void pick(uint m, vec3 tex, vec3 n, vec3 tint, inout Surf s) {
    Mat a = material[m];
    vec3 w = abs(n);
    vec2 uv;
    vec3 T, B;
    if (w.y > w.x && w.y > w.z) { uv=tex.xz; T=vec3(1.,0.,0.); B=vec3(0.,0.,1.); }
    else if (w.x > w.z) { uv=vec2(tex.z,-tex.y); T=vec3(0.,0.,1.); B=vec3(0.,-1.,0.); }
    else { uv=vec2(tex.x,-tex.y); T=vec3(1.,0.,0.); B=vec3(0.,-1.,0.); }
    if (v_kind == 0u && (m == 25u || m == 26u) && n.y > .15 && n.y < .999) {
        T = normalize(vec3(n.z,0.,-n.x));
        B = cross(T,n);                                      // down the true pitch, rows along the eaves
        uv = vec2(dot(T,tex),dot(B,tex));
    }
    uv *= a.a.y;
#ifdef FILM
    if ((uint(a.b.a)&(65536u|131072u|524288u)) != 0u && F.count.w != 0u) { film_ground(a,tex,uv,n,T,B,w,s); s.c *= tint; return; }
#endif
    s.c = a.b.rgb; s.rough = min(1.,abs(a.a.z)); s.metal = clamp(a.a.w,0.,1.); s.n = n;
    if (F.count.w != 0u && a.a.x >= 0.) {
        if (v_kind == 0u && n.y > .7) {
            if (m == 31u && v_uv.y > -7.5 && v_uv.y < -3.4 && a.a.w < 0. && F.art.z > .5 && 5.-a.a.w < float(textureSize(tArt,0).z)) {
                footway(-a.a.w,tex.xz,n,s);
                return;
            }
            if ((m == 29u || m == 30u) && (uint(a.b.a)&2097152u) != 0u) {
                rolledTar(a,uv,n,s);
                s.c *= tint;
                return;
            }
        }
        vec4 c, h;
        uint flags = uint(a.b.a);
        if ((flags&14680064u) != 0u) {
            if (m == 32u && v_kind == 0u && v_ao < .8 && v_uv.y > -7.) {
                // Two 13 cm rows following the kerb's measured length and return.
                uv = vec2(v_uv.x*(32./1.12),(v_uv.y+6.)/(11.*.13));
                flags &= ~4194304u;
            }
            laid(a,flags,v_kind == 0u && (m == 32u || m == 33u) ? (m == 32u ? 11. : 12.) : 0.,n,T,B,uv,c,h); s.metal = 0.;
            // The broad colour of the turf is its picture seven times as wide.
            if (v_kind == 0u && n.y > .7 && m == 35u) {
                const vec3 lum = vec3(.213,.715,.072);
                const mat2 aslant = mat2(.119,.063,-.063,.119);
                vec3 broad = textureGrad(tColour,vec3(aslant*uv+.21,a.a.x),aslant*dFdx(uv),aslant*dFdy(uv)).rgb, even = textureLod(tColour,vec3(.5,.5,a.a.x),10.).rgb;
                c.rgb *= mix(1.,clamp(dot(broad,lum)/max(.004,dot(even,lum)),.45,1.8),.62);
            }
        }
        else { c = texture(tColour,vec3(uv,a.a.x)); h = texture(tShape,vec3(uv,a.a.x)); }
        s.c = c.rgb*a.b.rgb;
        tint = mix(vec3(1.),tint,c.a);                           // bare metal and white stripes keep their colour
        vec2 q = h.xy*2.-1.;
        s.n = normalize(n*sqrt(max(0.,1.-dot(q,q)))+T*q.x+B*q.y);
        s.rough = clamp(h.z*(a.a.z < 0. ? 1. : a.a.z),.04,1.);
        s.ao *= h.w;
        // Break the repeat with slow stains: on stones and brickwork hardly (no wide clouds).
        float stain = noise(tex.xy*.00037+tex.zz*.00051+7.)-.5;
        bool stones = v_kind == 0u && (m == 31u || m == 32u || m == 33u || m == 34u || m == 52u);
        bool bricks = m == 7u || m == 8u || m == 9u || m == 10u || m == 79u || m == 80u;
        s.c *= 1.+(stones ? .06 : bricks ? .10 : .28)*stain;
        if (v_kind == 0u) {
            if (m == 32u || m == 33u) {
                // Each sett has its colour in the picture (fit_s_ground2.py). In the joints dark grit; here and there blown sand or moss.
                float joint = 1.-smoothstep(.52,.63,h.w), fill = noise(tex.xz*.0072+vec2(11.,4.));
                float moss = smoothstep(.70,.85,fill)*joint, sand = (1.-smoothstep(.16,.29,fill))*joint;
                s.ao *= .66+.34*smoothstep(.60,.90,h.w);
                s.c = mix(mix(s.c,vec3(.036,.050,.018),.60*moss),vec3(.095,.087,.070),.42*sand);
                s.rough = mix(s.rough,.97,max(moss,sand));
            }
            if (m == 31u) {
                vec2 sc = uv*4.;
                float row = floor(sc.y);
                uint sid = hash(uint(int(floor(sc.x+.5*mod(row,2.)))+65536)*7919u^uint(int(row)+65536)*104729u);
                float sl = .94+.12*rnd(sid), sw = rnd(sid+1u)-.5;
                s.c *= vec3(.87,.90,.93)*sl*vec3(1.+.022*sw,1.+.004*sw,1.-.024*sw);
                s.ao *= .74+.26*smoothstep(.58,.84,h.w);
            }
            if (m == 35u) {                                      // clover, moss, tufts, bare earth at edges and cut corners
                float wide = noise(tex.xz*.00045+3.), near = noise(tex.xz*.0024+9.), straw = smoothstep(.44,.82,.55*wide+.45*near), clover = smoothstep(.52,.78,noise(tex.zx*.0012+21.));
                s.c *= mix(mix(vec3(.82,.82,.62),vec3(1.16,.96,.60),.72*straw),vec3(.62,.74,.52),.50*clover*(1.-straw));
                float tuft = noise(tex.xz*.038+vec2(2.,6.)), clump = noise(tex.xz*.0068+vec2(4.,3.));
                float edgeWear = clamp(v_uv.y,0.,1.);
                float wornEdge = edgeWear*(.62+.65*noise(tex.xz*.0095+vec2(5.,2.)));
                float bare = smoothstep(.38,.70,max(wornEdge,.50*noise(tex.xz*.0018+vec2(7.,1.))+.34*near+.16*straw-.24));
                s.c *= (.76+.48*tuft)*mix(vec3(.76,.80,.66),vec3(1.18,1.12,.88),clump);
                // Dry trodden coastal earth (#7D705D -> linear ~.175,.140,.098) with granular soil grit.
                vec3 earth = vec3(.165,.134,.094)*(.68+.62*noise(tex.xz*.055+vec2(3.,8.)));
                s.c = mix(s.c,earth,.90*bare);
                s.rough = mix(s.rough,.97,bare);
            }
            if (m == 26u) s.c *= vec3(.74,.79,.82);
        }
    }
    if (a.a.x < 0. && s.metal < .5) {
        s.c *= .90+.14*noise(tex.xy*.004+tex.zz*.006);
        float rswing = s.rough < .45 ? .06 : .18;
        s.rough = clamp(s.rough+rswing*(noise(tex.xy*.013+tex.zx*.011)-.5),.05,1.);
    }
    s.c *= tint;
    if (m == 35u) s.c = turf_of_the_day(s.c);
}

)GLSL" R"GLSL(
// Irregular spalled lime-render holes (0.3-1.2 m) showing real brick or rubble beneath a broken edge with thickness.
float spall_phi(vec2 p, float up, uint own_k, out uint sub_m) {
    sub_m = 9u;
    if (up < 215.) return -1.;
    vec2 cell_sz = vec2(1580.,1420.);
    vec2 ci = floor(p/cell_sz);
    uvec2 q = uvec2(ivec2(ci)+16384);
    uint h = hash(q.x*7919u^q.y*104729u^own_k^0x51a3u);
    float prob = up < 1300. ? .21 : .10;
    if (rnd(h) > prob) return -1.;
    vec2 ctr = (ci+.26+.48*vec2(rnd(h+1u),rnd(h+2u)))*cell_sz;
    float rx = mix(92.,255.,rnd(h+3u)), ry = rx*mix(.46,1.05,rnd(h+4u));
    float ang = (rnd(h+5u)-.5)*1.6, ca = cos(ang), sa = sin(ang);
    vec2 d = p-ctr;
    vec2 dr = vec2(ca*d.x-sa*d.y, sa*d.x+ca*d.y)/vec2(rx,ry);
    // Two offset ragged sub-lobes so spalled plaster flakes are never smooth ovals
    vec2 off2 = vec2(mix(-.75,.75,rnd(h+6u)),mix(-.55,.55,rnd(h+7u)));
    float r1 = length(dr);
    float r2 = length((dr-off2)/vec2(mix(.55,.90,rnd(h+8u)),mix(.50,.85,rnd(h+9u))));
    float r = min(r1,r2);
    if (r > 1.85) return -1.;
    float wob = (noise(p/95.+3.1)-.5)*.78+(noise(p/36.+7.4)-.5)*.44+(noise(p/15.+1.9)-.5)*.20;
    float rm = rnd(own_k+41u);
    sub_m = rm < .52 ? 9u : (rm < .80 ? 7u : 12u);
    return (.92-r)+wob;
}
void spall_render(vec3 at, vec3 out_, float a, float up, uint own_k, float age, vec3 t_l, inout Surf s) {
    vec2 p = vec2(a,at.y);
    uint sub_m;
    float phi = spall_phi(p,up,own_k,sub_m);
    if (phi < -.14) return;
    float fade = 1.-smoothstep(17000.,34000.,length(v_rel));
    if (fade <= .01) return;
    uint dum;
    float px = spall_phi(p+vec2(10.,0.),up,own_k,dum);
    float py = spall_phi(p+vec2(0.,10.),up,own_k,dum);
    vec2 g = vec2(px-phi,py-phi);
    float gl = max(length(g),1e-4);
    vec2 gn = g/gl;
    // Outer flaking damp halo right around the broken plaster edge
    if (phi <= 0.) {
        float rim = smoothstep(-.14,0.,phi)*fade;
        s.c *= 1.-rim*.10;
        s.ao *= 1.-rim*.08;
        return;
    }
    // Exposed brick or rubble masonry sampled at real course scale
    Mat sub = material[sub_m];
    vec2 suv = vec2(a,-at.y)*sub.a.y*vec2(1.,abs(sub.a.z));
    vec4 sc = texture(tColour,vec3(suv,sub.a.x));
    vec4 sh = texture(tShape,vec3(suv,sub.a.x));
    vec3 masonry = mix(sc.rgb*sub.b.rgb,vec3(.42,.39,.34),.26)*(.70+.30*sh.w);
    vec2 mq = sh.xy*2.-1.;
    vec3 m_n = normalize(s.n+t_l*mq.x*.45+vec3(0.,-mq.y*.45,0.));
    // Sunlit broken plaster thickness rim (0..0.068) + recessed undercut shadow inside the hole
    vec3 sun_l = to_local(F.sun.xyz);
    vec2 sun_w = vec2(dot(sun_l,t_l),sun_l.y);
    float bevel_lit = dot(gn,normalize(sun_w+vec2(.001,.25)));
    if (phi < .068) {
        float grit = .84+.28*noise(p/18.);
        vec3 plaster_core = mix(s.c*1.04,vec3(.48,.45,.40),.38)*grit*(.76+.34*clamp(bevel_lit,-.65,.85));
        float lip_m = smoothstep(0.,.022,phi)*fade;
        s.c = mix(s.c,plaster_core,lip_m);
        s.n = normalize(mix(s.n,normalize(s.n+t_l*gn.x*.72+vec3(0.,gn.y*.72,0.)),lip_m*.82));
        s.rough = mix(s.rough,.95,lip_m);
        s.ao *= 1.-.20*smoothstep(.03,.068,phi)*fade;
        return;
    }
    float deep_m = smoothstep(.068,.125,phi)*fade;
    float edge_sh = (1.-smoothstep(.068,.28,phi))*(.34+.46*clamp(-bevel_lit,.0,1.));
    masonry *= 1.-edge_sh*.56;
    s.c = mix(s.c,masonry,deep_m);
    s.n = normalize(mix(s.n,m_n,deep_m));
    s.ao *= 1.-edge_sh*.36*deep_m;
    s.rough = mix(s.rough,clamp(sh.z,.68,.97),deep_m);
}
// What a hundred years of rain and chimneys leave on a wall: streaks, soot, the damp that climbs from the pavement, flaked paint.
void weathered(vec3 at, vec3 out_, uint m, uint own, bool wide_ren, inout Surf s) {
    if (F.art.z <= 0. || abs(out_.y) > .5) return;
    vec2 tang = vec2(-out_.z,out_.x);
    float tl = length(tang);
    vec2 tang_u = tl > .01 ? tang/tl : v_axis.xy;
    float a = dot(at.xz,tang_u);
    vec3 t_l = to_local(vec3(tang_u.x,0.,tang_u.y));
    uint ang_k = uint(floor((atan(out_.z,out_.x)+3.14159)*10.));
    uint own_k = (((own>>3)&31u) | (((own>>10)&63u)<<5) | (((own>>19)&31u)<<11)) ^ (ang_k*2654435761u);
    float age = .40+.60*rnd(own_k);
    vec4 near = texture(tDirt,vec3(a/2300.,-at.y/4600.,0.)), wide = texture(tDirt,vec3(a/9100.+.37,-at.y/7900.+.11,0.));
    float up = max(0.,at.y-plan_at(at.xz+out_.xz*700.));
    float soot = smoothstep(.25,.95,wide.g+.35*near.g)*age, run = near.r*(.25+.75*wide.g)*age;
    s.c *= 1.-.46*run;
    s.c = mix(s.c,s.c*vec3(.50,.47,.43),soot*.58);
    float foot = (1.-smoothstep(16.,175.,up+80.*(.5-near.b)))*(.52+.48*age);
    float splash = (1.-smoothstep(4.,54.+76.*wide.r,up))*(.5+.5*near.b);
    s.c *= 1.-splash*(.36+.19*min(1.,F.wet.y));
    s.ao *= 1.-.21*splash;
    // Tight 3-8 cm daytime wall-foot contact line (reuses up already computed above, zero extra texture fetch).
    float wf_up = v_kind == 3u ? min(up, v_uv.y * v_room.y) : up;
    if (wf_up < 50.) {
        float wf_d = day_weight() * (1. - smoothstep(18000. * 18000., 36000. * 36000., dot(v_rel, v_rel)));
        s.ao *= 1. - .40 * (1. - smoothstep(4., 44., wf_up)) * wf_d;
        s.c *= 1. - .26 * (1. - smoothstep(2., 20., wf_up)) * wf_d;
    }
    s.c = mix(s.c,s.c*vec3(.60,.61,.54),foot*.60);
    s.c *= 1.+vec3(.47,.45,.38)*foot*near.b*near.b*.30;  // salt in the joints
    s.rough = clamp(s.rough+.10*soot,.04,1.);
    if (m == 23u) {                                                                   // oak goes grey in the weather and paint goes chalky: neither is ever black
        float l = dot(s.c,vec3(.25,.55,.20)), dark = 1.-smoothstep(.015,.11,l), sun_ = .5+.5*wide.b;
        s.c = s.c*(1.+1.7*dark)+vec3(.0125,.0112,.0098)*dark*(.5+.9*near.b)*sun_*(.6+.8*foot);
        s.rough = mix(s.rough,.82,.35*dark*sun_);
    }
    bool render_w = m == 14u || m == 81u || m == 82u || (m >= 79u && uint(material[m].b.a) == 8388608u);
    bool brick_w = (m >= 7u && m <= 10u) || m == 79u || m == 80u;
    float ox = rnd(own_k+3u)*17., oy = rnd(own_k+7u)*13.;
    if (render_w) {
        s.c = mix(vec3(dot(s.c,vec3(.25,.60,.15))),s.c,.80)*(.96+.08*wide.b);
        // 1) Large soft 2-5 m repair areas of 2-3 neighbouring lime-render tones + gentle trowel undulation.
        vec2 wp_m = vec2(a/1650.+ox,at.y/1450.+oy);
        vec2 w_off = vec2(noise(wp_m*1.4+2.3),noise(wp_m*1.4+8.7))-.5;
        float m1 = noise(wp_m+w_off*.65);
        float m2 = noise(vec2(a/880.+ox*1.7,at.y/780.+oy*1.3)+w_off*.45);
        float mend = m1*.68+m2*.32;
        vec3 tone_a = vec3(1.07,1.03,.95), tone_b = vec3(.95,.97,.95), tone_c = vec3(.86,.84,.79);
        vec3 mend_col = mix(tone_c,mix(tone_b,tone_a,smoothstep(.46,.74,mend)),smoothstep(.24,.54,mend));
        float m_wt = (wide_ren ? .78 : .48)*(.62+.38*age);
        s.c = mix(s.c,s.c*mend_col,m_wt);
        s.rough = clamp(s.rough+(.5-mend)*.08,.55,.98);
        float tw_x = noise(vec2(a/360.+ox,at.y/320.+oy))-.5;
        float tw_y = noise(vec2(a/340.+ox+5.1,at.y/300.+oy+3.7))-.5;
        s.n = normalize(s.n+t_l*(tw_x*.065)+vec3(0.,tw_y*.065,0.));
        // 2) Faint straight scaffold lift joints every 1.9 m (824.6 units) on roughly half of wide render walls.
        float has_lifts = wide_ren ? smoothstep(.36,.46,rnd(own_k+23u)) : 0.;
        if (has_lifts > .01) {
            float lift_p = (at.y+rnd(own_k+29u)*260.)/824.6;
            float lift_i = floor(lift_p), lift_f = fract(lift_p);
            float h_mod = .42+.58*noise(vec2(a/1500.+ox,lift_i*1.7));
            float step_v = (rnd(own_k^(uint(int(lift_i)+1024)*7919u))-.5)*.075*h_mod*has_lifts;
            s.c *= 1.+step_v;
            float seam_d = min(lift_f,1.-lift_f)*824.6;
            float seam = (1.-smoothstep(3.5,22.,seam_d))*h_mod*has_lifts*(.55+.45*age);
            s.c *= 1.-seam*.09;
            s.ao *= 1.-seam*.06;
            s.n = normalize(s.n+vec3(0.,(lift_f < .5 ? 1. : -1.)*seam*.09,0.));
        }
        // 3) Green-grey coastal algae bloom in the lowest metre on north-facing walls (+z is north).
        float north_f = smoothstep(-.12,.62,out_.z);
        float bloom_h = 360.+170.*noise(vec2(a/520.+ox,1.3));
        float low_m = (1.-smoothstep(140.,bloom_h,up))*smoothstep(4.,48.,up);
        float bloom_p = smoothstep(.20,.78,noise(vec2(a/380.+4.,at.y/260.+2.))*.65+near.b*.35);
        float algae = north_f*low_m*bloom_p*(.58+.42*age);
        s.c = mix(s.c,s.c*vec3(.55,.64,.49),algae*.54);
        s.rough = clamp(s.rough+algae*.08,.04,1.);
        // Subtle rising damp just above a 40 cm cement plinth on all orientations.
        float band = smoothstep(140.,210.,up)*(1.-smoothstep(240.,560.+140.*near.b,up))*(.42+.58*age);
        s.c = mix(s.c,s.c*vec3(.80,.81,.76),band*(.16+.18*wide.b));
        // 4) Map cracks in localized 1-2 m patches + rare hairline settlement crack (soft fade with distance).
        float crack_vis = 1.-smoothstep(10500.,23000.,length(v_rel));
        if (crack_vis > .01 && wide_ren) {
            float mc_gate = smoothstep(.58,.78,
                noise(vec2(a/620.+ox+3.1,at.y/560.+oy+7.4))*.70+
                noise(vec2(a/1350.+ox,at.y/1200.+oy))*.30);
            if (mc_gate > .01) {
                vec2 cp = vec2(a,at.y)/96.;
                cp += (vec2(noise(cp*2.1+1.3),noise(cp*2.1+6.7))-.5)*.42;
                vec2 ci = floor(cp), cf = fract(cp);
                float d1 = 8., d2 = 8.;
                for (int cy=-1;cy<=1;++cy) {
                    for (int cx=-1;cx<=1;++cx) {
                        vec2 g = vec2(float(cx),float(cy));
                        uvec2 q = uvec2(ivec2(ci+g)+16384);
                        uint h = hash(q.x*7919u^q.y*104729u^own_k);
                        vec2 o = vec2(float(h&255u),float((h>>8)&255u))/255.*.78+.11;
                        float dd = length(g+o-cf);
                        if (dd < d1) { d2 = d1; d1 = dd; }
                        else if (dd < d2) { d2 = dd; }
                    }
                }
                float edge = d2-d1;
                float fw = max(fwidth(edge),.008);
                float map_ck = (1.-smoothstep(.016,.050+fw*1.4,edge))*mc_gate*crack_vis*(.45+.45*age);
                s.c *= 1.-map_ck*.16;
                s.ao *= 1.-map_ck*.12;
            }
        }
        float warp = noise(vec2(a*.0009+rnd(own_k+13u)*9.,at.y*.0014))*2.6+noise(vec2(a*.0032,at.y*.0048))*.55;
        float ck = abs(fract(a*.00038+rnd(own_k+17u)*13.+warp*.42)-.5);
        float gate = smoothstep(.70,.88,noise(vec2(a*.00055+2.,at.y*.00065+5.)));
        float crack = (1.-smoothstep(.0,.008,ck))*gate*age*crack_vis;
        s.c *= 1.-crack*.14;
        s.ao *= 1.-crack*.12;
        // 5) Sparse irregular spalled render holes exposing brick/rubble with broken edge thickness.
        if (wide_ren) spall_render(at,out_,a,up,own_k,age,t_l,s);
    } else if (brick_w) {
        // 1) One or two areas of newer repointed/rebuilt brick aligned to 7.5 cm courses with toothed vertical ends.
        float course = floor(at.y/32.55);
        float tooth = mod(course,2.)*48.;
        vec2 bcell = vec2(2150.,1750.);
        vec2 bi = floor(vec2(a,at.y)/bcell);
        uvec2 bq = uvec2(ivec2(bi)+16384);
        uint bh = hash(bq.x*7919u^bq.y*104729u^own_k^0x3b71u);
        if (rnd(bh) < .28) {
            vec2 bctr = (bi+.26+.48*vec2(rnd(bh+1u),rnd(bh+2u)))*bcell;
            float bhw = mix(290.,680.,rnd(bh+3u));
            float bhh = floor(mix(190.,500.,rnd(bh+4u))/32.55)*32.55;
            float dx_b = abs((a+tooth)-bctr.x)-bhw;
            float dy_b = abs(course*32.55-bctr.y)-bhh;
            if (dx_b < 0. && dy_b < 0.) {
                float b_in = smoothstep(0.,-24.,dx_b)*smoothstep(0.,-16.,dy_b);
                vec3 fresh = mix(vec3(1.24,1.12,1.02),vec3(1.12,1.18,1.10),rnd(bh+5u));
                s.c = mix(s.c,s.c*fresh,b_in*.85);
                s.rough = mix(s.rough,max(.62,s.rough-.08),b_in*.55);
            }
        }
        // 2) Pale crystalline salt efflorescence bloom near the foot (0.15 to 1.25 m above ground).
        float eff_h = smoothstep(45.,145.,up)*(1.-smoothstep(260.,560.+160.*near.b,up));
        float eff_n = smoothstep(.40,.80,
            noise(vec2(a/480.+ox,at.y/280.+oy))*.62+
            noise(vec2(a/140.+3.,at.y/95.+7.))*.38);
        float eff = eff_h*eff_n*(.52+.48*age);
        s.c = mix(s.c,max(s.c*1.38,vec3(.55,.54,.50)),eff*.42);
        s.rough = clamp(s.rough+eff*.14,.04,1.);
        // 3) Seamless coal-soot darkening rising toward upper storeys and gable peaks (matches across eaves!).
        float hi_soot = smoothstep(1500.,4400.,up)*(.52+.48*wide.g)*(.55+.45*age);
        s.c = mix(s.c,s.c*vec3(.52,.49,.46),hi_soot*.36);
        s.rough = clamp(s.rough+hi_soot*.08,.04,1.);
    }
}
)GLSL" R"GLSL(
// Light traces in the actual substrate. No projecting sill or pipe here.
// Branches are per wall, and only enabled on surveyed planes.
void wall_traces(uint mask, vec2 xy, vec2 extent, float seed, inout Surf s) {
    float mid = mix(.25,.75,fract(seed*.71+.09))*extent.x;
    float level = mix(.35,.77,fract(seed*1.37))*extent.y;
    vec2 p = xy-vec2(mid,level);
    float grain = noise(xy/51.)*.45+noise(xy/209.)*.55;
    float fade = smoothstep(2.,144.,min(min(xy.x,extent.x-xy.x),min(xy.y,extent.y-xy.y)));
    float x = p.x, y = p.y, rough = grain-.5;
    float variation = .62+grain*.48;
    vec3 before = s.c;
    if ((mask&1u)!=0u) {
        float d = length(p/vec2(782.,496.))+.34*rough;
        s.c *= 1.+.22*(1.-smoothstep(.83,.96,d))*variation;
    }
    if ((mask&2u)!=0u) {
        float edge = y+.38*abs(x)+rough*38.;
        float lead = 1.-smoothstep(16.,30.,abs(edge));
        s.c *= 1.-lead*(.22+.36*grain)-.086*(1.-smoothstep(-5.,6.,edge));
    }
    if ((mask&4u)!=0u) {
        float shift = clamp((y+500.)*.52,0.,610.);
        float smoke = 1.-smoothstep(165.,345.,abs(x-shift)+rough*96.);
        s.c *= 1.-smoke*(.09+.27*grain);
    }
    if ((mask&8u)!=0u) {
        float wash = 1.-smoothstep(45.,380.,abs(x+extent.x*.17)+185.*rough);
        s.c *= mix(vec3(1.),vec3(.51,.62,.48),wash*(.38+.6*grain));
    }
    if ((mask&16u)!=0u) {
        // Cut-off joist ends along the lost first floor.
        vec2 d = abs(vec2(mod(x+85.,193.)-96.,y+480.));
        float hole = 1.-smoothstep(18.,29.,max(d.x,d.y*.61)+rough*11.);
        s.c *= 1.-.52*hole*variation*(1.-smoothstep(920.,1140.,abs(x)));
    }
    if ((mask&32u)!=0u) {
        float markDist = max(abs(x-240.)/915.,abs(y-400.)/360.)+.05*rough;
        s.c *= 1.+.16*(1.-smoothstep(.94,1.,markDist))*variation;
    }
    if ((mask&64u)!=0u) {
        float bend = 94.*(noise(vec2(2.,xy.y/390.))-.5)+rough*32.;
        float crack = 1.-smoothstep(1.,7.,abs(x-extent.x*.13+bend));
        s.c *= 1.-.44*crack*(1.-smoothstep(560.,970.,abs(y)));
    }
    if ((mask&128u)!=0u) {
        float water = xy.y-mix(240.,640.,fract(seed*1.73))+rough*45.;
        s.c *= mix(vec3(.71,.74,.68),vec3(1.),smoothstep(-52.,54.,water));
        s.c *= 1.+.13*(1.-smoothstep(14.,49.,abs(water-33.)));
    }
    if ((mask&256u)!=0u) {
        vec2 a = vec2(abs(abs(x+295.)-115.+rough*18.),y-692.);
        float rust = (1.-smoothstep(8.,32.,a.x))*smoothstep(-490.,0.,a.y)*(1.-smoothstep(5.,18.,a.y));
        s.c *= mix(vec3(1.),vec3(.72,.40,.24),rust*variation);
    }
    if ((mask&512u)!=0u) {
        float salt = smoothstep(.58,.86,grain)*(1.-smoothstep(185.,760.,xy.y));
        s.c = mix(s.c,vec3(.57,.52,.44),.45*salt);
    }
    if ((mask&1024u)!=0u) {
        float slot = abs(y+.27*x-366.+rough*54.);
        s.c *= 1.-.26*(1.-smoothstep(32.,59.,slot))*(1.-smoothstep(680.,1090.,abs(x)));
    }
    if ((mask&2048u)!=0u) {
        vec2 a = vec2(p.x+extent.x*.12,p.y+350.);
        float arch = length(vec2(a.x,max(a.y,0.)));
        float old = 1.-smoothstep(375.,427.,arch+rough*24.);
        s.c *= 1.-.18*old*variation*smoothstep(-990.,-900.,a.y);
    }
    if ((mask&4096u)!=0u) {
        // Sawtooth edge of a rebuilt brick panel.
        float tooth = mod(floor(xy.y/32.55),2.)*48.;
        float edge = max(abs(x+212.+tooth)-361.,abs(y-97.)-489.);
        s.c *= mix(vec3(1.19,1.09,1.04),vec3(1.),smoothstep(-11.,5.,edge));
    }
    s.c = mix(before,s.c,fade);
}
)GLSL" R"GLSL(
// ---- windows. The room behind the glass is a box the eye looks into; nothing of it is geometry.
vec3 stuff_colour(float r) {                 // tins, spines, cloth: the inks of the time, never a rainbow
    const vec3 ink[8] = vec3[8](vec3(.62,.55,.40),vec3(.36,.08,.06),vec3(.42,.27,.07),vec3(.07,.15,.10),vec3(.06,.09,.19),vec3(.23,.13,.07),vec3(.50,.47,.42),vec3(.11,.11,.12));
    return ink[int(r*7.99)]*(.7+.6*fract(r*37.));
}
float bar_(float x, float c, float w) { return step(abs(x-c),w); }
)GLSL" R"GLSL(
// What is sold behind each name on the sheet of signs (textures.py, SIGNS; the same order).
// 0 grocer 1 clothes 2 cafe 3 books 4 office 5 pub 6 butcher 7 baker 8 chemist 9 jeweller 10 ironmonger 11 shoes 12 fruit
// 13 toys 14 wireless 15 pictures 16 cloth 17 pianos 18 bicycles 19 records, films 20 antiques 21 optician 22 dairy 24 flowers 25 hair
// 23 tackle and chandlery. The Weaver (50) is a pub in folk/atlas.py.
const int kTrades[64] = int[64](1,2,7,6,19,4,2,4,5,5,1,3,2,11,23,2,8,9,5,10,11,1,20,5,17,12,2,14,20,24,13,2,0,7,21,5,19,16,2,3,5,22,4,5,14,5,15,15,4,4,5,16,18,0,2,0,15,3,23,11,23,5,25,20);
int trade_of(uint seed) { return kTrades[hash(seed)%64u]; }      // the seed its sign has
// The place on a shelf: -.5 to .5 across, 0 to 1 up.
vec2 niche(float x, float y, float px, float py, uint seed, out uint id) {
    vec2 q = vec2(x/px,y/py), i = floor(q);
    id = uint(int(i.x)+64)*61u+uint(int(i.y)+64)*733u+seed;
    return vec2(q.x-i.x-.5,q.y-i.y);
}
float stroke(vec2 p, vec2 a, vec2 b) { vec2 d = b-a; return length(p-a-d*clamp(dot(p-a,d)/dot(d,d),0.,1.)); }
float ball(vec2 p, vec2 at, vec2 r) { vec2 q = (p-at)/r; return 1.-dot(q,q); }      // above 0 inside, 1 in the middle
vec3 view_(vec2 f, uint id) {                // a small painting: sky, hills, a field or the sea
    float a = rnd(id), hill = .1+.25*rnd(id+1u)+.14*sin(f.x*(2.+3.*a)+a*9.);
    vec3 sky = mix(vec3(.55,.62,.66),vec3(.66,.50,.33),step(.7,a)), land = mix(vec3(.17,.21,.09),vec3(.12,.20,.27),step(.5,rnd(id+2u)));
    return f.y > hill ? sky*(.8+.2*f.y) : land*(.8+.5*fract(f.y*3.7+f.x));
}
// A wall of a shop at w (0..1 across and up), by trade.
vec3 trade(vec2 w, float wide, float high, uint seed, int kind, bool back) {
    const vec3 wood = vec3(.26,.18,.11), dark = vec3(.10,.075,.05), white = vec3(.62,.62,.58);
    vec3 paper = mix(vec3(.50,.45,.36),vec3(.42,.46,.42),rnd(seed+3u)), c = paper*(.9+.1*step(.09,w.y));
    float x = w.x*wide, y = w.y*high;
    uint id;
    vec2 q;
    if (kind == 0) {                         // tins, packets, jars, a few of each side by side, to the ceiling
        float py = high/5.5;
        q = niche(x,y,88.,py,seed,id);
        uint run = uint(floor(x/352.)+64.)*17u+uint(floor(y/py))*977u+seed;
        float tall = .40+.36*rnd(run+5u), up = (q.y-.09)/tall;
        c = q.y < .09 ? wood : dark;
        if (w.y < .92 && up > 0. && up < 1. && abs(q.x) < .43) {
            c = stuff_colour(rnd(run))*(.45+.75*sqrt(max(1.-4.6*q.x*q.x,0.)));
            if (abs(up-.5) < .22) c = mix(c,vec3(.66,.62,.50),.7);
        }
    } else if (kind == 1) {                  // clothes on rails, a mirror
        float col = x/46.;
        id = uint(col)*131u+seed;
        c = paper;
        if (w.y > .14 && w.y < .58 && rnd(uint(w.x*4.)+seed) > .2) c = stuff_colour(rnd(id))*(.6+.4*abs(sin(fract(col)*3.14)));
        if (abs(w.y-.60) < .008) c = vec3(.55);
        if (w.x > .42 && w.x < .56 && w.y > .1 && w.y < .8 && back) c = vec3(.34,.38,.40)+.12*w.y;
    } else if (kind == 2) {                  // panelling, pictures, a counter with an urn
        c = w.y < .38 ? vec3(.20,.10,.055)*(.8+.3*step(.08,fract(x/210.))) : vec3(.55,.47,.32);
        vec2 f = vec2(fract(x/620.)-.5,w.y-.62)/vec2(.24,.11);
        if (max(abs(f.x),abs(f.y)) < 1.) c = max(abs(f.x),abs(f.y)) > .86 ? vec3(.10,.07,.04) : view_(f,uint(x/620.)+seed);
        if (back && w.y < .46 && w.x > .3) c = w.y > .43 ? vec3(.44,.40,.34) : vec3(.26,.13,.07);
        if (back && bar_(w.x,.62,.035)*step(.46,w.y)*step(w.y,.62) > 0.) c = vec3(.58,.58,.56);
    } else if (kind == 3) {                  // spines
        q = niche(x,y,17.,high/7.,seed,id);
        c = vec3(.17,.11,.065);
        if (w.y < .9 && q.y > .08 && q.y < .66+.24*rnd(id)) c = stuff_colour(rnd(id+9u));
    } else if (kind == 5) {                  // a dark bar, bottles before a mirror, lamps on the walls
        c = vec3(.15,.075,.04)*(.75+.35*step(.07,fract(x/190.))*step(.05,abs(w.y-.40)));
        if (back && w.y > .44 && w.y < .84) {
            q = niche(x,y-.44*high,34.,.2*high,seed,id);
            c = vec3(.20,.15,.09)*(.6+w.y);
            float neck = q.y > .52 ? .13 : .36, tall = .62+.26*rnd(id);
            if (q.y < .06) c = wood;
            else if (q.y < tall && abs(q.x) < neck) {
                float r = rnd(id+3u);
                c = (r < .4 ? vec3(.30,.13,.03) : r < .7 ? vec3(.05,.13,.05) : vec3(.42,.42,.36))*(.6+.9*max(0.,1.-abs(q.x+.1)*4.));
                if (abs(q.y-.27) < .10) c = vec3(.60,.54,.40);
            }
        } else if (back && w.y < .42) c = w.y > .385 ? vec3(.34,.18,.09) : vec3(.19,.09,.045)*(.75+.35*step(.08,fract(x/260.)));
        else if (!back) {
            vec2 f = vec2(fract(x/560.)-.5,w.y-.62)/vec2(.20,.10);
            if (max(abs(f.x),abs(f.y)) < 1.) c = max(abs(f.x),abs(f.y)) > .84 ? vec3(.34,.24,.10) : view_(f,uint(x/560.)+seed);
        }
    } else if (kind == 6 || kind == 22) {       // white tiles; meat on a rail, or cheeses
        vec2 t = fract(vec2(x/66.+.5*step(.5,fract(y/132.)),y/66.));
        c = white*(.72+.28*step(.06,min(t.x,t.y)));
        if (abs(w.y-.40) < .02) c = kind == 6 ? vec3(.34,.05,.04) : vec3(.10,.24,.13);
        if (kind == 6) {
            if (abs(w.y-.86) < .008) c = vec3(.45);
            q = vec2(fract(x/210.)-.5,(w.y-.42)/.43);
            id = uint(x/210.)+seed;
            float half_ = .30*sqrt(max(0.,q.y*(1.-q.y)*4.))*(1.15-.5*q.y);
            if (rnd(id) > .22 && q.y > 0. && q.y < 1. && abs(q.x) < half_) c = mix(vec3(.42,.09,.07),vec3(.66,.52,.42),smoothstep(.35,.75,noise(vec2(x*.035,y*.012))+.5*abs(q.x)/half_-.1));
        } else if (w.y > .44 && w.y < .88) {
            q = niche(x,y-.44*high,120.,.147*high,seed,id);
            float r = .34+.10*rnd(id+2u);
            if (q.y < .08) c = wood;
            else if (rnd(id) > .5 ? q.y < .52 && abs(q.x) < r : abs(q.x) < .13 && q.y < .8) c = (rnd(id) > .5 ? mix(vec3(.66,.44,.13),vec3(.62,.55,.38),rnd(id+4u)) : vec3(.70))*(.6+.5*sqrt(max(0.,1.-q.x*q.x*5.)));
        }
    } else if (kind == 7) {                  // loaves on slatted shelves
        q = niche(x,y-.30*high,104.,.155*high,seed,id);
        c = w.y < .30 ? vec3(.34,.22,.12) : vec3(.58,.48,.33);
        if (w.y > .30 && w.y < .92) {
            float k = ball(q,vec2(0.,.12),vec2(.46,.40+.25*rnd(id)));
            if (q.y < .12) c = vec3(.38,.24,.12);
            else if (k > 0. && rnd(id+1u) > .12) c = mix(vec3(.60,.38,.15),vec3(.34,.16,.05),rnd(id+2u))*(.55+.7*sqrt(k))*(.85+.3*step(.5,fract(q.x*3.+q.y)));
        }
    } else if (kind == 8 || kind == 21) {    // white shelves of small boxes; or rows of spectacles and the card of letters
        c = white*.95;
        if (kind == 8 && w.y > .12 && w.y < .9) {
            float py = high/8.;
            q = niche(x,y,44.,py,seed,id);
            uint run = uint(floor(x/176.)+64.)*29u+uint(floor(y/py))*577u+seed;
            float tall = .35+.4*rnd(run+5u), up = (q.y-.07)/tall;
            c = q.y < .07 ? white*.75 : white*.42;
            if (up > 0. && up < 1. && abs(q.x) < .46) c = abs(up-.35-.3*rnd(run)) < .14 ? stuff_colour(rnd(run+7u))*1.3 : vec3(.66,.66,.63);
        } else if (kind == 21 && w.y > .30 && w.y < .84) {
            q = niche(x,y,96.,.075*high,seed,id);
            float o = min(abs(length((q-vec2(-.17,.5))*vec2(1.,.75))-.13),abs(length((q-vec2(.17,.5))*vec2(1.,.75))-.13));
            if (q.y < .08) c = white*.6;
            if (o < .035 && rnd(id) > .1) c = stuff_colour(rnd(id+3u))*.5;
            vec2 f = (w-vec2(.5,.60))/vec2(150./wide,.17);
            if (back && max(abs(f.x),abs(f.y)) < 1.) {
                float line = floor((1.-f.y)*3.5), size_ = 1.-.12*line;
                vec2 g = vec2(fract(f.x*(1.+line)*.8+.5),fract((1.-f.y)*3.5));
                c = vec3(.72)*(abs(g.x-.5) < .28*size_ && abs(g.y-.5) < .30*size_ && fract(g.x*2.7+g.y*1.7+line*.3) > .42 ? .08 : 1.);
            }
        }
    } else if (kind == 9) {                  // dark cloth, lit cases, a wall of clocks
        c = mix(vec3(.045,.06,.13),vec3(.13,.03,.05),step(.5,rnd(seed+2u)));
        q = niche(x,y,230.,.24*high,seed,id);
        if (w.y > .46) {
            float r = length((q-vec2(0.,.5))*vec2(1.,.24*high/230.)), t = rnd(id)*6.28;
            vec2 d = (q-vec2(0.,.5))*vec2(1.,.24*high/230.);
            if (r < .30) c = r > .25 ? vec3(.50,.33,.10) : (stroke(d,vec2(0.),.20*vec2(sin(t),cos(t))) < .013 || stroke(d,vec2(0.),.13*vec2(cos(t*3.),sin(t*3.))) < .017 ? vec3(.03) : vec3(.66,.63,.55));
        } else {
            c = w.y < .20 ? vec3(.20,.11,.06) : c*1.7;
            if (w.y > .2 && rnd(uint(x/13.)*31u+uint(y/11.)*877u+seed) > .90) c = mix(vec3(1.1,.75,.25),vec3(1.1),rnd(id+uint(x/13.)));
        }
)GLSL" R"GLSL(
    } else if (kind == 10 || kind == 18 || kind == 23) {
        c = vec3(.40,.29,.17)*(.86+.14*step(.12,length(fract(vec2(x,y)/36.)-.5)));
        if (w.y < .42) {
            q = niche(x,y,96.,.07*high,seed,id);
            c = vec3(.27,.16,.085)*(.6+.4*step(.06,min(.5-abs(q.x),min(q.y,1.-q.y))));
            if (ball(q,vec2(0.,.5),vec2(.07,.13)) > 0.) c = vec3(.55,.42,.18);
        } else if (kind == 23) {             // coils on pegs above the drawers
            q = niche(x,y-.42*high,220.,265.,seed,id);
            float radius = length((q-vec2(0.,.45))*vec2(1.,.82));
            if (radius > .16 && radius < .34) c = mix(vec3(.64,.48,.26),vec3(.24,.36,.38),rnd(id))*(.75+.25*cos(radius*145.));
            if (abs(q.x) < .045 && abs(q.y-.64) < .06) c = dark;
        } else if (kind == 10 && w.y < .92) {
            q = niche(x,y-.42*high,84.,.25*high,seed,id);
            float h_ = .25+.55*rnd(id), top = .92;
            if (abs(q.x) < .07 && q.y < top && q.y > top-h_) c = vec3(.46,.27,.10);
            if (abs(q.x) < (.14+.26*rnd(id+5u)) && q.y < top-h_+.16 && q.y > top-h_-.06*rnd(id+6u)) c = vec3(.34,.35,.36)*(.7+.6*step(0.,q.x));
        } else if (kind == 18) {
            vec2 d = vec2(fract(x/330.)-.5,(y-.68*high)/330.);
            float r = length(d);
            if (abs(r-.42) < .028) c = vec3(.03); else if (abs(r-.385) < .009) c = vec3(.55);
            else if (r < .38 && (r < .04 || abs(sin(atan(d.y,d.x)*8.))*r < .006)) c = vec3(.5);
        }
    } else if (kind == 11 || kind == 16 || kind == 19) {     // boxes of shoes; bolts of cloth; cases with a picture on the front
        float px = kind == 11 ? 150. : kind == 16 ? 210. : 62., py = kind == 11 ? high/13. : kind == 16 ? high/11. : high/8.;
        q = niche(x,y,px,py,seed,id);
        c = dark*1.4;
        if (w.y < .90 && w.y > .06 && abs(q.x) < .47 && q.y > .08) {
            float r = rnd(id);
            if (kind == 11) c = abs(q.x-.2) < .16 && abs(q.y-.5) < .22 ? vec3(.62) : mix(stuff_colour(r),vec3(.45,.36,.24),.45);
            else if (kind == 16) { c = stuff_colour(r)*(.55+.7*sqrt(max(0.,1.-pow(abs(q.y-.54)*2.1,2.)))); if (r > .6) c *= .75+.5*step(.5,fract(q.x*(5.+9.*rnd(id+1u)))); }
            else if (q.y < .92) c = q.y > .30 ? mix(stuff_colour(r),view_(vec2(q.x*2.,q.y),id),.55) : stuff_colour(fract(r*7.))*1.2;
        }
    } else if (kind == 12 || kind == 24) {   // crates in tiers, or pails of flowers before green
        c = mix(vec3(.24,.33,.22),paper,.4);
        if (w.y < .56) {
            q = niche(x,y,210.,.14*high,seed,id);
            c = vec3(.36,.24,.12)*(.7+.3*step(.5,fract(q.y*5.)));
            vec3 ink = kind == 24 ? mix(stuff_colour(rnd(id)),vec3(.72,.30,.34),.5) : rnd(id) < .25 ? vec3(.20,.34,.08) : rnd(id) < .5 ? vec3(.66,.28,.04) : rnd(id) < .75 ? vec3(.48,.06,.04) : vec3(.62,.50,.10);
            if (q.y > .34 && abs(q.x) < .47) {
                vec2 g = fract(vec2(x/34.+.5*step(.5,fract(y/60.)),y/30.))-.5;
                c = ink*(.35+1.*max(0.,1.-dot(g,g)*4.4));
                if (kind == 24 && fract(rnd(uint(x/34.)*7u+uint(y/30.)*131u)*5.) < .4) c = vec3(.09,.17,.05);
            }
        } else if (rnd(uint(x/160.)*7u+seed) > .4 && abs(fract(x/160.)-.5) < .33 && abs(w.y-.68) < .05) c = vec3(.68,.66,.56)*(.35+.65*step(.12,abs(fract(w.y*31.)-.5)));
    } else if (kind == 13) {                 // boxes, balls and bears
        q = niche(x,y,128.,high/5.5,seed,id);
        float r = rnd(id);
        c = q.y < .08 ? vec3(.55,.50,.40) : vec3(.34,.42,.46);
        vec3 ink = mix(stuff_colour(rnd(id+1u))*1.3,vec3[4](vec3(.62,.10,.07),vec3(.08,.22,.50),vec3(.70,.50,.08),vec3(.10,.36,.16))[int(rnd(id+2u)*3.99)],.7);
        if (w.y < .9 && q.y > .08) {
            float b = ball(q,vec2(0.,.36),vec2(.30,.28));
            if (r < .3) { if (b > 0.) c = ink*(.5+.6*sqrt(b))*(.8+.4*step(.0,sin(q.x*16.))); }
            else if (r < .55) {
                float k = max(max(ball(q,vec2(0.,.28),vec2(.24,.21)),ball(q,vec2(0.,.60),vec2(.19,.16))),max(ball(q,vec2(-.15,.73),vec2(.07,.06)),ball(q,vec2(.15,.73),vec2(.07,.06))));
                if (k > 0.) c = mix(vec3(.34,.20,.09),vec3(.50,.36,.20),rnd(id+3u))*(.55+.6*sqrt(k));
            } else if (abs(q.x) < .40 && q.y < .45+.35*rnd(id+4u)) c = abs(q.x) < .28 && fract(q.y*2.3) > .3 ? ink*1.2 : ink*.6;
        }
    } else if (kind == 14) {                 // sets and speakers
        q = niche(x,y,250.,high/4.6,seed,id);
        c = q.y < .07 ? vec3(.30) : paper*.55;
        if (w.y < .88 && q.y > .07 && q.y < .80 && abs(q.x) < .44) {
            c = rnd(id) < .7 ? vec3(.05) : vec3(.22,.12,.06);
            if (rnd(id+1u) < .55) { if (abs(q.x) < .36 && q.y > .22 && q.y < .73) c = vec3(.10,.14,.17); }
            else if (min(length((q-vec2(-.22,.42))*vec2(1.,.9)),length((q-vec2(.22,.42))*vec2(1.,.9))) < .16) c = vec3(.13)*(.6+.8*fract(length(q-vec2(sign(q.x)*.22,.42))*18.));
            else if (abs(q.x) < .05) c = vec3(.35);
        }
    } else if (kind == 15 || kind == 20) {   // frames; among old things, furniture below them
        c = kind == 15 ? vec3(.64,.62,.57) : paper*.7;
        q = niche(x,y-.36*high,360.,.30*high,seed,id);
        vec2 half2 = vec2(.24+.18*rnd(id),.24+.18*rnd(id+1u)), f = (q-vec2(0.,.5))/half2;
        float e = max(abs(f.x),abs(f.y));
        if (w.y > .36 && w.y < .96 && e < 1.) c = e > .87 ? mix(vec3(.45,.31,.10),dark,step(.5,rnd(id+2u))) : (e > .74 && kind == 15 ? vec3(.68) : view_(f,id));
        if (kind == 20 && w.y < .40) {
            q = niche(x,y,300.,.40*high,seed,id);
            if (abs(q.x) < .42 && q.y < .55+.4*rnd(id+6u)) c = mix(vec3(.24,.11,.05),vec3(.34,.20,.09),rnd(id+7u))*(.55+.45*step(.07,fract(q.y*3.1))*step(.06,abs(q.x)));
        }
    } else if (kind == 17) {                 // uprights along the wall
        q = niche(x,y,680.,high,seed,id);
        if (abs(q.x) < .43 && w.y < .44) {
            c = rnd(id) < .6 ? vec3(.025) : vec3(.20,.09,.04);
            if (abs(w.y-.245) < .018 && abs(q.x) < .40) c = vec3(.66)*step(.14,fract(x/11.));
            else if (abs(w.y-.33) < .05 && abs(q.x) < .36) c *= 1.9;
        } else if (w.y > .55 && w.y < .8 && abs(q.x) < .2) c = view_(vec2(q.x*4.,(w.y-.67)*8.),id);
    } else if (kind == 25) {                 // a row of mirrors with their lamps, a shelf of bottles under each
        q = niche(x,y,420.,high,seed,id);
        c = mix(vec3(.60,.50,.50),vec3(.52,.58,.56),rnd(seed+3u));
        if (abs(q.x) < .33 && w.y > .36 && w.y < .74) c = vec3(.34,.38,.40)*(.8+.5*fract(q.x+w.y*.7))+(abs(q.x) > .29 && fract(w.y*17.) > .5 ? vec3(.7,.6,.4) : vec3(0.));
        else if (abs(q.x) < .36 && abs(w.y-.33) < .012) c = vec3(.6);
        else if (abs(q.x) < .30 && w.y > .342 && w.y < .36+.03*rnd(uint(x/22.)+seed)) c = stuff_colour(rnd(uint(x/22.)+seed));
    } else {                                 // an office, an agent: desk height panelling, notices
        c = w.y < .36 ? vec3(.30,.27,.22) : vec3(.52,.51,.46);
        q = vec2(x/230.,w.y*7.);
        if (w.y > .42 && w.y < .8 && rnd(uint(q.x)*17u+uint(q.y)*71u+seed) > .45 && fract(q.x) > .12 && fract(q.y) > .14) c = mix(vec3(.72,.70,.62),stuff_colour(rnd(uint(q.x)+seed)),.35);
        if (kind == 4) {
            float bay = fract(x/540.);
            if (w.y < .36) c *= .65+.35*step(.035,bay);
            if (abs(w.y-.36) < .014 || abs(w.y-.84) < .012) c = wood;
            if (w.y > .42 && w.y < .80 && (bay < .05 || bay > .95)) c = dark;
            if (back && w.x > .38 && w.x < .62 && w.y < .72)
                c = abs(w.x-.50) < .103 && w.y > .34 && w.y < .69 ? vec3(.19,.26,.25) : wood;
        }
    }
    return c;
}
)GLSL" R"GLSL(
// How far apart the things in the window stand.
float apart(int kind) {
    const float a[26] = float[26](190.,360.,330.,135.,170.,330.,210.,190.,170.,230.,200.,230.,210.,190.,380.,420.,120.,860.,820.,135.,360.,190.,190.,230.,210.,170.);
    return a[kind];
}
// One thing in the window: p from the middle of its foot on the stand, y up, 434 to a metre. w: how much it gives of its own light, + 1.
vec4 ware(vec2 p, int kind, uint id, vec3 screen) {
    float r = rnd(id+7u), r2 = rnd(id+9u), k;
    vec3 ink = stuff_colour(r);
    if (p.y < 0.) return vec4(0.);
    if (kind == 0) {                         // a pyramid of tins
        float row = floor(p.y/44.), n = 4.-row, x = p.x/38.+n*.5;
        if (row > 3. || x < 0. || x >= n) return vec4(0.);
        float a = fract(x)-.5, u = fract(p.y/44.);
        return vec4((abs(u-.5) < .27 ? vec3(.64,.58,.44) : ink)*(.4+.8*sqrt(max(0.,1.-4.*a*a)))*(u < .05 ? .4 : 1.),1.);
    }
    if (kind == 3 || kind == 19) {           // face on, leaning back
        float h = kind == 3 ? 110.+30.*r2 : 118., w = kind == 3 ? 40.+8.*r : 58.;
        if (abs(p.x) > w || p.y > h) return vec4(0.);
        vec2 f = vec2(p.x/w,p.y/h);
        if (f.y > .66 && f.y < .84 && abs(f.x) < .7) return vec4(vec3(.62,.58,.46)*step(.25,fract(f.x*4.1+r)),1.);
        return vec4(f.y < .60 && abs(f.x) < .78 && f.y > .12 ? mix(ink,view_(vec2(f.x,f.y*2.-.7),id),.6) : ink,1.);
    }
    if (kind == 4) {                         // cards in the window, one over the other
        vec2 f = vec2(p.x/70.,fract(p.y/125.)*2.-1.);
        if (p.y > 500. || abs(f.x) > 1. || abs(f.y) > .84) return vec4(0.);
        uint q = id+uint(p.y/125.)*37u;
        return vec4(f.y > -.25 && abs(f.x) < .86 && f.y < .72 ? (f.y < .25+.25*abs(fract(f.x+.5)-.5) && abs(f.x) < .6 ? mix(vec3(.40,.20,.13),vec3(.55,.50,.42),rnd(q)) : vec3(.42,.52,.58)) : vec3(.70)*(.45+.55*step(.45,fract(f.y*7.))),1.);
    }
    if (kind == 6) {                         // white trays of cuts, parsley between them
        k = max(ball(p,vec2(-34.,30.),vec2(36.,22.)),ball(p,vec2(32.,34.),vec2(38.,26.)));
        if (k > 0.) return vec4(mix(vec3(.46,.07,.06),vec3(.62,.36,.30),smoothstep(.45,.6,noise(p*.08+r*30.)))*(.6+.5*sqrt(k)),1.);
        if (p.y < 14. && abs(p.x) < 88.) return vec4(vec3(.66),1.);
        return p.y < 24.+9.*sin(p.x*.4) && abs(p.x) < 100. ? vec4(.07,.20,.04,1.) : vec4(0.);
    }
    if (kind == 7) {                         // loaves; a cake on its foot
        if (r2 < .35) {
            if (abs(p.x) < 8. && p.y < 60. || abs(p.x) < 70. && abs(p.y-62.) < 5.) return vec4(vec3(.55),1.);
            if (abs(p.x) < 54. && p.y > 66. && p.y < 116.) return vec4((p.y > 100.-8.*abs(sin(p.x*.13)) ? vec3(.70,.60,.55) : mix(vec3(.36,.17,.07),vec3(.62,.36,.34),r))*(.55+.5*sqrt(1.-p.x*p.x/2916.)),1.);
            for (float i=-1.;i<1.5;i+=1.) if (ball(p,vec2(i*32.,121.),vec2(7.)) > 0.) return vec4(.5,.03,.03,1.);
            return vec4(0.);
        }
        k = max(ball(p,vec2(-6.,6.),vec2(78.,62.)),ball(p,vec2(4.,50.),vec2(50.,40.)*step(.7,r2)+.01));
        return k > 0. ? vec4(mix(vec3(.64,.40,.15),vec3(.36,.17,.05),r)*(.5+.7*sqrt(k))*(.8+.3*step(.3,fract((p.x+p.y*.5)*.035))),1.) : vec4(0.);
    }
    if (kind == 8 || kind == 25) {           // the old coloured flasks, or a stack of boxes
        if (r2 < .45 && kind == 8) {
            vec3 w = r < .33 ? vec3(.55,.05,.04) : r < .66 ? vec3(.04,.36,.14) : vec3(.05,.14,.55);
            k = max(ball(p,vec2(0.,62.),vec2(48.,56.)),ball(p,vec2(0.,146.),vec2(26.,34.)));
            if (k > 0.) return vec4(w*(.5+.8*sqrt(k))+.5*max(0.,ball(p,vec2(-18.,84.),vec2(9.,16.))),1.3);
            return abs(p.x) < 9. && p.y > 100. && p.y < 206. || abs(p.x) < 34. && p.y < 10. ? vec4(vec3(.45,.48,.48),1.) : vec4(0.);
        }
        float row = floor(p.y/34.), n = 3.-row;
        if (row > 2. || abs(p.x) > n*24.) return vec4(0.);
        return vec4(abs(fract(p.y/34.)-.5) < .16 ? ink*1.3 : vec3(.66)*(.8+.2*step(.05,fract(p.x/48.+n*.5))),1.);
    }
    if (kind == 9) {                         // a velvet neck with a chain; a clock
        if (r2 < .7) {
            float w = p.y < 120. ? mix(74.,60.,p.y/120.) : p.y < 170. ? mix(60.,20.,(p.y-120.)/50.) : 20.;
            if (p.y > 205. || abs(p.x) > w) return vec4(0.);
            float d = abs(length((p-vec2(0.,165.))*vec2(1.,.72))-46.);
            if (p.y < 158. && d < 4.) return vec4((r < .6 ? vec3(1.1,.75,.24) : vec3(1.))*(.5+.8*step(.5,fract(atan(p.x,p.y-165.)*7.))),1.3);
            if (ball(p,vec2(0.,96.),vec2(8.,11.)) > 0.) return vec4(r < .5 ? vec3(.9,.1,.1) : vec3(.15,.5,.9),1.5);
            return vec4(vec3(.05,.045,.10)*(.5+1.1*sqrt(1.-p.x*p.x/(w*w))),1.);
        }
        k = length(p-vec2(0.,78.));
        if (k < 46.) return vec4(k > 38. ? vec3(.60,.42,.14) : (stroke(p-vec2(0.,78.),vec2(0.),vec2(14.,22.)) < 2. || stroke(p-vec2(0.,78.),vec2(0.),vec2(-18.,8.)) < 2.6 ? vec3(.03) : vec3(.68,.66,.58)),1.);
        return abs(p.x) < 62. && p.y < 40. ? vec4(.26,.12,.05,1.) : vec4(0.);
    }
    if (kind == 23) {                        // rods with cork handles and reels
        float x = p.x-(r-.5)*p.y*.25;
        if (abs(x) < (p.y < 64. ? 6. : 2.5) && p.y < 360.+r2*160.)
            return vec4(p.y < 64. ? vec3(.65,.42,.19) : fract(p.y/72.) < .09 ? vec3(.80,.24,.08) : vec3(.08,.09,.10),1.);
        float radius = length(vec2(x-16.,p.y-40.));
        return radius < 18. ? vec4(vec3(.48,.49,.46)*(radius < 12. ? .35 : 1.),1.) : vec4(0.);
    }
    if (kind == 10) {                        // a pail, a lantern, a can
        if (r2 < .5) {
            float w = 38.+p.y*.17;
            if (p.y < 92. && abs(p.x) < w) return vec4((r < .5 ? vec3(.44,.46,.47) : ink)*(.45+.8*sqrt(max(0.,1.-p.x*p.x/(w*w))))*(abs(p.y-70.) < 3. ? .6 : 1.),1.);
            return p.y >= 92. && abs(length((p-vec2(0.,92.))*vec2(1.,.8))-50.) < 2.5 ? vec4(vec3(.3),1.) : vec4(0.);
        }
        if (p.y < 26. && abs(p.x) < 38. || p.y > 104. && p.y < 128. && abs(p.x) < 38.-(p.y-104.)*.9) return vec4(ink*1.2,1.);
        if (p.y >= 26. && p.y <= 104. && abs(p.x) < 27.) return vec4(abs(p.x) > 23. ? vec3(.3) : vec3(.42,.40,.30)*(.7+.5*step(p.x,-6.)),1.);
        return p.y > 128. && abs(length(p-vec2(0.,132.))-24.) < 2.5 ? vec4(vec3(.3),1.) : vec4(0.);
    }
    if (kind == 11) {                        // a pair on a block
        if (p.y < 46.) return abs(p.x) < 92. ? vec4(vec3(.52,.44,.32)*(p.y > 41. ? 1.2 : .8),1.) : vec4(0.);
        for (float i=0.;i<1.5;i+=1.) {
            vec2 c = p-vec2(-10.+22.*i,46.+7.*(1.-i));
            float top = c.x < -18. ? 44.+.25*c.x : mix(40.,17.,smoothstep(-18.,38.,c.x));
            if (r2 > .6) { top = c.x < -10. ? 118. : top; }                              // a boot
            float sole = r > .55 ? (c.x < -24. ? 0. : 15.*smoothstep(48.,-10.,c.x)) : 0.;  // a heel
            if (c.x > -48. && c.x < 60.-pow(max(0.,c.y-6.),1.35)*.28 && c.y > sole && c.y < top) return vec4((c.y < sole+5. ? vec3(.04) : mix(ink,vec3(.22,.10,.05),.45)*1.7)*(.6+.7*c.y/top)*(i < .5 ? 1. : .8),1.);
        }
        return vec4(0.);
    }
    if (kind == 12) {                        // a heap of fruit in its box
        if (p.y < 34.) return abs(p.x) < 92. ? vec4(vec3(.42,.28,.14)*(.6+.4*step(.12,fract(p.y/17.))),1.) : vec4(0.);
        vec3 f = r < .25 ? vec3(.24,.42,.07) : r < .5 ? vec3(.74,.32,.03) : r < .75 ? vec3(.56,.05,.04) : vec3(.70,.58,.10);
        float row = floor((p.y-34.)/25.), n = 6.-row, x = p.x/28.+n*.5;
        if (row > 3. || x < 0. || x >= n) return vec4(0.);
        vec2 g = vec2(fract(x)-.5,fract((p.y-34.)/25.)-.5);
        k = 1.-dot(g,g)*3.6;
        return k > 0. ? vec4(f*(.35+.85*sqrt(k)),1.) : vec4(f*.12,1.);
    }
    if (kind == 24) {                        // a pail of flowers
        float w = 28.+p.y*.16;
        if (p.y < 78.) return abs(p.x) < w ? vec4(vec3(.36,.38,.38)*(.5+.7*sqrt(1.-p.x*p.x/(w*w))),1.) : vec4(0.);
        if (ball(p,vec2(0.,150.),vec2(88.,86.)) < 0.) return vec4(0.);
        vec3 f = vec3[5](vec3(.72,.08,.10),vec3(.80,.62,.08),vec3(.74,.70,.66),vec3(.48,.16,.50),vec3(.80,.36,.44))[int(r*4.99)];
        vec2 g = p/27., i = floor(g);
        g = fract(g)-.5-.25*(vec2(rnd(uint(int(i.x)+40)*7u+uint(int(i.y))*91u+id),rnd(uint(int(i.x)+40)*13u+uint(int(i.y))*57u+id))-.5);
        k = length(g);
        return vec4(p.y > 104. && k < .40 ? (k < .10 ? vec3(.55,.40,.06) : f*(.55+.5*abs(cos(atan(g.y,g.x)*2.5)))) : vec3(.07,.16,.04)*(.6+.8*noise(p*.11)),1.);
    }
    if (kind == 13) {                        // a bear, a ball, bricks, a drum
        if (r2 < .4) {
            k = max(max(ball(p,vec2(0.,48.),vec2(40.,46.)),ball(p,vec2(0.,112.),vec2(33.,30.))),max(max(ball(p,vec2(-26.,138.),vec2(12.)),ball(p,vec2(26.,138.),vec2(12.))),max(ball(p,vec2(-36.,14.),vec2(20.,17.)),ball(p,vec2(36.,14.),vec2(20.,17.)))));
            k = max(k,max(ball(p,vec2(-42.,64.),vec2(14.,26.)),ball(p,vec2(42.,64.),vec2(14.,26.))));
            if (k <= 0.) return vec4(0.);
            if (length(vec2(abs(p.x)-12.,p.y-118.)) < 3.6 || ball(p,vec2(0.,106.),vec2(6.,4.)) > 0.) return vec4(vec3(.02),1.);
            if (abs(p.y-84.) < 5. && abs(p.x) < 24.) return vec4(.55,.05,.05,1.);
            return vec4(mix(vec3(.36,.21,.09),vec3(.56,.40,.22),r)*(.5+.65*sqrt(k)),1.);
        }
        if (r2 < .6) { k = ball(p,vec2(0.,52.),vec2(52.)); return k > 0. ? vec4((fract(atan(p.x,p.y-52.)*.955) < .5 ? vec3(.66,.08,.06) : vec3(.72,.66,.50))*(.45+.7*sqrt(k)),1.) : vec4(0.); }
        if (r2 < .8) {
            float row = floor(p.y/42.), n = 3.-row, x = p.x/42.+n*.5;
            if (row > 2. || x < 0. || x >= n) return vec4(0.);
            vec2 g = abs(vec2(fract(x),fract(p.y/42.))-.5);
            return vec4(max(g.x,g.y) > .36 ? vec3(.62,.50,.32) : vec3[4](vec3(.60,.08,.06),vec3(.07,.20,.50),vec3(.72,.52,.08),vec3(.10,.36,.14))[int(floor(x)+row*2.+r*4.)&3],1.);
        }
        if (abs(p.x) > 48. || p.y > 76.) return vec4(0.);
        return vec4((p.y < 9. || p.y > 67. ? vec3(.70,.54,.14) : stroke(vec2(abs(fract(p.x/32.)-.5)*32.,p.y),vec2(0.,12.),vec2(16.,64.)) < 2.6 ? vec3(.7) : vec3(.55,.06,.05))*(.45+.7*sqrt(1.-p.x*p.x/2304.)),1.);
    }
    if (kind == 14) {                        // sets, all on the same channel
        vec2 f = (p-vec2(0.,140.))/vec2(168.,132.);
        if (max(abs(f.x),abs(f.y)) > 1.) return vec4(0.);
        vec2 g = (p-vec2(0.,154.))/vec2(140.,100.);
        if (max(abs(g.x),abs(g.y)) < 1.) {
            screen *= .30/max(.30,max(screen.r,max(screen.g,screen.b)));
            return vec4(screen*(.35+.65*noise(g*2.3+floor(F.telly[0].rg*9.)))*(1.-.5*dot(g*g,g*g))+.01,2.);
        }
        return vec4(p.y < 34. && fract(p.x/14.) > .4 ? vec3(.02) : vec3(.055)*(1.+.8*step(.95,f.y)),1.);
    }
    if (kind == 15) {                        // on an easel
        vec2 h = vec2(110.+60.*r,90.+50.*r2), f = (p-vec2(0.,70.+h.y))/h;
        float e = max(abs(f.x),abs(f.y));
        if (e < 1.) return vec4(e > .86 ? mix(vec3(.50,.35,.12),vec3(.06),step(.6,r)) : view_(f,id),1.);
        return stroke(vec2(abs(p.x),p.y),vec2(95.,0.),vec2(20.,330.)) < 6. || abs(p.y-66.) < 6. && abs(p.x) < 100. ? vec4(.30,.19,.09,1.) : vec4(0.);
    }
    if (kind == 16) {                        // bolts on end, the cloth hanging from one
        float h = 230.+120.*r2;
        if (abs(p.x) > 48. || p.y > h) return vec4(0.);
        float fold = .5+.6*abs(cos(p.x*.09+r*5.));
        return vec4(ink*1.25*fold*(r2 > .5 ? .7+.5*step(.5,fract((p.x+(r > .5 ? p.y : 0.))/19.)) : 1.),1.);
    }
    if (kind == 17) {                        // a piano and its stool
        vec3 b = r < .65 ? vec3(.03) : vec3(.20,.085,.035);
        if (abs(p.x+40.) < 300. && p.y < 520. && (p.y > 90. || abs(p.x+40.) > 262.)) {
            if (p.y > 268. && p.y < 292. && abs(p.x+40.) < 270.) return vec4(vec3(.70)*step(.13,fract(p.x/11.))*(p.y > 279. && fract(p.x/11.*.5) > .6 ? .06 : 1.),1.);
            return vec4(b*(p.y > 505. ? 2.6 : abs(p.y-250.) < 14. ? 1.9 : 1.+.8*smoothstep(300.,480.,p.y)),1.);
        }
        return vec4(0.);
    }
    if (kind == 18) {                        // a bicycle
        vec2 a = vec2(-215.,146.), b = vec2(215.,146.), c = vec2(-35.,132.), s = vec2(-85.,330.), h = vec2(150.,345.);
        float w = min(abs(length(p-a)-140.),abs(length(p-b)-140.));
        float t = min(min(stroke(p,a,c),stroke(p,a,s)),min(min(stroke(p,c,s),stroke(p,c,h)),min(stroke(p,s,h),stroke(p,h,b))));
        if (t < 6.5) return vec4(mix(ink,vec3(.55,.06,.05),.5)*1.4,1.);
        if (w < 7.) return vec4(vec3(.03),1.);
        if (stroke(p,s,s+vec2(-8.,42.)) < 5. || stroke(p,h,h+vec2(-10.,58.)) < 5.) return vec4(vec3(.5),1.);
        if (stroke(p,s+vec2(-45.,46.),s+vec2(34.,46.)) < 9. || stroke(p,h+vec2(-10.,58.),h+vec2(44.,40.)) < 6.) return vec4(.07,.04,.025,1.);
        vec2 q = length(p-a) < 140. ? p-a : p-b;
        float l = length(q);
        return l < 9. || length(p-c) < 26. && length(p-c) > 20. || l < 138. && abs(sin(atan(q.y,q.x)*7.))*l < 1.6 ? vec4(vec3(.42),1.) : vec4(0.);
    }
    if (kind == 20) {                        // a vase, a chair, candlesticks
        if (r2 < .4) {
            float w = 20.+44.*sin(clamp(p.y/150.,0.,1.)*2.6+.25);
            return p.y < 170. && abs(p.x) < w ? vec4((fract(p.y*.021) > .55 && fract(p.x*.03+.25) > .5 ? vec3(.07,.13,.36) : vec3(.62,.64,.62))*(.45+.75*sqrt(1.-p.x*p.x/(w*w))),1.) : vec4(0.);
        }
        if (r2 < .75) {
            bool on = abs(p.y-190.) < 14. && abs(p.x) < 92. || abs(abs(p.x)-80.) < 9. && p.y < 190. || abs(abs(p.x)-78.) < 8. && p.y < 430. || abs(p.x) < 78. && (abs(p.y-420.) < 16. || abs(p.y-330.) < 9.) || abs(p.x) < 14. && p.y > 200. && p.y < 420.;
            return on ? vec4(abs(p.y-196.) < 10. ? vec3(.36,.08,.07) : vec3(.27,.13,.055),1.) : vec4(0.);
        }
        vec2 c = vec2(abs(p.x)-52.,p.y);
        return c.y < 12. && abs(c.x) < 28. || c.y < 150. && abs(c.x) < 5.+3.*sin(c.y*.16) ? vec4(vec3(.62,.44,.17)*(.7+.5*step(c.x,0.)),1.) : c.y < 215. && abs(c.x) < 6.5 ? vec4(.68,.63,.50,1.) : vec4(0.);
    }
    if (kind == 21) {                        // spectacles on little stands
        float o = min(abs(length(p-vec2(-27.,110.))-21.),abs(length(p-vec2(27.,110.))-21.));
        if (o < 3.6 || abs(p.y-114.) < 2.6 && abs(p.x) < 8.) return vec4(ink*.6,1.);
        if (length(vec2(abs(p.x)-27.,p.y-110.)) < 21. && r > .7) return vec4(vec3(.05),1.);
        return abs(p.x) < 4. && p.y < 104. || abs(p.x) < 40. && p.y < 12. ? vec4(vec3(.62),1.) : vec4(0.);
    }
    if (kind == 22) {                        // cheeses, one cut; bottles of milk
        if (r2 < .55) {
            float row = floor(p.y/50.), w = 74.-14.*row;
            if (row > 1. || abs(p.x) > w) return vec4(0.);
            return vec4((row > .5 && p.x > 10. && p.x < 46. ? vec3(.72,.56,.26) : mix(vec3(.62,.36,.08),vec3(.50,.06,.04),step(.6,r)))*(.5+.6*sqrt(1.-p.x*p.x/(w*w)))*(fract(p.y/50.) < .06 ? .5 : 1.),1.);
        }
        float x = p.x/40.+2.;
        if (x < 0. || x >= 4. || p.y > 112.) return vec4(0.);
        float a = abs(fract(x)-.5), w = p.y < 66. ? .40 : p.y < 90. ? mix(.40,.20,(p.y-66.)/24.) : .20;
        return a < w ? vec4(p.y > 105. ? vec3(.55,.08,.07) : vec3(.72,.71,.67)*(.6+.45*sqrt(1.-a*a/(w*w))),1.) : vec4(0.);
    }
    return vec4(0.);
}
)GLSL" R"GLSL(
// A shop dummy about 780 units tall, x from its middle, y up: head without a face, coat or dress, two legs on a plate.
vec4 dummy(vec2 p, uint id) {
    float a = rnd(id+11u), lean = (rnd(id+13u)-.5)*16.*smoothstep(300.,700.,p.y);
    vec2 q = vec2(p.x-lean,p.y);
    vec3 top = stuff_colour(rnd(id+17u)), low = stuff_colour(rnd(id+19u)), skin = vec3(.55,.47,.39);
    float x = abs(q.x), w = 0.;
    vec3 c = skin;
    vec2 h = (q-vec2(0.,722.))/vec2(43.,56.);
    if (dot(h,h) < 1.) return vec4(skin*(.55+.6*sqrt(1.-dot(h,h))),1.);
    if (q.y > 640. && q.y < 690. && x < 19.) return vec4(skin*.8,1.);
    bool dress = a < .42;
    float hem = dress ? 250.+90.*rnd(id+23u) : 385.-90.*step(.75,a);
    if (q.y <= 645. && q.y > hem) {
        w = q.y > 600. ? mix(96.,34.,(q.y-600.)/45.) : (q.y > 470. ? mix(60.,96.,smoothstep(470.,600.,q.y)) : mix(dress?120.:84.,60.,smoothstep(hem,470.,q.y)));
        c = q.y < 470. && dress && rnd(id+29u) > .6 ? low : top;
        if (x < 3. && a > .6) c *= .5;                                   // a row of buttons
    }
    float arm = mix(118.,92.,smoothstep(360.,610.,q.y));
    if (q.y > 345. && q.y < 615. && abs(x-arm) < 17.) { w = max(w,arm+17.); if (x > arm-17.) return vec4((q.y < 385. ? skin : top)*(.6+.4*cos((x-arm)/17.*1.4)),1.); }
    if (q.y <= hem && q.y > 26. && abs(x-34.) < mix(20.,30.,q.y/hem)) return vec4((dress ? skin : low)*(.55+.45*cos((x-34.)/30.*1.5)),1.);
    if (q.y <= 26. && x < 95.) return vec4(vec3(.16),1.);
    if (w <= 0. || x > w) return vec4(0.);
    return vec4(c*(.45+.65*sqrt(max(1.-x*x/(w*w),0.))),1.);
}
// The light of a television set: what is on, if one is on in there. Homes that watch the same flicker as one.
vec3 telly(uint seed, float lit_) {
    float r = rnd(seed+211u);
    if (r >= F.telly[4].w || (lit_ < .02 && rnd(seed+223u) > .3)) return vec3(0.);
    int c = 0;
    while (c < 4 && r >= F.telly[c].w) ++c;
    return F.telly[c].rgb;
}
// The shops of the main streets as photographs: a room painted from its middle, its back wall half as large as its front, so that
// every place of the box has its place on the picture. Before it a row of goods, cut out.
const int kBehind[26] = int[26](10,4,8,0,15,12,45,1,7,49,51,14,10,5,11,50,4,2,46,3,6,47,44,-1,13,48);
const int kDisplay[26] = int[26](9,4,-1,0,13,-1,37,1,7,41,43,12,9,5,10,42,15,2,38,3,6,39,36,-1,11,40);
bool photographed(int kind) { return F.art.x > 0. && kind >= 0 && kind < 26 && kBehind[kind] >= 0; }
vec3 photo_room(vec2 at, vec2 size, vec3 d, uint seed, int kind, float lit_) {
    const float sill = 178., deep = 2700.;
    vec3 p = vec3(at*size,0.);
    d.z = min(d.z,-.02);
    vec3 inv = 1./d;
    float r1 = rnd(seed+17u), r2 = rnd(seed+31u);
    vec3 t = max(vec3(d.x > 0. ? (size.x-p.x)*inv.x : -p.x*inv.x, d.y > 0. ? (size.y-p.y)*inv.y : -p.y*inv.y, -deep*inv.z),vec3(0.));
    vec3 q = p+d*min(t.x,min(t.y,t.z));
    float in_ = clamp(-q.z/deep,0.,1.);
    vec2 u = .5+(q.xy/size-.5)/(1.+in_);
    // Packages and notices in the photograph have a reading direction.
    vec3 c = texture(tArt,vec3(u.x,1.-u.y,float(kBehind[kind]))).rgb;
    float day = (1.-F.hour.x)*(.10+.75*exp(-in_*2.2));
    vec3 lamp = mix(vec3(1.10,.96,.76),vec3(1.,1.,.97),step(.7,r1))*lit_*mix(1.75,1.42,F.hour.x);
    c = c*(day*vec3(.86,.95,1.05)+lamp);
    float hang = size.y-p.y;
    // The recessed door looks past the display, and so does its side light.
    bool entrance = v_kind == 2u && (v_tex.z < -100. || abs(v_n.z) < .5);
    int show = F.art.y > 0. && !entrance ? kDisplay[kind] : -1;
    float tz = -250.*inv.z;
    vec3 w = p+d*tz;
    if (show >= 0 && w.x > 40. && w.x < size.x-40.) {
        float wide = size.x-80., tall = min(size.y*.56,760.), n = max(1.,floor(wide/(tall*1.9)+.5));
        float x = (w.x-40.)/wide*n, y = (w.y-sill)/(wide/n/1.78);
        vec4 g = textureGrad(tArt,vec3(fract(x),1.-clamp(y,0.,1.),16.+float(show)),
                             vec2(dFdx(w.x),0.)*n/wide,vec2(0.,dFdy(w.y))*n*1.78/wide);
        if (y < 0. || y > 1.) g = vec4(0.);
        if (y < 0. && w.y > 0.) g = vec4(mix(vec3(.16,.095,.05),vec3(.24,.23,.20),step(.6,r2))*(y > -.045 ? 1.1 : .55),1.);      // the board they stand on
        g.a *= smoothstep(0.,54.,min(w.x-40.,size.x-40.-w.x));
        float near = (1.-F.hour.x)*.75;
        c = mix(c,g.rgb*(near*vec3(.90,.97,1.04)+lamp*1.15*(.75+.4*clamp(y,0.,1.))),g.a);
    }
    return c;
}
// And the rooms people live in, over the shops: twelve of them, any of them either way round.
vec3 photo_home(vec2 at, vec2 size, vec3 d, uint seed, float lit_, vec3 tv) {
    const float deep = 1500.;
    vec3 p = vec3(at*size,0.);
    d.z = min(d.z,-.02);
    vec3 inv = 1./d;
    vec2 more = vec2(max(0.,1250.-size.x),max(0.,1150.-size.y))*.5;      // a room is wider than its window
    vec2 whole = size+2.*more;
    p.xy += more;
    vec3 t = max(vec3(d.x > 0. ? (whole.x-p.x)*inv.x : -p.x*inv.x, d.y > 0. ? (whole.y-p.y)*inv.y : -p.y*inv.y, -deep*inv.z),vec3(0.));
    vec3 q = p+d*min(t.x,min(t.y,t.z));
    float in_ = clamp(-q.z/deep,0.,1.), r = rnd(seed+71u);
    vec2 u = .5+(q.xy/whole-.5)/(1.+in_);
    if (rnd(seed+73u) > .5) u.x = 1.-u.x;
    vec3 c = texture(tArt,vec3(u.x,1.-u.y,32.+floor(r*11.99))).rgb;
    float day = (1.-F.hour.x)*(.10+.60*exp(-in_*2.4));
    return c*(day*vec3(.84,.95,1.08)+mix(vec3(1.12,.95,.74),vec3(1.),step(.8,rnd(seed+79u)))*lit_*1.9+tv*1.3);
}
// True-scale photographic shop shelves (25 cm deep boards + recessed back_*.png) and tilted front window bench for bare shops.
vec3 sample_back(int idx, vec2 m_uv, out float ao_s) {
    // 17 backs packed at 512x410 across goods_back_a..d (size[10..11].zw) and goods_misc (size[9].w).
    // idx: 0=sweet,1=tea,2=bread,3=cheeses, 4=meat,5=books,6=clothes,7=hats,
    //      8=crockery,9=haberdashery,10=toys,11=tins, 12=flowers,13=tackle,14=wool,15=tools, 16=bags
    float layer = idx < 4 ? size[10].z : idx < 8 ? size[10].w : idx < 12 ? size[11].z : idx < 16 ? size[11].w : size[9].w;
    vec2 cell = idx == 16 ? vec2(512., 512.) : vec2(float(idx & 1) * 512., float((idx >> 1) & 1) * 410.);
    vec2 px = cell + 4. + clamp(m_uv, 0., 1.) * vec2(504., 402.);
    vec2 uv = vec2(px.x / 1024., px.y / 1024.);
    vec3 col = texture(tColour, vec3(uv.x, uv.y, layer)).rgb;
    ao_s = texture(tShape, vec3(uv.x, uv.y, layer)).w;
    return col;
}
vec3 sample_top(float layer, vec2 cell_xy, vec2 m_uv, out vec4 shp) {
    vec2 px = cell_xy * 256. + 4. + clamp(m_uv, 0., 1.) * 248.;
    vec2 uv = px / 1024.;
    vec3 col = texture(tColour, vec3(uv.x, uv.y, layer)).rgb;
    shp = texture(tShape, vec3(uv.x, uv.y, layer));
    return col;
}
// Raymarch a 25 cm deep timber shelving wall (u along wall, y up, depth_in = 0 at board front edge .. 108.5 at back wall).
vec3 shelf_wall(vec2 p_enter, vec3 d_wall, float wall_w, float wall_h, int back_idx, int back_alt, int rows, float ox, vec3 oak) {
    // d_wall: (.x along wall, .y up, .z into wall > 0)
    const float shelf_d = 108.5;                     // 0.25 m depth in city units (434 units/m)
    const float pic_d = 98.0;                        // photograph recessed ~22.5 cm behind board front edge
    const float y_base = 220., y_top = 914.;         // exact 1.60 m shelf unit (694 units)
    const float bay_w = 868.;                        // exact 2.00 m bay width (true 1:1 scale)
    const float bt = 8.5, st = 11.;                  // board half-thickness, upright half-thickness
    float grain = .90 + .14 * noise(vec2(p_enter.x * .025, p_enter.y * .09));
    if (p_enter.y < y_base) {
        // Panelled timber wainscot plinth below the shelves.
        float pl = step(.06, fract(p_enter.x / 220.));
        return oak * grain * (.58 + .22 * pl) * (.75 + .25 * smoothstep(0., y_base, p_enter.y));
    }
    if (p_enter.y > y_top) {
        // Carved timber cornice crown moulding above the shelves, warm heritage plaster above that.
        if (p_enter.y < y_top + 36.) return oak * grain * (.82 + .26 * smoothstep(y_top, y_top + 28., p_enter.y));
        return vec3(.54, .50, .42) * (.76 + .24 * smoothstep(wall_h, y_top + 36., p_enter.y));
    }
    float pitch = (y_top - y_base) / float(rows);
    float ry = (p_enter.y - y_base) / pitch;
    float fy = fract(ry);
    float bx = (p_enter.x + ox * bay_w) / bay_w;
    float fx = fract(bx);
    // Front edge of horizontal shelf board or vertical upright stile.
    if (fy < bt / pitch || fy > 1. - bt / pitch || p_enter.y < y_base + bt * 1.5 || p_enter.y > y_top - bt * 1.5)
        return oak * grain * 1.06;
    if (fx < st / bay_w || fx > 1. - st / bay_w)
        return oak * grain * .92;
    // Step ray inside the 25 cm deep shelf niche toward the recessed back photograph at depth pic_d.
    float dz = max(d_wall.z, .05);
    float t_pic = pic_d / dz;
    vec2 p_pic = p_enter + d_wall.xy * t_pic;
    float r_enter = floor(ry), r_pic = floor((p_pic.y - y_base) / pitch);
    float b_enter = floor(bx), b_pic = floor((p_pic.x + ox * bay_w) / bay_w);
    // Check intersection with horizontal shelf board top/underside inside the 25 cm recess.
    float t_best = t_pic;
    int hit = 0;                                     // 0=photo, 1=board top/bottom, 2=upright side
    if (r_pic != r_enter && abs(d_wall.y) > 1e-4) {
        float y_plane = y_base + (d_wall.y > 0. ? (r_enter + 1.) * pitch - bt : r_enter * pitch + bt);
        float th = (y_plane - p_enter.y) / d_wall.y;
        if (th > 0. && th < t_best) { t_best = th; hit = 1; }
    }
    if (b_pic != b_enter && abs(d_wall.x) > 1e-4) {
        float x_plane = (d_wall.x > 0. ? (b_enter + 1.) * bay_w - st : b_enter * bay_w + st) - ox * bay_w;
        float tv = (x_plane - p_enter.x) / d_wall.x;
        if (tv > 0. && tv < t_best) { t_best = tv; hit = 2; }
    }
    float depth_f = clamp((t_best * dz) / shelf_d, 0., 1.);
    if (hit == 1) return oak * grain * (d_wall.y < 0. ? .95 : .52) * (1. - .42 * depth_f);
    if (hit == 2) return oak * grain * .72 * (1. - .40 * depth_f);
    // Alternate between main and complementary back across adjacent 2.0 m bays so no picture repeats side-by-side.
    int use_back = (int(abs(floor(b_pic))) & 1) == 0 ? back_idx : back_alt;
    vec2 m_uv = vec2(fract((p_pic.x + ox * bay_w) / bay_w), 1. - clamp((p_pic.y - y_base) / (y_top - y_base), 0., 1.));
    float ao_s = 1.;
    vec3 col = sample_back(use_back, m_uv, ao_s);
    float f_bay = fract((p_pic.y - y_base) / pitch);
    float under_ao = smoothstep(1.0, .68, f_bay) * .42 + .58;
    float side_ao = smoothstep(0., .09, min(m_uv.x, 1. - m_uv.x)) * .26 + .74;
    return col * ao_s * under_ao * side_ao;
}
)GLSL" R"GLSL(
vec3 shelf_shop(vec2 at, vec2 sz, vec3 d, uint seed, uint signId, int kind, float lit_) {
    // Pick back wall, side wall, and 3 distinct front-bench photographic trays per shop trade.
    int b_main = 11, b_side = 1, rows_m = 4, rows_s = 4;
    float l0 = size[9].z, l1 = size[9].z, l2 = size[8].z;
    vec2 c0 = vec2(2., 0.), c1 = vec2(0., 1.), c2 = vec2(0., 0.);
    if (signId == 51u) {                             // Nightingale Knits
        b_main = 14; rows_m = 4; b_side = 9; rows_s = 5;
        l0 = size[8].w; c0 = vec2(3., 3.);           // jumpers_folded
        l1 = size[9].w; c1 = vec2(1., 0.);           // towels_folded
        l2 = size[9].w; c2 = vec2(0., 0.);           // socks_pairs
    } else if (signId == 37u) {                      // Bakhshi Textiles
        b_main = 9; rows_m = 5; b_side = 6; rows_s = 2;
        l0 = size[9].w; c0 = vec2(2., 0.);           // fabric_rolls
        l1 = size[8].w; c1 = vec2(1., 3.);           // buttons_ribbon
        l2 = size[9].w; c2 = vec2(1., 0.);           // towels_folded
    } else if (kind == 23) {                         // Quayside Chandlery / Pike & Perch / Tide Tables
        b_main = 13; rows_m = 4; b_side = 15; rows_s = 4;
        l0 = size[8].w; c0 = vec2(0., 3.);           // tools_second_hand
        l1 = size[9].w; c1 = vec2(0., 3.);           // batteries_torches
        l2 = size[9].w; c2 = vec2(1., 1.);           // radios and clocks
    } else if (signId == 53u) {                      // Northfield Stores
        b_main = 11; rows_m = 4; b_side = 1; rows_s = 4;
        l0 = size[9].z; c0 = vec2(2., 0.);           // bread_loaves
        l1 = size[9].z; c1 = vec2(0., 1.);           // cheese_wedges
        l2 = size[8].z; c2 = vec2(0., 0.);           // apples_red
    } else if (kind == 1 || kind == 16) {
        b_main = 6; rows_m = 2; b_side = 7; rows_s = 5;
        l0 = size[8].w; c0 = vec2(3., 3.); l1 = size[9].w; c1 = vec2(2., 0.); l2 = size[9].w; c2 = vec2(3., 1.);
    } else if (kind == 3 || kind == 19) {
        b_main = 5; rows_m = 6; b_side = 16; rows_s = 3;
        l0 = size[8].w; c0 = vec2(0., 0.); l1 = size[8].w; c1 = vec2(1., 0.); l2 = size[8].w; c2 = vec2(2., 2.);
    } else if (kind == 10 || kind == 18) {
        b_main = 15; rows_m = 4; b_side = 8; rows_s = 5;
        l0 = size[8].w; c0 = vec2(0., 3.); l1 = size[9].z; c1 = vec2(2., 3.); l2 = size[9].w; c2 = vec2(0., 3.);
    } else if (kind == 13) {
        b_main = 10; rows_m = 4; b_side = 0; rows_s = 4;
        l0 = size[9].z; c0 = vec2(3., 3.); l1 = size[9].z; c1 = vec2(3., 1.); l2 = size[9].z; c2 = vec2(0., 3.);
    } else if (kind == 24) {
        b_main = 12; rows_m = 3; b_side = 7; rows_s = 5;
        l0 = size[9].z; c0 = vec2(1., 2.); l1 = size[9].z; c1 = vec2(2., 2.); l2 = size[9].z; c2 = vec2(3., 2.);
    } else if (kind == 7) {
        b_main = 2; rows_m = 4; b_side = 1; rows_s = 4;
        l0 = size[9].z; c0 = vec2(2., 0.); l1 = size[9].z; c1 = vec2(3., 0.); l2 = size[9].z; c2 = vec2(0., 2.);
    } else if (kind == 6) {
        b_main = 4; rows_m = 3; b_side = 3; rows_s = 4;
        l0 = size[9].z; c0 = vec2(1., 1.); l1 = size[9].z; c1 = vec2(2., 1.); l2 = size[9].z; c2 = vec2(0., 1.);
    } else if (kind == 22) {
        b_main = 3; rows_m = 4; b_side = 2; rows_s = 4;
        l0 = size[9].z; c0 = vec2(0., 1.); l1 = size[9].z; c1 = vec2(1., 0.); l2 = size[9].z; c2 = vec2(2., 0.);
    } else if (kind == 11) {
        b_main = 16; rows_m = 3; b_side = 7; rows_s = 5;
        l0 = size[9].w; c0 = vec2(3., 0.); l1 = size[9].w; c1 = vec2(0., 1.); l2 = size[9].w; c2 = vec2(0., 2.);
    } else {
        b_main = 8; rows_m = 5; b_side = 11; rows_s = 4;
        l0 = size[9].z; c0 = vec2(1., 3.); l1 = size[9].w; c1 = vec2(2., 1.); l2 = size[9].w; c2 = vec2(1., 1.);
    }
    const float deep = 1520., sill = 178.;
    vec3 p = vec3(at * sz, 0.);
    d.z = min(d.z, -.02);
    vec3 inv = 1. / d;
    float r1 = rnd(seed + 17u), ox = rnd(seed + 41u) * .28;
    vec3 oak = mix(vec3(.24, .15, .085), vec3(.19, .12, .068), step(.5, r1));
    // Trace to the front face of the 25 cm deep shelving units (walls at x=0, x=sz.x, z=-deep; shelves recess 25 cm deeper).
    vec3 t = max(vec3(d.x > 0. ? (sz.x - p.x) * inv.x : -p.x * inv.x,
                      d.y > 0. ? (sz.y * .96 - p.y) * inv.y : -(p.y - sz.y * .04) * inv.y,
                      (-deep - p.z) * inv.z), vec3(0.));
    float k = min(t.x, min(t.y, t.z));
    vec3 q = p + d * k, c = vec3(.5);
    bool hit_front = false;
    // Front window sill & tilted wooden display bench (z = -140..-540, y = sill..sill+210) with true-scale photographic trays.
    bool entrance = v_kind == 2u && (v_tex.z < -100. || abs(v_n.z) < .5);
    if (!entrance) {
        // Subtle leaning cork-handled fishing rods on the right edge for tackle/chandlery shops (tested in front of bench!).
        if (kind == 23) {
            float tr = (-185. - p.z) * inv.z;
            vec3 wr = p + d * tr;
            if (tr > 0. && tr < k && wr.x > sz.x - 270. && wr.x < sz.x - 75. && wr.y > sill + 16.) {
                float cell_ = (wr.x - (sz.x - 270.)) / 65.;
                vec4 m = ware(vec2((fract(cell_) - .5) * 65., wr.y - (sill + 16.)), 23, uint(cell_) * 97u + seed, vec3(0.));
                if (m.a > .5) { c = m.rgb; q = wr; k = tr; hit_front = true; }
            }
        }
        // Plane of tilted display board: y = sill + 12 + (-z - 140) * 0.44 for z in [-540, -140].
        float denom = d.y + 0.44 * d.z;
        if (!hit_front && abs(denom) > 1e-4) {
            float tb = (sill + 12. - 140. * 0.44 - p.y - 0.44 * p.z) / denom;
            vec3 wb = p + d * tb;
            if (tb > 0. && tb < k && wb.z <= -140. && wb.z >= -540. && wb.x > 40. && wb.x < sz.x - 40.) {
                float u_span = sz.x - 80.;
                float bx = (wb.x - 40.) / u_span * 3.;
                int slot = clamp(int(floor(bx)), 0, 2);
                float fx = fract(bx), fz = (-wb.z - 140.) / 400.;
                if (fx < .05 || fx > .95 || fz < .06 || fz > .94) c = oak * (1.02 + .18 * step(.5, fz));
                else {
                    float lay = slot == 0 ? l0 : slot == 1 ? l1 : l2;
                    vec2 cid = slot == 0 ? c0 : slot == 1 ? c1 : c2;
                    float inner_x = (fx - .05) / .90, inner_z = (fz - .06) / .88;
                    float bay_m = min(1., (u_span / 3. * .90) / 434.);
                    float len_m = min(1., (437. * .88) / 434.);
                    vec2 m_uv = vec2(clamp(inner_x * bay_m + ox * (1. - bay_m), 0., 1.), clamp(inner_z * len_m, 0., 1.));
                    vec4 shp;
                    vec3 col = sample_top(lay, cid, m_uv, shp);
                    // Tactile relief lighting from tShape normal map + recessed tray-rim edge AO.
                    vec2 gn = shp.xy * 2. - 1.;
                    vec3 n_surf = normalize(vec3(gn.x, gn.y, sqrt(max(.15, 1. - dot(gn, gn)))));
                    float ndl = .74 + .40 * clamp(dot(n_surf, normalize(vec3(.22, .52, .82))), 0., 1.);
                    float rim_ao = smoothstep(0., .08, min(min(inner_x, 1. - inner_x), min(inner_z, 1. - inner_z))) * .22 + .78;
                    c = col * shp.w * ndl * rim_ao * (.90 + .14 * inner_z);
                }
                q = wb; k = tb; hit_front = true;
            }
        }
        // Oak front apron below the display bench.
        float tf = (-140. - p.z) * inv.z;
        vec3 wf = p + d * tf;
        if (tf > 0. && tf < k && wf.y <= sill + 16. && wf.y >= 0. && wf.x > 40. && wf.x < sz.x - 40.) {
            c = oak * (wf.y > sill - 12. ? 1.15 : .68);
            q = wf; k = tf; hit_front = true;
        }
    }
    if (!hit_front) {
        if (k == t.y) {
            c = d.y > 0. ? vec3(.50, .46, .40) : vec3(.21, .14, .09) * (.85 + .22 * step(.5, fract(q.x / 220. + floor(q.z / 220.) * .5)));
        } else if (k == t.z) {
            c = shelf_wall(vec2(q.x, q.y), vec3(d.x, d.y, -d.z), sz.x, sz.y, b_main, b_side, rows_m, ox, oak);
        } else {
            float sgn = d.x > 0. ? 1. : -1.;
            c = shelf_wall(vec2(-q.z, q.y), vec3(-d.z, d.y, d.x * sgn), deep, sz.y, b_side, b_main, rows_s, ox + .27, oak);
        }
        vec2 e = min(q.xy / sz, 1. - q.xy / sz);
        c *= .68 + .32 * smoothstep(0., .12, min(min(e.x, e.y), 1. + q.z / deep));
    }
    float fall = exp(q.z / 2100.);
    float day = (1. - F.hour.x) * (.14 + .52 * fall);
    vec3 warm = mix(vec3(1.06, .92, .72), vec3(.98, 1., .96), step(.6, r1));
    float spots = .78 + .38 * pow(abs(sin(q.x / sz.x * 9.42 + r1 * 3.)), 4.) * smoothstep(.1, .9, q.y / sz.y);
    c = c * (day * vec3(.88, .95, 1.04) + warm * lit_ * 1.28 * (.65 + .45 * smoothstep(0., 1., q.y / sz.y)) * spots);
    if (k == t.y && d.y > 0. && !hit_front) {
        vec2 g = vec2(fract(q.x / sz.x * 3.) - .5, (fract(-q.z / deep * 3.) - .5) * 1.6);
        c += warm * lit_ * 1.3 * exp(-26. * dot(g, g));
    }
    return c;
}
)GLSL" R"GLSL(
bool has_shelf_art() { return size[10].z >= 0.; }
vec3 room(vec2 at, vec2 size, vec3 d, uint seed, bool shop, int kind, float lit_, vec3 tv, out float cloth) {
    float deep = shop ? 2900. : 1300.;
    vec3 p = vec3(at*size,0.);
    d.z = min(d.z,-.02);
    vec3 inv = 1./d;
    float r0=rnd(seed), r1=rnd(seed+17u), r2=rnd(seed+31u), r3=rnd(seed+47u);
    vec3 warm = shop ? mix(vec3(1.,.86,.62),vec3(.92,1.,.95),step(.6,r1)) : mix(vec3(1.,.70,.36),vec3(.86,.93,1.),step(.86,r2));
    vec3 t = vec3(d.x>0.?(size.x-p.x)*inv.x:-p.x*inv.x, d.y>0.?(size.y*.96-p.y)*inv.y:-(p.y-size.y*.04)*inv.y, -(deep+p.z)*inv.z);
    t = max(t,vec3(0.));
    float k = min(t.x,min(t.y,t.z));
    vec3 q = p+d*k, c, own = vec3(0.);
    bool front = false;
    const float sill = 178.;                 // the floor of the window
    // The office photograph is a travel agency. Use the fitted shelves,
    // cards or counters for other trades without a matching photograph.
    uint signId = hash(seed)%64u;
    bool lobby = kind == 26;
    if (lobby) kind = 4;
    bool photo = shop && !lobby && photographed(kind) && (kind != 4 || signId == 7u) &&
                 signId != 53u && signId != 51u && signId != 37u &&
                 signId != 6u && signId != 12u && signId != 26u;
    if (photo && kind != 5) { cloth = 0.; return photo_room(at,size,d,seed,kind,lit_); }
    bool bare_retail = shop && !lobby && !photo && kind != 2 && kind != 5 && (kind != 4 || signId == 53u || signId == 51u || signId == 37u);
    if (bare_retail && F.count.w != 0u && has_shelf_art()) { cloth = 0.; return shelf_shop(at,size,d,seed,signId,kind,lit_); }
    if (shop) {
        // The display stands just behind the glass, a table or two further in.
        float tz = -(330.+p.z)*inv.z;
        vec3 w = p+d*tz;
        bool display = !lobby && kind != 2 && kind != 5 && (kind != 4 || signId == 49u);
        if (display && !(v_kind == 2u && (v_tex.z < -100. || abs(v_n.z) < .5)) &&
            tz > 0. && tz < k && w.x > 60. && w.x < size.x-60.) {
            float times = kind == 1 || kind == 4 || kind > 13 && kind < 19 || kind == 20 ? 1. : 1.75;      // small things stand in heaps
            float pitch = (size.x-120.)/max(1.,floor((size.x-120.)/(apart(kind)*times*.88))), cell_ = (w.x-60.)/pitch;
            uint id = uint(cell_)*271u+seed;
            vec2 foot = vec2((fract(cell_)-.5)*pitch,w.y-sill);
            vec4 m = kind == 1 ? dummy(foot,id) : ware(foot/times,kind,id,max(F.telly[0].rgb,vec3(.10,.15,.20)));
            bool hit = m.a > .5 && rnd(id/3u) > (kind == 1 ? .28 : kind == 17 || kind == 18 ? 0. : .10);
            c = m.rgb;
            if (hit && m.a > 1.) own = c*(m.a-1.);
            if (w.y > sill-32. && w.y <= sill && kind != 4) { hit = true; c = vec3(.30,.21,.13); own = vec3(0.); }
            if (hit) { q = w; front = true; }
        }
    }
    float fall = exp(q.z/(shop?2400.:900.));
    vec3 paper = mix(vec3(.62,.55,.42),mix(vec3(.38,.46,.44),vec3(.58,.40,.34),r1),r0)*(.65+.5*r2);
    if (!front) {
        if (k == t.y) c = d.y>0. ? vec3(.66,.64,.60) : (shop ? mix(vec3(.26,.24,.21),vec3(.19,.12,.075),step(.4,r2))*(.82+.3*step(.5,fract(q.x/300.+floor(q.z/300.)*.5)))
                                                       : mix(vec3(.23,.14,.08),vec3(.30,.27,.24),step(.5,r3))*(.8+.3*step(.5,fract(q.x/140.))));
        else {
            bool back = k == t.z;
            vec2 w = back ? vec2(q.x/size.x,q.y/size.y) : vec2(-q.z/deep,q.y/size.y);
            if (shop) c = trade(w,back?size.x:deep,size.y,seed+(back?0u:(d.x>0.?5u:9u)),kind,back);
            else {
                c = paper;
                vec2 f = (w-vec2(.3+.4*r2,.58))/vec2(.10+.08*r3,.10);
                if (max(abs(f.x),abs(f.y)) < 1.) c = mix(vec3(.12,.08,.05),stuff_colour(r3)*1.3,step(max(abs(f.x),abs(f.y)),.82));
                if (w.y < .12) c *= .6;
                if (w.x > .62+.2*r1 && w.x < .8+.2*r1 && w.y < .52+.2*r3) c = vec3(.19,.12,.07)*(1.+.4*step(.1,fract(w.y*9.)));
            }
        }
        // Corners are darker than walls.
        vec2 e = min(q.xy/size,1.-q.xy/size);
        c *= .55+.45*smoothstep(0.,.16,min(min(e.x,e.y),1.+q.z/deep));
    }
    // Daylight reaches in a little way; a lamp reaches everywhere.
    float day = (1.-F.hour.x)*(.05+.34*fall);
    float spots = shop ? .62+.55*pow(abs(sin(q.x/size.x*9.42+r1*3.)),4.)*smoothstep(.1,.9,q.y/size.y) : 1.;
    vec3 lampc = warm*lit_*(shop?1.05:.95)*(.5+.6*smoothstep(0.,1.,q.y/size.y))*spots;
    c = c*(day*vec3(.85,.94,1.05)+lampc)+own;
    if (dot(tv,vec3(1.)) > 0.) {                                   // the set stands low in a corner and lights the rest
        vec3 t0 = vec3(size.x*(r1 < .5 ? .16 : .84),size.y*.24,-deep*.72), e = q-t0;
        c = c+(paper*.6+.12)*tv*(1.5/(1.+dot(e,e)/(620.*620.))+.16);
        vec2 b = abs(q.xy-t0.xy)/vec2(size.x*.115,size.y*.085);
        if (k == t.z && !front && max(b.x,b.y) < 1.) c = tv*2.6+.02;
    }
    if (k == t.y && d.y > 0. && !front) {
        vec2 g = shop ? vec2(fract(q.x/size.x*3.)-.5,(fract(-q.z/deep*3.)-.5)*1.6) : vec2(q.x/size.x-.5,(-q.z/deep)-.45);
        c += warm*lit_*(shop?1.3:2.5)*exp(-(shop?26.:90.)*dot(g,g));
    }
    if (photo) c = photo_room(at,size,d,seed,kind,lit_);
    else if (!shop && F.art.w > 0.) c = photo_home(at,size,d,seed,lit_,tv);
    // Curtains, blinds and nets hang just inside.
    cloth = 0.;
    if (shop && (kind == 2 || kind == 5) && p.y > sill && p.y < size.y*.46) {      // a half curtain on its rail; a public house has etched glass
        float up = (p.y-sill)/(size.y*.46-sill);
        vec3 through = (1.-F.hour.x)*vec3(.30,.31,.31)+warm*lit_*.55;
        if (kind == 2) {
            vec2 g = fract(vec2(p.x+4.*sin(p.y*.02),p.y)/16.)-.5;
            c = up > .975 ? vec3(.40,.30,.12)*(through+.1) : mix(c,vec3(.72,.70,.64)*through*(.72+.28*sin(p.x*.075+2.*r1)),dot(g,g) < .05 ? .55 : .93);
        } else {
            vec2 g = abs(at-vec2(.5,(sill/size.y+.46)*.5))/vec2(.5,.23-.5*sill/size.y), k2 = abs(fract(vec2(p.x+p.y,p.x-p.y)/104.)-.5);
            float clear_ = max(step(.93,max(g.x,g.y))*step(max(g.x,g.y),.96),step(min(k2.x,k2.y),.035)*step(max(g.x,g.y),.86));
            c = mix(vec3(.40,.39,.33)*through*(.8+.2*up)*(.9+.2*noise(p.xy*.006)),c,.22+.5*clear_);
        }
    }
    if (!shop) {
        float draw = r1<.18 ? .5 : (r1<.55 ? .10+.16*r3 : 0.);
        float x = abs(at.x-.5)*2.;
        if (draw > 0. && x > (1.-draw*2.)*.62) cloth = 1.;
        if (r2 > .72 && at.y > .85-.45*r3) cloth = 2.;
        if (r2 < .16) cloth = 3.;
        vec3 weave = cloth > 1.5 ? vec3(.78,.75,.68) : mix(vec3(.50,.16,.13),mix(vec3(.20,.28,.40),vec3(.66,.58,.40),r3),r0);
        float fold = cloth > 1.5 ? 1. : .78+.22*sin(at.x*size.x*.055);
        vec3 lit2 = weave*fold*((1.-F.hour.x)*.42+warm*lit_*.62+tv*.75);
        if (cloth > 2.5) c = mix(c,lit2*1.2,.55); else if (cloth > .5) c = lit2;
    }
    return c;
}
)GLSL" R"GLSL(
float at_home(uint seed, bool shop, int kind, vec3 wp) {
    float r = rnd(seed+101u), h = F.hour.w < 12. ? F.hour.w+24. : F.hour.w;
    if (shop) {
        float close_h = kind == 5 ? 23.25 : kind == 2 ? 21.8+1.0*r : (kind == 19 || kind == 14) ? 21.25 : 17.8+1.2*r;
        float open_h = (kind == 7 || kind == 0 || kind == 2) ? 30.5+1.0*r : 32.0+.8*r;
        float trading = (1.-smoothstep(close_h-.15,close_h+.25,h)) + smoothstep(open_h-.2,open_h+.2,h);
        trading = clamp(trading,0.,1.);
        float display = step(.52,rnd(seed+17u))*(1.-smoothstep(22.2,23.0,h))*smoothstep(17.2,18.2,h)*.18;
        float night_sec = mix(.03,.08,rnd(seed+23u));
        float level = max(trading,max(display,night_sec));
        return mix(.42,1.,display_light())*(rnd(seed+7u) < .1 ? .25 : 1.)*mix(1.,level,smoothstep(.10,.45,display_light()));
    }
    float lamps = house_light();
    float on = smoothstep(.25+.7*r,.35+.7*r,max(lamps,.62*F.bank.w*(1.-F.disc.w)))*step(.52,rnd(seed+5u));
    if (wp.z > 425.*S && wp.y > 1400.) on *= .42;            // North Works industrial upper floors quieter at night
    float bed = 21.4+3.8*rnd(seed+9u);
    float ev = on*(1.-smoothstep(bed,bed+.35,h));
    // Late-night stair lights and night owls (~4% at 01:00..05:00) plus early winter risers (05:15..08:30).
    float owl = step(.958,rnd(seed+13u))*max(lamps,.4*F.bank.w*(1.-F.disc.w))*(.42+.35*rnd(seed+29u));
    float wake = 29.25+2.2*rnd(seed+19u);
    float early = step(.68,rnd(seed+31u))*smoothstep(wake,wake+.3,h)*lamps;
    return max(ev,max(owl,early));
}
)GLSL" R"GLSL(
// The fascia and the contents use the same sign slot (textures.SIGNS).
// Page numbers are streetart.FRONT and streetart.EXTRA. The first three
// homes have matching daylight plates, as do the open-plan offices.
const int shopPage[64] = int[64](
     0, 1, 2, 3, 4, 5, 6, 7,     8, 8, 9,10, 6,11,119,12,
    13,14,17,15,11,16,117,8,    18,19,20,21,22,23,24, 1,
    19, 2,26, 8,27,28,25,10,    17,116,30,8,27, 8,43,121,
    38,32, 8,28,33,34, 6,19,    39,10,37,11,119,8,35,36);

// Height of the front row of goods, measured from the bottom of the
// plate. Only split where there is a real break (counter, shelf, etc.).
const float counter[48] = float[48](
    .18,0.,.44,.52,.49,.24,0.,.29, 0.,.25,.32,.25,0.,.30,.34,.19,
    .22,0.,0.,.47,.28,0.,0.,0.,   .18,.19,.31,0.,.21,.45,0.,.17,
    0.,0.,.29,0.,0.,.20,0.,0.,    0.,0.,0.,.26,.19,0.,0.,0.);

)GLSL" CITY_GOODS3 R"GLSL(
vec3 behindPane(vec2 at, vec2 size, vec3 d, uint seed, bool shop, int kind, bool office, float lit_, vec3 tv) {
    uint name = hash(seed)%64u;
    float a = rnd(seed+17u), b = rnd(seed+31u), c = rnd(seed+47u);
    int page = 48+int(rnd(seed+71u)*11.99);
    if (shop) page = shopPage[name];
    if (shop && v_kind == 1u) page = int(38.+a*4.);
    if (office || kind == 26) page = 38+int(a*4.99);
    if (page == 40 || page == 41) page = F.hour.x < .48 ? 41 : 40;
    if (!shop && !office) {
        if (page <= 50 && lit_ < .2) page += 62;
        if (page == 56 && c < .5) page = 113;
        if (page == 59 && b < .24) page = 114;
        if (page == 55 && F.year.w > 342. && c < .6) page = 115;
    }
    bool pub = shop && kind == 5;
    bool late = pub || page == 6 || page == 20;
    float hour = F.hour.w;
    bool shut = shop && (hour < (pub ? 11. : 7.+2.*c) || hour > (late ? 23. : 17.+2.*a));

    // Intersect the ray with a recessed display. Beyond the edges it
    // meets the two returns, the floor or the ceiling of the box first.
    float depth = 270.+375.*a;
    vec2 ray = d.xy/max(.03,-d.z);
    vec2 span = shop ? vec2(1302.,868.) : vec2(1302.,1042.);
    span *= max(1.,shop ? max(size.x/1750.,size.y/1760.) : size.y/1536.);
    vec2 p = (at-vec2(.5,shop ? .437 : .531))*size;
    span.x = max(span.x, size.x*.99);
    // Different bay widths and display offsets, even on the same trade.
    if (shop && !office) {
        span *= .98+.12*c;
        p.x += (b-.5)*.093*span.x;
    }
    vec2 halfBox = max(span*.55,abs(p)+24.);
    vec2 stop = (halfBox-sign(ray)*p)/max(abs(ray),vec2(.001));
    float hit = min(depth,min(stop.x,stop.y));
    vec2 uv = .5+(p+ray*hit)/(span*1.12);
    float lip = shop && page < 48 ? counter[page] : 0.;
    vec2 front = .5+(p+ray*min(hit,149.))/(span*1.12);
    // Looking down across the lip exposes the return of the counter.
    bool reveal = lip > 0. && front.y >= lip && uv.y < lip;
    if (lip > 0. && front.y < lip) uv = front;
    vec2 tc = vec2(uv.x,1.-uv.y);
    vec3 roomColour = texture(tArt,vec3(clamp(tc,.004,.996),page),-.38).rgb;
    if (reveal) roomColour = vec3(.11,.074,.045)*(.7+.3*step(.012,front.y-lip));
    if (hit < depth) {
        // Turned timber lining. Sample it in depth instead of smearing
        // the last column of the shop picture across the return.
        vec2 face = vec2(hit,stop.x < stop.y ? p.y+ray.y*hit : p.x+ray.x*hit);
        float bevel = smoothstep(.011,.052,abs(fract(face.x/109.)-.5));
        float grain = noise(face*vec2(.063,.006));
        vec3 lining = vec3(.12,.094,.065)*(.55+.4*b)*(.42+.45*bevel+.31*grain);
        roomColour = mix(lining,roomColour,smoothstep(.957,1.,hit/depth));
    }
    if (shop && !(v_kind == 2u && (v_tex.z < -100. || abs(v_n.x) > .8))) {
        // The original stock has separate transparent displays. Set them
        // ahead of the room, on a 3 m wide shelf just behind the pane.
        int tray = page == 116 ? 118 : page == 119 ? 120 : page == 121 ? 122 :
                   page == 4 ? 123 : page == 10 ? 31 : page == 0 ? 45 :
                   page == 24 ? 46 : page == 13 ? 47 : page == 19 ? 29 : page == 11 ? 44 : -1;
        if (tray >= 0) {
            vec2 spot = (p+ray*(106.+42.*c))/(vec2(1390.,782.)*(.82+.28*b))+vec2(.44+.12*c,.68);
            if (all(greaterThan(spot,vec2(0.))) && all(lessThan(spot,vec2(1.)))) {
                vec4 goods = texture(tArt,vec3(spot.x,1.-spot.y,tray));
                roomColour = mix(roomColour,goods.rgb,goods.a);
            }
        }
    }
    if (!shop && !office) {
        vec2 pot = p+ray*35.-vec2((a-.5)*280.,-.245*size.y);
        if (c < .36 && abs(pot.x) < 85. && pot.y > 0.) {
            if (pot.y < 68. && abs(pot.x)<33.+pot.y*.2) roomColour = vec3(.34,.106,.037)*(.87-.005*pot.x);
            if (length((pot-vec2(0.,106.))*vec2(.91,1.)) < 42.+26.*sin(.16*pot.x+.12*pot.y))
                roomColour = vec3(.042,.18,.043)*(.65+pot.y*.003);
        }
    }
#ifdef WINDOWS
    if (shop && v_kind == 2u && abs(v_n.x) < .2 && v_tex.z > -100. && dot(v_rel,v_rel) < 4350.*4350.) {
        roomColour = mix(goods_sill(seed,at,size,ray,roomColour),roomColour,smoothstep(3000.,4350.,length(v_rel)));
    }
#endif
    return harbour_window_look(seed,shop,office,shut,late,lit_,tv,at,size,p,ray,roomColour);
}
)GLSL" CITY_SHOPS2_SURFACE CITY_BIG2_GLASS R"GLSL(
void glass(vec2 at, vec2 size, vec3 rel, uint seed, bool shop, int kind, vec3 tint, inout Surf s) {
    vec3 v = normalize(rel);
    vec3 d = to_local(v);
    vec3 pane = v_kind == 2u ? normalize(v_n) : vec3(0.,0.,1.);
    if (abs(pane.x) > .02) {
        d = vec3(dot(d,vec3(pane.z,0.,-pane.x)),d.y,dot(d,pane));
        if (!shop) size.x *= .38;
    }
    bool office = tint.x < 0.;
    bool big2_g = (!shop && office) || (shop && kind == 26);
    vec3 n = vec3(0.,0.,1.), inside = vec3(0.), mirror = vec3(0.);
    float f = 0.;
    if (!big2_g || !big2_office_glass(at,size,rel,v,d,pane,seed,shop,kind,tint,n,inside,mirror,f,tint)) {
        float lit_ = at_home(seed,shop,kind,F.cam.xyz+rel);
        float cloth;
        vec3 tv = shop ? vec3(0.) : telly(seed,lit_);
        if (dot(tv,vec3(1.)) > 0.) lit_ *= 1.-F.ship.y;
        bool fitted = textureSize(tArt,0).z >= 124;
        inside = fitted ? behindPane(at,size,d,seed,shop,kind,office,lit_,tv) :
                          room(clamp(at,0.,1.),size,d,seed,shop,kind,lit_,tv,cloth);
        // Old glass is never flat: neighbouring panes catch different bits of sky.
        vec2 wob = vec2(rnd(seed+uint(at.x*7.)*13u+uint(at.y*5.)*29u),rnd(seed+uint(at.x*7.)*31u+uint(at.y*5.)*7u))-.5;
        n = normalize(to_world(pane+vec3(wob*.035,0.)));
        vec3 r = reflect(v,n);
        f = .045+.955*pow(1.-clamp(dot(-v,n),0.,1.),5.);
        f = shop ? f*.8 : min(1.,f*1.25+.05);
        if (fitted) {
            f = min(.64,f+(office ? .14 : .028));
            if (office) tint = clamp(-tint*1.5+.46,.64,1.);
        } else if (office) {
            float strip_ = step(.80,at.y)*step(.12,fract(at.x*2.+.06));
            float blind = step(1.-.75*rnd(seed+61u)*step(.55,rnd(seed+67u)),at.y);
            inside = mix(vec3(.030,.036,.040),vec3(.20,.21,.20),blind)*(1.-F.hour.x);
            inside += lit_*vec3(.92,.96,.86)*(.10+.24*at.y+.75*strip_)*(1.-.6*blind);
            f = min(1.,f*1.5+.24);
            tint = -tint*2.2+.35;
        }
        vec3 street = mix(vec3(.10,.095,.09),vec3(.012,.012,.015),F.hour.x);
        float roofline = .16+.14*noise(vec2(atan(r.x,r.z)*9.,3.))+.18*(1.-openness(F.cam.xyz+rel+n*2000.));
        mirror = mix(street,heavens(r),smoothstep(roofline-.05,roofline+.05,r.y));
        if (F.field.w > 0. && !abroad(F.cam.xyz+rel) && length(rel) < 60000.) mirror = mirrored(F.cam.xyz+rel,n,r);
        if (shop && kind != 26) shops2_glass(at,size,rel,v,d,n,seed,kind,tint,lit_,inside,mirror,f);
    }
    s.emit = inside*tint*(1.-f)+mirror*f*(office ? tint : vec3(1.));
    for(int i=0;i<8 && F.panes[i].w>0.;++i) { // GUNS: star first, then a ragged opening on the painted room
        vec3 q=F.cam.xyz+rel-F.panes[i].xyz;
        float r=length(q);
        if(r>255.) continue;
        float a=atan(q.y,dot(q.xz,v_axis.xy));
        float edge=sin(13.*a+sin(5.*a)+r*.021);
        float hole=(1.-smoothstep(.11,.36,F.panes[i].w))*(86.+29.*edge+18.*sin(a*35.));
        float lines=smoothstep(.94,1.,edge)*(1.-smoothstep(100.,250.,r));
        if(r<hole) { s.emit=inside*.45; f=0.; }
        else s.emit+=vec3(.57,.78,.89)*(.65*lines+1.-smoothstep(0.,5.,abs(r-hole)));
    }
    s.c = vec3(0.);
    s.n = n; s.rough = .06; s.metal = 0.; s.mirror = f;
}

// ---- paint on the road. x: blocks from the middle, y: what kind of road, negative when it runs east.
void marks(vec2 uv, vec3 tex, float wide, inout Surf s) {
    int kind = int(floor(abs(uv.y)+.5));
    if (kind == 0) return;
    float run = (uv.y < 0. ? tex.x : tex.z)/S, x = uv.x, a = abs(x);
    float px = max(fwidth(x),.0005), k = 0., yellow = 0.;
    #define LINE(c,w) (1.-smoothstep(w-px,w+px,abs(c)))
    float half_ = kind==1 ? 2. : (kind==2 ? 3. : (kind==3 ? 4. : wide));
    if (kind <= 3) {
        yellow = max(LINE(a-(half_-.13),.017),LINE(a-(half_-.21),.017));
        if (kind == 1) k = LINE(x,.022)*step(fract(run/2.6),.55);
        if (kind == 2) k = max(LINE(a-.05,.02),LINE(a-1.5,.02)*step(fract(run/3.8),.45));
        if (kind == 3) k = max(LINE(a-.10,.024),max(LINE(a-1.38,.02),LINE(a-2.66,.02))*step(fract(run/3.8),.45));
    } else if (kind == 5) {
        float q = fract(run/2.)*2.;
        k = step(fract((x+20.)*1.25),.5)*step(.18,q)*step(q,1.82);
    } else {
        float q = fract(run);
        bool mine = kind==6 ? x*(uv.y<0.?-1.:1.) < 0. : x*(uv.y<0.?-1.:1.) > 0.;
        if (mine) k = LINE(kind==6 ? q-.2 : q-.8,.07);
    }
    float worn = .55+.45*smoothstep(.28,.62,noise(tex.xz*.011)+.25*noise(tex.xz*.09));
    s.c = mix(s.c,mix(vec3(.72,.71,.67),vec3(.445,.296,.034)*1.18,step(k,yellow)),max(k,yellow)*worn*.9);
    s.rough = mix(s.rough,.55,max(k,yellow)*worn);
}
)GLSL"
#include "city_shore.inl"
R"GLSL(
#define SHORE_NOISE noise
)GLSL"
#include "city_shore_foam.inl"
#include "city_shore_ground.inl"
#include "city_sand.inl"
#include "city_shore_street.inl"
#include "city_harbour_night.inl"
CITY_BIG2_SURFACE
CITY_BIG2_CONTAINERS_AND_HERITAGE
R"GLSL(
void water(vec3 rel, vec3 p, inout Surf s) {
    vec2 u=p.xz/434.;
    bool bank=abs(p.y+2560.)<24. && F.coast[0].z>.5;
    vec4 c=bank ? shoreAt(u) : vec4(25.,4.,0.,4.);
    float sec=F.cam.w, near=1.-smoothstep(8500.,29000.,length(rel));
    vec3 feet=bank ? (footWater(u,F.coast[1],sec)+footWater(u,F.coast[2],sec)) : vec3(0.);
    float bead=0.;
    if (!bank && near>.01 && v_kind==1u && abs(v_tex.y-330.)<2.) {
        vec2 radial=v_tex.xz/434.; float radius=length(radial);
        float d=radius-4.26+.085*(noise(radial*2.7+sec*.26)-.5);
        float pulse=.5+.5*cos(11.*atan(radial.y,radial.x)+sec*1.16), r=d-.41*fract(.67*sec);
        bead=.49*pulse*exp(-d*d*56.)*noise(radial*31.-sec*3.6)+.12*exp(-r*r*350.)*smoothstep(.04,.79,cos(12.*sec+radius*83.));
    }
    vec2 rings=near>.01 ? rainRings(u,sec,max(F.wet.x,bank ? .0 : .36)) : vec2(0.);
    float lace=bank ? shoreFroth(u,c,vec4(0.),sec,F.hour.w,near,1.,1.) : 0.;
    harbour_water(rel,p,c,feet,lace,bead,rings,bank,s);
}

// What polish mirrors in a street: sky over the roofs, dark fronts, pale ground.
vec3 street(vec3 r, float open_) {
    float roofs = .03+.13*noise(r.xz*3.+40.)+.5*(1.-open_);
    vec3 front = mix(vec3(.085,.08,.075),vec3(.010,.010,.013),F.hour.x);
    vec3 ground = mix(vec3(.23,.22,.20),vec3(.012,.012,.016),F.hour.x);
    ground = mix(ground,front,smoothstep(-.30,-.03,r.y));
    return mix(ground,heavens(r),smoothstep(roofs-.03,roofs+.03,r.y));
}
// And in the coach house: boards and stone, the rafters, and the day at its open front.
vec3 hall(vec3 p, vec3 r) {
    r += vec3(equal(r,vec3(0.)))*1e-5;
    vec3 f = max((F.shed[0].xyz-p)/r,(F.shed[1].xyz-p)/r);
    float t = min(f.x,min(f.y,f.z));
    if (t == f.z && r.z < 0.) return street(r,1.);
    vec3 c = t == f.y ? (r.y > 0. ? vec3(.04,.04,.04) : vec3(.15,.13,.095)) : t == f.z ? vec3(.17,.125,.065) : vec3(.13,.105,.07);
    float deep = clamp((p.z+r.z*t-F.shed[0].z)/3235.,0.,1.);
    return c*((1.-F.hour.x)*(1.-.35*grey())*mix(.95,.55,deep)+vec3(1.,.76,.50)*.22*lit_up()+.02);
}
)GLSL"
#include "city_rooms_light.inl"
#include "car_look.inl"
R"GLSL(
// Fog is not even: it comes in banks, and the sea's has an edge. How thick it is on the way to a point, over what it is here.
float banks(vec3 rel, float d) {
    vec2 a = F.cam.xz, r = rel.xz*min(1.,2.2*F.air.x/d);
    vec2 go = F.breeze.xz*F.cam.w*(140.+900.*F.breeze.w);
    float k = 0.;
    for (int i=0;i<3;++i) {
        vec2 p = a+r*(.18+.32*float(i));
        float e = F.bank.y < -1e8 ? 1. : F.bank.x*(.10+.90*smoothstep(-30720.,30720.,p.x-F.bank.y+9000.*(noise(p*.00006)-.5)));
        k += e*(.62+.76*noise((p-go)*.000042+7.));
    }
    return k/3.;
}
// No number, or one without end: a single point of it, and a lens that blurs or glows makes a white star of it. By its bits, because a compiler may
// take it that numbers are numbers.
bool no_number(vec3 c) { return any(equal(floatBitsToUint(c)&uvec3(0x7F800000u),uvec3(0x7F800000u))); }
vec4 finish(vec3 c, vec3 rel) {
    if (no_number(c)) c = vec3(0.);
    if (F.field.w > 0.) c = developed(c*F.field.w);
    float d = length(rel), far = air_way(d,2.*F.cam.y+rel.y+5120.,F.thin);
    if (d > 34000.) c = day_haze(c, rel, d, far);
    if (F.year.y > .02) far *= banks(rel,d);
    float fade = air_left(far,F.thin)*(1.-smoothstep(.86*F.air.y,.98*F.air.y,d));
    if (F.fog.w > .01) {                                             // mist on the river and the harbour: a man deep, wisps of it
        float ya = max(F.cam.y+2560.,0.), yb = max(F.cam.y+rel.y+2560.,0.), dy = yb-ya, h = 420.+F.disc.w*750.;
        float on = abs(dy) > 20. ? h*(exp(-ya/h)-exp(-yb/h))/dy : exp(-ya/h);
        vec2 q = F.cam.xz+rel.xz-F.breeze.xz*F.cam.w*(30.+260.*F.breeze.w);
        float w = noise(q*.00030)*.65+noise(q*.0011+vec2(0.,F.cam.w*.02))*.35;
        c = mix(F.fog.rgb,c,exp(-d*abs(on)*.00011*F.fog.w*smoothstep(.18,.75,w)*2.2));
    }
    return vec4(high_air(c,mix(1.,fade,F.mist.a)),1.);
}
// Dipped beams, tail lamps and blue lamps on what is round them. The beam ends in a line, a little higher at the kerb's side.
)GLSL" R"GLSL(
vec3 beams_at(vec3 p, vec3 n, vec3 v, float rough, inout vec3 shine) {
    vec3 sum = vec3(0.);
    float vis = max(F.hour.x,max(F.hour.z*.85,max(smoothstep(.25,.75,F.wet.x)*.65,smoothstep(.25,.75,F.year.y)*.70)));
    if (vis <= .01) return sum;
    float g = exp2(10.*(1.-rough)+1.);
    for (uint i=0u;i<min(F.beams.x,10u);++i) {
        vec4 a = F.beam[2u*i], b = F.beam[2u*i+1u];
        vec3 d = p-a.xyz;
        float l2 = dot(d,d);
        if (l2 > 1.9e8 || abs(d.y) > 2200.) continue;
        float occ = 1.;
        if (F.field.w > 0. && l2 > 1600.*1600. && !abroad(p)) {
            vec3 mid = .5*(p+a.xyz);
            float blk = plan_at(mid.xz)-mid.y;
            if (blk > 280.) occ = 1.-smoothstep(280.,700.,blk);
            if (occ <= .01) continue;
        }
        uint on = uint(a.w+.5);
        vec3 left_dir = vec3(-b.z,0.,b.x);
        float f = dot(d,b.xyz), left = dot(d.xz,left_dir.xz);
        if ((on&1u) != 0u && f > 0.) {
            // Two lamps side by side; each casts its own specular streak from its physical lens position.
            vec2 t = (vec2(left)+vec2(-250.,250.))/f;
            float up = d.y/f-b.y/max(length(b.xz),.2), k = 1.-l2/1.9e8;
            float env_ = smoothstep(.012,-.035,up-.05*clamp(t.x*3.,0.,1.))*mix(1.,smoothstep(-1.1,-.12,up),.92)*k*k/(1.+l2/(2700.*2700.))*occ;
            float eL = .5*exp(-5.5*t.x*t.x), eR = .5*exp(-5.5*t.y*t.y), spill_ = .07*smoothstep(.15,.75,f*inversesqrt(l2+1.));
            vec3 l = -d*inversesqrt(l2+1.), col = vec3(1.,.88,.66)*5.*env_;
            sum += col*(eL+eR+spill_)*sqrt(max(dot(n,l),0.));
            vec3 dL = a.xyz+left_dir*250.-p, dR = a.xyz-left_dir*250.-p;
            vec3 lL = dL*inversesqrt(dot(dL,dL)+1.), lR = dR*inversesqrt(dot(dR,dR)+1.);
            float spL = pow(max(dot(n,normalize(lL+v)),0.),g), spR = pow(max(dot(n,normalize(lR+v)),0.),g);
            shine += col*(eL*spL+eR*spR+spill_*.5*(spL+spR))*(g*.04+.05)*vis;
        }
        vec3 r = d+b.xyz*b.w;
        float k = 1.-dot(r,r)/(1500.*1500.);
        if (k > 0. && f < -b.w) sum += vec3(1.,.035,.02)*k*k*smoothstep(0.,520.,-b.w-f)*((on&2u) != 0u ? .95 : (on&1u) != 0u ? .2 : 0.)*occ;
        if ((on&32u) != 0u) {
            vec3 roof = d+b.xyz*b.w*.42-vec3(0.,560.,0.);
            float fL = step(.72,fract(F.cam.w*2.1)), fR = step(.72,fract(F.cam.w*2.1+.5));
            vec3 rL = roof-left_dir*210., rR = roof+left_dir*210.;
            float lL2 = dot(rL,rL), lR2 = dot(rR,rR);
            float bL = fL*max(0.,1.-lL2/3.6e7)/(1.+lL2/(1500.*1500.))*(.25+.75*max(dot(n,-rL*inversesqrt(lL2+1.)),0.));
            float bR = fR*max(0.,1.-lR2/3.6e7)/(1.+lR2/(1500.*1500.))*(.25+.75*max(dot(n,-rR*inversesqrt(lR2+1.)),0.));
            sum += vec3(.05,.16,1.)*(bL+bR)*2.6*occ;
        }
    }
    return sum*vis;
}
float thin = 0.;             // 1 leaves and twigs: finer than the glint of a lamp on them when they are wet
vec3 light(Surf s, vec3 rel, vec3 flat_n) {
    vec3 p = F.cam.xyz+rel, v = normalize(-rel), spilt = vec3(0.);
    for (int k=first_room();k<rooms_n.x;++k) {               // the rooms one can go into have air of their own
        int i = room_no(k);
        vec3 q = room_at(i,p);
        if (in_room(i,q)) return indoors(i,q,s,rel,vec3(-1.));
        if (k >= 0) spilt += spill(i,q,s.n);
    }
    vec3 beside;
    int nearest = nearest_room(p,beside);
    if (nearest >= 0) return indoors(nearest,beside,s,rel,vec3(-1.));
#ifndef WINDOWS
    if (F.strand.w>0. && p.x>321.*1024. && p.z<190.*1024.) frontSpill(p,s.c,s.emit);
#endif
    float open_ = open_to(p,flat_n,1700.);
    bool porous = v_kind == 0u && (v_mat == 35u || v_mat == 36u || v_mat == 43u || v_mat == 54u || v_mat == 62u);
    bool roof_m = (v_mat >= 25u && v_mat <= 28u);
    bool paving = v_kind == 0u && (v_mat == 17u || v_mat == 31u || v_mat == 32u || v_mat == 33u || v_mat == 34u || v_mat == 52u);
    if (paving) s.rough = max(s.rough,.72);                  // outdoor street granite/paving is never mirror-polished when dry
    float damp = min(F.wet.y,1.)*clamp(flat_n.y,0.,1.), flood = .40*damp+.12*max(F.wet.y-1.,0.);      // (the panel takes the wet up to one and a half)
    float dry = 0.;                                               // under an arcade, an awning, a bridge
    if (F.over.w > .5 && flat_n.y > .05 && max(max(F.wet.y,F.wet.z),F.breeze.y) > .01) dry = covered(p);
    damp *= 1.-dry;
    flood *= 1.-dry;
#if !defined(WINDOWS) && !defined(SPECIAL)
    if (F.front.z>=.9 && F.strand.w>0. && flat_n.y>.5 && p.x>312.*1024. && p.x<336.*1024.) {
        vec2 d=(p.xz-vec2(332.26+.11*(F.front.w-44.),F.front.w)*1024.)/434.;
        float shift=F.front.z*4.;
        float splash=(1.-smoothstep(8.,13.,abs(d.y+.12*d.x)))*smoothstep(-shift-2.,-shift+2.,d.x)
            *(1.-smoothstep(2.,4.,d.x))*(1.-smoothstep(5.,14.,F.front.z));
        splash*=.68+.32*noise(d*2.);
        damp=max(damp,splash);
        flood=max(flood,.66*splash);
        vec2 p_=d+vec2(shift,-F.front.z*.85);
        float foam=smoothstep(.65,.91,noise(p_*.83)+noise(p_*6.)*.33)*smoothstep(-21.,-3.,-abs(p_.x));
        s.c=mix(s.c,vec3(.66,.72,.72),foam*splash);
    }
    // The fish hall drains across the yard. Leave an irregular dark wash
    // after the barrows have gone, strongest in the joints of the setts.
    if (abs(p.y)<67. && flat_n.y>.84 && p.z>136.*1024. && p.z<161.*1024. && p.x>340.*1024. && p.x<353.*1024.) {
        vec2 f = (p.xz-vec2(340.6,150.)*1024.)/434.;
        vec2 q = vec2(dot(f,vec2(.156434,.987688)),dot(f,vec2(.987688,-.156434)));
        float hose = noise(q*.95)+.22*noise(q*5.1)+.44*noise(q*.26);
        float yard = smoothstep(7.5,10.1,q.y)*(1.-smoothstep(16.,20.,q.y))*(1.-smoothstep(22.,25.,abs(q.x)));
        float glaze = yard*smoothstep(.29,1.04,hose);
        damp=max(damp,.96*glaze);
        flood=max(flood,.44*glaze);
        s.rough=mix(s.rough,.17,glaze);
    }
    // Keep the setts and their joints visible where ice water has run out.
    if (v_kind == 0u && flat_n.y > .8 && dot(rel,rel) < 5600.*5600.) {
        for (int i=0;i<3;i++) {
            vec2 o = (p.xz-F.runoff[i].xy)/434.;
            if (F.runoff[i].z == 0. || dot(o,o) > .74) continue;
            float d_ = length(o*vec2(.86,1.21))+.24*noise(o*6.)+.085*noise(o*28.);
            float wet_ = (1.-smoothstep(.39,.67,d_))*(1.-smoothstep(3700.,5600.,length(rel)));
            damp = max(damp,.91*wet_);
            flood = max(flood,.36*wet_);
            s.c *= 1.-.31*wet_;
        }
    }
#endif
    float lie = 0., pool = 0.;
    if (v_kind == 5u) {
        // People: only fine snowflake speckling during active falling snow, never smooth ground-cover paint.
        float fall_s = F.breeze.y;
        if (fall_s > .05 && dry < .99 && snow_here > .5) {
            vec3 sp = p*.09;
            float f1 = smoothstep(.66,.92,noise(sp.xz*2.3+sp.y*1.7));
            float f2 = smoothstep(.62,.90,noise(sp.xz*5.7-sp.y*3.1+11.));
            lie = smoothstep(.68,.95,s.n.y)*smoothstep(.25,.55,open_)*fall_s*(.26*f1+.34*f2)*(1.-dry)*snow_here;
        }
    } else if (F.wet.z > .01 && dry < .99) {                                          // snow, where the sky sees the ground
        float deep_ = smoothstep(.35,.85,F.wet.z);                                       // deep enough, and it closes over the joints
        lie = smoothstep(.35,.8,mix(s.n.y,flat_n.y,deep_))*smoothstep(.22,.55,open_)*clamp(F.wet.z*1.9-.75*noise(p.xz*.0031)-.35*noise(p.xz*.019),0.,1.);
        if (v_kind == 0u && (v_mat == 29u || v_mat == 30u)) lie *= mix(.30+.45*noise(p.xz*.0011)+.25*noise(p.zx*.0063),.86,deep_*.75);      // the carriageway: slush
        // Where it is warm underneath it goes first: one roof is white and the next is not.
        if (p.y > 1100. && flat_n.y > .35 && flat_n.y < .94) lie *= smoothstep(1.05-1.15*F.wet.z,1.4-1.15*F.wet.z,noise(p.xz*.00023+19.)*1.15+.25*noise(p.xz*.0021));
        if (v_kind == 4u) {
            bool active_car = (uint(v_room.x+.5) & 128u) != 0u;
            lie = active_car ? 0. : lie*smoothstep(.76,.94,flat_n.y)*.55;
        }
        lie *= (1.-dry)*snow_here;
        s.n = mix(s.n,flat_n,lie*deep_*.9); s.ao = mix(s.ao,1.,lie*deep_*.9);
        damp *= 1.-lie;
    }
    if (v_kind == 0u && F.art.z > 0. && !porous && !roof_m && flat_n.y > .965) {       // stains, and level hollows where water stands
        vec4 road = texture(tDirt,vec3(p.xz/6100.,1.));
        bool carriage = v_mat == 29u || v_mat == 30u;
        bool path = v_mat == 31u || v_mat == 32u || v_mat == 33u || v_mat == 52u;
        s.c *= 1.-(carriage ? .24 : path ? .08 : 0.)*road.r*(1.-lie);      // (ground stones: no wide clouds)
        float hollow = 1.-texture(tDirt,vec3(p.xz/7300.+.31,1.)).g;
        if (carriage) hollow += .19*(1.-smoothstep(.33,.77,s.rough));
        if (v_mat == 31u) hollow += .18*(1.-smoothstep(.67,.91,s.ao));
        float stands = harbour_puddle(road,hollow-min(.4,2.2*length(flat_n.xz)),flood,s.ao,damp,flat_n,carriage,path)*(1.-smoothstep(.05,.35,lie));
        if (v_mat == 35u || v_mat == 46u || v_mat == 25u || v_mat == 26u) stands = 0.;
        s.n = normalize(mix(s.n,flat_n,stands*.97)); s.rough = mix(s.rough,.02,stands); s.ao = mix(s.ao,1.,stands); s.c *= 1.-((carriage || v_mat == 32u) ? .30 : .40)*stands;
        pool = stands;
        if (stands>.01 && F.wet.x>.01 && length(rel)<18500.) {
            vec2 rings=rainRings(p.xz/434.,F.cam.w,F.wet.x)*stands*1.65;
            s.n=normalize(s.n+vec3(rings.x,0.,rings.y));
            s.emit+=vec3(.78,.86,.97)*length(rings)*(1.15-.65*F.hour.x);
        }
        s.c*=1.-.18*stands*(1.-stands)*4.;
    }
    float wet_r = v_kind == 5u ? mix(s.rough,max(s.rough*.88,.68),damp*.5)
                : porous ? mix(max(s.rough,.84),.76,damp*.5)
                : roof_m ? mix(s.rough,max(s.rough*.7,.45),damp*.5)
                : paving ? mix(s.rough,mix(.30,.11,smoothstep(.44,.84,s.ao)),damp*.92*(1.-thin))
                : mix(s.rough,(v_mat == 29u || v_mat == 30u) ? .20 : .15,damp*.84*(1.-thin));
    float rough = mix(wet_r,.88,lie);
    if (v_kind == 0u && !porous) rough = mix(rough,.30,damp*(1.-lie)*smoothstep(14000.,40000.,length(rel)));
)GLSL"
R"GLSL(    bool tar = v_kind == 0u && (v_mat == 29u || v_mat == 30u);
    if (tar) rough = max(rough,s.rough < .36 ? .24 : .49-.23*damp); // wet tar shines broadly; bitumen overbands and puddles keep gloss
    rough = mix(rough,.028,pool);
    float dark_k = v_kind == 5u ? .16 : porous ? .20 : (v_mat == 29u || v_mat == 30u) ? .36 : paving ? .66 : .38;
    vec3 base = mix(s.c*(1.-dark_k*damp),vec3(.66,.69,.74),lie);
    vec3 warm = mix(vec3(1.34,1.20,.98),vec3(1.5,.72,.32),F.hour.y*(1.-.8*grey()));
    float dw_l = day_weight()*(1.-grey());
    vec3 sky = mix(mix(vec3(.33,.40,.50),vec3(.38,.47,.61),dw_l),vec3(.021,.028,.050),F.hour.x);
    sky = mix(sky,vec3(.30,.32,.35)*(1.-F.hour.x)+vec3(.058,.047,.040)*F.hour.x,grey());     // by night a low cloud gives the town its own lamps back
    vec3 ground = mix(mix(vec3(.15,.14,.125),vec3(.30,.24,.165),dw_l*F.sun.w),vec3(.007,.008,.012),F.hour.x);
    if (F.disc.w > 0.) {
        float face = max(dot(s.n.xz,F.sun.xz),0.);
        sky = mix(sky,F.fill.rgb+F.side.rgb*face*face*1.6,F.disc.w);
        ground = mix(ground,F.fill.rgb*.35,F.disc.w);
        warm = mix(warm,F.disc.rgb*1.32,F.disc.w);
    }
    sky = mix(sky,F.fog.rgb*.82,F.bank.z*sunk(p)); ground = mix(ground,F.fog.rgb*.36,F.bank.z*sunk(p));          // in fog light comes from everywhere
    bool home = abroad(p) && housed(p);
    if (home) sky = mix(sky,vec3(.56,.50,.41)*(1.-F.hour.x)*(1.-.35*grey()),.6);        // from the gravel before it and off the boards
    float o = open_*s.ao*under_her(rel,flat_n);
    vec3 amb = mix(ground,sky,.5+.5*s.n.y)*(.22+.86*o)*mix(.6,1.,s.ao);
    amb += ground*.9*(1.-open_)*s.ao*(1.-F.hour.x);          // walls light each other
    float known = 0.;
    vec3 off = vec3(0.);
    if (F.field.w > 0.) {
        float there, sees;
        vec3 e = bounced(p,s.n,normalize(mix(reflect(-v,s.n),s.n,.35)),there,sees,off); known = there;
        e *= s.ao*mix(.55,1.,s.ao)*under_her(rel,flat_n);
        // Let undersides of projecting awnings, eaves and bridges receive warm bounced light from the sunlit ground,
        // while recessed window/doorway soffits stay softly shaded.
        bool rec_soffit = v_kind == 2u && v_tex.z < -15.;
        float soffit = flat_n.y < -.4 ? (rec_soffit ? .50 : mix(.48,.92,day_weight())) : 1.;
        amb = mix(amb,e,there*soffit);
        warm = sunny();
    }
#ifndef WINDOWS
    if (F.hour.x>.01 && F.strand.w>0. && p.x>328.*1024. && p.z<124.*1024.) {
        // Only the exposed east face of the wall and the strand beyond it.
        float z=p.z/1024.;
        float edge=330.+.036*(z-6.)+.06*max(0.,z-30.)+.05*max(0.,z-45.)+.04*max(0.,z-69.);
        float exposure=smoothstep(edge-1.,edge+.25,p.x/1024.)*smoothstep(1.,6.,z)*(1.-smoothstep(113.,124.,z));
        exposure*=1.-smoothstep(720.,1960.,p.y);
        float clear=F.hour.x*exposure*(1.-.49*grey())*(1.-.64*F.year.y);
        float facing=max(0.,dot(s.n,normalize(vec3(F.salt.w,.62,-.45))));
        vec3 blue=vec3(.072,.14,.264)*(.71+.29*s.n.y);
        amb+=(blue+vec3(.12,.17,.26)*F.salt.z*facing)*clear*(.55+.45*s.ao);
    }
    if (F.flash.w>0. && p.x>320.*1024. && p.z<165.*1024.)
        amb+=F.flash.rgb*(.18+.87*max(0.,dot(s.n,vec3(.86,.51,0.))))*s.ao;
#endif
    h_damp = v_kind == 0u && !porous ? damp : 0.; h_pool = pool; h_flat_n = flat_n;
    vec3 shine, lamps = lamps_at(p,s.n,v,rough,shine);
    h_damp = 0.; h_pool = 0.;
    if (F.beams.x > 0u) lamps += beams_at(p,s.n,v,rough,shine);
    if (home) lamps += vec3(1.,.74,.48)*lit_up()*(.10+.26*max(dot(s.n,vec3(0.,.6,.8)),0.));       // those over the bench
    vec3 moon_l = vec3(0.);
    if (F.hour.x > .05 && F.disc.w < 1.) {
        vec3 md = normalize(vec3(-.45,.58,-.68));
        moon_l = vec3(.22,.28,.40)*max(dot(s.n,md),0.)*open_*F.hour.x*(1.-F.disc.w)*(1.-.85*grey())*(1.-F.bank.z)*.14;
    }
    float ndl = dot(s.n,F.sun.xyz), micro_ao = 1., sh = 0.;
    if (ndl > 0. && F.sun.w > .01)
        sh = (F.disc.w == 0. && s.c.r+s.c.g+s.c.b < .045 ? 1. : sunlight_contact(rel,flat_n,open_,micro_ao))*F.sun.w;
#if !defined(WINDOWS) && !defined(SPECIAL)
    // Project the transverse deck gaps along the actual sun vector. The
    // 12 mm slits are smaller than shadow texels even in the first cascade.
    vec3 quayPos = (F.cam.xyz+rel)/434.;
    if (quayPos.y<.9 && quayPos.x>790. && quayPos.x<1044. && abs(quayPos.z-198.)<36. && F.sun.y>.13) {
        vec2 ray = quayPos.xz+F.sun.xz*((1.06-quayPos.y)/F.sun.y)-vec2(337.4,87.5)*(1024./434.);
        float run = dot(ray,vec2(.997564,-.069756)), side = abs(dot(ray,vec2(.069756,.997564)));
        float wide = run>188. ? 21. : abs(run-118.)<10. ? 13. : 5.5;
        if (run>3. && run<235. && side<wide && (run<193. || side>16.)) {
            float line = abs(fract(run*4.+.024)-.5)-.46;
            float broken = smoothstep(.12,.68,noise(quayPos.xz*vec2(7.,1.8)));
            broken *= smoothstep(.085,.23,abs(mod(side+1.18,2.36)-1.18));
            float edge = clamp(fwidth(run)*2.,.016,.32);
            float slit = smoothstep(-edge,edge,line)*(1.-smoothstep(.04,.17,edge));
            float girder = smoothstep(.13,.27,abs(mod(run-6.+2.325,4.65)-2.325));
            sh = F.sun.w*(.025+.84*slit*girder*broken);
        }
    }
#endif
    amb *= micro_ao;
#ifndef FOLK_LIGHT
    // Skylight on the cool face of a street, sun on the slate and lead.
    float skyline = dw_l*(1.-F.disc.w)*smoothstep(3200.,22500.,F.cam.y);
    amb *= mix(vec3(1.),vec3(.59,.73,.96),skyline);
    warm *= 1.+.27*skyline;
#endif
    vec3 c = base*(1.-s.metal)*(amb+warm*max(ndl,0.)*sh*(1.-.85*grey())+moon_l+lamps*vec3(1.)+spilt);
    vec3 f0 = mix(vec3(.04),base,s.metal);
    vec3 h = normalize(v+F.sun.xyz);
    float g = exp2(10.*(1.-rough)+1.);
    float fr = pow(clamp(1.-dot(v,s.n),0.,1.),5.);                     // (seen straight on, two ways of length one may have a hair more than 1 between them)
    vec3 spec = f0+(1.-f0)*fr*(1.-rough);
    c += spec*warm*sh*max(ndl,0.)*pow(max(dot(s.n,h),0.),g)*(g*.125+.1)*(1.-grey());
    // A short streak along the sun's bearing on worn sett crowns. Occluded by
    // the same buildings as the diffuse beam, never through the back of a house.
    if (F.disc.w > 0. && sh > 0.) {
        float back = max(0.,-dot(v,F.sun.xyz));
        if ((paving || tar) && flat_n.y > .8) {
            float glint = max(0.,dot(reflect(-v,s.n),F.sun.xyz));
            c += warm*sh*(1.-grey())*F.disc.w*fr*pow(glint,48.)*.42*s.ao;
        }
#ifdef FOLK_LIGHT
        float edge = 1.-clamp(dot(s.n,v),0.,1.);
        c += warm*sh*(1.-grey())*F.disc.w*edge*edge*edge*back*back*.44*s.ao;
#endif
    }
    c += shine*spec*3.;
    if (s.mirror < 0. && rough < .4) c += warm*sh*max(ndl,0.)*(1.-grey())*(.05+.95*fr)*pow(max(dot(s.n,h),0.),3000.)*90.;
    vec3 r = reflect(-v,s.n);
    vec3 env = mix(ground*1.6,heavens(r),smoothstep(-.1,.35,r.y))*(.25+.75*open_);
    if (home) env = hall(p,r);
    if (s.mirror < 0. && (v_kind == 1u || v_kind == 4u) && !home) {
        env = car_coat_env(p,rel,flat_n,s.n,r,v,open_,off,rough,-s.mirror,damp,c,warm,sh,ndl,shine);
    } else {
        if (s.mirror < 0.) env = (home ? env : street(r,open_))*(-s.mirror);
        if (F.field.w > 0. && !home && known > 0. && v_kind != 5u && s.mirror <= 0.) {   // what really stands there; glass has looked up its ray already
            // Looked at from above water shows its ground: no ray for what would not be seen.
            float gloss = (1.-smoothstep(mix(.12,.30,damp),mix(.34,.62,damp),rough))*smoothstep(.042,.060,max(spec.r,max(spec.g,spec.b)));
            vec3 seen = off;
            bool coat = s.mirror < 0.;                               // lacquer and car windows mirror from every side, near the lens
            bool wet_g = v_kind == 0u && !coat && !porous && damp > .08 && flat_n.y > .85;
            if (!coat && damp < .04 && s.metal < .35) gloss = 0.;    // dry paving and painted trim (e.g. canopy soffits) never act as mirrors
            if (v_kind == 0u && !coat && porous) gloss = 0.;
            if (wet_g) gloss = max(gloss,(1.-smoothstep(.16,.58,rough))*(.52+.48*smoothstep(.38,.82,s.ao))*smoothstep(.08,.32,damp));
            if (coat) gloss = (1.-smoothstep(.20,.62,rough))*(1.-smoothstep(26000.,52000.,length(rel)));
            if (gloss > 0. && length(rel) < 90000.) {
                if (wet_g) {
                    seen = mix(seen,harbour_wet_env(p,rel,s.n,flat_n,r,rough,damp,pool,off),gloss);
                } else {
                    vec4 g = glimpsed(rel,flat_n,r,rough);
                    vec3 far_ = g.a > .99 ? g.rgb : mirrored(p,flat_n,r)*mix(1.,.5-.32*grey(),F.hour.z);
                    if (coat && g.a < .99) {
                        vec3 side = normalize(cross(r,vec3(.01,1.,.02)))*.035;
                        far_ = mix(far_,.5*(mirrored(p,flat_n,normalize(r+side+vec3(0.,.03,0.)))+mirrored(p,flat_n,normalize(r-side-vec3(0.,.03,0.))))*mix(1.,.5-.32*grey(),F.hour.z),.6);
                    }
                    seen = mix(seen,mix(far_,g.rgb,g.a),gloss);
                }
            }
            env = mix(env,seen*(s.mirror < 0. ? -s.mirror : 1.),known);
        }
    }
    // Glass has already composed the reflected street with the room.
    if (s.mirror <= 0.) {
        vec3 env_spec = spec;
        if (v_kind == 0u && !porous && damp > .08 && flat_n.y > .85) {
            float graze_w = pow(clamp(1. - dot(v, flat_n), 0., 1.), 2.5);
            float crown_w = smoothstep(.38, .82, s.ao);
            env_spec = max(env_spec, vec3((.065 + .48 * graze_w) * damp * mix(crown_w, 1., pool)));
        }
        c += env*env_spec*mix(1.,.28,rough)*mix(s.ao,1.,pool*.8);
    }
    if (tar) c += sky*((.021+.058*(1.-rough))*fr*open_*(1.-lie)*(1.-pool));
    return c+s.emit;
}
// Under decks, by electric light: as good as shadowless, a little from outside by day. dim: 0 a saloon, 1 a passage, 2 the stokehold.
vec3 aboard(Surf s, vec3 rel, uint dim) {
    vec3 v = normalize(-rel), warm = vec3(1.,.85,.65), shine;
    float on = burning*(dim == 0u ? 1. : dim == 1u ? .52 : .13);
    vec3 lamps = lamps_at(F.cam.xyz+rel,s.n,v,s.rough,shine);
    vec3 amb = warm*(.52+.11*s.n.y)*on+vec3(.10,.12,.14)*(1.-F.hour.x)*(dim == 0u ? 1. : .15)+.004;
    vec3 c = s.c*(1.-s.metal)*(amb*s.ao+lamps*.62);
    vec3 f0 = mix(vec3(.04),s.c,s.metal), r = reflect(-v,s.n);
    vec3 spec = f0+(1.-f0)*pow(clamp(1.-dot(v,s.n),0.,1.),5.)*(1.-s.rough);
    vec3 env = mix(vec3(.12,.085,.06),warm*1.05,smoothstep(-.3,.8,r.y))*on+.01;
    return c+(env*mix(1.,.3,s.rough)*s.ao+shine*2.)*spec+s.emit;
}
)GLSL";
const char* const cars = R"GLSL(
// ---- vehicles: letters of 5 x 7 dots, digits first; words of 5 letters a number, 6 bits each
const uint GLYPH[36] = uint[36](
    18400814u, 4329614u, 17172543u, 17252879u, 10812680u, 16269870u, 1558062u, 8523842u, 18302510u, 18825478u,
    11075121u, 18335279u, 1082926u, 18400815u, 1541183u, 1541153u, 2016814u, 18859569u, 4329614u, 17318446u,
    5346609u, 1082431u, 22726193u, 20637489u, 18400814u, 18318369u, 18404662u, 18322737u, 1524239u, 4329604u,
    18400814u, 18164036u, 18536305u, 10627633u, 10621060u, 8521791u);
const uint GLYPT[36] = uint[36](
    465u, 134u, 465u, 496u, 268u, 993u, 386u, 1008u, 465u, 465u, 138u, 497u, 465u, 497u, 993u, 993u, 465u, 561u,
    452u, 528u, 553u, 33u, 571u, 563u, 465u, 497u, 465u, 497u, 961u, 996u, 561u, 561u, 561u, 561u, 561u, 1008u);
// police taxi ambulance fire, the four routes of buses.py; what flags 0x100, 0x200 .. show instead: 9 the manor, not in use, private hire, school
// trip; then 0x500 .. 0xC00, a route and the end it runs to (life_lamps): 4 north road, 4 kingsway, 11 mercer rd, 11 abbey rd, 27 wharf rd,
// 27 alder rd, 36 wharf rd, 36 st agnes
const uvec3 WORD[20] = uvec3[20](
    uvec3(206132761u,1073741774u,4095u), uvec3(1061819037u,1073741823u,4095u), uvec3(360232330u,1060685258u,4095u),
    uvec3(1060746383u,1073741823u,4095u), uvec3(459374532u,409990237u,1073738570u), uvec3(240906305u,1064100635u,1073738587u),
    uvec3(293859778u,469563082u,1073741773u), uvec3(494137731u,240976575u,1073741788u),
    uvec3(239460297u,408724927u,1073741787u), uvec3(318625303u,242347991u,1073741823u),
    uvec3(175974105u,306705309u,1073738651u), uvec3(409015068u,309190613u,1073741785u),
    uvec3(459374532u,409990237u,1073738570u), uvec3(390680516u,573179664u,1073741823u), uvec3(240906305u,1064100635u,1073738587u),
    uvec3(187428929u,469640075u,1073741773u), uvec3(293859778u,469563082u,1073741773u), uvec3(355201474u,469611405u,1073741773u),
    uvec3(293859715u,469563082u,1073741773u), uvec3(494137731u,240976575u,1073741788u));
const int USED[20] = int[20](1,2,3,4,5,6,7,9,10,11,12,13,15,17,18,19,20,21,23,24);     // letters after the number
const int YEAR[15] = int[15](0,1,2,3,4,5,6,7,9,10,11,12,13,15,17);                      // A 1983 to R 1997
float dots(uint g, vec2 p) {
    vec2 q = p-.5, f = fract(q);
    ivec2 i = ivec2(floor(q));
    float v[4];
    for (int k=0;k<4;++k) {
        ivec2 c = i+ivec2(k&1,k>>1);
        uint bits = c.y < 5 ? GLYPH[g]>>uint(c.y*5+c.x) : GLYPT[g]>>uint(c.y*5+c.x-25);
        v[k] = c.x >= 0 && c.x < 5 && c.y >= 0 && c.y < 7 ? float(bits&1u) : 0.;
    }
    return mix(mix(v[0],v[1],f.x),mix(v[2],v[3],f.x),f.y);
}
// Text on a plate: q in dots from the lower left. code 0 front, 1 rear, 2 rear in two rows, 4.. words, 8 a bus's blind, 9 a coach's.
float text(int code, int age, vec2 q) {
    int k;
    if (code > 3) {
        k = int(floor(q.x/6.));
        if (k < 0 || k > 11) return 0.;
        uint line = v_kind == 4u ? uint(v_room.x+.5)>>8&15u : v_kind == 1u ? uint(v_room.x+.5)>>8&7u : 0u;
        uint g = (WORD[code < 8 ? uint(code-4) : line > 4u ? 7u+min(line,12u) : line > 0u ? 7u+line : code == 9 ? 10u : 4u+hash(v_seed)%4u][k/5]>>uint(6*(k%5)))&63u;
        return g > 35u ? 0. : dots(g,vec2(q.x-6.*float(k),q.y));
    }
    int from = 0;
    if (code == 2) { if (q.y < 9.) { from = 4; q.x -= 3.; } else q.y -= 10.; }
    else if (q.x > 26.5) { from = 4; q.x -= 27.; }
    k = int(floor(q.x/6.));
    if (q.x < 0. || k > (from == 0 ? 3 : 2)) return 0.;
    q.x -= 6.*float(k);
    k += from;
    float r = rnd(v_seed+uint(k)*7919u);
    // Kingsmere's invented area pairs have an I or Z outside the normal
    // alphabet above. Keep a full three-digit number on both plates.
    if (k == 0) return dots(uint(10+YEAR[clamp(age*5+int(r*5.),0,F.year.z > .5 ? 14 : 13)]),q);
    if (k == 1) return dots(1u+uint(r*8.999),q);
    if (k == 5+int(v_seed&1u)) return dots((v_seed&2u) == 0u ? 18u : 35u,q);
    return dots(k < 4 ? uint(r*9.99) : uint(10+USED[int(r*19.99)]),q);
}
void plate(inout Surf s) {
    if (v_kind == 0u && v_uv.y >= 6. && textureSize(tArt,0).z >= 124) {
        int id = int(floor(v_uv.x))+8+16*int(floor(v_uv.y)-6.);
        vec2 q = fract(v_uv);
        if (id <= 16) {
            vec2 uv = .5*(vec2(id%2,id/2%2)+.016+.968*vec2(q.x,1.-q.y));
            vec4 leaf = texture(tArt,vec3(uv,93+id/4));
            s.c = mix(vec3(.036,.030,.024),leaf.rgb,leaf.a);
            s.rough = .41;
            if (id == 16 && length(q-vec2(.5,.11)) < .046) s.emit = vec3(.55,.012,.003);
            return;
        }
        if (id == 17) {
            s.c = vec3(.75,.68,.54);
            s.emit = vec3(1.9,1.3,.68)*F.hour.z;
            return;
        }
    }
    if (v_kind == 0u && v_uv.y >= -4. && v_uv.y < -1.) {    // old enamel trade boards
        uint g = uint(clamp(floor(v_uv.x)+5.+12.*floor(v_uv.y+4.),0.,35.));
        vec2 q = fract(v_uv)*vec2(7.,10.)-vec2(1.,1.5);
        float w = clamp(fwidth(q.x)*.7,.12,.5);
        float ink = smoothstep(.48-w,.48+w,dots(g,q));
        float age = noise(v_tex.xy*.018+v_tex.zz*.024);
        s.c = mix(vec3(.18,.052,.032),vec3(.76,.61,.39),ink*(.45+.5*age))*(.7+.45*age);
        s.rough = .82;
        return;
    }
    if (v_kind == 0u && v_uv.y < -5.) {       // enamel house number, a digit at a time
        vec2 q = vec2(fract(v_uv.x)*8.-1.5,(v_uv.y+7.)*11.-2.);
        float w = clamp(fwidth(q.x)*.7,.12,.5);
        float ink = smoothstep(.47-w,.47+w,dots(uint(clamp(floor(v_uv.x)+5.,0.,9.)),q));
        s.c = mix(vec3(.012,.027,.041),vec3(.87,.84,.73),ink);
        s.rough = .32;
        return;
    }
    int code = int(floor(v_uv.y+4.)), age = int(floor(v_uv.x*.5));
    if (car_plate_sdf(code,age,s)) return;
    bool band = code == 10;
    if (band) code = 4;
    const float LONG[10] = float[10](47.,47.,25.,0.,35.,23.,53.,23.,78.,78.);
    vec2 q = vec2(code < 4 ? v_uv.x-2.*float(age) : v_uv.x,fract(v_uv.y));
    q = q*vec2(LONG[code],code == 2 ? 18.6 : (code < 4 ? 10. : 9.))-(code < 4 ? vec2(1.5) : vec2(code < 8 ? 0. : 3.2,1.));
    if (code == 5 && v_room.y == -5. && v_kind == 4u) {
        // Only working, unoccupied taxis advertise for hire. The small
        // roof box of an unattended cab retains the unlit TAXI legend.
        const uint hire[8] = uint[8](15u,24u,27u,36u,17u,18u,27u,14u);
        vec2 point = vec2(v_uv.x*49.-1.,q.y);
        int letter = clamp(int(floor(point.x/6.)),0,7);
        point.x -= float(letter*6);
        float mark = letter == 3 ? 0. : dots(hire[letter],point);
        s.c = mix(vec3(.93,.38,.025),vec3(.013),smoothstep(.2,.72,mark));
        s.emit = s.c*(.29+lit_up()*1.3);
        s.rough = .26;
        return;
    }
    float w = clamp(fwidth(q.x)*.7,.12,.5), t = smoothstep(.47-w,.47+w,text(code,age,q));
    vec3 back = vec3(.02), ink = vec3(.70);
    if (code == 0) { back = vec3(.72); ink = vec3(.012); }
    else if (code < 4) { back = vec3(.74,.47,.03); ink = vec3(.012); }
    else if (code == 4 || code == 6 || code == 7) {              // painted straight on the coachwork, or on the band of the police
        back = band ? rgb8(0x19B2E6u) : rgb8(v_tint);
        ink = code == 4 ? vec3(.01,.02,.12) : code == 6 ? vec3(.005,.10,.045) : ink;
    }
    else if (code == 5) { back = vec3(.80,.42,.05); ink = vec3(.012); }
    else { back = vec3(.015,.016,.018); ink = vec3(.90,.82,.40); }
    s.c = mix(back,ink,t); s.rough = .28;
    if ((code == 5 && v_kind == 4u) || code >= 8) s.emit = s.c*(code >= 8 ? (.20+1.10*lit_up()) : lit_up()*1.3);
}
// Lamp glasses: code 0 clear, 1 red, 2 amber, 3 white, 4 blue. The thing's flags switch them:
// 1 lights, 2 brakes, 4 left, 8 right indicator, 16 reversing, 32 blue lights.
void lens(uint code, uint on, inout Surf s) {
    car_lens_finish(code,on,s);
    return;
    float left = step(0.,v_tex.x), t = F.cam.w, e = 0.;
    vec3 c = vec3(.62,.64,.66);
    if (code == 1u) c = vec3(.40,.008,.010);
    if (code == 2u) c = vec3(.80,.23,.012);
    if (code == 4u) c = vec3(.02,.07,.55);
    float px = fwidth(v_tex.x)+fwidth(v_tex.y);
    float rib = sin(v_tex.x*(code == 0u ? .75 : 1.5))*smoothstep(1.6,.4,px);
    s.n = normalize(s.n+vec3(rib*.22,0.,0.));
    s.ao = 1.; s.rough = .10; s.mirror = -1.;
    vec2 q = vec2((v_uv.x-float(code))*2.5,v_uv.y*2.-1.);
    float r = length(q*vec2(1.,.85)), near_ = smoothstep(.5,.12,fwidth(q.x)*7.), bulb = exp(-2.6*r*r);
    s.c = c*(.75+.25*rib)*(.62+.6*bulb);                         // brighter where the bulb's chamber is
    if (code == 0u) {
        // A chrome bowl shows the world upside down, the sky below; before it glass with flutes and two joints across.
        float flute = abs(fract(q.x*6.+.5)-.5)*2., joint = smoothstep(.05,.02,abs(abs(q.y)-.36));
        float sky_ = smoothstep(.30,-.24,q.y+(flute-.5)*.22*near_-.22*abs(q.x));
        s.c = vec3(.86,.88,.90)*mix(.09,1.,sky_)*mix(1.,.72+.4*flute,near_)*(1.-.3*joint*near_);
        s.c = mix(s.c,vec3(.75),smoothstep(.25,.21,r)*.8); s.c = mix(s.c,vec3(.025),smoothstep(.17,.14,r));
        s.c *= mix(.4,1.,smoothstep(1.03,.88,max(abs(q.x),abs(q.y))));
        s.metal = .2; s.rough = .12; s.mirror = -1.4;
        if ((on&1u) != 0u) e = (9.*bulb*(.8+.4*flute)+1.2);
        c = vec3(1.,.86,.62);
    }
    if (code == 1u) e = (((on&2u) != 0u && v_uv.y > .5 ? 5. : 0.)+((on&1u) != 0u ? 1.1 : 0.))*(.45+1.1*bulb);
    if (code == 2u && (on&(left > .5 ? 4u : 8u)) != 0u) e = 4.*step(.5,fract(t*1.45));
    if (code == 3u && (on&16u) != 0u) e = 3.;
    if (code == 4u && (on&32u) != 0u) e = 9.*step(.72,fract(t*2.1+left*.5));
    if (code < 2u) e *= mix(code == 0u ? .16 : .45,1.,pow(max(dot(normalize(-v_rel),to_world(vec3(0.,0.,code == 0u ? 1. : -1.))),0.),2.5));
    s.emit = c*(e+.02*(1.-F.hour.x));
}
// Rain on lacquer: realistic millimetre beads on bonnets and fine trickles on vertical doors.
void beads(float much, inout Surf s) {
    vec3 a = abs(s.n);
    uint way = a.y > .55 ? 0u : a.x > a.z ? 1u : 2u;
    vec2 q = way == 0u ? v_tex.xz : way == 1u ? v_tex.zy : v_tex.xy, lean = vec2(0.);
    if (way != 0u) { q *= vec2(2.5,1.7); much *= .7; }
    float fine = 1.-smoothstep(.06,.22,max(length(dFdx(q)),length(dFdy(q)))/4.);
    if (fine <= 0.) return;
    for (int i=0;i<3;++i) {
        vec2 size = i == 0 ? vec2(2.2) : i == 1 ? vec2(4.4) : vec2(7.0,way == 0u ? 7.0 : 28.);
        vec2 g = q/size;
        uint id = hash(uint(int(floor(g.x))+8192)*7919u^uint(int(floor(g.y))+8192)*104729u^(uint(i)+3u*way+v_seed%997u)*1299709u);
        if (rnd(id) > (i == 2 ? .18 : .58)*much) continue;
        float r = mix(.15,.30,rnd(id+1u));
        vec2 d = fract(g)-.5-(vec2(rnd(id+2u),rnd(id+3u))-.5)*.3;
        if (i == 2 && way != 0u) d = vec2(d.x*2.4,d.y > 0. ? d.y*.75 : d.y*2.);
        float l = length(d)/r;
        if (l < 1.) { lean = d/r*(way == 0u ? .55 : .42)*(i == 0 ? .7 : .95)*smoothstep(1.,.72,l); s.c *= .95+.08*l; s.rough = .04; }
    }
    lean *= fine*(way == 0u ? 1. : .26);
    s.n = normalize(s.n+(way == 0u ? vec3(lean.x,0.,lean.y) : way == 1u ? vec3(0.,lean.y,lean.x) : vec3(lean,0.)));
}
)GLSL"
#include "driver_livery.inl"
R"GLSL(
// Paint under lacquer. The tint's top byte: how clean (low half), how plain (high half: 15 solid, less metallic).
void lacquer(vec3 rel, uint top, inout Surf s) {
    if (v_room.y < 0.) {
        s.rough = .11;
        fleetPaint(s);
        if (v_room.y >= -5.) top = v_room.y == -5. ? 255u : 253u;
    }
    vec3 n = to_world(s.n);
    float spray = s.rough;
    float dirt = 1.-float(top&15u)/15., flake = 1.-float(top>>4)/15.;
    float face = max(0.,dot(normalize(-rel),n));
    s.c *= mix(1.,.45+1.05*face*face,flake);
    float near_ = 1.-smoothstep(1500.,5200.,length(rel));
    float fine = 1.-smoothstep(.35,1.1,max(length(dFdx(v_tex)),length(dFdy(v_tex)))*1.1);        // a grain is two millimetres: none is seen from the pavement opposite
    if (flake > .1 && fine > 0.) {                                // each grain leans its own way; on white there is next to nothing to see
        uvec3 g = uvec3(ivec3(floor(v_tex*1.1))+4096);
        float q = rnd(g.x*7919u^g.y*104729u^g.z*1299709u), pale = smoothstep(.25,.7,dot(s.c,vec3(.3,.5,.2)));
        s.c *= 1.+fine*flake*mix(1.,.12,pale)*(.9*smoothstep(.86,1.,q)*(.25+.75*face)-.06);
    }
    s.c *= mix(vec3(1.),s.c/max(max(s.c.r,max(s.c.g,s.c.b)),.02),.10);
    s.rough = .10; s.mirror = -2.1;
    car_paint_finish(rel,top,s);
    if (v_room.y < 0.) s.rough = max(s.rough,min(.63,spray));
    if (F.wet.y > .1 && near_ > 0.) beads(near_*min(1.,F.wet.y*1.3),s);
}
// A point of a pane in its own plane: windscreens and rear windows slope.
vec2 on_pane(vec3 c, uint which) {
    return which > 1u ? c.zy : vec2(c.x,c.y*.7+(which == 0u ? -.7 : .7)*c.z);
}
// The nearest blow to a point of the car, there; without one, the middle of the car at the height of its windows.
vec2 struck(uint row, vec3 c, uint which) {
    vec3 p = vec3(which < 2u ? 0. : c.x,560.,which < 2u ? c.z : hurts[row].at.w);
    float best = 1e9;
    for (uint i=0u;i<min(hurts[row].broken.y,8u);++i) {
        vec3 d = hurts[row].dent[i].xyz;
        float r = length(d-c);
        if (r < best) { best = r; p = vec3(d.x,max(d.y,480.),which < 2u ? c.z : d.z); }
    }
    return on_pane(p,which);
}
// White lines through a pane that has had a knock: 0 clear .. 1.
float crazed(vec2 e, float much) {
    float r = length(e), a = atan(e.y,e.x)*(13./6.28318);
    float ray = abs(fract(a+.45*noise(vec2(floor(a)*7.1,r*.013)))-.5)*r*.48, ring = abs(fract(r*.021+.35*noise(vec2(floor(a)*3.7,5.)))-.5)*47.;
    float w = clamp(fwidth(r),.5,6.);
    float web = max(smoothstep(1.+w,.3,ray),smoothstep(1.+w,.3,ring)*smoothstep(520.,60.,r)*.8);
    vec2 g = e*.055+noise(e*.03)*1.7;
    vec2 f = abs(fract(g)-.5);
    web = max(web,much*smoothstep(.40,.5,max(f.x,f.y))*.75);
    return clamp(web*.8+.22*much+.35*smoothstep(90.,0.,r),0.,1.);
}
// Side and rear windows, windscreens: added over what stands behind.
vec4 pane(vec3 rel, vec3 n) {
    if (F.shattered[1].w>0.) {
        vec3 world=F.cam.xyz+rel;
        for (int j=0;j<64;j+=2) {
            vec4 b=F.shattered[j+1];
            if (b.w<=0.) break;
            vec4 a=F.shattered[j];
            if (world.y<a.z || world.y>a.w+3.) continue;
            vec2 q=world.xz-a.xy;
            float u=dot(q,b.xy)*b.z;
            if (u>=-.008 && u<=1.008 && length(q-u*b.xy)<b.w) discard;
        }
    }
    if (v_uv.y > 3.) return car_pane_finish(rel,n,0.,false);
    bool cover = v_uv.x > 1.5;                                   // the clear cover of a lamp: hardly any of the light stays in it
    float white = 0.;
    if (v_kind == 4u && v_room.z > .5 && !cover) {
        uint row = uint(v_room.z+.5)-1u, which = uint(v_room.w+.5)&7u, state = hurts[row].broken.x>>(2u*which)&3u;
        vec3 c = v_tex;
        vec2 e = on_pane(c,which)-struck(row,c,which);
        // GUNS. The second strike leaves crumbs on the rubber.
        if (state >= 2u) {
            if (noise(e*.11)*.6+noise(e*.027+9.)*.4 > .24) discard;
            white = .5;
        } else if (state != 0u) white = crazed(e,state >= 2u ? 1. : 0.);
    }
    return car_pane_finish(rel,n,white,cover);
}
)GLSL";
const char* const mesh_fs = CITY_FOLIAGE R"GLSL(
void main() {
    vec3 rel = v_rel, n = normalize(v_n);
    vec3 e1 = dFdx(v_rel), e2 = dFdy(v_rel), facet = cross(e1,e2);       // of the triangle itself; not inside a branch
    vec2 g1 = dFdx(v_uv), g2 = dFdy(v_uv);
    facet /= max(length(facet),1e-9);
    Surf s = Surf(vec3(.5),n,.8,0.,v_ao,0.,vec3(0.),0.);
    vec3 tint = rgb8(v_tint);
    uint m = v_mat;
    vec3 flat_n = to_world(n);
#ifdef CLEAR
    if (F.wet.y > .1 && v_uv.y <= 3. && length(rel) < 5200.) {     // drops on the glass
        beads((1.-smoothstep(1500.,5200.,length(rel)))*min(1.,F.wet.y*1.3),s);
        flat_n = to_world(s.n);
    }
    vec4 cp = pane(rel,flat_n);
    if (no_number(cp.rgb)) cp.rgb = vec3(0.);
    if (F.field.w > 0.) cp.rgb = developed(cp.rgb*F.field.w);
    float cd = length(rel), cfar = air_way(cd,2.*F.cam.y+rel.y+5120.,F.thin);
    if (F.year.y > .02) cfar *= banks(rel,cd);
    float cfade = mix(1.,air_left(cfar,F.thin)*(1.-smoothstep(.86*F.air.y,.98*F.air.y,cd)),F.mist.a);
    cp.rgb = mix(F.mist.rgb*cp.a,cp.rgb,cfade);
    oColour = cp;
    return;
#endif
    uint flags = uint(material[m].b.a), kind = v_kind, own = v_kind == 1u ? uint(v_room.x+.5) : 0u;
    if (v_kind==1u && v_room.w==2.) {
        float thread=noise(vec2(v_tex.y*.026+F.cam.w*8.,dot(v_tex.xz,vec2(.016,.031))));
        vec3 r=reflect(normalize(rel),flat_n);
        vec3 c=heavens(vec3(r.x,abs(r.y),r.z));
        if (F.was_by.w>.5) c=mix(c,textureLod(tWas,gl_FragCoord.xy*F.port.zw+.0021*flat_n.xy,0.).rgb,.65);
        oColour=finish(c*(.63+.64*thread)+vec3(.46,.53,.52)*pow(thread,5.)*(1.-.9*F.hour.x),rel);
        return;
    }
    bool within = (own & 0x2800u) == 0x2800u;                  // the inside of the liner (ocean.py)
    if (within) burning = F.ship.x;
#if !defined(LEAVES) && !defined(WINDOWS) && !defined(SPECIAL) && !defined(DENTS) && !defined(FILM)
    // Material 62 belongs to the plain pass. Keep its mirror out of Special.
    bool baySand=m==62u && v_kind==1u &&
        all(lessThan(abs((F.cam.xz+rel.xz)-vec2(352.,64.)*1024.),vec2(24.,64.)*1024.));
    if (baySand && v_uv.y>1.35060 && v_uv.y<1.35255) {
        int kind_=int(round((v_uv.y+8.)*(65535./16.)))-38300;
        vec2 q=(F.cam.xz+rel.xz)/434.;
        float fleck=noise(q*82.)-.5;
        float speck=noise(q*29.)-.5;
        float patina=.69+.46*fleck+.33*speck;
        if (kind_==4) {
            float bark=noise(q*vec2(85.,9.)+.5*speck);
            patina*=.4+.85*bark;
        }
        s.c=tint*patina*mix(.42,1.,smoothstep(.47,.91,v_ao));
        s.rough=kind_==4 ? .78 : .39;
        s.n=normalize(flat_n+vec3(fleck*.31,0.,speck*.22));
        if (kind_==6) {
            s.c*=vec3(.45,.53,.59);
            s.rough=.12;
            s.emit=heavens(reflect(normalize(rel),s.n))*.18;
        }
    } else if (baySand && v_uv.y>4.2 && v_uv.y<7. && F.coast[0].z>.5) {
        foreshore(F.cam.xyz+rel,rel,flat_n,s);
    } else
#endif
    {
    if (v_kind == 4u) kind = 1u;
    // One program for everything keeps the card holding room for a shop's shelves on every brick. So there is one for the
    // plain materials (PLAIN; DENTS with what a blow does to them), one for leaves and wares, one for windows, one for the rest.
#if !defined(PLAIN) && !defined(WINDOWS) && !defined(SPECIAL)
#ifndef LEAVES
    if ((flags & 1u) != 0u && (kind == 1u || (kind == 0u && v_room.w == 3.)))
#endif
    {                                                          // leaves, blossoms, tree ground and wares are cut out of a picture
        if (v_kind == 0u && dot(v_rel,v_rel) > (abs(v_n.y) < .5 ? 64500.*64500. : 17000.*17000.)) discard;
        vec4 c = F.count.w != 0u ? texture(tColour,vec3(v_uv.x,1.-v_uv.y,material[m].a.x)) : vec4(material[m].b.rgb,step(dot(v_uv-.5,v_uv-.5),.2));
        float sp = v_kind == 1u ? v_room.z : 0.;
        bool ages = sp > .5;
        bool is_tg = size[13].z >= 0. && m == uint(size[13].z+.5);
        float turns = .5;
        int what = 1;
        if (is_tg && F.count.w != 0u) { if (!tree_ground_keep(c.a)) discard; }
        else if (m == uint(size[0].z) && F.count.w != 0u) { what = foliage(c.a,tShape,sp,turns); if (what == 0) discard; }
        else if (v_kind == 0u) {
            float f0 = abs(v_n.y) < .5 ? 42000. : 10500., f1 = abs(v_n.y) < .5 ? 64000. : 16800.;
            float fade = smoothstep(f0,f1,length(v_rel));
            if (F.count.w == 0u || c.a < .33 || fade > fract(dot(floor(gl_FragCoord.xy),vec2(.754878,.56984)))) discard;
        } else if (c.a < .5) discard;
        bool wares = (flags & 32768u) != 0u;                    // a picture of things, with their relief (market_paint.py)
        if (is_tg) {
            s.c = c.rgb*material[m].b.rgb;
            if (v_uv.y > .5 && v_uv.x < .5) s.c = mix(vec3(dot(s.c,vec3(.3,.55,.15))),s.c,.62)*vec3(.62,.56,.52);   // fallen leaves go dull
            if (v_uv.y > .5 && v_uv.x >= .5) s.c = vec3(1.,.58,.74)*(.64+.58*c.r);
            vec4 r = texture(tShape,vec3(v_uv.x,1.-v_uv.y,material[m].a.x));
            s.rough = r.z; s.ao *= r.w;
            if (v_uv.y <= .5 && v_uv.x < .5) s.metal = .35;     // cast-iron tree grating
            float turn_t = sign(g1.x*g2.y-g2.x*g1.y);
            vec3 a = (e1*g2.y-e2*g1.y)*turn_t, b = (e2*g1.x-e1*g2.x)*turn_t;
            if (v_kind == 1u) { a = to_local(a); b = to_local(b); }
            vec2 q = r.xy*2.-1.;
            if (dot(a,a) > 0. && dot(b,b) > 0.) s.n = normalize(n*sqrt(max(.08,1.-dot(q,q)))+normalize(a)*q.x+normalize(b)*q.y);
            else s.n = n;
        } else if (m == 51u && v_room.y == -6.) {             // JOY bloom
            s.c = sp > .5 ? vec3(.065,.038,.047) : c.rgb; s.n = n; s.rough = .88; thin = 1.;
        } else if (what == 2) {
            vec3 bark_tw = vec3(.048,.038,.028)*(.76+.48*v_ao);
            s.c = mix(bark_tw,min(c.rgb,vec3(.09,.08,.06))*.85,smoothstep(.15,.65,F.leaf.x)*.45);
            s.n = n; s.rough = .93; thin = 1.;
        } else if (wares) {
            s.c = c.rgb;
            if (v_kind == 0u && v_room.z > .5 && abs(flat_n.y)<.1) {
                // Unlit mullions and masonry. Transmit light through the
                // leaded panes or obscured glass of the old stair and bath.
                vec2 p = vec2(v_uv.x,1.-v_uv.y)*1024.;
                bool small = v_room.z>1.5;
                bool stair = small ? p.x>256. : p.x<300.;
                vec2 centre = small ? (stair ? vec2(384.,895.) : vec2(128.,858.))
                                    : (stair ? vec2(145.,767.) : vec2(853.,207.));
                vec2 halfpane = small ? (stair ? vec2(22.,98.) : vec2(57.,65.))
                                      : (stair ? vec2(59.,204.) : vec2(68.,126.));
                vec2 q = abs((p-centre)/halfpane);
                float pane = 1.-smoothstep(.94,1.,max(q.x,q.y));
                float through = smoothstep(.022,.27,c.g);
                s.emit += vec3(1.,.66,.32)*pane*through*lit_up()*(stair ? .7 : .42);
            }
            s.n = n; s.rough = mix(1.,.62,smoothstep(.05,.5,dot(flat_n,normalize(-rel))));
            if (F.count.w != 0u) {
                vec4 r = texture(tShape,vec3(v_uv.x,1.-v_uv.y,material[m].a.x));
                s.rough = r.z; s.ao *= r.w;
                float turn_t = sign(g1.x*g2.y-g2.x*g1.y);
                vec3 a = (e1*g2.y-e2*g1.y)*turn_t, b = (e2*g1.x-e1*g2.x)*turn_t;
                if (v_kind == 1u) { a = to_local(a); b = to_local(b); }
                vec2 q = r.xy*2.-1.;
                if ((v_kind == 4u || v_kind == 0u || v_kind == 1u) && dot(a,a) > 0. && dot(b,b) > 0.) s.n = normalize(n*sqrt(max(.05,1.-dot(q,q)))+normalize(a)*q.x+normalize(b)*q.y);
            }
        } else if (what == 3) {                                 // photographic cherry & hawthorn May blossom clusters
            vec3 blush = sp==5. ? mix(vec3(.97,.28,.46),vec3(1.,.81,.84),rnd(v_seed+44u)) : vec3(1.,.98,.84);
            float under = smoothstep(-.70,.42,flat_n.y);
            s.c = blush*(.60+.80*c.g+.23*turns)*(.72+.28*under)*(.60+.40*v_ao)*mix(1.,.48,F.hour.x);
            s.ao = clamp(v_ao*(.58+.42*under),.24,1.);
            s.n = n; s.rough = .76; thin = 1.;
            float against = pow(max(0.,dot(normalize(rel),F.sun.xyz)),2.4);
            float thru = max(0.,-dot(flat_n,F.sun.xyz));
            s.emit = s.c*mix(vec3(1.,.95,.90),F.disc.rgb,F.disc.w)*(.52*against+.35*thru)*F.sun.w*(1.-.78*grey())*smoothstep(.18,.90,v_ao)*.65;
        } else {
            // Many greens from tree to tree, clump to clump, and leaf to leaf; inside and underside darker.
            float tr = rnd(v_seed+17u), tr2 = rnd(v_seed+23u);
            vec3 tree_hue = mix(vec3(.76,.86,.72),vec3(1.02,.96,.72),tr)*(.80+.28*tr2);
            float cl = noise(v_tex.xz*.0017+v_tex.y*.0012+float(v_seed & 255u)*.37);
            vec3 clump_hue = mix(vec3(.76,.86,.78),vec3(1.08,1.02,.76),cl);
            vec3 base_leaf = what == 4 ? vec3(.17,.25,.065)*(.68+.62*dot(c.rgb,vec3(.3,.5,.2))) : c.rgb;
            s.c = base_leaf*material[m].b.rgb*tint*tree_hue*clump_hue*(.80+.34*turns);
            if (!ages) {                                        // evergreen garden hedges & beds: deep dark privet matching hedge body
                s.c *= vec3(.38,.46,.34);
            }
            float aut = ages ? clamp(v_room.y*1.36+.66*(turns-.65),0.,1.) : 0.;
            if (ages) {
                vec3 gold = sp==5. ? vec3(5.2,.28,.17) : sp==2. ? vec3(2.5,2.34,.17) :
                            sp==4. ? mix(vec3(5.,2.25,.06),vec3(5.,.74,.04),tr) :
                            sp==9. || sp==6. ? vec3(3.65,.84,.25) : vec3(3.95,3.08,.14);
                s.c *= mix(vec3(1.38,1.50,.90),vec3(.72,.84,.68),smoothstep(119.,188.,F.year.w));
                s.c = mix(s.c,gold*dot(s.c,vec3(.24,.66,.10)),aut);
            }
            float under = smoothstep(-.75,.45,flat_n.y);
            s.c *= (.54+.46*under)*(.42+.58*v_ao);
            s.ao = clamp(v_ao*(.48+.52*under),.15,1.);
            thin = 1.;
            s.n = n; s.rough = mix(1.,.68,smoothstep(.05,.5,dot(flat_n,normalize(-rel))));
            // Light coming through leaves against the sun (backlit translucency).
            float against = pow(max(0.,dot(normalize(rel),F.sun.xyz)),2.6);
            float thru = max(0.,-dot(flat_n,F.sun.xyz));
            vec3 glow_tint = mix(vec3(1.06,1.28,.26),vec3(1.55,1.10,.22),aut);
            float sun_vis = F.sun.w*(1.-.80*grey())*smoothstep(.18,.90,v_ao)*(.42+.58*under)*(ages ? 1. : .18);
            s.emit = s.c*mix(glow_tint,F.disc.rgb,F.disc.w)*(.56*against+.32*thru)*sun_vis*.82;
        }
    }
#endif
)GLSL" R"GLSL(
#if !defined(PLAIN) && !defined(LEAVES) && !defined(SPECIAL)
#ifndef WINDOWS
    else if (m == M_GLASS || m == M_SHOP)
#endif
    {
        // One interior shader call for facades and fitted panes. Inlining two
        // copies of the shop interior exceeded the driver's instruction limit.
        if (v_kind == 2u || (kind == 1u && v_uv.x > -6. && v_kind != 4u)) {
            vec2 at,span;
            uint key;
            int trade;
            vec3 tint;
            if (v_kind == 2u) {
                at=v_uv; span=v_room.xy; key=v_seed;
                trade=v_tint==0x01000000u?26:trade_of(v_seed);
                tint=(v_tint>>24)==0u?-rgb8(v_tint)-.01:vec3(1.);
            } else {
                vec2 w=floor(v_uv);
                at=v_uv-w; span=vec2(1300.,1200.);
                key=v_seed^(uint(w.x+8.)*7919u+uint(w.y+8.)*104729u);
                trade=int(rnd(key)*4.99);
                bool hall=v_kind==1u && m==M_GLASS && fwidth(rel.y)>1800.*fwidth(v_uv.y);
                tint=hall ? vec3(-.20,-.23,-.24) : vec3(1.);
            }
            glass(at,span,rel,key,m==M_SHOP,trade,tint,s);
        }
        else if (kind == 0u && m == M_GLASS && abs(flat_n.y)<.02 &&
                 all(lessThan(abs(v_uv-2.5),vec2(.501)))) {
            // Obscured glass in a fitted side casement. A lit landing after dusk.
            vec2 st = v_uv-2.;
            vec3 reflected = reflect(normalize(rel),flat_n);
            float f = .12+.60*pow(1.-abs(dot(normalize(rel),flat_n)),4.);
            float lamp = lit_up()*(.16+.39*smoothstep(.1,.9,st.y));
            vec3 inside = vec3(.028,.035,.034)+lamp*vec3(1.,.69,.35);
            s.emit = mix(inside,heavens(vec3(reflected.x,abs(reflected.y),reflected.z)),f);
            s.c = vec3(.025,.035,.038); s.rough = .26;
        }
        else if (kind == 1u && v_uv.x > -6.) {
            vec2 w = floor(v_uv);
            // moving carriages, ferry & ships: dark framed tinted glass by day, warm lit saloon after dark
            vec3 v = normalize(rel), r = reflect(v,flat_n);
            float f = .05+.95*pow(max(0.,1.-abs(dot(v,flat_n))),5.);
            bool lit = (uint(v_room.x)&64u) != 0u;
            vec2 uvf = v_uv-w;
            float rim = step(min(min(uvf.x,1.-uvf.x),min(uvf.y,1.-uvf.y)),.045);
            float seat = smoothstep(.46,.38,uvf.y)*.50;
            vec3 inside = lit ? vec3(1.,.86,.56)*(.58+.38*uvf.y)*(1.-seat*.50) : vec3(.04,.05,.06)*(1.-seat*.35);
            s.c = mix(inside*.25,vec3(.06,.07,.08),rim); s.rough = mix(.08,.45,rim); s.mirror = mix(-.32,0.,rim);
            s.emit = (inside + heavens(vec3(r.x,abs(r.y),r.z))*f*.24*(1.-.65*F.hour.x))*(1.-rim);
        }
        else {
            vec3 v = normalize(rel), r = reflect(v,flat_n);
            float f = .05+.95*pow(max(0.,1.-abs(dot(v,flat_n))),5.);
            if (kind == 1u && abs(flat_n.y) < .35 && v_tex.y > 1100.) {
                vec3 wp = F.cam.xyz+rel;
                float h_ = clamp((wp.y-2200.)/3600.,0.,1.);
                float depth_ = .78+.22*noise(wp.xz*.0018+wp.yy*.0012);
                vec3 hall_ = mix(vec3(.06,.052,.045),vec3(.13,.10,.078),1.-h_)*(1.-.68*F.hour.x)
                           + vec3(1.,.70,.36)*(.18+.52*(1.-h_))*depth_*lit_up();
                s.emit = mix(hall_,heavens(vec3(r.x,abs(r.y),r.z)),clamp(f*.65+.06,0.,.72));
            } else if (kind == 1u && abs(flat_n.y) < .35) {
                vec3 booth_ = vec3(.04,.045,.05)*(1.-.75*F.hour.x)+vec3(.24,.17,.08)*(.35+.65*smoothstep(220.,920.,v_tex.y))*lit_up();
                s.emit = mix(booth_,heavens(vec3(r.x,abs(r.y),r.z)),clamp(f*.70+.08,0.,.82));
            } else s.emit = mix(vec3(.04,.05,.055)*(1.-.8*F.hour.x),heavens(vec3(r.x,abs(r.y),r.z))*(v_kind == 4u ? .35 : 1.),f+.09);
            s.c = vec3(0.); s.rough=.1;
        }
        if (v_kind==0u && flat_n.y>.96 && m==M_GLASS) {
            vec3 p=F.cam.xyz+rel;
            vec2 rings=rainRings(p.xz/434.,F.cam.w,F.wet.x);
            float still=smoothstep(.12,.48,noise(p.xz*.007)+.27*noise(p.xz*.041));
            s.n=normalize(vec3(rings.x,1.,rings.y));
            s.c=vec3(.046,.041,.034)*(.51+.48*still);
            s.rough=mix(.17,.029,still);
            s.mirror=-.92;
            s.emit=length(rings)*vec3(.43,.49,.55)*(1.-.76*F.hour.x);
        }
        n = s.n; flat_n = s.n;
        oColour = finish(light(s,rel,flat_n),rel);
        return;
    }
#endif
#if !defined(LEAVES) && !defined(WINDOWS)
#if !defined(PLAIN) && !defined(SPECIAL)
    else
#endif
    {
        // Paint only what takes paint; brick on a prop stays brick.
        bool takes = kind != 1u || (flags & 2u) != 0u || v_tint == 0xFFE4ECF0u || v_room.y > .5;
        if (kind==0u && (m==34u || m==29u || m==31u || m==32u) && v_uv.y>-7.5) takes=false;
        pick(m,v_tex,n,takes?tint:vec3(1.),s);
        if (m == 37u && v_kind == 1u) {                        // tree bark: furrows, species pattern, dark foot, north moss
            float sp = floor(v_room.z+.5);
            float seedf = float(v_seed & 255u)*.37;
            s.c *= .60+.52*s.ao;                               // deepen bark furrows
            if (abs(sp - 3.) < .5) {                           // silver birch: white papery bark, horizontal lenticels, dark craggy foot
                // Q-FACES: broken lenticels around the trunk, finer than the peeling sheets.
                vec2 bark = vec2(v_tex.x+.72*v_tex.z,v_tex.y)+seedf;
                vec2 crossBark = vec2(v_tex.z-.72*v_tex.x,v_tex.y)+seedf;
                float rind = noise(crossBark*vec2(.041,.016));
                float b_up = smoothstep(52.,510.,v_tex.y+320.*(rind-.5));
                float detail = 1.-smoothstep(700.,2800.,length(rel));
                float paper = .79+.25*rind+.13*detail*(noise(bark*vec2(.12,.44))-.5);
                float lent = smoothstep(.73,.91,noise(bark*vec2(.064,.52)+rind*1.3));
                vec3 white_b = mix(vec3(.57,.535,.475)*paper,vec3(.065,.047,.033),lent*.83*detail);
                s.c = mix(s.c*vec3(.66,.59,.53),white_b,b_up);
                s.rough = mix(.92,.78,b_up);
            } else if (abs(sp - 2.) < .5) {                    // London plane: flaking mottled cream, olive and grey camo plates
                float pl = noise(vec2((v_tex.x+v_tex.z)*.0052,v_tex.y*.0036)+seedf)*.68+noise(vec2((v_tex.x-v_tex.z)*.015,v_tex.y*.011))*.32;
                vec3 plate_c = pl > .60 ? vec3(.34,.31,.23) : pl > .42 ? vec3(.17,.19,.13) : vec3(.085,.080,.068);
                s.c = mix(s.c*.85,plate_c*(.78+.36*s.ao),.66*smoothstep(180.,680.,v_tex.y));
            } else if (abs(sp - 5.) < .5) {                    // flowering cherry: dark reddish-grey bark with horizontal lenticels
                float lent = smoothstep(.62,.88,noise(vec2((v_tex.x+v_tex.z)*.012,v_tex.y*.072+seedf)));
                s.c = mix(s.c*vec3(.92,.68,.60),vec3(.24,.15,.11),lent*.52);
                s.rough = mix(.82,.64,lent);
            } else {                                           // lime, sycamore, hawthorn, willow: deep English hardwood bark
                s.c *= mix(vec3(.68,.64,.58),vec3(.96,.88,.76),rnd(v_seed+19u));
            }
            float foot = 1.-smoothstep(35.,640.,v_tex.y);      // darker damp root collar at the foot
            s.c *= 1.-.48*foot;
            s.ao *= 1.-.32*foot;
            float north = smoothstep(-.05,.62,flat_n.z);       // moss on the north (+z) side, creeping round NW/NE
            float mh = (1.-smoothstep(1050.,2400.,v_tex.y))*smoothstep(12.,120.,v_tex.y);
            float mn = noise(vec2((v_tex.x+v_tex.z)*.014,v_tex.y*.010)+seedf)*.65+noise(vec2(v_tex.x*.048,v_tex.y*.038))*.35;
            float moss = north*mh*smoothstep(.28,.66,mn+.25*(1.-s.ao))*(.55+.45*rnd(v_seed+29u));
            if (abs(sp-3.) < .5) moss *= .19*(1.-smoothstep(40.,255.,v_tex.y)); // Q-FACES
            s.c = mix(s.c,vec3(.072,.145,.034)*(.72+.56*mn),moss*.88);
            s.rough = mix(s.rough,.95,moss);
        }
        if (kind == 0u) roadFinish(m,v_tex,v_uv,rel,s);
        if (v_room.w<0. && m==68u) {                          // tabby guard hairs, in the coat's own axes
            vec2 fur = vec2(v_tex.x+.79*v_tex.z+.006*v_tex.y*v_tex.y, v_tex.y-.23*v_tex.z);
            float grain = noise(fur*vec2(1.1,.19))-.5;
            s.c *= .93+(1.-smoothstep(1100.,2600.,length(rel)))*(.55*grain+.27*(noise(fur*vec2(.33,.09))-.5));
        }
)GLSL" R"GLSL(
        if (v_kind == 2u && v_room.w < -1.) {
            // Project the mist onto its backing wall. A discarded cutout
            // would still write a rectangular hole in the solid depth pass.
            vec2 q = (v_tex.xy-vec2((v_room.z+.89)*v_room.x,974.-32768.-v_room.w))/vec2(206.,354.);
            float winter = 1.-smoothstep(54.,94.,F.year.w)+smoothstep(294.,332.,F.year.w);
            if (winter > 0. && abs(q.x)<.5 && q.y > 0. && q.y < 1.) {
                float plume = noise(vec2(q.x*3.+rnd(v_seed)*25.,q.y*3.-F.cam.w*1.8));
                float x = abs(q.x-.13*q.y*sin(q.y*3.-F.cam.w));
                float mist = winter*(1.-smoothstep(.03,.105+.27*q.y,x))*(1.-q.y)*plume;
                s.c = mix(s.c,vec3(.50,.52,.52),mist*.72);
            }
        }
        if (v_kind == 2u && v_tint == 0xFF414142u) s.c *= .13;
        bool chunk_wall = v_kind == 0u && abs(flat_n.y) < .35 &&
                          ((m >= 7u && m <= 14u) || (m >= 79u && m <= 82u));
        bool flank = v_kind == 1u && v_room.y == 2. && abs(flat_n.y) < .1;
        if (v_kind == 2u || v_kind == 3u || chunk_wall || flank)
            weathered(F.cam.xyz+rel,flat_n,m,v_tint,chunk_wall || flank,s);
        if (v_kind==2u && v_room.w==-.5)
            wall_traces(uint(v_room.z),v_uv,v_room.xy,v_room.z,s);
        if (flank) {
            // At street distance the mortar is below a pixel. Preserve the
            // broader variation between firings in a run of stock brick.
            vec2 wall = vec2(dot(v_tex.xz,vec2(-n.z,n.x)),v_tex.y);
            float batch = noise(wall/vec2(1300.,860.)+float(v_seed&63u));
            float rain = noise(wall/vec2(105.,1240.));
            s.c *= mix(.94,1.32,batch)*mix(.85,1.12,rain);
            if (m >= 7u && m <= 10u)
                s.c = mix(s.c,vec3(.53,.437,.335),.21+.16*batch);
            if (v_room.z>0.)
                wall_traces(uint(v_room.z),v_uv*5300.,vec2(5300.),v_room.z+float(v_seed&255u),s);
        }
        if (v_kind == 2u && v_uv.y >= 99.0)
            shops2_front_wood(F.cam.xyz+rel,flat_n,v_seed,v_uv,s);
        if (m == uint(origin.x))
            shops2_fabric_weather(F.cam.xyz+rel,flat_n,s);
        day_geom_contact(F.cam.xyz+rel,rel,flat_n,s);
#ifndef PLAIN
        if ((flags & 128u) != 0u) {                              // a colour of its own, packed into the corner
            uint c = uint((v_uv.x+8.)*(65535./16.)+.5);
            s.c = rgb8((c>>11)*255u/31u | ((c>>5)&63u)*255u/63u<<8 | (c&31u)*255u/31u<<16);
            bool seat = v_uv.y >= 2. && v_uv.y < 3.;             // seats and linings: the lamp inside lights them
            if (v_uv.y >= 3.) s.c = mix(s.c,tint*.55,smoothstep(1500.,6000.,length(rel)));    // shut lines
            s.metal = v_uv.y > 1. && v_uv.y < 2. ? .85 : 0.; s.rough = fract(v_uv.y);
            car_trim_finish(rel,tint,s);
            if (seat && (uint(v_room.x)&64u) != 0u) {
                bool tube = s.c.r > .65 && s.c.g > .65 && s.c.b > .55;
                s.emit = tube ? vec3(1.,.94,.78)*2.4 : s.c*vec3(1.,.88,.66)*.95;
            }
            if (s.rough < .2) { if (s.metal == 0.) lacquer(rel,v_tint>>24|0xF0u,s); s.mirror = -1.; }
        }
        if ((flags & 64u) != 0u) lacquer(rel,v_tint>>24,s);
        if ((flags & 512u) != 0u) {
            uint lit = uint(v_room.x);
            if (v_room.z > .5 && kind == 1u && (hurts[uint(v_room.z+.5)-1u].broken.x>>(12u+(uint(v_room.w+.5)>>3))&1u) != 0u) {    // smashed: a dark hole with an edge of colour
                lens(uint(v_uv.x+.5),0u,s);
                s.c *= mix(.06,.7,step(.62,noise(v_tex.xy*.11+v_tex.zz*.09)));
                s.emit = vec3(0.); s.rough = .7; s.mirror = 0.;
            } else lens(uint(v_uv.x+.5),lit,s);
        }
#endif
#if !defined(PLAIN) || defined(DENTS)
        if (v_kind == 4u && v_room.z > .5) {                     // crumpled sheet metal: its facets, creases, paint gone
            uint row = uint(v_room.z+.5)-1u;
            vec3 c = v_tex;
            float much = crumple(row,c).w;
            if (much > .01) {
                vec3 f = facet;
                if (dot(f,s.n) < 0.) f = -f;
                vec3 q = c*.045;
                vec3 crease = vec3(noise(q.yz),noise(q.zx+7.),noise(q.xy+13.))-.5;
                s.n = normalize(mix(s.n,f,min(.85,much*1.5))+crease*much*.9);
                float bare = smoothstep(.45,.85,much*(.55+.9*noise(c.xy*.09+c.zz*.07)));
                s.c = mix(s.c,vec3(.27,.27,.28)*(.6+.6*noise(c.yz*.3)),bare*.75);
                s.rough = mix(s.rough,.5,min(1.,much*1.2));
                s.mirror *= 1.-.55*much;
                s.ao *= 1.-.35*much;
            }
            for (uint i=0u;i<min(hurts[row].broken.y,8u);++i) {
                vec4 d = hurts[row].dent[i];
                if (d.w >= 40.) continue;
                vec3 v = c-d.xyz, axis=hurts[row].way[i].xyz;
                float r = length(v-axis*clamp(dot(v,axis),-36.,76.));
                if (r > d.w) continue;
                r *= .9+.2*noise(c.xy*.37+c.z*.12);
                s.c = mix(vec3(.004),mix(vec3(.45,.45,.46),s.c,smoothstep(6.,d.w*.6,r)),smoothstep(4.,5.,r));
                s.mirror *= smoothstep(6.,d.w,r);
                s.rough = mix(.6,s.rough,smoothstep(6.,d.w,r));
            }
        }
#endif
#ifndef PLAIN
        if ((flags & 1024u) != 0u) {
            plate(s);
            float code = floor(v_uv.y+4.);
            if (code == 4. || code == 6. || code == 7.) lacquer(rel,v_tint>>24,s);
        }
        if ((flags & 256u) != 0u) { s.c = vec3(.012,.014,.014); s.rough = .08; s.mirror = -1.2; }
        if ((flags & 4u) != 0u && v_kind == 0u) marks(v_uv,v_tex,4.,s);
        if ((flags & 8u) != 0u) water(rel,F.cam.xyz+rel,s);
        if (m == M_SIGN) {
            shops2_sign_shade(hash(v_seed)%64u,v_uv,tint,rel,s);
        }
        // Printed atlas sheets addressed per Thing via v_tint: byte0=layer, byte1=cell, byte2=cols|(rows<<4), byte3=wear.
        if ((flags & 16u) != 0u && v_uv.y < -7.0 && v_uv.x < -.001 && (v_tint >> 8) == 0xfefdfcu) {
            // South Parade. Numbered enamel, brass and shiplap share a base layer.
            vec2 q = vec2(v_uv.x + 8., (v_uv.y + 7.95)/.9);
            float layer = float(v_tint & 255u) + floor(q.x);
            s.c = textureGrad(tArt,vec3(fract(q.x),q.y,layer),dFdx(q),dFdy(q)).rgb;
            s.rough = q.x < 5. ? .79 : .39;
            if (v_seed == 0x4d495354u && v_tex.y > 2.43*434.)
                s.emit = display_light()*vec3(.81,.57,.33)*s.c;
        } else if ((flags & 16u) != 0u && v_uv.y < -7.0) {
            float slot_f = floor(max(v_uv.x,0.)*.5);
            vec2 p = clamp(vec2(v_uv.x-slot_f*2.,(v_uv.y+7.95)/.90),0.,1.);
            float layer = float(v_tint & 255u);
            uint cols = max(1u,(v_tint>>16)&15u);
            uint rows = max(1u,(v_tint>>20)&15u);
            uint ncells = max(1u,cols*rows);
            uint cell = ((v_tint>>8)&255u)%ncells;
            float wear = float((v_tint>>24)&255u)/255.;
            if (slot_f > .5) {
                cell = (cell+1u+(hash(v_seed^uint(int(v_tex.x*2.))^uint(int(v_tex.z*2.))*31u)%max(1u,ncells-1u)))%ncells;
                wear = min(1.,wear+.42);
            }
            vec2 g = vec2(float(cols),float(rows));
            vec2 q = (vec2(float(cell%cols),float(cell/cols))+mix(vec2(.022),vec2(.978),vec2(p.x,1.-p.y)))/g;
            s.c = F.art.z > .5 && layer < float(textureSize(tArt,0).z)
                ? textureGrad(tArt,vec3(q,layer),.67*dFdx(p)/g,.67*dFdy(p)/g).rgb
                : vec3(.72,.68,.60);
            float streak = noise(vec2(p.x*14.+float(v_seed&255u),p.y*2.4))*(1.-p.y*.6);
            float wash = wear*(.09+.20*streak);
            float lum = dot(s.c,vec3(.299,.587,.114));
            s.c = mix(s.c,vec3(lum*.84+.05,lum*.80+.04,lum*.72+.03),wash);
            s.rough = wear < .02 ? .32 : mix(.66,.88,wear);
            if (v_room.y == -4.) { s.c = stripPaint(); s.rough = .37; }
        } else if ((flags & 16u) != 0u && v_uv.y < -.001) {
            vec2 q = vec2(v_uv.x+7.,-v_uv.y);
            float layer = 60.+floor(q.x)+14.*floor(q.y);
            if (q.x < 0.) { // Quay material strips, outside the ordinary poster grid
                q.x = (q.x+1.)*7.;
                layer = 140.+floor(q.x)+7.*floor(q.y);
            }
            s.c = F.art.z > .5 && layer < float(textureSize(tArt,0).z) ? textureGrad(tArt,vec3(fract(q),layer),.67*dFdx(q),.67*dFdy(q)).rgb : vec3(.65,.58,.43);
            s.rough = .72;
        } else if ((flags & 16u) != 0u) {                        // posters (bus flanks use landscape cells 16..31 without repeats)
            uint slot = uint(floor(max(v_uv.x,0.)));
            bool bus_ad = v_kind == 4u && abs(v_tex.x) < 620. && v_tex.y > 900.;
            uint k = bus_ad ? 16u+(hash(v_seed)+slot*5u)%16u : hash(v_seed+slot)%16u;
            vec2 q = vec2(fract(v_uv.x),1.-v_uv.y);
            s.c = F.count.w != 0u ? texture(tPosters,(vec2(k%8u,k/8u)+clamp(q,.01,.99))/vec2(8.,4.)).rgb : vec3(.6,.3,.2);
            if (bus_ad) {
                vec2 e = min(q,1.-q);
                float rim = step(min(e.x*2.2,e.y),.038);
                s.c = mix(s.c,vec3(.05,.055,.06),rim);
                s.rough = mix(.36,.52,rim);
            }
            float h24 = F.hour.w < 12. ? F.hour.w+24. : F.hour.w;
            float post_dim = mix(.22,.50,clamp(1.-smoothstep(23.2,24.0,h24)+smoothstep(30.5,31.5,h24),0.,1.));
            s.emit = s.c*F.hour.z*(bus_ad ? .20 : post_dim);
            if (v_room.y == -4.) { s.c = stripPaint(); s.emit = vec3(0.); s.rough = .37; }
        }
        if ((flags & 2048u) != 0u) {                      // church glass: 0 its outside, 1 its inside, 2 a floor it shines on
            float open_day = 1.-F.hour.x;
            if (v_uv.x > 1.5) {
                vec3 l = to_local(F.sun.xyz);
                vec3 q = v_tex+l*((sign(l.z)*v_uv.y*1736.-v_tex.z)/(abs(l.z) > .01 ? l.z : .01));
                vec3 c = texture(tColour,vec3(vec2(q.x,-q.y)*material[m].a.y,material[m].a.x)).rgb;
                vec2 t = v_tex.xz/300., g = fract(vec2(t.x+t.y,t.x-t.y)*.7071), e = min(g,1.-g);
                vec2 id = floor(vec2(t.x+t.y,t.x-t.y)*.7071);
                s.c = mix(vec3(.10,.095,.09),vec3(.40,.37,.31),mod(id.x+id.y,2.))*(.8+.4*noise(v_tex.xz*.02));
                s.c *= .6+.4*smoothstep(0.,.02,min(e.x,e.y));
                float beam = sunlight(rel,flat_n)*F.sun.w*(1.-grey());
                s.emit = (s.c*.6+.10)*c*7.*max(F.sun.y,0.)*beam;
                s.c *= 1.-.92*beam;                                 // the sun's white is spent in the glass
                s.rough = .38;
            } else if (v_uv.x > .5) {
                float beam = max(-dot(flat_n,F.sun.xyz),0.)*2.2*F.sun.w*(1.-grey());
                s.emit = s.c*(vec3(.85,.95,1.1)*open_day*1.1+vec3(1.3,1.1,.8)*beam+.01);
                s.c = vec3(.01);
            } else { s.emit = s.c*vec3(1.,.72,.42)*(F.disc.w > 0. ? F.cells.y : F.hour.z)*.55; s.c = s.c*.12+.015; s.rough = .22; }
        }
        if ((flags & 4096u) != 0u) {                     // sooty roof glass: bright from below, a dull mirror from above
)GLSL" R"GLSL(
            float grime = .75+.5*noise(v_tex.xz*.003+v_tex.y*.002);
            if (v_uv.x > .5 || flat_n.y < -.12) {
                s.emit = heavens(vec3(0.,1.,0.))*vec3(1.25,1.15,.95)*grime*.75;
                s.emit += vec3(1.,.9,.7)*F.sun.w*.16*grime*(1.-grey());
                s.c = vec3(.05);
            } else { s.c = vec3(.10,.11,.11)*grime; s.emit = vec3(1.,.70,.36)*F.hour.z*.16*grime; s.rough = .16; }
        }
        if ((flags & 8192u) != 0u) {                    // a ship's or landmark's window: dark glass by day, varied lit rooms by night
            vec3 v = normalize(rel), r = reflect(v,flat_n), wp = F.cam.xyz+rel;
            float f = .05+.95*pow(max(0.,1.-abs(dot(v,flat_n))),5.);
            bool liner = within || wp.x > 420.*S;
            vec3 glow_w = tint*(within ? burning : F.hour.z)*1.5*v_room.y;
            if (!liner && v_room.y > .5) {
                ivec3 rc = ivec3(floor(wp/vec3(1150.,1350.,1150.)));
                uint rid = hash(uint(rc.x+2048)*7919u^uint(rc.y+2048)*104729u^uint(rc.z+2048)*1299709u);
                float h24 = F.hour.w < 12. ? F.hour.w+24. : F.hour.w;
                bool lobby = wp.y < 1400.;
                float bed = lobby ? 25.5 : 21.8+3.8*rnd(rid+3u);
                float occ = lobby ? .92 : step(.42,rnd(rid+1u))*(1.-smoothstep(bed,bed+.5,h24));
                if (!lobby && h24 > 25.5 && h24 < 29.5 && rnd(rid+11u) < .06) occ = .45;
                vec2 loc = fract(vec2((abs(flat_n.x) > .5 ? wp.z : wp.x)/1150.,wp.y/1350.));
                float curt = 1.-.42*smoothstep(.28,.48,abs(loc.x-.5));
                float grad = .55+.45*smoothstep(.08,.85,loc.y);
                vec3 warm_t = mix(vec3(1.,.74,.42),vec3(1.,.90,.72),rnd(rid+7u));
                glow_w = warm_t*house_light()*occ*(lobby ? .78 : .68)*curt*grad;
            }
            s.emit = (within ? vec3(0.) : heavens(vec3(r.x,abs(r.y),r.z))*(f+.08))+glow_w;
            s.c = vec3(.01); s.rough = .1;
        }
        if ((flags & 16384u) != 0u) {                   // coals burning behind a grate
            float q = noise(v_tex.xy*.021+v_tex.zz*.017+F.cam.w*vec2(.05,.16));
            float w = .72+.4*noise(vec2(F.cam.w*3.1,v_tex.x*.002));
            s.emit = mix(vec3(.55,.045,.004),vec3(2.1,.95,.26),q*q)*w;
        }
        if ((flags & 32u) != 0u) {                               // lamps: always pale, bright when the town lights up
            vec3 glow = vec3(1.,.72,.38);
            int lens = int(v_uv.x+.5);
            float on = max(street_power(),F.bank.w)*2.2;
            vec3 cell_ = vec3(1.);
            if (F.disc.w > 0. && kind == 1u && lens == 0 && v_room.y <= .5 && !within) {
                // Match the nearest actual light, even on a bent arm or double post.
                vec3 pos = F.cam.xyz+rel;
                ivec2 g = clamp(ivec2(pos.xz/(8.*S)),ivec2(0),ivec2(127));
                int at = (g.x*128+g.y)*24;
                float best = 1350.*1350.;
                vec3 origin_ = pos-to_world(v_tex);
                for (int i=1;i<=int(lit[at]);++i) {
                    vec3 a = lamp[2u*lit[at+i]].xyz;
                    float dist = dot(a-pos,a-pos);
                    if (dist < best) { best = dist; origin_ = a; }
                }
                cell_ = lantern(vec3(1.),origin_,(own&0x2000u)!=0u);
            }
            if (v_kind == 4u && v_room.y > .5 && v_seed == 0x50524f4du) {
                glow = tint; s.c = tint*.35; on = 3.2;
            } else if (kind == 1u && v_seed == 0x4d495354u) {
                // The tea room. Haze on the edges of the panes, wet tracks
                // through it, a darker strip above the counter.
                vec3 p = v_tex/434.;
                vec2 q = abs(p.x)>3.51 ? p.zy : p.xy;
                vec2 cell = abs(fract((q-vec2(.02,.73))*vec2(2.,1.89))-.5);
                float mist = smoothstep(.18,.55,max(cell.x,cell.y));
                float wet = noise(q*vec2(94.,3.)+noise(q*8.)*.24);
                float shade = smoothstep(.83,1.48,q.y)*(.72+.36*noise(q*vec2(2.,1.)));
                float steam = clamp(mist*.42 + .49*noise(q*3.6) + .15*wet,0.,1.);
                float silhouette = 0.;
                if (p.y < 1.61 && abs(p.x)<3.51) {
                    vec2 uv = vec2(225. + 63.*p.x,1022.-62.*(p.y-.68))/1024.;
                    silhouette = textureLod(tArt,vec3(uv,float(v_tint & 255u)+6.),.64).r;
                }
                float atten = 1.-silhouette*(.91-.26*steam);
                float litPane = display_light();
                s.c = mix(vec3(.075,.103,.121),vec3(.38,.36,.306),steam)*atten;
                s.rough = .23+.49*steam;
                glow = vec3(1.,.45,.133)*(.18+.68*shade+.09*wet)*(1.-.39*mist);
                on = (.135+litPane*.65)*atten;
            } else if (kind == 1u && v_room.y <= .5 && lens >= 1 && lens <= 3) {
                float t = mod(F.cam.w+(v_room.x > 1.5 ? 15. : 0.),30.);
                int show = t < 12. ? 3 : (t < 14.5 ? 2 : 1);
                if (t > 28.5) show = lens==2 ? 2 : 1;
                on = lens == show || (t > 28.5 && lens < 3) ? 2.4 : .03;
                glow = lens==1 ? vec3(1.,.06,.03) : (lens==2 ? vec3(1.,.45,.03) : vec3(.05,1.,.42));
                s.c = glow*.12;
            } else if (kind == 1u && v_room.y > .5) {   // neon / painted lantern
                glow = tint*1.7+.04; s.c = tint*.6; on = display_light()*1.55;
            }
            else if (lens == 5) { glow = vec3(.95,.76,.46); s.c = vec3(.24,.23,.21); on = F.hour.z*(.10+.18*smoothstep(180.,820.,v_tex.y)); }
            else if (kind == 1u && lens == 0 && v_tex.y > 1520. && v_tex.y < 2140. && max(abs(v_tex.x),abs(v_tex.z)) < 350.) { harbour_lantern_glass(rel,flat_n,on,cell_,s); glow = vec3(0.); }
            else s.c = vec3(.72,.70,.64);
            float delay=frontDelay(F.cam.xyz+rel);
            if (F.strand.w>0. && delay>=0. && !(lens>=1 && lens<=3)) {
                on=frontLamp(delay)*(delay==8.4 ? 4.3 : 2.35);
                cell_=vec3(1.,.86,.66);
            }
            if (glow.r+glow.g+glow.b > 0.) { s.emit = glow*on*cell_; s.rough = .3; }
        }
#endif
    }
#endif
    if ((flags & 8u)==0u && !within) {
        harbour_surface(F.cam.xyz+rel,rel,flat_n,m,s);
        big2_surface(F.cam.xyz+rel,rel,flat_n,m,s);
    }
    s.n = normalize(to_world(s.n));
    if ((flags & 8u)==0u && !within) lowWater(F.cam.xyz+rel,rel,flat_n,s);
    }
    oColour = finish(within ? aboard(s,rel,own>>9&3u) : light(s,rel,flat_n),rel);
}
)GLSL";
const char* const front_fs = R"GLSL(
void main() {
    Facade f = facade[v_seed];
    uvec2 d = dims(f);
    uvec2 c = min(uvec2(max(v_uv,vec2(0.))),d-1u);
    uint k = c.y*d.x+c.x, module = cell_module(f.grid+k) & 0xFFFFu;
    vec3 rel = v_rel, n = vec3(0.,0.,1.), flat_n = to_world(n);
    Surf s = Surf(vec3(.5),n,.8,0.,1.,0.,vec3(0.),0.);
    if (module != 0xFFFFu) {
        vec3 mid = f.o+along(f)*((float(c.x)+.5)*f.cw)+vec3(0.,(float(c.y)+.5)*f.ch,0.)-F.cam.xyz;
        if (length(mid) < F.air.z) discard;                      // the real thing stands here
    }
    pick(v_mat,v_tex,n,rgb8(f.wall),s);
    vec2 extent_w = vec2(d)*vec2(f.cw,f.ch), xy_w = v_uv*vec2(f.cw,f.ch);
    bool wide_ren = module == 0xFFFFu && extent_w.x >= 2550.;
    if (module == 0xFFFFu || dot(rel,rel) < 15000.*15000.)
        weathered(F.cam.xyz+rel,flat_n,v_mat,f.wall,wide_ren,s);
    bool has_gable = ((f.frame>>14)&1u) != 0u && ((f.frame>>16) == 0xfaceu || (f.frame>>16) == 0xfac0u);
    bool is_brick_f = (v_mat >= 7u && v_mat <= 10u) || v_mat == 79u || v_mat == 80u;
    if (module == 0xFFFFu && F.art.z > 0.) {
        float below = extent_w.y-xy_w.y;
        float a_w = dot((F.cam.xyz+rel).xz,v_axis.xy);
        vec4 st_d = texture(tDirt,vec3(a_w/1900.,-(F.cam.y+rel.y)/2600.,0.));
)GLSL" R"GLSL(
        if ((f.frame>>16)==0xfac0u && (f.frame&8192u)!=0u)
            wall_traces(f.frame&8191u,xy_w,extent_w,float(f.seed&255u),s);
        // Dark rain streaks 0.5 to 3.0 m long below flat parapet coping (and eaves corners on gabled flanks).
        if (!has_gable && below < 1380.) {
            float wx = a_w+(noise(vec2(a_w/180.,xy_w.y/420.))-.5)*42.;
            float c1 = noise(vec2(wx/115.,1.7)), c2 = noise(vec2(wx/46.,5.3));
            float col_str = smoothstep(.40,.85,c1*.62+c2*.38);
            float col_len = mix(220.,1320.,pow(noise(vec2(wx/210.,9.1)),1.35));
            float fade_y = 1.-smoothstep(18.,col_len,below);
            float band_c = (1.-smoothstep(15.,260.+180.*st_d.r,below))*(.24+.42*st_d.r);
            float streak = max(band_c,col_str*fade_y*(.46+.54*st_d.g));
            s.c *= 1.-clamp(streak,0.,1.)*.32;
            s.ao *= 1.-clamp(streak,0.,1.)*.16;
        } else if (has_gable && below < 1100.) {
            float edge_p = 1.-smoothstep(0.,min(1600.,extent_w.x*.24),min(xy_w.x,extent_w.x-xy_w.x));
            if (edge_p > .01) {
                float col_str = smoothstep(.38,.84,noise(vec2(a_w/95.,2.3)));
                float col_len = mix(220.,1050.,noise(vec2(a_w/180.,6.1)));
                float st_g = edge_p*col_str*(1.-smoothstep(15.,col_len,below))*(.40+.60*st_d.r);
                s.c *= 1.-st_g*.28;
                s.ao *= 1.-st_g*.14;
            }
        }
        // Brick flanks: extra coal soot right under flat parapets (gabled walls use seamless height soot in weathered()).
        if (is_brick_f && !has_gable) {
            float top_f = smoothstep(extent_w.y*.50,extent_w.y,xy_w.y)*(.55+.45*st_d.g);
            s.c = mix(s.c,s.c*vec3(.50,.47,.44),top_f*.32);
            s.rough = clamp(s.rough+top_f*.06,.04,1.);
        }
        // Encoded sill / chimney / pipe-bracket / companion drip streaks (f.trim: 0xA..., f.paint: 0xB...).
        float drip = 0.;
        if ((f.trim>>28) == 0xAu) {
            uint sk = (f.trim>>22)&3u;
            float su = float(f.trim&255u)/255.*extent_w.x;
            float sy = float((f.trim>>8)&255u)/255.*extent_w.y;
            float sw = float((f.trim>>16)&63u)*17.36;
            if (sk == 1u && xy_w.y < sy+12. && sy-xy_w.y < 880.) {
                float dy = max(0.,sy-xy_w.y);
                float end_l = exp(-pow((xy_w.x-(su-sw))/46.,2.))*(1.-smoothstep(20.,680.+180.*st_d.r,dy));
                float end_r = exp(-pow((xy_w.x-(su+sw))/46.,2.))*(1.-smoothstep(20.,680.+180.*st_d.g,dy));
                float mid_w = step(abs(xy_w.x-su),sw+22.)*(1.-smoothstep(10.,240.+120.*st_d.r,dy))*.45;
                drip = max(drip,max(max(end_l,end_r)*.85,mid_w)*(.55+.45*noise(vec2(xy_w.x/55.,xy_w.y/180.))));
            } else if (sk == 2u) {
                float dx = abs(xy_w.x-su)/max(sw*1.5,380.);
                float dy_hi = smoothstep(sy-1400.,extent_w.y,xy_w.y);
                float plume = exp(-dx*dx*.95)*dy_hi*(.55+.45*st_d.g);
                s.c = mix(s.c,s.c*vec3(.44,.41,.38),plume*(is_brick_f ? .48 : .26));
                s.ao *= 1.-plume*.16;
            }
        }
        if ((f.paint>>28) == 0xBu) {
            uint pu_b = f.paint&255u, au_b = (f.paint>>8)&255u, ay_b = (f.paint>>16)&255u;
            if (pu_b > 0u) {
                float pu = float(pu_b)/255.*extent_w.x;
                float dx_p = abs(xy_w.x-pu);
                if (dx_p < 190.) {
                    float w_p = exp(-pow(dx_p/48.,2.));
                    // Hopper head drip near eaves + bracket drips every 1.8 m (780 units) down the pipe
                    float hop = (1.-smoothstep(20.,980.,max(0.,(extent_w.y-110.)-xy_w.y)))*step(xy_w.y,extent_w.y-90.);
                    float br_dy = mod(780.-mod(xy_w.y-260.,780.),780.);
                    float brk = (1.-smoothstep(12.,460.+140.*st_d.r,br_dy))*step(xy_w.y,extent_w.y-160.)*.65;
                    drip = max(drip,w_p*max(hop*.82,brk)*(.58+.42*noise(vec2(xy_w.x/40.,xy_w.y/160.))));
                }
            }
            if (au_b > 0u) {
                float au = float(au_b)/255.*extent_w.x, ay = float(ay_b)/255.*extent_w.y;
                float aw = max(36.,float((f.paint>>24)&15u)*36.);
                float dy = ay-xy_w.y;
                if (dy > 0. && dy < 660. && abs(xy_w.x-au) < aw+90.) {
                    float w_a = exp(-pow(max(0.,abs(xy_w.x-au)-aw*.5)/44.,2.));
                    drip = max(drip,w_a*(1.-smoothstep(15.,520.+140.*st_d.r,dy))*.72);
                }
            }
        }
        if (drip > .01) {
            s.c *= 1.-clamp(drip,0.,1.)*.36;
            s.ao *= 1.-clamp(drip,0.,1.)*.18;
        }
    }
    if (module==27u && (f.frame>>16)==0xfac0u && (f.frame&8192u)!=0u)
        wall_traces(f.frame&8191u,xy_w,extent_w,float(f.frame&8191u),s);
    if (module == 0xFFFFu && (f.frame>>16)==0xfaceu && textureSize(tArt,0).z >= 124) {
        int code = int(f.frame&63u), ivy = int((f.frame>>6)&3u);
        if ((f.frame&32768u)!=0u) {
            uint wear = (f.frame>>(ivy!=0 ? 0u : 8u))&63u;
            uint mask = (wear&1u) | ((wear&2u)<<2) | ((wear&60u)<<4);
            wall_traces(mask,xy_w,extent_w,float(f.seed&255u),s);
        }
        vec2 extent = extent_w, xy = xy_w;
        vec2 coord = vec2(-1.);
        if (ivy != 0) {
            uint pos_k = (f.frame>>8)&3u, h_k = (f.frame>>10)&15u;
            float high = h_k > 0u ? min(extent.y*.92,1350.+float(h_k)*125.) : min(1960.,extent.y*.89);
            float w_i = min(extent.x*.78,high*(ivy == 1 ? 1.15 : .78));
            float x0 = pos_k == 1u ? .5*(extent.x-w_i) : (pos_k == 2u ? extent.x-w_i : 0.);
            coord = (xy-vec2(x0,0.))/vec2(w_i,high);
        } else if (code > 0 && code <= 10) {
            float wide, tall, cx, cy;
            if ((f.trim>>28) == 0xAu && ((f.trim>>22)&3u) == 3u) {
                cx = float(f.trim&255u)/255.*extent.x;
                cy = float((f.trim>>8)&255u)/255.*extent.y;
                wide = float((f.trim>>16)&63u)*52.08;
                tall = wide*.64;
            } else {
                float max_h = min(2850.,extent.y*.66), min_h = min(1736.,extent.y*.58);
                wide = min(extent.x*.84,max_h*1.45);
                tall = clamp(wide*.64,min_h,max_h);
                wide = min(extent.x*.86,tall*1.52);
                float top_y = min(extent.y-min(220.,extent.y*.05),max(tall+950.,4300.));
                cx = .5*extent.x;
                cy = top_y-.5*tall;
            }
            coord = (xy-vec2(cx,cy))/vec2(wide,tall)+.5;
        }
        if (all(greaterThan(coord,vec2(0.))) && all(lessThan(coord,vec2(1.)))) {
            int id = ivy != 0 ? ivy : code+3;
            vec2 uv = .5*(vec2(id%2,id/2%2)+.016+.968*vec2(coord.x,1.-coord.y));
            vec4 mark = texture(tArt,vec3(uv,97+id/4));
            if (ivy != 0) {
                s.c = mix(s.c,mark.rgb,mark.a);
                s.ao *= 1.-.22*mark.a;
                s.rough = mix(s.rough,.86,mark.a);
            } else {
                float flake = smoothstep(.20,.76,noise(xy/96.+3.1)*.60+noise(xy/32.+7.4)*.40);
                float wear = clamp(s.ao*1.12-.08,.34,1.)*(.64+.36*flake);
                // On pale/ochre render walls, deepen faded sign pigment subtly so Victorian lettering reads cleanly at street range
                float wall_l = dot(s.c,vec3(.25,.55,.20)), mark_l = dot(mark.rgb,vec3(.25,.55,.20));
                vec3 ren_pig = mark_l < wall_l*.85
                    ? mix(mark.rgb*.58,s.c*.42,.35)
                    : mix(mark.rgb*1.04,s.c*(vec3(.62)+mark.rgb*1.32),.26);
                vec3 aged = is_brick_f ? mix(mark.rgb*.86,s.c*(vec3(.45)+mark.rgb*1.90),.28) : ren_pig;
                s.c = mix(s.c,aged,mark.a*(is_brick_f ? .86 : .90)*wear);
                s.rough = mix(s.rough,.91,mark.a*.45);
            }
        }
    }
    if (module != 0xFFFFu) {
        vec2 q = vec2(v_uv-vec2(c)), dx = dFdx(v_uv), dy = dFdy(v_uv);
        vec3 at = vec3(q,float(module));
        vec4 a = textureGrad(tModule,at,dx,dy), b = textureGrad(tModuleN,at,dx,dy), w = textureGrad(tModuleW,at,dx,dy);
        float own = clamp(dot(w,vec4(1.)),0.,1.);
        uint sp_f = shops2_is_shop(module) ? shops2_pick_paint(f.seed, k, f.paint, module) : f.paint;
        vec3 paint = rgb8(sp_f)*w.z+rgb8(f.frame)*w.w;
        Surf t = s;
        pick((f.mats>>8)&255u,v_tex,n,rgb8(f.trim),t);
        vec3 body = s.c*w.x+t.c*w.y+paint*.8+a.rgb*a.rgb*max(0.,1.-own);
        vec3 nn = normalize(vec3(b.xy*2.-1.,max(b.z,.2)));
        s.n = normalize(nn+vec3(s.n.xy*w.x,0.));
        s.ao = b.w;
        s.c = body;
        float g = a.a;
        if (g > .02) {
            uint seed = f.seed ^ (k*2654435u);
            bool shop = g > .3 && g < .75 && module >= uint(size[3].z);
            Surf z = s;
            vec3 tint = !shop && v_mat==M_ALU ? -rgb8(f.paint)-.01 : module==MILL_WINDOW ? vec3(-.21,-.26,-.28) : vec3(1.);
            glass(q,vec2(f.cw,f.ch),rel,seed,shop,shop && is_lobby(module)?26:trade_of(seed),tint,z);
            float share = clamp(shop ? g*2. : g,0.,1.);
            s.emit = z.emit*share;
            s.c *= 1.-share;
            s.rough = mix(s.rough,.1,share);
        }
    }
    big2_surface(F.cam.xyz+rel,rel,flat_n,v_mat,s);
    s.n = normalize(to_world(s.n));
    oColour = finish(light(s,rel,flat_n),rel);
}
)GLSL";
// A module's portrait, looking straight at it.
const char* const bake_vs = R"GLSL(
layout(location=0) in ivec4 aPos;
layout(location=1) in uvec4 aNor;
layout(location=2) in uvec2 aUV;
uniform int uModule;
out vec3 vN;
out vec3 vP;
out float vAO;
flat out uint vMat;
void main() {
    vec3 q = vec3(aPos.xyz)*mesh[uModule].scale;
    vN = vec3(ivec3(aNor.xyz<<24)>>24)/127.;
    vP = q; vAO = float(aNor.w)/255.; vMat = uint(aPos.w);
    vec2 s = size[uModule].xy;
    gl_Position = vec4(q.x/s.x*2.,q.y/s.y*2.-1.,-q.z/2000.,1.);
}
)GLSL";
const char* const bake_fs = R"GLSL(
layout(binding=48) uniform sampler2DArray tColour;
layout(std140, binding=10) uniform Mats { Mat material[256]; };
in vec3 vN;
in vec3 vP;
in float vAO;
flat in uint vMat;
layout(location=0) out vec4 o0;
layout(location=1) out vec4 o1;
layout(location=2) out vec4 o2;
void main() {
    vec3 n = normalize(vN);
    o0 = vec4(0.,0.,0.,0.);
    o2 = vec4(0.);
    o1 = vec4(n.xy*.5+.5,max(n.z,0.),vAO);
    if (vMat < 4u) o2[vMat] = 1.;
    else if (vMat == 4u) o0.a = 1.;
    else if (vMat == 5u) o0.a = .5;
    else {
        vec3 c = material[vMat].b.rgb;
        if (F.count.w != 0u && material[vMat].a.x >= 0.) c *= textureLod(tColour,vec3(vP.xy*material[vMat].a.y,material[vMat].a.x),4.).rgb;
        if (vMat == 6u) { o2.z = 1.; c = vec3(0.); }
        o0.rgb = sqrt(c);
    }
}
)GLSL";
} } }
