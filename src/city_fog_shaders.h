// Fog as a body of air: GLSL for city_fog.inl. A ray from the lens goes through it in steps on a small picture; at every step it asks how thick
// the fog is there and what light it holds: the day's from all round, the sun's where nothing stands before it, that of the street lamps, of
// dipped beams, and what comes back off walls and out of shop windows. Two numbers come of it: light, and how much of what lies behind still
// comes through. The large picture takes them up last of all, whoever has drawn into it.
#pragma once
#include "city_bounce_shaders.h"
#include "city_fog_over.h"
namespace trmod { namespace city { namespace glsl {

const char* const fog_vs = R"GLSL(
void main() { gl_Position = vec4(vec2((gl_VertexID&1)*4-1,(gl_VertexID>>1)*4-1),0.,1.); }
)GLSL";

const char* const fog_fs = R"GLSL(
layout(binding=82) uniform sampler2D tWasDepth;
layout(binding=69) uniform sampler2D tOver;
layout(binding=51) uniform sampler2DArrayShadow tShadow;
layout(binding=73) uniform sampler3D tBounce[6];
layout(binding=86) uniform sampler3D tSmoke;            // r: billows in billows, g: finer ones; both come again without an edge
layout(std430, binding=18) readonly buffer Lamps { vec4 lamp[]; };
layout(std430, binding=19) readonly buffer Lit { uint lit[]; };
layout(location=0) uniform vec4 uHow;                   // steps, how many points of the large picture to one, 1: the bounced light is there, 1: the view from above is
layout(location=0) out vec4 oLight;
layout(location=1) out float oFar;
const vec3 BOX = vec3(96.,24.,96.);
const float M = 434.;

float roof_at(vec2 xz, out bool known) {
    vec2 uv = (xz-F.over.xy)*F.over.z+.5;
    known = uHow.w > .5 && all(lessThan(abs(uv-.5),vec2(.49)));
    return known ? (.5-textureLod(tOver,uv,0.).r)*80000. : -1e6;
}
// How much light goes straight on when it meets a drop: most of it.
float ahead(float c, float g) { float k = 1.+g*g-2.*g*c; return (1.-g*g)/(k*sqrt(k)); }

vec3 of_lamps(vec3 p, vec3 dir, float sig) {
    vec3 sum = vec3(0.);
    ivec2 g = clamp(ivec2(p.xz/(8.*S)),ivec2(0),ivec2(127)); // JOY grid
    int at = (g.x*128+g.y)*24, cnt = min(int(lit[at]),23);
    for (int i=1;i<=cnt;++i) {
        uint id = lit[at+i];
        vec4 a = lamp[2u*id], c = lamp[2u*id+1u];
        if (c.a == 0.) continue;
        vec3 d = a.xyz-p;
        float l2 = dot(d,d), far = a.w*1.5, k = max(0.,1.-l2/(far*far));
        if (k <= 0.) continue;
        float r0 = clamp(a.w*.11,480.,760.), l = sqrt(l2+1.), down = c.a > 0. ? mix(.34,1.,smoothstep(-.35,.45,d.y/l)) : 1.;       // most of them shine down
        sum += lamp_colour(c.rgb,a.xyz,c.a,id)*k*k*abs(c.a)*(c.a < 0. ? .35 : 1.)*down*exp(-l*sig*.7)/(1.+l2/(r0*r0))*(.62+.38*min(ahead(dot(dir,d)/l,.6),4.));
    }
    return sum;
}
vec3 of_beams(vec3 p, vec3 dir, float sig) {
    vec3 sum = vec3(0.);
    for (uint i=0u;i<min(F.beams.x,10u);++i) {
        vec4 a = F.beam[2u*i], b = F.beam[2u*i+1u];
        vec3 d = p-a.xyz;
        float l2 = dot(d,d);
        if (l2 > 1.6e8) continue;
        uint on = uint(a.w+.5);
        vec2 left_dir = vec2(-b.z,b.x);
        float f = dot(d,b.xyz), left = dot(d.xz,left_dir), l = sqrt(l2+1.), k = 1.-l2/1.6e8;
        if ((on&1u) != 0u && f > 40.) {
            vec2 t = (vec2(left)+vec2(-250.,250.))/(f+120.);
            float up = d.y/(f+120.)-b.y/max(length(b.xz),.2);
            float cone = smoothstep(.055,-.02,up)*mix(1.,smoothstep(-.62,-.06,up),.94);
            float e = (exp(-13.*t.x*t.x)+exp(-13.*t.y*t.y))*cone*k*k/(1.+l2/(1500.*1500.))*exp(-l*sig*.65);
            sum += vec3(1.,.90,.70)*e*3.4*(.34+min(ahead(-dot(dir,b.xyz),.72),11.)*.30);                  // towards the lens it blinds
        }
        vec3 r = d+b.xyz*b.w;
        float q = max(0.,1.-dot(r,r)/(1500.*1500.));
        if (f < -b.w && (on&3u) != 0u) sum += vec3(1.,.045,.025)*q*q*((on&2u) != 0u ? .60 : .20);
    }
    return sum;
}
void main() {
    ivec2 px = min(ivec2((gl_FragCoord.xy)*uHow.y),ivec2(F.port.xy)-1);
    vec2 ndc = (vec2(px)+.5)*F.port.zw*2.-1.;
    float vz = 1./F.proj[2][3], vx = (ndc.x-F.proj[2][0]*vz)/F.proj[0][0], vy = (ndc.y-F.proj[2][1]*vz)/F.proj[1][1];
    vec3 lv = F.row[0].xyz*vx+F.row[1].xyz*vy+F.row[2].xyz*vz, dir = normalize(vec3(lv.x,-lv.y,lv.z));
    float z = texelFetch(tWasDepth,px,0).r*2.-1., fwd = F.proj[2][3]*dot(F.row[2].xyz,vec3(dir.x,-dir.y,dir.z));
    float end = z > .9999995 ? 2e7 : min(2e7,F.proj[2][3]*F.proj[3][2]/(z*F.proj[2][3]-F.proj[2][2])/max(fwd,.05));
    oFar = end;
    oLight = vec4(0.,0.,0.,1.);
    // Only between the water and the highest its face can reach.
    float h0 = F.cam.y+2560., T = F.vapour.y, lid = T*1.42, sig = F.vapour.x, a = 0., b = end;
    if (dir.y > 1e-4) { if (h0 > lid) return; b = min(b,(lid-h0)/dir.y); }
    else if (h0 > lid) { if (dir.y > -1e-4) return; a = (h0-lid)/-dir.y; }
    b = min(b,a+min(max(8./sig,6000.),4e6));                    // (from above it reaches to the sea's horizon)
    if (b <= a) return;
    int n = int(uHow.x);
    // Every point of a square of sixteen begins its steps somewhere else; what they find is laid together afterwards.
    ivec2 o = ivec2(gl_FragCoord.xy)&3;
    const int order[16] = int[16](0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5);
    float jit = (float(order[o.y*4+o.x])+.5)/16., was = a, through = 1.;
    float cs = dot(dir,F.sun.xyz), glow = mix(ahead(cs,.80),ahead(cs,.35),.55)*.25;
    vec3 warm = mix(vec3(1.34,1.20,.98),vec3(1.5,.72,.32),F.hour.y*(1.-.8*grey()))*(1.-.80*grey()), light = vec3(0.);
    warm = mix(warm,F.disc.rgb*1.32*(1.-.80*grey()),F.disc.w);
    vec3 own = F.fog.rgb, drift = vec3(F.breeze.x,0.,F.breeze.z)*F.cam.w*(38.+520.*F.breeze.w);
    float lamps_on = max(street_power(),F.bank.w), beams_on = max(F.hour.x,max(F.hour.z*.85,F.bank.w*.80));
    float power = h0 > lid ? 1.15 : 1.75;
    for (int i=0;i<n;++i) {
        float s = (float(i)+jit)/float(n), t = a+(b-a)*pow(s,power), next = a+(b-a)*pow(min(1.,(float(i)+1.)/float(n)),power), dt = next-was;
        was = next;
        vec3 p = F.cam.xyz+dir*t;
        float h = p.y+2560.;
        // ---- how thick it is there
        vec3 q = p-drift;
        float lod = log2(max(dt,1.));
        vec2 big = textureLod(tSmoke,vec3(q.xz*(1./64000.),.31+F.cam.w*.0007),max(0.,lod-10.)).rg;
        vec2 mid = textureLod(tSmoke,vec3(q.x,p.y*1.7-F.cam.w*9.,q.z)*(1./11000.),max(0.,lod-7.4)).rg;
        float fine = textureLod(tSmoke,vec3(q.x*1.02,p.y*1.5-F.cam.w*16.,q.z)*(1./3100.)+.37,max(0.,lod-5.6)).r;
        float face = T*(.66+.68*big.r), body = clamp((face-h)/(.20*T)+(mid.r-.5)*1.9,0.,1.);
        float k = body*(.30+1.40*big.g)*(.30+.86*mid.r+.54*fine), e = 1.;
        if (F.bank.y > -1e8) {                                   // the sea's has an edge, and that is ragged
            float in_ = smoothstep(-30720.,30720.,p.x-F.bank.y+26000.*(big.r-.5)+7000.*(mid.r-.5));
            e = pow(.10+.90*in_,2.2);
        }
        float den = sig*k*e;
        bool known;
        float roof = roof_at(p.xz,known);
        if (known) {
            den *= 1.-.93*smoothstep(60.,300.,roof-p.y);           // not under a roof
            float off = p.y-roof;
            if (F.vapour.w > .01 && off > -90. && off < 1500.) den += F.vapour.w*1.05e-4*exp(-max(off,0.)/300.)*smoothstep(.40,.74,mid.r*.62+fine*.38)*2.2;
        }
        if (den < 1e-8) continue;
        // ---- what light it holds
        float rel = clamp(h/max(face,1.),0.,1.2);
        vec3 from = own*mix(1.,mix(.80,1.17,rel),1.-F.hour.x);
        if (uHow.z > .5) {
            float ps = F.probe[0].w;
            vec3 r = abs(p-F.probe[0].xyz)/(ps*(BOX*.5-1.5));
            float in_ = 1.-smoothstep(.72,1.,max(r.x,max(r.y,r.z)));
            if (in_ > 0.) {
                vec4 m = textureLod(tBounce[0],p/(ps*BOX),0.);
                float w = in_*smoothstep(.03,.22,m.a);
                if (w > 0.) from = mix(from,from*.50+m.rgb/m.a*mix(.62,.27,F.hour.x),w);
            }
        }
        if (F.sun.w > .01) {
            float lit_ = 1.;
            for (int c=0;c<3;++c) {
                vec3 v = p-F.cam.xyz-F.casc[c].xyz;
                vec2 u = vec2(dot(v,F.light[0].xyz),dot(v,F.light[1].xyz))/F.casc[c].w;
                if (F.casc[c].w <= 0. || max(abs(u.x),abs(u.y)) > .97) continue;
                lit_ = texture(tShadow,vec4(u*.5+.5,float(c),-dot(v,F.light[2].xyz)/F.light[0].w*.5+.5));
                break;
            }
            // What comes straight through it, and what has gone from drop to drop: the face of it lies white in the sun.
            float way = sig*e*max(face-h,0.)/max(.12,F.sun.y);
            from += warm*F.sun.w*(glow*lit_*exp(-.38*way)+.42*mix(.35,1.,lit_)*exp(-.55*way));
        }
        if (lamps_on > .03) from += of_lamps(p,dir,sig*e)*lamps_on*2.5;
        if (beams_on > .03) from += of_beams(p,dir,sig*e)*beams_on;
        float pass = exp(-den*dt);
        light += through*(1.-pass)*from;
        through *= pass;
        if (through < .004) break;
    }
    // What there is over the day's own light bends to white and is never cut off.
    float l = dot(light,vec3(.25,.55,.20)), most = .82;
    if (l > most) light *= (most+(1.-exp(-(l-most)*1.6))*.32)/l;
    oLight = vec4(light,through < .004 ? 0. : through);
}
)GLSL";

// The sixteen laid together, but only those of about the same distance.
const char* const fog_calm_fs = R"GLSL(
layout(binding=87) uniform sampler2D tLight;
layout(binding=88) uniform sampler2D tFar;
layout(location=0) out vec4 oLight;
void main() {
    ivec2 p = ivec2(gl_FragCoord.xy), most = textureSize(tLight,0)-1;
    float d = texelFetch(tFar,p,0).r, all = 0.;
    vec4 sum = vec4(0.);
    for (int y=-2;y<2;++y) for (int x=-2;x<2;++x) {
        ivec2 q = clamp(p+ivec2(x,y),ivec2(0),most);
        float e = texelFetch(tFar,q,0).r, w = 1./(1.+pow(abs(e-d)/(.05*min(e,d)+60.),2.))+1e-4;
        sum += w*texelFetch(tLight,q,0); all += w;
    }
    oLight = sum/all;
}
)GLSL";

