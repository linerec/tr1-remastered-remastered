// Shared between the depth overlay and the curled leaves.
const char* const coverCode=R"GLSL(
layout(binding=111) uniform sampler2D townFloor;
layout(binding=112) uniform sampler2D woodFloor;
layout(binding=113) uniform sampler2DArray levels;
layout(binding=114) uniform sampler2DArray pages;
layout(binding=115) uniform sampler2D marks;
layout(binding=116) uniform sampler2D streetDepth;
layout(location=0) uniform vec4 leafBase; // lower left of the prints, density, blossom
layout(location=1) uniform vec4 season; // brown, pressed, white edges, seconds
layout(location=2) uniform vec4 heap;
layout(location=3) uniform vec4 screen; // lower left and reciprocal extent
vec4 fieldAt(vec2 p) {
    if (p.x<0. || p.y<0. || p.x>=524288. || p.y>=1048576.) return vec4(0.);
    vec2 t=p.yx/524288.;
    return t.x<1. ? textureLod(townFloor,t,0.) : textureLod(woodFloor,t-vec2(1,0),0.);
}
int flagsAt(vec2 p) {
    ivec2 q=ivec2(p.yx/256.);
    float bits=q.x<2048 ? texelFetch(townFloor,q,0).a : texelFetch(woodFloor,q/2-ivec2(1024,0),0).a;
    return int(round(bits*255.));
}
float deckAt(vec2 p) {
    float hill=step(524288.,p.y);
    vec2 t=(p.yx/512.-vec2(1024.*hill,0.)+.5)/1025.;
    return textureLod(levels,vec3(t,hill),0.).r;
}
float disturbed(vec2 p) {
    vec2 t=(p-leafBase.xy)/27776.;
    if (any(greaterThan(abs(t-.5),vec2(.499)))) return 0.;
    return textureLod(marks,t,0.).r;
}
float density(vec4 m) { return mix(m.x,m.y,leafBase.w)*leafBase.z; }
)GLSL";

const char* const bedVS=R"GLSL(
layout(location=0) out vec3 ray;
void main() {
    vec2 q=vec2(gl_VertexID==1 ? 3. : -1.,gl_VertexID==2 ? 3. : -1.);
    gl_Position=vec4(q,0.,1.);
    float z=1./F.proj[2][3];
    vec2 ab=(q-F.proj[2].xy*z)/vec2(F.proj[0][0],F.proj[1][1]);
    ray=(F.row[0].xyz*ab.x+F.row[1].xyz*ab.y+F.row[2].xyz*z)*vec3(1,-1,1);
}
)GLSL";

