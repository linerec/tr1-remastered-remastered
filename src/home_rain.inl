// Inserted into the colour/depth pass before edge smoothing. Positions are in
// Home world space (Y increases downwards). Work on visible road fragments
// only. Off-screen sources keep a rough specular lobe when a trace ends.
const char* const storm = R"GLSL(
uniform mat4 uHomeProj;
uniform vec4 uHomeLamp[12], uHomeInfo;
uniform vec4 uSnowAir; // x snow falling, y snow lying, z how full the pools are, w mist on the brook (0..1)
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
float rk_roof_edge(vec3 p) { return 9.; }   // (the flyover went with the old town: no roof stands in the open country)
bool rk_shelter(vec3 p) {
    return rk_roof_edge(p)<0.;
}
// The rooms of Kingsmere (city_rooms_gl.cpp, rooms_dry) lie in the open as far as the level knows. Four rows a room, see
// city_rooms.h; the walls' thickness goes with the inside.
uniform vec4 uDry[32], uDryN;
bool rk_dry(vec3 p) {
    for(int i=0;i<int(uDryN.x);++i) {
        vec4 o=uDry[4*i], lo=uDry[4*i+1], hi=uDry[4*i+2], cut=uDry[4*i+3];
        vec3 d=vec3(p.x-o.x,o.y-p.y,p.z-o.z)/434.;
        vec3 q=vec3(d.x*o.w+d.z*lo.w,d.y,d.x*lo.w-d.z*o.w);
        if(any(lessThan(q,lo.xyz-.12)) || any(greaterThan(q,hi.xyz+vec3(.12,.25,.08))))continue;
        if(cut.w>0. && dot(q.xz,cut.xy)>cut.z+.12)continue;
        if(hi.w>0. && (abs(q.x)+abs(q.z-.5*(lo.z+hi.z)))*.70711>hi.w+.12)continue;
        return true;
    }
    return false;
}
// Arcades, awnings, bridges, a station's hall: Kingsmere seen from above (city_gl.h, overhead).
uniform sampler2D uOver;
uniform vec4 uOverAt;
float rk_lid(vec3 p) {                     // 0 open sky .. 1 under it; between the map's points it goes over, or one sees its squares
    if(uOverAt.z<=0.)return 0.;
    vec2 uv=(p.xz-uOverAt.xy)*uOverAt.z+.5;
    if(any(greaterThan(abs(uv-.5),vec2(.49))))return 0.;
    vec2 q=uv*vec2(textureSize(uOver,0))-.5, f=fract(q);
    ivec2 i=ivec2(floor(q));
    vec4 h=(.5-vec4(texelFetch(uOver,i,0).r,texelFetch(uOver,i+ivec2(1,0),0).r,texelFetch(uOver,i+ivec2(0,1),0).r,texelFetch(uOver,i+1,0).r))*80000.;
    vec4 k=step(vec4(uOverAt.w-p.y+70.),h);
    return smoothstep(.15,.85,mix(mix(k.x,k.y,f.x),mix(k.z,k.w,f.x),f.y));
}
bool rk_under(vec3 p) { return rk_lid(p)>.5; }
bool rk_sky(vec3 p) {                       // no roof the level or a room knows
    if(rk_shelter(p) || rk_dry(p))return false;
    ivec3 c=ivec3(floor((p-uAirO.xyz)/vec3(1024.,128.,1024.)+vec3(0.,.5,0.)));
    if(any(lessThan(c,ivec3(0))) || any(greaterThanEqual(c,ivec3(uAirN.xyz))))return uHazeI.x<.5;
    float a=texelFetch(uAir,c,0).r;
    return a>.8 || (a<.5 && uHazeI.x<.5);
}
bool rk_open(vec3 p) { return rk_sky(p) && !rk_under(p); }
// The A37 from the manor's gate to Kingsmere, every 4 blocks north from z 76: its middle x, its height y, half its width
// across x, and how much its right side rises in a bend, block for block (laras_home/shire/plan.py). It never turns back south, so z finds the place on it.
const vec4 rk_a37[104]=vec4[104](
    vec4(89.5,1792.,2.05,-0.000),vec4(89.5,1792.,2.05,-0.000),vec4(89.5,1780.,2.05,-0.000),vec4(89.7,1762.,2.05,0.000),vec4(90.1,1750.,2.06,0.000),vec4(90.6,1749.,2.07,0.000),
    vec4(91.2,1764.,2.08,0.000),vec4(91.9,1795.,2.07,0.009),vec4(92.4,1839.,2.06,0.035),vec4(92.7,1894.,2.05,0.049),vec4(92.7,1955.,2.05,0.057),vec4(92.3,2019.,2.07,0.057),
    vec4(91.6,2082.,2.10,0.046),vec4(90.5,2139.,2.14,0.026),vec4(89.3,2185.,2.15,0.006),vec4(88.1,2218.,2.14,-0.007),vec4(87.0,2236.,2.12,-0.011),vec4(86.0,2240.,2.11,-0.001),
    vec4(85.0,2234.,2.10,0.000),vec4(84.1,2221.,2.11,0.000),vec4(83.1,2203.,2.12,0.015),vec4(82.0,2175.,2.15,0.037),vec4(80.6,2135.,2.20,0.045),vec4(78.9,2082.,2.27,0.049),
    vec4(76.8,2017.,2.37,0.050),vec4(74.2,1938.,2.50,0.048),vec4(71.2,1838.,2.67,0.043),vec4(67.6,1717.,2.85,0.031),vec4(63.5,1570.,2.99,0.015),vec4(59.2,1399.,3.03,0.000),
    vec4(54.8,1209.,2.98,-0.012),vec4(50.8,1010.,2.88,-0.020),vec4(47.0,815.,2.76,-0.026),vec4(43.5,641.,2.64,-0.032),vec4(40.5,507.,2.52,-0.037),vec4(37.9,416.,2.41,-0.041),
    vec4(35.5,368.,2.32,-0.045),vec4(33.6,361.,2.24,-0.048),vec4(32.0,381.,2.18,-0.051),vec4(30.7,418.,2.12,-0.053),vec4(29.8,461.,2.09,-0.055),vec4(29.2,503.,2.06,-0.057),
    vec4(28.9,536.,2.05,-0.059),vec4(29.0,556.,2.05,-0.061),vec4(29.4,564.,2.07,-0.062),vec4(30.2,558.,2.11,-0.062),vec4(31.3,541.,2.16,-0.062),vec4(32.9,519.,2.25,-0.062),
    vec4(35.0,497.,2.40,-0.062),vec4(37.8,483.,2.61,-0.062),vec4(41.3,481.,2.90,-0.060),vec4(45.9,502.,3.31,-0.053),vec4(51.6,549.,3.93,-0.042),vec4(59.0,641.,4.70,-0.022),
    vec4(67.8,781.,5.05,0.001),vec4(76.4,933.,4.64,0.019),vec4(83.9,1061.,4.03,0.032),vec4(90.0,1157.,3.49,0.042),vec4(95.0,1221.,3.08,0.049),vec4(99.0,1259.,2.78,0.055),
    vec4(102.4,1280.,2.55,0.060),vec4(105.0,1293.,2.38,0.062),vec4(107.1,1304.,2.25,0.062),vec4(108.7,1318.,2.17,0.062),vec4(109.8,1333.,2.11,0.062),vec4(110.6,1350.,2.07,0.062),
    vec4(111.0,1366.,2.05,0.062),vec4(111.0,1381.,2.05,0.062),vec4(110.7,1390.,2.07,0.062),vec4(109.9,1391.,2.10,0.061),vec4(108.9,1379.,2.15,0.059),vec4(107.4,1356.,2.22,0.057),
    vec4(105.6,1317.,2.31,0.056),vec4(103.3,1264.,2.43,0.055),vec4(100.4,1195.,2.59,0.054),vec4(97.0,1114.,2.82,0.053),vec4(92.8,1018.,3.15,0.048),vec4(87.6,908.,3.60,0.037),
    vec4(81.3,779.,4.06,0.022),vec4(74.1,609.,4.34,0.004),vec4(66.7,363.,4.23,-0.015),vec4(60.0,35.,3.79,-0.031),vec4(54.3,-342.,3.33,-0.037),vec4(49.6,-726.,3.03,-0.037),
    vec4(45.5,-1078.,2.82,-0.035),vec4(42.0,-1356.,2.67,-0.034),vec4(38.8,-1524.,2.55,-0.034),vec4(36.1,-1557.,2.45,-0.035),vec4(33.6,-1453.,2.36,-0.035),vec4(31.5,-1228.,2.29,-0.035),
    vec4(29.6,-907.,2.23,-0.034),vec4(28.0,-534.,2.19,-0.032),vec4(26.6,-144.,2.16,-0.030),vec4(25.4,231.,2.13,-0.031),vec4(24.3,544.,2.11,-0.036),vec4(23.5,770.,2.09,-0.042),
    vec4(22.9,869.,2.06,-0.043),vec4(22.6,809.,2.13,-0.032),vec4(22.6,608.,2.43,-0.007),vec4(22.6,325.,2.86,-0.000),vec4(22.6,21.,3.32,0.000),vec4(22.5,-246.,3.73,0.000),
    vec4(22.5,-423.,3.97,0.000),vec4(22.5,-464.,4.00,-0.000));
