// The surf's GLSL (surf.cpp). Metres in the town, y up; the sea's mean level is 0, the grid's corner is (WEST, 0).
#pragma once
namespace trmod::surf_glsl {
// Shared by everything: the swell that comes in. The waves march toward the beach (-x), in sets, and no crest is as long as the bay.
inline const char* const kSwell = R"GLSL(
layout(location=123) uniform vec4 uStand;       // the grid's corner; how far out it stands: it goes with the tide
#define SURF_WEST uStand.x
const float SURF_DX=.1474654378;
const vec2 SURF_N=vec2(784.,1664.);
float srfHash(vec2 p) { uvec2 q=uvec2(ivec2(p)+40000); uint h=q.x*1597334677u^q.y*3812015801u; h^=h>>15; h*=0x2c1b3c6du; h^=h>>12; h*=0x297a2d39u; h^=h>>15; return float(h)/4294967296.; }
float srfNoise(vec2 p) {
    vec2 i=floor(p), f=p-i; f=f*f*(3.-2.*f);
    return mix(mix(srfHash(i),srfHash(i+vec2(1.,0.)),f.x),mix(srfHash(i+vec2(0.,1.)),srfHash(i+vec2(1.,1.)),f.x),f.y);
}
// the sea wall, and 87 metres out from it the grid's end
float surfEnd(float z) {
    const vec2 w[8]=vec2[8](vec2(330.,5.8),vec2(330.4,19.8),vec2(331.1,32.8),vec2(332.4,45.7),vec2(334.,57.6),vec2(335.7,69.5),vec2(338.2,84.3),vec2(340.7,98.1));
    float v=z*434./1024., u=340.7;
    for (int i=1;i<8;++i) if (v<=w[i].y) { u=w[i-1].x+(v-w[i-1].y)*(w[i].x-w[i-1].x)/(w[i].y-w[i-1].y); break; }
    return u*1024./434.+87.+uStand.y;
}
// sea: storm, wind along the shore, wind
float swellAt(float z,float t,vec3 sea) {
    float s=t+z*(.010+.032*sea.y);
    float sets=.70+.33*sin(.104*s+.013*z)+.16*sin(.0613*s-.031*z+1.7);
    float along=.50+.62*srfNoise(vec2(z*.052-s*.021,s*.043))+.42*srfNoise(vec2(z*.125+s*.037+40.,s*.071));
    float ph=1.02*s+.55*sin(.171*s+.4)+2.3*(srfNoise(vec2(z*.036+7.,s*.031))-.5)+1.5*(srfNoise(vec2(z*.092-13.,s*.057))-.5);
    float a=exp(2.5*(cos(ph)-1.))-.262;
    float b=exp(1.6*(cos(1.63*s+z*.13+1.9*sin(.071*s))-1.))-.363;
    return mix(.74+.36*sea.z,1.95,sea.x)*sets*along*(a+.24*b);
}
)GLSL";