const char* const twigVS=R"GLSL(
layout(location=4) uniform vec4 blows[72];
layout(location=76) uniform vec4 group_; // square side, mode, height divider, reach
layout(location=0) out vec3 rel;
layout(location=1) out vec2 uv;
layout(location=2) flat out vec4 tint;
layout(location=3) out vec3 leafNormal;
vec2 turn(float a) { return vec2(cos(a),sin(a)); }
void main() {
    int i=gl_InstanceID, mode=int(group_.y), side=int(group_.x);
    bool loose=mode==2, flying=mode==3 || mode==5, mound=mode==4, shade=mode==1;
    gl_Position=vec4(2.,2.,2.,1.);
    vec2 p;
    float lift=0.,tilt=0.,spin=0.,size=1.,occlusion=1.;
    uint key;
    if (flying) {
        int k=mode==5 ? int(group_.z) : i/64;
        vec4 a=blows[k*3],b=blows[k*3+1],d=blows[k*3+2];
        int blade=mode==5 ? 64+i : i%64;
        key=hash(uint(d.w)*7793u+uint(blade));
        if (rnd(key)>d.z*1.6) return;
        float t=min(1.,a.z/a.w),wave=sin(3.14159*t);
        vec2 way=turn(float(blade%12)*.52359878);
        p=a.xy+t*b.z*(b.xy+way*d.y)+way*b.w*(rnd(key+1u)-.5);
        p+=wave*vec2(-way.y,way.x)*sin(t*8.+d.w)*b.w*.42;
        lift=wave*d.x*(.37+.78*rnd(key+2u));
        if (b.w>500.) lift+=d.x*.34*(1.-t)*rnd(key+3u);
        tilt=wave*3.5*sin(t*8.+float(i));
        spin=t*9.;
    } else if (mound) {
        key=hash(uint(i)+7049u);
        vec2 v=turn(rnd(key)*6.2832)*sqrt(rnd(key+1u));
        p=heap.xz+v*vec2(643,541);
        lift=heap.w*pow(max(0.,1.-length(v)),.77)+rnd(key+2u)*42.;
        tilt=dot(v,turn(rnd(key+3u)*6.28))*1.05;
        occlusion=.57+.43*rnd(key+4u);
        size=1.29;
    } else {
        float pitch_=group_.z;
        ivec2 grid=ivec2(floor(F.cam.xz/pitch_))+ivec2(i%side,i/side)-side/2;
        key=hash(uint(grid.x)*773u^uint(grid.y)*15731u);
        p=(vec2(grid)+vec2(rnd(key),rnd(key+1u)))*pitch_;
        vec2 off=p-F.cam.xz;
        float dist=length(off);
        if (dist>group_.w || (!loose && dot(vec3(off.x,0.,off.y),F.row[2].xyz)*F.proj[2][3]<-1350.)) return;
        vec4 m=fieldAt(p);
        float press=disturbed(p), amount=density(m)+press;
        if (loose) {
            if (amount<.18 || season.x>.6 || (leafBase.w==0. && F.leaf.x<.04)) return;
            int flags=flagsAt(p);
            if ((flags & 64)==0 || (leafBase.w>.5 && (flags & 32)==0)) return;
            float t=fract(season.w*(.126+rnd(key+2u)*.16)+rnd(key+3u));
            lift=2600.*(1.-t);
            spin=season.w*2.8+float(i);
            tilt=sin(spin*.73)*1.45;
            p+=turn(spin)*125.+F.breeze.xz*t*F.breeze.w*911.;
        } else {
            if (amount<.014 || rnd(key+2u)>min(1.,amount*1.6)*(1.-smoothstep(group_.w*.68,group_.w,dist))) return;
            float drift=max(0.,m.z*leafBase.z*(1.-leafBase.w)+press);
            float curl=1.-season.y;
            lift=(drift*(41.+111.*rnd(key+4u))+rnd(key+3u)*8.)*curl;
            tilt=(rnd(key+5u)-.5)*(.35+drift*1.7)*curl;
            float crest=sin(dot(p,F.breeze.xz)*.0027-season.w*(2.+F.breeze.w*4.));
            float wave=smoothstep(.72,1.,crest)*smoothstep(.26,.92,F.breeze.w)*curl;
            lift+=wave*33.*rnd(key+14u);
            tilt+=wave*.76;
            occlusion=.69+.31*rnd(key+6u);
            if (shade) {
                if (dist>2850.) return;
                p-=F.sun.xz*(lift+4.)/max(.38,F.sun.y);
                lift=0.; tilt=0.;
            }
        }
    }
    if (p.x<0. || p.y<0. || p.x>=524288. || p.y>=1048576.) return;
    int flag=flagsAt(p);
    float ground=deckAt(p)-(flag>=128 ? 48. : 0.);
    int kind=int(rnd(key+7u)*13.);
    if (kind==6) kind=15;
    if (rnd(key+9u)<.55 && (flag&31)<6) kind=(flag&31)+(rnd(key+8u)<.5 ? 7 : 0);
    if (leafBase.w>.5) kind=rnd(key+8u)<.55 ? 6 : 13;
    float angle=rnd(key+10u)*6.283185+spin;
    vec2 ax=turn(angle),az=vec2(-ax.y,ax.x);
    float span=(20.+rnd(key+11u)*16.)*size*mix(1.,.32,leafBase.w);
    // A fold down the midrib with a curved tip, over the tangent of the ground.
    // Return down the other side of the fold, half a millimetre below.
    bool back=gl_VertexID>=6;
    int v=back ? 11-gl_VertexID : gl_VertexID;
    vec2 q=vec2(float(v/2)-1.,float(v%2)*2.-1.);
    uv=(vec2(kind%4,kind/4)+q*.49+.5)*.25;
    float curl=shade ? 0. : (1.-season.y)*(.09+.24*rnd(key+12u));
    vec2 across=ax*cos(tilt), offset=(across*q.x+az*q.y)*span;
    float slope=deckAt(p+offset)-deckAt(p);
    float up=(sin(tilt)*q.x+curl*abs(q.x)+.12*curl*q.y)*span;
    if (back) { up-=.24; occlusion*=.68; }
    vec3 pos=vec3(p.x+offset.x,ground+slope+(shade ? 2. : 5.)+lift+up,p.y+offset.y);
    rel=pos-F.cam.xyz;
    leafNormal=vec3(-ax.x*(sin(tilt)+q.x*curl),cos(tilt),-ax.y*(sin(tilt)+q.x*curl));
    tint=vec4(ax,occlusion,shade ? 1. : 0.);
    gl_Position=clip_pos(rel);
}
)GLSL";

