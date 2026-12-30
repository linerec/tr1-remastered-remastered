// Light and haze are the paving's own. The last kinds are in the air or close a cut.
const char* const blood_fs = R"GLSL(
#ifdef FOLK_LIGHT
// All 32 fragment samplers are in use on the people. Read the same sheet as an image.
layout(rg8,binding=5) readonly uniform image2D iBlood;
bool printed() { return imageSize(iBlood).x>1; }
vec2 printAt(int index,vec2 uv) {
    if(any(greaterThan(abs(uv-.5),vec2(.5)))) return vec2(0);
    vec2 p=vec2(index%6,index/6)*192.+clamp(uv,.02,.98)*192.-.5;
    ivec2 j=ivec2(p);
    vec2 t=fract(p);
    return mix(mix(imageLoad(iBlood,j).rg,imageLoad(iBlood,j+ivec2(1,0)).rg,t.x),
               mix(imageLoad(iBlood,j+ivec2(0,1)).rg,imageLoad(iBlood,j+ivec2(1,1)).rg,t.x),t.y);
}
#else
layout(binding=68) uniform sampler2D tBlood;
bool printed() { return textureSize(tBlood,0).x>1; }
vec2 printAt(int index, vec2 uv) {
    vec2 at=vec2(index%6,index/6);
    vec2 rg=textureGrad(tBlood,(at+clamp(uv,.023,.977))/vec2(6,5),dFdx(uv)/vec2(6,5),dFdy(uv)/vec2(6,5)).rg;
    return any(greaterThan(abs(uv-.5),vec2(.5))) ? vec2(0) : rg;
}
#endif
vec3 pigment(float depth,float dry) {
    vec3 c=mix(vec3(.122,.027,.012),vec3(.20,.012,.010),smoothstep(.0,.35,depth));
    return mix(mix(c,vec3(.026,.0014,.0016),smoothstep(.32,.96,depth)),
               vec3(.064,.014,.007)*(1.-.65*depth),dry);
}
)GLSL";
const char* const spot_vs = R"GLSL(
struct Spot { vec4 p, n, side; };
layout(std430,binding=30) readonly buffer Spots { Spot spot[]; };
void main() {
    Spot s = spot[gl_InstanceID];
    vec2 a = vec2[6](vec2(-1,-1),vec2(1,-1),vec2(1,1),vec2(-1,-1),vec2(1,1),vec2(-1,1))[gl_VertexID];
    vec3 rel = s.p.xyz-F.cam.xyz;
    vec3 n = s.n.xyz, t = s.side.xyz;
    uint kind = uint(s.n.w);
    vec2 k = vec2(1.);
    if (kind>=6u && kind<=8u) {
        vec3 axis = n;
        n = normalize(-rel);
        t = normalize(cross(n,abs(dot(n,axis))>.995 ? vec3(1,0,0) : axis));
        k.y = kind==6u ? 1.95 : kind==8u ? 1.27 : .96;
    } else if (kind==5u) k.x=.57;
    else if (kind>=9u) k.x=.43;
    else if (kind==2u) a.y+=.48;
    else if (kind==4u) {
        float slope=min(.42,length(n.xz)*2.);
        a.y+=slope;
        k.y+=slope;
    }
    vec2 uv=a;
    if(kind==2u) uv.y-=.48;
    if(kind==4u) uv.y-=min(.42,length(n.xz)*2.);
    v_rel = rel+(a.x*t*k.x+a.y*cross(t,n)*k.y)*s.p.w;
    v_uv = uv; v_n = n; v_tex = vec3(s.side.w,fract(s.n.w),s.p.w);
    v_seed = uint(gl_InstanceID); v_mat=0u; v_kind=5u; v_tint=kind; v_axis=vec4(t,1); v_room=vec4(0); v_ao=1.;
    gl_Position = clip_pos(v_rel);
}
)GLSL";
const char* const spot_fs = R"GLSL(
void main() {
    vec2 u = v_uv, seed = vec2(float(v_seed)*19.77,12.);
    float fine = noise(u*31.+seed), lump = noise(u*4.+seed);
    float r = length(u), edge = r+.185*lump+.06*fine;
    uint kind = v_tint;
    float age = smoothstep(1.,38.,v_tex.x);
    vec3 ink = mix(vec3(.245,.004,.005),vec3(.049,.003,.003),age);
    float rough = .18+.53*age;
    float alpha=1., sheen=0.;
    vec3 normal=v_n;
    if (printed() && kind>=2u && kind!=7u) {
        vec2 uv=.5+.5*u;
        int i=int(v_seed);
        float dry=smoothstep(22.,151.,v_tex.x), rim=0.;
        vec2 m=vec2(1.,.5);
        if(kind==8u) {
            float cloud=noise(u*8.+seed)*.62+fine*.38;
            m.x=(1.-smoothstep(.06,1.,r))*(.31+.6*cloud)*(.46+1.2*lump)*(1.-smoothstep(.035,.23,v_tex.x));
            m.x*=1.43;
            m.y=.44+.24*fine;
        } else if(kind==6u) {
            m.x=1.-smoothstep(.4,1.,r);
        } else if(kind>=9u) {
            // Ball and heel leave separate impressions and broken chevrons.
            float sole=min(length((u-vec2(0,.32))*vec2(1.14,1.52)),length((u+vec2(0,.65))*vec2(1.32,3.24)));
            float tread=smoothstep(.11,.25,abs(fract(6.*u.y-abs(u.x)*.8)-.5));
            m=printAt(20+i%4,uv);
            m.x=(.31+.68*m.x)*(1.-smoothstep(.83,1.,sole+.11*lump))*tread*(1.-float(kind-9u)*.133);
        } else if(kind==4u) {
            bool soft=v_tex.y>.4;
            float seam=0.;
            if (v_tex.y>.1 && !soft) {
                Mat a=material[32];
                vec2 q=(F.cam.xz+v_rel.xz)*a.a.y*vec2(1.,abs(a.a.z));
                vec4 sett=textureGrad(tShape,vec3(coursed(q,11.),a.a.x),dFdx(q),dFdy(q));
                seam=1.-smoothstep(.61,.91,sett.w);
                normal=normalize(v_n+vec3(sett.x-.5,0,sett.y-.5)*.32);
            }
            float spread=.13+.87*sqrt(min(1.,v_tex.x/20.));
            m=printAt(24+i%2,uv);
            float edgeIn=spread-r+.145*seam+.095*(lump-.5);
            if(!soft) {
                m.x=smoothstep(.18,.73,m.x+seam*.24);
                m.y+=.095*lump;
            }
            m.x*=smoothstep(-.028,.03,edgeIn);
            m.y=clamp(m.y*(.7+.26*spread+.11*lump)+.21*seam,0.,1.);
            rim=1.-smoothstep(.005,.046,abs(edgeIn));
            rim=max(rim,4.*m.x*(1.-m.x));
            if(soft) {
                float sink=smoothstep(.5,19.,v_tex.x);
                m*=vec2(.97-.31*sink,.68)*(1.-.33*fine-.18*lump*sink);
                dry=max(dry,.42+.43*sink);
            } else {
                normal=normalize(mix(normal,v_n,.58)+rim*vec3(.16*u.x,0,.16*u.y));
                sheen=.76+1.4*rim;
            }
        } else {
            m=printAt(kind==2u ? 10+i%6 : kind==3u ? 16+i%4 : 20+i%4,uv);
            if(kind==2u) { m.x=min(1.,m.x*1.24); m.y=max(.49,m.y); }
        }
        alpha=clamp(m.x,0.,1.);
        if (alpha<.027) discard;
        ink=pigment(m.y,dry);
        if(kind==4u) ink*=.62+.12*lump;
        rough=mix(.24-.09*m.y-.028*rim,.83,dry);
        if(kind==4u && v_tex.y>.4) rough=max(rough,.68);
        sheen*=1.-dry;
    } else
    if (kind<2u) {
        if (edge>1.) discard;
        ink = vec3(.008+.017*fine);
        if (kind==0u) ink+=vec3(.27,.235,.184)*smoothstep(.55,.76,edge)*(.3+.7*fine);
        rough=.86;
    } else {
        if (kind==8u) {
            float veil=fract(dot(gl_FragCoord.xy,vec2(.75487767,.56984029)));
            if(veil>(1.-smoothstep(.0,.15,v_tex.x))*(1.-smoothstep(.12,1.,r))*(.34+.54*lump))discard;
        } else if (kind==2u || kind==4u || kind==5u) {
            vec2 p = u*vec2(8.,11.);
            vec2 cell=floor(p);
            float k=noise(cell*5.17+seed);
            float d=length(fract(p)-.28-.4*vec2(k,noise(cell+seed)))-.28*k*k;
            float lip = kind==2u ? .43 : .98;
            if (edge>lip && (d>0. || r>.95)) discard;
            if (kind==2u && fine+lump < r*.56) discard;
            ink*=(kind==4u ? .42 : .8)*(.55+.34*lump+.17*fine);
        } else if (edge>1.) discard;
        if (kind==7u) { ink*=.22+.24*fine; rough=.48; }
    }
    vec3 n=normalize(normal+vec3(dFdx(lump),0.,dFdy(lump))*.12);
    Surf s = Surf(ink,n,rough,0.,.83,0.,vec3(0.),-sheen);
    vec3 c = light(s,v_rel,v_n);
    if(sheen>0.) {
        vec3 v=normalize(-v_rel);
        float f=pow(1.-max(.0,dot(v,n)),4.);
        vec3 sky=heavens(reflect(-v,n))*open_to(v_rel+F.cam.xyz,v_n,1700.);
        c+=sky*(.012+.045*f)*sheen;
    }
    if (!printed() && kind>=2u && kind!=7u) c+=vec3(.093,.067,.058)*(1.-age)*max(0.,fine-.63)*3.*smoothstep(.5,.94,edge);
    oColour=finish(c,v_rel); oColour.a=alpha;
}
)GLSL";
