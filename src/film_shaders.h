// GLSL of film_gl.cpp. `head` of city_shaders.h goes before all of it: the frame, F, is the set's; `surface` before what is lit.
// Places in the shaders are city units (434 a metre, y up); what comes in metres says so.
#pragma once
namespace trmod { namespace filmgl { namespace glsl {
const char* const full_vs = R"GLSL(
layout(location=0) out vec2 v_q;
void main() { vec2 p = vec2((gl_VertexID<<1)&2,gl_VertexID&2); v_q = p; gl_Position = vec4(p*2.-1.,1.,1.); }
)GLSL";

// ---------------------------------------------------------------------------------------- moving models (film_model.h)
const char* const model_rows = R"GLSL(
struct Inst { vec4 place[3]; vec4 more; vec4 tint; vec4 flat_; };          // metres of the model to city units; first bone, first corner of its shape or -1, how far to the next, seed
layout(std430, binding=29) readonly buffer Insts { Inst inst[]; };
layout(std430, binding=30) readonly buffer Bones { vec4 bones[]; };              // rows of the matrices
layout(std430, binding=17) readonly buffer Shapes { uvec2 shapes[]; };           // of this moment: place in 48 bits, the way it looks in 16
layout(location=0) uniform vec4 uModel;       // first instance, material, corners of the model, flags
layout(location=1) uniform vec4 uCast;        // the shadow view: centre, radius
layout(location=2) uniform vec4 uFrom;        // a shape's lowest corner, its size
layout(location=3) uniform vec4 uKey;         // a weak light from the camera's side: colour, how strong
struct Skin { vec4 colour; vec4 how; ivec4 pic; };             // rough, metal, emit, relief; layer or -1, flags
layout(std140, binding=12) uniform Skins { Skin skins[64]; };
)GLSL";
const char* const model_vs = R"GLSL(
layout(location=0) in vec3 aPos;
layout(location=1) in vec4 aNor;
layout(location=2) in vec4 aTan;
layout(location=3) in vec2 aUV;
layout(location=4) in uvec4 aBone;
layout(location=5) in vec4 aWeight;
layout(location=6) in vec4 aAo;
layout(location=11) out vec3 v_t;
layout(location=12) out vec3 v_b;
layout(location=13) flat out int v_inst;
layout(location=14) out vec3 v_rest;
vec4 shape_at(uint k, out vec3 n) {
    uvec2 q = shapes[k];
    ivec3 p = ivec3(int(q.x<<16)>>16,int(q.x)>>16,int(q.y<<16)>>16);
    vec2 e = vec2(int(q.y<<8)>>24,int(q.y)>>24)/127.;
    n = vec3(e,1.-abs(e.x)-abs(e.y));
    if (n.z < 0.) n.xy = (1.-abs(n.yx))*vec2(n.x < 0. ? -1. : 1.,n.y < 0. ? -1. : 1.);
    n = normalize(n);
    return vec4((vec3(p)+32768.)/65535.*uFrom.w+uFrom.xyz,1.);
}
void main() {
    int id = int(uModel.x+.5)+gl_InstanceID;
    Inst t = inst[id];
    vec4 p = vec4(aPos,1.);
    vec3 n = aNor.xyz, tn = aTan.xyz;
    if (t.more.y > -.5) {
        uint at = uint(t.more.y+.5)+uint(gl_VertexID);
        vec3 na, nb;
        vec4 a = shape_at(at,na), b = shape_at(at+uint(uModel.z+.5),nb);
        p = mix(a,b,t.more.z);
        n = normalize(mix(na,nb,t.more.z));
        tn = normalize(tn-n*dot(tn,n));
    }
    int o = int(t.more.x+.5)*3;
    vec4 m0 = vec4(0.), m1 = vec4(0.), m2 = vec4(0.);
    for (int k=0;k<4;++k) {
        int b = o+int(aBone[k])*3;
        m0 += bones[b]*aWeight[k]; m1 += bones[b+1]*aWeight[k]; m2 += bones[b+2]*aWeight[k];
    }
    vec4 q = vec4(dot(m0,p),dot(m1,p),dot(m2,p),1.);
    n = vec3(dot(m0.xyz,n),dot(m1.xyz,n),dot(m2.xyz,n));
    tn = vec3(dot(m0.xyz,tn),dot(m1.xyz,tn),dot(m2.xyz,tn));
    vec3 w = vec3(dot(t.place[0],q),dot(t.place[1],q),dot(t.place[2],q));
    n = vec3(dot(t.place[0].xyz,n),dot(t.place[1].xyz,n),dot(t.place[2].xyz,n));
    tn = vec3(dot(t.place[0].xyz,tn),dot(t.place[1].xyz,tn),dot(t.place[2].xyz,tn));
    v_rel = w-F.cam.xyz;
    v_n = n; v_t = tn; v_b = cross(n,tn)*sign(aTan.w);
    v_tex = q.xyz; v_uv = aUV; v_ao = aAo.x; v_rest = aPos;
    v_axis = vec4(1.,0.,0.,1.); v_mat = 0u; v_tint = 0xFFFFFFFFu; v_seed = uint(t.more.w); v_kind = 1u; v_room = vec4(0.);
    v_inst = id;
#ifdef SHADOW
    vec3 c = v_rel-uCast.xyz;
    gl_Position = vec4(dot(c,F.light[0].xyz)/uCast.w,dot(c,F.light[1].xyz)/uCast.w,max(-1.,-dot(c,F.light[2].xyz)/F.light[0].w),1.);
#else
    gl_Position = clip_pos(v_rel);
#endif
}
)GLSL";
const char* const model_fs = R"GLSL(
layout(binding=58) uniform sampler2DArray tOwn;
layout(binding=59) uniform sampler2DArray tOwnShape;
layout(location=11) in vec3 v_t;
layout(location=12) in vec3 v_b;
layout(location=13) flat in int v_inst;
layout(location=14) in vec3 v_rest;
#ifdef HERS
layout(location=40) uniform vec4 uHers[15];
#endif
// A corner may have no normal (two sides of one sheet that cancel out): then as the triangle lies. A number that is none spreads over the whole picture.
vec3 way(vec3 a, vec3 other) { float l = dot(a,a); return l > 1e-10 ? a*inversesqrt(l) : other; }
void main() {
    Skin k = skins[int(uModel.y+.5)];
    int flags = k.pic.y;
    vec3 rel = v_rel, lies = way(cross(dFdx(rel),dFdy(rel)),vec3(0.,1.,0.)), n = way(v_n,lies);
    if (((flags&1) != 0 || dot(v_n,v_n) <= 1e-10) && dot(n,rel) > 0.) n = -n;
    vec3 flat_n = n;
    float shine = uModel.w*(uCast.x >= 0. ? smoothstep(uCast.x+.04,uCast.x-.28,v_rest.y) : 1.);          // it wakes from below
    vec4 c = vec4(1.), h = vec4(.5,.5,1.,1.);
    if (k.pic.x >= 0) {
        c = texture(tOwn,vec3(v_uv,k.pic.x)); h = texture(tOwnShape,vec3(v_uv,k.pic.x));
        if ((flags&2) != 0 && c.a < .5) discard;
        vec2 q = h.xy*2.-1.;
        n = normalize(n*sqrt(max(.04,1.-dot(q,q)))+way(v_t,vec3(0.))*q.x+way(v_b,vec3(0.))*q.y);
    }
    // Of a coarse form the bent normals of the edge turn away from the lens, and there everything would throw back the whole sky.
    vec3 v = normalize(-rel);
    float faces = dot(n,v);
    if (faces < .12) n = normalize(n+v*(.12-faces));
    Surf s = Surf(c.rgb*k.colour.rgb*inst[v_inst].tint.rgb,n,clamp(h.z*k.how.x,.04,1.),k.how.y,h.w*v_ao,0.,vec3(0.),0.);
    if ((flags&4) != 0) s.emit += s.c*(max(0.,-dot(flat_n,F.sun.xyz))*.55*F.sun.w*(1.-grey())*sunlight(rel,F.sun.xyz)+.06*(1.-F.hour.x));
    if (k.how.z > 0.) s.emit += c.rgb*k.colour.rgb*k.how.z*shine;
    snow_here = (flags&64) != 0 ? 0. : 1.;
#ifdef HERS
    if (inst[v_inst].tint.a > 1.5) {                          // the stage editor: Lara at Home in the engine's own light, six sides and what the film lights
        vec3 m = vec3(n.x,-n.y,n.z), q = m*m, u = step(vec3(0.),m);
        vec3 l = q.x*mix(uHers[1].rgb,uHers[0].rgb,u.x)+q.y*mix(uHers[3].rgb,uHers[2].rgb,u.y)+q.z*mix(uHers[5].rgb,uHers[4].rgb,u.z);
        for (int i = 0; i < int(uHers[6].x); ++i) {
            vec3 to = uHers[7+2*i].xyz-rel;
            float d = length(to), r = uHers[7+2*i].w;
            l += uHers[8+2*i].rgb*max(0.,dot(n,to/max(d,1.)))*r*r/(d*d+r*r);          // half as much at its reach, as the old games have it
        }
        float w = (flags&32) != 0 ? c.a*k.colour.a : 1.;
        oColour = vec4(c.rgb*k.colour.rgb*l*2.*w,w);
        return;
    }
#endif
    vec3 o = light(s,rel,flat_n);
    if ((flags&16) != 0) {                                    // a clear skin over it: an eye, wet scales, lacquer
        float f = .035+.965*pow(clamp(1.-dot(v,n),0.,1.),5.);
        vec3 r = reflect(-v,mix(n,flat_n,.6));
        o += mix(vec3(.10,.09,.08)*(1.-F.hour.x),heavens(r),smoothstep(-.15,.25,r.y))*f*.8*openness(F.cam.xyz+rel);
        o += vec3(1.,.93,.82)*pow(max(dot(r,F.sun.xyz),0.),420.)*min(F.sun.w,2.)*4.*(1.-grey());
    }
    o += s.c*uKey.rgb*uKey.w*(.35+.65*max(0.,dot(n,normalize(v+vec3(0.,.35,0.)))));
    o = mix(o,inst[v_inst].flat_.rgb,inst[v_inst].flat_.a);
    if (no_number(o)) o = vec3(0.);
    oColour = finish(clamp(o,0.,64.),rel);
    float a = c.a*k.colour.a*inst[v_inst].tint.a*((flags&8) != 0 ? min(1.,shine) : 1.);
    if ((flags&32) != 0) oColour = vec4(oColour.rgb*a,a);
}
)GLSL";
const char* const model_shadow_fs = R"GLSL(
layout(binding=58) uniform sampler2DArray tOwn;
void main() {
    Skin k = skins[int(uModel.y+.5)];
    if ((k.pic.y&32) != 0) discard;
    if ((k.pic.y&2) != 0 && k.pic.x >= 0 && texture(tOwn,vec3(v_uv,k.pic.x)).a < .5) discard;
}
)GLSL";

