// Compiled with glsl::head in city_gl.cpp. No change to the town's shaders.
const char* const hillVS=R"GLSL(
layout(binding=90) uniform sampler2DArray heights;
layout(binding=91) uniform sampler2DArray fieldMap;
layout(location=0) uniform vec4 castAt;
layout(location=0) in uvec4 point;
layout(location=1) in uvec4 extra;
layout(location=2) in uint flag;
layout(location=3) in uvec4 base;
layout(location=4) in uvec4 data;
out vec3 rel,normal;
out vec4 paint;
flat out vec4 tree;
const vec2 corners[6]=vec2[6](vec2(0),vec2(1,0),vec2(1),vec2(0),vec2(1),vec2(0,1));
vec2 mapAt(vec2 g) { return (g.yx+.5)/1025.; }
float heightAt(vec2 g) { return textureLod(heights,vec3(mapAt(g),0),0.).r; }
vec3 surfaceAt(vec2 g) {
    return vec3(g.x*512.,heightAt(g),(g.y+1024.)*512.);
}
// Where a flower grows and where it does not: slow patches, the same for the plants near by and for the colour of the ground far off.
float knot(ivec2 i) { uint h=uint(i.x)*374761393u+uint(i.y)*668265263u; h=(h^(h>>13))*1274126177u; return float((h^(h>>16))&0xffffu)/65535.; }
float drifts(vec2 metres,float size) {
    vec2 q=metres/size; ivec2 i=ivec2(floor(q)); q-=vec2(i); q=q*q*(3.-2.*q);
    return mix(mix(knot(i),knot(i+ivec2(1,0)),q.x),mix(knot(i+ivec2(0,1)),knot(i+ivec2(1,1)),q.x),q.y);
}
float within(float a,float b,float ease,float day) { return smoothstep(a-ease,a+ease,day)*(1.-smoothstep(b-ease,b+ease,day)); }
void main() {
    paint=vec4(0.);
    tree=vec4(0.);
    normal=vec3(0.,1.,0.);
    vec2 eye=F.cam.xz/512.-vec2(0,1024);
#ifdef GROUND
    vec3 tile=uintBitsToFloat(base.xyz);
    float pitch=tile.z;
    vec2 g=tile.xy+vec2(gl_VertexID%17,gl_VertexID/17)*pitch;
    vec2 away=abs(g-eye);
    float bend=smoothstep(74.,96.,max(away.x,away.y)/pitch);
    if (pitch>=1.) {
        float keep=texelFetch(fieldMap,ivec3(g.yx,0),0).w*255.;
        bend*=pitch==1.?smoothstep(3.,16.,keep):pitch==2.?smoothstep(201.,248.,keep):0.;
    }
    vec2 to=g-mod(g,2.*pitch);
    vec3 p=mix(surfaceAt(g),surfaceAt(to),bend);
    if (p.y < -5.85*434. && castAt.x!=0. && p.x>=.1*434.) p.y-=16.*434.;
    rel=p-F.cam.xyz;
    // The same horizon as the surrounding far mesh.
    rel.y-=dot(rel.xz,rel.xz)/(12742000.*434.)*smoothstep(.02,55.,(p.z/1024.-512.));
    paint.xy=mapAt(p.xz/512.-vec2(0,1024));
#elif defined(GRASS)
    ivec2 cell=ivec2(floor(eye*2.))+ivec2(gl_InstanceID%144,gl_InstanceID/144)-72;
    uint key=hash(uint(cell.x)*2048u+uint(cell.y));
    vec2 g=(vec2(cell)+vec2(rnd(key),rnd(key+1u)))*.5;
    if (min(g.x,g.y)<0. || max(g.x,g.y)>1024.) { gl_Position=vec4(2.,2.,2.,1.); return; }
    vec3 p=surfaceAt(g);
    vec4 w=textureLod(fieldMap,vec3(mapAt(g),1),0.);
    vec4 f=textureLod(fieldMap,vec3(mapAt(g),0),0.);
    float d=length(p-F.cam.xyz)/434.;
    vec4 b=textureLod(fieldMap,vec3(mapAt(g),2),0.);
    float trod=(textureLod(fieldMap,vec3(mapAt(g),3),0.).b-.5)*4.;
    float thick=(1.-smoothstep(33.,41.,d))*smoothstep(-.1,.7,trod)*smoothstep(.40,.62,w.x+w.y+w.z+b.y+b.z);
    if (thick<.01 || p.z<536.*1024. || length(f.xy-.5)>.44) { gl_Position=vec4(2.,2.,2.,1.); return; }
    // What stands here: the covers draw lots, and now and then something of its own kind comes up between them.
    float lot=rnd(key+7u)*(w.x+w.y+w.z+b.y+b.z), rare=rnd(key+9u), lush=rnd(key+11u);
    int kind=-1; float tall=0., broad_=0.;
    float day=F.year.w;
    vec2 at_=g*1.17972; float patch_=drifts(at_,23.),fine_=drifts(at_+300.,6.5),luck=rnd(key+17u),low=1.;
    bool withered=day>262. || day<122.;
    if (lot<w.y) {
        // Bracken: green from May, fox red from October, broken down lower and lower till the new fronds come.
        kind=withered?23:2; tall=withered?330.*(.62+.5*lush)*(day>262.?smoothstep(256.,276.,day):1.-.55*smoothstep(10.,118.,day)):390.*(.62+.5*lush)*smoothstep(118.,168.,day); broad_=1.15;
        if (withered && day<122. && day>70. && fine_>.62) { kind=17; tall=88.; broad_=1.5; }
    }
    else if (lot<w.y+w.z) { kind=day>210.&&day<265.?1:0; tall=300.*(.62+.6*lush); broad_=1.2; }
    else if (lot<w.y+w.z+b.y) { kind=3; tall=205.*(.55+.6*lush); broad_=1.15; if (rnd(key+13u)>.62) kind=-1; }
    else if (lot>w.x+w.y+w.z+b.y) {
        // The floor of the wood. Snowdrops, then anemones and primroses, in May the bluebells as far as one sees, ferns in summer, toadstools in October.
        kind=-2;
        if (day<72. || day>350.) { if (patch_>.58 && fine_>.42) { kind=26; tall=82.; broad_=1.5; } }
        else if (day<107.) { if (patch_>.50 && fine_>.38) { kind=18; tall=92.; broad_=1.6; } else if (fine_<.24) { kind=17; tall=84.; broad_=1.5; } }
        else if (day<148.) { if (patch_>.24 && luck<.94) { kind=15; tall=178.*(.75+.5*lush)*within(108.,145.,5.,day); broad_=1.25; } else if (fine_>.7) { kind=18; tall=92.; broad_=1.6; } }
        if (day>262. && day<336. && luck>.972) { kind=29; tall=86.; broad_=1.3; }
        if (kind==-2) {
            if (luck>.955) { kind=24; tall=300.*(.6+.5*lush); broad_=1.1; }
            else if (luck>.93 && day>268. && day<345.) { kind=30; tall=470.*(.6+.6*lush); broad_=.95; }
            else { gl_Position=vec4(2.,2.,2.,1.); return; }
        }
    }
    else {
        // The turf's own year.
        if (day>70. && day<106. && patch_>.60 && fine_>.34) { kind=16; tall=172.*(.8+.4*lush)*within(74.,102.,4.,day); broad_=1.2; }
        else if (day>126. && day<178. && patch_>.36 && luck<.62) { kind=19; tall=205.*(.7+.5*lush); broad_=1.25; }
        else if (day>150. && day<212. && patch_<.34 && luck<.55) { kind=fine_>.5?20:21; tall=245.*(.7+.5*lush); broad_=1.15; }
        else if (day>190. && day<258. && luck<.20) { kind=27; tall=140.*(.7+.5*lush); broad_=1.3; }
        else if ((day>318. || day<98.) && luck<.22) { kind=25; tall=190.*(.6+.6*lush); broad_=1.35; }
        else if (rnd(key+13u)<.045) { kind=3; tall=130.*(.6+.6*lush); broad_=1.2; }
        if (day>118. && day<176. && trod<1.75 && luck>.42) { kind=22; tall=420.*(.6+.5*lush)*within(122.,170.,5.,day); broad_=.95; }
        if (day>186. && day<258. && drifts(at_+900.,31.)>.80 && luck<.7) { kind=28; tall=620.*(.7+.4*lush); broad_=.7; }
    }
    if (kind<0) { kind=14; tall=(lot<w.x?62.:96.)*(.62+.75*lush); broad_=1.7; }      // turf, on the ridges a little longer
    if (rare<.0045 && w.z+b.y>.4) { kind=4; tall=560.*(.7+.6*lush); broad_=1.15; }
    else if (rare>.994 && w.y>.25 && day>150. && day<215.) { kind=5; tall=520.*(.8+.4*lush); broad_=.6; }
    else if (rare>.972 && rare<.99 && w.x>.4 && trod<1.6) { kind=rare>.981?6:7; tall=(rare>.981?300.:330.)*(.6+.5*lush); broad_=1.25; }
    uint stem=key+uint(gl_VertexID/6)*73u;
    vec2 uv=corners[gl_VertexID%6];
    // Three fans that lean apart, and for what grows broad a fourth, nearly lying: full from the side, and from above no star of three lines.
    int fan=gl_VertexID/6;
    float theta=rnd(key+2u)*6.283+2.094*float(fan)+.5*(rnd(stem+2u)-.5);
    bool broadly=kind<=1||kind==4||kind==6||kind==14;
    if (fan==3 && (!broadly || F.wet.z>.3)) { gl_Position=vec4(2.,2.,2.,1.); return; }
    vec2 axis=vec2(cos(theta),sin(theta));
    float lean=(kind<=1?.42:kind==2?.46:kind==3?.40:kind==4?.44:kind==5?.10:kind==6?.55:kind==7?.26:.55)*(.75+.5*rnd(stem+4u));
    if (fan==3) { lean=kind<=1?1.1:1.5; tall*=.74; }
    // Under snow only here and there a plant still looks out.
    if (F.wet.z>.12 && rnd(key+21u)<F.wet.z*(kind==3||kind==25||kind==23?.72:kind<=1?.97:.90)) { gl_Position=vec4(2.,2.,2.,1.); return; }
    float high=tall*thick*(1.-.42*F.wet.z);
    vec3 q=p-F.cam.xyz;
    vec2 push=vec2(0.);
    if (F.body_at.w>0.) {
        for (int side=0;side<2;side++) {
            vec3 diff=q-F.body[9+side*6].xyz;
            push+=diff.xz*(1.-smoothstep(42.,226.,length(diff.xz)))*(1.-smoothstep(100.,325.,abs(diff.y)));
        }
    }
    // Gusts run over the grass as waves of bent stalks (wind_law.h), with a flutter of its own in each tuft.
    float hard_=F.breeze.w,blow=gust(p.xz/434.,normalize(F.breeze.xz+1e-5),hard_,F.cam.w);
    vec2 breeze=F.breeze.xz*(blow*(.10+.80*hard_)+hard_*.16+(.05+.17*hard_*(.4+blow))*sin(dot(g,vec2(.45,.25))+F.cam.w*(2.+3.*hard_)));
    vec2 bend=axis*lean+breeze*.7+push*.0035;
    q.xz+=high*(bend*uv.y-axis*(fan==3?.45:.10)*broad_+vec2(-axis.y,axis.x)*(uv.x-.5)*broad_);
    // Its foot follows the slope it stands on, or a broad plant would float on one side.
    vec2 fall=(f.xy*2.-1.)/max(.35,sqrt(max(.01,1.-dot(f.xy*2.-1.,f.xy*2.-1.))));
    q.y-=dot(fall,(q-p+F.cam.xyz).xz)*(1.-.45*uv.y);
    q.y+=high*uv.y*(fan==3?.8:1.)-(high*.07+6.);
    rel=q;
    normal=normalize(vec3(axis.x*.3,1.,axis.y*.3)+vec3((uv.x-.5)*-axis.y,0.,(uv.x-.5)*axis.x)*.8);
    paint=vec4(uv,float(kind),f.z);
    // How squarely one looks at this fan: seen along its edge it is a line, and goes.
    vec3 flat_=normalize(vec3(axis.x,-lean*(fan==3?1.25:1.),axis.y));
    tree=vec4(float(kind),rnd(key+5u),f.z,smoothstep(.05,.22,abs(dot(flat_,normalize(p-F.cam.xyz+vec3(0.,high*.4,0.))))));
#elif defined(FOAM)
    rel=uintBitsToFloat(point.xyz)-F.cam.xyz;
    paint.xyz=uintBitsToFloat(extra.xyz);
#else
    vec4 root=uintBitsToFloat(base), info=uintBitsToFloat(data);
    vec3 centre=root.xyz-F.cam.xyz;
    float d=length(centre)/434.;
    float fade=smoothstep(45.,53.,d);
    bool shadow=castAt.w>0.;
    tree=vec4(floor(info.z/4.),info.w,fade,info.z);
#ifdef CARD
    if (!shadow && fade<=0.) { gl_Position=vec4(2.,2.,2.,1.); return; }
    vec2 uv=corners[gl_VertexID%6];
    vec3 view=shadow?F.sun.xyz:normalize(-centre);
    vec2 dir=normalize(view.xz+vec2(.00001));
    vec2 right=vec2(dir.y,-dir.x);
    float steep=smoothstep(.48,.95,view.y);
    vec3 up=normalize(mix(vec3(0,1,0),vec3(-dir.x,.1,-dir.y),steep));
    vec3 q=vec3(right.x,0.,right.y)*(uv.x-.5)+up*(uv.y-.5);
    rel=centre+(vec3(0,.53,0)+q*1.2)*root.w;
    normal=vec3(dir.x,0.,dir.y);
    paint=vec4(uv,3.+info.z*4.+mod(round(atan(info.y,info.x)*.63661977),4.),0.);
#else
    if (!shadow && fade>=1.) { gl_Position=vec4(2.,2.,2.,1.); return; }
    vec4 a=uintBitsToFloat(point),b=uintBitsToFloat(extra);
    mat2 rot=mat2(info.xy,vec2(-info.y,info.x));
    vec3 q=a.xyz*root.w;
    q.xz=rot*q.xz;
    rel=centre+q+swayed(q,root.xyz);
    normal=vec3(a.w,b.xy);
    normal.xz=rot*normal.xz;
    paint=vec4(b.zw,uintBitsToFloat(flag),root.w);
#endif
    if (shadow) {
        vec3 q=rel-castAt.xyz;
        gl_Position=vec4(dot(q,F.light[0].xyz)/castAt.w,dot(q,F.light[1].xyz)/castAt.w,
                         max(-1.,-dot(q,F.light[2].xyz)/F.light[0].w),1.);
        return;
    }
#endif
    gl_Position=clip_pos(rel);
    float end=-F.proj[3].z/max(-1.-F.proj[2].z,.0000001);
    float z=gl_Position.w;
    if (z>.63*end) {
        float span=-F.proj[3].z*(1./.63-1.)/end;
        gl_Position.z=z*(1.-max(.00000065,span*pow(.63*end/z,.67)));
    }
}
)GLSL";
// The hill as the light sees it from straight above (city_bounce_shaders.h, tPlan and tFront): without it whatever stands up there had no ground under it
// that throws the sun back, and its shaded sides went black.
const char* const hillPlanVS=R"GLSL(
out vec2 at;
void main() {
    vec2 k=vec2(gl_VertexID==1||gl_VertexID==3||gl_VertexID==4?1.:0.,gl_VertexID==2||gl_VertexID==4||gl_VertexID==5?1.:0.);
    at=k*1024.;                                          // samples, 512 units apart, from the town's north edge on
    gl_Position=vec4((k*524288.+vec2(0.,524288.))*F.field.x*2.-1.,0.,1.);
}
)GLSL";
const char* const hillPlanFS=R"GLSL(
layout(binding=90) uniform sampler2DArray heights;
layout(binding=91) uniform sampler2DArray fieldMap;
in vec2 at;
layout(location=0) out vec4 top;
void main() {
    vec2 uv=(at.yx+.5)/1025.;
    vec4 a=textureLod(fieldMap,vec3(uv,1),0.),b=textureLod(fieldMap,vec3(uv,2),0.);
    vec3 c=a.x*vec3(.100,.135,.045)+a.y*vec3(.080,.120,.032)+a.z*vec3(.088,.086,.040)+a.w*vec3(.170,.160,.135)
          +b.x*vec3(.150,.140,.120)+b.y*vec3(.150,.150,.068)+b.z*vec3(.085,.070,.045)+b.w*vec3(.200,.185,.160);
    top=vec4(sqrt(c/max(.2,dot(a+b,vec4(1.)))),0.);
    gl_FragDepth=.5-textureLod(heights,vec3(uv,0),0.).r/80000.;
}
)GLSL";
const char* const hillFS=R"GLSL(
layout(binding=90) uniform sampler2DArray heights;
layout(binding=92) uniform sampler2DArray leaves;
layout(binding=95) uniform sampler2DArray sprigs;    // plants and boughs, their own colours
in vec3 rel,normal;
in vec4 paint;
flat in vec4 tree;
// How many leaves this tree still has: some stand bare when the neighbour is in full colour.
float leafy(float seed) { float m=F.leaf.x; return clamp(m+(fract(seed*41.7)-.5)*2.4*m*(1.-m),0.,1.); }
#ifdef SHADOW
void main() {
    vec4 pic=texture(leaves,paint.xyz);
    if (pic.a<.38 || (tree.x!=1. && pic.b>.13 && pic.b*1.65>leafy(tree.y)*1.6+.1 && fract(pic.b*8.75+tree.y)>.20)) discard;
}
#else
layout(binding=91) uniform sampler2DArray fieldMap;
layout(binding=48) uniform sampler2DArray colour;
layout(binding=49) uniform sampler2DArray grain;
layout(binding=51) uniform sampler2DArrayShadow tShadow;
layout(binding=80) uniform sampler2DArray dirt;
layout(binding=93) uniform sampler2DArray tiles;     // turf heather rock scree needles path wall; alpha: relief
layout(binding=94) uniform sampler2DArray slopes;
layout(location=1) uniform vec4 layers[2];
layout(location=0) out vec4 frag;
struct Surf { float ao; };
float sunlight_(vec3 r,vec3 n) {
    for (int i=0;i<3;i++) {
        float radius=F.casc[i].w;
        if (radius<=0.) continue;
        vec3 q=r+n*(.0011*radius)-F.casc[i].xyz;
        vec2 uv=vec2(dot(q,F.light[0].xyz),dot(q,F.light[1].xyz))/radius;
        if (max(abs(uv.x),abs(uv.y))>.97) continue;
        float depth=.5-(dot(q,F.light[2].xyz)*.5+radius*.00036)/F.light[0].w;
        return texture(tShadow,vec4(.5*uv+.5,float(i),depth));
    }
    return 1.;
}
#define LEAVES
)GLSL"
#include "city_daylight.inl"
CITY_HEAVENS
R"GLSL(
vec3 develop(vec3 x) {
    const float m=.22,s=.532;
    vec3 low=m*pow(max(x,0.)/m,vec3(F.light[2].w)),high=1.-(1.-s)*exp(-2.137*(x-s));
    return mix(mix(low,x,smoothstep(vec3(0.),vec3(m),x)),high,step(vec3(s),x));
}
float grainNoise(vec2 p) {
    vec2 i=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    uvec2 q=uvec2(ivec2(i)+32768);
    float a=rnd(q.x*7919u^q.y*104729u),b=rnd((q.x+1u)*7919u^q.y*104729u);
    float c=rnd(q.x*7919u^(q.y+1u)*104729u),d=rnd((q.x+1u)*7919u^(q.y+1u)*104729u);
    return mix(mix(a,b,f.x),mix(c,d,f.x),f.y);
}
// Match the town's three samples through a moving bank of sea fog.
float opticalDepth(float d) {
    float depth=air_way(d,2.*F.cam.y+rel.y+5120.,F.thin);
    if (F.year.y<=.02) return depth;
    vec2 ray=rel.xz*min(1.,2.2*F.air.x/d);
    vec2 drift=F.breeze.xz*F.cam.w*(140.+900.*F.breeze.w);
    float total=0.;
    for (int i=0;i<3;i++) {
        vec2 p=F.cam.xz+ray*(.18+.32*float(i));
        float edge=F.bank.y< -1e8?1.:F.bank.x*(.10+.90*smoothstep(-30720.,30720.,p.x-F.bank.y+9000.*(grainNoise(p*.00006)-.5)));
        total+=edge*(.62+.76*grainNoise((p-drift)*.000042+7.));
    }
    return depth*total/3.;
}
// Outside the last shadow cascade the hill used to have no tree shadows.
// March towards the sun through the canopy height in the survey texture.
// Broad penumbrae keep the silhouette stable when a tree is only pixels high.
float woodLight(vec3 p,float d,vec3 sun) {
    float w=smoothstep(32000.,82000.,d)*day_weight()*(1.-grey());
    vec2 g=p.xz-vec2(0.,524288.);
    w*=smoothstep(0.,10500.,min(min(g.x,g.y),524288.-max(g.x,g.y)));
    if (w<=.001) return 1.;
    float shade=0.;
    for (int k=0;k<3;++k) {
        float t=1250.+float(k*k)*1270.;
        vec2 uv=((g+sun.xz*t).yx+256.)/524800.;
        float h=textureLod(heights,vec3(uv,1.),0.).r;
        float delta=h-p.y-sun.y*t;
        shade=max(shade,smoothstep(-260.,680.+t*.14,delta));
    }
    return 1.-w*shade*(.34+.49*F.leaf.x);
}
vec3 lit(vec3 albedo,vec3 p,vec3 n,float ao,float trans,float gloss) {
    float d=max(1.,length(rel));
    albedo=mix(albedo,vec3(dot(albedo,vec3(.25,.60,.15)))*vec3(.80,.94,1.22),F.hour.x*.72);            // by night the eye sees no green
    vec3 v=-rel/d;
    vec3 sun=F.sun.xyz;
    float dw=day_weight()*(1.-grey());
    vec3 sky=mix(mix(vec3(.33,.40,.50),vec3(.38,.47,.61),dw),vec3(.021,.028,.050),F.hour.x);
    sky=mix(sky,vec3(.30,.32,.35)*(1.-F.hour.x)+vec3(.058,.047,.040)*F.hour.x,grey());
    vec3 warm=mix(vec3(1.34,1.20,.98),vec3(1.5,.72,.32),F.hour.y*(1.-.8*grey()));
    float face=max(dot(n.xz,sun.xz),0.);
    sky=mix(sky,F.fill.rgb+F.side.rgb*face*face*1.6,F.disc.w);
    sky=mix(sky,F.fog.rgb*.82,F.bank.z*sunk(p));
    warm=mix(warm,F.disc.rgb*1.32,F.disc.w)*max(1.,F.field.y);
    float direct=F.sun.w*(1.-.85*grey());
    if (direct>.001) direct*=sunlight_(rel,n)*fog_sun(p)*(.06+.94*rk_cloud_shade(vec3(p.x,p.y+2560.,p.z)/434.));
#if defined(GROUND) || defined(CARD)
    float canopy=direct>.001?woodLight(p,d,sun):1.;
    direct*=canopy;
    sky*=mix(vec3(.58,.70,.90),vec3(1.),canopy);
#endif
    float sunlit=max(0.,dot(n,sun));
    float through=trans*(.24+.84*pow(max(0.,-dot(v,sun)),3.));
    // The sun on the ground around lights the shade from below and from the sides, a little green.
    sky*=rk_cloud_sky();
    vec3 thrown=warm*F.sun.w*(1.-.85*grey())*max(0.,sun.y)*vec3(.105,.112,.070)*(.75-.45*n.y)*(1.+1.4*trans);
    vec3 c=albedo*((sky*(.68+.39*n.y)+thrown)*ao+warm*direct*(sunlit+through)*mix(.49,1.,ao));
    if (gloss>.01) {
        vec3 r=reflect(-v,n);
        float fr=pow(clamp(1.-dot(n,v),0.,1.),4.);
        c=mix(c,heavens(r),gloss*(.09+.56*fr));
        c+=gloss*warm*direct*pow(max(0.,dot(r,sun)),60.);
    }
    if (F.field.w>0.) c=develop(c*F.field.w);
    float way=opticalDepth(d);
    if (d>34000. && p.x>0. && p.x<524288. && p.z>0.) c=day_haze(c,rel,d,way);
    return high_air(c,1.-(1.-air_left(way,F.thin))*F.mist.a);
}
// Every tree turns in its own week and to its own colour, or an autumn wood is one orange carpet: lemon birch and ash, golden maple, copper beech,
// a red cherry here and there, oaks that stay olive to the end.
// (as in the plants' own program) Where a flower grows and where it does not: slow patches, the same for the plants near by and for the colour of the ground far off.
float knot(ivec2 i) { uint h=uint(i.x)*374761393u+uint(i.y)*668265263u; h=(h^(h>>13))*1274126177u; return float((h^(h>>16))&0xffffu)/65535.; }
float drifts(vec2 metres,float size) {
    vec2 q=metres/size; ivec2 i=ivec2(floor(q)); q-=vec2(i); q=q*q*(3.-2.*q);
    return mix(mix(knot(i),knot(i+ivec2(1,0)),q.x),mix(knot(i+ivec2(0,1)),knot(i+ivec2(1,1)),q.x),q.y);
}
float within(float a,float b,float ease,float day) { return smoothstep(a-ease,a+ease,day)*(1.-smoothstep(b-ease,b+ease,day)); }
float turning(float seed) { return clamp((F.year.w-264.-30.*fract(seed*29.3))/15.,0.,1.); }
vec3 seasonal(vec3 c,float seed) {
    float t=fract(seed*13.7);
    vec3 gold=t<.22 ? vec3(.54,.40,.050) : t<.48 ? vec3(.53,.262,.032) : t<.76 ? vec3(.36,.132,.030) : t<.82 ? vec3(.33,.070,.028) : vec3(.27,.205,.036);
    vec3 green=c*mix(vec3(1.),F.leaf.yzw,1.-smoothstep(262.,284.,F.year.w));
    return mix(green,gold,turning(seed));
}
// Turf over the year, against its picture: bright in May, bleached after a dry summer, tawny in winter.
vec3 turf_year(float day) {
    vec3 c=mix(vec3(1.),vec3(.86,1.20,.70),within(118.,176.,18.,day)); c=mix(c,vec3(1.26,1.10,.92),within(212.,262.,16.,day));
    return mix(c,vec3(1.42,1.12,.96),max(smoothstep(312.,350.,day),1.-smoothstep(50.,104.,day))*.8);
}
vec3 surface(vec2 uv,float layer) { return texture(colour,vec3(uv,layer)).rgb; }
#ifdef GROUND
struct Cover { vec3 c; float h; vec2 s; };
// A tile twice, turned and shifted, one giving way to the other in slow patches: the eye finds no pattern.
Cover cover(int id,vec2 uv,vec2 dx,vec2 dy,float turn) {
    const mat2 r=mat2(.82,-.57,.57,.82);
    vec4 a=textureGrad(tiles,vec3(uv,id),dx,dy),b=textureGrad(tiles,vec3(r*uv*.87+.37,id),r*dx*.87,r*dy*.87);
    vec2 s=textureGrad(slopes,vec3(uv,id),dx,dy).xy*2.-1.,t=(textureGrad(slopes,vec3(r*uv*.87+.37,id),r*dx*.87,r*dy*.87).xy*2.-1.)*r;
    float k=clamp((turn+(b.a-a.a)*.35-.5)*5.+.5,0.,1.);
    return Cover(mix(a.rgb,b.rgb,k),mix(a.a,b.a,k),mix(s,t,k));
}
// A crag: the stone at arm's length, and the ribs, joints and grown ledges of the whole face, which are all one sees from the next hill.
// Its joints stand and its beds lie: the second picture is the first in a mirror, never turned, or the wall becomes a hide.
Cover upright(int id,vec2 uv,vec2 dx,vec2 dy,float turn) {
    const vec2 m=vec2(-.79,.79);
    vec4 a=textureGrad(tiles,vec3(uv,id),dx,dy),b=textureGrad(tiles,vec3(uv*m+vec2(.37,.61),id),dx*m,dy*m);
    vec2 s=textureGrad(slopes,vec3(uv,id),dx,dy).xy*2.-1.,t=(textureGrad(slopes,vec3(uv*m+vec2(.37,.61),id),dx*m,dy*m).xy*2.-1.)*vec2(-1.,1.);
    float k=clamp((turn+(b.a-a.a)*.45-.5)*9.+.5,0.,1.);
    return Cover(mix(a.rgb,b.rgb,k),mix(a.a,b.a,k),mix(s,t,k));
}
Cover crag(vec2 q,vec2 dx,vec2 dy,float turn) {
    Cover s=upright(2,q/3.7,dx/3.7,dy/3.7,turn),l=upright(7,q/19.+.31,dx/19.,dy/19.,1.-turn);
    float far=smoothstep(.005,.021,max(length(dx),length(dy)));
    s.c*=.55+.90*l.h;
    s.c=mix(s.c,s.c*l.c*7.,.45);
    s.c=mix(s.c,l.c*1.12,far);
    s.h=mix(.5*s.h+.5*l.h,l.h,far);
    s.s=s.s*(1.-far)+l.s*1.1;
    return s;
}
#endif
)GLSL"
R"GLSL(
void main() {
    vec3 p=F.cam.xyz+rel;
    vec3 world=p/434.;
    float d=length(rel)/434.;
    float snow=F.wet.z;
    vec3 n=normalize(normal+vec3(0.,.00001,0.));
    float through=0.,ao=1.,gloss=0.;
    vec3 c;
#ifdef GROUND
    vec4 f=texture(fieldMap,vec3(paint.xy,0));
    vec4 w=texture(fieldMap,vec3(paint.xy,1));
    vec4 b=texture(fieldMap,vec3(paint.xy,2));
    // From afar the ground is laid out in long strides, and between them it would come up through road and terrace: there it is not drawn.
    if (b.w>.9 && d>70.) discard;
    vec4 bank=texture(fieldMap,vec3(paint.xy,3));
    vec2 tilt=f.xy*2.-1.;
    n=normalize(vec3(tilt.x,sqrt(max(.01,1.-dot(tilt,tilt))),tilt.y));
    ao=f.z;
    vec2 uv=world.xz;
    vec2 dx=dFdx(rel.xz)/434.,dy=dFdy(rel.xz)/434.;
    vec3 ex=dFdx(rel)/434.,ey=dFdy(rel)/434.;
    vec3 grass=surface(p.xz/1638.4,layers[0].x);
    vec4 grain0=texture(grain,vec3(p.xz/1638.4,layers[0].x));
    float weather=F.art.z>0.?texture(dirt,vec3(mat2(.8,-.6,.6,.8)*uv*.068,1.)).g:.5;
    float slow=grainNoise(uv*.11),wide=grainNoise(uv*.031+9.),huge=grainNoise(uv*.0087+3.);
    float mixin=clamp((p.z-524288.)/4800.,0.,1.);
    float aut=smoothstep(240.,296.,F.year.w),bloom=smoothstep(208.,226.,F.year.w)*(1.-smoothstep(252.,276.,F.year.w));
    // Rock only where nothing can hold, its edge ragged: turf and heather creep up every ledge.
    float cliff=(1.-smoothstep(.53,.66,n.y+.11*(slow-.5)+.09*(wide-.5)))*mixin;
    float bare=max(w.w,cliff);
    w=vec4(w.xyz,0.)*(1.-cliff); b*=1.-cliff;
    // Turf in the sun of a south slope and on the crests is paler, in the hollows deeper.
    vec3 total=vec3(0.); vec2 slope2=vec2(0.); vec3 lean=vec3(0.); float sum=1e-4,high=0.;
    #define LAY(W,ID,SIZE,TINT,ROUGH) if ((W)>.012) { Cover q=cover(ID,uv/SIZE,dx/SIZE,dy/SIZE,slow); \
        float k=(W)*(.12+q.h)*((W)*(.12+q.h)); total+=q.c*(TINT)*k; slope2+=q.s*(ROUGH)*k; high+=q.h*k; sum+=k; }
    vec3 dry=mix(vec3(.58,.73,.95),vec3(.82,.79,1.10),clamp(wide*.9+huge*.5-.35,0.,1.))*turf_year(F.year.w);
    LAY(w.x,0,2.1,dry*(.86+.3*slow),.55)
    LAY(b.y,0,2.6,vec3(.98,.84,1.45)*(.86+.3*slow)*mix(vec3(1.),vec3(1.25,1.05,.8),aut),.6)
    LAY(w.y,4,2.3,mix(vec3(.36,.74,.46),vec3(1.32,.70,.36),max(aut,1.-smoothstep(118.,146.,F.year.w)))*(.85+.3*slow),.7)
    LAY(w.z,1,2.4,mix(vec3(.80,.92,1.05),vec3(1.62,.80,3.1),bloom*(.35+.65*wide))*(.82+.36*slow),.9)
    // Scree is no gravel path: here hand-sized chips, there stones one sits on, in lanes, the big ones paler.
    float coarse=b.x*smoothstep(.40,.60,.62*wide+.38*slow); vec3 stone=vec3(1.02,.99,.95)*(.78+.42*grainNoise(uv*.21+17.));
    LAY(b.x-coarse,3,2.6,stone,1.)
    LAY(coarse,3,8.3,stone*1.12,1.5)
    LAY(b.z,4,2.2,vec3(.60,.68,.72),.7)
    LAY(b.w,5,2.4,vec3(.72,.70,.68),.7)
    if (bare>.012) {
        vec3 axis=pow(abs(n),vec3(4.)); axis.y*=.35; axis/=max(.001,axis.x+axis.y+axis.z);
        Cover r=Cover(vec3(0.),0.,vec2(0.)); vec3 t=vec3(0.);
        if (axis.x>.04) { Cover q=crag(world.zy,ex.zy,ey.zy,slow); r.c+=q.c*axis.x; r.h+=q.h*axis.x; t+=vec3(0.,q.s.y,q.s.x)*axis.x; }
        if (axis.z>.04) { Cover q=crag(world.xy,ex.xy,ey.xy,slow); r.c+=q.c*axis.z; r.h+=q.h*axis.z; t+=vec3(q.s.x,q.s.y,0.)*axis.z; }
        if (axis.y>.04) { Cover q=crag(world.xz,ex.xz,ey.xz,slow); r.c+=q.c*axis.y; r.h+=q.h*axis.y; t+=vec3(q.s.x,0.,q.s.y)*axis.y; }
        float k=bare*(.12+r.h)*bare*(.12+r.h)*(cliff>.5?2.6:1.);
        total+=r.c*vec3(1.30,1.28,1.30)*(.8+.4*wide)*k; lean+=t*1.15*k; high+=r.h*k; sum+=k;
    }
    c=total/sum; high/=sum; slope2/=sum; lean/=sum;
    c*=.86+.28*weather;
    // The flowers, where their plants are too small to be drawn: a haze of their colour over the ground.
    {
        float day=F.year.w,patch_=drifts(uv,23.),fine_=drifts(uv+300.,6.5),far_=.45+.55*smoothstep(18.,40.,d); vec3 bloom_=vec3(0.); float k=0.;
        float wood_=clamp(b.z,0.,1.),turf_=clamp(w.x,0.,1.);
        float bell=wood_*smoothstep(.20,.34,patch_)*within(110.,144.,5.,day); bloom_=vec3(.105,.105,.240); k=bell*.66;
        float cup=turf_*smoothstep(.34,.52,patch_)*within(130.,174.,6.,day); bloom_=mix(bloom_,vec3(.330,.260,.022),step(k,cup*.42)); k=max(k,cup*.42);
        float moon=turf_*(1.-smoothstep(.26,.36,patch_))*within(154.,208.,6.,day); bloom_=mix(bloom_,mix(vec3(.42,.045,.022),vec3(.40,.40,.33),step(.5,fine_)),step(k,moon*.34)); k=max(k,moon*.34);
        float lent=turf_*smoothstep(.58,.70,patch_)*smoothstep(.30,.45,fine_)*within(74.,102.,4.,day); bloom_=mix(bloom_,vec3(.42,.34,.030),step(k,lent*.45)); k=max(k,lent*.45);
        float star=wood_*smoothstep(.48,.62,patch_)*within(76.,106.,4.,day); bloom_=mix(bloom_,vec3(.36,.38,.33),step(k,star*.40)); k=max(k,star*.40);
        c=mix(c,bloom_*(.6+.8*high),k*far_*(.55+.9*fine_));
    }
    c=mix(grass,c,mixin);
    // Boots have worn the turf through: pale earth and small stones, ragged at the edges, trampled grass on both sides.
    float fleck=high,edge=(bank.b-.5)*4.;
    if (abs(bank.y-.5)<.42) edge=max((abs(bank.y-.5)*8.-1.)*.55,edge-1.1);
    float nibble=grainNoise(uv*.55+31.),nib=grainNoise(uv*1.9+7.);
    edge+=.16+(fleck-.5)*.34+(slow-.5)*.42+(nibble-.5)*.62+(nib-.5)*.30;
    // Where two go side by side the turf holds on between them.
    if (edge<-1.05) edge=max(edge,(.036-abs(bank.y-.5))*14.+(nibble-.84)*2.2+(fleck-.5)*.5);
    float trod=(1.-smoothstep(-.16,.17,edge))*mixin;
    c*=mix(vec3(1.),vec3(1.13,1.01,.80),(1.-smoothstep(.1,1.2,edge))*mixin);
    if (trod>.01) {
        Cover q=cover(5,uv/2.,dx/2.,dy/2.,slow);
        float k=clamp(trod*1.5-.5*(1.-q.h)*(1.-trod),0.,1.)*(1.-.45*bank.a);
        c=mix(c,q.c*vec3(.72,.70,.64)*(.80+.34*weather)*(.88+.24*nibble),k); slope2=mix(slope2,q.s*.8,k); high=mix(high,q.h,k);
    }
    float close=1.-smoothstep(30.,160.,d); vec3 plain=n;
    n=normalize(n+(vec3(slope2.x,0.,slope2.y)*n.y+lean)*mix(.9,1.9,close)*mixin+vec3(grain0.x-.5,0.,grain0.y-.5)*.55*n.y*(1.-mixin));
    ao*=mix(1.,.62+.42*high,mixin);
    fleck=high;
    float damp=max(F.wet.y,bank.x);
    float pool=smoothstep(.55,.8,weather+.21*fleck)*smoothstep(.91,.998,n.y)*F.wet.y*max(b.w,trod*.8);
    c*=1.-.34*damp;
    gloss=.19*damp+pool*.8;
    // Snow lies where the wind lets it: heather and bracken stand out of it, the brows are blown thin in long streaks, on the paths it is trodden grey.
    float blown=grainNoise(vec2(dot(uv,vec2(.83,.55))*.045,dot(uv,vec2(-.55,.83))*.33)+5.);
    snow=clamp(snow*(1.9+.003*world.y)-.68*weather-.38*fleck-(.62*w.z+.50*w.y+.26*b.y+.20*w.x)*(.35+.9*slow)-.75*smoothstep(.58,.86,blown)*smoothstep(150.,225.,world.y)-.35*bare,0.,1.)*smoothstep(.35,.8,n.y);
    snow*=1.-.55*trod;
    // It fills what lies under it: soft, a little uneven from the wind, and in the sun it glitters.
    n=normalize(mix(n,plain+vec3(grainNoise(uv*1.3)-.5,0.,grainNoise(uv*1.3+40.)-.5)*.16,snow*.80));
    if (snow>.5 && d<34.) {
        vec2 q=floor(uv*70.); float spark=fract(sin(dot(q,vec2(12.9898,78.233))+floor(dot(normalize(rel),vec3(37.,23.,41.)))*1.7)*43758.547);
        snow+=step(.9972,spark)*3.2*(1.-smoothstep(12.,34.,d));
    }
    if (F.body_at.w>0.) ao*=.52+.48*smoothstep(35.,248.,length(rel.xz-F.body_at.xz));
