// GLSL of the city renderer (city_gl.cpp). All positions are city units with y up; the last step turns y over.
#pragma once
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
    vec4 light[3];      // the shadow maps' axes; w of the first: how deep they are, from the middle either way; of the second: what is missing of the sky's light (a film)
    vec4 casc[3];       // centre round the camera, radius
    vec4 port;          // size, one over it
    vec4 level[2];      // heights of the openness layers
    uvec4 count;        // first prop, first chunk, module layers, textures there
    vec4 ship;          // the liner's lights: 1 on; lamps turned down for the television
    vec4 body_at, body[30];     // Lara, for her shadow: middle and reach; ends and radii of 15 capsules
    vec4 year;          // a dull sky, fog, new number plates (from August), the day
    vec4 breeze;        // xz whither the wind blows, w how hard
    vec4 leaf;          // the trees': how many, their colour over the summer's
    vec4 telly[5];      // the five channels: the light of their picture now, and which share of the sets is on up to this one
    vec4 fog;           // what one sees of it, how much mist lies on the water
    vec4 bank;          // its thickness out at sea over that here, the edge of the sea's fog, how much of the light it scatters, lamps on in it by day
    uvec4 beams;        // vehicles that burn a light: how many
    vec4 beam[20];      // the middle between its lamps, which of them burn (Thing.flags); the way it looks, its length
    vec4 over;          // the view from above (overhead() in city_gl.h): its middle x z, one over its width, 1 if it is there
    vec4 shed[2];       // the coach house at the manor (Shed in city_gl.h): its corners
} F;
float grey() { return max(F.wet.x,F.year.x); }
// South of the town lies the open country, where only cars of hers are drawn; and there her coach house, whose roof lets no sun by.
bool abroad(vec3 p) { return p.z < -8192.; }
bool housed(vec3 p) { return all(greaterThan(p,F.shed[0].xyz)) && all(lessThan(p,F.shed[1].xyz)); }
bool roofed(vec3 p) {
    vec3 a = (F.shed[0].xyz-p)/F.sun.xyz, b = (F.shed[1].xyz-p)/F.sun.xyz, n = min(a,b), f = max(a,b);
    return min(f.x,min(f.y,f.z)) > max(max(n.x,max(n.y,n.z)),0.);
}
float lit_up() { return max(F.hour.z,F.bank.w); }          // the lamps are on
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
    vec3 g = vec3(sin(w+q.x*.0011+q.y*.0006),.5*sin(w*1.3+q.x*.0013+q.z*.0009),cos(w*.83+q.z*.0011+q.y*.0005))*(3.+34.*k)*reach;
    g.xz += F.breeze.xz*min(q.y*q.y*8.5e-6,q.y*.036)*k*k*(1.+.45*sin(F.cam.w*1.6+root.x*.0011+root.z*.0013));
    return g;
}
uint hash(uint x) { x ^= x>>16; x *= 0x7feb352du; x ^= x>>15; x *= 0x846ca68bu; return x ^ (x>>16); }
float rnd(uint x) { return float(hash(x) & 0xFFFFFFu)/16777216.; }
uint paint565(uint t) { return ((t>>11)*255u/31u) | (((t>>5)&63u)*255u/63u)<<8 | ((t&31u)*255u/31u)<<16; }
vec3 rgb8(uint c) { vec3 v = vec3(c & 255u,(c>>8)&255u,(c>>16)&255u)/255.; return v*v*(v*.305306011+.682171111)+v*.012522878; }
)GLSL";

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
bool outside(vec3 c, float r) {
    for (int i=0;i<6;++i) if (dot(uView[i].xyz,c)+uView[i].w < -r) return true;
    return false;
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
        v_tint = 0xFFFFFFFFu;
        if (mat < 4u) {
            v_tint = mat==0u ? f.wall : (mat==1u ? f.trim : (mat==2u ? f.paint : f.frame));
            mat = mat==0u ? f.mats & 255u : (mat==1u ? (f.mats>>8) & 255u : (f.mats>>16) & 255u);
        } else if (mat == uint(origin.x) || mat == 6u) v_tint = f.paint;      // awnings, signs
        else if (mat == 4u && (f.mats & 255u) == M_ALU) v_tint = f.paint & 0xFFFFFFu;     // coated glass: no alpha
    } else if ((aId>>30) != 0u) {
        uint c = aId & 0x3FFFFFFFu, side = uint(origin.y);
        p = vec3((float(c/side)+.5)*origin.z, origin.w, (float(c%side)+.5)*origin.z)+vec3(aPos.xyz)*2.;
        v_axis = vec4(1.,0.,0.,1.);
        v_tex = p;
        v_kind = 0u;
        v_tint = paint565(aUV.x);
        v_seed = 0u;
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
        p += normalize(F.cam.xyz-p)*lift;
        n = turned(laid(n),t.q);
        v_kind = 4u;
        v_seed = (mesh[t.mesh].flags & 4u) != 0u ? t.seed & 0xFFFFu : t.seed;
        v_tint = t.tint;
        v_room.x = float(t.flags & 0xFFFFu);
        if (mat == 0u || mat == 1u || mat == 3u) v_tint = 0xFFE4ECF0u;
        if (mat < 4u) mat = uint(size[1].z);
        if (aUV.y == 0u) { v_tint = paint565(aUV.x); v_room.y = 1.; }       // a face with paint of its own (kit.py)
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
        vec3 g = q*s;
        if ((mesh[t.mesh & 0xFFFFu].flags & 0x10000u) != 0u) g += swayed(q,t.p);
        if (mat == uint(size[0].z)) {                            // and a spray of leaves trembles from its stalk on
            float k = F.breeze.w, w = F.cam.w*(4.+3.*k)+t.p.x*.003, far = fract(v_uv.y*2.-.001);
            g += vec3(sin(w+q.x*.021),sin(w*1.21+q.z*.017),cos(w*.87+q.y*.019))*(1.2+11.*k)*far;
        }
        p = t.p+vec3(v_axis.x*g.x+v_axis.z*g.z, g.y, v_axis.y*g.x+v_axis.w*g.z);
        v_kind = 1u;
        v_seed = (mesh[t.mesh & 0xFFFFu].flags & 4u) != 0u ? t.seed & 0xFFFFu : t.seed;
        v_tint = t.tint;
        if (mat == 0u || mat == 1u || mat == 3u) v_tint = 0xFFE4ECF0u;
        if (mat < 4u) mat = uint(size[1].z);
        v_room.x = float((t.mesh>>16) & 0x3FFFu);
        v_room.z = (mesh[t.mesh & 0xFFFFu].flags & 0x10000u) != 0u ? 1. : 0.;       // a street tree: it knows the seasons
        if (aUV.y == 0u) { v_tint = paint565(aUV.x); v_room.y = 1.; }
    }
    v_mat = mat;
    v_n = n;
    v_rel = p-F.cam.xyz;
    bool pane = mat == uint(size[6].z) && (v_kind == 1u || v_kind == 4u);          // car windows let light and looks through
    if (pane && v_uv.y > 3.) v_rel *= 1.-14./length(v_rel);      // the dark under a car lies on the road