// ---------------------------------------------------------------------------------------- what is behind, what is before
#define FILM_DEPTH R"GLSL(
layout(binding=60) uniform sampler2D tDepth;
float away(vec2 uv) {                        // how far the point of the picture is, units along the view's axis; 1e9 the sky
    float z = textureLod(tDepth,uv,0.).r;
    if (z >= .9999999) return 1e9;
    return F.proj[3][2]/(2.*z-1.+F.proj[2][2]);
}
vec3 ray(vec2 uv) {                          // from the lens through the point, y up; its length: one along the axis
    vec2 q = (uv*2.-1.)/vec2(F.proj[0][0],F.proj[1][1]);
    vec3 d = F.row[0].xyz*q.x+F.row[1].xyz*q.y-F.row[2].xyz;
    return vec3(d.x,-d.y,d.z);
}
)GLSL"
const char* const near_depth = FILM_DEPTH;

// ---------------------------------------------------------------------------------------- soft things: every grain works out for itself where it is
const char* const fx_rows = R"GLSL(
struct Fx { vec4 p; vec4 to; vec4 c; vec4 t; vec4 how; vec4 way; vec4 more; vec4 base; vec4 line; };      // base: where the film's 0 0 0 lies, units
// p: place (metres of the set), size in metres; to: the other end or way, strength; c: colour, kind; t: seconds since it began, how long it goes on, seed, count;
// line: half of a line they come from, metres, and 1: they come to lie where they began. uWhich: which row, 1: it goes into the live level.
// how: life of a grain, growth, rise, drag; way: wind (metres a second) xyz, spread; more: opacity, stretch, glow, fall
layout(std430, binding=29) readonly buffer Effects { Fx fx[]; };
layout(location=0) uniform vec4 uWhich;
)GLSL";
const char* const fx_vs = R"GLSL(
layout(location=0) out vec2 v_q;
layout(location=1) out vec3 v_rel2;
layout(location=2) flat out vec4 v_c;          // colour, how much
layout(location=3) flat out vec4 v_k;          // kind, seed, age 0..1, size in units
layout(location=4) flat out vec4 v_m;          // glow, stretch
layout(location=5) flat out vec4 v_l;          // the live level: what light lies round the place it comes from, 1
layout(binding=61) uniform sampler2D tLevel;   // the live level's picture without the film, small
const float M = 434.;
float r_(int i, int k, float seed) { return rnd(uint(i)*73u+uint(k)*1973u+uint(seed)*7919u); }
vec4 on_glass(vec3 rel) { vec3 l = vec3(rel.x,-rel.y,rel.z); return F.proj*vec4(dot(F.row[0].xyz,l),dot(F.row[1].xyz,l),dot(F.row[2].xyz,l),1.); }
vec3 level_light(vec3 rel, float wide) {       // sixteen looks round a place of the live level; if the lens does not see it, all over the picture
    vec4 c = on_glass(rel);
    vec2 m = vec2(.5), r = vec2(.42);
    if (c.w > 1.) {
        vec2 q = c.xy/c.w*.5+.5;
        float k = clamp(wide*F.proj[1][1]/c.w*.5,.03,.25);
        if (all(greaterThan(q,vec2(-.1))) && all(lessThan(q,vec2(1.1)))) { m = q; r = vec2(k*F.port.y*F.port.z,k); }
    }
    vec4 sum = vec4(0.);
    for (int i=0;i<16;++i) {
        float a = float(i)*2.399963;
        vec2 uv = m+r*sqrt((float(i)+.5)/16.)*vec2(cos(a),sin(a));
        if (all(greaterThan(uv,vec2(0.))) && all(lessThan(uv,vec2(1.)))) sum += vec4(textureLod(tLevel,uv,0.).rgb,1.);
    }
    return sum.rgb/max(sum.a,1.);
}
vec3 ball(int i, int k, float s) { vec3 q = vec3(r_(i,k,s),r_(i,k+1,s),r_(i,k+2,s))*2.-1.; return q/max(1.,length(q)); }
void main() {
    Fx e = fx[int(uWhich.x+.5)];
    int i = gl_InstanceID, kind = int(e.c.w+.5);
    float seed = e.t.z, life = e.how.x*(.7+.6*r_(i,0,seed)), t = e.t.x;
    // What goes on is born again and again; what happens once is born in its first moments.
    bool once = e.t.y <= .001;
    float born = once ? r_(i,1,seed)*.12*life : r_(i,1,seed)*life, age = t-born, a;
    if (once) a = age/life; else {
        float n = floor(age/life);
        a = age/life-n;
        i += int(n)*977;
        if (n < 0. || (t-a*life) > e.t.y) a = -1.;
    }
    vec3 p = e.p.xyz, v = vec3(0.);
    float s = e.p.w*(.55+.9*r_(i,2,seed)), sec = max(a,0.)*life, much = 1.;
    vec3 way = e.to.xyz-e.p.xyz;
    float grown = 1.+e.how.y*sec, extra = e.more.y;
    p += e.line.xyz*(r_(i,14,seed)*2.-1.);
    if (kind == 0 || kind == 1) {                                                       // puffs; flames are puffs that shine
        vec3 out_ = ball(i,3,seed);
        float drag = (1.-exp(-e.how.w*sec))/max(e.how.w,.001);
        p += out_*e.way.w+way*drag*(.7+.6*r_(i,7,seed))+out_*vec3(1.,.5,1.)*e.p.w*.35*drag;
        p.y += e.how.z*sec-.5*e.more.w*sec*sec;
        p += e.way.xyz*(sec-drag*exp(-sec));
        p += vec3(sin(sec*1.3+r_(i,8,seed)*6.),.4*sin(sec*1.9+r_(i,9,seed)*6.),cos(sec*1.1+r_(i,10,seed)*6.))*e.p.w*.18*sec;
        s *= grown;
        much = smoothstep(0.,.12,a)*(1.-smoothstep(.45,1.,a));
        if (kind == 1) { s *= 1.-.75*a; much = smoothstep(0.,.08,a)*(1.-smoothstep(.55,1.,a)); }
    } else if (kind == 10) {                                                            // thrown up by a blow: low, outwards, ragged
        float w = r_(i,3,seed)*6.2831853, drag = (1.-exp(-e.how.w*sec))/max(e.how.w,.001);
        vec3 out_ = vec3(cos(w),0.,sin(w));
        s = e.p.w*(.45+1.1*r_(i,2,seed)*r_(i,2,seed));
        p += out_*s*.7+(out_*e.way.w*(.2+r_(i,4,seed))+way*(.4+.9*r_(i,7,seed))+vec3(0.,e.how.z*(.15+r_(i,6,seed)),0.))*drag+e.way.xyz*sec*.35;
        p.y = max(p.y-.5*e.more.w*sec*sec,e.p.y+s*.1);
        s *= grown;
        much = smoothstep(0.,.05,a)*(1.-smoothstep(.15,1.,a));
    } else if (kind == 11) {                                                            // a pair of eyes that throw the light back
        a = 0.; s = e.p.w;
        p += .012*vec3(sin(t*.9+seed*1.7),.6*sin(t*1.3+seed*2.9),0.);
    } else if (kind == 12) {                                                            // the fire at a muzzle: two tongues and a star, another shape every sixtieth of a second
        seed += floor(t*60.)*31.; a = t < e.how.y ? 0. : -1.; much = 1.-.4*t/max(e.how.y,.001);
        s = e.p.w*(.75+.5*r_(i,3,seed))*(i == 1 ? .62 : 1.); extra = i == 2 ? 1. : 0.;
    } else if (kind == 2 || kind == 9) {                                                // sparks, grit, shards: they fly and fall; 9: stones and clods, which turn
        if (kind == 9) s = e.p.w*(.35+2.4*pow(r_(i,2,seed),5.));
        vec3 out_ = normalize(ball(i,3,seed)+vec3(0.,.35,0.)+1e-4);
        v = way*(.5+r_(i,7,seed))+out_*e.way.w*(.3+.9*r_(i,6,seed));
        float drag = (1.-exp(-e.how.w*sec))/max(e.how.w,.001);
        p += v*drag+e.way.xyz*sec*.4; p.y += e.how.z*sec-.5*e.more.w*sec*sec;
        v = v*exp(-e.how.w*sec)+vec3(0.,e.how.z-e.more.w*sec,0.)+e.way.xyz*.4;
        much = 1.-smoothstep(.6,1.,a);
        if (kind == 9) { much = 1.-smoothstep(.85,1.,a); if (e.line.w > 0.) p.y = max(p.y,e.p.y+s*.3); }
    } else if (kind == 3) {                                                             // falling round the lens, for ever
        vec3 box = vec3(e.way.w), g = vec3(r_(i,3,seed),r_(i,4,seed),r_(i,5,seed))*box;
        float down = e.how.z*(.7+.6*r_(i,6,seed));
        v = vec3(e.way.x,-down,e.way.z);
        vec3 at = g+v*F.cam.w+vec3(sin(F.cam.w*1.1+r_(i,8,seed)*6.),0.,cos(F.cam.w*.9+r_(i,9,seed)*6.))*.25;
        vec3 cam = (F.cam.xyz-e.base.xyz)/M;
        p = cam+mod(at-cam+box*.5,box)-box*.5;
        a = .5; much = smoothstep(.25,.9,length(p-cam))*(1.-smoothstep(.40,.5,length(p-cam)/box.x));
    } else if (kind == 4) {                                                             // one still light
        a = clamp(t/max(e.t.y,.001),0.,1.);
        s = e.p.w;
        much = 1.;
    } else if (kind == 7) {                                                             // arrows: from a line to a line, over an arc
        a = t < born ? -1. : age/life;
        vec3 side = normalize(cross(vec3(0.,1.,0.),way+1e-4));
        vec3 from = p+side*(r_(i,3,seed)-.5)*e.way.w+vec3(0.,(r_(i,4,seed)-.5)*.5,0.), goal = e.to.xyz+side*(r_(i,5,seed)-.5)*e.way.w*1.2+normalize(way+1e-4)*(r_(i,6,seed)-.5)*e.way.w*.6;
        float arc = length(way)*.22*(.8+.4*r_(i,7,seed));
        p = mix(from,goal,a)+vec3(0.,4.*a*(1.-a)*arc,0.);
        v = (goal-from+vec3(0.,4.*(1.-2.*a)*arc,0.))/life;
        much = 1.; s = e.p.w;
    } else if (kind == 8) {                                                             // rings that widen on water: how.w unused, way.w how wide
        p += vec3(r_(i,3,seed)-.5,0.,r_(i,4,seed)-.5)*e.p.w*.6;
        s = mix(e.p.w,e.p.w+e.way.w,sqrt(max(a,0.)))*(.8+.4*r_(i,2,seed));
        much = smoothstep(0.,.05,a)*(1.-a)*(1.-a);
    } else if (kind == 5) {                                                             // a stream from here to there, winding
        a = fract(r_(i,1,seed)+t*e.how.z*(.7+.6*r_(i,6,seed)));
        float w = r_(i,3,seed)*6.2831853+a*9.+t*2., q = e.way.w*sin(a*3.14159)*(.35+.65*r_(i,4,seed));
        vec3 d = normalize(way+1e-5), x = normalize(cross(d,abs(d.y) > .9 ? vec3(1.,0.,0.) : vec3(0.,1.,0.))), y = cross(x,d);
        p += way*a+(x*cos(w)+y*sin(w))*q+(x*sin(a*7.+t*3.)+y*cos(a*5.-t*2.))*e.way.w*.25*sin(a*3.14159);
        v = way;
        float head = clamp(t/max(e.how.x,.05),0.,1.);
        much = step(a,head)*smoothstep(0.,.06,a)*(1.-smoothstep(.88,1.,a));
        s *= .5+r_(i,5,seed);
    }
    if (a < 0. || a > 1.) much = 0.;
    vec3 rel = p*M+e.base.xyz-F.cam.xyz;
    v_q = vec2((int[6](0,1,2,2,1,3)[gl_VertexID])&1,(int[6](0,1,2,2,1,3)[gl_VertexID])>>1)*2.-1.;
    float size = s*M;
    float d = length(rel);
    if (kind == 2 || kind == 3 || kind == 7 || kind == 9) { float least = d*F.port.w*1.3; if (size < least) { much *= size/least; size = least; } }
    if (kind == 11) size = max(size,6.6*d*F.port.w/F.proj[1][1]);                       // an eye never under two points of the picture
    vec3 l = vec3(rel.x,-rel.y,rel.z), w = vec3(dot(F.row[0].xyz,l),dot(F.row[1].xyz,l),dot(F.row[2].xyz,l));
    vec2 q = v_q*size;
    if (kind == 9) {                                                                    // it turns: narrower and wider, in and out of the light
        float b = r_(i,11,seed)*6.2831853+(r_(i,12,seed)-.5)*14.*sec, f = cos(r_(i,8,seed)*6.2831853+(3.+9.*r_(i,9,seed))*sec);
        q = v_q*vec2(1.,.40+.60*abs(f))*size;
        q = vec2(cos(b)*q.x-sin(b)*q.y,sin(b)*q.x+cos(b)*q.y);
        extra = .62+.38*f;
    } else if (kind == 11) {                                                            // the lids: how.x
        float b = (r_(0,11,seed)-.5)*.22;
        q = vec2(v_q.x,v_q.y*max(e.how.x,.02))*size+vec2(i == 0 ? -.5 : .5,0.)*e.way.w*M;
        q = vec2(cos(b)*q.x-sin(b)*q.y,sin(b)*q.x+cos(b)*q.y);
    } else if (kind == 12) {
        vec3 u = normalize(way+vec3(0.,1e-4,0.));
        u.y = -u.y;
        vec2 z = vec2(dot(F.row[0].xyz,u),dot(F.row[1].xyz,u));
        float n = length(z), b = r_(i,11,seed)*6.2831853;
        vec2 x = n > 1e-3 ? z/n : vec2(1.,0.);
        q = i == 2 ? vec2(cos(b)*v_q.x-sin(b)*v_q.y,sin(b)*v_q.x+cos(b)*v_q.y)*size*.42 : x*((v_q.x*.5+.5)*n*size)+vec2(-x.y,x.x)*v_q.y*size*.24;
    } else if (e.more.y > 0.) {                                                               // drawn out along the way it goes
        vec3 u = v*M*e.more.y;
        u.y = -u.y;
        vec2 z = vec2(dot(F.row[0].xyz,u),dot(F.row[1].xyz,u));
        float n = length(z);
        vec2 x = n > 1e-3 ? z/n : vec2(1.,0.);
        q = x*(v_q.x*(size+n*.5))+vec2(-x.y,x.x)*v_q.y*size;
    } else if (kind == 0 || kind == 1 || kind == 10) {
        float b = r_(i,11,seed)*6.2831853+(r_(i,12,seed)-.5)*.8*sec;
        if (kind == 1) b = (r_(i,11,seed)-.5)*.5;
        q = vec2(cos(b)*q.x-sin(b)*q.y,sin(b)*q.x+cos(b)*q.y);
        if (kind == 1) q.y *= 1.7;
    }
    if (kind == 8) {                                                                    // it lies on the water
        rel += vec3(v_q.x*size,6.,v_q.y*size);
        l = vec3(rel.x,-rel.y,rel.z);
        w = vec3(dot(F.row[0].xyz,l),dot(F.row[1].xyz,l),dot(F.row[2].xyz,l));
    } else w.xy += q;
    v_rel2 = rel;
    gl_Position = F.proj*vec4(w,1.);
    v_c = vec4(e.c.rgb,much*e.more.x*e.to.w);
    v_k = vec4(float(kind),r_(i,13,seed)*64.,a,size);
    v_m = vec4(e.more.z,extra,d,0.);
    v_l = uWhich.y > .5 && (kind == 0 || kind == 2 || kind == 9 || kind == 10) ? vec4(level_light(e.p.xyz*M+e.base.xyz-F.cam.xyz,max(1.2,length(e.line.xyz))*M),1.) : vec4(0.);
    if (much <= .001) gl_Position = vec4(2.,2.,2.,1.);
}
)GLSL";
const char* const fx_fs = R"GLSL(
layout(location=0) in vec2 v_q;
layout(location=1) in vec3 v_rel2;
layout(location=2) flat in vec4 v_c;
layout(location=3) flat in vec4 v_k;
layout(location=4) flat in vec4 v_m;
layout(location=5) flat in vec4 v_l;
// In the live level nothing is lighter than what lies round it: its own hue, that light, more for snow than for smoke.
vec3 in_level(vec3 own, float shade) {
    const vec3 w = vec3(.2126,.7152,.0722);
    float a = max(dot(own,w),.01), b = dot(v_l.rgb,w);
    return mix(own/a,v_l.rgb/max(b,1e-4),.5)*b*clamp(a/.55,.16,1.2)*shade;
}
void main() {
    int kind = int(v_k.x+.5);
    float r = length(v_q);
    vec2 uv = gl_FragCoord.xy*F.port.zw;
    float here = 1./gl_FragCoord.w, soft = kind == 0 || kind == 1 || kind == 10 ? clamp((away(uv)-here)/(v_k.w*.8+1.),0.,1.)*smoothstep(20.,260.,here) : away(uv) > here ? 1. : 0.;
    if (r > 1. || soft <= 0.) discard;
    if (kind == 0 || kind == 10) {
        float a = noise(v_q*1.7+v_k.y)*.55+noise(v_q*3.9+v_k.y*1.7)*.28+noise(v_q*8.3-v_k.y)*.17;
        float k = smoothstep(1.,.25,r+(.5-a)*(kind == 10 ? 1.7 : 1.15))*(1.-smoothstep(.62,1.,r))*v_c.a*soft;
        if (k < .003) discard;
        vec3 v = normalize(-v_rel2), right = normalize(cross(vec3(0.,1.,0.),v)), up = cross(v,right);
        vec3 n = normalize(right*v_q.x+up*v_q.y+v*sqrt(max(.05,1.-r*r))+(a-.5)*.9*up);
        if (v_l.w > 0.) { oColour = vec4(finish(in_level(v_c.rgb,.86+.24*n.y+.22*(a-.5))+v_c.rgb*v_m.x*vec3(1.,.42,.12),v_rel2).rgb*k,k); return; }
        float sun = sunlight_(v_rel2,F.sun.xyz)*F.sun.w*(1.-.85*grey());
        float through = pow(max(dot(-v,F.sun.xyz),0.),6.);
        vec3 warm = mix(vec3(1.34,1.20,.98),vec3(1.5,.72,.32),F.hour.y);
        vec3 shine, c = v_c.rgb*(warm*sun*(.30+.55*max(dot(n,F.sun.xyz)*.6+.4,0.)+through*(1.-k)*.9)+mix(vec3(.33,.40,.50),vec3(.030,.040,.068),F.hour.x)*(.75+.35*n.y)*openness(F.cam.xyz+v_rel2)
            +lamps_at(F.cam.xyz+v_rel2,n,v,1.,shine)*.7);
        c += v_c.rgb*v_m.x*vec3(1.,.42,.12);
        oColour = vec4(finish(c,v_rel2).rgb*k,k);
        return;
    }
    if (kind == 1) {
        float a = noise(v_q*vec2(2.6,1.6)+vec2(v_k.y,v_k.y-F.cam.w*3.1))*.6+noise(v_q*vec2(6.1,3.7)+vec2(v_k.y*2.,-F.cam.w*6.3))*.4;
        float body = smoothstep(1.,.1,r+(.5-a)*1.3)*(1.-.35*max(v_q.y,0.));
        float k = body*v_c.a*soft;
        vec3 c = mix(v_c.rgb*vec3(.55,.16,.05),v_c.rgb,smoothstep(.15,.6,body));
        c = mix(c,vec3(1.5,1.25,.8)*max(v_c.r,.5),smoothstep(.55,.95,body)*(1.-v_k.z));
        oColour = vec4(c*k*v_m.x,k*.25);
        return;
    }
    if (kind == 8) {                                                                    // one crest and the hollow behind it: the one takes the sky, the other the deep
        float x = (r-.86)/.10, crest = exp(-x*x), y = (r-.70)/.11, hollow = exp(-y*y);
        vec2 out_ = v_q/max(r,1e-3), eye = normalize(v_rel2.xz);
        float side = dot(out_,eye), k = (crest*(.45+.55*max(side,0.))+hollow*.5)*v_c.a*soft*(1.-smoothstep(.97,1.,r));
        if (k < .003) discard;
        vec3 c = mix(vec3(.02,.03,.035),v_c.rgb*mix(vec3(1.),vec3(.06,.08,.13),F.hour.x),crest/(crest+hollow+1e-4));
        oColour = vec4(finish(c,v_rel2).rgb*k,k);
        return;
    }
    if (kind == 9) {                                                                    // a stone of five to seven corners
        float a = atan(v_q.y,v_q.x), w = 6.2831853/(5.+floor(fract(v_k.y*.37)*3.)), e = cos(floor(.5+a/w)*w-a)*r, edge = .60+.17*sin(a*2.+v_k.y)+.10*sin(a*3.+v_k.y*2.), f = max(fwidth(e),.02);
        float k = (1.-smoothstep(edge-f,edge+f,e))*v_c.a;
        if (k < .003) discard;
        vec3 none, c = v_l.w > 0. ? in_level(v_c.rgb,v_m.y*1.15) : v_c.rgb*(mix(vec3(.33,.40,.50),vec3(.030,.040,.068),F.hour.x)*openness(F.cam.xyz+v_rel2)
            +vec3(1.34,1.20,.98)*F.sun.w*(1.-.85*grey())*v_m.y*.8*sunlight_(v_rel2,F.sun.xyz)+lamps_at(F.cam.xyz+v_rel2,vec3(0.,1.,0.),vec3(0.,1.,0.),1.,none)*v_m.y);
        oColour = vec4(finish(c,v_rel2).rgb*k,k);
        return;
    }
    if (kind == 11) {                                                                   // adds: the eye itself and a breath of light round it
        oColour = vec4(v_c.rgb*((1.-smoothstep(.26,.38,r))+.07*exp(-r*r*7.)*(1.-r))*v_c.a*v_m.x*soft,0.);
        return;
    }
    if (kind == 12) {
        float k, t = v_q.x*.5+.5, n = noise(vec2(t*4.3-v_k.y,v_q.y*2.1+v_k.y*1.3));
        if (v_m.y > .5) { float a = atan(v_q.y,v_q.x); k = exp(-r*7.)*1.5+pow(abs(cos(a*2.5+v_k.y)),9.)*exp(-r*3.2)*(1.-r)*.9; }
        else k = smoothstep(1.,.15,abs(v_q.y)/((.22+.78*sqrt(t))*(1.-t*t)+.02)+(n-.5)*1.1)*(1.-smoothstep(.55,1.,t));
        oColour = vec4(mix(v_c.rgb*vec3(1.,.55,.30),vec3(1.,.92,.72),smoothstep(.25,.9,k))*k*v_c.a*v_m.x*soft,0.);
        return;
    }
    if (kind == 2 || kind == 3 || kind == 7) {
        float k = (1.-smoothstep(.35,1.,kind != 3 && v_m.y > 0. ? abs(v_q.y) : r))*(v_m.y > 0. ? 1.-v_q.x*v_q.x : 1.)*v_c.a*soft;
        if (v_m.x > 0.) { oColour = vec4(v_c.rgb*k*v_m.x*mix(1.,.25,v_k.z),0.); return; }
        vec3 none, c = v_l.w > 0. ? in_level(v_c.rgb,1.1) : v_c.rgb*(mix(vec3(.45,.50,.58),vec3(.04,.05,.08),F.hour.x)+vec3(1.2,1.05,.86)*F.sun.w*(1.-grey())*.55+lamps_at(F.cam.xyz+v_rel2,vec3(0.,1.,0.),vec3(0.,1.,0.),1.,none));
        oColour = vec4(finish(c,v_rel2).rgb*k,k);
        return;
    }
    float g = exp(-r*r*5.)*.55+exp(-r*r*46.)*1.5+.10*pow(max(0.,1.-r),3.);
    if (kind == 5) g = exp(-r*r*7.);
    oColour = vec4(v_c.rgb*g*(1.-r)*v_c.a*max(v_m.x,.001)*soft,0.);
}
)GLSL";