// Saint-Venant, second order: surface, depth and flow with sloped cells (MC limiter), the bed as Audusse has it (a lake at rest stays at
// rest, a dry step stays dry), HLL with its contact, Hancock's half step within each cell.
inline const char* const kStep = R"GLSL(
layout(local_size_x=16,local_size_y=8) in;
layout(binding=134) uniform sampler2D tNow;     // h, hu, hv, h*stir
layout(binding=129) uniform sampler2D tBed;     // bed (10 a wall), what is seen of it, cells to the open end
layout(binding=0,rgba32f) writeonly uniform image2D uNext;
layout(location=0) uniform vec4 uGo;            // dt, -, time, level
layout(location=1) uniform vec4 uSea;           // storm, along, wind, kicks
layout(location=2) uniform vec4 uKick[32];      // x, z (cells), vx, vz (their strength in them)
const float G=9.81;
struct Cell { float h,e,k; vec2 v; bool wall; };
Cell cell(ivec2 p) {
    Cell c; vec4 q=texelFetch(tNow,clamp(p,ivec2(0),ivec2(SURF_N)-1),0); float b=texelFetch(tBed,clamp(p,ivec2(0),ivec2(SURF_N)-1),0).r;
    c.wall=b>8. || any(lessThan(p,ivec2(0))) || any(greaterThanEqual(p,ivec2(SURF_N)));
    c.h=c.wall ? 0. : q.x; float i=c.h>6e-4 ? 1./c.h : 0.; c.v=q.yz*i; c.k=q.w*i; c.e=b+c.h; return c;
}
float mc(float a,float b) { return a*b<=0. ? 0. : sign(a)*min(min(2.*abs(a),2.*abs(b)),.5*abs(a+b)); }
struct Side { float h,e,k; vec2 v; };
void sides(Cell a,Cell b,Cell c,out Side l,out Side r) {
    float dh=0.,de=0.,dk=0.; vec2 dv=vec2(0.);
    if (!a.wall && !c.wall && min(a.h,min(b.h,c.h))>.012) {
        dh=mc(b.h-a.h,c.h-b.h); de=mc(b.e-a.e,c.e-b.e); dk=mc(b.k-a.k,c.k-b.k);
        dv=vec2(mc(b.v.x-a.v.x,c.v.x-b.v.x),mc(b.v.y-a.v.y,c.v.y-b.v.y));
    }
    float t=.5*uGo.x/SURF_DX, gone=t*(b.v.x*dh+b.h*dv.x); vec2 slow=t*vec2(b.v.x*dv.x+G*de,b.v.x*dv.y); b.h=max(0.,b.h-gone); b.e-=gone; b.v-=slow; b.k-=t*b.v.x*dk; dh=clamp(dh,-2.*b.h,2.*b.h);
    l=Side(b.h-.5*dh,b.e-.5*de,b.k-.5*dk,b.v-.5*dv); r=Side(b.h+.5*dh,b.e+.5*de,b.k+.5*dk,b.v+.5*dv);
}
// across a face, v.x through it: water, thrust, the flow along, stir
vec4 face(Side l,Side r,bool wl,bool wr,out float hl,out float hr) {
    if (wr) { r=l; r.v.x=-l.v.x; } if (wl) { l=r; l.v.x=-r.v.x; }
    float zl=l.e-l.h, zr=r.e-r.h, z=max(zl,zr); hl=max(0.,l.e-z); hr=max(0.,r.e-z);
    if (max(hl,hr)<1e-5) return vec4(0.);
    float cl=sqrt(G*hl), cr=sqrt(G*hr), ul=l.v.x, ur=r.v.x;
    float a=hl<1e-5 ? ur-2.*cr : min(ul-cl,ur-cr), b=hr<1e-5 ? ul+2.*cl : max(ul+cl,ur+cr); a=min(a,0.); b=max(b,0.);
    float w=1./max(b-a,1e-4), ql=hl*ul, qr=hr*ur;
    float q=(b*ql-a*qr+a*b*(hr-hl))*w, m=(b*(ql*ul+.5*G*hl*hl)-a*(qr*ur+.5*G*hr*hr)+a*b*(qr-ql))*w;
    return vec4(q,m,q>0. ? q*l.v.y : q*r.v.y,q>0. ? q*l.k : q*r.k);
}
vec4 along(Cell a,Cell b,Cell c,Cell d,Cell e,out float squeeze) {
    Side bl,br,cl,cr,dl,dr; sides(a,b,c,bl,br); sides(b,c,d,cl,cr); sides(c,d,e,dl,dr);
    float l0,r0,l1,r1; vec4 w=face(br,cl,b.wall,false,l0,r0), f=face(cr,dl,false,d.wall,l1,r1);
    w.y+=.5*G*(cl.h*cl.h-r0*r0); f.y+=.5*G*(cr.h*cr.h-l1*l1);
    vec4 o=w-f; o.y+=.5*G*(cl.h+cr.h)*((cl.e-cl.h)-(cr.e-cr.h));
    squeeze=((b.wall ? c.v.x : b.v.x)-(d.wall ? c.v.x : d.v.x))*.5/SURF_DX; return o/SURF_DX;
}
Cell turned(Cell c) { c.v=c.v.yx; return c; }
void main() {
    ivec2 p=ivec2(gl_GlobalInvocationID.xy); vec3 bed=texelFetch(tBed,p,0).rgb; float dt=uGo.x;
    if (bed.r>8.) { imageStore(uNext,p,vec4(0.)); return; }
    if (bed.b<1.5) {                                                                                    // the open end: what comes in, and what goes out goes out
        ivec2 q=ivec2(p.x+int(bed.b)-3,p.y); vec4 n=texelFetch(tNow,q,0); float hb=texelFetch(tBed,q,0).r, u=n.x>1e-3 ? n.y/n.x : 0.;
        float z=(float(p.y)+.5)*SURF_DX, rise=swellAt(z,uGo.z,uSea.xyz), still=uGo.w-bed.r;
        float in_=2.*sqrt(G*still)-4.*sqrt(G*max(.05,still+rise)), out_=u+2.*sqrt(G*max(0.,n.x+hb-bed.r));
        float c=clamp(.25*(out_-in_),.2,9.), v=clamp(.5*(out_+in_),-5.,5.), h=c*c/G;
        imageStore(uNext,p,vec4(h,h*v,v<0. ? -h*v*uSea.y*.12 : 0.,0.)); return;
    }
    Cell c=cell(p), w1=cell(p-ivec2(1,0)), e1=cell(p+ivec2(1,0)), s1=cell(p-ivec2(0,1)), n1=cell(p+ivec2(0,1));
    vec4 now=texelFetch(tNow,p,0);
    if (c.h+w1.h+e1.h+s1.h+n1.h<=0.) { imageStore(uNext,p,vec4(0.)); return; }
    float qx,qy; vec4 dx=along(cell(p-ivec2(2,0)),w1,c,e1,cell(p+ivec2(2,0)),qx);
    vec4 dy=along(turned(cell(p-ivec2(0,2))),turned(s1),turned(c),turned(n1),turned(cell(p+ivec2(0,2))),qy).xzyw;
    vec4 q=now+dt*(dx+dy);
    q.x=max(0.,q.x);
    if (q.x<6e-4) q.yzw=vec3(0.);
    else {
        vec2 v=q.yz/q.x; float s=length(v); v/=max(1.,s/6.5); v/=1.+dt*G*.00036*s/pow(q.x,1.3333);
        float k=q.w/q.x, tight=qx+qy;
        k+=dt*7.*smoothstep(.9,3.6,tight)*smoothstep(.12,.9,s)*(1.-k); k*=exp(-dt*.42);
        for (int i=0;i<int(uSea.w);++i) { vec2 d=vec2(p)+.5-uKick[i].xy; float n=dot(d,d); if (n<16.) { float g=exp(-n*.35); v+=g*(uKick[i].zw*.35+d*.5*length(uKick[i].zw)*.3); k=min(1.,k+g*.12*length(uKick[i].zw)); } }
        q.yz=v*q.x; q.w=clamp(k,0.,1.)*q.x; q.x=max(0.,q.x-(q.x<.03 ? dt*.00016 : 0.));
    }
    imageStore(uNext,p,q);
}
)GLSL";