// How far a place on its tar lies from its middle, in blocks across the way, to the right as one drives north; 99 beside it.
float rk_across(vec3 p) {
    if(rk_shelter(p))return 99.;
    float k=(p.z/1024.-76.)/4.;
    if(k<0. || k>=103.)return 99.;
    // Through four points: a straight piece between two strays a hand's width from the bend, and a rut is no wider.
    int i=int(k);
    float t=fract(k);
    vec4 a=rk_a37[max(i-1,0)], b=rk_a37[i], c=rk_a37[i+1], d=rk_a37[min(i+2,103)];
    vec4 r=b+.5*t*(c-a+t*(2.*a-5.*b+4.*c-d+t*(3.*(b-c)+d-a)));
    float l=(p.x/1024.-r.x)*min(1.,2.05/r.z);
    return abs(l)<1.96 && abs(p.y-r.y+1024.*r.w*l*max(1.,r.z/2.05))<46. ? l : 99.;
}
// Where water stands, 0..1: in the ruts the wheels have worn, along the edge where the verge holds it, in hollows that lie
// at random. full: how much has run together since the rain began. At most a tenth of a road, a twentieth of a yard.
float rk_standing(vec2 xz,float across,float full) {
    float n=.62*rk_paving(xz*.43)+.38*rk_paving(xz*2.1+7.), l=abs(across), low=.09;
    if(l<3.) {
        vec2 a=(vec2(l)-vec2(.53,1.52))/.17;
        low=max(.30*max(exp2(-a.x*a.x),exp2(-a.y*a.y)),.25*smoothstep(1.62,1.93,l));
    }
    low=mix(low,.09,smoothstep(440.,486.,xz.y));            // Kingsway has no ruts: gone where the country ends, or the pools end in a line
    float t=.82+.34*(1.-full);
    return smoothstep(t,t+.11,n+low+.022*(rk_paving(xz*7.)-.5));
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
)GLSL" /* (a compiler takes 16 KB in one piece) */ R"GLSL(// Rain on the ground. Wet tar or stone is darker and shines a little, most where one looks along it; only standing water is
// a mirror, and a mirror by Fresnel's law: at one's feet one sees the tar through it. Turf takes the water in.
// (Until 23 December half of all level ground was a pool, and by day the pools added the bright sky to themselves.)
vec3 rk_wet_road(vec3 c,vec3 p,vec3 v,float dist) {
    float film=uShowers.y*(1.-.85*uSnowAir.y), full=uSnowAir.z*(1.-uSnowAir.y);
    float near=1.-smoothstep(12500.,22200.,dist);
    if(max(film,full)*near<=.001 || v.y<=.012)return c;
    vec3 face=cross(dFdx(p),dFdy(p));
    float level=smoothstep(.90,.985,abs(face.y)/max(1e-6,length(face)));
    if(level<=0.)return c;
    float across=rk_across(p);
    if(across>3.) {
        if(dist>9000. || !rk_sky(p-vec3(0.,96.,0.)))return c;
        level*=1.-rk_lid(p-vec3(0.,20.,0.));
        level*=1.-smoothstep(6000.,9000.,dist);
    } else level*=1.-smoothstep(440.,486.,p.z/1024.)*smoothstep(6000.,9000.,dist);      // as beyond the country's end
    // Turf, by its colour: greener than anything men lay on a road, by day and by night.
    level*=1.-smoothstep(1.03,1.13,c.g/max(.012,max(c.r,c.b)));
    if(level<=0.)return c;
    vec2 xz=p.xz/1024.;
    float night=uHomeTime.x;
    float dim=uAtm[0].x>.5?smoothstep(0.,.22,uAtm[18].w):0.;     // fog: everything is damp, nothing lies in pools
    float pool=full>.02 ? rk_standing(xz,across,full)*(1.-.85*dim*(1.-smoothstep(0.,.1,uShowers.x))) : 0.;
    float grain=rk_paving(xz*53.);
    vec2 slope;
    float ring=rk_ring(xz*4.8,slope)*uShowers.x*(1.-smoothstep(1900.,5900.,dist));
    vec2 micro=vec2(grain,rk_paving(xz*39.+13.))-.5;
    vec2 n=micro*mix(.052+.05*uHomeTime.z,.006,pool)+.022*slope*uShowers.x*pool;
    vec3 reflected=reflect(v,normalize(vec3(n.x,-1.,n.y)));
    vec3 sky=mix(vec3(.35,.404,.48),vec3(.106,.162,.235),night);
    if(uAtm[0].x>.5) sky=mix(mix(sky,rk_enc(uAtm[10].rgb*.6),uAtm[0].z),rk_enc(uAtm[20].rgb),dim);
    float lit=smoothstep(.02,.3,uHomeTime.z)*(1.-smoothstep(5500.,9000.,dist));
    // The trace costs: only for water, and after dark near by, where lamps and windows lie on the wet tar in long streaks.
    vec3 mirror=pool>.02 || lit>0. ? rk_road_trace(p-rk_eye(),reflected,sky) : sky;
    float graze=1.-clamp(v.y,0.,1.), g2=graze*graze, fresnel=.02+.98*g2*g2*graze;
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
        if(signEnd<0.) rk_tail(i,a,b);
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
    float grainLight=mix(.46,.98,grain), dark=mix(.35,1.,max(night,uHomeTime.y));      // lamps on wet tar are lost in daylight
    // The film: the tar's own colour, deeper, and the sky's broad sheen towards the horizon, broken by the grain.
    // Kingsmere's streets are drawn wet already (city_shaders.h: damp): there only the water and the lamps are left to do.
    // Its light comes in over the country's last blocks (laras_home/shire/join.py, FROM and TO).
    float tar=film*level*near, town=smoothstep(440.,486.,xz.y);
    vec3 wet=c*mix(mix(.74,.92,dim),1.,town);
    wet=mix(wet,mix(sky,mirror,lit*.55),.34*fresnel*(.55+.9*grain)*(1.-.5*dim)*(1.-.8*town));
    wet+=max(mirror-.29,vec3(0.))*.30*lit*(.35+.65*fresnel);                     // panes and lamps in it, at night
    c=mix(c,wet,tar);
    // Standing water.
    float stands=pool*level*near;
    if(stands>.002) {
        vec3 water=mix(c*mix(.80,.9,tar),mirror,clamp(.07+.93*fresnel,0.,.90));
        water+=max(mirror-.29,vec3(0.))*.55*lit;
        water+=ring*(.05+.10*fresnel+min(vec3(.30),shine*.26));
        c=mix(c,water,stands);
    }
    c+=shine/(1.+shine*.186)*grainLight*(.36+.55*pool)*dark*max(tar,stands);
    return c;
}
// Thin planes fixed to the world, sampled only up to the first solid
// surface. The distribution is constant per cell as drops pass the camera.
float rk_drops(vec3 eye,vec3 dir,float dist) {
    if(uOverAt.z>0. && eye.z>480.*1024.) return 0.; // Kingsmere draws its own wind-angled precipitation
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
    if(uOverAt.z>0. && eye.z>480.*1024.) return 0.; // Kingsmere draws its own wind-angled precipitation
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
        if(s<0.) { rk_tail(i,a,b); rel=a.xyz-eye; }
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
// Mist in the brook's dip on still mornings: it lies on the water and its meadows, a man deep, and thins out up the slopes.
// The Wend Brook every 4 blocks from x -112: where it runs (z) and how high its water stands (laras_home/shire/plan.py).
const vec2 rk_brook[72]=vec2[72](
    vec2(176.0,260.),vec2(173.8,336.),vec2(171.8,411.),vec2(170.0,487.),vec2(168.3,562.),vec2(166.7,638.),vec2(165.3,714.),vec2(164.0,789.),vec2(162.7,865.),
    vec2(161.6,941.),vec2(160.5,1016.),vec2(159.5,1092.),vec2(158.6,1168.),vec2(157.6,1243.),vec2(156.5,1319.),vec2(155.2,1394.),vec2(153.6,1470.),vec2(151.7,1545.),
    vec2(149.9,1620.),vec2(148.6,1695.),vec2(148.1,1770.),vec2(148.1,1845.),vec2(148.5,1920.),vec2(149.1,2030.),vec2(149.9,2140.),vec2(150.8,2171.),vec2(152.0,2203.),
    vec2(153.4,2234.),vec2(154.8,2265.),vec2(156.1,2297.),vec2(157.0,2328.),vec2(157.5,2359.),vec2(157.5,2390.),vec2(157.2,2422.),vec2(156.5,2453.),vec2(155.5,2484.),
    vec2(154.2,2519.),vec2(152.7,2558.),vec2(151.3,2596.),vec2(150.0,2635.),vec2(148.9,2673.),vec2(148.1,2712.),vec2(147.9,2751.),vec2(148.3,2789.),vec2(149.2,2828.),
    vec2(150.3,2866.),vec2(151.0,2905.),vec2(151.1,2943.),vec2(150.6,2982.),vec2(149.7,3020.),vec2(148.5,3062.),vec2(147.3,3105.),vec2(146.5,3148.),vec2(146.5,3191.),
    vec2(147.3,3234.),vec2(148.5,3277.),vec2(149.6,3320.),vec2(150.3,3363.),vec2(150.5,3406.),vec2(150.2,3449.),vec2(149.2,3512.),vec2(147.9,3580.),vec2(146.9,3649.),
    vec2(146.6,3718.),vec2(146.8,3787.),vec2(146.9,3856.),vec2(146.1,4015.),vec2(144.5,4266.),vec2(142.8,4654.),vec2(141.5,4958.),vec2(140.6,5092.),vec2(140.1,5160.));
vec3 rk_mist(vec3 c,vec3 eye,vec3 ray,float dist) {
    // The piece of the look that can meet it: a trough from west to east, z 126..188, up to 1700 units over the water.
    float a=30., b=min(dist,52000.);
    vec2 slab=(vec2(126.,188.)*1024.-eye.z)/(abs(ray.z)<1e-4?1e-4:ray.z);
    a=max(a,min(slab.x,slab.y)); b=min(b,max(slab.x,slab.y));
    if(b<=a)return c;
    float wisp=52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))), sum=0., step_=(b-a)/8.;
    for(int i=0;i<8;++i) {
        vec3 p=eye+ray*(a+step_*(float(i)+fract(wisp)));
        float k=(p.x/1024.+112.)/4.;
        if(k<0. || k>=71.)continue;
        vec2 w=mix(rk_brook[int(k)],rk_brook[int(k)+1],fract(k));
        float up=w.y-p.y, off=(p.z/1024.-w.x)/12.;
        if(up>1700.)continue;
        vec2 q=p.xz/1024.+vec2(uShowers.z*.05,uShowers.z*.021);
        sum+=exp(-max(up,0.)/440.-off*off)*smoothstep(.12,.72,rk_paving(q*.23));
    }
    vec3 grey=uAtm[0].x>.5 ? rk_enc(uAtm[20].rgb) : mix(vec3(.74,.77,.80),vec3(.10,.13,.18),uHomeTime.x);
    return mix(grey,c,exp(-sum*step_*.00085*uSnowAir.w));
}
vec3 rk_falls(vec3 c,float depth) {
    if(uShowers.x+uShowers.y+uShowers.w+uSnowAir.x+uSnowAir.z<=0.)return c;
    vec3 eye=rk_eye();
    vec4 p=uIP*vec4(vUV*2.-1.,depth*2.-1.,1.);
    vec3 ray=rk_look(p.xyz);
    float dist=depth>=.9999999?150000.:length(p.xyz/p.w);
    vec3 world=eye+ray*dist;
    bool inside=uDryN.x>0. && rk_dry(world);              // a wall, a table, somebody at it: not in the rain, whatever lies before
    if(!inside && uShowers.y+uSnowAir.z>0. && dist<22200.) c=rk_wet_road(c,world,ray,dist);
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
        amount*=inside ? 0. : exposure;
        c=mix(c,veil,amount*(depth>=.9999999?.78:.57));
        float streak=rk_drops(eye,ray,dist)*visible;
        c+=streak*vec3(.288,.34,.42)*(.64+.4*uHomeTime.x);
    }
    if(uSnowAir.x>0.) {
        vec3 pale=uAtm[0].x>.5 ? rk_enc(uAtm[10].rgb*.62) : mix(vec3(.74,.78,.83),vec3(.115,.16,.235),uHomeTime.x);
        c=mix(c,pale,(inside ? 0. : exposure)*smoothstep(1500.,26000.,dist)*uSnowAir.x*(depth>=.9999999?.62:.46));
        c+=visible*rk_flakes(eye,ray,dist)*mix(vec3(.6,.63,.68),vec3(.2,.23,.3),uHomeTime.x);
    }
    return c;
}
vec3 rk_weather(vec3 c,float depth) {
    c=rk_falls(c,depth);
    if(uSnowAir.w<=.004)return c;
    vec4 p=uIP*vec4(vUV*2.-1.,depth*2.-1.,1.);
    return rk_mist(c,rk_eye(),rk_look(p.xyz),depth>=.9999999?150000.:length(p.xyz/p.w));
}
)GLSL";
