// Used by rock and stripview. Local metres until projection. Linear colour throughout.
namespace strip_pass {
using namespace trmod::strip;
using kit::V3;
using kit::Mat;
struct Pass {
    struct Batch { int first=0,count=0; };
    GLuint vao=0,vbo=0,program=0;
    Batch shape[Shapes];
    unsigned serial=~0u;
    GLint craft=-1;
    GLint model=-1,hue=-1,rows=-1,proj=-1,air=-1,sky=-1,flash=-1,lights=-1;
#include "strip_scatter.inl"
    static const char* vs() { return R"GLSL(#version 430 core
layout(location=0) in vec3 pos;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
layout(location=3) in vec3 rgb;
layout(location=4) in vec4 kind;
uniform vec4 rows[3],model[3],hue,sky,ship[4];
uniform mat4 proj;
out vec3 P,N,C;
out vec2 U;
flat out float K;
void main(){
    mat3 r=transpose(mat3(rows[0].xyz,rows[1].xyz,rows[2].xyz));
    mat3 b=transpose(mat3(model[0].xyz,model[1].xyz,model[2].xyz));
    vec3 o=vec3(model[0].w,model[1].w,model[2].w);
    vec3 eye=vec3(rows[0].w,rows[1].w,rows[2].w);
    K=floor(kind.z*255.+.5);
    P=o+b*pos;
    if(K==3.) {
        if(gl_InstanceID>0) {
            vec2 shift=vec2(.148,-.117)*float(gl_InstanceID);
            if(gl_InstanceID==2) shift=vec2(-.124,.096);
            if(gl_InstanceID==3) shift=vec2(.033,.174);
            P.xz+=shift;
            P.y-=.013;
            P.x+=uv.y*(gl_InstanceID==2?-.051:.036);
            P.y-=smoothstep(28.,37.,abs(eye.z-P.z))*.26;
        }
        vec3 a=P-ship[0].xyz;
        float along=dot(a,ship[1].xyz),side=abs(dot(a,ship[2].xyz));
        float down=ship[0].w*(1.-smoothstep(.5,4.,abs(side-3.26)))*(1.-smoothstep(2.,16.,abs(along+4.)))*(1.-smoothstep(0.,6.,abs(a.y)));
        P-=down*uv.y*(vec3(0,.10,0)+ship[1].xyz*.17);
    }
    if(K==6.) P=o+transpose(r)*pos*hue.a;
    if(K==1.) {
        float t=uv.x,sign_=hue.a<0.?-1.:1.,wing=step(1.5,abs(hue.a));
        float phase=t*mix(3.2,14.,wing)-sky.z*mix(1.4,2.4,wing)+sign_;
        float radius=mix(.14+.31*t,.06+1.1*t,wing);
        vec3 wake=vec3(sign_*radius*cos(phase),radius*sin(phase)-.86*t,-t*mix(6.,43.,wing));
        wake.y+=(1.-wing)*1.15+.039*sin(35.*t+sky.z);
        P=o+b*wake+transpose(r)*vec3(0.,pos.y*(.048+.26*t),0.);
    }
    N=normalize(b*normal); U=uv; C=rgb*rgb*hue.rgb;
    gl_Position=proj*vec4(r*(P-eye)*434.,1.);
})GLSL"; }
    static const char* fs() { return R"GLSL(#version 430 core
uniform vec4 rows[3],air,sky,flash[2],lights[16],hue,ship[4],walker,groups[4];
layout(binding=27) uniform sampler2D fieldNoise;
in vec3 P,N,C;
in vec2 U;
flat in float K;
out vec4 frag;
float hash(vec2 p) {
    vec3 a=fract(p.xyx*vec3(.1031,.103,.0973)); a+=dot(a,a.yzx+33.33);
    return fract((a.x+a.y)*a.z);
}
float grain(vec2 p) {
    vec2 a=floor(p),f=fract(p); f=f*f*(3.-2.*f);
    return mix(mix(hash(a),hash(a+vec2(1,0)),f.x),mix(hash(a+vec2(0,1)),hash(a+1.),f.x),f.y);
}
void main(){
    vec3 eye=vec3(rows[0].w,rows[1].w,rows[2].w);
    vec3 V=eye-P;
    float d=length(V); V/=max(.001,d);
    float clear=exp(-d/max(air.w,1.));
    if(K==12.) {
        float ripple=texture(fieldNoise,P.xz*.00048+sky.z*.00008).r;
        frag=vec4(C*(.77+.39*ripple),1.);return;
    }
    if(K==4.) {
        float r=length(U*2.-1.);
        if(r>1.) discard;
        frag=vec4(mix(C,air.rgb,1.-clear),(.085+.065*cos(13.*r)+.16*smoothstep(.92,.99,r))*hue.a);
        return;
    }
    if(K==1.) {
        float back=smoothstep(.08,.87,dot(ship[1].xyz,V));
        float w=exp(-6.*pow(abs(U.y*2.-1.),2.))*smoothstep(0.,.06,U.x)*(1.-U.x);
        float broken=smoothstep(.36,.72,grain(P.xz*1.14+P.y+sky.z*.41));
        frag=vec4(C*w*back*sqrt(clear)*broken*(1.-U.x),0.); return;
    }
    if(K==6.) {
        float r=length(U*2.-1.);
        float a=exp(-r*5.7)*(1.-smoothstep(.65,1.,r));
        frag=vec4(C*(a+4.*exp(-r*r*370.))*pow(clear,.31),0.); return;
    }
    vec3 n=normalize(N); if(dot(n,V)<0.) n=-n;
    vec3 L=normalize(vec3(-.42,.83,.32));
    vec3 lit=mix(vec3(.48,.52,.6),vec3(.115,.165,.25),sky.x)*(.64+.36*n.y);
    lit+=mix(vec3(.61,.55,.46),vec3(.09,.11,.17),sky.x)*max(0.,dot(n,L));
    vec3 spec=vec3(.05)*pow(max(dot(reflect(-V,n),L),0.),24.);
    vec3 base=C;
    bool meadow=K==13. || K==3.;
    float glint=0.;
    if(meadow) {
        vec4 moss=texture(fieldNoise,P.xz*.0032);
        vec4 rain=texture(fieldNoise,P.xz*.027);
        vec4 tips=texture(fieldNoise,P.xz*.124);
        float puddle=smoothstep(.61,.8,moss.x*.75+rain.z*.25);
        glint=(.045+1.62*puddle)*smoothstep(.34,.72,rain.x*.46+tips.g*.54);
        base*=.24+.65*moss.y+.38*rain.g+.82*(tips.x-.5);
        base=mix(base,vec3(.042,.044,.035),K==3.?.2*puddle:puddle);
        spec=vec3(.002,.003,.004)+vec3(.037,.053,.08)*glint;
        if(K==3.) {base*=.31+1.5*U.y;glint+=.16*U.y;}
    } else base*=.76+.42*grain((P.xy+P.zy)*90.);
    vec2 sight=V.xz/max(.01,length(V.xz));
    int row=clamp(int((P.z+16.)/16.),0,15);
    int bits=int(groups[row>>2][row&3]);
    float shade=1.;
    vec2 fromLight=P.xz-ship[0].xz;
    float distance2=max(.01,dot(fromLight,fromLight));
    while(bits!=0) {
        int i=findLSB(bits); bits&=bits-1;
        vec3 a=lights[i].xyz-P; float r=dot(a,a);
        if(r>64.) continue;
        vec3 tint=lights[i].w==1.?vec3(.26,1.,.47):lights[i].w==2.?vec3(1.,.13,.04):vec3(1.,.56,.17);
        lit+=tint*max(.3,dot(n,normalize(a)))*4.7/(.28+r*r);
        if(meadow) {
            float along=-dot(a.xz,sight),across=dot(a.xz,vec2(sight.y,-sight.x));
            spec+=tint*glint*exp(-across*across/(.003+.009*r))*1.8*smoothstep(-.13,.38,along)/(1.+.46*r);
            float t=-dot(a.xz,fromLight)/distance2;
            shade*=1.-.88*(1.-smoothstep(.09,.16+t,length(a.xz+t*fromLight)))*step(0.,t)*(1.-smoothstep(.06,.14,t));
        } else spec+=tint*pow(max(dot(reflect(-V,n),normalize(a)),0.),12.)/(.25+r);
    }
    vec3 beam=P-flash[0].xyz;
    float r=length(beam);
    float h=flash[0].w*smoothstep(.91,.996,dot(normalize(beam),flash[1].xyz))*
        (1.-smoothstep(.76*flash[1].w,flash[1].w+.01,r))/(1.+.052*r*r);
    lit+=vec3(4.,3.85,3.7)*h;
    if(K==7.) spec+=vec3(.53)*h*(.55+.45*sin(P.x*300.));
    vec3 off=P-ship[0].xyz;
    vec3 hull=vec3(dot(off,ship[2].xyz),dot(off,ship[3].xyz),dot(off,ship[1].xyz));
    if(ship[1].w>0. && meadow) {
        float reach=hull.z-2.53;
        vec2 a=walker.xz-P.xz;
        float t=-dot(a,fromLight)/distance2;
        shade*=1.-.94*(1.-smoothstep(.19,.39+.31*t,length(a+t*fromLight)))*step(0.,t)*(1.-smoothstep(.18,.53,t))*walker.w;
        float throw_=ship[1].w*shade*smoothstep(0.,2.,reach)*(1.-smoothstep(22.,65.,reach))/(.62+.0085*reach*reach)*(1.-smoothstep(5.,10.8,abs(P.x)));
        for(int j=-1;j<=1;j+=2) {
            vec2 q=vec2(hull.x-float(j)*1.84,hull.y-3.48+reach*.115);
            float spot=exp(-dot(q,q)/(.64+.031*reach*reach));
            lit+=vec3(6.2,6.1,5.85)*spot*throw_;
            vec2 a=(ship[0].xyz+ship[2].xyz*(float(j)*1.84)+ship[1].xyz*2.53-P).xz;
            float l=dot(a,vec2(sight.y,-sight.x));
            spec+=vec3(2.6,2.5,2.36)*glint*throw_*exp(-l*l/(.065+.0012*reach*reach))*step(dot(a,sight),0.);
        }
    }
    if(ship[2].w>0.) {
        vec3 cabin=hull-vec3(0,2.9,-2.45);
        if(meadow) lit*=.33+.67*smoothstep(.28,1.,length(hull.xz/vec2(2.,7.))+abs(hull.y)*.26);
        else if(sky.w>.5) {
            vec3 p=hull-vec3(0,2.85,3.);
            float edge=pow(1.-abs(dot(n,V)),3.);
            float rim=max(0.,dot(n,normalize(vec3(-1.,.08,.35))));
            lit=vec3(.037,.058,.096)*(.6+.36*n.y)+vec3(.63,.21,.055)*(rim*.42+edge*.53);
            lit+=vec3(.26,.01,.003)/(1.+dot(p,p));
            spec=vec3(.44,.16,.045)*edge*(.14+.55*rim);
        } else {
            lit+=vec3(.24,1.,.49)*.85/(1.+dot(cabin,cabin));
            if(abs(hull.x)<1.16 && hull.y>1.06 && hull.y<3.3 && abs(hull.z)<4.5) lit+=vec3(.14,.17,.15);
        }
    }
    if(K==8.) {frag=vec4(C*(sky.w>.5?.004:1.),1.);return;}
    if(K==9.) {frag=vec4(C*vec3(.72,.57,.42),1.);return;}
    if(K==2.) spec+=vec3(.1,.16,.19)*pow(1.-abs(dot(n,V)),2.);
    vec3 c=base*lit+spec;
    if(K==5.) { frag=vec4(C*mix(clear,sqrt(clear),.76),1.); return; }
    frag=vec4(mix(air.rgb,c,clear),1.);
})GLSL"; }
    bool init(const country::Field& f,unsigned life) {
        if(serial==life) return program!=0;
        serial=life;
        if(!program) {
            program=link(vs(),fs()); scatter=link(screen(),volume());
            if(!program || !scatter) return false;
            make_noise();
            GLuint q=program;
            craft=g.GetUniformLocation(q,"ship");
            model=g.GetUniformLocation(q,"model"); hue=g.GetUniformLocation(q,"hue");
            rows=g.GetUniformLocation(q,"rows"); proj=g.GetUniformLocation(q,"proj");
            air=g.GetUniformLocation(q,"air"); sky=g.GetUniformLocation(q,"sky");
            flash=g.GetUniformLocation(q,"flash"); lights=g.GetUniformLocation(q,"lights");
            g.GenVertexArrays(1,&vao); g.GenBuffers(1,&vbo);
        }
        g.BindVertexArray(vao); g.BindBuffer(0x8892,vbo);
        std::vector<kit::Vertex> data;
        for(int i=0;i<Shapes;++i) {
            kit::Mesh q; make(q,Shape(i),f);
            shape[i]={int(data.size()),int(q.i.size())};
            for(auto j:q.i) data.push_back(q.v[j]);
        }
        g.BufferData(0x8892,ptrdiff_t(data.size()*sizeof(kit::Vertex)),data.data(),0x88e4);
        auto attr=[](int i,int n,int t,size_t offset) {
            g.EnableVertexAttribArray(i);
            g.VertexAttribPointer(i,n,t,GLboolean(t!=0x1406),sizeof(kit::Vertex),reinterpret_cast<void*>(offset));
        };
        attr(0,3,0x1406,0); attr(1,3,0x1400,12); attr(2,2,0x1406,16); attr(3,3,0x1401,24); attr(4,4,0x1401,28);
        return true;
    }
    void put(Shape id,Mat b,V3 tint={1,1,1},float a=1) {
        float r[3][4];
        for(int i=0;i<3;++i) memcpy(r[i],b.m[i],12);
        r[0][3]=b.t.x; r[1][3]=b.t.y; r[2][3]=b.t.z;
        const float c[]={tint.x,tint.y,tint.z,a};
        g.ProgramUniform4fv(program,model,3,r[0]); g.ProgramUniform4fv(program,hue,1,c);
        g.DrawArraysInstanced(4,shape[id].first,shape[id].count,id==BladesOfGrass?4:1);
    }
    void show(const country::Field& f,const Night& s,const plane::Machine& b,const float* view,const float* projection,
              const float* haze,float night,const torch::Beam& beam,void (*blend)(int)) {
        using namespace kit;
        GLint active=0,bound=0;
        g.GetIntegerv(0x84e0,&active); g.ActiveTexture(0x84c0+27);
        g.GetIntegerv(0x8069,&bound); g.BindTexture(0xde1,noise);
        g.UseProgram(program); g.BindVertexArray(vao);
        float r[3][4];
        const V3 eye=here(view[3],view[7],view[11]);
        for(int i=0;i<3;++i) {
            const float* v=view+i*4;
            V3 t=ry(-yaw)(V3{v[0],-v[1],v[2]});
            r[i][0]=t.x; r[i][1]=t.y; r[i][2]=t.z;
        }
        r[0][3]=eye.x; r[1][3]=eye.y; r[2][3]=eye.z;
        g.ProgramUniform4fv(program,rows,3,r[0]);
        g.ProgramUniformMatrix4fv(program,proj,1,0,projection);
        g.ProgramUniform4fv(program,air,1,haze);
        V3 bulb=here(beam.source[0],beam.source[1],beam.source[2]),way=ry(-yaw)(V3{beam.way[0],-beam.way[1],beam.way[2]});
        const float beamData[]={bulb.x,bulb.y,bulb.z,beam.source[3],way.x,way.y,way.z,beam.way[3]/m};
        g.ProgramUniform4fv(program,flash,2,beamData);
        const bool seated=b.phase==plane::Departing || (b.slide>.9f && b.phase<plane::Cooling);
        const float hour[]={night,float(s.lit),s.time,seated?1.f:0.f};
        const float her[]={s.her.x,s.her.y,s.her.z,seated?0.f:1.f};
        g.ProgramUniform4fv(program,g.GetUniformLocation(program,"walker"),1,her);
        g.ProgramUniform4fv(program,sky,1,hour);
        auto land=[&](V3 p) { p.y=ground(f,p); return p; };
        float lamps[16][4]={};
        float groups[16]={};
        Mat stand[16]; V3 tint[16];
        for(int i=0;i<s.lit;++i) {
            int k=s.lamp[i].lid;
            stand[i]=move(land(s.lamp[i].at))*rz(k<0?.23f:0);
            V3 p=stand[i]({0,.34f,0});
            for(int j=0;j<16;++j) if(fabsf(j*16.f-8-p.z)<16.f) groups[j]+=float(1<<i);
            lamps[i][0]=p.x; lamps[i][1]=p.y; lamps[i][2]=p.z;
            lamps[i][3]=k>=14?1.f:k==0 || k==1?2.f:0.f;
            tint[i]=k>=14?V3{.28f,2,.59f}:k==0 || k==1?V3{3,.09f,.02f}:V3{3,1.41f,.26f};
        }
        g.ProgramUniform4fv(program,g.GetUniformLocation(program,"groups"),4,groups);
        if(s.lit) g.ProgramUniform4fv(program,lights,s.lit,lamps[0]);
        Mat frame=b.axes();
        auto fw=frame.turn({0,0,1}),side=frame.turn({1,0,0}),up=frame.turn({0,1,0});
        const float on=b.phase==plane::Absent?0.f:1.f, power=on*(std::min)(1.f,b.rpm*3);
        const float body[]={b.p.x,b.p.y,b.p.z,b.rpm,fw.x,fw.y,fw.z,power,side.x,side.y,side.z,on,up.x,up.y,up.z,s.time};
        g.ProgramUniform4fv(program,craft,4,body);
        blend(0);
        if(b.phase==plane::Departing && b.elapsed>=30 && eye.y>95) put(SeaBed,{});
        const bool fieldVisible=gap(eye,{0,0,109})<390;
        if(fieldVisible) {
            put(Turf,{});
            put(BladesOfGrass,{});
            put(Shed,move(land(hut)));
            put(Crank,move(land(hut)+crank-hut+V3{-.37f,.87f,0})*rx(s.stroke*2*pi/.63f));
            for(int i=0;i<16;++i) put(Lid,move(land(box(i))));
            if(s.active) {
                for(int i=s.lit+s.held;i<16;++i) put(Case,move(land(crates)+V3{(i%8-3.5f)*.194f,.21f,i<8?-.17f:.17f})*ry(pi/2));
                for(int i=0;i<s.held;++i) put(Case,move(s.her)*ry(s.face)*move({i?.33f:-.33f,.333f,.04f}));
                for(int i=0;i<s.lit;++i) { put(Case,stand[i]); put(Lens,stand[i],tint[i]*4); }
                Mat t=move(land(s.trolley))*ry(s.aim);
                put(Barrow,t);
                for(int i=0;i<3;++i) {
                    V3 c=i==0?V3{1,.03f,.01f}:i==1?V3{.1f,1,.29f}:V3{1,.52f,.04f};
                    Colour lamp=s.colour();
                    if(b.phase==plane::Approach && b.p.z>s.trolley.z)
                        lamp=glide(b.p.y+2.16f-t.t.y-.975f,gap(b.p,s.trolley));
                    float bulbPower=s.turns==3 && lamp==i?5.f:.09f;
                    for(float z:{-.24f,.35f})
                        put(Lens,t*move({(i-1)*.285f,.975f,z})*rx(pi/2)*scale(2,.2f,2)*move({0,-.34f,0}),c*bulbPower);
                }
            }
        }
        if(on) {
#include "plane_pass.inl"
        }
        blend(1);
        if(fieldVisible) for(int i=0;i<s.lit;++i) {
            V3 p=stand[i]({0,.35f,0});
            put(Halo,move(p),tint[i]*.43f,1.14f+.009f*length(eye-p));
        }
        late.on=power>0 && length(eye-b.p)<380;
        if(late.on) {
            memcpy(late.body,body,sizeof body); memcpy(late.rows,r,sizeof r); memcpy(late.air,haze,sizeof late.air);
            memcpy(late.proj,projection,sizeof late.proj);
            if(seated) late.body[11]=0;                       // (from her own seat no beam comes at her)
        }
        g.ActiveTexture(0x84c0+27); g.BindTexture(0xde1,GLuint(bound)); g.ActiveTexture(GLenum(active));
        blend(0);
    }
    // depth: the scene's. colour: the picture with its sky and haze, encoded; the light goes into another one of the same size.
    struct Late { bool on=false; float body[16],rows[12],air[4],proj[16],glare[6][4],dye[6][4]; } late;
    bool shine(GLuint depth,GLuint colour) {
        if(!late.on || !scatter) return false;
        late.on=false;
        GLint active=0,bound[3]={};
        const GLuint mine[]={colour,noise,depth};
        g.GetIntegerv(0x84e0,&active);
        for(int i=0;i<3;++i) { g.ActiveTexture(0x84c0+26+i); g.GetIntegerv(0x8069,&bound[i]); g.BindTexture(0xde1,mine[i]); }
        auto at=[&](const char* name) { return g.GetUniformLocation(scatter,name); };
        g.UseProgram(scatter); g.BindVertexArray(vao);
        g.ProgramUniform4fv(scatter,at("ship"),4,late.body);
        g.ProgramUniform4fv(scatter,at("rows"),3,late.rows);
        g.ProgramUniform4fv(scatter,at("air"),1,late.air);
        g.ProgramUniform4fv(scatter,at("glare"),6,late.glare[0]);
        g.ProgramUniform4fv(scatter,at("dye"),6,late.dye[0]);
        g.ProgramUniformMatrix4fv(scatter,at("proj"),1,0,late.proj);
        g.DrawArraysInstanced(4,0,3,1);
        for(int i=0;i<3;++i) { g.ActiveTexture(0x84c0+26+i); g.BindTexture(0xde1,GLuint(bound[i])); }
        g.ActiveTexture(GLenum(active));
        return true;
    }
};
}
