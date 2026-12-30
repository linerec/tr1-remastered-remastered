// Included after city_gl.cpp. Borrow its loader and saved GL state only.
#include "boat_frame.h"
#include "seaplane.h" // JOY seaplane
#include "boat.h"
#include "boat_course.h"
#include "boat_near.h"

namespace trmod::boat {
namespace {
#include "boat_mesh.inl"
using city::gl;
#include "boat_spray.inl"
unsigned program=0,vao=0,vbo=0,fittings=0;
Mesh boatMesh,fx;
int bare=0,manned=0,wrapped=0;
const char* vs=R"GLSL(#version 450 core
layout(location=0) in uvec4 packedCorner;
layout(location=0) uniform vec4 frame[16];
out vec3 local,world;
out float finish;
void main(){
    vec4 data=uintBitsToFloat(packedCorner);
    finish=data.w;
    local=data.xyz;
    world=frame[11].w>0.5?local:frame[7].xyz+mat3(frame[8].xyz,frame[9].xyz,frame[10].xyz)*local;
    vec3 d=(world-vec3(frame[0].w,frame[1].w,frame[2].w))*vec3(434.,-434.,434.);
    gl_Position=mat4(frame[3],frame[4],frame[5],frame[6])*vec4(dot(frame[0].xyz,d),dot(frame[1].xyz,d),dot(frame[2].xyz,d),1.);
}
)GLSL";
const char* fs=R"GLSL(#version 450 core
layout(location=0) uniform vec4 frame[16];
in vec3 world,local;
in float finish;
out vec4 colour;
layout(binding=41) uniform sampler2D grainMap;
float hash(vec2 p){ vec3 q=fract(p.xyx*vec3(.1031,.0913,.1173)); q+=dot(q,q.yzx+33.33); return fract((q.x+q.y)*q.z); }
vec3 reflected(vec3 r) {
    float up=clamp(r.y,0.,1.);
    vec3 blue=mix(vec3(.91,1.03,1.16),vec3(.073,.29,.68),sqrt(up));
    vec2 q=r.xz/(.09+up)*.16;
    vec2 cloud=texture(grainMap,q).rg;
    float bank=smoothstep(.56,.73,cloud.x*.8+cloud.y*.2);
    vec3 sky=mix(blue,vec3(1.42,1.34,1.26),bank*.86);
    float shore=.026+.032*texture(grainMap,r.xz*1.28).r;
    vec3 sea=mix(vec3(.021,.052,.068),vec3(.43,.54,.61),exp(min(r.y,0.)*6.5));
    return mix(sea,sky,smoothstep(shore-.012,shore+.012,r.y));
}
void main(){
    vec3 eye=vec3(frame[0].w,frame[1].w,frame[2].w);
    vec3 v=normalize(eye-world),n=normalize(cross(dFdx(world),dFdy(world)));
    if(dot(n,v)<0.) n=-n;
    float night=frame[7].w,t=frame[8].w,light=1.-.94*night;
    vec3 sun=frame[13].xyz;
    float gloss=.014,alpha=1.;
    int m=int(finish+.00001);
    vec3 wood=vec3(.36,.094,.026),base=wood;
    vec2 uv=vec2(local.x,local.z);
    float fres=pow(max(0.,1.-abs(dot(v,n))),5.);
    if(m==1 || m==2 || m==20){
        if(m==2) uv=vec2(local.y,abs(local.z)>3.698?local.x:local.z);
        float line=uv.x*(m==1?11.:6.);
        float plank=hash(vec2(floor(line),19.));
        vec3 veins=texture(grainMap,uv*vec2(.78,.061)).rgb;
        float grain=dot(veins,vec3(.46,.44,.1));
        base=wood*(.39+.82*grain+.43*plank);
        if(m==2) base*=vec3(.76,.56,.39);
        float seam=1.-smoothstep(.009,.019+min(.08,fwidth(line)*.34),abs(fract(line+.5)-.5));
        if(m==1) base=mix(base,vec3(.92,.66,.34),seam*.89);
        if(m==20) base=mix(base,vec3(.69,.43,.22),veins.b*.56);
        // Slight crown and individual strakes under a continuous clear coat.
        if(m==1) n=normalize(n+frame[8].xyz*(.084*local.x+.009*(plank-.5)));
        if(m==2 && local.z> -3.69 && abs(local.x)>.035 && abs(n.y)<.68) {
            float bow=max(0.,local.z-.4);
            vec3 flank=frame[8].xyz*sign(local.x)+frame[10].xyz*(.06*bow+.035*bow*bow+.035*min(0.,local.z));
            n=normalize(flank+frame[9].xyz*(.25*(local.y-.27)-.065+.017*(plank-.5)));
        }
        fres=pow(max(0.,1.-abs(dot(v,n))),5.);
        gloss=m==20?.04:.074+.86*fres;
    }
    if(m==3){ base=vec3(.29,.31,.33); gloss=.84; }
    if(m==4) base=vec3(.93,.81,.59);
    if(m==5) base=vec3(.61,.27,.105)*(.8+.22*texture(grainMap,uv*1.1).b);
    if(m==6) base=vec3(.012,.016,.017);
    if(m==7) { base=vec3(.66,.31,.04); gloss=.26; }
    if(m==8) { base=vec3(.21,.46,.58); alpha=.18+.48*fres; gloss=.75; }
    if(m==9 || m==21) base=(m==9?vec3(.035,.105,.145):vec3(.55,.44,.26))*(.85+.15*texture(grainMap,uv*1.22).b);
    if(m==22) base=vec3(.94,.084,.018);
    if(m==23) base=vec3(.05,.36,.47);
    if(m==24) base=vec3(.05,.52,.21);
    if(m==25) base=vec3(1.,.68,.006);
    if(m==26) base=mix(vec3(.082,.11,.105),vec3(.29,.063,.015),texture(grainMap,uv*.45).g);
    if(m==13) base=vec3(.105,.019,.015);
    if(m==14) base=vec3(.45,.26,.094);
    if(m==19) base=vec3(.89,.75,.46);
    vec3 r=reflect(-v,n);
    vec3 sky=reflected(r);
    if(m==1 || m==2) {
        vec3 glint=normalize(vec3(.51,.31,-.81));
        sky+=vec3(2.5,2.06,1.68)*pow(max(dot(r,glint),0.),112.);
    }
    float l=max(0.,dot(sun,r));
    float spec=pow(l,285.)*11.+pow(l,38.)*.64;
    vec3 lit=base*(.29+.76*max(dot(n,sun),0.)+.13*n.y)*light;
    if(m<=14 && m!=8) lit*=mix(.64,1.,smoothstep(.05,.67,local.y));
    bool polished=m==1 || m==2;
    if(polished) lit*=1.-gloss*.72;
    lit+=light*(sky*(gloss+(polished?0.:(1.-gloss)*fres*.32))+spec*gloss*3.8);
    if(m==3) lit+=vec3(.13,.16,.19)*(.26+.74*max(0.,r.y));
    if(m>=10 && m<=12) lit=(m==10?vec3(1.,.012,.003):m==11?vec3(.004,.87,.19):vec3(1.,.89,.71))*(.62+6.*night);
    if(m==27) lit=vec3(1.,.68,.035)*(1.5+8.*night);
    float fog=1.-exp(-length(eye-world)*434./max(frame[9].w,1.));
    colour=vec4(mix(lit,frame[11].xyz,fog),alpha);
}
)GLSL";