#elif defined(GRASS)
    if (tree.x>-.5) {
        vec4 sprig=texture(sprigs,vec3(paint.xy,tree.x));
        if (sprig.a<mix(1.01,.5/(1.+.12*textureQueryLod(sprigs,paint.xy).x),tree.w)) discard;
        c=sprig.rgb*(.80+.45*tree.y);
        float old=dot(c,vec3(.25,.65,.1));
        if (tree.x>14.5) c=mix(vec3(dot(sprig.rgb,vec3(.25,.60,.15))),sprig.rgb,tree.x<15.5?.80:.92)*(.80+.34*tree.y);
        else if (abs(tree.x-1.)<.5) c=mix(vec3(dot(c,vec3(.25,.60,.15))),c,.84)*vec3(.84,.78,.92);
        else if (abs(tree.x-2.)<.5) c=mix(c,old*vec3(2.6,1.05,.36),smoothstep(236.,284.,F.year.w));
        if (tree.x>13.5 && tree.x<14.5) c*=turf_year(F.year.w);
        if (tree.x>13.5 && tree.x<14.5) c*=mix(vec3(1.),mix(vec3(1.),vec3(1.45,1.12,1.25),tree.y),smoothstep(.35,.9,tree.y));
        else if (tree.x>5.5 && tree.x<13.5) c=mix(c,old*vec3(1.5,1.1,.6),smoothstep(262.,310.,F.year.w));
    }
    through=.35;
    ao=tree.z*(.60+.40*paint.y);
    snow*=paint.y;
