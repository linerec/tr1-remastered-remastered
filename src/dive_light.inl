// After opaque paint, before the harness light. Source 1 transmits the
// original, full resolution picture. Source 0 is light scattered back.
const char* const dive_fs=R"GLSL(#version 450 core
layout(binding=82) uniform sampler2D depth;
layout(location=3) uniform vec4 lens;
layout(location=4) uniform vec4 eye;
layout(location=5) uniform vec4 sea;
layout(location=6) uniform vec4 body[30];
layout(location=36) uniform vec4 lamp;
layout(location=37) uniform vec4 beam;
in vec3 ray;
layout(location=0,index=0) out vec4 haze;
layout(location=0,index=1) out vec4 through;
const vec3 normal=vec3(0.,-.12186934,.99254615);
float flecks(vec3 p,float t) {
    p+=vec3(.32*sin(.86*t+.34*p.y),.09*t,.18*cos(.7*t));
    vec3 a=floor(p),b=fract(p);
    vec3 q=fract(a*vec3(.1031,.103,.0973));
    q+=dot(q,q.yzx+33.33);
    vec3 f=fract((q.xxy+q.yxx)*q.zyx);
    vec3 v=b-(.12+.76*f);
    return exp(-1700.*dot(v,v));
}
float silver(vec3 p,vec3 dir) {
    vec3 r=reflect(dir,normal);
    float result=0.;
    // The fifteen live body capsules used by the town's sun shadows.
    for (int i=0;i<15;++i) {
        vec4 a=body[i*2]/434., b=body[i*2+1]/434.;
        vec3 u=b.xyz-a.xyz, w=p-a.xyz;
        float ur=dot(u,r), k=clamp((dot(w,u)-ur*dot(w,r))/max(.00001,dot(u,u)-ur*ur),0.,1.);
        vec3 q=a.xyz+k*u-p;
        float h=dot(q,r), radius=mix(a.w,b.w,k);
        if (h>0.) result=max(result,1.-smoothstep(radius*.68,radius+.024,length(q-h*r)));
    }
    return result;
}
void main() {
    float z=texelFetch(depth,ivec2(gl_FragCoord.xy-lens.xy),0).r*2.-1.;
    vec3 v=ray*(lens.w/(z-lens.z));
    v.y=-v.y;
    vec3 r=normalize(v), p=eye.xyz+v;
    float dist=min(36.,length(v)),day=1.-sea.y;
    float down=clamp(5.8-eye.y,0.,11.);
    float t=eye.w;
    float density=1.-exp(-dist*.063);
    vec3 trans=exp(-vec3(.174,.053,.059)*(down+.65*dist))*(.13+.87*day);
    vec3 light=vec3(.029,.118,.102)*(.09+.91*day)*density;
    // The close beam preserves local colours even when a low-quality
    // frame has to take the torch copy from this already filtered image.
    vec3 shaftRay=p-lamp.xyz;
    float reach=length(shaftRay);
    float warm=beam.w*smoothstep(.878,.997,dot(normalize(shaftRay),beam.xyz))*(1.-smoothstep(4.,10.,reach));
    trans=mix(trans,vec3(1.,.91,.77),warm*.83);
    float nearMirror=dot(p,normal)+4.87;
    if (sea.z>0. && abs(nearMirror)<.049 && p.x>6. && p.x<13. && p.y>-1.4 && p.y<4.) {
        float mask=silver(v,r)*sea.z;
        trans*=1.-.93*mask;
        light+=vec3(.035,.076,.066)*(1.-mask)*sea.z;
    }
    // Daylight pools from the torn dome. Motes are fixed in the current,
    // sampled along the viewing ray only up to the first solid surface.
    float shaft=0.,dust=0.;
    for (int i=0;i<12;++i) {
        float d=.65+float(i)*.99;
        if (d>=dist) break;
        vec3 a=eye.xyz+r*d;
        vec2 window=a.xz-vec2(-10.,5.)+a.y*vec2(.35,-.19);
        float stripe=.54+.26*sin(window.x*5.+.63*sin(.8*t+window.y))+.2*sin(window.y*8.+.4*t);
        shaft+=stripe*exp(-.105*dot(window,window))*day;
        vec3 q=a-lamp.xyz;
        float lit=beam.w*smoothstep(.925,.997,dot(normalize(q),beam.xyz));
        dust+=flecks(a*2.6,t)*(.19*day+.73*lit);
    }
    light+=vec3(.024,.067,.052)*shaft+vec3(.83,.96,.77)*dust;
    light+=vec3(.17,.114,.062)*pow(max(0.,dot(r,normalize(vec3(-53.,19.,11.)-eye.xyz))),44.)*density*sea.y;
    // Fine pitting on the damp plaster. Fixed to the room, never the screen.
    if (dist<17.) {
        float grain=fract(52.982*fract(dot(floor(p*83.),vec3(.06711,.005837,.0493))));
        float weed=.5+.5*sin(3.6*p.y+1.4*sin(4.*p.x)+.7*cos(2.6*p.z)+.47*grain);
        trans*=.94+.14*grain-.19*smoothstep(.86,1.,weed);
        light*=1.-.36*warm;
    }
    haze=vec4(sea.x*light,0.);
    through=vec4(mix(vec3(1.),trans,sea.x),1.);
}
)GLSL";