const char* const lightBase=R"GLSL(
layout(binding=51) uniform sampler2DArrayShadow sunMap;
layout(std430,binding=18) readonly buffer Lanterns { vec4 lights[]; };
layout(std430,binding=19) readonly buffer Squares { uint square[]; };
layout(location=0) out vec4 result;
float sunAt(vec3 rel) {
    for (int i=0;i<3;i++) {
        float r=F.casc[i].w;
        if (r<=0.) continue;
        vec3 q=rel+vec3(0,.001*r,0)-F.casc[i].xyz;
        vec2 uv=vec2(dot(q,F.light[0].xyz),dot(q,F.light[1].xyz))/r;
        if (max(abs(uv.x),abs(uv.y))<.975)
            return texture(sunMap,vec4(.5*uv+.5,float(i),.5-(dot(q,F.light[2].xyz)*.5+r*.00036)/F.light[0].w));
    }
    return 1.;
}
vec3 lampsAt(vec3 p,vec3 n) {
    float on=lit_up();
    if (on<.01) return vec3(0.);
    ivec2 g=clamp(ivec2(p.xz/8192.),ivec2(0),ivec2(127));
    int at=(g.x*128+g.y)*24;
    vec3 sum=vec3(0.);
    for(int i=1;i<=int(square[at]);i++) {
        uint id=square[at+i];
        vec4 a=lights[2u*id],b=lights[2u*id+1u];
        vec3 d=a.xyz-p;
        float l2=dot(d,d);
        if (l2>=a.w*a.w) continue;
        vec3 l=d*inversesqrt(1.+l2);
        float k=1.-l2/(a.w*a.w),cone=b.a<0. ? .58 : smoothstep(.12,.67,l.y);
        sum+=lamp_colour(b.rgb,a.xyz,b.a,id)*abs(b.a)*k*k*cone*max(0.,dot(n,l))/(1.+l2/3610000.);
    }
    return sum*on*2.75;
}
)GLSL";
const char* const lightCode=R"GLSL(
vec3 shadeLeaf(vec3 rel,vec3 rgb,vec3 n,float ao,vec2 grain) {
    vec3 p=F.cam.xyz+rel;
    float d=max(1.,length(rel));
    vec3 sun=F.sun.xyz,eye=-rel/d;
    vec3 sky=mix(vec3(.37,.44,.55),vec3(.022,.029,.05),F.hour.x);
    sky=mix(sky,mix(vec3(.32,.35,.39),vec3(.058,.047,.040),F.hour.x),grey());
    float face=max(0.,dot(n.xz,sun.xz));
    sky=mix(sky,F.fill.rgb+F.side.rgb*face*face*1.6,F.disc.w);
    sky=mix(sky,F.fog.rgb*.82,F.bank.z*sunk(p))*rk_cloud_sky();
    vec3 warm=mix(vec3(1.34,1.20,.98),vec3(1.5,.72,.32),F.hour.y*(1.-.8*grey()));
    warm=mix(warm,F.disc.rgb*1.32,F.disc.w)*max(1.,F.field.y);
    float beam=F.sun.w*(1.-.85*grey());
    sky+=warm*beam*max(0.,sun.y)*vec3(.046,.053,.034);
    if (beam>.001) beam*=sunAt(rel)*fog_sun(p)*(.06+.94*rk_cloud_shade((p+vec3(0,2560,0))/434.));
    vec3 col=rgb*rgb;
    col=mix(col,vec3(dot(col,vec3(.28,.58,.14))),.15*(1.-leafBase.w));
    col=mix(col,vec3(.31,.147,.072)*dot(col,vec3(.7,.9,.4)),season.x*.87);
    col*=1.-.39*min(1.,F.wet.y);
    col=mix(col,vec3(.8,.86,.91),season.z*grain.y);
    vec3 lit=sky*(.65+.37*n.y)+lampsAt(p,n)+warm*beam*(.07+max(0.,dot(n,sun)));
    vec3 c=col*lit*ao;
    if (F.wet.y>.04) {
        float wet=F.wet.y*(1.-.57*grain.x);
        c+=wet*(sky*.19*pow(1.-max(dot(eye,n),0.),4.)+
                      warm*beam*.46*pow(max(0.,dot(reflect(-eye,n),sun)),42.));
    }
    if (F.field.w>0.) {
        c*=F.field.w;
        vec3 low=.22*pow(max(c,0.)/.22,vec3(F.light[2].w));
        c=mix(mix(low,c,smoothstep(vec3(0.),vec3(.22),c)),1.-.468*exp(-2.137*(c-.532)),step(vec3(.532),c));
    }
    float way=air_way(d,2.*F.cam.y+rel.y+5120.,F.thin);
    return mix(c,F.mist.rgb,(1.-air_left(way,F.thin))*F.mist.a);
}
)GLSL";

