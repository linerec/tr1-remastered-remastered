// Positions in metres over the sea, north along z. See mist.cpp for the rows.
#pragma once
#include "air_law.h"
#include "clouds_read.h"
namespace trmod { namespace mist { namespace {
const char* const kHead = R"GLSL(#version 450 core
layout(binding=105) uniform sampler2D depthMap;
layout(location=0) uniform vec4 A[15];
#define eye A[0].xyz
#define bank A[1]
#define drift A[2].xy
#define sun A[3].xyz
#define moon A[6].xyz
vec3 ray(vec2 pixel) {
    float z = 1./A[11].y;
    vec2 v = (pixel*A[9].xy*2.-1.-A[10].zw*z)/A[10].xy;
    return v.x*A[12].xyz + v.y*A[13].xyz + z*A[14].xyz;
}
float distanceTo(ivec2 pixel, vec3 v) {
    float z = texelFetch(depthMap,pixel,0).r;
    if (z >= .9999999) return 50000.;
    if (z < .00001) return 0.;
    vec3 p = A[11].xyz;
    float d = abs(p.z/((2.*z-1.)*p.y-p.x))/434.;
    // Only the far mesh bends the last part of the depth range (city_far.inl).
    float end = .63*abs(p.z/(p.y-p.x))/434.;
    if (d > end) {
        float real = end*pow(max((end/.63/d-1.)/.5873,1e-6),-1.4925);
        vec2 a = (eye.xz+real*v.xz)*(434./1024.);
        if (a.x<0. || a.y<0. || a.x>(a.y<512.?512.:1024.) || a.y>1024.) d = real;
    }
    return min(50000.,length(v)*d);
}
)GLSL";
const char* const kMarch = AIR_LAW CLOUDS_READ R"GLSL(
layout(location=15) uniform vec4 towers[16];
layout(binding=106) uniform sampler2D chart;
layout(binding=107) uniform sampler2D rolls;
layout(location=0) out vec4 light;
layout(location=1) out float farSide;
vec4 land(vec2 p, float lod) {
    vec2 uv = (p-A[9].z)*A[7].w;
    return textureLod(chart,uv,lod)*vec4(510.,510.,1.,1.);
}
// Broad swell, folds and small shreds travelling past each other. Hills bend
// the flow and slow the lowest part of it on the sheltered side.
vec4 waves(vec2 p, float lod) {
    // Stretch the long crests along the lee side of the downs.
    vec2 u = mat2(.91,.41,-.41,.91)*(p+drift);
    vec4 a = textureLod(rolls,u/vec2(5020.,3280.),max(0.,lod-1.))-.5;
    vec2 q = p+drift*1.34+vec2(a.z,a.w)*52.;
    vec4 b = textureLod(rolls,mat2(.94,.34,-.34,.94)*q/vec2(2190.,1540.),lod)-.5;
    return vec4(a.r+.38*b.r+.19*b.g, a.b+.45*b.a, b.g, a.g);
}
float shade(vec3 p, vec3 d) {
    float s = 0., r = 11.;
    for (int i=0;i<17;++i) {
        vec2 q = p.xz+d.xz*r;
        vec4 h = land(q,clamp(log2(r/125.),0.,4.));
        float high = max(h.r,h.g)-p.y-r*d.y;
        s = max(s,smoothstep(-4.-.022*r,5.+.024*r,high));
        r = r*1.34+4.;
    }
    vec2 flatDir = d.xz/max(length(d.xz),.001);
    for (int i=0; i<16; ++i) {
        vec4 tower = towers[i];
        vec2 to = tower.xy-p.xz;
        float along = dot(to,flatDir), across = abs(dot(to,vec2(-flatDir.y,flatDir.x)));
        float under = (tower.z-p.y)*length(d.xz)-along*d.y;
        float blur = 6.+along*.024;
        if (along>0. && under>0. && tower.w>0.)
            s = max(s,.88*(1.-smoothstep(0.,tower.w+blur,across))*smoothstep(0.,8.,under)*tower.w/(tower.w+blur*.35));
    }
    return 1.-.82*s;
}
void main() {
    ivec2 px = min(ivec2(gl_FragCoord.xy*2.),textureSize(depthMap,0)-1);
    vec3 v = ray(vec2(px)+.5), d = normalize(v);
    float end = distanceTo(px,v);
    farSide = end; light = vec4(0.);
    float top = bank.x>0.?bank.y:14., wet = smoothstep(160.,220.,top)*smoothstep(.03,.4,A[4].w), roll = min(.7*top,36.)+wet*92.;
    float lid = max(top+.90*roll+wet*45., A[2].z>0.?38.:0.);
    float dy = abs(d.y)<1e-6 ? 1e-6 : d.y;
    vec2 plane = (vec2(-2.,lid)-eye.y)/dy;
    float a = max(0.,min(plane.x,plane.y)), b = min(min(end,18000.),max(plane.x,plane.y));
    if (b<=a) return;
    float open = smoothstep(.17,.62,bank.z), fade = mix(open,1.,wet);
    float cut = .42-1.12*fade, reach = min(5200.,12./max(.0001,bank.x));
    b = min(b, a+reach+max(0.,eye.y-top)*min(24.,1./abs(dy)));
    int n = A[9].w>=3.?28:18;
    float dt = (b-a)/float(n), lod = clamp(log2(max(dt,.1)*.042),0.,4.);
    float jit = fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))));
    vec3 dir = sun.y>-.045 ? sun : moon;
    float side = 0.;
    float through = 1., at = 0., swell = 0., lit = 0., veil = 0.;
    for (int i=0;i<n;++i) {
        float t = a+(float(i)+.24+.52*jit)*dt;
        vec3 p = eye+d*t;
        vec4 h = land(p.xz,0.);
        vec2 q = p.xz+vec2(.53,-.77)*min(h.r,top)*.65;
        vec4 w = waves(q,lod);
        float coast = smoothstep(.08,.48,h.a+.30*w.y+.12*w.w);
        h.a = max(0.,2.*h.a-1.);
        float face = top+roll*(w.x+.24*w.w)+wet*min(54.,h.r*.25), off = p.y-h.r;
        // The nearest veils are pulled apart as they rise through the inversion.
        float close = 1.-smoothstep(45.,320.,t);
        vec2 tuft = textureLod(rolls,(p.xz+drift*1.63+p.y*vec2(.62,-1.9))/389.,lod).ga-.5;
        float thick = smoothstep(-.12,.32,(face-p.y)/roll+.13*w.z+close*(.48*tuft.x+.33*tuft.y));
        float patchy = smoothstep(cut-.22,cut+.12,w.y+.32*w.x+.09*h.a);
        float edge = smoothstep(-74.,74.,p.x-bank.w+90.*w.y+24.*w.z);
        float den = bank.x*thick*mix(patchy,1.,wet)*clamp(1.+1.17*w.y+.46*w.z,.2,1.7)*pow(.1+.9*edge,2.2);
        den *= smoothstep(-2.,5.,off)*(1.-smoothstep(4400.,9900.,t))*mix(coast,1.,wet);
        den *= 1.+.40*fade*(1.-close)+close*1.35*tuft.x;
        den *= 1.-.36*close;
        den *= 1.-.85*(1.-fade)*smoothstep(1300.,4500.,t);
        // Cold pools and damp grass. Their tops stay close to the ground.
        float hollow = smoothstep(.05,.54,h.a+.72*w.w+.36*w.z);
        float low = A[2].z*hollow*(1.-smoothstep(8.,33.,h.r))*smoothstep(8.,80.,t);
        den += .022*low*coast*smoothstep(-1.,1.,off)*(1.-smoothstep(1.,6.+5.*hollow,off));
        float loss = through*(1.-exp(-den*dt));
        // Neighbouring folds intercept low sunlight and leave a bright lip.
        vec4 next = waves(q+dir.xz*46.,lod);
        float slope = w.x+.24*w.w-next.x-.24*next.w;
        side += loss*smoothstep(-.14,.17,slope+.13*w.x+.065*dir.y);
        at += loss*t; swell += loss*(w.x+.18*w.z);
        lit += loss*h.b;
        veil += loss*clamp((face-p.y)/roll,0.,1.);
        through -= loss;
        if (through<.012) break;
    }
    float opacity = 1.-through;
    if (opacity<.001) return;
    at /= opacity; swell /= opacity; lit /= opacity; veil /= opacity;
    vec3 p = eye+d*at;
    float sunny = smoothstep(-.052,.045,sun.y), night = 1.-smoothstep(-.16,-.035,sun.y);
    float towards = max(0.,dot(d,dir)), glint = pow(towards,9.);
    float lowSun = 1.-smoothstep(.025,.32,sun.y);
    float shadow = shade(p,dir);
    float cloud = uCloudSet[0].x>.5 ? rk_cloud_shade(p) : A[3].w;
    float bright = shadow*(.24+.76*cloud);
    float curl = clamp(side/opacity+.45*swell-.21*veil,0.,1.);
    float lightSide = (.16+1.05*curl)*(.81+1.09*glint+.22*towards)*bright;
    vec3 sky = A[5].rgb;
    vec3 glow = vec3(1.,.32,.058)*lit*lit*night*A[0].w*.245;
    vec3 cool = mix(vec3(.89,.945,1.06),vec3(.80,.84,1.25),lowSun);
    float day = dot(sky,vec3(.25,.57,.18));
    vec3 soft = (.32*sky+.68*day*cool)*(1.01+.40*swell-.21*veil);
    vec3 rim = mix(A[4].rgb,vec3(1.,.55,.25)*max(.34,A[4].r),.48*lowSun);
    rim = rim / (1.+max(0.,rim.r)*.18);
    vec3 c = soft+sunny*rim*lightSide*.227*(1.-.85*wet*A[4].w);
    c += night*(vec3(.009,.015,.032)+A[7].rgb*(.021+.091*lightSide)*smoothstep(-.04,.12,moon.y))+glow;
    c *= 1.-.24*wet*A[4].w;
    float air = air_left(air_way(at*434.,(eye.y+p.y)*434.,A[8]),A[8]);
    c = mix(.94*sky+.06*c,c,air);
    c = max(c,vec3(0.));
    float peak = max(c.r,max(c.g,c.b));
    c = mix(c,vec3(peak),.41*smoothstep(.6,1.5,peak));
    c /= 1.+max(0.,peak-.78)*.92;
    vec3 enc = mix(c*12.92,1.055*pow(c,vec3(1./2.4))-.055,step(vec3(.0031308),c));
    light = vec4((A[6].w>.5?enc:c)*opacity,opacity);
}
)GLSL";
const char* const kLay = R"GLSL(
layout(binding=108) uniform sampler2D halfLight;
layout(binding=109) uniform sampler2D halfDepth;
layout(location=0,index=0) out vec4 colour;
layout(location=0,index=1) out vec4 hide;
void main() {
    vec3 v = ray(gl_FragCoord.xy);
    float d = distanceTo(ivec2(gl_FragCoord.xy),v);
    vec2 q = (gl_FragCoord.xy-1.5)*.5, f = fract(q);
    ivec2 b = ivec2(floor(q)), hi = textureSize(halfLight,0)-1;
    vec4 sum = vec4(0.);
    float all = 0., nearest = 1e6;
    for (int i=0;i<4;++i) {
        ivec2 o = ivec2(i&1,i>>1), p = clamp(b+o,ivec2(0),hi);
        float e = texelFetch(halfDepth,p,0).r, delta = abs(e-d)/(.025*min(e,d)+.7);
        float w = (.08+(o.x==1?f.x:1.-f.x)*(o.y==1?f.y:1.-f.y))/(1.+delta*delta);
        sum += texelFetch(halfLight,p,0)*w; all += w; nearest = min(nearest,e);
    }
    vec4 c = sum/max(all,1e-16);
    // Thin wires and railings can fall between all four half samples.
    if (nearest>d*1.08+1.) {
        float h = eye.y+min(0.,normalize(v).y)*d;
        c *= 1.-smoothstep(bank.y*.77,bank.y*1.34,h);
    }
    float noise = fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))))-.5;
    c.rgb += noise*c.a/255.;
    colour = vec4(c.rgb,dot(c.rgb,vec3(.299,.587,.114)));
    hide = vec4(c.a);
}
)GLSL";
}}}