// What is to be seen of it. The water carried on a cell under the sand it runs up on (a signed depth: its zero is the water's edge, to the
// centimetre), and the breakers: where a front stands steep it breaks, and how long already travels along with it.
inline const char* const kSkin = R"GLSL(
layout(local_size_x=16,local_size_y=8) in;
layout(binding=134) uniform sampler2D tNow;
layout(binding=129) uniform sampler2D tBed;
layout(binding=130) uniform sampler2D tWas;                       // foam, stir, breaking, for how long
layout(binding=0,rgba16f) writeonly uniform image2D uTop;         // surface, signed depth, flow
layout(binding=1,rgba16f) writeonly uniform image2D uSkin;
layout(location=0) uniform vec4 uGo;
vec2 top(ivec2 p) { p=clamp(p,ivec2(0),ivec2(SURF_N)-1); float h=texelFetch(tNow,p,0).x; return vec2(texelFetch(tBed,p,0).g+h,h); }
void main() {
    ivec2 p=ivec2(gl_GlobalInvocationID.xy); vec4 q=texelFetch(tNow,p,0); vec3 bed=texelFetch(tBed,p,0).rgb; float dt=uGo.x, h=q.x;
    vec2 v=h>6e-4 ? q.yz/h : vec2(0.); float k=h>6e-4 ? q.w/h : 0., surface=bed.g+h;
    if (h<.002) {
        float n=0., e=0.; vec2 u=vec2(0.);
        for (int i=0;i<9;++i) { ivec2 o=p+ivec2(i%3-1,i/3-1); if (any(lessThan(o,ivec2(0))) || any(greaterThanEqual(o,ivec2(SURF_N)))) continue; vec4 a=texelFetch(tNow,o,0); if (a.x>.002) { n+=1.; e+=texelFetch(tBed,o,0).g+a.x; u+=a.yz/a.x; } }
        if (n>0.) { surface=e/n; v=u/n; h=bed.r>8. ? .02 : min(-.0005,surface-bed.g); if (bed.r<=8.) surface=min(surface,bed.g+.02); } else { h=-.03; surface=bed.g; }
    }
    // the front: how steep, how high, over two cells to either side
    vec2 d=normalize(vec2(-1.,0.)+.45*v/(length(v)+.35)); float behind=0., before=0., ahead=0.;
    vec2 a=top(p-ivec2(round(d*1.5))), b=top(p+ivec2(round(d*1.5))), f=top(p-ivec2(round(d*4.))), g=top(p+ivec2(round(d*4.)));
    float steep=a.y>.004 && b.y>.004 ? (a.x-b.x)/(3.*SURF_DX) : a.y>.004 ? min(.6,a.y/(1.5*SURF_DX)) : 0., high=max(0.,f.x-g.x);
    float z_=float(p.y)*SURF_DX, tall=smoothstep(.10,.55,high), some=srfNoise(vec2(z_*.13-uGo.z*.06,uGo.z*.045))*.65+srfNoise(vec2(z_*.41+uGo.z*.05,uGo.z*.09+5.))*.35;
    float now=smoothstep(.17,.42,steep-.16*(1.-smoothstep(.30,.62,some+.35*tall)))*smoothstep(.05,.16,high);
    float c=length(v)*.4+sqrt(9.81*max(h,.03)); vec2 uv=(vec2(p)+.5-d*c*dt/SURF_DX)/SURF_N; vec4 was=textureLod(tWas,uv,0.);
    vec4 moved=textureLod(tWas,(vec2(p)+.5-v*dt/SURF_DX)/SURF_N,0.);
    float e=max(now,was.z*exp(-dt*2.3)), age=was.z>.06 ? was.w+dt : 0.; if (e<.02) { e=0.; age=0.; }
    float foam=max(max(k*k*.62,.92*e*smoothstep(.12,.5,age)),moved.x*exp(-dt*(.17+2.1*smoothstep(.20,.70,moved.x)+.16*smoothstep(.0,.03,.03-h))));
    if (h<=0.) foam=was.x*exp(-dt*.6);
    imageStore(uTop,p,vec4(surface,h,v)); imageStore(uSkin,p,vec4(clamp(foam,0.,1.),k,e,min(age,20.)));
}
)GLSL";

