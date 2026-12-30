// Wet sand is an open-air mirror even in dry weather. Picture numbers
// travel on the mesh: later steps can add pages to street.tex freely.
// The standalone town has no relay. In the merged town the shared
// functions are part of the shader head (alongside the Frame block).
#if __has_include("city_front_lights.h")
R"GLSL(
float sandPower(int i) { return F.strand.w>0. ? frontPower(i) : street_power(); }
float sandLamp(vec3 p) {
    float delay=frontDelay(p);
    return F.strand.w>0. && delay>=0. ? frontLamp(delay) : street_power();
}
bool sandEvening() { return F.strand.w>0. ? F.front.x>0. : street_power()>.01; }
)GLSL"
#else
R"GLSL(
float sandPower(int i) { return street_power(); }
float sandLamp(vec3 p) { return street_power(); }
bool sandEvening() { return street_power()>.01; }
)GLSL"
#endif
R"GLSL(
layout(binding=88) uniform sampler2D tWash;
vec4 sandTile(vec2 a,vec2 dx,vec2 dy,float layer,float blend) {
    mat2 turn=mat2(.49,.63,-.63,.49);
    vec4 x=textureGrad(tArt,vec3(fract(a),layer),dx,dy);
    vec4 y=textureGrad(tArt,vec3(fract(turn*a+.32),layer),turn*dx,turn*dy);
    return mix(x,y,blend);
}
// In the wet sheet, the column through the virtual image and the real one
// have the same bearing. Start at a promenade or pier hit, then correct
// using the depth of the previous view (including moving people).
vec4 sandView(vec3 rel,vec3 ray,float travel,float blur) {
    if (F.was_by.w<.5 || F.field.w<=0.) return vec4(0.);
    vec3 p=(rel+F.was_by.xyz)*vec3(1.,-1.,1.), d=ray*vec3(1.,-1.,1.);
    vec4 a=F.was_proj*vec4(dot(F.was_row[0].xyz,p),dot(F.was_row[1].xyz,p),dot(F.was_row[2].xyz,p),1.);
    vec4 b=F.was_proj*vec4(dot(F.was_row[0].xyz,d),dot(F.was_row[1].xyz,d),dot(F.was_row[2].xyz,d),0.);
    if (b.w<.08) return vec4(0.);
    float t=clamp(travel,1200.,50000.);
    vec2 uv=vec2(0.);
    float confidence=0.;
    for (int i=0;i<4;i++) {
        vec4 c=a+t*b;
        uv=c.xy/max(1.,c.w)*.5+.5;
        if (any(greaterThan(abs(uv-.5),vec2(.5)))) return vec4(0.);
        float z=was_far(uv);
        if (z>1.e6) return vec4(0.);
        confidence=1.-smoothstep(.035,.23,abs(z-c.w)/max(200.,c.w));
        t=(z-a.w)/b.w;
        if (t<120.) return vec4(0.);
        if (confidence>.99) break;
    }
    vec2 edge=1.-smoothstep(vec2(.44),vec2(.5),abs(uv-.5));
    vec3 seen=min(textureLod(tWas,uv,blur).rgb,vec3(.989));
    vec3 c=mix(seen,.532-log(max(1.-seen,.001)/.468)/2.137,step(vec3(.532),seen));
    return vec4(c/F.field.w,confidence*edge.x*edge.y);
}