// ---------------------------------------------------------------------------------------- the light, the cloud and the wall of dust
// uB: middle on the ground (city units), seconds since the light; how far the wall has come and how high, its thickness, how dense; fireball: height of its middle, radius, heat, cloud; dust colour, seed
// ---------------------------------------------------------------------------------------- the sea of a set: a level plane as far as one sees
const char* const sea_fs = R"GLSL(
layout(binding=61) uniform sampler2D tScene;      // the picture without it
layout(binding=62) uniform sampler2D tGlass;      // the sky as still water shows it at each point of the picture: painted once more, upside down
layout(location=0) uniform vec4 uSea[2];           // height (units), waves, how clear, 1: its sky stands ready, 2 more: `mirror near`; colour of the deep, how much of the sun's disc is there to be mirrored
layout(location=0) in vec2 v_q;
const float M = 434.;
// Height and slopes of the waves, metres. wide: how much of the sea one point of the picture covers, along the look (much, low over the water) and
// across; what is finer than that is left out.
vec3 swell(vec2 p, vec2 wide, vec2 look) {
    float t = F.cam.w, f = .17, a = .55*uSea[0].y;
    vec2 w = normalize(F.breeze.xz+vec2(.001,0.));
    vec3 o = vec3(0.);
    for (int i=0;i<14;++i) {
        float b = (rnd(uint(i)*7919u+13u)-.5)*2.6;
        vec2 d = vec2(w.x*cos(b)-w.y*sin(b),w.x*sin(b)+w.y*cos(b));
        float ph = dot(d,p)*f-t*sqrt(9.8*f)+float(i)*1.7, s = exp(sin(ph)-1.), a_ = dot(d,look)*wide.x, c_ = dot(d,vec2(-look.y,look.x))*wide.y, keep = exp(-f*f*(a_*a_+c_*c_)*1.4);
        o += vec3(s*a,d*(f*a*s*cos(ph)))*keep;
        p -= d*cos(ph)*s*a*.7;
        f *= 1.63; a *= .605;
    }
    return o;
}
vec3 seen(vec3 q) { vec3 l = vec3(q.x,-q.y,q.z); return vec3(dot(F.row[0].xyz,l),dot(F.row[1].xyz,l),dot(F.row[2].xyz,l)); }
// The sky at a point of the picture; where somebody stands before it, as it is beside him, the nearest first. No strip as wide as his head.
vec4 sky_beside(vec2 uv) {
    vec4 sum = vec4(0.);
    for (int i=0;i<13;++i) {
        float e = float((i+1)/2)/6.;
        e = e*e*.62*((i&1) == 0 ? 1. : -1.);
        vec2 q = vec2(uv.x+e,uv.y);
        if (abs(q.x-.5) > .497 || away(q) < 1e8) continue;
        sum += vec4(min(textureLod(tScene,q,0.).rgb,vec3(12.)),1.)/(e*e+1e-5);
        if (i == 0) break;                                      // nothing is before it
    }
    return sum;
}
// `mirror near`: for somebody in the water close to the lens. Every thing is met where the ray really goes through it, so a face is a face; but what leans
// towards the lens shows a side the picture does not have, and loose pieces would swim beside it. So it is not for all.
vec4 met_near(vec3 rel, vec3 r) {
    float step_ = .7*M, far = 0., was = 1e9;                       // was: how far away that stands which the ray is behind of; before everything: endlessly
    vec4 beside = vec4(0.);
    for (int i=0;i<30;++i) {
        far += step_;
        vec3 w = seen(rel+r*far);
        if (w.z > -30.) break;
        vec2 uv = .5+.5*vec2(F.proj[0][0]*w.x,F.proj[1][1]*w.y)/-w.z;
        if (abs(uv.y-.5) > .5 || abs(uv.x-.5) > .72) break;
        uv.x = clamp(uv.x,.003,.997);
        float s = away(uv), thick = step_*1.3+1.5*M;
        if (-w.z <= s) was = 1e9;
        else {
            if (was > 1e8) {                                       // it has gone through something since the last step: where?
                float a = far-step_, b = far, d = -w.z-s; vec2 at_ = uv;
                for (int k=0;k<6;++k) {
                    float c = (a+b)*.5; vec3 p = seen(rel+r*c); vec2 u = .5+.5*vec2(F.proj[0][0]*p.x,F.proj[1][1]*p.y)/-p.z; u.x = clamp(u.x,.003,.997);
                    float e = -p.z-away(u);
                    if (e > 0.) { b = c; d = e; at_ = u; } else a = c;
                }
                if (d < .10*M+.012*s+step_/24.) return vec4(min(textureLod(tScene,at_,0.).rgb,vec3(12.)),1.);
            } else if (s > was+3.*M && -w.z-s < thick) return vec4(min(textureLod(tScene,uv,0.).rgb,vec3(12.)),1.);       // out from behind somebody, into the land
            for (int k=0;k<8 && beside.a < .5;++k) {               // what lies beside him, if it does not come out again
                vec2 q = vec2(uv.x+float(k/2*2+2)*.016*float(k/2+1)*((k&1) == 0 ? 1. : -1.),uv.y);
                if (abs(q.x-.5) > .497) continue;
                float b = away(q);
                if (b > s+3.*M && -w.z > b && -w.z-b < thick) beside = vec4(min(textureLod(tScene,q,0.).rgb,vec3(12.)),1.);
            }
            was = s;
        }
        step_ *= 1.24;
    }
    return beside;
}
vec3 mirrored(vec3 rel, vec3 r) {
    // What stands in the picture itself.
    float step_ = .7*M, far = 0.;
    bool near_ = uSea[0].w > 1.5;
    if (near_) { vec4 q = met_near(rel,r); if (q.a > .5) return q.rgb; }
    for (int i=0;i<30 && !near_;++i) {
        far += step_;
        vec3 w = seen(rel+r*far);
        if (w.z > -30.) break;
        vec2 uv = .5+.5*vec2(F.proj[0][0]*w.x,F.proj[1][1]*w.y)/-w.z;
        if (abs(uv.y-.5) > .5 || abs(uv.x-.5) > .72) break;
        uv.x = clamp(uv.x,.003,.997);                          // a little beside the picture the land goes on as at its edge
        float s = away(uv);
        float thick = step_*1.3+1.5*M;
        if (-w.z > s && -w.z-s < thick) return min(textureLod(tScene,uv,0.).rgb,vec3(12.));
        if (-w.z-s >= thick) for (int k=0;k<8;++k) {            // it goes behind somebody near: what lies there is what lies beside him
            vec2 q = vec2(uv.x+float(k/2*2+2)*.016*float(k/2+1)*((k&1) == 0 ? 1. : -1.),uv.y);
            if (abs(q.x-.5) > .497) continue;
            float b = away(q);
            if (-w.z > b && -w.z-b < thick) return min(textureLod(tScene,q,0.).rgb,vec3(12.));
        }
        step_ *= 1.24;
    }
    // The sky, where the picture shows it; else about as it is.
    vec3 w = seen(r), sky = heavens(r)*(1.-F.light[1].w);
    if (mod(uSea[0].w,2.) > .5) {                              // where the water would show that way if it were still: there it stands ready
        vec3 q = seen(vec3(r.x,-r.y,r.z));
        vec2 uv = q.z < -.02 ? .5+.5*vec2(F.proj[0][0]*q.x,F.proj[1][1]*q.y)/-q.z : vec2(.5,0.);
        return min(textureLod(tGlass,clamp(uv,vec2(.002),vec2(.998)),0.).rgb,vec3(12.));
    }
    if (w.z < -.05) {
        vec2 uv = .5+.5*vec2(F.proj[0][0]*w.x,F.proj[1][1]*w.y)/-w.z;
        float off = max(abs(uv.x-.5)-.49,max(uv.y-.985,0.));
        uv = clamp(uv,vec2(.01,.0),vec2(.99,.985));
        vec4 q = sky_beside(uv);
        if (q.a > 0.) sky = mix(q.rgb/q.a,sky,smoothstep(0.,.6,off));
    }
    return sky;
}
void main() {
    vec3 d = ray(v_q);
    float h = uSea[0].x-F.cam.y;
    if (h > -10. || d.y > -1e-5) discard;
    float k = h/d.y, scene = away(v_q);
    if (k > scene || k > 4e8) discard;
    vec3 rel = d*k, v = -normalize(rel);
    vec2 look = rel.xz/max(length(rel.xz),1.);
    float dist = length(rel)/M, across = dist/(F.proj[1][1]*F.port.y), wide = across/max(v.y,.015);
    vec3 s = swell((F.cam.xz+rel.xz)/M,vec2(wide,across),look), n = normalize(vec3(-s.y,1.,-s.z));
    float lost = uSea[0].y*.11*(1.-exp(-wide*.45));               // the small waves nobody can see any more still scatter
    float f = (.02+.98*pow(clamp(1.-max(dot(n,v),.01),0.,1.),5.))*mix(1.,.60,clamp(lost*9.,0.,1.));
    vec3 r = reflect(-v,n);
    r = normalize(vec3(r.x,abs(r.y)+lost*.9,r.z));
    float lit_ = sunlight_(rel,vec3(0.,1.,0.));
    // What one sees in it: the ground, the less of it the longer the way, then the deep's own colour.
    float way = min((scene-k)*length(d)/M,1e4), down = min((scene-k)*-d.y/M,1e4);
    vec3 through = exp(-way*vec3(.50,.17,.14)/uSea[0].z);
    vec3 deep = uSea[1].rgb*(mix(vec3(1.9,2.2,2.5),vec3(.10,.13,.20),F.hour.x)*(1.-F.light[1].w)*(1.-.35*grey())+vec3(3.4,3.1,2.7)*F.sun.w*lit_*(1.-.9*grey())*max(F.sun.y,0.));
    deep += uSea[1].rgb*vec3(1.,2.2,1.9)*max(s.x-.25*uSea[0].y,0.)*2.2*F.sun.w*lit_;       // light through the crests
    vec2 bent = clamp(v_q+n.xz*.022*clamp(down,0.,1.)*vec2(1.,-1.),vec2(.001),vec2(.999));
    vec3 under = textureLod(tScene,away(bent) > k ? bent : v_q,0.).rgb;
    vec3 c = mix(mix(deep,under,through),mirrored(rel,r),f);
    vec3 shine = vec3(0.);
    lamps_at(F.cam.xyz+rel,n,v,.22,shine);
    c += shine*.9;
    c += uSea[1].w*vec3(1.,.90,.76)*F.sun.w*lit_*(1.-grey())*pow(max(dot(r,F.sun.xyz),0.),mix(700.,90.,clamp(lost*9.,0.,1.)))*mix(9.,1.6,clamp(lost*9.,0.,1.));
    vec2 p = (F.cam.xz+rel.xz)/M;
    float bubbles = noise(p*2.3+vec2(F.cam.w*.21,0.))*.6+noise(p*7.1-vec2(0.,F.cam.w*.33))*.4;
    float foam = smoothstep(.55,.0,down+.35*bubbles)*smoothstep(.30,.62,bubbles)*smoothstep(.02,.10,uSea[0].y)+smoothstep(.62,.95,uSea[0].y)*smoothstep(.55,.85,s.x/max(uSea[0].y,.05))*smoothstep(.45,.75,bubbles)*exp(-wide*.8);
    c = mix(c,(mix(vec3(.62,.68,.74),vec3(.05,.06,.09),F.hour.x)*(1.-F.light[1].w)+vec3(.9,.85,.76)*F.sun.w*lit_*(1.-grey())),clamp(foam,0.,1.)*.75);
    if (no_number(c)) c = deep;
    // Far out it goes over into the sky as it stands just over the horizon there, not into the air's mean colour: no edge, from whatever height.
    vec3 rim = F.mist.rgb, w = seen(vec3(look.x,.012,look.y));
    if (w.z < -.05) {
        vec2 uv = .5+.5*vec2(F.proj[0][0]*w.x,F.proj[1][1]*w.y)/-w.z;
        vec4 q = abs(uv.y-.5) < .499 ? sky_beside(vec2(clamp(uv.x,.004,.996),uv.y)) : vec4(0.);
        if (q.a > 0.) rim = q.rgb/q.a;
    }
    float d_ = length(rel), thin = exp(-d_/max(F.air.x,1.)*(F.year.y > .02 ? banks(rel,d_) : 1.));
    oColour = vec4(mix(finish(c,rel).rgb,mix(rim,c,thin),smoothstep(.30*F.air.y,.80*F.air.y,d_)),1.);
    gl_FragDepth = (F.proj[3][2]/k-F.proj[2][2])*.5+.5;
}
)GLSL";

