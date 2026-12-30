// See murk.h.
#pragma once
#include "murk_law.h"
namespace trmod { namespace murk_glsl {
constexpr const char* kVs = R"GLSL(#version 450 core
void main() { gl_Position=vec4(gl_VertexID==1 ? 3. : -1.,gl_VertexID==2 ? 3. : -1.,0.,1.); }
)GLSL";
constexpr const char* kFs = R"GLSL(#version 450 core
layout(binding=138) uniform sampler2D tSeen;
layout(binding=139) uniform sampler2D tDepth;
layout(binding=140) uniform sampler2DArray tNet;         // the light under small waves, 3.2 metres to a tile, a loop of 64 pictures
layout(binding=128) uniform sampler2D tTop;              // the shore's own water (surf.h): its surface, its depth, its flow
layout(binding=130) uniform sampler2D tSkin;             // foam, stir, breaking, for how long
layout(location=0) uniform vec4 A[16];
#define EYE A[0].xyz
#define TIME A[0].w
#define LEVEL A[1].x
#define SHARE A[1].z
#define SUN A[2].xyz
#define SUNNY A[2].w
#define STORM A[4].w
#define SPARK A[5].w
out vec4 colour;
)GLSL" MURK_LAW R"GLSL(
vec3 dec(vec3 c) { return mix(c/12.92,pow((c+.055)/1.055,vec3(2.4)),step(vec3(.04045),c)); }
vec3 enc(vec3 l) { return mix(l*12.92,1.055*pow(l,vec3(1./2.4))-.055,step(vec3(.0031308),l)); }
float hash(vec3 p) { p=fract(p*vec3(.1031,.1030,.0973)); p+=dot(p,p.yxz+33.33); return fract((p.x+p.y)*p.z); }
vec3 hash3(vec3 p) { p=fract(p*vec3(.1031,.1030,.0973)); p+=dot(p,p.yxz+33.33); return fract((p.xxy+p.yxx)*p.zyx); }
float noise(vec3 p) {
    vec3 i=floor(p), f=fract(p); f=f*f*(3.-2.*f);
    return mix(mix(mix(hash(i),hash(i+vec3(1,0,0)),f.x),mix(hash(i+vec3(0,1,0)),hash(i+vec3(1,1,0)),f.x),f.y),
               mix(mix(hash(i+vec3(0,0,1)),hash(i+vec3(1,0,1)),f.x),mix(hash(i+vec3(0,1,1)),hash(i+vec3(1,1,1)),f.x),f.y),f.z);
}
float net(vec2 p, float lod) {
    float t=fract(TIME/6.4)*64.; int a=int(t)&63, b=(a+1)&63;
    vec2 q=p/1.7;
    return mix(textureLod(tNet,vec3(q,a),lod).r,textureLod(tNet,vec3(q,b),lod).r,fract(t));
}
void main() {
    ivec2 at=ivec2(gl_FragCoord.xy);
    vec4 was=texelFetch(tSeen,at,0); vec3 c=dec(was.rgb);
    float z=texelFetch(tDepth,at,0).r;
    vec2 ndc=gl_FragCoord.xy*A[13].xy*2.-1.;
    vec3 q=vec3((ndc+A[7].zw)/A[7].xy,-1.);              // the camera looks along -z
    float far_=z>=.9999999 ? 1e5 : abs(A[8].z/((z*2.-1.)*A[8].y-A[8].x))/434., s=far_*length(q);
    vec3 w=normalize(A[9].xyz*q.x+A[10].xyz*q.y+A[11].xyz*q.z);
    vec3 sw=murkSun(SUN), per=murkPer(STORM)*A[3].w, fall=murkFall(A[4].rgb,A[3].rgb*SUNNY,SUN.y,A[6].rgb);
    float in_=max(LEVEL-EYE.y,0.), grain=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))));
    if (w.y>.02) {
        float most=(in_+.9)/w.y+1.;                      // no further than the surface, whatever is or is not drawn there
        if (in_<.30 && s>most*1.3+1.) { colour=was; return; }      // the lens lies in it: this look goes out over the water
        s=min(s,most);
    }
    s=min(s,90.);
    vec3 p=EYE+w*s; float deep=LEVEL-p.y;
    vec3 dx=dFdx(p), dy=dFdy(p);
    if (deep>.02 && far_<1e4) {                          // what stands in the water: lit through its surface
        vec3 n=normalize(cross(dx,dy)+1e-9); if (dot(n,w)>0.) n=-n;
        float faces=clamp(dot(n,sw)*1.15,0.,1.), sharp=max(log2(max(length(dx),length(dy))*80.),0.);
        float blur=max(sharp,abs(log2(max(deep,.15)/1.5))*.8);
        vec2 falls=p.xz-sw.xz/sw.y*deep; float light=.58*net(falls,min(blur,8.))+.42*net(mat2(.8,.6,-.6,.8)*falls*2.3+3.7,min(blur+1.2,8.));
        float open_=SUNNY*max(0.,SUN.y)*(1.-STORM)*exp(-deep*.10)*smoothstep(.02,.25,deep);
        float skin=smoothstep(.45,.75,-n.y)*(1.-smoothstep(1.,1.5,deep));      // (the surface itself, where a trough hangs under the still water)
        vec2 at=(p.xz-vec2(A[14].x,0.))/vec2(784.*.1474654,1664.*.1474654);
        if (A[14].y>.5 && at.x>0. && at.x<1. && at.y>0. && at.y<1.) {          // a wave over the shore is the surface too, however steep it stands
            vec4 h=textureLod(tTop,at,1.), k=textureLod(tSkin,at,1.); float most=min(.28+.55*k.z,h.y*.6)+.02;
            skin=max(skin,1.-smoothstep(most*.45,most,abs(h.x-p.y)));
        }
        c*=mix(max(1.+(light-1.)*1.6*faces*open_,.35)*mix(vec3(1.),murkDown(deep,STORM)*vec3(1.55,1.68,1.60),SHARE),vec3(1.),skin);
    }
    vec3 through=exp(-per*s);
    // the beams, and the clouds of air under what breaks: along the look
    float walk=min(s,15.), step_=walk/18., mean=0., weight=0., air=0., white=0., sand=0.; vec2 lean=sw.xz/sw.y;
    for (int i=0;i<18;++i) {
        float t=(float(i)+grain)*step_; vec3 o=EYE+w*t; float below=max(LEVEL-o.y,0.);
        vec2 enter=o.xz+lean*below; float take=exp(-per.g*t-below*.06);
        float beam=1.5*smoothstep(.40,.82,noise(vec3(enter*.68+vec2(TIME*.05,0.),TIME*.21)))+.8*smoothstep(.45,.85,noise(vec3(enter*1.9-vec2(0.,TIME*.07),TIME*.34+7.)));
        mean+=beam*take; weight+=take;
        vec2 uv=(o.xz-vec2(A[14].x,0.))/vec2(784.*.1474654,1664.*.1474654);
        if (A[14].y>.5 && uv.x>0. && uv.x<1. && uv.y>0. && uv.y<1.) {
            vec4 k=textureLod(tSkin,uv,1.), h=textureLod(tTop,uv,1.); float under=h.x-o.y;
            if (under>-.05 && h.y>.05) {
                float boil=k.z*smoothstep(.10,.50,k.w)+.10*k.x*k.x, reach_=.35+.9*boil;
                float puffs=.55*noise(o*vec3(3.1,3.7,3.1)-vec3(-TIME*1.1,TIME*.35,0.))+.30*noise(o*8.3+vec3(TIME*1.7,-TIME,0.))+.15*noise(o*19.);
                float cloud=boil*5.5*smoothstep(.30,.72,puffs+.42*boil*exp(-under/reach_)-.10)*exp(-max(under,0.)/reach_);
                float lift=k.y*.55*exp(-max(h.y-under,0.)*2.2);
                float gone=exp(-air); white+=gone*(1.-exp(-cloud*step_))*exp(-per.g*t)*(.70+.6*puffs); sand+=gone*(1.-exp(-lift*step_))*exp(-per.g*t); air+=(cloud+lift)*step_;
            }
        }
    }
    float shafts=weight>0. ? mean/weight-.55 : 0.;
    float middle=in_-w.y*min(s,1./per.g)*.45;
    vec3 glow=murkGlow(w,sw,fall,SUNNY*(1.-STORM),max(middle,0.),STORM);
    float strong=SUNNY*max(0.,SUN.y)*(1.-STORM)*(.55+1.5*pow(max(0.,dot(w,sw)),2.));
    glow*=max(1.+shafts*strong*1.5,.45);
    c=c*through*exp(-air)+glow*(1.-through)+fall*vec3(.62,.88,.84)*murkDown(in_*.5,STORM)*white+fall*vec3(.30,.27,.17)*sand;
    // what drifts in it: single specks near the lens, each at a place of its own
    float specks=0., own=0.; float px=length(fwidth(w))*.7+1e-5;
    for (int i=0;i<7;++i) {
        float r=.45*pow(1.42,float(i)), size=.16*pow(1.30,float(i)); vec3 o=EYE+w*r+vec3(.021,-.010,.013)*TIME, i_=floor(o/size), h=hash3(i_+float(i)*17.);
        vec3 mote=(i_+.2+.6*h)*size-(EYE+vec3(.021,-.010,.013)*TIME); float along=dot(mote,w); if (along<.12 || along>s) continue;
        float off=length(mote-w*along)/along, rad=mix(.0007,.0021,h.x*h.x)/along, soft=max(rad,px);
        float here=exp(-off*off/(soft*soft)*1.4)*rad*rad/(soft*soft)*step(.35,h.y)*smoothstep(.12,.45,along);
        specks+=here*exp(-per.g*along);
        if (SPARK>0.) { vec3 to=EYE+mote-A[12].xyz; own+=here*exp(-dot(to,to)*1.1)*smoothstep(.2,1.6,A[12].w)*(.4+1.6*h.z); }
    }
    c+=fall*vec3(.42,.50,.44)*specks*1.1*murkDown(in_,STORM)+vec3(.02,.42,.72)*own*SPARK*2.4;
    c=max(mix(dec(was.rgb),c,SHARE),vec3(0.));
    float m=max(c.r,max(c.g,c.b)), k=m<.72 ? m : .72+.28*(1.-exp(-(m-.72)/.28)); c*=k/max(m,1e-4);
    vec3 e=enc(c)+(grain-.5)/255.;
    colour=vec4(e,dot(e,vec3(.299,.587,.114)));
}
)GLSL";
}}