#elif defined(FOAM)
    float run=paint.z+F.cam.w*(.78+paint.x);
    float foam=surface(vec2(paint.y*.75,run*.56),layers[0].z).g;
    float lace=sin(run*5.+foam*18.+paint.y*4.);
    if (foam+.16*lace+.18*abs(paint.y)<.53-.4*paint.x) discard;
    c=mix(vec3(.065,.153,.168),vec3(.66,.72,.69),smoothstep(.13,.43,foam+.18*lace));
    gloss=.68;
    snow=0.;
#else
    bool twig=false;
    // Hold a tree's transition threshold in the world, not one noisy
    // decision per screen pixel. The detailed mesh and card share a seed.
    float keep=fract(tree.y*71.317+.31)*.998+.001;
    bool pine=tree.x==1.;
    float leaf=1.;
    float shade=1.;
    vec3 own=vec3(-1.);
#ifdef CARD
    vec4 pic=texture(leaves,paint.xyz);
    if (keep>tree.z) discard;
    if (pic.a<.34) discard;
    vec2 slope=pic.xy*2.-1.;
    n=normalize(vec3(normal.z,0.,-normal.x)*slope.x+vec3(0,slope.y,0)+normal*sqrt(max(.01,1.-dot(slope,slope))));
    shade=pic.b*1.65;
    leaf=step(.13,pic.b);
    // A crown is a cluster of shoots. Keep this detail attached to the
    // painted branches rather than to the screen as the camera moves.
    float tuft=grainNoise(paint.xy*14.+tree.y*83.);
    float flecks=grainNoise(paint.xy*39.+tree.y*167.);
    float detail=1.-smoothstep(370.,1140.,d);
    float lowSun=1.-smoothstep(.045,.30,F.sun.y);
    float lobe=(tuft-.5)*.88+(flecks-.5)*.62*detail*(1.-.76*lowSun);
    n=normalize(n+vec3(normal.z*(tuft-.5),lobe,-normal.x*(tuft-.5))*.94);
    shade*=clamp(.93+lobe*.98+(shade-.8)*.72,.38+.24*lowSun,1.65);