#ifdef SHADOW
    vec3 q = v_rel-uCast.xyz;
    gl_Position = vec4(dot(q,F.light[0].xyz)/uCast.w,dot(q,F.light[1].xyz)/uCast.w,max(-1.,-dot(q,F.light[2].xyz)/F.light[0].w),1.);
    if (pane) gl_Position = vec4(2.,2.,2.,1.);
#else
    gl_Position = clip_pos(v_rel);
#ifdef CLEAR
    if (!pane || v_uv.x < -6.) gl_Position = vec4(2.,2.,2.,1.);
#else
    if (pane && v_uv.x > -6.) gl_Position = vec4(2.,2.,2.,1.);
#endif
    if (v_kind == 0u && mat == uint(size[5].z)) gl_Position.z -= 1.2e-6*gl_Position.w;     // paint lies on the road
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
// One street tree in five has its fortnight in May: 0 no blossom .. 1 all of it. It comes before the leaves, so for these trees that much is out.
float blossom(bool ages) {
    if (!ages || rnd(v_seed+43u) >= .2) return 0.;
    return smoothstep(108.,118.,F.year.w)*(1.-smoothstep(127.,138.,F.year.w));
}
// 0 nothing, 1 a leaf, 2 a twig; turns: this leaf's own number. ages: a street tree, which knows the seasons
int foliage(float leaf, sampler2DArray numbers, bool ages, out float turns) {
    vec2 uv = vec2(v_uv.x,1.-v_uv.y);
    int lod = clamp(int(textureQueryLod(numbers,uv).x+.5),0,9), n = 1024>>lod;
    vec4 c = texelFetch(numbers,ivec3(clamp(ivec2(uv*float(n)),ivec2(0),ivec2(n-1)),int(size[0].w)),lod);
    turns = c.y;
    if (leaf >= .5) {
        // In tufts: a tree does not go bald evenly.
        float f = float(v_seed & 1023u)*.0061, tuft = .5+.5*sin(v_tex.x*.0031+f)*sin(v_tex.y*.0037+f*3.)*sin(v_tex.z*.0029+f*5.);
        if (!ages || .74*c.x+.26*tuft < max(F.leaf.x,.9*blossom(ages))*1.02) return 1;
    }
    return c.z > .5 ? 2 : 0;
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
void main() {
    if (v_mat == uint(size[0].z) && (v_kind == 1u || v_kind == 4u)) {
        vec2 q = v_uv-.5;
        float t;
        if (F.count.w != 0u ? foliage(texture(tColour,vec3(v_uv.x,1.-v_uv.y,size[0].w)).a,tShape,v_room.z > .5 && v_kind == 1u,t) == 0 : dot(q,q) > .2) discard;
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
        if (F.count.w == 0u || texture(tSigns,(vec2(k%4u,k/4u)+clamp(vec2(v_uv.x,1.-v_uv.y),0.01,.99))/vec2(4.,16.)).a < .35) { if (v_kind == 2u) discard; }
        return;
    }
    vec4 c = F.count.w != 0u ? texture(tColour,vec3(v_uv.x,1.-v_uv.y,material[m].a.x)) : vec4(material[m].b.rgb,step(dot(v_uv-.5,v_uv-.5),.2));
    float turns;
    if (m == uint(size[0].z) && F.count.w != 0u) { if (foliage(c.a,tShape,v_room.z > .5 && v_kind == 1u,turns) == 0) discard; }
    else if (c.a < .5) discard;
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
layout(std140, binding=10) uniform Mats { Mat material[256]; };
layout(std430, binding=18) readonly buffer Lamps { vec4 lamp[]; };        // place and reach, colour
layout(std430, binding=19) readonly buffer Lit { uint lit[]; };           // 64 x 64 squares of up to 8 lamps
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

// The sky as a mirror sees it: brighter at the rim, a sun, night and rain.
vec3 heavens(vec3 d) {
    float up = max(d.y,0.);
    vec3 day = mix(vec3(.62,.72,.84),vec3(.16,.31,.60),pow(up,.55));
    day = mix(day,vec3(.46,.48,.50),grey()*.97);
    day += vec3(.9,.42,.12)*F.hour.y*exp(-up*7.)*(1.-.88*grey());
    vec3 night = mix(vec3(.035,.045,.075),vec3(.006,.010,.022),pow(up,.5));
    return mix(mix(day,night,F.hour.x),F.fog.rgb,F.bank.z);
}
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
        vec3 q = rel+n*(i==0?F.casc[0].w*.00195:(i==1?F.casc[1].w*.00122:260.))-F.casc[i].xyz;       // two texels off the surface
        vec2 u = vec2(dot(q,F.light[0].xyz),dot(q,F.light[1].xyz))/F.casc[i].w;
        if (max(abs(u.x),abs(u.y)) > .97 || F.casc[i].w <= 0.) continue;
        float z = -dot(q,F.light[2].xyz)/F.light[0].w*.5+.5;
        float t = 1./float(textureSize(tShadow,0).x), r = 0.;
        float a = 6.2831853*fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))));
        mat2 m = mat2(cos(a),sin(a),-sin(a),cos(a));
        const vec2 P[8] = vec2[8](vec2(-.33,-.94),vec2(.94,.33),vec2(-.77,.42),vec2(.35,-.35),vec2(-.12,.2),vec2(.52,.82),vec2(-.88,-.3),vec2(.1,-.55));
        int taps = F.wet.w > 1.5 ? 8 : 4;
        for (int k=0;k<taps;++k) r += texture(tShadow,vec4(u*.5+.5+m*P[k]*t*(i==0?2.1:1.4),float(i),z-4.8*(i==0?F.casc[0].w/13312.:1.)/F.light[0].w*(1.+float(i)*2.5)));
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
float sunlight(vec3 rel, vec3 n) { if (abroad(F.cam.xyz+rel) && roofed(F.cam.xyz+rel)) return 0.; float k = past_her(rel,n); return k <= 0. ? 0. : k*sunlight_(rel,n); }
// The sky she keeps off the ground she stands on.
float under_her(vec3 rel, vec3 n) {
    if (F.body_at.w <= 0. || n.y < .4) return 1.;
    float k = 0.;
    for (int i=5;i<=8;i+=3) {               // the feet
        vec3 q = .5*(F.body[2*i].xyz+F.body[2*i+1].xyz)-rel;
        k = max(k,exp(-dot(q.xz,q.xz)/(130.*130.))*(1.-smoothstep(20.,420.,q.y)));
    }
    return 1.-.55*k;
}
float snow_here = 1.;           // 0: nothing lies on what is drawn now (a film's people and animals from a game: too coarse for it)
float burning = F.hour.z;       // how far the lamps are up; aboard the liner they burn by day too
vec3 lamps_at(vec3 p, vec3 n, vec3 v, float rough, out vec3 shine) {
    shine = vec3(0.);
    vec3 sum = vec3(0.);
    if (burning <= 0.) return sum;
    ivec2 g = clamp(ivec2(p.xz/(8.*S)),ivec2(0),ivec2(63));
    int at = (g.x*64+g.y)*8;
    for (int i=0;i<8;++i) {
        uint id = lit[at+i];
        if (id == 0xFFFFFFFFu) break;
        vec4 a = lamp[2u*id], c = lamp[2u*id+1u];
        vec3 d = a.xyz-p;
        float l2 = dot(d,d), k = max(0.,1.-l2/(a.w*a.w));
        if (k <= 0.) continue;
        vec3 l = d*inversesqrt(l2+1.);
        float cone = smoothstep(-.25,.45,l.y);
        // Below 0: a floodlight, whatever way it looks.
        float e = c.a < 0. ? -k*k*c.a : k*k*cone*c.a/(1.+l2/(1900.*1900.));
        sum += c.rgb*e*max(dot(n,l),0.);
        vec3 h = normalize(l+v);
        float s = exp2(10.*(1.-rough)+1.);
        if (c.a > 0.) shine += c.rgb*e*pow(max(dot(n,h),0.),s)*(s*.04+.05);
    }
    return sum*burning*2.6;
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
    float pale = 1.-smoothstep(62.,112.,F.year.w)+smoothstep(282.,334.,F.year.w);
    return mix(c,dot(c,vec3(.34,.50,.16))*vec3(1.10,1.12,.46),.66*pale);
}
void pick(uint m, vec3 tex, vec3 n, vec3 tint, inout Surf s) {
    Mat a = material[m];
    vec3 w = abs(n);
    vec2 uv;
    vec3 T, B;
    if (w.y > w.x && w.y > w.z) { uv=tex.xz; T=vec3(1.,0.,0.); B=vec3(0.,0.,1.); }
    else if (w.x > w.z) { uv=vec2(tex.z,-tex.y); T=vec3(0.,0.,1.); B=vec3(0.,-1.,0.); }
    else { uv=vec2(tex.x,-tex.y); T=vec3(1.,0.,0.); B=vec3(0.,-1.,0.); }
    uv *= a.a.y;
#ifdef FILM
    if ((uint(a.b.a)&(65536u|131072u|524288u)) != 0u && F.count.w != 0u) { film_ground(a,tex,uv,n,T,B,w,s); s.c *= tint; return; }
#endif
    s.c = a.b.rgb; s.rough = a.a.z; s.metal = a.a.w; s.n = n;
    if (F.count.w != 0u && a.a.x >= 0.) {
        vec4 c = texture(tColour,vec3(uv,a.a.x)), h = texture(tShape,vec3(uv,a.a.x));
        s.c = c.rgb*a.b.rgb;
        tint = mix(vec3(1.),tint,c.a);                           // bare metal and white stripes keep their colour
        vec2 q = h.xy*2.-1.;
        s.n = normalize(n*sqrt(max(0.,1.-dot(q,q)))+T*q.x+B*q.y);
        s.rough = clamp(h.z*a.a.z,.04,1.);
        s.ao *= h.w;
        // Break the repeat with slow stains.
        s.c *= .86+.28*noise(tex.xy*.00037+tex.zz*.00051+7.);
    }
    if (a.a.x < 0. && s.metal < .5) {
        s.c *= .90+.14*noise(tex.xy*.004+tex.zz*.006);
        s.rough = clamp(s.rough+.18*(noise(tex.xy*.013+tex.zx*.011)-.5),.05,1.);
    }
    s.c *= tint;
    if (m == 35u) s.c = turf_of_the_day(s.c);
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
const int kTrades[64] = int[64](1,2,7,6,19,4,2,4,5,5,1,3,2,11,10,2,8,9,5,10,11,1,20,5,17,12,2,14,20,24,13,2,0,7,21,5,19,16,2,15,5,22,4,5,14,5,15,15,4,4,5,16,18,0,2,0,15,3,10,11,10,5,25,20);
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
    } else if (kind == 10 || kind == 18) {   // small drawers below, tools (or wheels) on the wall above
        c = vec3(.40,.29,.17)*(.86+.14*step(.12,length(fract(vec2(x,y)/36.)-.5)));
        if (w.y < .42) {
            q = niche(x,y,96.,.07*high,seed,id);
            c = vec3(.27,.16,.085)*(.6+.4*step(.06,min(.5-abs(q.x),min(q.y,1.-q.y))));
            if (ball(q,vec2(0.,.5),vec2(.07,.13)) > 0.) c = vec3(.55,.42,.18);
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
    if (shop) {
        // The display stands just behind the glass, a table or two further in.
        float tz = -(330.+p.z)*inv.z;
        vec3 w = p+d*tz;
        if (tz > 0. && tz < k && w.x > 60. && w.x < size.x-60. && kind != 2 && kind != 5) {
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
float at_home(uint seed, bool shop) {
    float r = rnd(seed+101u), h = F.hour.w < 12. ? F.hour.w+24. : F.hour.w;
    if (shop) return mix(.42,1.,F.hour.z)*(rnd(seed+7u) < .1 ? .25 : 1.);
    float on = smoothstep(.25+.7*r,.35+.7*r,max(F.hour.z,.62*F.bank.w))*step(.34,rnd(seed+5u));
    float bed = 21.+4.5*rnd(seed+9u);
    return on*(1.-smoothstep(bed,bed+.3,h));
}
void glass(vec2 at, vec2 size, vec3 rel, uint seed, bool shop, int kind, vec3 tint, inout Surf s) {
    vec3 v = normalize(rel);
    vec3 d = to_local(v);
    float lit_ = at_home(seed,shop);
    float cloth;
    vec3 tv = shop ? vec3(0.) : telly(seed,lit_);
    if (dot(tv,vec3(1.)) > 0.) lit_ *= 1.-F.ship.y;
    vec3 inside = room(clamp(at,0.,1.),size,d,seed,shop,kind,lit_,tv,cloth);
    // Old glass is never flat: neighbouring panes catch different bits of sky.
    vec2 wob = vec2(rnd(seed+uint(at.x*7.)*13u+uint(at.y*5.)*29u),rnd(seed+uint(at.x*7.)*31u+uint(at.y*5.)*7u))-.5;
    vec3 n = normalize(to_world(vec3(wob*.035,1.)));
    vec3 r = reflect(v,n);
    float open_ = r.y > 0. ? 1. : 0.;
    float f = .045+.955*pow(1.-clamp(dot(-v,n),0.,1.),5.);
    f = shop ? f*.8 : min(1.,f*1.25+.05);
    // A tower's coated glass mirrors the weather; behind it blinds and strip lights.
    bool office = tint.x < 0.;
    if (office) {
        float strip_ = step(.80,at.y)*step(.12,fract(at.x*2.+.06));
        float blind = step(1.-.75*rnd(seed+61u)*step(.55,rnd(seed+67u)),at.y);
        inside = mix(vec3(.030,.036,.040),vec3(.20,.21,.20),blind)*(1.-F.hour.x);
        inside += lit_*vec3(.92,.96,.86)*(.10+.24*at.y+.75*strip_)*(1.-.6*blind);
        f = min(1.,f*1.5+.24);
        tint = -tint*2.2+.35;
    }
    vec3 street = mix(vec3(.10,.095,.09),vec3(.012,.012,.015),F.hour.x);
    float roofline = .16+.14*noise(vec2(atan(r.x,r.z)*9.,3.))+.18*(1.-openness(F.cam.xyz+rel+n*2000.));
    vec3 mirror = mix(street,heavens(r),smoothstep(roofline-.05,roofline+.05,r.y));
    s.emit = inside*tint*(1.-f)+mirror*f*(office ? tint : vec3(1.));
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
    s.c = mix(s.c,mix(vec3(.72,.71,.67),vec3(.72,.46,.06),step(k,yellow)),max(k,yellow)*worn*.9);
    s.rough = mix(s.rough,.55,max(k,yellow)*worn);
}
void water(vec3 rel, vec3 p, inout Surf s) {
    vec2 q = p.xz*.0016;
    float t = F.cam.w*.35;
    vec2 e = vec2(.35,0.);
    #define SWELL(u) (noise(u+vec2(t,t*.4))+.5*noise(u*2.7-vec2(t*1.3,t))+.22*noise(u*6.1+vec2(-t*2.,t*1.7)))
    float h = SWELL(q);
    float fade = 1./(1.+length(rel)/30000.);
    fade *= .20+.85*F.breeze.w;
    s.n = normalize(vec3((h-SWELL(q+e.xy))*fade,1.,(h-SWELL(q+e.yx))*fade));
    vec3 v = normalize(rel), r = reflect(v,s.n);
    if (v.y > 0.) {                          // from below: the sky in a round window, the deep around it
        vec3 o = refract(v,-s.n,1.33);
        float w = smoothstep(.62,.80,dot(v,s.n));
        s.emit = mix(F.mist.rgb*1.7,dot(o,o) > 0. ? heavens(normalize(o))*.75 : F.mist.rgb*1.7,w);
        s.n = -s.n; s.c = vec3(0.); s.rough = .1; s.mirror = 0.;
        return;
    }
    r.y = abs(r.y);
    float f = .02+.98*pow(1.-clamp(dot(-v,s.n),0.,1.),5.);
    float shut = openness(p+vec3(r.x,0.,r.z)*9000.);
    vec3 m = heavens(r)*mix(.35,1.,shut);
    s.emit = mix(vec3(.020,.045,.045)*(1.-.93*F.hour.x),m,f);
    float sun = pow(max(dot(r,F.sun.xyz),0.),420.)*F.sun.w*(1.-grey());
    s.emit += vec3(1.,.86,.62)*sun*5.;
    s.c = vec3(0.); s.rough = .08; s.mirror = f;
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
    float d = length(rel), far = d/max(F.air.x,1.);
    if (F.year.y > .02) far *= banks(rel,d);
    float fade = exp(-far)*(1.-smoothstep(.86*F.air.y,.98*F.air.y,d));
    if (F.fog.w > .01) {                                             // mist on the river and the harbour: a man deep, wisps of it
        float ya = max(F.cam.y+2560.,0.), yb = max(F.cam.y+rel.y+2560.,0.), dy = yb-ya, h = 420.;
        float on = abs(dy) > 20. ? h*(exp(-ya/h)-exp(-yb/h))/dy : exp(-ya/h);
        vec2 q = F.cam.xz+rel.xz-F.breeze.xz*F.cam.w*(30.+260.*F.breeze.w);
        float w = noise(q*.00030)*.65+noise(q*.0011+vec2(0.,F.cam.w*.02))*.35;
        c = mix(F.fog.rgb,c,exp(-d*abs(on)*.00011*F.fog.w*smoothstep(.18,.75,w)*2.2));
    }
    return vec4(mix(F.mist.rgb,c,mix(1.,fade,F.mist.a)),1.);
}
// Dipped beams, tail lamps and blue lamps on what is round them. The beam ends in a line, a little higher at the kerb's side.
vec3 beams_at(vec3 p, vec3 n, vec3 v, float rough, inout vec3 shine) {
    vec3 sum = vec3(0.);
    float g = exp2(10.*(1.-rough)+1.);
    for (uint i=0u;i<min(F.beams.x,10u);++i) {
        vec4 a = F.beam[2u*i], b = F.beam[2u*i+1u];
        vec3 d = p-a.xyz;
        float l2 = dot(d,d);
        if (l2 > 1.9e8) continue;
        uint on = uint(a.w+.5);
        float f = dot(d,b.xyz), left = dot(d.xz,vec2(-b.z,b.x));
        if ((on&1u) != 0u && f > 0.) {
            // Two lamps side by side; little of their light goes far aside, or down before the bumper.
            vec2 t = (vec2(left)+vec2(-250.,250.))/f;
            float up = d.y/f-b.y/max(length(b.xz),.2), k = 1.-l2/1.9e8;
            float e = .5*(exp(-5.5*t.x*t.x)+exp(-5.5*t.y*t.y))+.07*smoothstep(.15,.75,f*inversesqrt(l2+1.));
            e *= smoothstep(.012,-.035,up-.05*clamp(t.x*3.,0.,1.))*mix(1.,smoothstep(-1.1,-.12,up),.92)*k*k/(1.+l2/(2700.*2700.));
            vec3 l = -d*inversesqrt(l2+1.), c = vec3(1.,.88,.66)*e*5.;
            sum += c*sqrt(max(dot(n,l),0.));
            shine += c*pow(max(dot(n,normalize(l+v)),0.),g)*(g*.04+.05);
        }
        vec3 r = d+b.xyz*b.w;
        float k = 1.-dot(r,r)/(1500.*1500.);
        if (k > 0. && f < -b.w) sum += vec3(1.,.035,.02)*k*k*smoothstep(0.,520.,-b.w-f)*((on&2u) != 0u ? .95 : (on&1u) != 0u ? .2 : 0.);
        if ((on&32u) != 0u) {
            r = d+b.xyz*b.w*.42-vec3(0.,560.,0.);
            float s = step(0.,left), l = dot(r,r);
            sum += vec3(.05,.16,1.)*step(.72,fract(F.cam.w*2.1+s*.5))*max(0.,1.-l/3.6e7)/(1.+l/(1500.*1500.))*(.25+.75*max(dot(n,-r*inversesqrt(l+1.)),0.))*2.6;
        }
    }
    return sum*F.hour.x;
}
float thin = 0.;             // 1 leaves and twigs: finer than the glint of a lamp on them when they are wet
vec3 light(Surf s, vec3 rel, vec3 flat_n) {
    vec3 p = F.cam.xyz+rel, v = normalize(-rel), spilt = vec3(0.);
    for (int i=0;i<rooms_n.x;++i) {                          // the rooms one can go into have air of their own
        vec3 q = room_at(i,p);
        if (in_room(i,q)) return indoors(i,q,s,rel,vec3(-1.));
        spilt += spill(i,q,s.n);
    }
    float open_ = open_to(p,flat_n,1700.);
    float ndl = dot(s.n,F.sun.xyz);
    float sh = ndl > 0. && F.sun.w > .01 ? sunlight(rel,flat_n)*F.sun.w : 0.;
    float damp = F.wet.y*clamp(flat_n.y,0.,1.);
    float dry = 0.;                                               // under an arcade, an awning, a bridge
    if (F.over.w > .5 && flat_n.y > .05 && max(F.wet.y,F.wet.z) > .01) dry = covered(p);
    damp *= 1.-dry;
    float lie = 0.;
    if (F.wet.z > .01 && dry < .99) {                                          // snow, where the sky sees the ground
        lie = smoothstep(.35,.8,s.n.y)*smoothstep(.22,.55,open_)*clamp(F.wet.z*1.9-.75*noise(p.xz*.0031)-.35*noise(p.xz*.019),0.,1.);
        if (v_kind == 0u && (v_mat == 29u || v_mat == 30u)) lie *= .30+.45*noise(p.xz*.0011)+.25*noise(p.zx*.0063);      // the carriageway: slush
        // Where it is warm underneath it goes first: one roof is white and the next is not.
        if (p.y > 1100. && flat_n.y > .35 && flat_n.y < .94) lie *= smoothstep(1.05-1.15*F.wet.z,1.4-1.15*F.wet.z,noise(p.xz*.00023+19.)*1.15+.25*noise(p.xz*.0021));
        lie *= (1.-dry)*snow_here;
        damp *= 1.-lie;
    }
    float rough = mix(mix(s.rough,.12,damp*.8*(1.-thin)),.85,lie);
    vec3 base = mix(s.c*(1.-.42*damp),vec3(.62,.65,.70),lie);
    vec3 warm = mix(vec3(1.34,1.20,.98),vec3(1.5,.72,.32),F.hour.y*(1.-.8*grey()));
    vec3 sky = mix(vec3(.33,.40,.50),vec3(.030,.040,.068),F.hour.x);
    sky = mix(sky,vec3(.30,.32,.35)*(1.-F.hour.x)+vec3(.03,.04,.06)*F.hour.x,grey());
    vec3 ground = mix(vec3(.15,.14,.125),vec3(.010,.011,.015),F.hour.x);
    sky = mix(sky,F.fog.rgb*.82,F.bank.z); ground = mix(ground,F.fog.rgb*.36,F.bank.z);          // in fog light comes from everywhere
    bool home = abroad(p) && housed(p);
    if (home) sky = mix(sky,vec3(.56,.50,.41)*(1.-F.hour.x)*(1.-.35*grey()),.6);        // from the gravel before it and off the boards
    float o = open_*s.ao*under_her(rel,flat_n);
    vec3 amb = mix(ground,sky,.5+.5*s.n.y)*(.22+.86*o)*mix(.6,1.,s.ao);
    amb += ground*.9*(1.-open_)*s.ao*(1.-F.hour.x);          // walls light each other
    vec3 shine, lamps = lamps_at(p,s.n,v,rough,shine);
    if (F.beams.x > 0u) lamps += beams_at(p,s.n,v,rough,shine);
    if (home) lamps += vec3(1.,.74,.48)*lit_up()*(.10+.26*max(dot(s.n,vec3(0.,.6,.8)),0.));       // those over the bench
    vec3 c = base*(1.-s.metal)*(amb+warm*max(ndl,0.)*sh*(1.-.85*grey())+lamps*vec3(1.)+spilt);
    vec3 f0 = mix(vec3(.04),base,s.metal);
    vec3 h = normalize(v+F.sun.xyz);
    float g = exp2(10.*(1.-rough)+1.);
    float fr = pow(clamp(1.-dot(v,s.n),0.,1.),5.);                     // (seen straight on, two ways of length one may have a hair more than 1 between them)
    vec3 spec = f0+(1.-f0)*fr*(1.-rough);
    c += spec*warm*sh*max(ndl,0.)*pow(max(dot(s.n,h),0.),g)*(g*.125+.1)*(1.-grey());
    c += shine*spec*3.;
    vec3 r = reflect(-v,s.n);
    vec3 env = mix(ground*1.6,heavens(r),smoothstep(-.1,.35,r.y))*(.25+.75*open_);
    if (home) env = hall(p,r);
    if (s.mirror < 0.) env = (home ? env : street(r,open_))*(-s.mirror);
    c += env*spec*mix(1.,.25,rough)*s.ao;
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
const uvec3 WORD[12] = uvec3[12](   // police taxi ambulance fire, four routes; and what flags 0x100, 0x200 .. show instead: 9 the manor, not in use, private hire, school trip
    uvec3(206132761u,1073741774u,4095u), uvec3(1061819037u,1073741823u,4095u), uvec3(360232330u,1060685258u,4095u),
    uvec3(1060746383u,1073741823u,4095u), uvec3(494137601u,392243018u,4095u), uvec3(175747015u,238364450u,4095u),
    uvec3(308015234u,456775447u,4095u), uvec3(355201091u,251507597u,855u),
    uvec3(239460297u,408724927u,1073741787u), uvec3(318625303u,242347991u,1073741823u),
    uvec3(175974105u,306705309u,1073738651u), uvec3(409015068u,309190613u,1073741785u));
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
        uint line = v_kind == 1u || v_kind == 4u ? uint(v_room.x+.5)>>8&7u : 0u;
        uint g = (WORD[code < 8 ? uint(code-4) : line > 0u ? 7u+min(line,4u) : code == 9 ? 10u : 4u+hash(v_seed)%4u][k/5]>>uint(6*(k%5)))&63u;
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
    // The number starts with a nought, which was never issued: nobody's plate is here.
    if (k == 0) return dots(uint(10+YEAR[clamp(age*5+int(r*5.),0,F.year.z > .5 ? 14 : 13)]),q);
    return dots(k == 1 ? 0u : (k < 4 ? uint(r*9.99) : uint(10+USED[int(r*19.99)])),q);
}
void plate(inout Surf s) {
    int code = int(floor(v_uv.y+4.)), age = int(floor(v_uv.x*.5));
    bool band = code == 10;
    if (band) code = 4;
    const float LONG[10] = float[10](47.,47.,25.,0.,35.,23.,53.,23.,73.,73.);
    vec2 q = vec2(code < 4 ? v_uv.x-2.*float(age) : v_uv.x,fract(v_uv.y));
    q = q*vec2(LONG[code],code == 2 ? 18.6 : (code < 4 ? 10. : 9.))-(code < 4 ? vec2(1.5) : vec2(code < 8 ? 0. : 1.,1.));
    float w = clamp(fwidth(q.x)*.7,.12,.5), t = smoothstep(.47-w,.47+w,text(code,age,q));
    vec3 back = vec3(.02), ink = vec3(.70);
    if (code == 0) { back = vec3(.72); ink = vec3(.012); }
    else if (code < 4) { back = vec3(.74,.47,.03); ink = vec3(.012); }
    else if (code == 4 || code == 6 || code == 7) {              // painted straight on the coachwork, or on the band of the police
        back = band ? rgb8(0x19B2E6u) : rgb8(v_tint);
        ink = code == 4 ? vec3(.01,.02,.12) : code == 6 ? vec3(.005,.10,.045) : ink;
    }
    else if (code == 5) { back = vec3(.80,.42,.05); ink = vec3(.012); }
    else ink = vec3(.80,.72,.32);
    s.c = mix(back,ink,t); s.rough = .3;
    if (code == 5 || code >= 8) s.emit = s.c*lit_up()*(code == 5 ? 1.3 : .9);
}
// Lamp glasses: code 0 clear, 1 red, 2 amber, 3 white, 4 blue. The thing's flags switch them:
// 1 lights, 2 brakes, 4 left, 8 right indicator, 16 reversing, 32 blue lights.
void lens(uint code, uint on, inout Surf s) {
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
    s.emit = c*(e+.02*(1.-F.hour.x));
}
// Paint under lacquer. The tint's top byte: how clean (low half), how plain (high half: 15 solid, less metallic).
void lacquer(vec3 rel, uint top, inout Surf s) {
    vec3 n = to_world(s.n);
    float dirt = 1.-float(top&15u)/15., flake = 1.-float(top>>4)/15.;
    float face = max(0.,dot(normalize(-rel),n));
    s.c *= mix(1.,.45+1.05*face*face,flake);
    s.rough = .12; s.mirror = -1.6;
    float dust = .16+.22*noise(v_tex.zy*.045+v_tex.x*.031+float(v_seed%97u));
    float grime = dirt*clamp(smoothstep(420.,60.,v_tex.y)*.9+dust*(.4+.6*max(s.n.y,0.)),0.,1.);
    s.c = mix(s.c,vec3(.115,.095,.072),grime*.75);
    s.rough = mix(s.rough,.75,min(1.,grime*1.5+dirt*.12));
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
    if (v_uv.y > 3.) {                                           // the shadow under a car; or, of a grey, the haze of a fast wheel's spokes
        float a = v_uv.y-4.;
        if (v_uv.x < .05) return vec4(0.,0.,0.,a);
        vec3 none, p = F.cam.xyz+rel+n*200.;
        vec3 lit = heavens(vec3(0.,1.,0.))*(.35+.65*openness(p))+vec3(1.,.93,.82)*F.sun.w*.55*max(F.sun.y,0.)+lamps_at(p,n,-normalize(rel),.6,none);
        return vec4(lit*v_uv.x*a,a);
    }
    float white = 0.;
    if (v_kind == 4u && v_room.z > .5) {
        uint row = uint(v_room.z+.5)-1u, which = uint(v_room.w+.5)&7u, state = hurts[row].broken.x>>(2u*which)&3u;
        vec3 c = v_tex;
        vec2 e = on_pane(c,which)-struck(row,c,which);
        // Tempered glass falls out in crumbs, a few of which hold on to the rubber. A windscreen only goes white.
        if (state >= 2u && which != 0u) {
            if (noise(e*.11)*.6+noise(e*.027+9.)*.4 > .24) discard;
            white = .5;
        } else if (state != 0u) white = crazed(e,state >= 2u ? 1. : 0.);
    }
    vec3 v = normalize(rel), r = reflect(v,n);
    float f = .06+.94*pow(1.-clamp(dot(-v,n),0.,1.),5.);
    vec3 at = F.cam.xyz+rel, c = (abroad(at) && housed(at) ? hall(at,r) : street(r,open_to(at,n,1700.)))*f;
    float sun = pow(max(dot(r,F.sun.xyz),0.),2600.)*F.sun.w*(1.-grey());
    if (sun > .01) c += vec3(1.,.9,.72)*sun*3.*sunlight(rel,n);
    vec3 shine;
    lamps_at(F.cam.xyz+rel,n,-v,.1,shine);
    vec3 day = heavens(vec3(0.,1.,0.));
    c = mix(c,mix(day,vec3(dot(day,vec3(.3,.5,.2))),.8)*(.6+.6*open_to(F.cam.xyz+rel,n,400.)),white);
    return vec4(c+shine*.12,mix(f+(1.-f)*.34,1.,white*.85));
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
    oColour = pane(rel,flat_n);
    return;
#endif
    uint flags = uint(material[m].b.a), kind = v_kind, own = v_kind == 1u ? uint(v_room.x+.5) : 0u;
    bool within = (own & 0x2800u) == 0x2800u;                  // the inside of the liner (ocean.py)
    if (within) burning = F.ship.x;
    if (v_kind == 4u) kind = 1u;
    // One program for everything keeps the card holding room for a shop's shelves on every brick. So there is one for the
    // plain materials (PLAIN; DENTS with what a blow does to them), one for leaves and wares, one for windows, one for the rest.
#if !defined(PLAIN) && !defined(WINDOWS) && !defined(SPECIAL)
#ifndef LEAVES
    if ((flags & 1u) != 0u && kind == 1u)
#endif
    {                                                          // leaves and flowers are cut out of a picture
        vec4 c = F.count.w != 0u ? texture(tColour,vec3(v_uv.x,1.-v_uv.y,material[m].a.x)) : vec4(material[m].b.rgb,step(dot(v_uv-.5,v_uv-.5),.2));
        bool ages = v_room.z > .5 && v_kind == 1u;
        float turns = .5;
        int what = 1;
        if (m == uint(size[0].z) && F.count.w != 0u) { what = foliage(c.a,tShape,ages,turns); if (what == 0) discard; }
        else if (c.a < .5) discard;
        s.c = c.rgb*material[m].b.rgb*tint*(.80+.4*rnd(v_seed))*(.86+.28*turns);
        bool wares = (flags & 32768u) != 0u;                    // a picture of things, with their relief (market_paint.py)
        if (what == 2) s.c = vec3(.075,.058,.044);
        else if (wares) s.c = c.rgb;
        else if (ages) {
            // Gold goes to some trees before others, and on each to some leaves; one tree in five has its fortnight in May.
            float late = rnd(v_seed+41u), turn = smoothstep(262.,300.,F.year.w)*(1.-smoothstep(330.,345.,F.year.w));
            vec3 own = mix(F.leaf.yzw,mix(vec3(1.05,1.05,.75),vec3(2.5,.75,.28),late),turn*(.35+.4*abs(late-.5)));
            s.c *= own*(1.+turn*(turns-.5)*vec3(.5,-.25,-.4));
            // Nearly white, and yet no lights: under a lamp the crown keeps most of it from itself.
            float may = blossom(ages);
            if (turns < may*.85) s.c = mix(vec3(.78,.55,.61),vec3(.80,.76,.73),rnd(v_seed+44u))*(.75+.25*c.g)*mix(1.,.45,F.hour.x);
        }
        if (!wares) thin = 1.;
        // Lit as one round crown, half of the leaves look away from the eye: those would mirror the whole sky.
        s.n = n; s.rough = mix(1.,.62,smoothstep(.05,.5,dot(flat_n,normalize(-rel))));
        if (wares && F.count.w != 0u) {
            vec4 r = texture(tShape,vec3(v_uv.x,1.-v_uv.y,material[m].a.x));
            s.rough = r.z; s.ao *= r.w;
            float turn = sign(g1.x*g2.y-g2.x*g1.y);
            vec3 a = (e1*g2.y-e2*g1.y)*turn, b = (e2*g1.x-e1*g2.x)*turn;
            vec2 q = r.xy*2.-1.;
            if (v_kind == 4u && dot(a,a) > 0. && dot(b,b) > 0.) s.n = normalize(n*sqrt(max(.05,1.-dot(q,q)))+normalize(a)*q.x+normalize(b)*q.y);
        }
        // light comes through a leaf
        float back = what == 2 || wares ? 0. : max(0.,-dot(flat_n,F.sun.xyz));
        s.emit = s.c*vec3(.55,.75,.18)*back*.35*F.sun.w*(1.-grey())*v_ao;
    }
#endif
#if !defined(PLAIN) && !defined(LEAVES) && !defined(SPECIAL)
#ifndef WINDOWS
    else if (m == M_GLASS || m == M_SHOP)
#endif
    {
        if (v_kind == 2u) glass(v_uv,v_room.xy,rel,v_seed,m==M_SHOP,trade_of(v_seed),(v_tint>>24)==0u?-rgb8(v_tint)-.01:vec3(1.),s);
        else if (kind == 1u && v_uv.x > -6.) {                 // whole numbers: which room it is
            vec2 w = floor(v_uv);
            uint which = v_seed^(uint(w.x+8.)*7919u+uint(w.y+8.)*104729u);
            glass(v_uv-w,vec2(1300.,1200.),rel,which,m==M_SHOP,int(rnd(which)*4.99),vec3(1.),s);
            // a carriage after dark
            if (v_kind == 4u && (uint(v_room.x)&64u) != 0u) s.emit += (1.-s.mirror)*vec3(1.,.90,.66)*(.26+.34*(v_uv.y-w.y));
        }
        else {
            vec3 v = normalize(rel), r = reflect(v,flat_n);
            float f = .05+.95*pow(max(0.,1.-abs(dot(v,flat_n))),5.);
            s.emit = mix(vec3(.05,.06,.06)*(1.-.8*F.hour.x),heavens(vec3(r.x,abs(r.y),r.z)),f+.1); s.c = vec3(0.); s.rough=.1;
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
        pick(m,v_tex,n,takes?tint:vec3(1.),s);
#ifndef PLAIN
        if ((flags & 128u) != 0u) {                              // a colour of its own, packed into the corner
            uint c = uint((v_uv.x+8.)*(65535./16.)+.5);
            s.c = rgb8((c>>11)*255u/31u | ((c>>5)&63u)*255u/63u<<8 | (c&31u)*255u/31u<<16);
            bool seat = v_uv.y >= 2. && v_uv.y < 3.;             // seats and linings: the lamp inside lights them
            if (v_uv.y >= 3.) s.c = mix(s.c,tint*.55,smoothstep(1500.,6000.,length(rel)));    // shut lines
            s.metal = v_uv.y > 1. && v_uv.y < 2. ? .85 : 0.; s.rough = fract(v_uv.y);
            if (seat && (uint(v_room.x)&64u) != 0u) s.emit = s.c*vec3(1.,.86,.62)*.75;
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
                float r = length(c-d.xyz);
                if (r > d.w) continue;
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
            uint k = hash(v_seed)%64u;
            vec4 t = F.count.w != 0u ? texture(tSigns,(vec2(k%4u,k/4u)+clamp(vec2(v_uv.x,1.-v_uv.y),0.01,.99))/vec2(4.,16.)) : vec4(1.,1.,1.,0.);
            if (t.a < .35) { if (v_kind == 2u) discard; s.c = tint*.6; } else s.c = t.rgb;
            s.emit = t.rgb*step(.35,t.a)*F.hour.z*.8;
            s.rough = .45;
        }
        if ((flags & 16u) != 0u) {                               // posters
            uint k = hash(v_seed+uint(v_uv.x))%32u;
            vec2 q = vec2(fract(v_uv.x),1.-v_uv.y);
            s.c = F.count.w != 0u ? texture(tPosters,(vec2(k%8u,k/8u)+clamp(q,.01,.99))/vec2(8.,4.)).rgb : vec3(.6,.3,.2);
            s.emit = s.c*F.hour.z*.5;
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
            } else { s.emit = s.c*vec3(1.,.72,.42)*F.hour.z*.55; s.c = s.c*.12+.015; s.rough = .22; }
        }
        if ((flags & 4096u) != 0u) {                     // sooty roof glass: bright from below, a dull mirror from above
            float grime = .75+.5*noise(v_tex.xz*.003+v_tex.y*.002);
            if (v_uv.x > .5 || flat_n.y < -.12) {
                s.emit = heavens(vec3(0.,1.,0.))*vec3(1.25,1.15,.95)*grime*.75;
                s.emit += vec3(1.,.9,.7)*F.sun.w*.16*grime*(1.-grey());
                s.c = vec3(.05);
            } else { s.c = vec3(.10,.11,.11)*grime; s.emit = vec3(1.,.70,.36)*F.hour.z*.16*grime; s.rough = .16; }
        }
        if ((flags & 8192u) != 0u) {                    // a ship's window: dark glass by day, by night the colour of its corner
            vec3 v = normalize(rel), r = reflect(v,flat_n);
            float f = .05+.95*pow(max(0.,1.-abs(dot(v,flat_n))),5.);
            s.emit = (within ? vec3(0.) : heavens(vec3(r.x,abs(r.y),r.z))*(f+.08))+tint*burning*1.5*v_room.y;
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
            float on = lit_up()*2.2;
            if (kind == 1u && lens >= 1 && lens <= 3) {
                float t = mod(F.cam.w+(v_room.x > 1.5 ? 15. : 0.),30.);
                int show = t < 12. ? 3 : (t < 14.5 ? 2 : 1);
                if (t > 28.5) show = lens==2 ? 2 : 1;
                on = lens == show || (t > 28.5 && lens < 3) ? 2.4 : .03;
                glow = lens==1 ? vec3(1.,.06,.03) : (lens==2 ? vec3(1.,.45,.03) : vec3(.05,1.,.42));
                s.c = glow*.12;
            } else if (kind == 1u && v_room.y > .5) {   // neon
                glow = tint*1.7+.04; s.c = tint*.6; on = .12+F.hour.z*1.7;
            }
            else if (lens == 5) { glow = vec3(1.,.94,.78); s.c = vec3(.8,.78,.7); on = F.hour.z*.8; }
            else s.c = vec3(.72,.70,.64);
            s.emit = glow*on;
            s.rough = .3;
        }
#endif
    }
#endif
    s.n = normalize(to_world(s.n));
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
    if (module != 0xFFFFu) {
        vec2 q = vec2(v_uv-vec2(c)), dx = dFdx(v_uv), dy = dFdy(v_uv);
        vec3 at = vec3(q,float(module));
        vec4 a = textureGrad(tModule,at,dx,dy), b = textureGrad(tModuleN,at,dx,dy), w = textureGrad(tModuleW,at,dx,dy);
        float own = clamp(dot(w,vec4(1.)),0.,1.);
        vec3 paint = rgb8(f.paint)*w.z+rgb8(f.frame)*w.w;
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
            glass(q,vec2(f.cw,f.ch),rel,seed,shop,trade_of(seed),!shop && v_mat==M_ALU?-rgb8(f.paint)-.01:vec3(1.),z);
            float share = clamp(shop ? g*2. : g,0.,1.);
            s.emit = z.emit*share;
            s.c *= 1.-share;
            s.rough = mix(s.rough,.1,share);
        }
    }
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