float ribbon(float cross_,float height,float w,float h) {
    vec2 q=vec2(cross_,height)/vec2(w,h);
    return 1./(1.+dot(q,q)*(1.+.32*dot(q,q)));
}
// A ray is narrow in bearing but spread in elevation. Keep the warm long
// tails when the actual bulb is above the top of the picture.
vec3 sandLights(vec3 p,vec3 ray,float back,float pier,float shimmer) {
    vec3 glow=vec3(0.);
    vec3 gold=frontLights[3].rgb;
    if (back>0. && back<80000.) {
        vec3 wall=p+back*ray;
        // Look up the light cell at the head of the reflection, not the one
        // under the viewer. The latter is usually well outside a bulb's reach.
        ivec2 cell=clamp(ivec2(wall.xz/8192.),ivec2(0),ivec2(127)); // JOY grid
        int start=(cell.x*128+cell.y)*24;
        int count=int(lit[start]);
        vec2 bearing=normalize(ray.xz);
        for (int i=1;i<=count;i++) {
            uint id=2u*lit[start+i];
            vec4 lightAt=lamp[id], bulb=lamp[id+1u];
            if (lightAt.w<3400. || lightAt.y<510. || bulb.w<=0.) continue;
            vec3 d=(lightAt.xyz-p)/434.;
            float behind=dot(d.xz,bearing);
            if (behind<1. || behind>160.) continue;
            float stripe=dot(d.xz,vec2(bearing.y,-bearing.x));
            float high=d.y-ray.y*behind/max(.001,length(ray.xz));
            float width=.10+.0045*behind;
            glow+=bulb.rgb*sandLamp(lightAt.xyz)*min(1.46,bulb.w)*(.56*ribbon(stripe,high,width,7.5)+
                 .083*ribbon(stripe,high,width*3.7,10.))*(1.-smoothstep(77.,160.,behind));
        }
        float angle=(p.x-frontLights[0].p.x)/max(.01,-ray.x);
        vec3 q=(p+ray*angle-frontLights[0].p)/434.;
        float rim=sqrt(max(0.,17.5*17.5-q.z*q.z));
        float k=1.-smoothstep(17.35,18.3,abs(q.z));
        float spoke=sin(10.*(atan(q.y,q.z)-F.salt.y));
        float crown=ribbon(max(0.,abs(q.z)-17.5),abs(q.y)-rim,.45,1.7);
        float bulbs=.45+1.8*pow(1.-abs(spoke),4.);
        glow+=sandPower(0)*k*frontLights[0].rgb*(.68*bulbs*crown+.088*ribbon(spoke,length(q.yz)-10.,.23,7.)+
            .108*ribbon(0.,abs(q.y)-rim,1.,5.6));
        float signT=(p.x-frontLights[1].p.x)/max(.01,-ray.x);
        vec3 signAt=(p+ray*signT-mix(frontLights[1].p,frontLights[2].p,.5))/434.;
        float z=signAt.z, y=signAt.y;
        float window=1.-smoothstep(10.,13.,abs(z));
        glow+=window*(sandPower(1)*frontLights[1].rgb*ribbon(0.,y+1.4+.45*sin(1.8*z),1.,2.75)*(.18+.18*abs(sin(z*2.)))+
            sandPower(2)*frontLights[2].rgb*ribbon(0.,y-1.4+.45*cos(z*1.2),1.,1.37)*.28);
    }
    if (pier>0. && pier<95000.) {
        vec3 q=(p+ray*pier-frontLights[3].p)/434.;
        float s=(fract((q.x-14.)/26.+.5)-.5)*26.;
        float k=(fract(q.x/3.25)-.5)*3.25;
        glow+=gold*sandLamp(p+ray*pier)*smoothstep(0.,6.,q.x)*(1.-smoothstep(230.,240.,q.x))*
            (.63*ribbon(s,q.y,.28,7.3)+.31*ribbon(k,q.y,.12,3.8)+.055*ribbon(k,q.y,.59,8.));
    }
    return glow*shimmer;
}