#else
    if (keep<=tree.z) discard;
    leaf=paint.z;
    if (leaf>.5) {
        // Two boughs of a kind: an oak has both, a bush is hazel or thorn.
        float pick=fract(tree.y*7.31)>.5?1.:0.;
        vec4 spr=texture(sprigs,vec3(paint.xy,tree.x<.5?8.+pick:tree.x<1.5?11.+pick:10.+3.*pick));
        // A bough seen along its edge is a line: there it goes, and the others round it stand for it.
        vec3 pane=normalize(cross(dFdx(rel),dFdy(rel)));
        float facing=abs(dot(pane,rel))/max(1.,length(rel));
        // Behind the leaves, and alone in winter, the fine twigs the bough is made of.
        float cut_=mix(1.01,.48,smoothstep(.06,.24,facing+.06*(keep-.5)));
        bool wood_=!pine && texture(sprigs,vec3(paint.xy,31.+pick)).a>cut_*.8;
        if (spr.a<cut_ || (!pine && sqrt(clamp(dot(spr.rgb,vec3(.2126,.7152,.0722))*5.,0.,1.))>leafy(tree.y)*1.6+.1)) { if (!wood_) discard; twig=true; }
        own=mix(vec3(dot(spr.rgb,vec3(.25,.65,.10))),spr.rgb,.86)*mix(.62,1.14,smoothstep(1.05,1.95,leaf));
        shade=sqrt(clamp(dot(spr.rgb,vec3(.2126,.7152,.0722))*5.,0.,1.));
    }