// The strip goes out with the ebb and comes in with the flood, by whole cells. Its bed is cut out of the wide one: walls stay walls, and
// toward its open end the ground goes on down to where it is deep enough for a wave to come in.
inline const char* const kLay = R"GLSL(
layout(local_size_x=16,local_size_y=8) in;
layout(binding=134) uniform sampler2D tWide;    // the ground; over .5 where something solid stands
layout(binding=0,rgba32f) writeonly uniform image2D uBed;
layout(location=0) uniform vec4 uGo;            // cells from the wide one's corner, -, -, level
void main() {
    ivec2 p=ivec2(gl_GlobalInvocationID.xy); float out_=(surfEnd((float(p.y)+.5)*SURF_DX)-SURF_WEST)/SURF_DX, d=(float(p.x)-out_)*SURF_DX+30.;
    vec2 w=texelFetch(tWide,ivec2(min(p.x+int(uGo.x),textureSize(tWide,0).x-1),p.y),0).rg; float seen=w.r, b=seen;
    if (d>=0.) b=seen=max(min(w.r,uGo.w-3.3),w.r-d/13.); else if (w.g>.5) b=10.;
    imageStore(uBed,p,vec4(b,seen,max(0.,out_-float(p.x)),0.));
}
)GLSL";
// What is on it stays where it is in the town. Water keeps its surface where the ground under it has been laid anew.
inline const char* const kSlide = R"GLSL(
layout(local_size_x=16,local_size_y=8) in;
layout(binding=134) uniform sampler2D tOld;
layout(binding=129) uniform sampler2D tBed;     // the new one
layout(binding=130) uniform sampler2D tWas;     // the old one
layout(binding=0) writeonly uniform image2D uNew;
layout(location=0) uniform vec4 uGo;            // cells, water or what lies on it, -, level
void main() {
    ivec2 p=ivec2(gl_GlobalInvocationID.xy), size=textureSize(tOld,0), o=p+ivec2(int(uGo.x),0); bool in_=o.x>=0 && o.x<size.x; vec4 v=in_ ? texelFetch(tOld,o,0) : vec4(0.);
    if (uGo.y>.5) {
        float b=texelFetch(tBed,p,0).r, was=in_ ? texelFetch(tWas,o,0).r : 0.;
        if (b>8.) v=vec4(0.);
        else if (o.x>=size.x || was>8.) v=vec4(max(0.,uGo.w-b),0.,0.,0.);
        else if (v.x>1e-4) { float h=max(0.,was+v.x-b); v*=h/v.x; }
    }
    imageStore(uNew,p,v);
}
)GLSL";

