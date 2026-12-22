// Inserted into the colour/depth pass before edge smoothing. Positions are in
// Home world space (Y increases downwards). Work on visible road fragments
// only. Off-screen sources keep a rough specular lobe when a trace ends.
const char* const storm = R"GLSL(
uniform mat4 uHomeProj;
uniform vec4 uHomeLamp[12], uHomeInfo;
uniform vec4 uSnowAir; // x snow falling, y snow lying (0..1)
vec3 rk_eye() {return vec3(uHazeV[0].w,uHazeV[1].w,uHazeV[2].w);}
vec3 rk_project_view(vec3 p) {
    return vec3(dot(uHazeV[0].xyz,p),dot(uHazeV[1].xyz,p),dot(uHazeV[2].xyz,p));
}
float rk_random(vec2 p) {
    vec3 a=fract(p.xyx*vec3(.1031,.1030,.0973));
    a+=dot(a,a.yzx+33.33);
    return fract((a.x+a.y)*a.z);
}
float rk_paving(vec2 p){
    vec2 i=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(rk_random(i),rk_random(i+vec2(1,0)),f.x),
               mix(rk_random(i+vec2(0,1)),rk_random(i+1.),f.x),f.y);
}
// Signed distance to the closest roof edge, in blocks. Keep the exact
// mask for individual drops, but feather the full-screen veil at the edge.
float rk_roof_box(vec2 p, vec4 bounds) {
    vec2 d=max(bounds.xy-p,p-bounds.zw);
    return max(d.x,d.y);
}
float rk_roof_edge(vec3 p) {
    vec2 b=p.xz/1024.;
    float inn=rk_roof_box(b,vec4(-10.95,166.95,5.95,180.94));
    float porch=max(rk_roof_box(b,vec4(-7.7,165.65,-1.3,167.)),(40.-p.y)/1024.);
    float bridge=rk_roof_box(b,vec4(18.,352.,29.,357.));
    return max(min(min(inn,porch),bridge),max(-1120.-p.y,p.y-2850.)/1024.);
}
bool rk_shelter(vec3 p) {
    return rk_roof_edge(p)<0.;
}
bool rk_open(vec3 p) {
    if(rk_shelter(p))return false;
    ivec3 c=ivec3(floor((p-uAirO.xyz)/vec3(1024.,128.,1024.)+vec3(0.,.5,0.)));
    if(any(lessThan(c,ivec3(0))) || any(greaterThanEqual(c,ivec3(uAirN.xyz))))return uHazeI.x<.5;
    float a=texelFetch(uAir,c,0).r;
    return a>.8 || (a<.5 && uHazeI.x<.5);
}
bool rk_street(vec3 p) {
    if(abs(p.y-2552.)>31. || rk_shelter(p))return false;
    vec2 b=p.xz/1024.;
    if(b.y<67.)return false;
    if(b.y<80.)return abs(b.x-23.5)<3.5;
    if(b.y>=432.)return abs(length(b-vec2(38.5,432.))-15.)<3.22;
    if(b.y>308.)return abs(b.x-23.5)<4.51 || abs(b.x-53.5)<3.51;
    if(b.y>=248.)return abs(b.x-23.5)<6.51 || abs(b.x-53.5)<5.51 ||
                        (b.y<265. && b.x>=17. && b.x<58.);
    return (b.x>=12. && b.x<210.) || (b.x>=-15. && b.y>152. && b.y<182.);
}
// A short trace in view space. Refine the first crossing against the
// current depth buffer, rejecting large discontinuities behind a silhouette.
vec3 rk_road_trace(vec3 relative,vec3 ray,vec3 sky) {
    vec3 o=rk_project_view(relative), r=rk_project_view(ray);
    vec4 P=uHomeProj*vec4(o,1.), D=uHomeProj*vec4(r,0.);
    float a=0.,b=96.,stepSize=86.;
    for(int j=0;j<18;++j) {
        vec4 q=P+b*D;
        vec2 uv=q.xy/q.w*.5+.5;
        if(q.w<=0. || any(greaterThan(abs(uv-.5),vec2(.499)))) break;
        float z=textureLod(uDep,uv,0.).r;
        if(z>.00001 && q.z>q.w*(2.*z-1.)) {
            float behind=b, front=a;
            for(int k=0;k<4;++k) {
                float m=.5*(front+behind);
                vec4 h=P+D*m;
                vec2 t=h.xy/h.w*.5+.5;
                if(h.z>h.w*(textureLod(uDep,t,0.).r*2.-1.))behind=m;
                else front=m;
            }
            vec4 hit=P+D*behind;
            vec2 coord=hit.xy/hit.w*.5+.5;
            float dz=textureLod(uDep,coord,0.).r;
            vec4 vv=uIP*vec4(coord*2.-1.,dz*2.-1.,1.);
            float error=length(o+r*behind-vv.xyz/vv.w);
            if(error<55.+.085*stepSize && behind>64.) {
                float edge=max(abs(coord.x-.5),abs(coord.y-.5));
                float fade=(1.-smoothstep(.446,.499,edge))*(1.-smoothstep(9000.,18400.,behind));
                vec3 c=textureLod(uCol,coord,0.).rgb;
                return mix(sky,c,fade);
            }
        }
        a=b; stepSize*=1.247; b+=stepSize;
    }
    return sky;
}
// A ripple expands on a patch of paving, fading before reaching its edge.
float rk_ring(vec2 p,out vec2 slope) {
    vec2 cell=floor(p);
    float phase=rk_random(cell)*14.+uShowers.z*1.75;
    float h=rk_random(cell+floor(phase)), t=fract(phase);
    if(h<.29) {slope=vec2(0.);return 0.;}
    vec2 d=fract(p)-.5+.23*(vec2(h,fract(h*19.))-.5);
    float r=length(d);
    float s=(r-.365*t)*30.;
    float ring=exp2(-s*s)*(.95-.95*t);
    slope=d/max(.001,r)*ring*clamp(s*2.,-1.,1.);
    return ring;
}
// Integrate the lamp image over a broad, elongated rough-surface highlight.
// Height and direction of the incident light determine its centre.
float rk_glint(vec3 p,vec3 dir,vec3 bulb,float rough) {
    vec3 v=bulb-p;
    float reach=dot(v.xz,dir.xz);
    if(reach<0. || reach>9600. || v.y>0.)return 0.;
    float across=dot(v.xz,vec2(dir.z,-dir.x));
    float r=length(v);
    float e=dir.y-v.y/max(1.,r);
    float x=across/(68.+r*rough);
    return exp2(-1.55*x*x-13.*e*e)*(1.-smoothstep(3400.,10000.,r));
}
vec3 rk_wet_road(vec3 c,vec3 p,vec3 v,float dist) {
    float coverage=uShowers.y*(1.-.85*uSnowAir.y)*(1.-smoothstep(12500.,22200.,dist));
    if(coverage<=.001 || v.y<=.012)return c;
    // Off the roads: any open, level ground takes the rain too (yards, pavements, paths), with smaller pools.
    float level=1.;
    if(!rk_street(p)) {
        vec3 face=cross(dFdx(p),dFdy(p));
        level=smoothstep(.90,.985,abs(face.y)/max(1e-6,length(face)));
        if(level<=0. || dist>9000. || !rk_open(p-vec3(0.,96.,0.)))return c;
        level*=.82*(1.-smoothstep(6000.,9000.,dist));
    }
    // Preserve turf and tree beds along the kerb.
    if(c.g>1.27*c.r && c.g>1.13*c.b)return c;
    vec2 xz=p.xz/1024.;
    float broad=rk_paving(xz*1.27);
    float fine=rk_paving(xz*8.7);
    // Pools gather in the low places first and spread as the ground soaks; they shrink the same way as it dries.
    float puddle=smoothstep(.30,.69,broad*.77+.23*fine-.25*(1.-coverage)-.16*(1.-level))*smoothstep(.12,.5,uShowers.y);
    float grain=rk_paving(xz*53.);
    vec2 slope;
    float ring=rk_ring(xz*4.8,slope)*uShowers.x*(1.-smoothstep(1900.,5900.,dist));
    vec2 micro=vec2(grain,rk_paving(xz*39.+13.))-.5;
    vec2 n=micro*mix(.052,.009,puddle)+.022*slope*uShowers.x;
    vec3 reflected=reflect(v,normalize(vec3(n.x,-1.,n.y)));
    vec3 sky=mix(vec3(.35,.404,.48),vec3(.106,.162,.235),uHomeTime.x);
    vec3 mirror=rk_road_trace(p-rk_eye(),reflected,sky);
    float grazing=pow(1.-v.y,3.);
    vec3 shine=vec3(0.);
    for(int i=0; i<int(uHomeInfo.y);++i) {
        vec4 l=uHomeLamp[i];
        float glow=rk_glint(p,reflected,l.xyz,.097);
        shine+=vec3(1.,.62,.216)*glow*l.w*uHomeTime.z;
    }
    for(int i=0;i<int(uShowers.w);++i) {
        vec4 a=uHomeCar[2*i], b=uHomeCar[2*i+1], ext=uHomeCarExt[i];
        int mask=int(ext.x+.5);
        float hz=ext.z*step(.5,fract(uShowers.z*2.2));
        float drv=rk_driving();
        if(drv<=.001 && hz<=.001) continue;
        float signEnd=dot(rk_eye().xz-a.xz,b.xy)>0. ? 1.:-1.;
        vec3 colour=signEnd>0.?vec3(1.19,.94,.57)*ext.y:vec3(.93,.038,.011)*(1.+a.w);
        vec2 toEye=rk_eye().xz-a.xz;
        float angle=abs(dot(toEye,b.xy))/max(1.,length(toEye));
        float af=smoothstep(.08,.73,angle);
        int jlo=(ext.w>.5 ? -1 : 0), jhi=(ext.w>.5 ? 1 : 0);
        for(int j=jlo;j<=jhi;j+=2) {
            int bit=(signEnd>0. ? (j>0 ? 1 : 0) : (j>0 ? 3 : 2));
            bool on=((mask & (1 << bit)) != 0);
            if(!on && hz<=.001) continue;
            vec3 l=a.xyz;
            l.xz+=signEnd*b.w*b.xy+float(j)*vec2(b.y,-b.x)*b.z;
            float outward=signEnd*dot(p.xz-l.xz,b.xy);
            float gl=rk_glint(p,reflected,l,.066)*smoothstep(-105.,230.,outward)*af;
            if(on && drv>.001) shine+=colour*drv*gl;
            if(hz>.001) shine+=vec3(1.15,.58,.05)*hz*gl;
        }
    }
    float grainLight=mix(.46,.98,grain);
    float gloss=.23+.53*puddle+.18*grazing;
    vec3 wet=mix(c*.68,mirror,.71*gloss);
    // Retain the colour of lit panes on the water, even at grazing angles.
    wet+=max(mirror-.29,vec3(0.))*(.36+.56*puddle);
    wet+=shine/(1.+shine*.186)*grainLight*(.42+.51*puddle);
    wet+=ring*(.11+min(vec3(.35),shine*.26));
    return mix(c,wet,coverage*level);
}
// Thin planes fixed to the world, sampled only up to the first solid
// surface. The distribution is constant per cell as drops pass the camera.
float rk_drops(vec3 eye,vec3 dir,float dist) {
    bool east=abs(dir.x)>abs(dir.z);
    float travel=east?dir.x:dir.z;
    if(abs(travel)<.12)return 0.;
    float origin=east?eye.x:eye.z;
    float total=0.;
    for(int j=0;j<7;++j) {
        float plane=(floor(origin/726.)+.5+float(j)*sign(travel))*726.;
        float t=(plane-origin)/travel;
        if(t<45. || t>dist || t>6600.) continue;
        vec3 p=eye+t*dir;
        vec2 grid=vec2((east?p.z:p.x)-p.y*(east?.084:-.175),p.y);
        grid.x+=plane*.73;
        vec2 size=vec2(103.,668.);
        float seed=rk_random(vec2(floor(grid.x/size.x),plane));
        grid.y-=size.y*uShowers.z*(seed>.66?6.5:5.5);
        vec2 uv=grid/size;
        float f=rk_random(floor(uv));
        if(f>.73*uShowers.x)continue;
        vec2 d=fract(uv)-.5-.76*vec2(fract(f*73.11)-.5,fract(f*35.6)-.5);
        float width=max(1.37,t*uRes.y*.8);
        float alpha=1.-smoothstep(.0,width,abs(d.x)*size.x);
        if(alpha<=0.)continue;
        alpha*=1.-smoothstep(5.,43.+27.*seed,abs(d.y)*size.y);
        if(alpha>0. && rk_open(p))
            total+=alpha*(1.-smoothstep(2300.,6700.,t))*smoothstep(72.,560.,t);
    }
    return min(1.,total);
}
// Snow: soft flakes on planes fixed to the world, drifting down and sideways.
float rk_flakes(vec3 eye,vec3 dir,float dist) {
    bool east=abs(dir.x)>abs(dir.z);
    float travel=east?dir.x:dir.z;
    if(abs(travel)<.12)return 0.;
    float origin=east?eye.x:eye.z;
    float total=0.;
    for(int j=0;j<9;++j) {
        float plane=(floor(origin/420.)+.5+float(j)*sign(travel))*420.;
        float t=(plane-origin)/travel;
        if(t<60. || t>dist || t>4200.) continue;
        vec3 p=eye+t*dir;
        vec2 grid=vec2(east?p.z:p.x,p.y);
        grid.x+=plane*.37+46.*sin(uShowers.z*.9+plane*.01+p.y*.004);
        grid.y-=uShowers.z*(215.+70.*rk_random(vec2(plane,3.)));
        vec2 uv=grid/170.;
        float f=rk_random(floor(uv)+plane*.013);
        if(f>.6*uSnowAir.x)continue;
        vec2 d=fract(uv)-.5-.6*vec2(fract(f*73.11)-.5,fract(f*35.6)-.5);
        float r=length(d)*170.;
        float size=max(5.+7.*fract(f*11.3),t*uRes.y*1.3);
        float a=1.-smoothstep(size*.3,size,r);
        if(a>0. && rk_open(p))
            total+=a*(1.-smoothstep(2500.,4200.,t))*smoothstep(60.,320.,t);
    }
    return min(1.,total);
}
vec3 rk_traffic_halo(vec3 eye,vec3 dir,float dist) {
    vec3 glow=vec3(0.);
    float drv=rk_driving();
    for(int i=0;i<int(uShowers.w);++i) {
        vec4 a=uHomeCar[i*2], b=uHomeCar[i*2+1], ext=uHomeCarExt[i];
        int mask=int(ext.x+.5);
        float hz=ext.z*step(.5,fract(uShowers.z*2.2));
        if(drv<=.001 && hz<=.001) continue;
        vec3 rel=a.xyz-eye;
        float facing=dot(rel.xz,b.xy);
        float s=facing<0.?1.:-1.;
        float strength=smoothstep(.23,.84,abs(facing)/max(length(rel),1.));
        if(strength<=0. || length(rel)>dist+b.w+600.) continue;
        rel.xz+=s*b.w*b.xy;
        int jlo=(ext.w>.5 ? -1 : 0), jhi=(ext.w>.5 ? 1 : 0);
        for(int j=jlo;j<=jhi;j+=2) {
            int bit=(s>0. ? (j>0 ? 1 : 0) : (j>0 ? 3 : 2));
            bool on=((mask & (1 << bit)) != 0);
            if(!on && hz<=.001) continue;
            vec3 l=rel;
            l.xz+=float(j)*vec2(b.y,-b.x)*b.z;
            float t=dot(l,dir);
            if(t<=0. || t>dist+72.) continue;
            float size=length(l-t*dir);
            if(size>380.)continue;
            float halo=exp2(-.000061*size*size)*(.15+.095*uShowers.x);
            float core=1.-smoothstep(26.,53.+uRes.y*t*.46,size);
            if(on && drv>.001) {
                vec3 tint=s>0.?vec3(1.,.84,.58)*ext.y:vec3(1.,.028,.011)*(1.+a.w);
                glow+=strength*tint*(.83*core+halo)*drv;
            }
            if(hz>.001) {
                glow+=strength*vec3(1.15,.55,.04)*(.83*core+halo)*hz;
            }
        }
    }
    return glow;
}
vec3 rk_weather(vec3 c,float depth) {
    if(uShowers.x+uShowers.y+uShowers.w+uSnowAir.x<=0.)return c;
    vec3 eye=rk_eye();
    vec4 p=uIP*vec4(vUV*2.-1.,depth*2.-1.,1.);
    vec3 ray=rk_look(p.xyz);
    float dist=depth>=.9999999?150000.:length(p.xyz/p.w);
    vec3 world=eye+ray*dist;
    if(uShowers.y>0. && dist<22200.) c=rk_wet_road(c,world,ray,dist);
    if(uShowers.w>0.) c+=rk_traffic_halo(eye,ray,dist);
    if(uShowers.x<=0. && uSnowAir.x<=0.)return c;
    // Use the same continuous shelter factor as the world fog. A binary
    // test at the camera made the entire veil switch on a single air cell.
    // Keep individual particles and pools masked by their own world cells.
    float exposure=smoothstep(-.45,.55,rk_roof_edge(eye))*(1.-smoothstep(0.,1.,uHazeI.x));
    float visible=mix(smoothstep(950.,1650.,dist),1.,exposure);
    if(visible<=0.)return c;
    if(uShowers.x>0.) {
        vec3 veil=uAtm[0].x>.5 ? rk_enc(uAtm[10].rgb*.5) : mix(vec3(.42,.487,.56),vec3(.081,.138,.216),uHomeTime.x);
        float amount=smoothstep(1800.,32000.,dist)*uShowers.x;
        amount*=exposure;
        c=mix(c,veil,amount*(depth>=.9999999?.78:.57));
        float streak=rk_drops(eye,ray,dist)*visible;
        c+=streak*vec3(.288,.34,.42)*(.64+.4*uHomeTime.x);
    }
    if(uSnowAir.x>0.) {
        vec3 pale=uAtm[0].x>.5 ? rk_enc(uAtm[10].rgb*.62) : mix(vec3(.74,.78,.83),vec3(.115,.16,.235),uHomeTime.x);
        c=mix(c,pale,exposure*smoothstep(1500.,26000.,dist)*uSnowAir.x*(depth>=.9999999?.62:.46));
        c+=visible*rk_flakes(eye,ray,dist)*mix(vec3(.6,.63,.68),vec3(.2,.23,.3),uHomeTime.x);
    }
    return c;
}
)GLSL";