#endif
    if (leaf<.5) {
#ifdef CARD
        c=vec3(.106,.071,.046);
#else
        vec2 bark=paint.xy*(paint.w/614.);
        c=surface(bark,layers[1].x);
        n=normalize(n+vec3(texture(grain,vec3(bark,layers[1].x)).xy-.5,0.)*.48);
#endif
        ao=.8;
    } else {
        c=mix(vec3(.050,.092,.021),vec3(.090,.128,.032),tree.y);
        if (pine) c=mix(vec3(.026,.050,.027),vec3(.050,.076,.036),tree.y);
        else {
            c=seasonal(c,tree.y);
#ifdef CARD
            if (shade>leafy(tree.y)*1.6+.1) { if (fract(shade*5.3+tree.y)>.46) discard; twig=true; }
#endif
        }
        if (own.r>=0.) {
            // The bough's own green, a little of the tree's own; in its autumn the colour of the season with the bough's light and dark.
            vec3 fresh=own*mix(vec3(.88,.92,.86),vec3(1.22,1.13,1.),tree.y);
            float turned=pine?0.:turning(tree.y);
            c=mix(fresh*(pine?vec3(1.):mix(vec3(1.),F.leaf.yzw,1.-smoothstep(262.,284.,F.year.w))),c*shade*1.1,turned);
        } else c*=shade;
        // A wood is the darkest thing in the country: darker than any field beside it. In winter it is a brown and plum-coloured smoke of twigs.
        c*=vec3(.66,.67,.70);
#ifdef CARD
        float light=day_weight()*(1.-grey())*smoothstep(46.,95.,d);
        float species=fract(tree.y*17.36);
        vec3 dye=mix(vec3(.59,.86,1.30),vec3(1.46,1.24,.88),species);
        c*=mix(vec3(1.),dye,light*(1.-turning(tree.y)));
        float top=smoothstep(.27,.88,paint.y);
        c*=mix(vec3(1.),mix(vec3(.46,.56,.72),vec3(1.19,1.13,1.),top),light);
#endif
        if (twig) c=mix(vec3(.082,.060,.050),vec3(.070,.054,.056),fract(tree.y*5.1))*(.75+.5*shade);
        through=.42;
        ao=.80+.20*n.y;
    }
    // On a bough the snow lies on top of the sprays that reach out; between them the needles stay dark.
    snow*=smoothstep(-.24,.66,n.y)*(leaf>.5?(twig?.42:smoothstep(.42,1.02,shade)*.80):1.);
#endif
    c=mix(c,vec3(.66,.69,.74)*max(1.,snow),clamp(snow,0.,1.));
    vec3 colour=lit(c,p,n,ao,through,gloss);
#ifdef CARD
    // Warm sky fill on the shaded half of a crown at grazing incidence.
    colour+=max(vec3(0.),F.fill.rgb*.15-colour)*(.7*lowSun*leaf*day_weight());
#endif
    frag=vec4(colour,1.);
}
#endif
)GLSL";