const char* const fog_lay_fs = R"GLSL(
layout(binding=82) uniform sampler2D tWasDepth;
layout(binding=87) uniform sampler2D uFogLight;
layout(binding=88) uniform sampler2D uFogFar;
layout(location=0) out vec4 oColour;
)GLSL" CITY_FOG_OVER R"GLSL(
void main() {
    vec2 uv = gl_FragCoord.xy*F.port.zw, ndc = uv*2.-1.;
    float vz = 1./F.proj[2][3], vx = (ndc.x-F.proj[2][0]*vz)/F.proj[0][0], vy = (ndc.y-F.proj[2][1]*vz)/F.proj[1][1];
    vec3 lv = F.row[0].xyz*vx+F.row[1].xyz*vy+F.row[2].xyz*vz, dir = normalize(vec3(lv.x,-lv.y,lv.z));
    float z = texelFetch(tWasDepth,ivec2(gl_FragCoord.xy),0).r*2.-1., fwd = F.proj[2][3]*dot(F.row[2].xyz,vec3(dir.x,-dir.y,dir.z));
    float d = z > .9999995 ? 2e7 : min(2e7,F.proj[2][3]*F.proj[3][2]/(z*F.proj[2][3]-F.proj[2][2])/max(fwd,.05));
    vec4 c = fog_over(uv,d);
    float grain = fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))))-.5;
    oColour = vec4(max(c.rgb+grain*sqrt(max(c.rgb,1e-5))/300.*(1.-c.a),0.),c.a);
}
)GLSL";
} } }
