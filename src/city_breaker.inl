// Depth-tested triangle strips. Like precip_vs these have no vertex buffers.
namespace trmod { namespace city { namespace glsl {
const char* const shore_vs=R"GLSL(
layout(location=0) uniform vec4 cue;
layout(location=1) uniform vec4 shell;
out vec2 uv_;
out vec4 dye_;
flat out int shape_;
vec3 facePoint(vec3 p,vec2 offset) {
    vec3 side=F.row[0].xyz*vec3(1,-1,1);
    return p+offset.x*side+offset.y*normalize(cross(p-F.cam.xyz/434.,side));
}
vec3 burst(float t,float seed,float i) {
    float a=2.399963*i+seed, y=2.*fract(i*37./161.)-1.;
    vec3 v=vec3(cos(a)*sqrt(1.-y*y),y,sin(a)*sqrt(1.-y*y));
    return v*(1.-exp(-1.06*t))*(19.+15.*rnd(uint(i+seed*77.)))+vec3(-t,-3.45*t*t,0.);
}
float wall(float z) {
    return z<33. ? 331.1+.054*(z-33.) : z<46. ? 332.4+.10*(z-46.) : 332.4+.134*(z-46.);
}
void main() {
    int i=gl_InstanceID, mode=int(cue.x);
    float m=1024./434., id=float(i), t=F.cam.w;
    vec2 q=vec2(gl_VertexID&1,gl_VertexID>>1), xy=q*2.-1.;
    uint k=uint(i)+1u;
    float a=rnd(k), b=rnd(k+23511u), c=rnd(k+1293u);
    vec3 p=vec3(0.);
    shape_=0; uv_=xy; dye_=vec4(0.);
    if (mode==0) {
        // Successive slices normal to the beam, stopped independently by piles.
        vec3 axis=lanternAxis(), side=normalize(cross(axis,vec3(0,1,0))), up=cross(side,axis);
        vec3 eye=F.cam.xyz-lanternOrigin();
        vec3 transverse=cross(axis,normalize(eye));
        float oblique=smoothstep(.04,.5,length(transverse));
        float d=2.+id*3., radius=.94+.054*d;
        float strength=(.09+.37*F.year.y)/radius;
        if (i>=120) {
            // When seen broadside the air between the slices still scatters.
            d=1.+(id-120.+q.y)*6.;
            radius=.94+.054*d;
            p=lanternOrigin()/434.+axis*d+xy.x*radius*normalize(transverse+side*.0001);
            uv_.y=0.;
            strength=(.056+.30*F.year.y)*oblique*(1.-.57*smoothstep(0.,245.,d));
        } else {
            p=lanternOrigin()/434.+axis*d+(side*xy.x+up*xy.y)*radius;
            strength*=1.-.74*oblique;
        }
        dye_=vec4(vec3(.69,.83,1.)*strength*(1.-smoothstep(215.,355.,d))*beaconPower(),0.);
    } else if (mode==1 || mode==2) {
        // A breaker runs along the wall. Each root throws a fan of water
        // with a common impulse. Separate the beads as the fan climbs.
        int root=mode==1 ? i/18 : i/64;
        uint jet=uint(root)*443u+121u;
        float z=24.*(rnd(jet)-.5);
        float v=F.front.w+z/m, shore=-2560./434.+F.coast[0].y;
        float energy=1.-smoothstep(6.5,12.,abs(z));
        float impact=.038*abs(z)+.09*sin(z*1.45)+.12*rnd(jet+4u);
        float age=F.front.z-impact;
        // Three broad pressure peaks, split by the coping and stairs.
        float surge=1.-smoothstep(.54,2.93,min(abs(z+.85),min(abs(z-4.68),abs(z+6.16))));
        float fan=.5+.5*sin(z*2.51+.42*sin(z*1.66));
        float speed=10.38+energy*(.91+3.26*fan+1.7*rnd(jet+1u)+2.15*surge);
        vec2 drift=vec2(-.52-1.33*rnd(jet+2u),2.6*rnd(jet+3u)-.96);
        if (mode==1) {
            // Successive packets have lower pressure. Broad at the foot,
            // just a string of pearls at the top. All edges dissolve.
            float f=float(i%18)/17.;
            float r=max(0.,age-.06-1.87*f*f);
            float dy=speed-3.66*f+.45*(a-.5);
            float y=shore+dy*r-4.905*r*r;
            float dx=.78+.43*b+drift.x*r*r*.66+f*f*(.22+1.4*a);
            p=vec3(wall(v)*m+dx,y,v*m+drift.y*r+.45*(c-.5));
            // Strands remain together during ascent. Near the apex they
            // thin to a spray, with the main impulse reaching above the rail.
            float rope=surge*energy*(1.-smoothstep(1.06,1.93,r))*(.38+.62*fan);
            float width=(.088+.29*f+.086*b)*(.48+.5*energy)+.075*rope;
            float stretch=width+(.054+.033*rope)*abs(dy-9.81*r)+.09*r;
            float d=smoothstep(.02,.3,r)*(1.-smoothstep(1.41,2.64,age));
            d*=min(.96,(.17+.67*smoothstep(.12,.84,f))*(.32+.68*fan)+.48*rope);
            p=facePoint(p,xy*vec2(width,stretch));
            shape_=1;
            dye_=vec4(mix(vec3(.24,.45,.49),vec3(1.),.17+.54*a+.22*fan),d);
        } else {
            // Consecutive drops start on the same path before they fan out.
            float thread=rnd(jet+11u+uint(i%64)/8u);
            float lag=.93*mix(a*a,thread*thread+.088*fract(id*.125),.66);
            float r=max(0.,age-lag);
            float dy=speed+.3+1.98*(mix(b,thread,.46)-.48)-3.1*lag;
            bool mist=(i%64)>=56;
            vec2 along=drift+vec2(c-.5,rnd(k+17u)-.5)*(.78+lag);
            vec2 loc=vec2(wall(v)*m+1.04,v*m);
            float flight=min(1.45,r);
            float gust=max(0.,r-flight);
            if (mist) {
                loc+=vec2(along.x*flight*flight*.72,along.y*flight)+vec2(-6.-3.*c,1.54)*gust;
                p.y=shore+dy*flight-4.905*flight*flight-gust*(1.64+b);
            } else {
                loc+=vec2(along.x*r*r*.85,along.y*r);
                p.y=shore+dy*r-4.905*r*r;
            }
            float opacity=smoothstep(.05,.35,r)*(1.-smoothstep(2.56,4.3,r));
            opacity*=smoothstep(-.47,.04,p.y);
            p.xz=loc;
            float width=.006+.031*pow(rnd(k+41u),3.);
            float stretch=width+.011*abs(dy-9.81*r);
            if (mist) {
                width=.13+.56*b+.51*gust;
                stretch=.75*width;
                opacity*=.024*smoothstep(.83,1.67,r);
            }
            opacity*=smoothstep(.82,2.,length(p-F.cam.xyz/434.))*(.41+.52*fan);
            p=facePoint(p,xy*vec2(width,stretch));
            dye_=vec4(vec3(.86,.94,1.)*opacity,opacity)*(.55+.45*c);
        }
    } else if (mode==3) {
        // Small distress signal at the station.
        float age=F.strand.z, r=age-1.43;
        p=vec3(348.4*m,3.1,124.2*m);
        if (r<0.) {
            p.y+=13.4*max(0.,age-.004*id)/1.43;
            dye_=vec4(vec3(1.,.58,.26)*exp(-.032*id),0.);
        } else {
            float tail=float(i%6)*.042;
            p.y+=13.4;
            p+=burst(max(0.,r-tail),0.,float(i/6))*.29;
            dye_=vec4(vec3(1.,.28,.054)*exp(-tail*8.)*(1.-smoothstep(.74+b,2.62,r))*1.8,0.);
        }
        p=facePoint(p,xy*.22);
    } else if (mode==4) {
        float x=(id+q.x)*3.14159265/128.;
        vec3 pole=-normalize(cue.yzw), right=normalize(cross(pole,vec3(0,1,0))), up=cross(right,pole);
        float a0=.716+xy.y*.029;
        p=F.cam.xyz/434.+590.*(cos(a0)*pole+sin(a0)*(right*cos(x)+up*sin(x)));
        shape_=2; dye_=vec4(vec3(1.),F.strand.y*smoothstep(.04,.5,sin(x)));
    } else if (mode==5) {
        // A bulb under each roof. Same rotation, pivot and scale as city_rides.
        float angle=cue.y+id*.314159265;
        vec3 origin=vec3(cue.z,frontLights[0].p.y,cue.w)/434.;
        p=origin+vec3(.069756*cos(angle),sin(angle),.997564*cos(angle))*17.5;
        p.y-=.61;
        float w=.12+length(p-F.cam.xyz/434.)*.003;
        p=facePoint(p,xy*w);
        dye_=vec4(frontLights[0].rgb*frontPower(0)*2.,0.);
        if (F.front.y<.5) {
            float blink=pow(max(0.,cos(2.2*t)),6.);
            p=facePoint(origin+vec3(2.1,0.,-.147),xy*.48);
            dye_=vec4(1.,.032,.006,0.)*blink*1.86;
        }
    }
    if (mode==6) {
        // Aerated surface trails, advected towards the stern.
        float s=fract(id*.013+t*.43), side=(i&1)==0 ? -1. : 1.;
        vec2 f=vec2(cos(cue.w),sin(cue.w)), r=vec2(-f.y,f.x);
        vec2 x=cue.yz/434.+f*(4.1-18.*s)+r*(.4+1.9*sqrt(s*11.)+.82*(b-.5))*side;
        float y=-5.68+(.21+.93*c)*sin(3.14159*min(1.,s*6.))+.15*sin(11.*s+t*3.);
        p=facePoint(vec3(x.x,y,x.y),xy*(.11+.31*a));
        dye_=vec4(vec3(.76,.88,.96),1.)*(1.-s)*.51;
    } else if (mode==7) {
        p=facePoint(vec3(cue.yzw)/434.,xy*1.46);
        dye_=vec4(1.,.69,.31,0.)*(.84+.16*sin(t*6.));
    }
    if (mode==8) {
        // Wind takes torn-off spume across the road after the heavy water drops.
        float age=max(0.,F.front.z-.75-b);
        float v=F.front.w+(c-.5)*8.+.54*age;
        float y=.17+2.6*exp(-age)*sin(age*3.)+.55*abs(sin(4.3*age+a*2.));
        p=vec3(wall(v)*m-(3.+6.5*a)*age,y,m*v);
        p=facePoint(p,xy*vec2(.022+.085*b,.011+.036*c));
        dye_=vec4(.35,.42,.47,.49)*smoothstep(0.,.5,age)*(1.-smoothstep(1.3,3.3,age));
    }
    if (mode>=9) {
        float age=cue.y, height=cue.z, seed=cue.w;
        int flower=int(seed)&7;
        vec2 wind=F.breeze.xz*(1.1+6.4*F.breeze.w);
        vec3 origin=vec3(F.flash.w,height-5.89,shell.w);
        if (mode==9) {
            // Spent powder drifts through the light of the next salvo.
            float radius=1.-exp(-age*1.14);
            float ang=id*2.4+seed;
            vec3 offset=vec3(cos(ang),2.*c-1.,sin(ang))*radius*(6.+b*31.);
            p=origin+offset;
            p.xz+=wind*age;
            p.y+=age*(.5+a);
            p=facePoint(p,xy*(3.+radius*(7.+10.*c)+age*1.1));
            shape_=3;
            vec3 lamp=vec3(0.);
            for (int j=0;j<4;++j) {
                float d=(p.z-F.flare[j].w)*.013;
                lamp+=F.flare[j].rgb/(1.+d*d);
            }
            float density=(.14+.15*b)*(1.-smoothstep(1.,11.8,age));
            dye_=vec4(vec3(.22,.24,.28)+shell.rgb*.34*exp(-age)+lamp*1.1,density);
        } else if (mode==10) {
            float flight=max(0.,1.86+age-id*.005);
            float f=flight/1.86;
            p=origin;
            p.y-=height*(1.-f)*(1.-.44*f);
            p.z+=sin(f*22.+seed)*.72+sin(f*9.)*1.6;
            p.x+=sin(f*17.)*.82;
            p.xz+=(vec2(a,c)-.5)*id*.026;
            p=facePoint(p,xy*(i==0 ? 3.1 : .37+.47*b));
            dye_=vec4(vec3(1.,.6,.19)*(1.-smoothstep(0.,130.,id))*(.38+b),0.);
            if (flight<=0.) dye_=vec4(0.);
        } else if (i==3360) {
            p=facePoint(origin,xy*(7.+age*26.));
            dye_=vec4((vec3(.84)+shell.rgb)*exp(-6.*age)*2.7,0.);
        } else {
            // A strip follows one star backwards through its own trajectory.
            // The first segment is the live tip. The last holds cooling embers.
            int arm=i/15, part=i%15;
            uint key=uint(arm+int(seed)*503);
            float az=2.399963*float(arm)+seed+.39*rnd(key);
            float y=2.*rnd(key+107u)-1., side=sqrt(1.-y*y);
            vec3 dir=vec3(side*cos(az),y,side*sin(az));
            bool ring=flower==4 && arm<74, gold=flower==2;
            if (ring) {
                az=float(arm)*6.283185/74.;
                dir=vec3(.26*sin(az),.97*sin(az),cos(az));
            }
            float burn=rnd(key+207u), grain=rnd(key+303u);
            float span=gold ? 1.47 : flower==1 ? .98 : flower==3 ? .48 : .26;
            float radius=ring ? 24. : (gold ? 51. : 55.)*(.77+.23*grain);
            float tail=part==0 ? 0. : (float(part-1)+q.y)/14.;
            float delay=tail*span;
            float u=max(0.,age-delay);
            float drag=1.-exp(-u*(gold ? 1.47 : 2.95));
            float fall=gold ? (height-8.)/(15.1+2.2*grain) : 4.9;
            p=origin+dir*radius*drag;
            p.y-=fall*u*u;
            p.xz+=wind*(u-drag*.4)+vec2(a-.5,c-.5)*tail*tail*.63;
            vec3 tangent=dir*radius*(1.-drag)*(gold ? 1.47 : 2.95)-vec3(0.,2.*fall*u,0.);
            vec3 across=normalize(cross(tangent,p-F.cam.xyz/434.)+vec3(.00001));
            float width=(part==0 ? .57 : .51)*(1.-tail*.68)*(.8+.5*burn);
            bool glint=flower==3 && age>.68+burn*.31;
            if (glint) {
                float r=age-.68-burn*.31;
                p+=vec3(a-.5,b-.5,c-.5)*min(1.,r*3.)*11.;
                p=facePoint(p,xy*(.35+1.12*pow(abs(sin(age*22.+id)),9.)));
            } else if (part==0) {
                p=facePoint(p,xy*width*1.67);
            } else {
                p+=across*xy.x*width;
                uv_=vec2(xy.x,0.);
            }
            float end=gold ? 3.9+.66*burn : 1.57+1.34*burn;
            float power=(1.-smoothstep(end*.58,end,age))*(1.-tail)*(1.-tail*.56);
            if (age<delay && part>0) power=0.;
            vec3 star=ring ? vec3(1.,.77,.31) : shell.rgb;
            if (gold) star=mix(star,vec3(1.,.26,.036),tail);
            if (part==0 || glint) star+=vec3(.33,.25,.17);
            if (glint) power*=.14+1.86*pow(abs(sin(age*22.+id)),9.);
            if (gold && part==0) power*=.69;
            if (gold) power*=.42+.58*abs(sin(age*15.+float(arm)));
            dye_=vec4(star*power*(part==0 ? 2.15 : 1.48)*smoothstep(-6.,.2,p.y),0.);
        }
    }
    gl_Position=clip_pos(p*434.-F.cam.xyz);
}
)GLSL";
const char* const shore_fs=R"GLSL(
in vec2 uv_;
in vec4 dye_;
flat in int shape_;
layout(location=0) out vec4 colour_;
float saltNoise(vec2 p) {
    vec2 u=fract(p); u=u*u*(3.-2.*u);
    ivec2 b=ivec2(floor(p));
    uint k=uint(b.x+7919*b.y);
    return mix(mix(rnd(k),rnd(k+1u),u.x),mix(rnd(k+7919u),rnd(k+7920u),u.x),u.y);
}
void main() {
    float f=max(0.,1.-dot(uv_,uv_));
    colour_=dye_*f*f;
    if (shape_==3) {
        vec2 a=uv_*2.7+F.cam.w*.13;
        float noise=.61*saltNoise(a)+.28*saltNoise(a*3.7)+.11*saltNoise(a*11.);
        float d=dye_.a*f*f*(.25+1.45*noise);
        colour_=vec4(dye_.rgb*d,d);
    } else if (shape_==1) {
        float rim=max(0.,1.-dot(uv_,uv_));
        vec2 bead=uv_*vec2(4.7,2.65);
        float grains=.34*saltNoise(bead)+.34*saltNoise(bead*3.1)+.32*saltNoise(bead*9.7);
        float alpha=dye_.a*rim*smoothstep(.13,.74,grains+.19*rim);
        colour_=vec4(dye_.rgb*(.69+.52*grains)*alpha,alpha);
    } else if (shape_==2) {
        vec3 arc=.5+.5*cos(vec3(0.,2.1,4.2)+uv_.y*3.6-1.35);
        colour_=vec4((arc+.15)*(.16*dye_.a*(1.-uv_.y*uv_.y)),0.);
    }
}
)GLSL";
} } }