const char* const blast_fs = FILM_DEPTH R"GLSL(
layout(binding=62) uniform sampler3D tNoise;
layout(location=0) uniform vec4 uB[4];
layout(location=0) in vec2 v_q;
layout(location=0) out vec4 o;
const float M = 434.;
float n3(vec3 p) { return textureLod(tNoise,p,0.).r; }
float puff(float n) { return 1.-abs(2.*n-1.); }              // heads of cauliflower instead of waves
// fine: all of it. For the light on its way through, the two great sizes will do: nobody sees the small ones through nine metres and more.
float puffs(vec3 p, bool fine) { float v = puff(n3(p))*.50+puff(n3(p*2.13+.31))*.27; return fine ? v+puff(n3(p*4.7+.77))*.15+puff(n3(p*9.9+.13))*.08 : v*1.2987; }
float billow(vec3 p, bool fine) { float v = n3(p)*.52+n3(p*2.07+.31)*.27; return fine ? v+n3(p*4.3+.77)*.14+n3(p*9.1+.13)*.07 : v*1.2658; }
float g_limb = 1.;                                           // how near the middle of the ball the ray passes: its rim is cooler
// Density a metre, and heat.
float cloud(vec3 p, bool fine, out float heat) {           // metres from the middle on the ground
    heat = 0.;
    float d = 0., t = uB[0].w, r = length(p.xz);
    float wall = uB[1].x, high = uB[1].y, wide = uB[1].z;
    if (uB[1].w > 0. && p.y < high*1.7 && r < wall+wide*.6) {
        vec3 q = vec3(p.x,p.y,p.z)-vec3(p.x,0.,p.z)/max(r,1.)*wall;          // the wall carries its billows along
        float a = atan(p.x,p.z);
        vec3 u = vec3(a*wall/95.+p.y*.004,(p.y-(t*7.))/95.,(r-wall)/95.+t*.05);
        float b = mix(billow(u*.55,fine),puffs(u*.62+3.,fine),.6);
        float front = wall+(b-.5)*wide*1.35+wide*.20*sin(p.y/high*2.6);
        float top = high*(.45+1.15*b)*smoothstep(-wide*5.,-wide*.2,r-wall)*(.35+.65*smoothstep(wide*9.,0.,wall-r))+high*.18;
        float k = smoothstep(wide*.16,-wide*.10,r-front)*smoothstep(top,top*.55,p.y);
        k *= .25+.75*smoothstep(wide*7.,0.,wall-r);
        d += k*(.35+1.3*b)*uB[1].w;
    }
    float ry = uB[2].x, R = uB[2].y;
    if (R > 0.) {
        // At first a ball. Then its middle rises faster than its skin: a cap that curls under, a ring rolling within, the stem after it.
        vec3 c = p-vec3(0.,ry,0.);
        float rr = length(c.xz), old = smoothstep(2.5,9.,t), a = atan(c.x,c.z);
        vec2 ring = vec2(rr-R*.58,c.y+R*.10*old);
        float w = length(ring*vec2(1.,1.25)), turn = atan(ring.y,ring.x)-t*.34;                                    // one turn in eighteen seconds: outwards and down
        vec3 u = mix(c/R*.62+vec3(0.,-t*.012,0.),vec3(sin(a)*1.35,sin(turn)*w/R*1.5,cos(a)*1.35+cos(turn)*w/R*1.5),old*.9);      // (round and round without a seam)
        // Six great billows, smaller ones on them, and the smallest only where the sun shows them.
        float faces = dot(c/max(length(c),1.),F.sun.xyz), day_ = smoothstep(-.35,.45,faces);
        float b = mix(puffs(u*1.15+7.,fine),puff(n3(u*.13+.4))*.46+puff(n3(u*.33+.15))*.32+(fine ? puff(n3(u*.94+.7))*.15+puff(n3(u*2.4+.2))*.07*day_ : puff(n3(u*.94+.7))*.18)+.03,old);
        float ball = length(c*vec3(1.,1.+.25*old,1.)), dome = max(ball-R*(.98-.30*old),mix(-1e5,(-c.y-R*.18)*1.6,step(.001,old)));
        dome = mix(ball-R*.98,dome,old);
        float skin = min(dome,mix(1e5,w-R*.40,old));
        float k = smoothstep(R*.03,-R*mix(.10,mix(.26,.07,day_),old),skin+(.52-b)*R*mix(.52,.62,old));
        d += k*uB[2].w*(.5+1.5*b);
        heat = k*uB[2].z*mix(smoothstep(.26,.78,b*.80+.30*smoothstep(R*1.02,R*.25,ball)-.10*(1.-g_limb))*(.35+.65*g_limb),smoothstep(.30,.95,b*.55+.55*smoothstep(R*.95,R*.10,ball)),old);
        float foot = 15.+R*.13+62.*exp(-p.y/20.)+R*.16*smoothstep(ry*.78,ry,p.y);      // a third of the head, and a skirt
        float s = puffs(vec3(sin(a)*.8+c.x/150.,(p.y-t*26.)/120.,cos(a)*.8+c.z/150.)*.8,fine);
        float q = smoothstep(foot*.10,-foot*.22,rr-foot+(.5-s)*foot*.80)*step(p.y,ry)*smoothstep(1.5,7.,t);
        d += q*uB[2].w*(.5+s);
        heat += q*uB[2].z*.30*smoothstep(.5,.9,s);
        // A ring of cloud hangs under the head, thin, where the air is drawn up beside it.
        vec2 under = vec2(rr-R*.47,(p.y-ry*.66)*2.6);
        d += smoothstep(R*.12,R*.02,length(under)+(.5-s)*R*.12)*uB[2].w*.35*smoothstep(4.,8.,t);
    }
    return d;
}
void main() {
    vec3 dir = ray(v_q);
    float far = away(v_q)/M;                    // metres along the axis
    vec3 eye = (F.cam.xyz-uB[0].xyz)/M;
    float along = length(dir);
    // Where the ray is among it at all: a cylinder.
    float R = max(uB[1].x+uB[1].z*1.4,uB[2].y*1.6), top = max(uB[1].y*1.7,uB[2].y > 0. ? uB[2].x+uB[2].y*1.3 : 0.);
    float A = dot(dir.xz,dir.xz), B = dot(eye.xz,dir.xz), C = dot(eye.xz,eye.xz)-R*R, D = B*B-A*C;
    o = vec4(0.);
    if (D <= 0. || A < 1e-9) return;
    float t0 = max((-B-sqrt(D))/A,.4), t1 = min((-B+sqrt(D))/A,far);
    if (abs(dir.y) > 1e-5) { float a = (top-eye.y)/dir.y, b = (-20.-eye.y)/dir.y; t0 = max(t0,min(a,b)); t1 = min(t1,max(a,b)); }
    if (t1 <= t0) return;
    int N = uB[3].w >= 100. ? 40 : int(mix(72.,50.,smoothstep(150.,480.,length(eye)-R)));       // from far off its steps are nobody's, nor in a cloud a hundred times as large
    float jit = fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))));
    float t = t0, span = t1-t0;
    vec3 sun = F.sun.xyz, sum = vec3(0.);
    float left = 1.;
    vec3 fire = vec3(0.,uB[2].x,0.);
    { vec3 w = normalize(dir); g_limb = 1.-smoothstep(.30,1.02,length(cross(w,fire-eye))/max(uB[2].y,1.)); }
    float own = clamp(uB[2].z*.55-.12,0.,1.), aged = smoothstep(2.5,9.,uB[0].w);       // what burns itself does not take its light from the sun
    float cs = dot(normalize(dir),sun), phase = .30+.85*pow(max(cs,0.),5.);
    vec3 warm = mix(vec3(1.34,1.20,.98),vec3(1.5,.72,.32),F.hour.y)*min(F.sun.w,3.), sky = mix(vec3(.33,.40,.50),vec3(.030,.040,.068),F.hour.x);
    for (int i=0;i<N;++i) {
        // Steps grow with the distance: near the lens a hand's breadth counts.
        float a = (float(i)+jit)/float(N), b = (float(i)+1.+jit)/float(N);
        float x0 = t0+span*a*a, dt = max(t0+span*b*b-x0,.02);
        if (x0 > t1) break;
        vec3 p = eye+dir*x0;
        float heat, d = cloud(p,true,heat);
        if (d > .0004) {
            float len = dt*along, lit = 0., none;
            for (int k=1;k<4;++k) lit += cloud(p+sun*float(k*k)*9.,false,none)*float(2*k-1)*9.;
            float glow = uB[2].z*uB[2].y*uB[2].y/(dot(p-fire,p-fire)+uB[2].y*uB[2].y);
            float ball_ = uB[2].y > 0. ? smoothstep(uB[2].y*1.12,uB[2].y*.98,length(p-fire)) : 0., h = uB[2].z > 0. ? clamp(heat/uB[2].z,0.,1.) : 0.;
            float head = aged*smoothstep(uB[2].y*1.6,uB[2].y*1.1,length(p-fire));                  // up there it is mist, not earth: paler, and its shadow is the sky's
            vec3 c = mix(uB[3].rgb,vec3(.50,.44,.42),head*.7)*(warm*(1.-.94*own*ball_)*(.55+phase)*(exp(-lit*.055)*1.05+.07*(1.-head))+mix(vec3(1.),vec3(.80,.78,1.02),head)*sky*(.55+.45*clamp(p.y/90.,0.,1.))*(.55+.45*exp(-lit*.02))+vec3(1.,.40,.12)*glow*1.1*mix(1.,.10+1.1*h,own*ball_));
            // Cool soot, red, orange, and where the skin tears one looks into the white.
            vec3 young = mix(mix(vec3(.75,.07,.006),vec3(1.9,.62,.10),smoothstep(.05,.45,h)),vec3(2.7,1.9,1.05),smoothstep(.40,.95,h))*pow(h,1.4)*uB[2].z*1.9;
            c += mix(mix(vec3(1.3,.13,.015),vec3(2.6,1.55,.62),clamp(heat*heat*.55,0.,1.))*heat*heat*2.4,young,own);
            float fog = exp(-x0*along*M/max(F.air.x,1.));
            c = mix(F.mist.rgb,c,fog);
            float k = 1.-exp(-d*len*.11);
            sum += left*k*c;
            left *= 1.-k;
            if (left < .01) break;
        }
    }
    o = vec4(sum,1.-left);
}
)GLSL";
const char* const lay_fs = FILM_DEPTH R"GLSL(
layout(binding=63) uniform sampler2D tHalf;
layout(location=0) uniform vec4 uPart;          // how much of the half picture was used
layout(location=0) in vec2 v_q;
layout(location=0) out vec4 o;
void main() {                                  // half the size back to the whole: neighbours that lie as deep count most
    vec2 all_ = vec2(textureSize(tHalf,0)), s = max(floor(all_*uPart.x),vec2(1.)), p = v_q*s-.5, f = fract(p), b = (floor(p)+.5)/s;
    float z = min(away(v_q),2e6);
    vec4 sum = vec4(0.); float n = 0.;
    for (int y=-1;y<=2;++y) for (int x=-1;x<=2;++x) {
        vec2 u = b+vec2(x,y)/s;
        float w = exp(-dot(vec2(x,y)-f,vec2(x,y)-f)*.55)*(.002+exp(-abs(min(away(u),2e6)-z)/(z*.04+60.)));
        sum += texelFetch(tHalf,ivec2(clamp(u*s,vec2(0.),s-1.)),0)*w; n += w;
    }
    o = sum/n;
}
)GLSL";