// The town's own two fields (swash_read.inl), and what the processor reads of them.
// The sea sparkle (sea_glow.h): what is stirred flashes, tires, and rests. In the water it rides along; on the wet sand it stays where a boot
// or the last of a wave has pressed it.
inline const char* const kShine = R"GLSL(
layout(local_size_x=16,local_size_y=8) in;
layout(binding=134) uniform sampler2D tNow;
layout(binding=129) uniform sampler2D tBed;
layout(binding=130) uniform sampler2D tNew;        // the skin as it is now: foam, stir, breaking, for how long
layout(binding=135) uniform sampler2D tWas;        // light, how tired
layout(binding=0,rg16f) writeonly uniform image2D uTo;
layout(location=0) uniform vec4 uGo;
layout(location=1) uniform vec4 uHow;              // how many kicks, touches; how thick the water is with them; -
layout(location=2) uniform vec4 uKick[32];         // x, z (cells), vx, vz
layout(location=34) uniform vec4 uTouch[16];       // x, z (cells), power, seconds since
vec3 at(ivec2 p) { p=clamp(p,ivec2(0),ivec2(SURF_N)-1); vec4 q=texelFetch(tNow,p,0); return q.x>8e-4 ? vec3(q.yz/q.x,q.x) : vec3(0.); }
void main() {
    ivec2 p=ivec2(gl_GlobalInvocationID.xy); float dt=uGo.x; vec3 a=at(p), l=at(p-ivec2(1,0)), r=at(p+ivec2(1,0)), u=at(p-ivec2(0,1)), d=at(p+ivec2(0,1)); vec4 k=texelFetch(tNew,p,0);
    bool wet=a.z>.0015; vec2 v=a.xy; vec4 was=textureLod(tWas,(vec2(p)+.5-v*dt/SURF_DX)/SURF_N,0.);
    float speed=length(v), shear=(length(r.xy-l.xy)+length(d.xy-u.xy))/(2.*SURF_DX), dry=float(l.z<=0.)+float(r.z<=0.)+float(u.z<=0.)+float(d.z<=0.);
    float ex=0.;
    if (wet) {
        ex=1.15*smoothstep(.12,.85,k.z)+.55*smoothstep(.10,.60,k.y)+.40*smoothstep(1.6,6.5,shear)*smoothstep(.3,1.2,speed);
        ex=max(ex,1.05*smoothstep(.10,.60,speed)*(1.-smoothstep(.015,.06,a.z))*min(1.,dry));            // the running edge
        ex=max(ex,.34*smoothstep(.35,1.5,speed)*(1.-smoothstep(.04,.28,a.z)));                          // and the thin water behind it
    }
    float fresh=1.-.80*was.y;
    ex=max(ex*fresh,.13*smoothstep(.08,.50,k.x));                                                   // the bubbles of the foam go on bursting
    for (int i=0;i<int(uHow.x);++i) { vec2 o=(vec2(p)+.5-uKick[i].xy)*SURF_DX; float n=dot(o,o); if (wet && n<.5) ex=max(ex,1.3*exp(-n/.030)*min(1.,.35+length(uKick[i].zw))); }
    for (int i=0;i<int(uHow.y);++i) {                                                                  // a tread: a flash that runs outward
        vec2 o=(vec2(p)+.5-uTouch[i].xy)*SURF_DX; float n=length(o), t=uTouch[i].w, ring=(n-.10-.62*(1.-exp(-t*3.2)))/.085;
        ex=max(ex,uTouch[i].z*(1.25*exp(-n*n/.030)*exp(-t*1.7)+1.15*exp(-ring*ring)*exp(-t*2.6))); }
    float L=was.x, to=min(1.4,ex); L=to>L ? L+(to-L)*(1.-exp(-dt*16.)) : max(to,L*exp(-dt*(wet ? 1.45 : .42)));
    float tired=clamp(was.y+dt*(ex*.22-.055),0.,1.);
    imageStore(uTo,p,vec4(L,tired,0.,0.));
}
)GLSL";
// Its light on what stands and lies near: the wet sand, her legs, posts, whoever wades. Read from the picture as it is before the water is laid over it.
inline const char* const kShoreVs = R"GLSL(
out vec2 uv_;
void main() { vec2 c=vec2(gl_VertexID&1,gl_VertexID>>1)*2.; uv_=c; gl_Position=vec4(c*2.-1.,0.,1.); }
)GLSL";
inline const char* const kShoreFs = R"GLSL(
in vec2 uv_; out vec4 fragColor;
layout(binding=135) uniform sampler2D tGlow;
layout(binding=128) uniform sampler2D tTop;
layout(binding=136) uniform sampler2D tDeep;
layout(binding=137) uniform sampler2D tSeen;
layout(location=0) uniform vec4 uRow[3];           // the camera's axes in the town, its place in w (metres; y down)
layout(location=3) uniform mat4 uBack;             // the projection undone
layout(location=7) uniform vec4 uHow;              // strength, seconds, the still water, encode
layout(location=8) uniform vec4 uHaze;             // clear, power
vec4 rnd4(vec2 p) { vec4 q=fract(vec4(p.xyx,p.y)*vec4(.1031,.1030,.0973,.1099)); q+=dot(q,q.wzxy+33.33); return fract((q.xxyz+q.yzzw)*q.zywx); }
float cells(vec2 p,float t,float much) {
    float s=0., px=.65*max(length(dFdx(p)),length(dFdy(p)));
    for (int i=0;i<3;++i) { float size=i==0 ? .034 : i==1 ? .083 : .21, rad=i==0 ? .0016 : i==1 ? .0026 : .0044; vec2 q=p/size+float(i)*13.7, c=floor(q), f=fract(q)-.5; vec4 r=rnd4(c);
        float R=max(rad,px)/size, ph=fract(t*(.7+1.6*r.w)+r.z*9.), on=smoothstep(0.,.25,much*1.35-r.z); f-=(r.xy-.5)*.6;
        s+=on*smoothstep(0.,.05,ph)*exp(-ph*4.5)*exp(-dot(f,f)/(R*R))*min(1.,rad*rad*5./(max(rad,px)*max(rad,px))); }
    return s;
}
void main() {
    float d=textureLod(tDeep,uv_,0.).r; if (d>=.9999999) discard;
    vec4 e=uBack*vec4(uv_*2.-1.,d*2.-1.,1.); vec3 v=e.xyz/(e.w*434.); float far_=length(v); if (far_>140.) discard;
    vec3 q=uRow[0].xyz*v.x+uRow[1].xyz*v.y+uRow[2].xyz*v.z+vec3(uRow[0].w,uRow[1].w,uRow[2].w); vec2 p=q.xz; float up=-q.y;    // metres in the town
    vec2 w=(p-vec2(SURF_WEST,0.))/(SURF_DX*SURF_N); if (any(lessThan(w,vec2(-.02))) || any(greaterThan(w,vec2(1.02)))) discard;
    vec4 top=textureLod(tTop,w,0.); float over=up-max(top.x,uHow.z-.6); if (over>4.) discard;
    vec3 n=normalize(cross(dFdx(q),dFdy(q))); if (dot(n,q-vec3(uRow[0].w,uRow[1].w,uRow[2].w))>0.) n=-n; if (any(isnan(n))) n=vec3(0.,-1.,0.);
    float h=max(over,0.), g2=textureLod(tGlow,w,2.).r, g3=textureLod(tGlow,w,3.5).r, g5=textureLod(tGlow,w,5.).r, g6=textureLod(tGlow,w,6.4).r;
    vec2 k=1./(SURF_DX*SURF_N); vec2 toward=vec2(textureLod(tGlow,w+vec2(1.6,0.)*k,3.5).r-textureLod(tGlow,w-vec2(1.6,0.)*k,3.5).r,textureLod(tGlow,w+vec2(0.,1.6)*k,3.5).r-textureLod(tGlow,w-vec2(0.,1.6)*k,3.5).r);
    vec3 from=normalize(vec3(toward.x*3.,.28+.5*g3,toward.y*3.)+1e-4);                                            // y down: it comes from below, and from where there is more
    float facing=mix(.40,1.,clamp(.5+.6*dot(n,from),0.,1.)), flat_=smoothstep(.55,.9,-n.y);
    float light=(g2*.32*exp(-h*7.)+g3*.62*exp(-h*2.4)+g5*1.05*exp(-h*.95)+g6*1.1*exp(-h*.45))*facing;
    vec3 c=textureLod(tSeen,uv_,0.).rgb; if (uHow.w>.5) c=pow(c,vec3(2.2)); float m=max(max(c.r,c.g),max(c.b,1e-4)); vec3 own=mix(vec3(.30,.27,.22),c/m*.42,.55);
    vec3 col=own*light*vec3(.010,.34,.95)*.85;
    // the wave that comes stands upside down in the wet sand before it
    if (flat_>0. && over<.08) {
        vec3 ray=normalize(q-vec3(uRow[0].w,uRow[1].w,uRow[2].w)); vec2 go=normalize(ray.xz+1e-4); float up_=max(.02,abs(ray.y)/max(length(ray.xz),.05)), F=.03+.97*pow(1.-clamp(-dot(ray,n),0.,1.),5.), s=0.;
        for (int i=0;i<7;++i) { float s_=.35*pow(1.7,float(i)); s+=textureLod(tGlow,w+go*s_*k,1.+.4*float(i)).r*(1.-smoothstep(.10,.62,s_*up_)); }
        float low=smoothstep(.75,.12,up-uHow.z); col+=vec3(.004,.17,.55)*s*F*flat_*low*.55;
    }
    // on the wet sand itself they lie as grains of light, and go out one after the other
    float here=textureLod(tGlow,w,0.).r; if (top.y<=.004 && flat_>0. && over<.06) { float s=cells(p,uHow.y,here); col+=flat_*(s*vec3(.16,.75,1.05)*(.6+here)+here*here*vec3(.001,.030,.11)); }
    col*=uHow.x*exp(-pow(far_*434./uHaze.x,uHaze.y)); if (uHow.w>.5) col=pow(max(col,vec3(0.)),vec3(1./2.2))*.6;
    fragColor=vec4(col,0.);
}
)GLSL";
inline const char* const kTown = R"GLSL(
layout(local_size_x=16,local_size_y=8) in;
layout(binding=134) uniform sampler2D tNow;
layout(binding=129) uniform sampler2D tBed;
layout(binding=0,rg16f) uniform image2D uWet;                     // film, damp
layout(binding=1,rgba16) writeonly uniform image2DArray uField;
layout(binding=2,rgba8) writeonly uniform image2DArray uSpume;
layout(std430,binding=40) writeonly buffer Back { uint back[]; };
layout(location=0) uniform vec4 uGo;
layout(location=1) uniform vec4 uTo;            // which third of the buffer; under nought: none is free
void main() {
    ivec2 p=ivec2(gl_GlobalInvocationID.xy); vec4 q=vec4(0.); float bed=0.;
    for (int i=0;i<4;++i) { ivec2 o=2*p+ivec2(i&1,i>>1); q+=.25*texelFetch(tNow,o,0); bed+=.25*texelFetch(tBed,o,0).g; }
    float h=q.x, i=h>6e-4 ? 1./h : 0.; vec2 v=q.yz*i; float k=q.w*i;
    vec2 wet=imageLoad(uWet,p).rg; float now=clamp(h*333.,0.,1.); wet=max(vec2(now),wet-uGo.x/vec2(6.,175.)); imageStore(uWet,p,vec4(wet,0.,0.));
    float edge=min(1.,min(float(p.y),831.-float(p.y))*2.*SURF_DX/6.); vec4 f=vec4(h/10.,(bed+h+5.)/12.,(v*5400.+32768.)/65535.), s=vec4(clamp(k*k*1.3,0.,1.),wet,edge);
    for (int l=0;l<2;++l) { imageStore(uField,ivec3(p,l),f); imageStore(uSpume,ivec3(p,l),s); }
    if (uTo.x<-.5) return;
    uint at=3u*(uint(uTo.x)*239616u+uint(p.y*288+p.x)); back[at]=packUnorm2x16(f.xy); back[at+1u]=packUnorm2x16(f.zw); back[at+2u]=packUnorm4x8(vec4(s.xyz,k));
}
)GLSL";