bool linkBoat(unsigned& handle,const char* vert,const char* frag) {
    handle=gl.CreateProgram();
    for(int i=0;i<2;++i) {
        auto s=gl.CreateShader(i?0x8B30:0x8B31);
        gl.ShaderSource(s,1,i?&frag:&vert,nullptr);
        gl.CompileShader(s); gl.AttachShader(handle,s); gl.DeleteShader(s);
    }
    gl.LinkProgram(handle);
    int ok=0; gl.GetProgramiv(handle,0x8B82,&ok);
    if(!ok) {
        char error[2048]={}; gl.GetProgramInfoLog(handle,sizeof error,nullptr,error);
        log("boat: link %s",error); gl.DeleteProgram(handle); handle=0; return false;
    }
    return true;
}
bool openBoat() {
    if(program) return true;
    if(!linkBoat(program,vs,fs)) return false;
    if(!linkBoat(waterProgram,surfVertex,surfFragment)) {
        gl.DeleteProgram(program); program=0; return false;
    }
    createTile();
    gl.CreateVertexArrays(1,&waterArray);
    gl.CreateBuffers(1,&fittings);
    gl.CreateVertexArrays(1,&vao); gl.CreateBuffers(1,&vbo);
    gl.VertexArrayVertexBuffer(vao,0,vbo,0,sizeof(Vertex));
    gl.EnableVertexArrayAttrib(vao,0); gl.VertexArrayAttribIFormat(vao,0,4,city::U32,0);
    gl.VertexArrayAttribBinding(vao,0,0);
    boatMesh.v.clear(); boatMesh.shell(); bare=int(boatMesh.v.size());
    boatMesh.cargo(); manned=int(boatMesh.v.size());
    boatMesh.tarp(); wrapped=int(boatMesh.v.size());
    gl.NamedBufferData(vbo,ptrdiff_t(wrapped*sizeof(Vertex)),boatMesh.v.data(),city::STATIC);
    fx.v.reserve(65536);
    log("boat: %d triangles",bare/3);
    return true;
}
void marks(float x,float z,float t) {
    fx.v.clear();
    cans([&](float u,float v,int colour,int side) {
        if(std::hypot(x-u,z-v)>310) return;
        float w=nearBoat.wave(u*unit,v*unit);
        float y=tide::share(u/block,v/block)*tide::now()+.06f*sinf(2*t+v)+w,lean=w*3+.04f*sinf(2*t+u);
        auto tube=[&](float a,float b,float r,float m) {
            fx.rod({u+a*lean,y+a,v},{u+b*lean,y+b,v},r,m,10);
        };
        tube(-.29f,.56f,.43f,22.f+colour);
        tube(.56f,.75f,.43f,Ivory);
        tube(.75f,.88f,.43f,22.f+colour);
        tube(.88f,1.49f,.054f,Metal);
        if(colour==3) {
            tube(1.3f,1.64f,.18f,27);
            tube(1.64f,1.71f,.20f,Rubber);
        } else {
            float a=u+1.46f*lean;
            fx.tri({a,y+1.46f,v},{a+.54f*side,y+1.32f,v+.16f},{a,y+1.1f,v},22.f+colour);
        }
    });
    for(int i=0;i<3;++i) {
        float u=slips[i].u*block,v=slips[i].v*block;
        if(std::hypot(x-u,z-v)>270) continue;
        auto p=[&](float a,float b,float h=0.f){return Point{u+a,(4+b)*grade-.43f+h,v+b};};
        for(int j=0;j<20;++j) {
            float a=-4+j*.4f,b=a+.39f;
            fx.quad(p(-2.65f,a),p(2.65f,a),p(2.65f,b),p(-2.65f,b),i==0?float(Grip):26.f);
            if(!i && j%2==0) fx.rod(p(-2.4f,a),p(2.4f,a),.062f,Metal,7);
        }
        for(float side:{-1.f,1.f}) {
            float a=2.65f*side;
            fx.quad(p(a,-4),p(a,4),p(a,4,-2.2f),p(a,-4,-.3f),i?26.f:float(Veneer));
            fx.rod(p(a,-4),p(a,4),.086f,i==2?25.f:float(Ivory));
            if(i==1) for(int j=0;j<4;++j)
                fx.rod(p(a,j*1.3f,-.51f),p(a+side*.2f,j*1.3f,-.51f),.38f,Rubber,14);
            if(i==2) {
                fx.rod(p(a,0),p(a,2,.94f),.10f,25);
                fx.rod(p(a,2,.94f),p(a,3),.10f,25);
                fx.rod(p(a,2,.94f),p(a,2,1.18f),.092f,Port);
            }
        }
        fx.quad(p(-2.65f,4),p(2.65f,4),p(2.65f,4,-2.2f),p(-2.65f,4,-2.2f),i?26.f:float(Veneer));
        fx.rod(p(-2.65f,4),p(2.65f,4),.07f,Stripe);
    }
}
}
void close_gl() {
    seaplane::close_gl(); // JOY seaplane
    if(program) {
        gl.DeleteVertexArrays(1,&waterArray); gl.DeleteProgram(waterProgram);
        gl.DeleteBuffers(1,&fittings); gl.DeleteTextures(1,&noiseTile);
    }
    if(program) { gl.DeleteProgram(program); gl.DeleteBuffers(1,&vbo); gl.DeleteVertexArrays(1,&vao); program=0; }
}
void draw(const city::View& view) {
    Picture a; Trail track;
    { std::lock_guard<std::mutex> hold(pictures); a=picture; if(!a.visible) return; track=trail; }
    const auto& s=a.s;
    float b[16][4]={};
    std::memcpy(b,view.rows,48); std::memcpy(b[3],view.proj,64);
    b[0][3]=view.rows[3]/unit+ox; b[1][3]=(5120-view.rows[7])/unit; b[2][3]=view.rows[11]/unit-oz;
    if(!city::ready()) return;
    city::Keep keep;
    if(!openBoat()) return;
    b[7][0]=s.x;b[7][1]=s.y;b[7][2]=s.z;b[7][3]=view.night;
    Hull axes=s; axes.x=axes.y=axes.z=0;
    for(int i=0;i<3;++i) {
        auto q=aboard(axes,float(i==0),float(i==1),float(i==2));
        b[8+i][0]=q.x; b[8+i][1]=q.y; b[8+i][2]=q.z; b[11][i]=view.mist[i];
    }
    b[8][3]=float(fmod(view.seconds,3600.)); b[9][3]=view.clear;
    b[12][0]=sinf(s.yaw); b[12][1]=cosf(s.yaw);
    b[12][2]=s.speed; b[12][3]=s.roll;
    city::sun_of(view.day,b[13]); b[13][1]*=-1;
    b[13][3]=clamp((s.speed-2)/17+.45f*s.slap);
    gl.UseProgram(program); gl.BindVertexArray(vao);
    gl.BindTextureUnit(41,noiseTile); gl.BindSampler(41,0);
    gl.Enable(city::DEPTH); gl.DepthFunc(0x0203); gl.DepthMask(1); gl.Disable(city::CULL);
    gl.Disable(city::OFFSET); gl.Enable(city::BLEND); gl.BlendFuncSeparate(0x0302,0x0303,1,0x0303);
    float distance=std::hypot(b[0][3]-s.x,b[2][3]-s.z);
    if(distance<700) {
        gl.VertexArrayVertexBuffer(vao,0,vbo,0,sizeof(Vertex));
        gl.ProgramUniform4fv(program,0,16,b[0]);
        gl.DrawArraysInstanced(city::TRIS,0,a.lamps&&!a.cover?manned:bare,1);
        if(a.cover) gl.DrawArraysInstanced(city::TRIS,manned,wrapped-manned,1);
    }
    b[11][3]=1;
    marks(b[0][3],b[2][3],b[8][3]);
    if(!fx.v.empty()) {
        gl.VertexArrayVertexBuffer(vao,0,fittings,0,sizeof(Vertex));
        gl.NamedBufferData(fittings,ptrdiff_t(fx.v.size()*sizeof(Vertex)),fx.v.data(),city::DYNAMIC);
        gl.ProgramUniform4fv(program,0,16,b[0]);
        gl.DrawArraysInstanced(city::TRIS,0,int(fx.v.size()),1);
    }
    if(distance<155) surface(s,track,b);
    seaplane::draw(b); // JOY seaplane
}
}
#include "seaplane_gl.inl" // JOY seaplane
