const char* vertex=R"GLSL(
layout(location=0) uniform vec4 tideNow;
struct Corner { vec4 p,n,soil; };
layout(std430,binding=43) readonly buffer Bed { Corner corners[]; };
layout(location=0) out vec4 beachPos;
layout(location=1) out vec4 slope;
layout(location=2) out vec4 soil;
void main() {
    Corner a=corners[gl_VertexID];
    beachPos=vec4(a.p.xyz-F.cam.xyz,a.p.w);
    beachPos.y+=tideNow.z*434.*a.p.w+2.*(1.-smoothstep(9.,13.,a.n.w));    // (a hair over the town's sand where both lie)
    slope=a.n; soil=a.soil;
    gl_Position=clip_pos(beachPos.xyz);
}
)GLSL";

const char* lighting=R"GLSL(
layout(binding=73) uniform sampler3D indirectLight[6];
vec3 beachLight(vec3 rel,vec3 n,vec3 colour,float film,float gloss) {
    vec3 p=F.cam.xyz+rel;
    float d=max(1.,length(rel));
    vec3 eye=-rel/d, ray=reflect(-eye,n);
    vec3 sky=mix(vec3(.37,.44,.55),vec3(.022,.029,.05),F.hour.x);
    sky=mix(sky,mix(vec3(.32,.35,.39),vec3(.058,.047,.040),F.hour.x),grey());
    sky=mix(sky,F.fill.rgb+F.side.rgb*max(0.,dot(n.xz,F.sun.xz)),F.disc.w)*rk_cloud_sky();
    vec3 fill=sky*(.64+.36*n.y);
    for(int i=1;i>=0;--i) {
        float step_=F.probe[i].w;
        if(step_<=0.) continue;
        vec3 q=p+n*step_*.72, size=step_*vec3(96,24,96);
        vec3 v=abs((q-F.probe[i].xyz)/size);
        float w=1.-smoothstep(.37,.47,max(v.x,max(v.y,v.z)));
        if(w<=0.) continue;
        vec4 m=textureLod(indirectLight[3*i],q/size,0.);
        vec3 dir=textureLod(indirectLight[3*i+1],q/size,0.).xyz;
        fill=mix(fill,m.rgb/max(.01,m.a)*(.89+.31*dot(n,dir)),w*smoothstep(.05,.32,m.a));
    }
    float beam=F.sun.w*(1.-.85*grey())*sunAt(rel)*fog_sun(p)*(.06+.94*rk_cloud_shade((p+vec3(0,2560,0))/434.));
    vec3 sun=beam*mix(mix(vec3(1.34,1.2,.98),vec3(1.5,.72,.32),F.hour.y),F.disc.rgb*1.32,F.disc.w)*max(1.,F.field.y);
    vec3 lamps=lampsAt(p,n)+shot_light(p,n);
    vec3 c=colour*(fill+lamps+sun*max(0.,dot(n,F.sun.xyz)));
    if(gloss>.002) {
        vec3 rim=heavens(ray);
        if(film>.04) {
            vec4 cloud=rk_clouds_at(ray*vec3(1,-1,1),1.5);
            rim=rim*(1.-cloud.a)+cloud.rgb;
        }
        float fre=.027+.95*pow(clamp(1.-dot(n,eye),0.,1.),5.);
        c=mix(c,rim+lamps,gloss*fre);
        c+=sun*(.24+film*1.8)*gloss*pow(max(dot(ray,F.sun.xyz),0.),mix(43.,530.,film));
    }
    if(F.field.w>0.) {
        c*=F.field.w;
        vec3 low=.22*pow(max(c,0.)/.22,vec3(F.light[2].w));
        c=mix(mix(low,c,smoothstep(vec3(0.),vec3(.22),c)),1.-.468*exp(-2.137*(c-.532)),step(vec3(.532),c));
    }
    return mix(c,F.mist.rgb,(1.-air_left(air_way(d,2.*F.cam.y+rel.y+5120.,F.thin),F.thin))*F.mist.a);
}
)GLSL";