// Rafts of bubbles. They are born where water breaks as long as the plan shows room for them, ride on the flow, draw together where many
// are (as bubbles do), are left on the sand when the water goes, and burst.
inline const char* const kRafts = R"GLSL(
layout(local_size_x=64) in;
struct Raft { vec2 at; float life,size; };
layout(std430,binding=41) buffer Rafts { Raft raft[]; };
layout(binding=128) uniform sampler2D tTop;
layout(binding=130) uniform sampler2D tSkin;
layout(binding=131) uniform sampler2D tLather;
layout(location=0) uniform vec4 uGo;           // dt, picture, how many
layout(location=1) uniform vec4 uWin;          // the plan's corner, its width, one over it
uint seed; float rnd() { seed=seed*747796405u+2891336453u; uint w=((seed>>((seed>>28u)+4u))^seed)*277803737u; return float((w>>22u)^w)/4294967296.; }
vec2 uvOf(vec2 p) { return (p-vec2(SURF_WEST,0.))/(SURF_DX*SURF_N); }
void main() {
    uint id=gl_GlobalInvocationID.x; if (id>=uint(uGo.z)) return; Raft r=raft[id]; float dt=uGo.x; seed=id*1973u+uint(uGo.y)*9277u+13u; rnd();
    vec2 w=(r.at-uWin.xy)*uWin.w;
    if (r.life<=0. || any(greaterThan(abs(w-.5),vec2(.5)))) {
        r.life=0.;
        for (int i=0;i<4;++i) {
            vec2 u=vec2(rnd(),rnd()), p=uWin.xy+u*uWin.z, q=uvOf(p); if (any(greaterThan(abs(q-.5),vec2(.499)))) continue;
            vec4 s=textureLod(tSkin,q,0.), t=textureLod(tTop,q,0.); if (t.y<.003) continue;
            float want=2.7*max(s.z*smoothstep(.08,.45,s.w),.62*s.y*s.y), there=textureLod(tLather,u,1.).r; if (want<.25 || there>=want) continue;
            r.at=p; r.life=1.2+13.*pow(rnd(),3.4); r.size=.05+.15*pow(rnd(),2.); break;
        }
    } else {
        vec4 t=textureLod(tTop,uvOf(r.at),0.);
        if (t.y>.0025) {
            vec4 s=textureLod(tSkin,uvOf(r.at),0.); vec2 v=t.zw*1.05;
            float e=2.*uWin.w*.03, l=2.; vec2 g=vec2(textureLod(tLather,w+vec2(e,0.),l).r-textureLod(tLather,w-vec2(e,0.),l).r,textureLod(tLather,w+vec2(0.,e),l).r-textureLod(tLather,w-vec2(0.,e),l).r);
            float here=textureLod(tLather,w,0.).r; v+=clamp(g,vec2(-1.),vec2(1.))*.11*(here>2.2 ? -1. : 1.)*(1.-s.y);
            float a=6.2831853*rnd(); v+=vec2(cos(a),sin(a))*(.05+1.1*s.y)*sqrt(rnd());
            vec2 to=r.at+v*dt; if (textureLod(tTop,uvOf(to),0.).y>.0015) r.at=to; else r.at+=v*dt*.12;
            r.life-=dt*(.55+.5*float(here<.5)+1.4*smoothstep(1.2,2.2,here)*(1.-s.z));
        } else r.life-=dt*2.3;
    }
    raft[id]=r;
}
)GLSL";
inline const char* const kLatherVs = R"GLSL(
struct Raft { vec2 at; float life,size; };
layout(std430,binding=41) readonly buffer Rafts { Raft raft[]; };
layout(location=1) uniform vec4 uWin;
flat out vec3 v_;
void main() {
    Raft r=raft[gl_VertexID]; gl_Position=vec4(2.,2.,2.,1.); gl_PointSize=1.; v_=vec3(0.); if (r.life<=0.) return;
    gl_Position=vec4((r.at-uWin.xy)*uWin.w*2.-1.,0.,1.); gl_PointSize=max(2.,r.size*uWin.w*2048.*1.3);
    v_=vec3(smoothstep(0.,1.6,r.life)*1.15,float(gl_VertexID%97)*.61,r.size);
}
)GLSL";
inline const char* const kLatherFs = R"GLSL(
flat in vec3 v_; out vec4 o;
void main() { vec2 q=gl_PointCoord*2.-1.; float a=atan(q.y,q.x), r=length(q)*(1.+.16*sin(a*3.+v_.y)+.1*sin(a*5.+v_.y*2.3)); o=vec4(v_.x*(1.-smoothstep(.45,1.,r))); }
)GLSL";