const char* const bedFS=R"GLSL(
layout(location=0) in vec3 ray;
void main() {
    float z=texelFetch(streetDepth,ivec2(gl_FragCoord.xy-screen.xy),0).r*2.-1.;
    float ahead=F.proj[2][3]*F.proj[3][2]/(z*F.proj[2][3]-F.proj[2][2]);
    vec3 rel=ray*ahead, p=F.cam.xyz+rel;
    vec3 normal=cross(dFdx(rel),dFdy(rel));
    vec2 uv=p.xz*mix(1./944.,1./339.,leafBase.w);
    vec2 dx=dFdx(uv),dy=dFdy(uv);
    if (z>=.9999999 || ahead>48000. || ahead<=0. || normal.y*normal.y<.35*dot(normal,normal)) discard;
    vec4 field=fieldAt(p.xz);
    float a=density(field)+disturbed(p.xz);
    if (a<.004 || abs(p.y-deckAt(p.xz))>136.) discard;
    float page=2.+2.*leafBase.w;
    vec4 ink=textureGrad(pages,vec3(uv,page),dx,dy);
    // Keep the order of whole blades when the filtered colour spans several.
    float cells=max(length(dx),length(dy))*1024.;
    float rank=cells<6. ? texelFetch(pages,ivec3(ivec2(fract(uv)*1024.),int(page)),0).a :
                          mix(ink.a,fract(dot(floor(uv*53.),vec2(.754877,.56984))),.88);
    if (rank<=0. || rank>min(a,1.)*(1.-smoothstep(33500.,48000.,ahead))) discard;
    vec4 relief=textureGrad(pages,vec3(uv,page+1.),dx,dy);
    vec3 n=normalize(normal*sign(normal.y));
    n=normalize(n+vec3(relief.x-.5,0.,relief.y-.5)*(1.8-1.3*season.y));
    float ao=.96-.29*rank;
    if (heap.w>0.) ao*=.43+.57*smoothstep(.44,1.17,length((p.xz-heap.xz)/vec2(643,541)));
    result=vec4(shadeLeaf(rel,ink.rgb,n,ao,relief.zw),1.);
}
)GLSL";

const char* const twigFS=R"GLSL(
layout(location=0) in vec3 rel;
layout(location=1) in vec2 uv;
layout(location=2) flat in vec4 tint;
layout(location=3) in vec3 leafNormal;
void main() {
    vec4 ink=texture(pages,vec3(uv,0.));
    if (ink.a<.49) discard;
    if (tint.w>.5) { result=vec4(0,0,0,.24); return; }
    vec4 relief=texture(pages,vec3(uv,1.));
    vec2 d=mat2(tint.xy,vec2(-tint.y,tint.x))*(relief.xy-.5)*(1.7-season.y);
    vec3 n=normalize(leafNormal+vec3(d.x,0,d.y));
    if (n.y<0.) n=-n;
    result=vec4(shadeLeaf(rel,ink.rgb,n,tint.z,relief.zw),1.);
}
)GLSL";