// ---------------------------------------------------------------------------------------- words
const char* const word_vs = R"GLSL(#version 450 core
layout(location=0) uniform vec4 uAt;          // the rectangle in clip space
layout(location=0) out vec2 v_q;
void main() { int i = int[6](0,1,2,2,1,3)[gl_VertexID]; vec2 e = vec2(i&1,i>>1); v_q = vec2(e.x,1.-e.y); gl_Position = vec4(mix(uAt.xy,uAt.zw,e),0.,1.); }
)GLSL";
const char* const word_fs = R"GLSL(#version 450 core
layout(binding=61) uniform sampler2D tText;
layout(location=1) uniform vec4 uHue;         // colour, how much
layout(location=2) uniform vec4 uHow;         // 1: words; where their shadow falls. 2: a sheet as it is
layout(location=0) in vec2 v_q;
layout(location=0) out vec4 o;
void main() {
    if (uHow.x < .5) { o = vec4(uHue.rgb*uHue.a,uHue.a); return; }
    if (uHow.x > 1.5) { o = texture(tText,v_q)*uHue.a; return; }
    float a = texture(tText,v_q).r, s = 0.;
    for (int y=-1;y<=1;++y) for (int x=-1;x<=1;++x) s = max(s,texture(tText,v_q-uHow.yz*.8+uHow.yz*vec2(x,y)*.7).r);
    s = max(s*.72,a);
    o = vec4(uHue.rgb*a*uHue.a,s*uHue.a);
}
)GLSL";