// Spray: drops and the mist of drops, thrown from where a wave breaks, falling and drifting.
inline const char* const kFling = R"GLSL(
layout(local_size_x=64) in;
struct Drop { vec4 at,way; };                  // metres, y up, life; its way, size (over .5: mist)
layout(std430,binding=42) buffer Drops { Drop drop[]; };
layout(binding=128) uniform sampler2D tTop;
layout(binding=130) uniform sampler2D tSkin;
layout(location=0) uniform vec4 uGo;
layout(location=1) uniform vec4 uWin;
layout(location=2) uniform vec4 uWind;         // whither (x, z), how hard
uint seed; float rnd() { seed=seed*747796405u+2891336453u; uint w=((seed>>((seed>>28u)+4u))^seed)*277803737u; return float((w>>22u)^w)/4294967296.; }
vec2 uvOf(vec2 p) { return (p-vec2(SURF_WEST,0.))/(SURF_DX*SURF_N); }
void main() {
    uint id=gl_GlobalInvocationID.x; if (id>=uint(uGo.z)) return; Drop d=drop[id]; float dt=uGo.x; seed=id*2711u+uint(uGo.y)*7919u+5u; rnd();
    if (d.at.w<=0.) {
        for (int i=0;i<3;++i) {
            vec2 p=uWin.xy+vec2(rnd(),rnd())*uWin.z, q=uvOf(p); if (any(greaterThan(abs(q-.5),vec2(.499)))) continue;
            vec4 s=textureLod(tSkin,q,0.), t=textureLod(tTop,q,0.); float fresh=s.z*smoothstep(.02,.12,s.w)*(1.-smoothstep(.7,1.9,s.w));
            if (t.y<.05 || rnd()>fresh*.55+.06*s.z*s.y) continue;
            vec2 way=normalize(vec2(-1.,0.)+.4*t.zw/(length(t.zw)+.3)); float c=sqrt(9.81*max(t.y,.1)), k=pow(rnd(),1.7);
            bool mist=rnd()<.34; vec2 side=vec2(-way.y,way.x);
            d.at=vec4(p.x,t.x+.02,p.y,mist ? .7+.8*rnd() : .5+.9*rnd());
            d.way=vec4(way.x*c*(.55+.75*rnd())+side.x*(rnd()-.5)*1.6,(mist ? .5 : .7)+(mist ? 1.1 : 2.6)*k*(.5+c*.35),way.y*c*(.55+.75*rnd())+side.y*(rnd()-.5)*1.6,mist ? .6+.4*rnd() : .0035+.0095*pow(rnd(),3.));
            break;
        }
    } else {
        bool mist=d.way.w>.5; float drag=mist ? 2.6 : .45; vec3 air=vec3(uWind.x,0.,uWind.y)*uWind.z*(mist ? 1. : .55);
        d.way.xyz+=dt*(vec3(0.,mist ? -1.6 : -9.81,0.)+(air-d.way.xyz)*drag); d.at.xyz+=d.way.xyz*dt; d.at.w-=dt;
        vec4 t=textureLod(tTop,uvOf(d.at.xz),0.); if (d.way.y<0. && d.at.y<t.x) d.at.w=0.;
    }
    drop[id]=d;
}
)GLSL";
inline const char* const kSprayVs = R"GLSL(
struct Drop { vec4 at,way; };
layout(std430,binding=42) readonly buffer Drops { Drop drop[]; };
layout(location=0) uniform vec4 uRow[3];       // the camera's axes in the town, its place in w (metres; y down as the game has it)
layout(location=3) uniform mat4 uProj;
layout(binding=135) uniform sampler2D tGlow;
layout(location=12) uniform vec4 uMore;          // how much sea sparkle
layout(location=7) uniform vec4 uLit[5];       // toward the sun (y up), here; its light; the sky's; haze: clear, power, -, encode; its colour
out vec2 uv_; flat out vec4 col_; flat out float mist_;
void main() {
    Drop d=drop[gl_InstanceID]; gl_Position=vec4(2.,2.,2.,1.); uv_=vec2(0.); col_=vec4(0.); mist_=0.; if (d.at.w<=0.) return;
    vec2 c=vec2(gl_VertexID&1,gl_VertexID>>1)*2.-1.; uv_=c; bool mist=d.way.w>.5; mist_=float(mist);
    vec3 eye=vec3(uRow[0].w,uRow[1].w,uRow[2].w), q=vec3(d.at.x,-d.at.y,d.at.z)-eye; float dist=length(q);
    vec3 v=vec3(dot(uRow[0].xyz,q),dot(uRow[1].xyz,q),dot(uRow[2].xyz,q)), w=vec3(d.way.x,-d.way.y,d.way.z), s=vec3(dot(uRow[0].xyz,w),dot(uRow[1].xyz,w),dot(uRow[2].xyz,w));
    float r=mist ? .10+.30*(1.5-min(1.5,d.at.w))*d.way.w : max(min(d.way.w,.0035+.0028*dist),dist*.00055); vec2 dir=length(s.xy)>1e-3 ? normalize(s.xy) : vec2(0.,1.);
    vec2 o=mist ? c*r : dir*c.y*(r+length(s.xy)*.009)+vec2(-dir.y,dir.x)*c.x*r; v.xy+=o; gl_Position=uProj*vec4(v*434.,1.);
    vec3 ray=q*vec3(1.,-1.,1.)/max(dist,.01); float to=max(0.,dot(ray,uLit[0].xyz)), g=.75+3.4*pow(to,6.);
    vec3 light=uLit[2].rgb*1.6+uLit[1].rgb*uLit[0].w*g*.55; float left=exp(-pow(dist*434./uLit[3].x,uLit[3].y));
    float a=mist ? .11*smoothstep(0.,.35,d.at.w)*smoothstep(.3,1.5,dist) : min(1.,d.way.w/max(dist*.00055,1e-5))*.62*smoothstep(0.,.12,d.at.w);
    float lum=dot(light,vec3(.3,.55,.15)); a*=mix(.12,1.,smoothstep(.004,.08,lum));           // a drop in the dark is clear water
    col_=vec4(light*left*.9+uLit[4].rgb*(1.-left),a);
    if (uMore.x>0.) { float g=textureLod(tGlow,(d.at.xz-vec2(SURF_WEST,0.))/(SURF_DX*SURF_N),1.5).r*uMore.x; vec3 blue=mist ? vec3(.004,.10,.30) : vec3(.05,.55,.95); col_.rgb=mix(col_.rgb,blue*g*left,min(1.,g*1.5)); col_.a=max(col_.a,(mist ? .16 : .85)*min(1.,g)*smoothstep(0.,.12,d.at.w)); }
}
)GLSL";
inline const char* const kSprayFs = R"GLSL(
layout(location=7) uniform vec4 uLit[5];
in vec2 uv_; flat in vec4 col_; flat in float mist_; out vec4 o;
vec3 enc(vec3 l) { return mix(l*12.92,1.055*pow(max(l,vec3(1e-6)),vec3(1./2.4))-.055,step(vec3(.0031308),l)); }
void main() { float r=dot(uv_,uv_); if (r>1.) discard; float a=col_.a*(mist_>.5 ? (1.-r)*(1.-r) : 1.-r*r); o=vec4(uLit[3].w>.5 ? enc(col_.rgb) : col_.rgb,a); }
)GLSL";
}
