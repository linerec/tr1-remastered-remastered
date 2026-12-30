// See whale.cpp.
#pragma once
namespace trmod { namespace whale_glsl {
inline const char* const kHead = R"GLSL(
struct Pose { vec4 at,fore,back_,bend,more; };      // place (metres in the town, y up), length; ahead, right fin up; the back, right fin's sweep; bends; left fin up, sweep, its light, wet
layout(std430,binding=47) readonly buffer Poses { Pose pose[]; };
layout(std430,binding=48) readonly buffer Skin { float skin[]; };
layout(location=0) uniform vec4 uRow[3];            // the camera's axes in the town, its place in w (metres; y down as the game has it)
layout(location=3) uniform mat4 uProj;
layout(location=7) uniform vec4 uNow;               // seconds of the show, the sea's height, -, encode
layout(location=8) uniform vec4 uHaze;              // clear, power
layout(location=9) uniform vec4 uWhat;              // which whale, corners of the skin, what flies, from when
const float RATE=20., PI=3.14159265, FALL=4.24; const int MANY=1760;
vec3 eye() { return vec3(uRow[0].w,-uRow[1].w,uRow[2].w); }
vec3 seen(vec3 q) { q.y=-q.y; return vec3(dot(uRow[0].xyz,q),dot(uRow[1].xyz,q),dot(uRow[2].xyz,q)); }     // from the eye, y up -> the camera's own
vec4 shown(vec3 v) { return uProj*vec4(v*434.,1.); }
float clear_(float d) { return exp(-pow(d*434./uHaze.x,uHaze.y)); }
vec4 rnd4(float n) { vec4 q=fract(vec4(n)*vec4(.1031,.1030,.0973,.1099)); q+=dot(q,q.wzxy+33.33); return fract((q.xxyz+q.yzzw)*q.zywx); }
vec4 rnd42(vec2 p) { vec4 q=fract(vec4(p.xyx,p.y)*vec4(.1031,.1030,.0973,.1099)); q+=dot(q,q.wzxy+33.33); return fract((q.xxyz+q.yzzw)*q.zywx); }
float grain(vec2 p) { vec2 i=floor(p), f=p-i; f*=f*(3.-2.*f); return mix(mix(rnd42(i).x,rnd42(i+vec2(1.,0.)).x,f.x),mix(rnd42(i+vec2(0.,1.)).x,rnd42(i+vec2(1.)).x,f.x),f.y); }
vec3 enc(vec3 l) { return mix(l*12.92,1.055*pow(max(l,vec3(1e-6)),vec3(1./2.4))-.055,step(vec3(.0031308),l)); }
Pose when(int who,float t) {
    float f=clamp(t*RATE,0.,float(MANY-2)); int i=int(f); f-=float(i); Pose a=pose[who*MANY+i], b=pose[who*MANY+i+1];
    a.at=mix(a.at,b.at,f); a.fore=mix(a.fore,b.fore,f); a.back_=mix(a.back_,b.back_,f); a.bend=mix(a.bend,b.bend,f); a.more=mix(a.more,b.more,f);
    a.fore.xyz=normalize(a.fore.xyz); a.back_.xyz=normalize(a.back_.xyz-a.fore.xyz*dot(a.fore.xyz,a.back_.xyz)); return a;
}
// a corner of the skin where the body has it at that moment
vec3 place(Pose P,vec3 p,vec3 n,float kind,float out_,float lag,out vec3 N) {
    if (kind>.5 && kind<2.5) {
        float side=kind<1.5 ? 1. : -1., up=(side>0. ? P.fore.w : P.more.x)+lag*out_*out_, sw=(side>0. ? P.back_.w : P.more.y)+.28*out_*out_;
        vec3 v=vec3(p.xy,p.z*side), m=vec3(n.xy,n.z*side); float c=cos(up), s=sin(up);
        v=vec3(v.x,v.y*c+v.z*s,v.z*c-v.y*s); m=vec3(m.x,m.y*c+m.z*s,m.z*c-m.y*s); c=cos(sw); s=sin(sw);
        v=vec3(v.x*c-v.z*s,v.y,v.z*c+v.x*s); m=vec3(m.x*c-m.z*s,m.y,m.z*c+m.x*s);
        p=vec3(v.xy,v.z*side)+vec3(-.300,-.040,.080*side); n=vec3(m.xy,m.z*side);
    }
    float s=p.x+.42, ds=s/8.; vec3 c=vec3(0.);
    for (int i=0;i<8;++i) { float m=(float(i)+.5)*ds, th=P.bend.x*m+P.bend.z*m*abs(m)*1.7, ps=P.bend.y*m+P.bend.w*m*abs(m)*1.7; c+=ds*vec3(cos(th)*cos(ps),sin(th),cos(th)*sin(ps)); }
    float th=P.bend.x*s+P.bend.z*s*abs(s)*1.7, ps=P.bend.y*s+P.bend.w*s*abs(s)*1.7;
    vec3 f=vec3(cos(th)*cos(ps),sin(th),cos(th)*sin(ps)), u=vec3(-sin(th)*cos(ps),cos(th),-sin(th)*sin(ps)), r=cross(f,u);
    vec3 q=c+u*p.y+r*p.z, m=f*n.x+u*n.y+r*n.z, R=cross(P.fore.xyz,P.back_.xyz); N=P.fore.xyz*m.x+P.back_.xyz*m.y+R*m.z;
    return P.at.xyz+P.at.w*(P.fore.xyz*q.x+P.back_.xyz*q.y+R*q.z);
}
float lagging(Pose P,int who,float t,float kind) { Pose Q=when(who,t-.22); return clamp(kind<1.5 ? Q.fore.w-P.fore.w : Q.more.x-P.more.x,-.6,.6)*1.5; }
)GLSL";
inline const char* const kBodyVs = R"GLSL(
out vec3 p_, n_, own_; out vec2 a_, k_; out float up_; flat out vec4 it_;
void main() {
    int i=gl_VertexID*10, who=int(uWhat.x); vec3 p=vec3(skin[i],skin[i+1],skin[i+2]), n=vec3(skin[i+3],skin[i+4],skin[i+5]); a_=vec2(skin[i+6],skin[i+7]); k_=vec2(skin[i+8],skin[i+9]);
    Pose P=when(who,uNow.x); float kind=k_.x, lag=kind>.5 && kind<2.5 ? lagging(P,who,uNow.x,kind) : 0.; vec3 N, w=place(P,p,n,kind,a_.x,lag,N);
    own_=p; n_=N; p_=w-eye(); up_=w.y-uNow.y; it_=vec4(P.at.w,P.more.zw,0.); gl_Position=shown(seen(p_));
}
)GLSL";
inline const char* const kBodyFs = R"GLSL(
in vec3 p_, n_, own_; in vec2 a_, k_; in float up_; flat in vec4 it_; out vec4 o;
const vec3 BLUE=vec3(.010,.30,.98), ICE=vec3(.26,.92,1.22);
float thread(float x,float width) { float w=fwidth(x), r=max(width,w*.8); return exp(-x*x/(r*r))*min(1.,width/r); }
float stars(vec2 p,float many,float t) {                     // strewn points, each with its own size and its own breath
    float s=0.;
    for (int i=0;i<3;++i) { float g=i==0 ? 1. : i==1 ? 2.3 : 5.1; vec2 q=p*g+float(i)*17.3, c=floor(q), f=q-c-.5; vec4 r=rnd42(c); float px=max(length(dFdx(q)),length(dFdy(q)))*.75;
        float size=(.035+.10*pow(r.z,6.))*(i==0 ? 1. : .8), R=max(size,px); f-=(r.xy-.5)*.7; s+=step(r.w,many)*exp(-dot(f,f)/(R*R))*min(1.,size*size/(R*R)*1.6)*(.55+.45*sin(t*(.8+2.*r.x)+r.y*40.))*(i==0 ? 1.7 : 1.); }
    return s;
}
void main() {
    if (up_<-.6) discard;
    float dist=length(p_), t=a_.x, b=a_.y, now=uNow.x, kind=floor(k_.x+.5), L=it_.x, power=it_.y, wet=it_.z; vec3 V=-p_/dist, N=normalize(n_); if (dot(N,V)<0.) N=-N; float nv=clamp(dot(N,V),0.,1.);
    vec3 glow=vec3(0.); float pale=0., rough=grain(own_.xz*90.)*.6+grain(own_.xy*210.)*.4, tail=0.;
    if (kind<.5) {
        float side=abs(b)<=.5 ? b : b>0. ? 1.-b : -1.-b; tail=smoothstep(.50,1.,t);
        float mouth=t<.18 ? mix(.10,-.02,smoothstep(.02,.18,t)) : mix(-.02,-.17,(t-.18)/.07), over=t<.25 ? side-mouth : 1.;
        float under=smoothstep(-.098,-.135,side)*(t<.25 ? smoothstep(-.03,-.06,over) : 1.), along=smoothstep(.0,.02,t)*smoothstep(.60,.46,t+.07*abs(side+.5));
        pale=max(smoothstep(-.14,-.30,side+.10*(rough-.5))*smoothstep(1.,.6,t),0.)*(.45+.55*smoothstep(.30,.62,grain(vec2(t*26.,b*9.))));
        // the light runs back along the folds of the throat
        float phase=side*58., f=fract(phase*.5+.5)-.5, no=floor(phase*.5+.5), run=grain(vec2(t*6.5-now*.62,no*7.31+.5)), beat=.5+.5*sin(t*15.-now*2.6);
        float line=thread(f,.036)+.10*thread(f,.12); float on=under*along*(.06+3.0*run*run*run+.30*beat*run);
        glow+=on*line*mix(BLUE,ICE,smoothstep(.35,1.0,line*(.35+run)))*2.5+vec3(.35,.70,.80)*pow(min(line*run*1.25,1.2),4.)*under*along;
        glow+=ICE*thread(over*.5,.0035)*smoothstep(.25,.235,t)*(.35+.5*run);
        // threads of points along the flank, as the water goes past it
        for (int i=0;i<5;++i) { float at=-.055+.075*float(i)+.030*sin(t*(7.+float(i))+float(i)*2.1)-.10*t*float(4-i)*.25, d=side-at, dash=smoothstep(.30,.75,grain(vec2(t*46.-now*1.1,float(i)*13.7)));
            glow+=mix(BLUE,ICE,dash)*thread(d,.0028)*dash*smoothstep(.20,.30,t)*smoothstep(1.,.86,t)*1.5; }
        glow+=ICE*stars(vec2(t*30.,b*12.),mix(.30,.10,smoothstep(.15,.45,side))*(1.-.6*under),now)*1.7;
        float es=length(vec2((t-.243)/.0085,(side+.070)/.0165));                                       // the eye, calm and warm
        glow*=smoothstep(.8,1.9,es); glow+=vec3(1.05,.52,.14)*(smoothstep(1.,.78,es)-smoothstep(.62,.42,es))*.55+vec3(1.,.9,.7)*exp(-pow(length(vec2((t-.2405)/.0022,(side+.060)/.0045)),2.))*.9+ICE*.35*exp(-pow((es-1.5)/.22,2.));
    } else if (kind<2.5) {
        float c=abs(b), blot=grain(vec2(t*11.,c*4.+kind*3.))*.62+grain(vec2(t*37.,c*13.+kind*7.))*.38; pale=smoothstep(.36,.50,blot+.10*(b<0. ? 1. : -.6))*(.80+.4*rough); float veins=0.;
        for (int i=0;i<4;++i) veins+=thread(c-.24-.17*float(i)-.03*sin(t*12.+float(i)*2.),.010)*(.25+.75*grain(vec2(t*20.-now*.9,float(i)*5.+kind)));
        glow+=BLUE*exp(-c*c/.0045)*(.10+.40*grain(vec2(t*9.-now*.8,kind)))+BLUE*veins*.035*smoothstep(.02,.12,t)+BLUE*exp(-(1.-c)/.025)*.16+ICE*stars(vec2(t*15.+kind*9.,c*3.2),.30,now)*.6;
    } else {
        float c=abs(b), s=abs(t); tail=1.; pale=.75*smoothstep(.40,.56,grain(vec2(s*9.,c*6.))*.65+grain(vec2(s*31.,c*19.))*.35); float veins=0.;
        for (int i=0;i<7;++i) veins+=thread(c-(.12+.13*float(i))*(.55+.45*s)-.012*sin(s*17.+float(i)),.009)*(.3+.7*grain(vec2(s*13.-now*.7,float(i)*3.7)));
        glow+=BLUE*veins*.10+ICE*(exp(-(1.-c)/.022)*1.15+exp(-c*c/.0020)*.55)+ICE*stars(vec2(s*8.,c*5.),.28,now)*.7;
    }
    glow+=ICE*k_.y*k_.y*(.55+.35*sin(now*1.7+t*60.));                                                  // the knobs of head and fins are lamps
    // what still runs down it
    float ro=kind<.5 ? b*L*.55 : (own_.x*.8+own_.z)*L*.62, fall=up_*.42+now*2.1, r1=grain(vec2(ro*2.4+1.3*grain(vec2(fall*.35,ro*.7)),fall)), r2=grain(vec2(ro*6.1+1.1*r1,fall*1.7+3.));
    float film=smoothstep(.52,.86,.65*r1+.35*r2), run_=wet*(.30+.95*exp(-max(up_,0.)/(L*.16)));
    vec3 low=vec3(.004,.055,.15)*film+vec3(.16,.46,.60)*pow(film,4.); glow+=low*run_;
    // its own light in the skin, and that of the water under it
    vec3 own=mix(vec3(.007,.009,.013),kind<.5 ? vec3(.075,.085,.100) : vec3(.125,.142,.162),pale)*(.35+1.15*rough); float below=.5-.5*N.y, near_=exp(-max(up_,0.)/(L*.30));
    vec3 star=normalize(vec3(-.62,.66,.42)), H=normalize(star+V); glow+=own*(vec3(.02,.36,1.)*(.03+.75*below*near_)+vec3(.72,.86,1.10)*max(dot(N,star),0.)*1.05+vec3(.10,.15,.24)*(1.-below)*.5)+vec3(.55,.75,1.)*pow(max(dot(N,H),0.),70.)*(.05+.22*film*wet+.10*rough);
    vec3 R=reflect(-V,N); glow+=mix(vec3(.006,.05,.14),vec3(.03,.045,.075),smoothstep(-.2,.3,R.y))*(.03+.97*pow(1.-nv,5.))*1.0;
    glow+=vec3(.005,.060,.19)*pow(1.-nv,3.5)*(.45+.7*rough);
    glow=mix(glow,dot(glow,vec3(.10,.45,.45))*vec3(.62,.42,1.25),.42*tail);
    glow+=mix(BLUE,ICE,.5)*exp(-abs(up_)/(.012*L))*.70*wet;
    float left=clear_(dist); vec3 col=glow*power*left; o=vec4(uNow.w>.5 ? enc(col) : col,1.);
}
)GLSL";
inline const char* const kFlyVs = R"GLSL(
layout(location=10) uniform vec4 uFall[2];          // where it came down (x, z), when; the way it lay (x, z), its length
layout(location=12) uniform vec4 uRise;             // where it came up (x, z), when, its length
out vec2 uv_; flat out vec4 col_; flat out vec3 how_;
void main() {
    int id=gl_InstanceID, who=int(uWhat.x), what=int(uWhat.z); float now=uNow.x, sea=uNow.y; vec2 c=vec2(gl_VertexID&1,gl_VertexID>>1)*2.-1.; uv_=c; col_=vec4(0.); how_=vec3(0.,0.,.9); gl_Position=vec4(2.,2.,2.,1.);
    vec4 h=rnd4(float(id)+.5), k=rnd4(float(id)*1.37+911.3); vec3 q=vec3(0.), v=vec3(0.); float r=.02, a=1., age=0.; vec3 blue=mix(vec3(.015,.34,.92),vec3(.30,.95,1.2),pow(k.x,2.5));
    if (what<=1) {                                  // what runs off the body: drops, and wide torn sheets
        float L=uRise.w, slow=sqrt(L/46.), te=uWhat.w+h.x*8.2*slow; age=now-te; if (age<0. || age>4.6*slow) return;
        int i=int(h.y*(uWhat.y-1.))*10; vec3 p=vec3(skin[i],skin[i+1],skin[i+2]), n=vec3(skin[i+3],skin[i+4],skin[i+5]), N, M; float kind=skin[i+8], o_=skin[i+6];
        Pose P=when(who,te); vec3 w=place(P,p,n,kind,o_,0.,N); float up=w.y-sea; if (up<.1) return;
        float thin=(what==1 ? 1. : 1.)*(.28+.72*clamp(.60-N.y,0.,1.))*(.35+.65*exp(-up/(L*.28)))*exp(-max(0.,h.x*8.2-1.2)*.16)*(kind>.5 ? 1. : .8)*(kind<.5 ? 3.4*smoothstep(.36,.70,grain(vec2(o_*34.,te*1.3))) : 1.); if (h.z>thin) return;
        Pose Q=when(who,te-.07); v=(w-place(Q,p,n,kind,o_,0.,M))/.07*vec3(.50,.78,.50)*(.85+.2*k.y)+N*(.12+.45*k.z*k.z)*slow+(k.xyw-.5)*.45; q=w+v*age; q.y-=4.1*age*age; v.y-=8.2*age; if (q.y<sea) return;
        r=what==1 ? (.10+.26*k.w*k.w)*L/46. : (.026+.095*pow(k.w,5.))*sqrt(L/46.); a=what==1 ? .34*smoothstep(0.,.35,age)*exp(-age*.55) : (.95+.5*k.x)*exp(-age*.20); a*=smoothstep(0.,.10,age); how_=vec3(what==1 ? 2. : 0.,k.z,.75); float lit=exp(-(q.y-sea)/(L*.20)); blue=mix(vec3(.10,.24,.42),vec3(.03,.42,.95),.25+.6*lit)*(.45+.9*k.y)+vec3(.25,.45,.45)*pow(k.x,5.);
    } else if (what==2) {                           // the crown it throws up as it breaks the surface
        float L=uRise.w, slow=sqrt(L/46.), te=uRise.z+h.x*h.x*3.4*slow; age=now-te; if (age<0. || age>6.) return; float an=h.y*2.*PI, body=(.05+.055*smoothstep(0.,1.6*slow,te-uRise.z))*L, tongue=.45+.85*grain(vec2(an*3.2,floor(te*2.)*3.7));
        vec2 dir=vec2(cos(an),sin(an)); v=vec3(dir*(1.2+4.2*h.z)*slow,0.).xzy; v.y=(3.2+9.5*pow(h.w,1.6)*tongue)*slow*exp(-(te-uRise.z)*.22); q=vec3(uRise.x,sea,uRise.y)+vec3(dir.x,0.,dir.y)*body*(.85+.3*k.y)+v*age; q.y-=.5*FALL*age*age; v.y-=FALL*age; if (q.y<sea) return;
        r=(.022+.095*pow(k.w,5.))*sqrt(L/46.); a=(.8+.6*k.x)*exp(-age*.25); if (id%5==0) { r=(.14+.34*k.w)*L/46.; a=.30*smoothstep(0.,.3,age)*exp(-age*.6); how_=vec3(2.,k.z,.9); } float lit=exp(-(q.y-sea)/(L*.10)); blue=mix(vec3(.050,.16,.33),vec3(.02,.44,.98),.12+.75*lit)*(.40+1.0*k.y)+vec3(.24,.48,.52)*pow(k.x,4.)*(.4+lit);
    } else if (what==3) {                           // the fall: two walls of water along the whole body, with tongues, and it closes over itself
        float L=uFall[1].z, slow=sqrt(L/46.), s=mix(-.56,.42,h.x), side=k.y<.5 ? -1. : 1.; age=now-uFall[0].z-(s+.56)*.55*slow-h.y*h.y*1.5*slow; if (age<0. || age>9.) return;
        vec2 f=uFall[1].xy, g=vec2(-f.y,f.x)*side; float tongue=.35+1.0*pow(grain(vec2(s*17.+side*5.,1.7)),1.5)+.35*grain(vec2(s*61.,side)), ends=1.-.55*pow(abs(s+.07)/.49,3.);
        float steep=pow(h.w,.7); v.xz=(g*(2.5+10.5*h.z*h.z)+f*(s*9.+2.*(k.z-.5)))*slow; v.y=(3.+13.8*steep*tongue*ends)*slow*(1.-.35*h.z); q=vec3(uFall[0].x,sea,uFall[0].y)+vec3(f.x,0.,f.y)*s*L+vec3(g.x,0.,g.y)*(.06+.05*k.x)*L;
        float drag=.10; q+=v*(1.-exp(-drag*age))/drag; q.y-=.5*FALL*age*age*.86; v*=exp(-drag*age); v.y-=FALL*age*.86; if (q.y<sea) return;
        r=(.024+.13*pow(k.w,5.))*sqrt(L/46.); a=(.85+.7*k.x)*exp(-age*.16); if (id%5==0) { r=(.18+.55*k.w)*L/46.; a=.30*smoothstep(0.,.35,age)*exp(-age*.45); how_=vec3(2.,k.z,.9); } float lit=exp(-(q.y-sea)/(L*.115))*exp(-age*.10); blue=mix(vec3(.040,.13,.27),vec3(.02,.42,.98),.08+.78*lit)*(.32+1.1*k.y)*(.55+.75*tongue)+vec3(.26,.50,.54)*pow(k.x,4.)*(.35+lit);
    } else if (what==4) {                           // mist, lit from within
        bool fall_=id%3!=0; float L=fall_ ? uFall[1].z : uRise.w, slow=sqrt(L/46.), t0=fall_ ? uFall[0].z+.15 : uRise.z+.2; age=now-t0-h.x*1.6*slow; if (age<0. || age>13.) return;
        float s=mix(-.5,.42,h.y), an=k.y*2.*PI; vec2 f=uFall[1].xy, at=fall_ ? uFall[0].xy+f*s*L+vec2(cos(an),sin(an))*L*.11*k.z : uRise.xy+vec2(cos(an),sin(an))*L*.08;
        v=vec3(cos(an)*1.4,(fall_ ? 6.5 : 4.)*(.35+h.z)*slow,sin(an)*1.4); q=vec3(at.x,sea+.6,at.y)+v*(1.-exp(-age*.55))/.55; q.y-=.16*age*age; r=(1.6+4.2*(1.-exp(-age*.5))*(.6+k.w))*L/46.; q.y=max(q.y,sea+r*.25);
        a=.24*smoothstep(0.,.5,age)*exp(-age*.26); blue=mix(vec3(.018,.085,.20),vec3(.012,.26,.66),exp(-(q.y-sea)/(L*.12))); v=vec3(0.); how_=vec3(1.,k.x,.55);
    } else {                                        // and then it rains light, all round her
        float t0=uFall[0].z+2.2; age=now-t0-h.x*3.; float dur=9.5; if (age<0. || age>dur) return; vec3 e=eye(), box=vec3(44.,26.,44.); vec3 m=h.yzw; v=vec3(.3,-3.4-1.6*k.x,.2);
        q=vec3(m.x*box.x,fract(m.y+v.y*now/box.y)*box.y,m.z*box.z); q.xz+=v.xz*now; q.xz=mod(q.xz-e.xz+box.xz*.5,box.xz)-box.xz*.5+e.xz; q.y+=sea; if (length(q-e)<1.1) return;
        r=.005+.012*pow(k.w,3.); a=(.55+.45*sin(now*(3.+5.*k.y)+k.z*40.))*smoothstep(0.,1.5,age)*smoothstep(dur,dur-3.5,age)*.95; how_.z=0.;
    }
    vec3 d=q-eye(); float dist=length(d); vec3 p=seen(d), s=seen(v)*.022; if (p.z*uProj[2][3]<.3) return; float px=dist*.00050; bool soft=how_.x>.5 && how_.x<1.5;
    if (soft) p.xy+=c*r;
    else { float R=max(r,px); a*=min(1.,pow(r/R,1.35)); vec2 dir=length(s.xy)>1e-4 ? normalize(s.xy) : vec2(0.,1.); float long_=R+length(s.xy)*(how_.x>1.5 ? 5.5 : 1.); p.xy+=dir*c.y*long_+vec2(-dir.y,dir.x)*c.x*R; }
    gl_Position=shown(p); col_=vec4(blue,a*clear_(dist));
}
)GLSL";
inline const char* const kFlyFs = R"GLSL(
in vec2 uv_; flat in vec4 col_; flat in vec3 how_; out vec4 o;
layout(binding=136) uniform sampler2D tDeep;
float ahead(float d) { return uProj[3][2]*uProj[2][3]/((d*2.-1.)*uProj[2][3]-uProj[2][2])/434.; }              // metres before the eye
void main() {
    float z=texelFetch(tDeep,ivec2(gl_FragCoord.xy),0).r; if (gl_FragCoord.z>z) discard;
    float r=dot(uv_,uv_), a; if (how_.x>1.5) { a=(1.-uv_.y*uv_.y)*exp(-uv_.x*uv_.x*3.)*(.25+1.1*grain(vec2(uv_.x*3.5+how_.y*31.,uv_.y*2.2+how_.y*17.))); } else { if (r>1.) discard; a=how_.x>.5 ? (1.-r)*(1.-r)*(.55+.9*grain(uv_*2.3+how_.y*57.))*(z>=.9999999 ? 1. : clamp((ahead(z)-ahead(gl_FragCoord.z))/3.,0.,1.)) : (1.-r)+.9*exp(-r*7.); }
    float A=min(1.,col_.a*a); vec3 c=min(col_.rgb,vec3(1.)); o=vec4((uNow.w>.5 ? enc(c) : c)*A,A*how_.z);
}
)GLSL";
inline const char* const kFullVs = R"GLSL(
out vec2 uv_;
void main() { vec2 c=vec2(gl_VertexID&1,gl_VertexID>>1)*2.; uv_=c; gl_Position=vec4(c*2.-1.,0.,1.); }
)GLSL";
inline const char* const kLightFs = R"GLSL(
in vec2 uv_; out vec4 o;
layout(binding=136) uniform sampler2D tDeep;
layout(binding=137) uniform sampler2D tSeen;
layout(location=13) uniform vec4 uLamp[8];          // place (metres in the town, y up), how much
void main() {
    float d=textureLod(tDeep,uv_,0.).r; vec4 e=uProj*vec4(uv_*2.-1.,min(d,.9999999)*2.-1.,1.); vec3 v=e.xyz/(e.w*434.), q=uRow[0].xyz*v.x+uRow[1].xyz*v.y+uRow[2].xyz*v.z; q.y=-q.y; float far_=length(q); vec3 dir=q/far_, col=vec3(0.);
    if (uWhat.z<.5) {                               // on what stands there (uProj is the projection undone here)
        if (d<.9999999 && far_<420.) { vec3 n=normalize(cross(dFdx(q),dFdy(q))); if (dot(n,q)>0.) n=-n; if (any(isnan(n))) n=vec3(0.,1.,0.);
        vec3 c=textureLod(tSeen,uv_,0.).rgb; if (uNow.w>.5) c=pow(c,vec3(2.2)); float m=max(max(c.r,c.g),max(c.b,1e-4)); vec3 own=mix(vec3(.30,.27,.22),c/m*.42,.55), w=q+eye();
        for (int i=0;i<8;++i) { if (uLamp[i].w<=0.) continue; vec3 l=uLamp[i].xyz-w; float r2=dot(l,l); col+=uLamp[i].w*own*max(0.,.12+.88*dot(n,l)/sqrt(r2))/(r2+30.); }
        col*=vec3(.045,.42,1.)*150.*clear_(far_); }
    } else {                                        // and in the damp air between
        float end=d>=.9999999 ? 900. : far_; vec3 a=eye();
        for (int i=0;i<8;++i) { if (uLamp[i].w<=0.) continue; vec3 l=uLamp[i].xyz-a; float b=dot(l,dir), h=sqrt(max(dot(l,l)-b*b,0.)+34.); col+=uLamp[i].w*(atan((end-b)/h)+atan(b/h))/h*exp(-length(l)*.0035); }
        col*=vec3(.010,.17,.56)*.16;
    }
    float keep=1.;
    if (uWhat.z<.5) { vec3 c=textureLod(tSeen,uv_,0.).rgb; float lum=dot(c,vec3(.3,.55,.15)); keep=1.-uWhat.w*(d>=.9999999 ? .80 : .50*smoothstep(3.,14.,far_))*(1.-smoothstep(.24,.50,lum)); }
    o=vec4(uNow.w>.5 ? pow(max(col,vec3(0.)),vec3(1./2.2))*.6 : col,keep);
}
)GLSL";
} }