const char* fragment=R"GLSL(
layout(binding=79) uniform sampler2DArray sandArt;
layout(binding=105) uniform sampler2D prints;
layout(location=0) uniform vec4 tideNow;
layout(location=1) uniform vec4 ages[24];
layout(location=0) in vec4 beachPos;
layout(location=1) in vec4 slope;
layout(location=2) in vec4 soil;
float sandHash(vec2 v) {
    vec3 h=fract(v.xyx*vec3(.1031,.103,.0973));
    h+=dot(h,h.yzx+33.33);
    return fract((h.x+h.y)*h.z);
}
float mottled(vec2 p) {
    vec2 i=floor(p),f=fract(p); f=f*f*(3.-2.*f);
    return mix(mix(sandHash(i),sandHash(i+vec2(1,0)),f.x),
               mix(sandHash(i+vec2(0,1)),sandHash(i+1.),f.x),f.y);
}
vec4 tile(vec2 p,float layer,float blend) {
    mat2 m=mat2(.49,.63,-.63,.49);
    vec2 a=p*.5,b=m*a+.32;
    return mix(textureGrad(sandArt,vec3(fract(a),layer),dFdx(a),dFdy(a)),
               textureGrad(sandArt,vec3(fract(b),layer),dFdx(b),dFdy(b)),blend);
}
vec2 track(vec2 p) {
    vec2 hit=vec2(0.);
    for(int j=-1;j<=1;++j) for(int i=-1;i<=1;++i) {
        ivec2 c=ivec2(p/128.)+ivec2(i,j);
        vec4 a=texelFetch(prints,c&255,0);
        vec2 d=p-a.xy;
        if(dot(d,d)>40000.) continue;
        float yaw=a.z-(a.z>30. ? 40. : a.z>10. ? 20. : 0.);
        float co=cos(yaw),si=sin(yaw);
        vec2 q=vec2(dot(d,vec2(si,co)),dot(d,vec2(co,-si)));
        float age=F.cam.w-a.w;
        if(a.z>55.) {
            float wake=length((d-vec2(21.,3.))/vec2(42.,6.+.1*abs(d.x)));
            hit.y=max(hit.y,(1.-smoothstep(.3,1.,wake))*(1.-smoothstep(.1,.45,age)));
            continue;
        }
        float heel=length((q+vec2(37,0))/vec2(21,19)),toe=length((q-vec2(17,0))/vec2(44,24));
        float r=min(heel,toe);
        if(a.z>10.) r=length(q/vec2(22,17));
        if(a.z>30.) r=max(abs(q.x)/64.,abs(q.y)/27.)+.08*cos(q.x*.21+abs(q.y)*.32);
        hit.x=max(hit.x,(1.-smoothstep(.78,1.08,r))*(1.-smoothstep(24.,130.,age)));
    }
    return hit;
}
float age(int i){return ages[i/4][i%4];}
void main() {
    vec3 rel=beachPos.xyz,p=rel+F.cam.xyz;
    vec2 q=p.xz/434.;
    // No seam: over some metres the town's own sand goes over into this one, in tongues.
    float there=smoothstep(0.,.5,slope.w/9.-.5*(.66*mottled(q*vec2(.31,.17))+.24*mottled(q*1.9)+.10*mottled(q*vec2(17.,29.))));
    if (there<=0.) discard;
    float dist=length(rel)/434., h=(p.y+2560.)/434., above=h-tideNow.x*soil.w;
    if(tideNow.z>.5) {
        if(above<.004 || beachPos.w<.001) discard;
        vec3 n=normalize(vec3(.013*sin(q.x*12.+F.cam.w*.8),1.,.019*cos(q.y*19.-F.cam.w)));
        float rim=pow(1.-clamp(dot(normalize(-rel),n),0.,1.),4.);
        float opacity=smoothstep(.001,.018,beachPos.w)*(.29+.57*rim);
        result=vec4(beachLight(rel,n,vec3(.076,.16,.164),1.,1.),opacity);
        return;
    }
    float k=clamp((h/max(.5,soil.w)+2.1)/.03,0.,94.99);
    float hours=mix(age(int(k)),age(int(k)+1),fract(k));
    float patchy=mottled(q*.136), fleck=mottled(q*2.9), blend=smoothstep(.2,.8,mottled(q*.79));
    float run=1.-soil.x;
    float wet=max(F.wet.y,1.-smoothstep(.1,1.8+2.7*run,hours));
    float mud=smoothstep(93.,105.,p.z/1024.+patchy*3.);
    float grain=mottled(q*117.)-.5;
    float phase=78.54*(q.x+.093*q.y)+3.1*sin(1.61*q.y+.27*q.x)+2.*fleck+.72*sin(6.*q.y);
    float close_=1.-smoothstep(.48,2.95,fwidth(phase));
    float rib=close_*run*(1.-soil.y)*(1.-.61*mud);
    float pool=smoothstep(.001,.024,beachPos.w);
    vec2 marks=dist<13. ? track(p.xz) : vec2(0.);
    float print_=marks.x*(1.-smoothstep(0.,.04,-above));
    float film=max(print_*wet,smoothstep(.39,.97,wet)*rib*smoothstep(.48,.98,-cos(phase)));
    film=max(film,(1.-smoothstep(.012,.087,above))*.92);
    film*=smoothstep(-.045,.003,above);
    wet=max(wet,pool);
    wet=mix(1.-smoothstep(.17,.43,h-F.ebb.x*soil.w+.03*(fleck-.5)),wet,smoothstep(7.,24.,slope.w+4.*(patchy-.5)));    // (first as the town's sand reckons it: city_sand.inl)
    float base=tideNow.y;
    vec4 a=mix(tile(q,base+2.,blend),tile(q,base+3.,blend),wet);
    a=mix(a,tile(q.yx,base+4.,blend),.47*run*(1.-pool)*smoothstep(4.,17.,slope.w));
    a=mix(a,tile(q,base+7.,blend),max(.65*pool,soil.y));
    float weed=soil.y*smoothstep(.28,.69,fleck*.49+patchy*.51);
    a=mix(a,tile(q,base+6.,blend),weed);
    vec3 col=a.rgb*mix(vec3(.63,.68,.72),vec3(.395,.335,.262),wet);
    col*=mix(vec3(1.),vec3(.62,.69,.72),mud);
    col*=.86+.22*patchy+.11*fleck+.15*grain*close_+.12*soil.z;
    col*=1.-.23*marks.y-.52*print_;
    col*=1.+.16*rib*cos(phase);
    col*=1.-.24*pool;
    col=mix(col,col*vec3(.67,.64,.59),run*smoothstep(.28,.91,wet));
    film=max(film,.42*run*run*wet*smoothstep(.015,.09,above)*(1.-pool));
    vec3 n=normalize(slope.xyz+vec3(.19*rib*sin(phase)+grain*.057*close_,0,.09*(a.a-.5)));
    n=normalize(mix(n,vec3(.011*sin(phase*.51),1.,.006*cos(q.y*17.)),film));
    result=vec4(beachLight(rel,n,col,film,max(.18*wet,film)),there);
}
)GLSL";