float sandMark(vec2 p,vec2 cell,float age) {
    vec4 foot=texelFetch(tWash,ivec2(cell)+ivec2(192,0),0);
    float elapsed=F.cam.w-foot.w;
    if (foot.w<0. || elapsed<0. || elapsed>min(110.,age)) return 0.;
    bool dog=foot.z>10.;
    float y=dog ? foot.z-20. : foot.z;
    vec2 f=vec2(sin(y),cos(y));
    vec2 q=p-foot.xy;
    vec2 d=vec2(dot(q,vec2(f.y,-f.x)),dot(q,f));
    float sole=min(length((d-vec2(0.,.049))*vec2(1.48,1.))-.078,
                   length((d+vec2(0.,.076))*vec2(1.18,1.))-.051);
    sole=min(sole,length((d+vec2(.012,.034))*vec2(1.34,.68))-.034);
    if (dog) {
        vec2 toe=vec2(abs(d.x)-.022,d.y-.015);
        sole=min(length((d+vec2(0.,.02))*vec2(.8,1.))-.024,
                 min(length(toe+vec2(.012,-.011)),length(toe-vec2(.011,-.003)))-.012);
    }
    return (1.-smoothstep(-.012,.006,sole)-.34*(1.-smoothstep(.003,.016,abs(sole-.01))))*
           (1.-smoothstep(55.,110.,elapsed));
}

)GLSL"
R"GLSL(
// A trail is measured along the walk, with uneven spacing, heel scuff,
// splay and a different amount of wear at every step. 1 paw, 2 hoof.
float sandTrail(float along,float across,float stride,int kind) {
    if (abs(across)>.33) return 0.;
    float stepNo=floor(along/stride+.5);
    float seed=fract(stepNo*.618+sin(7.16*stepNo)*.35);
    float foot=mod(stepNo,2.)*2.-1.;
    vec2 q=vec2(across-foot*(kind==1 ? .062 : .108)-.056*(seed-.5),
                along-stepNo*stride+.088*(seed-.5));
    q.x+=q.y*(.21*foot+.34*(seed-.5));
    float r;
    if (kind==1) {
        r=length((q+vec2(0.,.02))*vec2(.8,1.))-.024;
        vec2 toe=vec2(abs(q.x)-.022,q.y-.015);
        r=min(r,min(length(toe+vec2(.012,-.011)),length(toe-vec2(.011,-.003)))-.012);
    } else if (kind==2) {
        float hoof=length(q*vec2(1.1,.91));
        r=max(abs(hoof-.046)-(.009+.008*seed),-q.y-.024);
        r=min(r,length((q-vec2(.01,.02))*vec2(.81,1.))-.021);
    } else {
        q*=.91+.2*seed;
        q.x*=foot;
        float heel=length((q+vec2(.006,.079))*vec2(1.12,.94))-.039;
        float sole=length((q-vec2(.0,.04))*vec2(1.,.88))-.052;
        float arch=length((q-vec2(.019,-.022))*vec2(1.7,.69))-.033;
        float toe=length(q-vec2(-.031,.114))-.017;
        vec2 tips=q-vec2(.005,.109);
        tips.y+=.34*tips.x;
        tips.x-=.019*clamp(round(tips.x/.019),-1.,2.);
        r=min(min(heel,arch),min(sole,min(toe,length(tips)-.011)));
    }
    r+=.009*(noise(q*83.+stepNo)-.5);
    float dip=1.-smoothstep(-.009,.006,r);
    float rim=1.-smoothstep(.001,.016,abs(r-.008));
    return (dip*(.87-.19*sin(q.y*45.+seed))-.45*rim)*(.43+.63*seed);
}
float crossings(vec2 q,float off,float wind,float washed) {
    float z=q.y, x=q.x, v=z*434./1024.;
    float stair=v<35. ? 25.65 : (v<50. ? 43.34 : 57.31);
    float path=(v-stair)*1024./434.+.31*sin(.43*x+wind)+.056*(off+2.);
    float prints=sandTrail(x,path,.638,0)+.73*sandTrail(-x,path+.84+.46*sin(x*.26),.543,0);
    // On the firm sand a walker and a dog diverge. The donkey round
    // is further up the shore to keep hooves out of the softer runnels.
    float trail=x-(330.1+.052*v+.052*max(0.,v-28.)+.053*max(0.,v-50.))*1024./434.;
    prints+=sandTrail(z,trail-24.+.71*sin(.26*z)+.4*cos(.073*z),.702,0);
    prints+=1.38*sandTrail(z,trail-22.+1.4*sin(.35*z)+.53*sin(.8*z),.301,1);
    if (v>21.5 && v<32.) {
        // The return leg curves to the hitching rail at 333.43,22.9.
        vec2 hoof=q-vec2(336.55,26.53)*(1024./434.);
        vec2 norm=hoof/vec2(6.3,10.17);
        float phase=atan(norm.y,norm.x);
        float loop=(length(norm)-1.)*7.2+.16*sin(7.*phase)+.16*wind;
        float walk=phase*8.27+.77*sin(2.*phase);
        prints+=sandTrail(walk,loop,.466,2)+.62*sandTrail(walk+.27,loop+.069,.466,2);
        prints+=.85*sandTrail(-x,z-54.1-.2*sin(x),.49,2)*(1.-smoothstep(1.5,4.3,abs(hoof.x+5.)));
    }
    if (v>64. && v<76.) {
        const vec3 boats[5]=vec3[5](vec3(339.,66.,-.13),vec3(340.1,67.5,.08),vec3(339.5,69.,.18),
            vec3(340.6,72.6,-.04),vec3(341.8,74.,-.21));
        for (int i=0;i<5;i++) {
            vec2 a=q-boats[i].xy*(1024./434.);
            float d=abs(a.y-boats[i].z*a.x+.06*sin(.9*a.x)+.046*wind);
            float rut=1.-smoothstep(.028,.12,d);
            prints+=(rut-.35*(1.-smoothstep(.01,.052,abs(d-.12))))*
                smoothstep(0.,1.,a.x)*(1.-smoothstep(6.,13.+float(i),a.x));
        }
    }
    return prints*(1.-washed);
}
void foreshore(vec3 p,vec3 rel,vec3 n,inout Surf s) {
    bool pool=v_uv.y<5.;
    float base=round(100.*(v_uv.y-(pool ? 3. : 5.)));
    vec2 q=p.xz/434., dx=dFdx(rel.xz)/434., dy=dFdy(rel.xz)/434.;
    vec2 u=q*434./1024.;
    vec4 c=shoreAt(q);
    float t=F.cam.w,h=(p.y+2560.)/434.;
    // JOY swash. The history pass has already sampled the calculated film.
    float dist=length(rel);
    float near=1.-smoothstep(4300.,12600.,dist);
    float macro=noise(q*.042)-.5;
    float drift=noise(q*.117)-.5;
    float blend=smoothstep(.22,.78,noise(q*.79+.17*drift));
    float grains=noise(q*6.1)-.5;
    float edge=v_uv.x*10.+.46*(blend-.5)+.17*grains;
    vec2 cell=p.xz/256.-vec2(1312.,0.);
    bool history=F.coast[0].z>1.5;
    vec2 ageAt=clamp(cell+.26*vec2(grains,blend-.5),vec2(.5),vec2(191.5,511.5));
    vec4 bankWash=history ? textureLod(tWash,ageAt/vec2(576.,1024.),0.) : vec4(120.,-1.,0.,0.);
    float was=1.-smoothstep(4.,60.,bankWash.x);
    float wave=1.-smoothstep(.002,.036,h-bankWash.z+.016*grains);
    float film=max(wave,was)*smoothstep(-.08,.26,edge);
    float slick=(1.-smoothstep(.17,.43,h-F.ebb.x+.035*grains+.052*drift))*
                smoothstep(1.,10.,edge)*(smoothstep(-16.,-8.,c.x)*.35+.65);
    float wet=max(film,slick)*smoothstep(.69,.985,n.y)*smoothstep(-.34,-.08,h-F.coast[0].y);
    float flex=.34*drift+.18*macro+.08*grains;
    float dry=1.-smoothstep(-2.5,.98,edge+flex*3.);
    dry*=smoothstep(.26,.56,h+.03*drift);
    if (bankWash.y>=0.) { film=bankWash.y; wet=max(film,.66*bankWash.z); dry*=1.-wet; }
    if (pool) { dry=0.; wet=1.; film=1.; }
    vec4 a=vec4(0.);
    if (dry>.001) {
        float off=min(min(abs(u.y-25.75),abs(u.y-43.53)),abs(u.y-57.34))/ .42383;
        float path=1.-smoothstep(.78,3.9,off+1.52*drift+.45*grains);
        float used=clamp(.48+.47*path+.52*drift+.45*macro+.16*(blend-.5),.13,1.);
        vec2 at=mat2(.96,.28,-.28,.96)*q+.07*drift;
        a=mix(sandTile(at*.5,dx*.5,dy*.5,base,blend),
              sandTile(q/3.,dx/3.,dy/3.,base+1.,1.-blend),used);
        a.rgb*=vec3(.592,.69,.893)*(1.-.105*path);
    }
    if (dry<.999) {
        vec4 b=sandTile(q*.5,dx*.5,dy*.5,base+2.,blend);
        if (wet>.001) b=mix(b,sandTile(q*.5,dx*.5,dy*.5,base+3.,blend),wet);
        float ribs=smoothstep(.07,.36,drift+.19*macro)*(1.-wet)*smoothstep(1.,6.,edge);
        if (ribs>.01 && dist<6510.) b=mix(b,sandTile(q.yx*.5,dx.yx*.5,dy.yx*.5,base+4.,blend*.3),
            ribs*(1.-smoothstep(2170.,6510.,dist))*.58);
        b.rgb*=mix(vec3(.63,.68,.72),vec3(.395,.335,.262),wet);
        a=mix(b,a,dry);
    }
    float bank=noise(q*.47+.33*blend);
    float width=.9+.6*(bank-.5)+.29*drift;
    float band=(1.-smoothstep(.28,.88,abs(edge)/width+.21*grains))*(.62+.38*smoothstep(.05,.41,bank));
    float scatter=(1.-smoothstep(.2,1.49,abs(edge)+.23*grains))*smoothstep(.51,.86,blend+.35*grains);
    float stones=max(max(band,scatter*.68),1.-smoothstep(.1,1.6,edge+14.+drift*2.));
    if (pool) {
        vec4 bed=sandTile(q/1.5,dx/1.5,dy/1.5,base+7.,blend);
        float depth=smoothstep(.003,.21,v_uv.x+.012*grains);
        a=mix(a,bed*vec4(.23,.31,.39,1.),.48*depth);
        stones=0.;
    }
    if (stones>.001) {
        vec4 flint=sandTile(q/1.5,dx/1.5,dy/1.5,base+5.,blend);
        // Follow the smooth line in the mesh. Fine scallops affect only
        // the mask, so they cannot stretch the kelp into a zigzag.
        vec2 at=vec2(q.y/3.+.14*macro,.5+(v_uv.x*10.+.064*drift)/1.62);
        vec4 weed=textureGrad(tArt,vec3(fract(at.x),clamp(at.y,.01,.99),base+6.),
            vec2(dx.y/3.,dFdx(v_uv.x)*6.17),vec2(dy.y/3.,dFdy(v_uv.x)*6.17));
        float weeded=clamp((band+.16*scatter)*(1.-smoothstep(.12,.31,weed.g))*(.83+.45*drift),0.,1.);
        a=mix(a,mix(flint*vec4(.32,.34,.39,1.),weed*vec4(.21,.265,.22,1.),weeded),stones*(.88+.2*macro));
    }
    float foot=0.;
    if (near>0. && !pool) {
        foot=crossings(q,edge,drift,film)*.82;
        if (history) foot+=sandMark(q,floor(cell*2.),bankWash.x);
        foot=clamp(foot,-.52,1.)*(1.-smoothstep(3200.,6600.,dist));
        // Small hollows and their thrown-up rims beside the dry paths.
        if (dry>.6) {
            vec2 box=q/3.7;
            float pit=noise(floor(box)*9.8);
            vec2 d=fract(box)-vec2(.45+.14*sin(145.*pit),.53+.21*cos(87.*pit));
            float r=length(d*vec2(3.5,4.2))+.052*grains;
            float size=.23+.09*sin(100.*pit);
            foot+=smoothstep(.85,.92,pit)*near*((1.-smoothstep(.06,size,r))-
                .43*(1.-smoothstep(.02,.112,abs(r-size))))*(1.-.27*grains);
        }
    }
    // A planted sole roughens the film until the next crest reaches it.
    wet*=1.-.56*max(foot,0.);
    float detail=(a.a-.5)*(1.-wet)+.035*grains-.41*foot;
    vec2 slope=vec2(dFdx(detail),dFdy(detail));
    vec2 relief=dx*slope.x/max(.00001,dot(dx,dx))+dy*slope.y/max(.00001,dot(dy,dy));
    s.n=normalize(n-vec3(clamp(relief.x*.004,-.17,.17),0.,clamp(relief.y*.004,-.17,.17))*near);
    s.c=a.rgb*(1.+.34*macro+.17*drift+.095*grains*near)*(1.-.43*foot);
    s.rough=mix(mix(.46,.92,dry),pool ? .078 : .40,wet);
    s.ao=clamp(.94+.44*detail,.55,1.);
    s.metal=0.;
    snow_here=(1.-wet)*(.45+.55*dry);
    if (bankWash.y>=0.) s.c=mix(s.c,vec3(.84,.88,.89),bankWash.w*smoothstep(.03,.43,grains));
    else if (F.front.z>=0. && F.front.z<6. && F.strand.w>0.) {
        // Flood running back from a wave at the wall. Follow the sand itself,
        // including the steep bank on either side of a groyne.
        float z=F.front.w, age=F.front.z;
        vec2 at=q-vec2(332.26+.11*(z-44.),z)*1024./434.;
        float retreat=max(age-1.8,0.);
        float gap=at.x-7.*retreat;
        float across=abs(at.y+.1*at.x);
        float spray=smoothstep(0.,.36,age)*smoothstep(-2.,.7,gap+2.*grains)*(1.-smoothstep(4.,6.,age));
        spray*=1.-smoothstep(7.,12.,across+grains*1.14);
        float froth=noise(q*vec2(.73,1.4)-age*vec2(3.1,.44));
        float white=smoothstep(.32,.84,froth+.37*grains+.3*exp(-.38*abs(gap)));
        s.c=mix(s.c,mix(vec3(.16,.26,.28),vec3(.91,.95,.99),white),spray*.86);
        s.rough=mix(s.rough,.18,spray);
    }
    // Below half tide the sea has left its ribs in the sand, a hand apart; the same ones go on over the flats (flat_shaders.inl).
    if (!pool && h<.24) {
        float phase=78.54*(q.x+.093*q.y)+3.1*sin(1.61*q.y+.27*q.x)+2.*noise(q*2.9)+.72*sin(6.*q.y);
        float rib=(1.-smoothstep(.48,2.95,fwidth(phase)))*(1.-smoothstep(-.21,.24,h+.31*drift))*(1.-.6*max(film,0.));
        s.n=normalize(s.n+vec3(.19*rib*sin(phase),0.,0.)); s.c*=1.+.16*rib*cos(phase); s.rough=max(s.rough,.21*rib);
    }
    if (wet<.008 || (bankWash.y>=0. && film<.004)) { s.rough=max(s.rough,.9); return; }     // (damp, or under the sea: no film to mirror anything, and no sun on it)
    vec3 view=normalize(rel);
    float rip=noise(vec2(q.x*14.+q.y*4.,q.y*3.1))-.5;
    float roughness=mix(.015,.0045,film)*(.65+.35*near);
    vec2 bump=vec2(grains,rip)*roughness+vec2(.0006*sin(q.y*13.+t),.002*drift);
    if (pool && near>0.) {
        if (F.wet.x>.01) bump+=rainRings(q,t,F.wet.x)*near;
        bump+=near*(footWater(q,F.coast[1],t).xy+footWater(q,F.coast[2],t).xy);
    }
    vec3 water=normalize(vec3(bump.x,1.,bump.y));
    // Grains and small hollows stand through a film: the sun lies on it as a torn, glittering streak, not as a ball.
    vec2 torn=pool ? vec2(0.) : vec2(noise(q*vec2(3.1,7.3)),noise(q*vec2(7.9,2.7)+31.))*.2-.1+.3*grains*vec2(rip,.5)*near;
    s.n=normalize(mix(s.n,normalize(water+vec3(torn.x,0.,torn.y)),wet*.97));
    vec3 ray=reflect(view,water);
    float facing=clamp(dot(water,-view),0.,1.);
    // By day the wet sand keeps its own brown and only the flat look finds the sky in it; the lamps of the evening
    // stay as deep as they were.
    float mirror=(mix(.05,.19,F.hour.x)+.77*pow(1.-facing,mix(3.3,2.35,F.hour.x)))*min(wet,bankWash.y>=0. ? film : wet);
    if (pool) mirror=mix(mirror,.65+.30*pow(1.-facing,2.2),smoothstep(.0,.12,v_uv.x));
    float back=(p.x-326.*1024.-.15*p.z)/max(.004,.15*ray.z-ray.x);
    float pier=(87.5*1024.-p.z-.07*(p.x-337.4*1024.))/(ray.z+.07*ray.x+.00001);
    if (ray.x>-.06 || back<0.) back=1.e6;
    if (pier<0. || p.x+pier*ray.x<337.4*1024.) pier=1.e6;
    vec3 sky=heavens(vec3(ray.x,max(.045,ray.y),ray.z));
    sky*=min(1.,1.45/max(max(sky.r,sky.g),max(sky.b,.01)));      // (the sun itself comes from the light pass)
    vec4 seen=sandView(rel,ray,min(back,pier),.38+1.05*(1.-film));
    vec3 reflected=mix(sky,seen.rgb,seen.a);
    // The low sun stretches into broken flecks along the wash.
    if (F.sun.w>.02 && F.sun.y<.48) {
        float side=dot(ray.xz,vec2(F.sun.z,-F.sun.x));
        float path=ribbon(side,ray.y-F.sun.y,.026,.24)*smoothstep(.50,.86,dot(ray,F.sun.xyz));
        reflected+=vec3(1.,.68,.37)*F.sun.w*path*(1.-grey())*(.29+2.5*rip*rip)*(.56+grains);
    }
    if (sandEvening())
        reflected+=sandLights(p,ray,back,pier,(1.+1.28*rip+.68*grains)*(1.-.35*seen.a));
    if (F.flash.w>0.) {
        vec2 bearing=normalize(rel.xz+vec2(.001));
        float sparkle=noise(q*vec2(14.,2.)+t*.56);
        for (int j=0;j<4;++j) {
            vec2 d=normalize(vec2(F.flash.w,F.flare[j].w)-q);
            float scatter=length(bearing-d)+rip*.068;
            reflected+=F.flare[j].rgb*(1.-smoothstep(.01,.155,scatter))*(.24+4.4*pow(sparkle,3.));
        }
    }
    s.c*=1.-.92*mirror;
    // The ordinary light pass supplies the direct glint and the base Fresnel lobe.
    s.emit=reflected*mirror;
    s.mirror=1.;
}
)GLSL"