// ---------------------------------------------------------------------------------------- the end of the picture
// What the finish and the pass before it share.
#define FILM_LENS R"GLSL(
// Snow of the live level writes no depth: a flake before a far dark hole would be blurred with the hole. So it is taken out before, and
// lies on it sharp behind (uG[9].w: it snows). What is much lighter than all round it counts as one.
vec3 calm(vec2 uv, vec3 q) { vec3 m = textureLod(tColour,uv,4.5).rgb; return min(q,m*1.45+.012); }
float blur(float d) {                        // the circle a point out of focus becomes, in heights of the picture
    float f = uG[4].x;
    return clamp(abs(1./max(d,30.)-1./f)*f*.020*uG[4].y*uG[4].z,0.,.022);
}
)GLSL"
// What the lens does not hold sharp, at half the size the picture is shown in: rgb all that runs over a point from round it, a how much of the
// point that covers. The point itself stays out of it: the finish has it as sharp as it is.
const char* const blur_fs = FILM_DEPTH R"GLSL(
layout(binding=61) uniform sampler2D tColour;
layout(location=0) uniform vec4 uG[14];       // the finish's
layout(location=0) in vec2 v_q;
layout(location=0) out vec4 o;
)GLSL" FILM_LENS R"GLSL(
void main() {
    float here = away(v_q), r0 = blur(here);
    float a = 6.2831853*fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715)))), most = r0;
    for (int i=0;i<12;++i) {                                                            // is anything near by out of focus at all, and how much?
        float b = a+float(i)*2.3999632, k = i%3 == 0 ? .020 : i%3 == 1 ? .012 : .005;
        most = max(most,blur(away(v_q+vec2(cos(b)*F.port.y*F.port.z,sin(b))*k)));
    }
    o = vec4(0.);
    if (most*F.port.y < .6) return;
    // It looks round no farther than that, or of all the looks only one or two would fall into a small circle, and its edge would be beads.
    // Fewer points to each look then, so each counts for less against the point itself.
    float wide = clamp(most*1.15+.0008,.0025,.022), each = wide*wide/(.022*.022);
    bool snows = uG[9].w > 0.;
    vec3 sum = vec3(0.); float n = 0.;
    for (int i=0;i<int(uG[9].z);++i) {
        float k = sqrt((float(i)+.5)/uG[9].z), b = a+float(i)*2.3999632;
        vec2 e = vec2(cos(b)*F.port.y*F.port.z,sin(b))*k*wide;
        float d = away(v_q+e), r = blur(d);
        if (d > here*1.02) r = min(r,r0);                                   // what lies behind something sharp does not run over it
        float w = smoothstep(k*wide-.0016,k*wide+.0016,r)*smoothstep(.0008,.0018,r)*each;      // (what is in focus keeps to itself)
        if (w <= 0.) continue;
        vec3 q = min(textureLod(tColour,v_q+e,max(0.,log2(r*F.port.y/7.))).rgb,vec3(6.));
        if (snows) q = calm(v_q+e,q);
        w *= 1.+2.*dot(q,vec3(.33));                                        // bright points stay discs
        sum += q*w; n += w;
    }
    if (n > 0.) o = vec4(sum/n,n/(1.+n));                                   // (the point itself weighs one)
}
)GLSL";
const char* const finish_fs = FILM_DEPTH R"GLSL(
layout(binding=61) uniform sampler2D tColour;
layout(binding=62) uniform sampler2D tSoft;       // blur_fs
layout(binding=63) uniform sampler2D tLast;       // the last picture of the shot before
layout(location=0) uniform vec4 uG[14];       // exposure contrast saturation vignette; shadows; lights; curtain, how much; focus shallow lens mips; graded, heat haze (how much, from which distance); a light: where on the picture, how strong, how wide; its colour, all white; wash
layout(location=0) in vec2 v_q;
layout(location=0) out vec4 o;
)GLSL" FILM_LENS R"GLSL(
// One cell per light of the study window. A unit here is 120 level units, about 28 cm.
// Small drops that sit, grow and go; and some that run, now slowly, now quickly, never quite straight, and leave a wet track with beads in it.
float cap_(vec2 d, float r) { return sqrt(max(0.,r*r-dot(d,d))); }
float water(vec2 p, float t, float wet, float pixel, out float clear) {
    float h = 0.;
    clear = 0.;
    for (int l=0;l<3;++l) {
        float size = l == 0 ? 17. : l == 1 ? 34. : 61.;
        float seen = 1.-smoothstep(.25,.72,pixel*size);
        if (seen == 0.) break;
        vec2 q = p*size+float(l)*7.3, i = floor(q);
        uint id = hash(uint(int(i.x)+4096)*7919u^uint(int(i.y)+4096)*104729u^uint(l)*1299709u);
        float life = fract(t*(.015+.045*rnd(id))+rnd(id+1u)), r = (.10+.26*rnd(id+2u)*rnd(id+3u))*smoothstep(0.,.12,life)*(1.-smoothstep(.90,1.,life))*step(rnd(id+4u),.25+.6*wet);
        vec2 d = fract(q)-.5-(vec2(rnd(id+5u),rnd(id+6u))-.5)*.5;
        h += seen*cap_(d*vec2(1.,.86),r)/size;
    }
    for (int l=0;l<2;++l) {
        float w = l == 0 ? .135 : .081, x = p.x/w+float(l)*.37, i = floor(x);
        uint id = hash(uint(int(i)+4096)*15485863u^uint(l+11)*32452843u);
        float u = t*(.045+.13*rnd(id))+rnd(id+1u)*9., n = floor(u), q = u-n;
        id = hash(id^uint(n)*49979687u);
        if (rnd(id) > .15+.75*wet) continue;
        float a = rnd(id+2u)*6.283, y = 1.08-1.25*clamp(q+.020*sin(q*37.+a)+.012*sin(q*83.),0.,1.);
        float bend = .10*sin(p.y*19.+a)+.05*sin(p.y*47.+a*2.), at = .10*sin(y*19.+a)+.05*sin(y*47.+a*2.);
        float dx = (fract(x)-.5-(rnd(id+3u)-.5)*.45)*w, r = (.010+.011*rnd(id+4u))*(l == 0 ? 1. : .7), up = p.y-y;
        h += cap_(vec2(dx-at*w,up*(up > 0. ? .55 : .95)),r);
        if (up > 0.) {
            float track = exp(-up*1.7), on = (1.-smoothstep(r*.45,r*.95,abs(dx-bend*w)))*track;
            clear = max(clear,on);
            float b = p.y*64., k = floor(b);
            uint m = hash(id^uint(int(k)+512)*86028121u);
            h += cap_(vec2(dx-bend*w-(rnd(m)-.5)*r*.7,(fract(b)-.5)/64.),r*.42*rnd(m+1u)*step(rnd(m+2u),.55)*smoothstep(.0,.03,up))*step(.12,track);
        }
    }
    return h;
}
float hum(vec2 p) {
    vec2 i = floor(p), f = fract(p); f = f*f*(3.-2.*f);
    uvec2 q = uvec2(ivec2(i)+32768);
    float a = rnd(q.x*7919u^q.y*104729u), b = rnd((q.x+1u)*7919u^q.y*104729u), c = rnd(q.x*7919u^(q.y+1u)*104729u), d = rnd((q.x+1u)*7919u^(q.y+1u)*104729u);
    return mix(mix(a,b,f.x),mix(c,d,f.x),f.y);
}
void main() {
    vec2 uv = v_q;
    if (uG[5].y > 0.) {                                                                 // hot air: what is far off swims
        float d = min(away(v_q),4e6), k = uG[5].y*smoothstep(uG[5].z*.3,uG[5].z,d)*exp(-pow(abs(ray(v_q).y)*9.,1.5));
        vec2 a = v_q*F.port.xy/F.port.yy;
        vec2 w = vec2(hum(a*vec2(17.,46.)+vec2(0.,-F.cam.w*2.6))+.45*hum(a*vec2(41.,103.)+vec2(3.,-F.cam.w*4.3)),hum(a*vec2(15.,38.)+vec2(9.,-F.cam.w*2.1))+.45*hum(a*vec2(37.,95.)+vec2(5.,-F.cam.w*3.7)))-.725;
        uv += w*vec2(.0042,.0060)*k*clamp(uG[4].z*.12,.5,1.6);
    }
    vec3 c;
    // Intersect the actual west wall, in level units. The depth buffer cuts
    // out the tracery, rails, props and people, even in a moving close-up.
    vec3 d = ray(v_q);
    float dist = uG[13].x > 0. && d.x < -.001 ? (uG[13].z-F.cam.x)/d.x : -1.;
    vec2 glass = F.cam.zy + d.zy*dist - vec2(uG[13].w,2560.);
    float z = glass.x, y = glass.y;
    float dx = abs(z-(z < 4098. ? 3585. : 4612.));
    float side = abs(dx-167.5);
    bool leaf = side < 133. && side > 5. && y > 1625. && y < 2356.;
    bool crown = (side < 64. && y > 2364. && y < 2440.) || (dx < 96. && y > 2410. && y < 2628.);
    bool pane = dist > 0. && (leaf || crown) && away(v_q) >= dist-1.5;
    if (pane) {
        float bottom = leaf ? (y < 1950. ? 1625.+102.*floor((y-1625.)/102.) : 1950.+98.*floor((y-1950.)/98.))
                            : (dx < 96. ? 2410. : 2364.);
        vec2 p = vec2(z,y-bottom)/120.;
        p.x += floor(bottom/30.)*2.74;
        float pixel = dist*F.port.w/(60.*max(abs(F.proj[1][1]),.1));
        vec2 e = vec2(max(.0011,.25*pixel),0.);
        float clear, unused, t = uG[13].y, wet = uG[13].x;
        float h = water(p,t,wet,pixel,clear), hx = water(p+e.xy,t,wet,pixel,unused), hy = water(p+e.yx,t,wet,pixel,unused);
        vec2 g = vec2(hx-h,hy-h)/e.x;
        float bead = smoothstep(.0002,.0016,h);
        float mist = (1.-smoothstep(.0,.25+.09*hum(p*9.),p.y))*wet*(1.-clear);
        float scale = clamp(230.*abs(F.proj[1][1])/dist,.1,1.6);
        vec2 bent = clamp(v_q-g*vec2(F.port.y*F.port.z,1.)*.024*scale*bead,vec2(.002),vec2(.998));
        if (away(bent) < dist-2.) bent = v_q;
        c = textureLod(tColour,bent,mist*2.4+.4*bead).rgb;
        c = mix(c,vec3(.63,.74,.82),mist*.27);
        c *= 1.-bead*.38*smoothstep(.55,1.6,length(g));
        c += bead*vec3(.75,.86,1.)*.30*smoothstep(.35,1.1,g.y);
    } else if (uG[9].y > 0.) {                                                                 // from the larger picture: four points between its points. Bright ones are held back, or an edge against the sun keeps its steps
        vec2 e = F.port.zw*uG[9].y;
        vec3 sum = vec3(0.); float n = 0.;
        for (int i=0;i<4;++i) {
            vec3 q = textureLod(tColour,uv+vec2(i&1,i>>1)*2.*e-e,0.).rgb;
            float w = 1./(1.+max(q.r,max(q.g,q.b)));
            sum += q*w; n += w;
        }
        c = sum/n;
    } else c = textureLod(tColour,uv,0.).rgb;
    if (uG[4].x > 0. && uG[4].y > 0. && !pane) {
        vec3 flake = vec3(0.);
        if (uG[9].w > 0.) { vec3 q = calm(uv,c); flake = c-q; c = q; }
        // Back from half the size: of the nine round it (as many as the grain of the blur needs to vanish) those count that lie in the same sharpness, or a sharp edge would take its ground's blur
        // and the ground the edge's. What runs over it from before it, it takes all the same. A hair none of them has hit stays as it is.
        float here = away(uv), r0 = blur(here);
        ivec2 size = textureSize(tSoft,0);
        vec2 p = uv*vec2(size);
        vec4 sum = vec4(0.), near_ = textureGather(tSoft,uv,3); float n = 0., same = 0., all_ = 0.;
        if (r0*F.port.y > .6 || max(max(near_.x,near_.y),max(near_.z,near_.w)) > 0.) for (int i=0;i<9;++i) {
            ivec2 t = ivec2(floor(p))+ivec2(i%3-1,i/3-1);
            vec2 e = vec2(t)+.5-p;
            t = clamp(t,ivec2(0),size-1);
            vec4 q = texelFetch(tSoft,t,0);
            float d = away((vec2(t)+.5)/vec2(size)), r = blur(d), w = exp(-dot(e,e)*1.1);
            float like = d > here*1.02 && r > r0 ? 1.-smoothstep(.15,.5,(r-r0)/max(r,.0015)) : d < here*.98 && r < r0 ? 1.-smoothstep(.15,.5,(r0-r)/max(r0,.0015)) : 1.;
            sum += vec4(q.rgb*q.a,q.a)*w*(like+.001); n += w*(like+.001); same += w*like; all_ += w;
        }
        if (sum.a > 0.) c = mix(c,sum.rgb/sum.a,sum.a/n*mix(smoothstep(0.,.25,same/all_),1.,smoothstep(.0009,.0030,r0)));
        c += flake;
    }
    if (uG[10].w > 0.) {                                                                // a strip of light between two leaves: what does not lie in it is dark
        vec3 p = ray(v_q)*min(away(v_q),4e6)+F.cam.xyz-uG[10].xyz;
        float wide = uG[11].w, off = abs(dot(p,uG[11].xyz)), on = (1.-smoothstep(max(wide-6.5,0.),wide+6.5,off))*smoothstep(0.,7.,wide);
        c *= mix(vec3(uG[12].w),uG[12].rgb,on);
    }
    if (uG[9].x > 0.) {                                                                 // what a lens spreads round all that is bright, the wider the less
        float a = 6.2831853*fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.00583715,.06711056))));
        vec3 sum = vec3(0.); float n = 0.;
        for (int l=2;l<7;++l) {
            float w = 1./float(l);
            for (int k=0;k<4;++k) {
                float b = a+float(k)*1.5707963+float(l);
                sum += min(textureLod(tColour,uv+vec2(cos(b),sin(b))*F.port.zw*exp2(float(l))*.8,float(l)).rgb,vec3(24.))*w; n += w;
            }
        }
        c = mix(c,sum/n,uG[9].x);
    }
    if (uG[6].z > 0.) {                                                                 // a light stronger than the picture can hold: it eats what is round it
        vec2 e = (v_q-uG[6].xy)*vec2(F.port.x*F.port.w,1.);
        float r = length(e)/uG[6].w, s = 0.;
        float a = atan(e.y,e.x);
        s = exp(-r*r*2.5)*3.+.55/(1.+r*r*9.)+.10*pow(max(0.,cos(a*3.+.4)),60.)*exp(-r*1.1)+.35*exp(-abs(e.y)*150./uG[6].w)*exp(-abs(e.x)*1.7/uG[6].w)*.4;
        c = c*(1.+uG[6].z*.8*exp(-r*.8))+uG[7].rgb*s*uG[6].z;
    }
    c = mix(c,vec3(1.,.985,.95)*1.4,uG[7].w);
    if (uG[8].w > 0.) {
        // Three depths of moving air. A close figure cuts off the layers
        // behind it; the grains cross the set even when the camera moves.
        float depth = away(v_q)/434.;
        for (int i=0;i<3;++i) {
            float m = .58*exp2(float(i)*1.7);
            vec3 at = F.cam.xyz/434.+ray(v_q)*m;
            vec2 w = at.xy+at.z*vec2(.57,-.29)-F.cam.w*vec2(4.,.31);
            float a = hum(w*vec2(.8,3.2)), g = hum(w*vec2(18.,65.));
            float density = smoothstep(.3*m,1.3*m,depth)*uG[8].w;
            c = mix(c,uG[8].rgb*(.70+.46*a+.42*smoothstep(.74,1.,g)),density*.76);
        }
    }
    c *= uG[0].x;
    if (uG[5].x > .5) {
        float l = dot(c,vec3(.2126,.7152,.0722));
        c = max(mix(vec3(l),c,uG[0].z),vec3(0.));
        c = pow(c/.18,vec3(uG[0].y))*.18;
        c *= mix(uG[1].rgb,uG[2].rgb,smoothstep(.02,.42,l));
    }
    // What is over white bends over instead of breaking off.
    c = mix(c,.8+.2*(1.-exp(-(c-.8)*3.)),step(.8,c));
    vec2 q = v_q-.5;
    c *= 1.-uG[0].w*smoothstep(.18,.62,dot(q,q)*1.6)*(1.-max(max(uG[7].w,uG[8].w),uG[3].w));             // (nothing darkens the edge of a white picture)
    c = mix(c,uG[3].rgb,uG[3].w);
    if (uG[5].w > 0.) c = mix(c,textureLod(tLast,v_q,0.).rgb,uG[5].w);
    o = vec4(c,1.);
}
)GLSL";
} } }
